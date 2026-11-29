// SPDX-License-Identifier: GPL-3.0-or-later
#include "source-paint-export.hpp"
#include "dome/brush.hpp"
#include "dome/material-visibility.hpp"
#include "current-colors.hpp"
#include "emission-bake-source.hpp"
#include "emission-package.hpp"
#include "emission-paint-access.hpp"
#include "emission-raster-device.hpp"
#include "import-texture-transform.hpp"
#include "mtoon-role-sampling.hpp"
#include "normal-bake-encoding.hpp"
#include "normal-bake-frames.hpp"
#include "paint-overlay-sample.hpp"
#include "portable-expression-basis.hpp"
#include "source-extra-uv-authority.hpp"
#include "source-paint-pairing.hpp"
#include "source-bake-normal.hpp"
#include "vrm1-prepared-uv.hpp"
#include "vrm1-emission-base.hpp"
#include <limits>
#include <numeric>

namespace dome::detail {
namespace {
[[noreturn]] void portable_required() {
  throw std::invalid_argument("Painted independent source sampling requires an explicit portable material bake before standard export; the complete native project is retained");
}

struct ProofWork {
  const std::function<bool()> &cancelled;
  size_t remaining=128u*1024u*1024u;

  void stop() const {
    if(cancelled&&cancelled())throw std::runtime_error("Source paint factor proof cancelled");
  }
  void charge(size_t amount) {
    if(amount>remaining)throw std::length_error("Source paint factor proof exceeds sampling work budget");
    remaining-=amount;
  }
};

template<class Visit>
void visit_triangle_footprint(const Mesh &mesh,size_t face,int r,ProofWork &work,Visit visit) {
  // The bilinear footprint of one texel is a two-texel-wide rectangle.
  // Include a conservative margin for the viewport's FLOAT UV interpolation.
  const double radius=1+double(r)*32*std::numeric_limits<float>::epsilon();
  struct Axis { double x,y,limit; };
  work.stop();
  std::array<std::array<double,2>,3> q;
  for(size_t k=0;k<3;++k){
    const auto uv=mesh.uv[mesh.indices[face+k]];
    q[k]={double(uv[0])*r-.5,double(uv[1])*r-.5};
  }
  const auto &a=q[0],&b=q[1],&c=q[2];
  const double area=(b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]);
  if(!area)portable_required();
  const double sign=area>0?1:-1;
  std::array<Axis,3> axes;
  for(size_t k=0;k<3;++k){
    const auto &p=q[k],&next=q[(k+1)%3];
    const double x=sign*(next[1]-p[1]),y=sign*(p[0]-next[0]);
    axes[k]={x,y,x*p[0]+y*p[1]+radius*(std::abs(x)+std::abs(y))};
  }
  const int left=std::max(0,int(std::ceil(std::min({a[0],b[0],c[0]})-radius)));
  const int right=std::min(r-1,int(std::floor(std::max({a[0],b[0],c[0]})+radius)));
  const int bottom=std::max(0,int(std::ceil(std::min({a[1],b[1],c[1]})-radius)));
  const int top=std::min(r-1,int(std::floor(std::max({a[1],b[1],c[1]})+radius)));
  if(right<left)return;
  for(int y=bottom;y<=top;++y){
    work.stop();
    work.charge(size_t(right-left+1)*3);
    for(int x=left;x<=right;++x){
      if(std::ranges::any_of(axes,[&](const auto &axis){return axis.x*x+axis.y*y>axis.limit;}))continue;
      if(!visit(size_t(y)*r+x))return;
    }
  }
}

template<class Visit>
void visit_footprint(const Mesh &mesh,const PaintOverlayPacket &packet,ProofWork &work,Visit visit) {
  const auto &padding=*packet.padding();
  std::vector<bool> examined(padding.size()+1);
  bool visited=false;
  for(size_t face=0;face<mesh.indices.size();face+=3) {
    bool complete=true;
    visit_triangle_footprint(mesh,face,int(packet.resolution()),work,[&](size_t at){
      const int32_t owner=padding.at(at);
      const size_t key=size_t(owner+1);
      if(examined.at(key))return true;
      examined[key]=true;
      const auto sample=owner<0?PaintOverlayTexel{}:sample_overlay_texel_owner(packet,size_t(owner),true);
      work.charge(sample.work+1);
      visited=true;
      return complete=visit(sample.values);
    });
    if(!complete)return;
  }
  if(!visited)portable_required();
}

std::optional<float> constant_source_channel(const Image &image,unsigned channel,bool srgb,ProofWork &work) {
  const auto first=image.rgba[channel];
  constexpr size_t block_bytes=16384;
  for(size_t at=channel;at<image.rgba.size();at+=4){
    if(at%block_bytes==channel){
      work.charge(std::min(block_bytes,image.rgba.size()-(at-channel))/4);
      work.stop();
    }
    if(image.rgba[at]!=first)return {};
  }
  return srgb?overlay_linear_byte(first):first/255.f;
}

float constant_channel(const Image &image,unsigned channel,bool srgb,ProofWork &work) {
  const auto value=constant_source_channel(image,channel,srgb,work);
  if(!value)portable_required();
  return *value;
}

struct UniformChannel {
  float *factor=nullptr;
  float coverage=0,addition=0;
};

struct UniformMask {
  const ObjectSurface &object;
  Material &material;
};

void transport_mask_cutoff(const UniformMask &mask,const Image &image,float coverage,float addition,ProofWork &work) {
  auto &material=mask.material;
  auto &factor=material.color[3];
  auto &cutoff=material.alpha_cutoff;
  if(cutoff==0){factor=1;return;}

  // Use the same REST color stream as the glTF writer. Only indexed
  // vertices can contribute alpha to this material's triangles.
  const auto colors=current_vertex_colors(mask.object,work.cancelled);
  float minimum_vertex=1,maximum_vertex=colors.empty()?1:0;
  if(!colors.empty()){
    work.charge(mask.object.mesh.indices.size());
    size_t i=0;
    for(const auto vertex:mask.object.mesh.indices){
      if((i++&1023)==0)work.stop();
      const auto alpha=colors.at(vertex)[3];
      if(!std::isfinite(alpha)||alpha<0||alpha>1)portable_required();
      minimum_vertex=std::min(minimum_vertex,alpha);
      maximum_vertex=std::max(maximum_vertex,alpha);
    }
  }
  if(maximum_vertex==0){factor=0;return;}
  const double scale=double(factor)*(1.f-coverage);
  if(minimum_vertex==maximum_vertex){
    // Native visibility compares (scale * sourceAlpha + addition) * vertexAlpha
    // with the cutoff. Move the threshold into sourceAlpha * vertexAlpha.
    const double transported=(double(cutoff)-double(addition)*minimum_vertex)/scale;
    if(transported<=minimum_vertex&&float(transported)>0){
      cutoff=float(transported);
      factor=1;
      return;
    }
  }

  // When vertex alpha varies, a single translated crossing is insufficient.
  // Every wrapped, filtered or mipmapped source alpha remains in the
  // original texel envelope. Preserve the result if that full envelope is
  // on one side of the cutoff, with room for FLOAT compositing roundoff.
  uint8_t low=255,high=0;
  work.charge(image.rgba.size()/4);
  for(size_t at=3;at<image.rgba.size();at+=4){
    if((at&16383)==3)work.stop();
    low=std::min(low,image.rgba[at]);
    high=std::max(high,image.rgba[at]);
  }
  constexpr double roundoff=16*std::numeric_limits<float>::epsilon();
  const double lower=(scale*(double(low)/255)+addition)*minimum_vertex;
  const double upper=(scale*(double(high)/255)+addition)*maximum_vertex;
  if(lower>=double(cutoff)+roundoff){factor=1;cutoff=0;return;}
  if(upper<double(cutoff)-roundoff){factor=0;return;}
  portable_required();
}

void rewrite_uniform_image(PaintSourceTexture &texture,const SourceUvSampler::TexelAffine &affine,
    bool srgb,ProofWork &work) {
  const auto &original=*texture.image;
  const auto pixels=original.rgba.size()/4;
  work.charge(pixels*std::popcount(affine.channels));
  const auto capacity=std::min(pixels,SourceUvSampler::max_batch);
  work.stop();
  auto sampler=upload_source_uv_sampler(texture,srgb,SourceUvSampler::Output::EncodedRgba,capacity);
  auto image=std::make_shared<Image>(Image{original.width,original.height,std::vector<uint8_t>(original.rgba.size())});
  std::vector<uint32_t> encoded(capacity);
  for(size_t first=0;first<pixels;first+=capacity){
    work.stop();
    const auto count=std::min(capacity,pixels-first);
    auto batch=std::span(encoded).first(count);
    sampler->rewrite(first,affine,batch);
    for(size_t i=0;i<count;++i)for(unsigned c=0;c<4;++c)
      image->rgba[4*(first+i)+c]=uint8_t(batch[i]>>(8*c));
  }
  work.stop();
  texture.image=std::move(image);
}

void fold_uniform_image(PaintSourceTexture &texture,const std::array<UniformChannel,4> &channels,
    bool srgb,const UniformMask *mask,ProofWork &work) {
  SourceUvSampler::TexelAffine affine;
  bool keep_image=false;
  for(unsigned c=0;c<channels.size();++c){
    const auto &channel=channels[c];
    if(!channel.factor)continue;
    auto &factor=*channel.factor;
    const float scale=factor*(1-channel.coverage);
    const float offset=channel.addition;
    if(!texture.image){factor=scale+offset;continue;}
    if(offset==0&&(scale!=0||channel.coverage==0)){
      // Use the old factor and texels' exact encoding for scaling alone.
      factor=scale;
      keep_image=true;
      continue;
    }
    auto original=scale==0?std::optional<float>(0):
        constant_source_channel(*texture.image,c,srgb&&c<3,work);
    if(original){
      affine.channels|=1u<<c;
      factor=factor*(*original)*(1-channel.coverage)+offset;
      affine.offset[c]=1;
      continue;
    }
    if(mask&&c==3){
      transport_mask_cutoff(*mask,*texture.image,channel.coverage,offset,work);
      keep_image=true;
      continue;
    }
    affine.channels|=1u<<c;
    factor=scale+offset;
    if(factor>1)portable_required();
    affine.scale[c]=scale/factor;
    affine.offset[c]=offset/factor;
    keep_image=true;
  }
  if(!keep_image)texture.image.reset();
  else if(affine.channels)rewrite_uniform_image(texture,affine,srgb,work);
}

struct OverlayRange {
  PaintOverlayValues low,high;

  bool varies(unsigned plane,unsigned component) const {
    return low[plane][component]!=high[plane][component];
  }
};

OverlayRange overlay_range(const Mesh &mesh,const PaintOverlayPacket &packet,ProofWork &work,
                           bool allow_atlas) {
  std::optional<OverlayRange> range;
  visit_footprint(mesh,packet,work,[&](const auto &sample){
    if(!range)range=OverlayRange{sample,sample};
    else{
      if(!allow_atlas&&sample!=range->low)portable_required();
      for(unsigned p=0;p<sample.size();++p)for(unsigned c=0;c<4;++c){
        range->low[p][c]=std::min(range->low[p][c],sample[p][c]);
        range->high[p][c]=std::max(range->high[p][c],sample[p][c]);
      }
    }
    return true;
  });
  return *range;
}

float atlas_background(const PaintSourceTexture &view,unsigned component,bool srgb,float factor,
                       float minimum_coverage,ProofWork &work) {
  if(factor==0||minimum_coverage==1)return 0;
  return view.image?factor*constant_channel(*view.image,component,srgb,work):factor;
}

uint8_t unorm8(float value) {
  return uint8_t(std::lround(std::clamp(value,0.f,1.f)*255));
}

template<size_t N>
void fold_color(PaintSourceTexture &,std::array<float,N> &,const std::array<float,4> &,float,
                ProofWork &,bool rewrite=false,const UniformMask *mask=nullptr);
void fold_orm(PaintSourceTexture &,Material &,const PaintOverlayValues &,ProofWork &,bool rewrite=false);

// Preserve masked coverage exactly. A constant alpha can be carried outside
// the texture even when its value falls between two PNG alpha bytes.
struct AtlasAlpha { std::optional<float> constant;bool transparent=false; };
std::optional<AtlasAlpha> atlas_alpha(const PaintedMesh &paint,const PaintOverlayPacket &packet,
    float background,bool masked,ProofWork &work) {
  std::optional<float> constant;
  bool uniform=true,unorm=true,transparent=false;
  visit_footprint(paint.mesh(),packet,work,[&](const auto &sample){
    const float alpha=background*(1-sample[3][0])+sample[0][3];
    if(!constant)constant=alpha;
    else uniform&=alpha==*constant;
    unorm&=alpha==unorm8(alpha)/255.f;
    transparent|=alpha<1;
    return masked?(uniform||unorm):(uniform||!transparent);
  });
  if(masked&&!uniform&&!unorm)return std::nullopt;
  return AtlasAlpha{uniform?constant:std::nullopt,transparent};
}

// A clamp sampler without mip levels can narrow the source alpha interval
// to the original texture taps reachable by this triangle's affine UVs.
std::optional<std::array<uint8_t,2>> clamped_source_alpha(const PaintSourceTexture &view,
    std::span<const std::array<float,2>> uv,std::span<const uint32_t> vertices,ProofWork &work) {
  const auto &image=*view.image;
  const auto &t=view.uv_transform;
  std::array<int,2> first,last;
  for(size_t axis=0;axis<2;++axis){
    double lo=1,hi=0;
    const int size=axis==0?image.width:image.height;
    for(const auto vertex:vertices){
      const auto &q=uv[vertex];
      const double a=double(t[axis*2])*q[0],b=double(t[axis*2+1])*q[1],d=t[4+axis];
      const double error=64*std::numeric_limits<float>::epsilon()*(1+std::abs(a)+std::abs(b)+std::abs(d));
      lo=std::min(lo,std::clamp(a+b+d-error,0.,1.));
      hi=std::max(hi,std::clamp(a+b+d+error,0.,1.));
    }
    // Enclose both nearest and linear taps, including sampler subtexel rounding.
    first[axis]=std::max(0,int(std::floor(lo*size-1.5)));
    last[axis]=std::min(size-1,int(std::floor(hi*size+1.5)));
  }
  const size_t count=size_t(last[0]-first[0]+1)*(last[1]-first[1]+1);
  if(count>4096)return std::nullopt;
  work.charge(count+6);
  std::array<uint8_t,2> result{255,0};
  for(int y=first[1];y<=last[1];++y)
    for(int x=first[0];x<=last[0];++x){
      const auto alpha=image.rgba[(size_t(y)*image.width+x)*4+3];
      result[0]=std::min(result[0],alpha);
      result[1]=std::max(result[1],alpha);
    }
  return result;
}

// The native shader filters source alpha, coverage and premultiplied paint
// separately. Use the source interval and the extrema of all writable taps
// touching each triangle to bound both native and emitted alpha.
bool certify_baked_mask(const ObjectSurface &out,const PaintOverlayPacket &packet,
    const PaintSourceMaps &maps,const Image &encoded,Material &material,ProofWork &work) {
  if(material.alpha_cutoff==0)return true;
  const auto &view=maps.color;
  std::array<uint8_t,2> all{255,255};
  const bool textured=view.image&&material.color[3]!=0;
  if(textured){
    const auto &rgba=view.image->rgba;
    all[1]=0;
    work.charge(rgba.size()/4);
    for(size_t at=3;at<rgba.size();at+=4){
      if((at&16383)==3)work.stop();
      all[0]=std::min(all[0],rgba[at]);
      all[1]=std::max(all[1],rgba[at]);
    }
  }
  const bool local=textured&&all[0]!=all[1]&&view.wrap_s==33071&&view.wrap_t==33071&&
      (view.min_filter==9728||view.min_filter==9729);
  const auto source_uv=local?source_texture_coordinates(out.mesh,maps,view.texcoord):
      std::span<const std::array<float,2>>{};
  const auto colors=current_vertex_colors(out,work.cancelled);
  const auto &padding=*packet.padding();
  constexpr double slack=64*std::numeric_limits<float>::epsilon();
  std::optional<double> visible_floor,hidden_ceiling;
  for(size_t face=0;face<out.mesh.indices.size();face+=3){
    work.stop();
    const auto vertices=std::span(out.mesh.indices).subspan(face,3);
    const auto alpha_range=local?clamped_source_alpha(view,source_uv,vertices,work).value_or(all):all;
    const double source_low=double(alpha_range[0])/255*material.color[3];
    const double source_high=double(alpha_range[1])/255*material.color[3];
    double vertex_low=1,vertex_high=colors.empty()?1:0;
    if(!colors.empty())for(size_t k=0;k<3;++k){
      const double alpha=colors.at(out.mesh.indices[face+k])[3];
      if(!std::isfinite(alpha)||alpha<0||alpha>1)portable_required();
      vertex_low=std::min(vertex_low,alpha);
      vertex_high=std::max(vertex_high,alpha);
    }
    double native_low=1,native_high=0,encoded_low=1,encoded_high=0;
    bool reached=false;
    visit_triangle_footprint(out.mesh,face,int(packet.resolution()),work,[&](size_t at){
      const auto owner=padding.at(at);
      const auto sample=owner<0?PaintOverlayTexel{}:sample_overlay_texel_owner(packet,size_t(owner),true);
      work.charge(sample.work+1);
      const double uncovered=1.-sample.values[3][0],addition=sample.values[0][3];
      native_low=std::min(native_low,source_low*uncovered+addition);
      native_high=std::max(native_high,source_high*uncovered+addition);
      const double alpha=double(encoded.rgba.at(at*4+3))/255;
      encoded_low=std::min(encoded_low,alpha);
      encoded_high=std::max(encoded_high,alpha);
      reached=true;
      return true;
    });
    if(!reached)portable_required();
    if(native_low*vertex_low>=material.alpha_cutoff+slack){
      const double limit=encoded_low*vertex_low-slack;
      visible_floor=std::min(visible_floor.value_or(limit),limit);
    }else if(native_high*vertex_high<material.alpha_cutoff-slack){
      const double limit=encoded_high*vertex_high+slack;
      hidden_ceiling=std::max(hidden_ceiling.value_or(limit),limit);
    }else portable_required();
  }
  if(!visible_floor)return hidden_ceiling&&*hidden_ceiling<material.alpha_cutoff;
  if(!hidden_ceiling){
    if(*visible_floor<material.alpha_cutoff)material.alpha_cutoff=0;
    return true;
  }
  const auto separates=[&](float cutoff){return cutoff>*hidden_ceiling&&cutoff<=*visible_floor;};
  if(!separates(material.alpha_cutoff)){
    const auto cutoff=float(std::midpoint(*hidden_ceiling,*visible_floor));
    if(!separates(cutoff))portable_required();
    material.alpha_cutoff=cutoff;
  }
  return true;
}

// The source contribution in each rewritten channel is either constant or
// fully covered across the triangle footprint. Composition therefore
// commutes with the atlas' linear filter. Quantizing the individual taps
// bounds the resulting channel error by the largest tap error.
struct PaintAtlas {
  std::shared_ptr<Image> color,orm,emission;
  bool transparent=false;
  std::shared_ptr<Image> normal{};
  bool includes_occlusion=false;
  std::shared_ptr<Image> shade{};
  std::shared_ptr<Image> core_normal{};
};

void prepare_baked_export_frame(const SculptObject &owner,ObjectSurface &out,
    const std::function<bool()> &cancelled) {
  if(owner.painted->baked()->maps.normal.rgba.empty())return;
  const auto binding=owner.material_bindings;
  const auto frames=binding?binding->normal_frames:nullptr;
  if(frames&&frames->pbr&&!frames->pbr->tangents.empty())return;
  if(!frames&&owner.appearance)
    throw std::invalid_argument("Prepared HDR Bake lost its original normal attribute owner");
  // Generate only the outbound frame, before remapping the surface UVs.
  // The existing emitter splits its actual per-corner tangents and key deltas.
  NormalBakeFrameOptions options;
  options.cancelled=cancelled;
  auto candidate=normal_bake_frame_candidate(owner.painted->mesh(),owner.deformation.get(),binding.get(),options);
  auto staged=binding?std::make_shared<SourceMaterialBindings>(*binding):std::make_shared<SourceMaterialBindings>();
  staged->has_mtoon=binding&&binding->has_mtoon;
  staged->normal_frame=SourceMaterialNormalFrame::OriginalAttributes;
  staged->normal_frames=std::move(candidate.frames);
  if(!frames){
    auto origin=std::make_shared<SourceUvOrigin>();
    origin->paint=owner.painted;
    origin->deformation=owner.deformation;
    staged->uv_origin=std::move(origin);
  }
  staged->validate();
  out.material_bindings=std::move(staged);
}

SourceBakeNormalResolver baked_rest_normals(const SculptObject &owner,const ObjectSurface &out,
                                            const std::function<bool()> &cancelled) {
  if(owner.painted->baked()->maps.normal.rgba.empty())return {};
  auto rest=owner;
  if(!rest.material_bindings||!rest.material_bindings->normal_frames)rest.material_bindings=out.material_bindings;
  if(rest.deformation){
    auto deformation=std::make_shared<DeformationState>(*rest.deformation);
    deformation->morph_weights.clear();
    deformation->pose.clear();
    rest.deformation=std::move(deformation);
  }
  SourceBakeNormalOptions options{128u*1024u*1024u,cancelled};
  options.purpose=SourceBakeNormalPurpose::PortableExport;
  auto sample=source_bake_normals(rest,{},options);
  if(!sample)throw std::invalid_argument("Prepared HDR Bake lost its actual native normal resolver");
  return sample;
}

std::shared_ptr<Image> baked_normal_atlas(const PaintedMesh &paint,const ObjectSurface &out,
    const SourceBakeNormalResolver &sample,std::span<const int32_t> padding,ProofWork &work,bool toon,
    bool back=false) {
  if(!sample)return {};
  const auto frames=out.material_bindings?out.material_bindings->normal_frames:nullptr;
  if(!frames||!frames->pbr||frames->pbr->tangents.empty())
    throw std::invalid_argument("Prepared HDR Bake normals require the source's emitted tangent frame");
  // Encode in the emitted rest tangent frame. The live source can use other
  // UV derivatives or a Mikk frame on the writable atlas.
  const auto &frame=*frames->pbr;
  const auto basis_mode=toon?NormalFragmentBasis::UnitCross:NormalFragmentBasis::UnitColumns;
  const auto r=paint.resolution();
  auto normal=std::make_shared<Image>(Image{r,r,std::vector<uint8_t>(padding.size()*4)});
  uint32_t prior=UINT32_MAX;
  std::array<NormalBakeVertex,3> columns;
  for(size_t at=0;at<padding.size();++at){
    work.charge(1);
    if((at&1023)==0)work.stop();
    if(padding[at]!=int32_t(at))continue;
    const auto [face,bary]=EmissionExportAccess::writable_sample(paint,at);
    if(face!=prior){
      for(size_t c=0;c<3;++c){
        const size_t corner=size_t(face)*3+c;
        const auto &t=frame.tangents.at(corner);
        columns[c]=normal_bake_vertex(frame.normals.at(corner),{t[0],t[1],t[2]},t[3],NormalVertexBitangent::UnitCross);
      }
      prior=face;
    }
    auto basis=normal_bake_basis(columns,{bary[0],bary[1],bary[2]},basis_mode);
    if(back){basis.b=basis.b*-1;basis.n=basis.n*-1;}
    const auto encoded=encode_normal_bake(basis,sample(face,bary,back)[toon?1:0]);
    if(!encoded||encoded->quantized_angle_radians>.02)
      throw std::invalid_argument("Prepared HDR Bake cannot encode its normal in the emitted tangent frame");
    std::copy(encoded->rgba.begin(),encoded->rgba.end(),normal->rgba.begin()+at*4);
  }
  for(size_t at=0;at<padding.size();++at){
    if((at&1023)==0)work.stop();
    const auto from=padding[at];
    if(from>=0&&size_t(from)!=at)
      std::copy_n(normal->rgba.data()+size_t(from)*4,4,normal->rgba.data()+at*4);
  }
  return normal;
}

void validate_baked_mtoon_color(const SculptObject &owner) {
  const auto &binding=*owner.material_bindings;
  const auto &typed=binding.material;
  const auto &params=typed.parameters;
  if(typed.version()!=MToonVersion::V1||params.base_color!=binding.native_reference.color||
     int(params.alpha)+1!=binding.native_reference.alpha||params.alpha_cutoff!=binding.native_reference.alpha_cutoff)
    throw std::invalid_argument("Prepared MToon1 color Bake requires its original shared glTF base role");
  const auto &before=*owner.painted->source_sampling_original();
  const PaintSourceTexture empty;
  const auto &source=before.source_maps()?before.source_maps()->color:empty;
  const auto &base=binding.roles[size_t(MToonSlot::Base)];
  const auto &slot=typed.textures[size_t(MToonSlot::Base)];
  if(base.image!=source.image||base.image.owner_before(source.image)||source.image.owner_before(base.image))
    throw std::invalid_argument("Prepared MToon1 color Bake requires the original glTF base image");
  if(base.image&&(base.wrap_s!=source.wrap_s||base.wrap_t!=source.wrap_t||
      base.min_filter!=source.min_filter||base.mag_filter!=source.mag_filter||
      base.uv_transform!=std::array<float,6>{1,0,0,1,0,0}||
      source.texcoord!=mtoon_coordinate(slot)||
      source.uv_transform!=imported_texture_matrix(ImportedTextureTransform{
          true,slot.offset,slot.scale,slot.rotation,slot.transform_texcoord})))
    throw std::invalid_argument("Prepared MToon1 color Bake requires the original glTF base sampler");
}

PaintAtlas compile_baked_hdr_atlas(const SculptObject &owner,const ObjectSurface &out,
    const PaintOverlayPacket &packet,Material &material,const std::function<bool()> &cancelled,
    bool paired,bool common_color=false,std::optional<std::array<float,3>> shade_factor={}) {
  const auto &paint=*owner.painted;
  const auto &maps=*paint.source_maps();
  const auto padding=EmissionExportAccess::writable_padding(paint);
  const auto r=paint.resolution();
  ProofWork work{cancelled};
  if(!shade_factor&&owner.material_bindings&&owner.material_bindings->has_mtoon&&mtoon_shared_shade(*owner.material_bindings)){
    const auto shade=owner.material_bindings->material.parameters.shade_color;
    shade_factor=std::array{shade.x,shade.y,shade.z};
  }
  work.charge(padding.size()*(shade_factor?9:6));
  if(owner.material_bindings&&owner.material_bindings->has_mtoon&&material.alpha==Material::AlphaMode::Automatic)
    material.alpha=Material::AlphaMode(owner.material_bindings->native_reference.alpha);
  AtlasAlpha alpha;
  bool prove_mask=false;
  if(material.alpha==Material::AlphaMode::Mask){
    const auto original=maps.color.image&&material.color[3]!=0?
        constant_source_channel(*maps.color.image,3,false,work):std::optional(1.f);
    const auto exact=original?atlas_alpha(paint,packet,material.color[3]*(*original),true,work):std::nullopt;
    if(exact)alpha=*exact;
    else prove_mask=true;
  }
  const auto image=[&]{return std::make_shared<Image>(Image{r,r,std::vector<uint8_t>(padding.size()*4)});};
  const bool toon=out.material_bindings&&out.material_bindings->has_mtoon;
  const auto sample=baked_rest_normals(owner,out,cancelled);
  PaintAtlas atlas{image(),image(),{},alpha.transparent,baked_normal_atlas(paint,out,sample,padding,work,toon),true};
  if(paired)atlas.core_normal=baked_normal_atlas(paint,out,sample,padding,work,false);
  if(shade_factor)atlas.shade=image();
  const auto store=[&](size_t at,const paint_compute::Output &pixel){
    auto *rgba=atlas.color->rgba.data()+at*4;
    std::copy_n(pixel.color,4,rgba);
    if(alpha.constant)rgba[3]=255;
    std::copy_n(pixel.orm,4,atlas.orm->rgba.data()+at*4);
    if(atlas.shade)std::copy_n(pixel.emission,4,atlas.shade->rgba.data()+at*4);
    atlas.transparent|=!alpha.constant&&pixel.transparent;
  };
  const SourceMaterialRaster::Roles roles{maps.color.image?&maps.color:nullptr,
    maps.metal_rough.image?&maps.metal_rough:nullptr,nullptr,maps.occlusion.image?&maps.occlusion:nullptr};
  std::array<std::span<const std::array<float,2>>,paint_compute::SourceRoleCount> uv;
  for(size_t i=0;i<roles.size();++i)if(roles[i])uv[i]=source_texture_coordinates(paint.mesh(),maps,roles[i]->texcoord);
  if(compute_backend()!="CPU"){
    constexpr size_t working_bytes=256u*1024u*1024u;
    const size_t atlas_bytes=padding.size()*(8+(atlas.normal?4:0)+(atlas.shade?4:0)+(atlas.core_normal?4:0));
    auto device=create_source_material_raster(paint,material,roles,maps.occlusion_strength,r,
        working_bytes-atlas_bytes,cancelled,false,shade_factor,common_color);
    std::vector<uint32_t> texels;
    texels.reserve(device->capacity());
    std::vector<paint_compute::Output> output(device->capacity());
    const auto flush=[&]{
      if(texels.empty())return;
      device->read_material(texels,[&](unsigned role,std::span<SourceUvSampler::Coordinate> coordinates){
        for(size_t i=0;i<texels.size();++i){
          if((i&1023)==0)work.stop();
          const auto q=EmissionExportAccess::writable_source_uv(paint,uv[role],texels[i]);
          coordinates[i]={q[0],q[1]};
        }
      },std::span(output).first(texels.size()),cancelled);
      for(size_t i=0;i<texels.size();++i)store(texels[i],output[i]);
      texels.clear();
    };
    for(size_t at=0;at<padding.size();++at){
      if((at&1023)==0)work.stop();
      if(padding[at]!=int32_t(at))continue;
      texels.push_back(uint32_t(at));
      if(texels.size()==device->capacity())flush();
    }
    flush();
  }else{
    // Independent headless reference. Production builds use the GPU above.
    auto resolved=std::array{maps.color,maps.metal_rough,maps.emission,maps.occlusion};
    for(auto &role:resolved)role.texcoord=0;
    for(size_t at=0;at<padding.size();++at){
      if((at&1023)==0)work.stop();
      if(padding[at]!=int32_t(at))continue;
      auto source=[&](unsigned role,bool srgb){
        if(!roles[role])return std::array{1.f,1.f,1.f,1.f};
        const auto q=EmissionExportAccess::writable_source_uv(paint,uv[role],at);
        return sample_source_texture(resolved[role],q[0],q[1],srgb);
      };
      const auto [value,operations]=sample_overlay_texel_owner(packet,at,!common_color);
      work.charge(operations);
      const auto color=source(0,true),orm=source(1,false),ao=source(3,false);
      paint_compute::Output pixel;
      for(size_t k=0;k<4;++k){
        const float c=material.color[k]*color[k]*(1-value[3][0])+value[0][k];
        pixel.color[k]=unorm8(k<3?linear_to_srgb(c):c);
        if(k==3)pixel.transparent=c<.999f;
      }
      if(shade_factor){
        for(size_t k=0;k<3;++k){
          const float base=material.color[k],factor=(*shade_factor)[k];
          const float ink=base!=0?value[0][k]/base:value[0][k];
          const float shade=factor==0?0:factor*(color[k]*(1-value[3][0])+ink);
          if(shade>1.000001f)throw std::invalid_argument("Prepared MToon1 shade exceeds the portable texture range");
          pixel.emission[k]=unorm8(linear_to_srgb(shade));
        }
        pixel.emission[3]=255;
      }
      pixel.orm[0]=unorm8((1-maps.occlusion_strength*(1-ao[0]))*(1-value[1][3])+value[1][0]);
      pixel.orm[1]=unorm8(material.roughness*orm[1]*(1-value[3][2])+value[1][1]);
      pixel.orm[2]=unorm8(material.metallic*orm[2]*(1-value[3][1])+value[1][2]);
      pixel.orm[3]=255;
      store(at,pixel);
    }
  }
  for(size_t at=0;at<padding.size();++at){
    if((at&1023)==0)work.stop();
    const auto from=padding[at];
    if(from<0||size_t(from)==at)continue;
    for(auto *image:{atlas.color.get(),atlas.orm.get(),atlas.shade.get()})if(image)
      std::copy_n(image->rgba.data()+size_t(from)*4,4,image->rgba.data()+at*4);
  }
  if(prove_mask&&!certify_baked_mask(out,packet,maps,*atlas.color,material,work))
    alpha.constant=0;
  material.color={1,1,1,alpha.constant.value_or(1)};
  material.roughness=material.metallic=1;
  return atlas;
}

PaintAtlas compile_atlas(const PaintedMesh &paint,const ObjectSurface &object,const PaintOverlayPacket &packet,
    const OverlayRange &range,PaintSourceMaps &source,Material &material,ProofWork &work) {
  const auto &value=range.low;
  const bool color=range.high[3][0]!=0&&(range.varies(3,0)||range.low[0]!=range.high[0]);
  const bool orm=(range.high[3][1]!=0||range.high[3][2]!=0)&&
      (range.varies(3,1)||range.varies(3,2)||range.low[1]!=range.high[1]);
  const bool emission=range.high[3][3]!=0&&(range.varies(3,3)||range.low[2]!=range.high[2]);
  Material background;
  background.color={};
  background.roughness=background.metallic=0;
  AtlasAlpha alpha;
  if(color){
    for(unsigned c=0;c<3;++c)
      background.color[c]=atlas_background(source.color,c,true,material.color[c],value[3][0],work);
    if(material.alpha==Material::AlphaMode::Opaque)alpha.constant=1;
    else{
      background.color[3]=atlas_background(source.color,3,false,material.color[3],value[3][0],work);
      const auto exact=atlas_alpha(paint,packet,background.color[3],material.alpha==Material::AlphaMode::Mask,work);
      if(!exact)portable_required();
      alpha=*exact;
    }
    material.color={1,1,1,alpha.constant.value_or(1)};
  }else if(range.high[3][0]!=0){
    const UniformMask mask{object,material};
    fold_color(source.color,material.color,value[0],value[3][0],work,true,
               material.alpha==Material::AlphaMode::Mask?&mask:nullptr);
  }
  if(orm){
    background.roughness=atlas_background(source.metal_rough,1,false,material.roughness,value[3][2],work);
    background.metallic=atlas_background(source.metal_rough,2,false,material.metallic,value[3][1],work);
    material.roughness=material.metallic=1;
  }else if(range.high[3][1]!=0||range.high[3][2]!=0){
    fold_orm(source.metal_rough,material,value,work,true);
  }
  if(emission){
    for(unsigned c=0;c<3;++c)
      background.emissive[c]=atlas_background(source.emission,c,true,material.emissive[c],value[3][3],work);
    material.emissive={1,1,1};
  }else if(range.high[3][3]!=0){
    fold_color(source.emission,material.emissive,value[2],value[3][3],work,true);
  }
  if(std::ranges::any_of(material.emissive,[](float v){return v>1;}))portable_required();
  // Only emitted images need final byte storage. The device also produces
  // the auxiliary coverage fields for the same existing compositor kernel.
  const auto r=packet.resolution();
  const size_t pixels=size_t(r)*r;
  const size_t images=size_t(color)+size_t(orm)+size_t(emission);
  constexpr size_t maximum_bytes=256*1024*1024;
  work.charge(pixels*images);
  auto image=[&](bool enabled){
    return enabled?std::make_shared<Image>(Image{r,r,std::vector<uint8_t>(pixels*4)}):nullptr;
  };
  PaintAtlas result{image(color),image(orm),image(emission),alpha.transparent};
  const auto store=[&](size_t at,const paint_compute::Output &pixel){
    if(result.color){
      auto *rgba=result.color->rgba.data()+4*at;
      std::copy_n(pixel.color,4,rgba);
      if(alpha.constant)rgba[3]=255;
    }
    if(result.orm)std::copy_n(pixel.orm,4,result.orm->rgba.data()+4*at);
    if(result.emission)std::copy_n(pixel.emission,4,result.emission->rgba.data()+4*at);
  };
  if(compute_backend()!="CPU"){
    auto device=create_source_material_raster(paint,background,{},1,r,maximum_bytes-pixels*images*4,work.cancelled);
    std::vector<uint32_t> texels(device->capacity());
    std::vector<paint_compute::Output> output(device->capacity());
    for(size_t first=0;first<pixels;first+=device->capacity()){
      work.stop();
      const auto count=std::min(device->capacity(),pixels-first);
      for(size_t i=0;i<count;++i)texels[i]=uint32_t(first+i);
      device->read_material(std::span(texels).first(count),{},std::span(output).first(count),work.cancelled);
      for(size_t i=0;i<count;++i)store(first+i,output[i]);
    }
  }else{
    // The opt-in headless reference uses the independent scalar sampler.
    for(size_t at=0;at<pixels;++at){
      if((at&1023)==0)work.stop();
      const auto sample=sample_overlay_texel_values(packet,int(at%r),int(at/r),true);
      paint_compute::Output pixel;
      for(unsigned c=0;c<4;++c){
        const float v=background.color[c]*(1-sample[3][0])+sample[0][c];
        pixel.color[c]=unorm8(c==3?v:linear_to_srgb(v));
      }
      pixel.orm[0]=pixel.orm[3]=pixel.emission[3]=255;
      pixel.orm[1]=unorm8(background.roughness*(1-sample[3][2])+sample[1][1]);
      pixel.orm[2]=unorm8(background.metallic*(1-sample[3][1])+sample[1][2]);
      for(unsigned c=0;c<3;++c){
        const float v=background.emissive[c]*(1-sample[3][3])+sample[2][c];
        if(v>1)portable_required();
        pixel.emission[c]=unorm8(linear_to_srgb(v));
      }
      store(at,pixel);
    }
  }
  return result;
}

template<size_t N>
void fold_color(PaintSourceTexture &texture,std::array<float,N> &factor,
    const std::array<float,4> &addition,float coverage,ProofWork &work,bool rewrite,const UniformMask *mask) {
  if(std::ranges::all_of(std::span(addition).first(N),[](float value){return value==0;})){
    for(auto &value:factor)value*=1-coverage;
    return;
  }
  if(rewrite){
    std::array<UniformChannel,4> channels{};
    for(unsigned c=0;c<N;++c)channels[c]={&factor[c],coverage,addition[c]};
    fold_uniform_image(texture,channels,true,mask,work);
    return;
  }
  for(unsigned channel=0;channel<N;++channel){
    const float original=texture.image&&coverage!=1&&factor[channel]!=0
      ?constant_channel(*texture.image,channel,channel<3,work):1;
    factor[channel]=factor[channel]*original*(1-coverage)+addition[channel];
  }
  texture.image.reset();
}

void fold_orm(PaintSourceTexture &texture,Material &material,const PaintOverlayValues &value,ProofWork &work,
    bool rewrite) {
  if(rewrite&&(value[1][1]!=0||value[1][2]!=0)){
    std::array<UniformChannel,4> channels{};
    channels[1]={&material.roughness,value[3][2],value[1][1]};
    channels[2]={&material.metallic,value[3][1],value[1][2]};
    fold_uniform_image(texture,channels,false,nullptr,work);
    return;
  }
  std::array<bool,4> neutral{};
  const auto channel=[&](unsigned index,float &factor,float coverage,float addition){
    if(addition==0){factor*=1-coverage;return;}
    const float original=texture.image&&coverage!=1&&factor!=0
      ?constant_channel(*texture.image,index,false,work):1;
    factor=factor*original*(1-coverage)+addition;
    neutral[index]=true;
  };
  channel(1,material.roughness,value[3][2],value[1][1]);
  channel(2,material.metallic,value[3][1],value[1][2]);
  if(!texture.image)return;
  if(neutral[1]&&neutral[2])texture.image.reset();
  else if(neutral[1]||neutral[2]){
    work.charge(texture.image->rgba.size()/4);
    auto copy=std::make_shared<Image>(*texture.image);
    const size_t component=neutral[1]?1:2;
    for(size_t at=component;at<copy->rgba.size();at+=4){
      if((at&16383)==component)work.stop();
      copy->rgba[at]=255;
    }
    texture.image=std::move(copy);
  }
}
PaintAtlas compile_source_paint(const PaintedMesh &paint,const ObjectSurface &object,
    const PaintOverlayPacket &packet,PaintSourceMaps &sources,Material &material,
    const std::function<bool()> &cancelled,bool allow_atlas) {
  if(packet.baked()||object.mesh.uv!=paint.mesh().uv||object.mesh.indices!=paint.mesh().indices)
    portable_required();
  ProofWork work{cancelled};
  const auto range=overlay_range(paint.mesh(),packet,work,allow_atlas);
  const auto &value=range.low;
  if(range.high==PaintOverlayValues{})return {};
  if((object.material_bindings&&object.material_bindings->has_mtoon)||
      retained_mtoon(object.appearance.get())||paint.color_projection()||paint.normal_projection()||
      overlay_uses_float_emission(packet)||range.high[1][3]!=0)portable_required();
  if(value!=range.high){
    if(object.material.toon)portable_required();
    return compile_atlas(paint,object,packet,range,sources,material,work);
  }
  const bool rewrite=allow_atlas&&!object.material.toon;
  const UniformMask mask{object,material};
  fold_color(sources.color,material.color,value[0],value[3][0],work,rewrite,
             material.alpha==Material::AlphaMode::Mask?&mask:nullptr);
  fold_color(sources.emission,material.emissive,value[2],value[3][3],work,rewrite);
  if(std::ranges::any_of(material.emissive,[](float channel){return channel>1;}))portable_required();
  fold_orm(sources.metal_rough,material,value,work,rewrite);
  material.validate();
  work.stop();
  return {};
}

bool uses_coordinate(const PaintSourceMaps &source,unsigned set) {
  for(const auto *role:{&source.color,&source.metal_rough,&source.emission,&source.normal,&source.occlusion})
    if(role->image&&role->texcoord==int(set))return true;
  return false;
}

unsigned adopt_atlas_coordinates(PaintSourceMaps &source,const ObjectSurface &out,
    const std::vector<std::array<float,2>> &original_uv0,size_t maximum_bytes) {
  if(out.mesh.uv==original_uv0)return 0;
  if(source.uv1&&*source.uv1==out.mesh.uv)return 1;
  for(const auto &[set,uv]:source.extra_uv_sets)if(*uv==out.mesh.uv)return set;
  std::array<bool,8> present{};
  present[0]=true;
  present[1]=bool(source.uv1);
  for(const auto &[set,uv]:source.extra_uv_sets)present.at(set)=true;
  if(const auto &appearance=out.appearance){
    if(!appearance->asset)portable_required();
    for(const auto &primitive:appearance->asset->primitives)
      if(primitive.source_mesh==appearance->source_mesh&&primitive.source_primitive==appearance->source_primitive){
        present[1]|=!primitive.uv1.empty();
        for(const auto &[set,uv]:primitive.extra_uv_sets)present.at(set)=true;
        break;
      }
  }
  const auto first=std::find(present.begin(),present.end(),false);
  if(first==present.end()||std::find(first,present.end(),true)!=present.end())portable_required();
  const auto set=unsigned(first-present.begin());
  if(out.mesh.uv.size()>maximum_bytes/((set+1)*sizeof(std::array<float,2>)))
    throw std::length_error("Source paint atlas coordinate staging exceeds its bounded resource policy");
  auto uv=std::make_shared<const std::vector<std::array<float,2>>>(out.mesh.uv);
  if(set==1)source.uv1=std::move(uv);
  else source.extra_uv_sets.emplace(set,std::move(uv));
  return set;
}

void install_atlas(PaintSourceMaps &source,PaintAtlas atlas,const ObjectSurface &out,
    const std::vector<std::array<float,2>> &uv0,size_t maximum_bytes,bool hdr) {
  // Unbound authored accessors still belong to CreatorAppearance. Keep only
  // coordinate owners actually used by the detached material bindings here.
  if(atlas.color)source.color={};
  if(atlas.orm)source.metal_rough={};
  if(atlas.emission||hdr)source.emission={};
  if(atlas.normal)source.normal={};
  if(atlas.includes_occlusion)source.occlusion={};
  if(!source.uses_uv1())source.uv1.reset();
  std::erase_if(source.extra_uv_sets,[&](const auto &entry){return !uses_coordinate(source,entry.first);});
  if(!atlas.color&&!atlas.orm&&!atlas.emission&&!atlas.normal)return;
  const auto set=adopt_atlas_coordinates(source,out,uv0,maximum_bytes);
  const auto enable=[&](PaintSourceTexture &slot,std::shared_ptr<Image> image){
    if(!image)return;
    slot.image=std::move(image);
    slot.texcoord=int(set);
    slot.wrap_s=slot.wrap_t=33071;
    slot.min_filter=slot.mag_filter=9729;
  };
  enable(source.color,std::move(atlas.color));
  enable(source.metal_rough,std::move(atlas.orm));
  enable(source.emission,std::move(atlas.emission));
  if(atlas.normal){
    enable(source.normal,std::move(atlas.normal));
    source.normal_scale=1;
  }
  if(atlas.includes_occlusion){
    source.occlusion=source.metal_rough;
    source.occlusion_strength=1;
  }
}

PaintSourceTexture compile_source_surface(const PaintedMesh &paint,ObjectSurface &out,
    const std::function<bool()> &cancelled,SourcePaintExport mode,const SculptObject *baked_owner,
    PaintSourceTexture *core_normal=nullptr) {
  auto stop=[&]{if(cancelled&&cancelled())throw std::runtime_error("Source paint export cancelled");};
  stop();
  if(!paint.source_sampling_prepared()||!paint.valid_source_sampling_attachment())
    throw std::invalid_argument("Source paint export lost its immutable original sampling owner");
  source_paint_pairing(&paint,out.material_bindings.get(),out.appearance.get(),false);
  if(out.appearance)extra_source_uv_pair(paint,*out.appearance,cancelled);
  const auto marker=out.textures;
  if(!marker||!marker->source_only||!marker->overlay||
      marker->overlay->source_maps()!=paint.source_maps())
    throw std::invalid_argument("Source paint export requires its actual captured contribution packet");
  const auto before=paint.source_sampling_original();
  const auto vertices=paint.source_sampling_vertices();
  if(!before||vertices.size()!=out.mesh.positions.size()||out.mesh.indices!=paint.mesh().indices)
    throw std::invalid_argument("Source paint export vertex domain differs from its captured owner");
  const PaintSourceMaps empty;
  const auto &original=before->source_maps()?*before->source_maps():empty;
  const size_t arrays=1+bool(original.uv1)+original.extra_uv_sets.size();
  constexpr size_t bytes_limit=128*1024*1024;
  if(vertices.size()>2'000'000||arrays>8||vertices.size()>bytes_limit/(arrays*sizeof(std::array<float,2>)))
    throw std::length_error("Source paint export coordinate staging exceeds its bounded resource policy");
  auto remap=[&](const auto &values){
    if(values.size()!=before->mesh().positions.size())
      throw std::invalid_argument("Source paint export original coordinate domain is incomplete");
    std::vector<std::array<float,2>> result;result.reserve(vertices.size());
    for(size_t v=0;v<vertices.size();++v){if((v&1023)==0)stop();result.push_back(values.at(vertices[v]));}
    return result;
  };
  auto source=std::make_shared<PaintSourceMaps>(original);
  auto material=out.material;
  PaintAtlas atlas;
  if(baked_owner)atlas=compile_baked_hdr_atlas(*baked_owner,out,*marker->overlay,material,cancelled,
      core_normal&&out.material_bindings&&out.material_bindings->has_mtoon&&
      !paint.baked()->maps.mtoon_normal.rgba.empty());
  else if(!marker->overlay->empty()&&mode!=SourcePaintExport::AuthoredRoles)
    atlas=compile_source_paint(paint,out,*marker->overlay,*source,material,cancelled,
                               mode!=SourcePaintExport::Factors);
  if(original.uv1)source->uv1=std::make_shared<const std::vector<std::array<float,2>>>(remap(*original.uv1));
  for(auto &[set,values]:source->extra_uv_sets)
    values=std::make_shared<const std::vector<std::array<float,2>>>(remap(*values));
  auto uv0=remap(before->mesh().uv);
  const bool transparent=atlas.transparent;
  auto shade_image=std::move(atlas.shade);
  auto core_image=std::move(atlas.core_normal);
  install_atlas(*source,std::move(atlas),out,uv0,bytes_limit,mode==SourcePaintExport::StandardHdr);
  PaintSourceTexture shade;
  if(shade_image){
    shade=source->color;
    shade.image=std::move(shade_image);
  }
  if(core_image){
    *core_normal=source->normal;
    core_normal->image=std::move(core_image);
  }
  out.mesh.uv=std::move(uv0);
  // The pins and seams describe the native atlas editor.
  out.mesh.uv_pins.clear();
  out.mesh.uv_seams.clear();
  source->validate_surface(out.mesh);
  material.validate();
  auto textures=std::make_shared<TextureMaps>();
  textures->source_only=true;
  textures->source_maps=std::move(source);
  textures->transparent=marker->transparent||transparent||
      (material.color[3]!=out.material.color[3]&&out.material.color[3]<1);
  out.material=std::move(material);
  out.textures=std::move(textures);
  stop();
  return shade;
}
} // namespace

static std::pair<Vrm1PaintedColorResponse,std::array<double,4>> fit_vrm1_base_expression(
    const SculptObject &owner,const PaintSourceTexture &background,const PaintOverlayPacket &packet,
    const Vrm1BaseColorRange &range,double projection_error,Image &texture,size_t max_bytes,ProofWork &work){
  using Coefficients=SourceMaterialRaster::ColorCoefficients;
  const auto &paint=*owner.painted;
  const unsigned resolution=paint.resolution();
  const size_t pixels=size_t(resolution)*resolution;
  if(pixels>max_bytes/(sizeof(Coefficients)+1))
    throw std::length_error("VRM1 base expression coefficients exceed working storage");
  max_bytes-=pixels*(sizeof(Coefficients)+1);
  work.charge(pixels*18);
  std::vector<uint8_t> reached(pixels);
  for(size_t face=0;face<paint.mesh().indices.size();face+=3)
    visit_triangle_footprint(paint.mesh(),face,int(resolution),work,[&](size_t at){
      reached[at]=1;
      return true;
    });
  std::vector<Coefficients> coefficients(pixels);
  const auto background_at=[&](size_t at,unsigned channel){
    if(!background.image)return 1.;
    const auto &image=*background.image;
    const auto byte=image.rgba[4*(image.width==1?0:at)+channel];
    return channel==3?double(byte)/255:double(overlay_linear_byte(byte));
  };
  if(compute_backend()!="CPU"){
    auto device=create_source_material_raster(paint,owner.material,{background.image?&background:nullptr,nullptr,nullptr,nullptr},
        1,resolution,max_bytes,work.cancelled,false,{},true,true);
    const size_t batch=device->capacity();
    std::vector<uint32_t> texels(batch);
    for(size_t first=0;first<pixels;first+=batch){
      work.stop();
      const auto count=std::min(batch,pixels-first);
      std::iota(texels.begin(),texels.begin()+count,uint32_t(first));
      device->read_base_color(std::span(texels).first(count),[&](unsigned,std::span<SourceUvSampler::Coordinate> coordinates){
        for(size_t i=0;i<count;++i){
          const auto at=first+i;
          coordinates[i]={(float(at%resolution)+.5f)/resolution,(float(at/resolution)+.5f)/resolution};
        }
      },std::span(coefficients).subspan(first,count),work.cancelled);
    }
  }else{
    const auto &padding=*packet.padding();
    for(size_t at=0;at<pixels;++at){
      if(at%resolution==0)work.stop();
      const auto sample=padding[at]<0?PaintOverlayTexel{}:sample_overlay_texel_owner(packet,size_t(padding[at]),true);
      work.charge(sample.work);
      auto &value=coefficients[at];
      value.coverage=sample.values[3][0];
      for(unsigned k=0;k<4;++k){
        value.source[k]=float(background_at(at,k))*(1-value.coverage);
        value.paint[k]=sample.values[0][k];
      }
    }
  }

  Vrm1PaintedColorResponse response{owner.material.color};
  std::array<double,4> bounds{};
  for(unsigned k=0;k<4;++k){
    const double low=range.minimum[k],high=range.maximum[k];
    if(low==high)continue;
    if(!std::isfinite(low)||!std::isfinite(high)||low<0||(k==3&&high>1))
      throw Vrm1IndependentColorRequired("varying color expressions exceed the finite unclamped base-color range");
    const double pivot=std::midpoint(low,high);
    const auto reference=[&](size_t at,double factor){
      return factor*coefficients[at].source[k]+coefficients[at].paint[k];
    };
    double peak=0,covariance=0;
    for(size_t y=0;y<resolution;++y){
      work.stop();
      for(size_t x=0;x<resolution;++x){
        const auto at=y*resolution+x;
        if(reached[at])peak=std::max(peak,reference(at,pivot));
        if(!x||!y)continue;
        const std::array corners{at-resolution-1,at-resolution,at-1,at};
        if(std::ranges::none_of(corners,[&](auto i){return reached[i]!=0;}))continue;
        const auto [lo,hi]=std::ranges::minmax_element(corners,{},[&](auto i){return background_at(i,k);});
        const auto [first,last]=std::ranges::minmax_element(corners,{},[&](auto i){return coefficients[i].coverage;});
        covariance=std::max(covariance,(background_at(*hi,k)-background_at(*lo,k))*
            (coefficients[*last].coverage-coefficients[*first].coverage)*.25);
      }
    }
    if(peak==0)continue;
    // Match the two endpoints of the whole expression weight box. At each
    // quantized knot, both inequalities are linear in the one response slope.
    // The image remains stationary while its factor follows the authored delta.
    const double filtering=high*(projection_error+covariance);
    const double rounding=16*std::numeric_limits<float>::epsilon()*(double(range.bindings)+4)*(1+high);
    const double tolerance=3./255.-filtering-rounding;
    if(tolerance<=0||peak>1)
      throw Vrm1IndependentColorRequired("varying color expressions exceed the portable base-color interpolation budget");
    double lower=0,upper=std::min(1/(pivot-low),(1/peak-1)/(high-pivot));
    double cross=0,norm=0;
    const auto decoded=[&](size_t at){
      const auto byte=texture.rgba[4*at+k];
      return k==3?double(byte)/255:double(overlay_linear_byte(byte));
    };
    for(size_t at=0;at<pixels;++at){
      if(at%resolution==0)work.stop();
      if(!reached[at]){
        texture.rgba[4*at+k]=0;
        continue;
      }
      const auto normalized=float(reference(at,pivot)/peak);
      texture.rgba[4*at+k]=unorm8(k==3?normalized:linear_to_srgb(normalized));
      const auto encoded=peak*decoded(at);
      cross+=encoded*coefficients[at].source[k];
      norm+=encoded*encoded;
      for(double weight:{low,high}){
        const auto intercept=encoded-reference(at,weight);
        const auto coefficient=(weight-pivot)*encoded;
        if(coefficient==0){
          if(std::abs(intercept)>tolerance)lower=std::numeric_limits<double>::infinity();
          continue;
        }
        const auto a=(-tolerance-intercept)/coefficient,b=(tolerance-intercept)/coefficient;
        lower=std::max(lower,std::min(a,b));
        upper=std::min(upper,std::max(a,b));
      }
    }
    if(lower>upper)
      throw Vrm1IndependentColorRequired("varying color expressions cannot share one base texture within the interpolation budget");
    const double slope=peak*std::clamp(norm==0?0.:cross/norm,lower,upper);
    response.neutral[k]=float(std::clamp(peak+slope*(response.initial[k]-pivot),0.,1.));
    response.slope[k]=slope;
    double maximum=0;
    for(const double weight:{low,high}){
      const double factor=response.neutral[k]+slope*(weight-response.initial[k]);
      if(factor< -1e-7||factor>1+1e-7)
        throw Vrm1IndependentColorRequired("varying color expressions exceed the portable unit factor range");
      for(size_t at=0;at<pixels;++at){
        if(at%resolution==0)work.stop();
        if(reached[at])maximum=std::max(maximum,std::abs(decoded(at)*factor-reference(at,weight)));
      }
    }
    // Interpolating knot errors is conservative. The covariance term bounds
    // the difference between filtering the product and the two native fields.
    bounds[k]=maximum+filtering+rounding;
    if(bounds[k]>3./255.)
      throw Vrm1IndependentColorRequired("varying color expressions exceed the certified base-color error limit");
  }
  return {response,bounds};
}

Vrm1PaintedColor compile_vrm1_painted_color(const SculptObject &owner,const ObjectSurface &surface,
    const std::optional<PreparedVrm1Uv> &uv,MToonAlpha alpha_mode,float cutoff,
    const std::optional<Vrm1BaseColorRange> &expression,
    size_t max_bytes,const std::function<bool()> &cancelled){
  const auto &paint=*owner.painted;
  const auto &binding=*owner.material_bindings;
  const auto &params=binding.material.parameters;
  const auto &source=surface.textures->source_maps->color;
  const unsigned resolution=paint.resolution();
  const size_t pixels=size_t(resolution)*resolution;
  const bool opaque=alpha_mode==MToonAlpha::Opaque;
  const unsigned components=opaque?3:4;
  const bool shared_shade=mtoon_shared_shade(binding);
  const auto factors=mtoon_bake_shade_factors(binding,owner.material.color);
  const std::optional shade_factor=shared_shade?std::optional{factors.atlas}:std::nullopt;
  if(params.scroll!=std::array<float,2>{}||params.rotation_speed!=0)
    throw std::invalid_argument("VRM1 painted base color needs a stationary material UV animation");
  ProofWork work{cancelled};
  work.charge(pixels*(shared_shade?16:10));
  const auto reserve=[&](size_t bytes){
    if(bytes>max_bytes)throw std::length_error("VRM1 painted base color exceeds its working budget");
    max_bytes-=bytes;
  };
  const auto atlas=[&]{
    reserve(pixels*4);
    return std::make_shared<Image>(Image{resolution,resolution,std::vector<uint8_t>(pixels*4,255)});
  };
  auto base=atlas();
  auto shade=shared_shade?atlas():nullptr;
  PaintSourceTexture background;
  background.wrap_s=background.wrap_t=33071;
  background.min_filter=background.mag_filter=9729;
  double projection_error=0;
  if(source.image){
    std::array<uint8_t,4> constant{255,255,255,255};
    bool varying=false;
    for(unsigned k=0;k<components;++k){
      const bool active=owner.material.color[k]!=0||(shared_shade&&k<3)||
          (expression&&expression->maximum[k]!=0);
      if(active&&!constant_source_channel(*source.image,k,k<3,work))varying=true;
      if(active)constant[k]=source.image->rgba[k];
    }
    if(varying){
      const auto &slot=binding.material.textures[size_t(MToonSlot::Base)];
      if(source.min_filter!=9729||source.mag_filter!=9729||
         (uv&&(uv->scale!=slot.scale||uv->offset!=slot.offset||
             std::ranges::any_of(uv->invariant,std::identity{}))))
        throw Vrm1IndependentColorRequired("VRM1 painted base color needs stationary linear sampling of its varying source");
      auto projected=atlas();
      projection_error=project_vrm1_color_source(owner,source,*projected,opaque,reserve,cancelled);
      background.image=std::move(projected);
    }else{
      background.image=std::make_shared<Image>(Image{1,1,{constant.begin(),constant.end()}});
    }
  }
  const auto packet=PaintOverlayFactory::capture(paint,cancelled);
  reserve(packet->storage_bytes());
  const bool gpu=compute_backend()!="CPU";
  if(gpu){
    auto material=owner.material;
    material.emissive={};
    auto device=create_source_material_raster(paint,material,{background.image?&background:nullptr,nullptr,nullptr,nullptr},
        1,resolution,max_bytes,cancelled,false,shade_factor);
    const size_t batch=device->capacity();
    std::vector<uint32_t> texels(batch);
    std::vector<paint_compute::Output> encoded(batch);
    for(size_t first=0;first<pixels;first+=batch){
      work.stop();
      const auto count=std::min(batch,pixels-first);
      std::iota(texels.begin(),texels.begin()+count,uint32_t(first));
      device->read_material(std::span(texels).first(count),[&](unsigned,std::span<SourceUvSampler::Coordinate> coordinates){
        for(size_t i=0;i<count;++i){
          const auto at=first+i;
          coordinates[i]={(float(at%resolution)+.5f)/resolution,(float(at/resolution)+.5f)/resolution};
        }
      },std::span(encoded).first(count),cancelled);
      for(size_t i=0;i<count;++i){
        std::copy_n(encoded[i].color,components,base->rgba.data()+4*(first+i));
        if(shade)std::copy_n(encoded[i].emission,3,shade->rgba.data()+4*(first+i));
      }
    }
  }
  // Bound both native products against the decoded, linearly filtered output.
  // Separate coverage filtering leaves only the background/coverage covariance.
  struct Knot {std::array<double,7> background,error;double coverage;};
  const unsigned channels=components+(shared_shade?3:0);
  reserve(2*size_t(resolution)*sizeof(Knot));
  std::vector<Knot> previous(resolution),row(resolution);
  const auto &padding=*packet->padding();
  const auto linear=[](auto byte,unsigned k){return k==3?double(byte)/255:double(overlay_linear_byte(byte));};
  std::array<double,7> error{};
  for(size_t y=0;y<resolution;++y){
    work.stop();
    for(size_t x=0;x<resolution;++x){
      const auto at=y*resolution+x;
      const auto sample=padding[at]<0?PaintOverlayTexel{}:sample_overlay_texel_owner(*packet,size_t(padding[at]),true);
      work.charge(sample.work);
      auto &current=row[x];
      current.coverage=sample.values[3][0];
      for(unsigned c=0;c<channels;++c){
        const bool on_shade=c>=components;
        const unsigned k=on_shade?c-components:c;
        const auto factor=owner.material.color[k];
        const auto background_texel=background.image&&background.image->width!=1?at:0;
        const auto sampled=background.image?linear(background.image->rgba[background_texel*4+k],k):1.;
        current.background[c]=sampled*(on_shade?factors.atlas[k]:factor);
        const auto addition=sample.values[0][k]*(on_shade?factors.atlas[k]/(factor!=0?factor:1.f):1.);
        const auto resolved=current.background[c]*(1-current.coverage)+addition;
        if(resolved>1.000001)
          throw std::invalid_argument("VRM1 painted material exceeds the portable color range");
        auto &byte=(on_shade?shade:base)->rgba[4*at+k];
        if(!gpu)byte=unorm8(k==3?float(resolved):linear_to_srgb(float(resolved)));
        current.error[c]=std::abs(linear(byte,k)-resolved);
        error[c]=std::max(error[c],current.error[c]);
      }
      if(!x||!y)continue;
      const std::array cell{&previous[x-1],&previous[x],&row[x-1],&current};
      const auto [min_coverage,max_coverage]=std::ranges::minmax_element(cell,{},[](auto *k){return k->coverage;});
      const auto range=(*max_coverage)->coverage-(*min_coverage)->coverage;
      for(unsigned c=0;c<channels;++c){
        const auto [lo,hi]=std::ranges::minmax_element(cell,{},[&](auto *k){return k->background[c];});
        double knot_error=0;
        for(const auto *k:cell)knot_error=std::max(knot_error,k->error[c]);
        error[c]=std::max(error[c],knot_error+range*((*hi)->background[c]-(*lo)->background[c])*.25);
      }
    }
    row.swap(previous);
  }
  double bound=projection_error+*std::ranges::max_element(error);
  if(bound>3./255.)
    throw std::invalid_argument("VRM1 painted base color exceeds its continuous interpolation error budget");
  std::optional<Vrm1PaintedColorResponse> response;
  std::array<double,4> animated_error{};
  if(expression){
    auto fitted=fit_vrm1_base_expression(owner,background,*packet,*expression,projection_error,*base,max_bytes,work);
    response=fitted.first;
    animated_error=fitted.second;
    bound=std::max(bound,*std::ranges::max_element(animated_error));
  }
  if(alpha_mode==MToonAlpha::Mask&&cutoff>0){
    const auto colors=current_vertex_colors(surface,cancelled);
    const auto alpha_error=std::max(projection_error+error[3],animated_error[3])+1e-6;
    std::array<double,2> alpha_factor{1,1};
    if(response)for(unsigned i=0;i<2;++i){
      const auto authored=i==0?expression->minimum[3]:expression->maximum[3];
      alpha_factor[i]=response->neutral[3]+response->slope[3]*(authored-response->initial[3]);
    }
    for(size_t face=0;face<paint.mesh().indices.size();face+=3){
      double low=1,high=0;
      bool reached=false;
      visit_triangle_footprint(paint.mesh(),face,int(resolution),work,[&](size_t at){
        const double alpha=base->rgba[4*at+3]/255.;
        low=std::min(low,alpha);high=std::max(high,alpha);
        reached=true;
        return true;
      });
      double vertex_low=1,vertex_high=1;
      if(!colors.empty()){
        vertex_high=0;
        for(unsigned k=0;k<3;++k){
          const auto alpha=colors.at(surface.mesh.indices.at(face+k))[3];
          vertex_low=std::min(vertex_low,double(alpha));vertex_high=std::max(vertex_high,double(alpha));
        }
      }
      const auto stable=[&](double a,double b){
        return (low*alpha_factor[0]-alpha_error)*a>=cutoff||(high*alpha_factor[1]+alpha_error)*b<cutoff;
      };
      if(!reached||!stable(1,1)||!stable(vertex_low,vertex_high))
        throw std::invalid_argument("VRM1 painted base alpha cannot certify its original mask threshold");
    }
  }
  auto color_view=background,shade_view=background;
  color_view.image=std::move(base);shade_view.image=std::move(shade);
  return {std::move(color_view),std::move(shade_view),factors.atlas,bound,response};
}

Vrm1PaintedOrm compile_vrm1_painted_orm(const SculptObject &owner,const PaintSourceTexture &source,
    const std::optional<PreparedVrm1Uv> &uv,size_t max_bytes,const std::function<bool()> &cancelled){
  const auto &paint=*owner.painted;
  const auto r=paint.resolution();
  const size_t pixels=size_t(r)*r;
  auto material=owner.material;
  material.color={};
  material.emissive={};
  const std::array factors{material.roughness,material.metallic};
  ProofWork work{cancelled};
  work.charge(pixels*6);
  const auto reserve=[&](size_t n){
    if(n>max_bytes)throw std::length_error("VRM1 metallic/roughness atlas exceeds its working budget");
    max_bytes-=n;
  };
  reserve(pixels*4);
  auto output=std::make_shared<Image>(Image{r,r,std::vector<uint8_t>(pixels*4,255)});
  PaintSourceTexture background;
  background.wrap_s=background.wrap_t=33071;
  background.min_filter=background.mag_filter=9729;
  double source_error=0;
  if(source.image){
    const auto &image=*source.image;
    const bool varying=(factors[0]!=0&&!constant_source_channel(image,1,false,work))||
                       (factors[1]!=0&&!constant_source_channel(image,2,false,work));
    if(varying){
      const auto &appearance=*owner.appearance;
      const auto &transform=appearance.asset->materials.at(size_t(appearance.material)).metal_rough_transform;
      if(source.min_filter!=9729||source.mag_filter!=9729||
         (uv&&(uv->scale!=transform.scale||uv->offset!=transform.offset||
             std::ranges::any_of(uv->invariant,std::identity{}))))
        throw std::invalid_argument("VRM1 painted metallic/roughness needs stationary linear sampling of its varying source");
      reserve(pixels*4);
      auto projected=std::make_shared<Image>(Image{r,r,std::vector<uint8_t>(pixels*4,255)});
      source_error=project_vrm1_orm_source(owner,source,*projected,reserve,cancelled)*
          std::max(factors[0],factors[1]);
      background.image=std::move(projected);
    }else{
      material.roughness*=image.rgba.at(1)/255.f;
      material.metallic*=image.rgba.at(2)/255.f;
    }
  }
  const std::array atlas_factors{material.roughness,material.metallic};
  const auto packet=PaintOverlayFactory::capture(paint,cancelled);
  reserve(packet->storage_bytes());
  const auto value_at=[&](size_t at){
    const auto &padding=*packet->padding();
    if(padding[at]<0)return PaintOverlayValues{};
    const auto sample=sample_overlay_texel_owner(*packet,size_t(padding[at]),true);
    work.charge(sample.work);
    return sample.values;
  };
  const auto base_at=[&](size_t at,size_t k){
    return atlas_factors[k]*(background.image?background.image->rgba[at*4+1+k]/255.:1.);
  };
  const bool gpu=compute_backend()!="CPU";
  if(gpu){
    auto device=create_source_material_raster(paint,material,{nullptr,background.image?&background:nullptr,nullptr,nullptr},
        1,r,max_bytes,cancelled,false);
    const size_t batch=device->capacity();
    std::vector<uint32_t> indices(batch);
    std::vector<paint_compute::Output> encoded(batch);
    for(size_t first=0;first<pixels;first+=batch){
      work.stop();
      const auto count=std::min(batch,pixels-first);
      std::iota(indices.begin(),indices.begin()+count,uint32_t(first));
      device->read_material(std::span(indices).first(count),[&](unsigned,std::span<SourceUvSampler::Coordinate> coordinates){
        for(size_t i=0;i<count;++i){
          const auto at=first+i;
          coordinates[i]={(float(at%r)+.5f)/r,(float(at/r)+.5f)/r};
        }
      },std::span(encoded).first(count),cancelled);
      for(size_t i=0;i<count;++i)std::copy_n(encoded[i].orm,4,output->rgba.data()+4*(first+i));
    }
  }
  // The authored background and paint coverage are independently bilinear
  // over the writable grid. Compare the knot products and bound covariance
  // inside each cell, then include the source-to-grid interpolation error.
  struct Knot {std::array<double,2> base,coverage,error;};
  reserve(2*size_t(r)*sizeof(Knot));
  std::vector<Knot> previous(r),row(r);
  double composition_error=0;
  for(size_t y=0;y<r;++y){
    work.stop();
    for(size_t x=0;x<r;++x){
      const auto at=y*r+x;
      const auto value=value_at(at);
      auto &current=row[x];
      for(size_t k=0;k<2;++k){
        current.base[k]=base_at(at,k);
        current.coverage[k]=value[3][2-k];
        const auto radiance=current.base[k]*(1-current.coverage[k])+value[1][1+k];
        auto &byte=output->rgba[at*4+1+k];
        if(!gpu)byte=unorm8(float(radiance));
        current.error[k]=std::abs(byte/255.-radiance);
        composition_error=std::max(composition_error,current.error[k]);
      }
      if(!x||!y)continue;
      const std::array cell{&previous[x-1],&previous[x],&row[x-1],&current};
      for(size_t k=0;k<2;++k){
        double base_min=1,base_max=0,cov_min=1,cov_max=0,knot_error=0;
        for(const auto *knot:cell){
          base_min=std::min(base_min,knot->base[k]);base_max=std::max(base_max,knot->base[k]);
          cov_min=std::min(cov_min,knot->coverage[k]);cov_max=std::max(cov_max,knot->coverage[k]);
          knot_error=std::max(knot_error,knot->error[k]);
        }
        composition_error=std::max(composition_error,knot_error+(base_max-base_min)*(cov_max-cov_min)*.25);
      }
    }
    row.swap(previous);
  }
  const double bound=source_error+composition_error;
  if(bound>3./255.)
    throw std::invalid_argument("VRM1 painted metallic/roughness exceeds its continuous interpolation error budget");
  background.image=std::move(output);
  return {std::move(background),bound};
}

bool prepared_mtoon_back_surface(const SculptObject &object) {
  if(!object.painted||!object.painted->baked()||!object.painted->baked()->maps.mtoon_back_normal||
     !object.material_bindings||!object.material_bindings->has_mtoon)return false;
  const auto &binding=*object.material_bindings;
  return object.material.double_sided!=binding.native_reference.double_sided?object.material.double_sided:
      binding.material.parameters.cull==MToonCull::Off;
}

void source_paint_export(const PaintedMesh &paint,ObjectSurface &out,
    const std::function<bool()> &cancelled,SourcePaintExport mode) {
  compile_source_surface(paint,out,cancelled,mode,nullptr);
}

PaintSourceTexture source_baked_hdr_export(const SculptObject &owner,ObjectSurface &out,
    const std::function<bool()> &cancelled,PaintSourceTexture *core_normal) {
  const auto &paint=owner.painted;
  auto marker=source_baked_preview(owner,cancelled);
  if(!paint||!marker||!source_baked_preview_metadata(*marker)||
     !paint->source_maps()||marker->overlay->source_baked_geometry()!=paint->mesh_owner()||
     out.material.emissive!=std::array<float,3>{})
    throw std::invalid_argument("Prepared HDR Bake requires its actual non-emission material view");
  out.textures=std::move(marker);
  if(owner.material_bindings&&owner.material_bindings->has_mtoon)validate_baked_mtoon_color(owner);
  prepare_baked_export_frame(owner,out,cancelled);
  return compile_source_surface(*paint,out,cancelled,SourcePaintExport::StandardHdr,&owner,core_normal);
}

void prepared_bake_hdr_export(const SculptObject &owner,ObjectSurface &out,EmissionExportImage &entry,
                              const std::function<bool()> &cancelled) {
  const auto &paint=*owner.painted;
  const auto &binding=*owner.material_bindings;
  source_paint_pairing(&paint,&binding,owner.appearance.get(),true);
  if(!prepared_original_bake(&paint,&binding,owner.appearance.get())||
     !paint.source_maps()||out.material.emissive!=std::array<float,3>{})
    throw std::invalid_argument("Prepared color Bake requires its own material, geometry and resolved color field");
  prepare_baked_export_frame(owner,out,cancelled);
  auto maps=std::make_shared<TextureMaps>(*EmissionExportAccess::other_channels(paint,out.material,cancelled));
  auto sources=std::make_shared<PaintSourceMaps>(*paint.source_maps());
  const auto portable_texture=[](std::shared_ptr<const Image> image) {
    PaintSourceTexture view;
    view.image=std::move(image);
    view.wrap_s=view.wrap_t=33071;
    view.min_filter=view.mag_filter=9729;
    return view;
  };
  ProofWork work{cancelled};
  const auto padding=EmissionExportAccess::writable_padding(paint);
  if(binding.has_mtoon){
    const auto &typed=binding.material;
    const auto &slot=typed.textures[size_t(MToonSlot::Base)];
    const auto &base=binding.roles[size_t(MToonSlot::Base)];
    const auto &source=sources->color;
    if(typed.version()!=MToonVersion::V1||typed.parameters.base_color!=binding.native_reference.color||
       bool(base.image)!=bool(source.image)||
       (base.image&&(source.texcoord!=0||mtoon_coordinate(slot)!=0||
        base.wrap_s!=source.wrap_s||base.wrap_t!=source.wrap_t||
        base.min_filter!=source.min_filter||base.mag_filter!=source.mag_filter||
        base.image->width!=source.image->width||base.image->height!=source.image->height||
        base.image->rgba!=source.image->rgba)))
      throw std::invalid_argument("Prepared MToon1 color Bake requires its shared glTF base role on the writable atlas");
    const bool shared_shade=mtoon_shared_shade(binding);
    const bool back=prepared_mtoon_back_surface(owner);
    const auto sample=shared_shade&&!back?SourceBakeNormalResolver{}:baked_rest_normals(owner,out,cancelled);
    if(shared_shade){
      auto material=out.material;
      // Shade needs the common contribution, independent of the resolved
      // PBR vertex tint. Alpha still comes from the exact native composite.
      material.alpha=Material::AlphaMode::Opaque;
      auto packet=PaintOverlayFactory::capture_paired_bake(paint,paint.normal_projection(),cancelled);
      const auto factors=entry.authored_mtoon?
          std::optional{mtoon_bake_shade_factors(binding,material.color).atlas}:std::nullopt;
      auto atlas=compile_baked_hdr_atlas(owner,out,*packet,material,cancelled,true,true,factors);
      sources->normal=portable_texture(std::move(atlas.core_normal));
      entry.prepared_mtoon_normal=portable_texture(std::move(atlas.normal));
      entry.prepared_mtoon_shade=portable_texture(std::move(atlas.shade));
    }else{
      entry.prepared_mtoon_normal=portable_texture(baked_normal_atlas(paint,out,sample,padding,work,true));
      sources->normal=portable_texture(baked_normal_atlas(paint,out,sample,padding,work,false));
    }
    if(back){
      entry.prepared_mtoon_back_normal=portable_texture(baked_normal_atlas(paint,out,sample,padding,work,true,true));
    }
    entry.prepared_core_normal=sources->normal;
    entry.prepared_mtoon_color=portable_texture(std::shared_ptr<const Image>(maps,&maps->color));
  }else{
    const auto sample=baked_rest_normals(owner,out,cancelled);
    sources->normal=portable_texture(baked_normal_atlas(paint,out,sample,padding,work,false));
  }
  sources->normal_scale=1;
  sources->emission={};
  maps->source_maps=std::move(sources);
  maps->normal={};maps->mtoon_normal={};maps->baked_normal={};maps->baked_coverage={};
  maps->baked_base.reset();
  maps->mtoon_back_normal.reset();
  if(maps->normal_projection){
    // The emitted images use the portable tangent frame. The native recipe
    // stays on the exact project embedded in the package.
    auto material=std::make_shared<SourceMaterialBindings>(*out.material_bindings);
    material->normal_preparation.reset();
    out.material_bindings=std::move(material);
    maps->normal_projection.reset();
  }
  out.textures=std::move(maps);
  work.stop();
}

PreparedBaseColor prepare_baked_base_color_expression(const SculptObject &owner,const Image &neutral_atlas,
    std::array<float,4> initial,std::array<bool,4> animated,std::optional<BaseColorMaskRange> mask,
    const std::function<bool()> &cancelled){
  if(!prepared_original_bake(owner.painted.get(),owner.material_bindings.get(),owner.appearance.get())||
     !owner.painted->source_maps())
    throw std::invalid_argument("VRM1 base expressions need the actual prepared Bake and source atlas");
  PreparedBaseColor result;
  result.initial=initial;
  if(std::ranges::none_of(animated,std::identity{}))return result;
  const auto &paint=*owner.painted;
  const auto &base=paint.source_maps()->color;
  const uint32_t resolution=paint.resolution();
  const auto padding=EmissionExportAccess::writable_padding(paint);
  if(neutral_atlas.width!=resolution||neutral_atlas.height!=resolution||neutral_atlas.rgba.size()!=padding.size()*4)
    throw std::invalid_argument("VRM1 base expression lost the original compiled atlas");
  ProofWork work{cancelled};
  work.charge(padding.size()*8);
  using Coefficients=SourceMaterialRaster::ColorCoefficients;
  const auto uv=base.image?source_texture_coordinates(paint.mesh(),*paint.source_maps(),base.texcoord):
                           std::span<const std::array<float,2>>{};
  std::unique_ptr<SourceMaterialRaster> device;
  std::vector<uint32_t> texels;
  std::vector<Coefficients> field;
  std::shared_ptr<const PaintOverlayPacket> packet;
  if(compute_backend()!="CPU"){
    constexpr size_t budget=256*1024*1024;
    device=create_source_material_raster(paint,owner.material,{base.image?&base:nullptr,nullptr,nullptr,nullptr},
        1,resolution,budget-neutral_atlas.rgba.size(),cancelled,false,{},true,true);
    texels.reserve(device->capacity());
    field.resize(device->capacity());
  }else packet=PaintOverlayFactory::capture_paired_bake(paint,paint.normal_projection(),cancelled);
  const auto visit=[&](const auto &accept){
    if(device){
      const auto flush=[&]{
        if(texels.empty())return;
        device->read_base_color(texels,[&](unsigned,std::span<SourceUvSampler::Coordinate> coordinates){
          for(size_t i=0;i<texels.size();++i){
            if((i&1023)==0)work.stop();
            const auto coordinate=EmissionExportAccess::writable_source_uv(paint,uv,texels[i]);
            coordinates[i]={coordinate[0],coordinate[1]};
          }
        },std::span(field).first(texels.size()),cancelled);
        for(size_t i=0;i<texels.size();++i)accept(texels[i],field[i]);
        texels.clear();
      };
      for(size_t at=0;at<padding.size();++at){
        if((at&1023)==0)work.stop();
        if(padding[at]!=int32_t(at))continue;
        texels.push_back(uint32_t(at));
        if(texels.size()==device->capacity())flush();
      }
      flush();
      return;
    }
    // Independent numerical oracle for the explicit headless test build.
    auto sampled=base;sampled.texcoord=0;
    for(size_t at=0;at<padding.size();++at){
      if((at&1023)==0)work.stop();
      if(padding[at]!=int32_t(at))continue;
      auto source=std::array{1.f,1.f,1.f,1.f};
      if(base.image){
        const auto coordinate=EmissionExportAccess::writable_source_uv(paint,uv,at);
        source=sample_source_texture(sampled,coordinate[0],coordinate[1],true);
      }
      const auto [overlay,operations]=sample_overlay_texel_owner(*packet,at,false);
      work.charge(operations);
      Coefficients value;
      value.coverage=overlay[3][0];
      for(size_t k=0;k<4;++k){
        value.source[k]=source[k]*(1-overlay[3][0]);
        value.paint[k]=overlay[0][k];
      }
      accept(at,value);
    }
  };
  std::array<PortableExpressionBasis,4> basis{};
  visit([&](size_t,const Coefficients &value){
    for(size_t k=0;k<4;++k)if(animated[k]&&!basis[k].include(value.source[k],value.paint[k]))
      throw std::invalid_argument("VRM1 Bake base expression needs independent painted and responsive textures");
  });
  for(size_t k=0;k<4;++k){
    const auto &channel=basis[k];
    if(channel.maximum_source==0)continue;
    result.response[k]=channel.maximum_source;
    const double factor=double(channel.maximum_source)*(initial[k]+double(channel.sample_fixed)/channel.sample_source);
    if(!std::isfinite(factor)||factor<0||factor>1+4*std::numeric_limits<float>::epsilon())
      throw std::invalid_argument("VRM1 Bake expression base factor exceeds the glTF unit interval");
    result.neutral[k]=float(std::min(1.,factor));
  }
  if(std::ranges::none_of(result.response,[](float value){return value!=0;}))return result;
  auto atlas=std::make_shared<Image>(neutral_atlas);
  double alpha_min=1,alpha_max=0;
  visit([&](size_t at,const Coefficients &value){
    for(size_t k=0;k<4;++k)if(result.response[k]!=0){
      const float coefficient=value.source[k]/result.response[k];
      atlas->rgba[4*at+k]=unorm8(k==3?coefficient:linear_to_srgb(coefficient));
    }
    if(mask&&result.response[3]!=0){
      const double a0=value.paint[3]+double(value.source[3])*mask->minimum_factor;
      const double a1=value.paint[3]+double(value.source[3])*mask->maximum_factor;
      const double decoded=atlas->rgba[4*at+3]/255.;
      const double b0=decoded*(result.neutral[3]+result.response[3]*(mask->minimum_factor-initial[3]));
      const double b1=decoded*(result.neutral[3]+result.response[3]*(mask->maximum_factor-initial[3]));
      alpha_min=std::min({alpha_min,a0,b0});
      alpha_max=std::max({alpha_max,a1,b1});
    }
  });
  for(size_t at=0;at<padding.size();++at){
    if((at&1023)==0)work.stop();
    const int32_t from=padding[at];
    if(from==int32_t(at))continue;
    for(size_t k=0;k<4;++k)if(result.response[k]!=0)
      atlas->rgba[4*at+k]=from>=0?atlas->rgba[4*size_t(from)+k]:0;
    if(from<0)alpha_min=0;
  }
  if(mask&&result.response[3]!=0){
    // Constant source alpha makes the unquantized alpha affine within each
    // native filter cell. Compare both ranges over the whole weight box.
    const auto uniform=!base.image||constant_source_channel(*base.image,3,false,work).has_value();
    constexpr double margin=1e-5;
    if(!uniform||(alpha_min<mask->cutoff+margin&&alpha_max>=mask->cutoff-margin))
      throw std::invalid_argument("VRM1 Bake alpha expression changes or approaches its mask threshold");
  }
  result.atlas=std::move(atlas);
  return result;
}
void require_prepared_vrm1_uv_sources(const SculptObject &owner,const nlohmann::json &original,
    const PreparedVrm1Uv &uv,const std::function<bool()> &cancelled){
  if(!prepared_original_bake(owner.painted.get(),owner.material_bindings.get(),owner.appearance.get())||
     !owner.material_bindings->uv_origin->material)
    throw std::invalid_argument("VRM1 UV expressions need their exact prepared Bake and original MToon owners");
  ProofWork work{cancelled};
  const auto &paint=*owner.painted;
  const auto &binding=*owner.material_bindings;
  const auto &original_binding=*binding.uv_origin;
  const auto &material=binding.material.parameters;
  const PaintSourceMaps empty_maps;
  const auto &source_maps=original_binding.paint->source_maps();
  const auto &maps=source_maps?*source_maps:empty_maps;
  const auto &bake=*paint.baked();
  const auto padding=EmissionExportAccess::writable_padding(paint);
  work.charge(padding.size());
  bool covered=true,emission_covered=true;
  for(size_t at=0;at<padding.size();++at){
    if((at&1023)==0)work.stop();
    const auto texel=padding[at];
    if(texel<0){covered=emission_covered=false;break;}
    covered&=bake.coverage.at(texel)==255;
    emission_covered&=bake.emission_field?bake.emission_field->texel(texel).coverage==1:bake.coverage.at(texel)==255;
    if(!covered&&!emission_covered)break;
  }
  using Active=std::array<bool,4>;
  Active base{},shade{},emission{};
  const std::array nominal_shade{material.shade_color.x,material.shade_color.y,material.shade_color.z};
  const std::array nominal_emission{material.emission.x,material.emission.y,material.emission.z};
  for(size_t k=0;k<4;++k)base[k]=mtoon_factor(material.base_color[k],binding.native_reference.color[k],owner.material.color[k])!=0;
  for(size_t k=0;k<3;++k){
    shade[k]=nominal_shade[k]!=0;
    emission[k]=mtoon_factor(nominal_emission[k],binding.native_reference.emission[k],owner.material.emissive[k])!=0;
  }
  const int source_material=owner.appearance->source_material;
  const auto &definitions=original.at("extensions").at("VRMC_vrm").at("expressions");
  for(const auto *table:{"preset","custom"})if(definitions.contains(table))
    for(const auto &expression:definitions.at(table))if(expression.contains("materialColorBinds"))
      for(const auto &bind:expression.at("materialColorBinds")){
        work.stop();
        if(bind.at("material")!=source_material)continue;
        const auto &type=bind.at("type");
        Active *active=type=="color"?&base:type=="shadeColor"?&shade:type=="emissionColor"?&emission:nullptr;
        if(active)for(size_t k=0;k<(active==&base?4u:3u);++k)(*active)[k]|=bind.at("targetValue").at(k).get<float>()!=0;
      }
  const auto require_image=[&](const PaintSourceTexture &view,std::array<float,2> scale,std::array<float,2> offset,
      float rotation,const Active &active,const char *role){
    if(!view.image||std::ranges::none_of(active,std::identity{}))return;
    const bool changing_x=uv.invariant[0]||uv.scale[0]!=scale[0]||uv.offset[0]!=offset[0];
    const bool changing_y=uv.invariant[1]||uv.scale[1]!=scale[1]||uv.offset[1]!=offset[1];
    if(!changing_x&&!changing_y)return;
    // A retained rotation can couple horizontal scale changes to vertical
    // image sampling, and vice versa.
    const bool horizontal=changing_x||rotation!=0,vertical=changing_y||rotation!=0;
    const auto &image=*view.image;
    work.charge(size_t(image.width)*image.height*4);
    for(size_t y=0;y<image.height;++y){
      work.stop();
      for(size_t x=0;x<image.width;++x){
        const size_t pixel=(y*image.width+x)*4;
        const size_t first=((vertical?0:y)*image.width+(horizontal?0:x))*4;
        for(size_t k=0;k<4;++k)if(active[k]&&image.rgba[pixel+k]!=image.rgba[first+k])
          throw std::invalid_argument(std::string("VRM1 UV expression moves a source texture folded into the prepared ")+role+" atlas");
      }
    }
  };
  const auto typed=[&](MToonSlot role,const Active &active,const char *label){
    const auto index=size_t(role);
    const auto &slot=original_binding.material->textures[index];
    require_image(original_binding.roles[index],slot.scale,slot.offset,slot.rotation,active,label);
  };
  const auto core=[&](const PaintSourceTexture &view,const ImportedTextureTransform &transport,
      const Active &active,const char *label){require_image(view,transport.scale,transport.offset,transport.rotation,active,label);};
  if(!covered){
    if(mtoon_shared_shade(binding))for(size_t k=0;k<3;++k)base[k]|=shade[k];
    typed(MToonSlot::Base,base,"base or shared shade");
    typed(MToonSlot::Normal,{true,true,true,false},"normal");
    const auto &source=owner.appearance->asset->materials.at(size_t(source_material)+1);
    core(maps.metal_rough,source.metal_rough_transform,{false,owner.material.roughness!=0,owner.material.metallic!=0,false},"ORM");
    core(maps.occlusion,source.occlusion_transform,{maps.occlusion_strength!=0,false,false,false},"occlusion");
  }
  if(!emission_covered&&!binding.physical_emission)typed(MToonSlot::Emission,emission,"emission");
}

bool painted_vrm1_emission_source_stationary(const SculptObject &owner,const PreparedVrm1Uv &uv,
    std::span<const std::array<float,3>> emission_targets,const std::function<bool()> &cancelled){
  const auto &binding=*owner.material_bindings;
  constexpr auto role=size_t(MToonSlot::Emission);
  const auto &texture=binding.roles[role];
  if(!texture.image)return true;
  const auto &transform=binding.material.textures[role];
  const auto &factors=binding.material.parameters.emission;
  std::array active={factors.x!=0,factors.y!=0,factors.z!=0};
  for(const auto &target:emission_targets){
    if(cancelled&&cancelled())throw std::runtime_error("VRM1 source UV qualification cancelled");
    for(size_t channel=0;channel<active.size();++channel)active[channel]|=target[channel]!=0;
  }
  const std::array scale_changes={uv.invariant[0]||uv.scale[0]!=transform.scale[0],
      uv.invariant[1]||uv.scale[1]!=transform.scale[1]};
  const bool x=scale_changes[0]||uv.offset[0]!=transform.offset[0];
  const bool y=scale_changes[1]||uv.offset[1]!=transform.offset[1];
  if(!x&&!y)return true;
  // Rotation mixes the source axes. A change to the scale can also change
  // mip choice along the other axis, even if the image is uniform along
  // the scaled axis at every mip.
  const bool mips=texture.min_filter!=9728&&texture.min_filter!=9729;
  const bool both=transform.rotation!=0||(mips&&(scale_changes[0]||scale_changes[1]));
  const bool columns=x||both,rows=y||both;
  ProofWork work{cancelled};
  const auto &image=*texture.image;
  work.charge(size_t(image.width)*image.height*4);
  for(size_t row=0;row<image.height;++row){
    work.stop();
    for(size_t column=0;column<image.width;++column){
      const size_t offset=(row*image.width+column)*4;
      const size_t sample=((rows?0:row)*image.width+(columns?0:column))*4;
      for(size_t channel=0;channel<active.size();++channel)
        if(active[channel]&&image.rgba[offset+channel]!=image.rgba[sample+channel])
          return false;
    }
  }
  return true;
}

void require_prepared_vrm1_uv_image(const Image &image,const PreparedVrm1Uv &uv,
    const std::function<bool()> &cancelled){
  if(!uv.invariant[0]&&!uv.invariant[1])return;
  for(size_t y=0;y<image.height;++y){
    if(cancelled&&cancelled())throw std::runtime_error("VRM1 prepared UV atlas qualification cancelled");
    for(size_t x=0;x<image.width;++x){
      const auto pixel=(y*image.width+x)*4;
      const auto first=(uv.invariant[1]?0:y)*image.width*4+(uv.invariant[0]?0:x)*4;
      if(!std::equal(image.rgba.data()+pixel,image.rgba.data()+pixel+4,image.rgba.data()+first))
        throw std::invalid_argument("VRM1 UV targets move a varying axis of the fixed atlas");
    }
  }
}
} // namespace dome::detail
