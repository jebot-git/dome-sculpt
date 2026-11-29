#include "emission-authority.hpp"
// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/source-uv-bake.hpp"
#include "dome/tangents.hpp"
#include "normal-frame-runtime.hpp"
#include "shapekey-source-uv.hpp"
#include "bake-padding-device.hpp"
#include "canonical-normal-uv.hpp"
#include "source-paint-pairing.hpp"
#include "source-extra-uv-authority.hpp"
#include "dome/color-preparation.hpp"
#include "dome/color-paint-sampling.hpp"
#include "paint-sampling-access.hpp"
#include "paint-color-access.hpp"
#include "paint-normal-access.hpp"
#include "paint-overlay-packet.hpp"
#include "paint-overlay-sample.hpp"
#include "dome/source-paint-bake.hpp"
#include "source-paint-physical.hpp"
#include "source-uv-sampler.hpp"
#include "emission-raster-device.hpp"
#include "dome/brush.hpp"
#include "mtoon-uv.hpp"
#include "emission-paint-access.hpp"
#include "normal-projection-identity.hpp"
#include "normal-sampling-access.hpp"
#include "source-colors.hpp"
#include "polygon-color-target.hpp"
#include "uv-canonical-transport.hpp"
#include "corner-uv-domain.hpp"
#include "dome/polygon-scene.hpp"
#include "dome/polygon-color.hpp"
#include "affine-interaction.hpp"
#include "affine-surface.hpp"
#include "polygon-paint.hpp"
#include "polygon-surface-transfer.hpp"
#include "source-bake-normal.hpp"
#include "normal-frame-runtime.hpp"
#include <algorithm>
#include <bit>
#include <deque>
#include <limits>
#include <map>
#include <numeric>
#include <set>
namespace dome {
namespace {
struct Hit {uint32_t face=UINT32_MAX;std::array<float,3> bary{};};
struct Raster {uint32_t size=0;std::vector<Hit> hits;std::vector<int32_t> padding;};
struct Budget {
 const SourceUvBakeOptions &o;SourceUvBakeResult &r;
 void cancel()const{if(o.cancelled&&o.cancelled())throw std::runtime_error("Source UV bake cancelled");}
 void work(){if(++r.sample_operations>o.max_sample_operations)throw std::length_error("Source UV sampling budget exceeded");if((r.sample_operations&4095)==0)cancel();}
};
using RoleSampler=detail::SourceUvSampler;
struct RasterImageRole { const PaintSourceTexture *view; bool srgb; };
template<size_t N,class Visit>
void sample_material_raster(const Mesh &mesh,const PaintSourceMaps &sources,const Raster &layout,
    const std::array<RasterImageRole,N> &roles,const Budget &budget,Visit &&visit){
 const auto limit=budget.o.max_working_bytes;
 size_t retained_bytes=0;
 auto charge=[&](size_t bytes){
  if(retained_bytes>limit||bytes>limit-retained_bytes)
   throw std::length_error("Portable source material exceeds raster sampling working budget");
  retained_bytes+=bytes;
 };
 charge(layout.hits.capacity()*sizeof(Hit));
 charge(layout.padding.capacity()*sizeof(int32_t));
 size_t active=0,image_bytes=0,largest_image=0;
 for(const auto &role:roles)if(role.view&&role.view->image){
  role.view->validate(sources.coordinate_count());
  ++active;
  const auto bytes=role.view->image->rgba.size()+RoleSampler::table_bytes;
  image_bytes+=bytes;
  largest_image=std::max(largest_image,bytes);
 }
 const std::array<float,4> white{1,1,1,1};
 std::array<std::array<float,4>,N> values;
 values.fill(white);
 if(!active){
  for(size_t at=0;at<layout.padding.size();++at){
   if((at&1023)==0)budget.cancel();
   if(layout.padding[at]==int32_t(at))visit(at,values);
  }
  return;
 }
 constexpr auto coordinate_bytes=sizeof(RoleSampler::Coordinate);
 constexpr auto color_bytes=4*sizeof(uint32_t);
 const size_t host_bytes=sizeof(uint32_t)+coordinate_bytes+active*color_bytes;
 const size_t device_bytes=coordinate_bytes+color_bytes;
 const auto remaining=limit-retained_bytes;
 const bool resident=active==1||(remaining>=image_bytes&&
    (remaining-image_bytes)/(host_bytes+active*device_bytes)>=
        std::min(layout.padding.size(),RoleSampler::max_batch));
 charge(resident?image_bytes:largest_image);
 const auto per_sample=host_bytes+(resident?active:1)*device_bytes;
 const size_t capacity=std::min({layout.padding.size(),RoleSampler::max_batch,(limit-retained_bytes)/per_sample});
 if(!capacity)throw std::length_error("Portable source material lacks sampler batch storage");
 std::array<std::unique_ptr<RoleSampler>,N> samplers;
 std::array<std::vector<uint32_t>,N> words;
 const auto upload=[&](size_t role){
  budget.cancel();
  return detail::upload_source_uv_sampler(*roles[role].view,roles[role].srgb,RoleSampler::Output::LinearRgba,
      capacity,RoleSampler::Transform::SourceAffine);
 };
 std::array<size_t,N> ordered{};
 size_t count=0;
 for(size_t role=0;role<N;++role)if(roles[role].view&&roles[role].view->image){
  ordered[count++]=role;
  words[role].resize(4*capacity);
  if(resident)samplers[role]=upload(role);
 }
 const auto active_roles=std::span(ordered).first(count);
 std::ranges::sort(active_roles,{},[&](size_t role){return roles[role].view->texcoord;});
 std::vector<uint32_t> texels;
 texels.reserve(capacity);
 std::vector<RoleSampler::Coordinate> coordinates(capacity);
 const auto flush=[&]{
  if(texels.empty())return;
  int previous_set=-1;
  for(const auto role:active_roles){
   budget.cancel();
   const int set=roles[role].view->texcoord;
   if(set!=previous_set){
    for(size_t index=0;index<texels.size();++index){
     const auto &hit=layout.hits[texels[index]];
     const auto q=source_texture_uv(mesh,sources,set,hit.face,hit.bary);
     coordinates[index]={q[0],q[1]};
    }
    previous_set=set;
   }
   if(!resident)samplers[role]=upload(role);
   samplers[role]->read(std::span(coordinates).first(texels.size()),std::span(words[role]).first(4*texels.size()));
   if(!resident)samplers[role].reset();
  }
  for(size_t index=0;index<texels.size();++index){
   if((index&1023)==0)budget.cancel();
   for(const auto role:active_roles)
    for(size_t channel=0;channel<4;++channel)
     values[role][channel]=std::bit_cast<float>(words[role][4*index+channel]);
   visit(texels[index],values);
  }
  texels.clear();
 };
 for(size_t at=0;at<layout.padding.size();++at){
  if((at&1023)==0)budget.cancel();
  if(layout.padding[at]!=int32_t(at))continue;
  texels.push_back(uint32_t(at));
  if(texels.size()==capacity)flush();
 }
 flush();
}
template<class Visit>
void visit_material_padding(const Raster &layout,const Budget &budget,Visit &&visit){
 for(size_t at=0;at<layout.padding.size();++at){
  if((at&1023)==0)budget.cancel();
  const auto owner=layout.padding[at];
  if(owner>=0&&size_t(owner)!=at)visit(at,size_t(owner));
 }
}
detail::PaintOverlayValues material_overlay(const detail::PaintOverlayPacket &packet,uint32_t r,size_t at){
 const auto x=uint32_t(at%r),y=uint32_t(at/r);
 // Writable grids are power-of-two. Equal raster resolutions land on
 // exact texel centers, so the other three bilinear taps have zero weight.
 if(r==packet.resolution())return detail::sample_overlay_texel_values(packet,x,y,true);
 return detail::sample_overlay_values(packet,(float(x)+.5f)/r,(float(y)+.5f)/r,true);
}
uint8_t byte(float x){return uint8_t(std::lround(std::clamp(x,0.f,1.f)*255));}
std::array<float,2> uv(const Mesh &mesh,const std::vector<std::array<float,2>> *values,const Hit &hit,
    std::span<const uint32_t> source_vertices={}) {
  std::array<float,2> result{};
  const auto &coordinates=values?*values:mesh.uv;
  for(size_t corner=0;corner<3;++corner){
    const auto vertex=mesh.indices.at(size_t(hit.face)*3+corner);
    const auto sample=coordinates.at(source_vertices.empty()?vertex:source_vertices[vertex]);
    for(size_t axis=0;axis<2;++axis)result[axis]+=sample[axis]*hit.bary[corner];
  }
  return result;
}
Vec3 normal(const Mesh&m,const Hit&h){Vec3 n;for(int k=0;k<3;++k)n+=m.normals[m.indices[size_t(h.face)*3+k]]*h.bary[k];if(length(n)<1e-10f)throw std::runtime_error("Source UV bake interpolates a zero normal");return normalized(n);}
Raster raster(const Mesh&m,uint32_t size,bool source,bool pad,Budget&b){
 if(size_t(size)*size>(b.o.max_working_bytes/(sizeof(Hit)+sizeof(int32_t)*2)))throw std::length_error("Source UV raster working memory budget exceeded");
 Raster r;r.size=size;r.hits.resize(size_t(size)*size);
 for(size_t f=0;f<m.indices.size()/3;++f){b.cancel();auto a=m.uv[m.indices[f*3]],c=m.uv[m.indices[f*3+1]],d=m.uv[m.indices[f*3+2]];double den=(double(c[1])-d[1])*(a[0]-d[0])+(double(d[0])-c[0])*(a[1]-d[1]);
  if(den==0){if(source)continue;throw std::invalid_argument("Destination UV bake requires nondegenerate UV faces");}
  int x0=std::max(0,int(std::floor(std::min({a[0],c[0],d[0]})*size-.5))),x1=std::min(int(size)-1,int(std::ceil(std::max({a[0],c[0],d[0]})*size-.5)));
  int y0=std::max(0,int(std::floor(std::min({a[1],c[1],d[1]})*size-.5))),y1=std::min(int(size)-1,int(std::ceil(std::max({a[1],c[1],d[1]})*size-.5)));
  for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){if(++b.r.raster_samples>b.o.max_raster_samples)throw std::length_error("Source UV raster work budget exceeded");if((b.r.raster_samples&4095)==0)b.cancel();float u=(x+.5f)/size,v=(y+.5f)/size;float w0=float(((c[1]-d[1])*(u-d[0])+(d[0]-c[0])*(v-d[1]))/den),w1=float(((d[1]-a[1])*(u-d[0])+(a[0]-d[0])*(v-d[1]))/den),w2=1-w0-w1;if(std::min({w0,w1,w2})<-.000001f)continue;Hit next{uint32_t(f),{w0,w1,w2}};auto &old=r.hits[size_t(y)*size+x];
   if(!source&&old.face!=UINT32_MAX){auto p=[&](const Hit&h){Vec3 v;for(int k=0;k<3;++k)v+=m.positions[m.indices[size_t(h.face)*3+k]]*h.bary[k];return v;};if(length(p(old)-p(next))>1e-4f)throw std::invalid_argument("Destination UV bake overlaps independent surfaces");}old=next;
  }
 }
 if(!source&&std::none_of(r.hits.begin(),r.hits.end(),[](auto &h){return h.face!=UINT32_MAX;}))throw std::invalid_argument("Destination UV bake has no covered texels");
 if(pad){r.padding.assign(r.hits.size(),-1);for(size_t i=0;i<r.hits.size();++i)if(r.hits[i].face!=UINT32_MAX)r.padding[i]=int32_t(i);
  uint32_t passes=source?4:b.o.padding;for(uint32_t pass=0;pass<passes;++pass){b.cancel();auto next=r.padding;for(uint32_t y=0;y<size;++y)for(uint32_t x=0;x<size;++x){size_t at=size_t(y)*size+x;b.work();if(r.padding[at]>=0)continue;for(auto [dx,dy]:{std::pair{-1,0},{1,0},{0,-1},{0,1}}){int xx=int(x)+dx,yy=int(y)+dy;if(xx>=0&&yy>=0&&xx<int(size)&&yy<int(size)&&r.padding[size_t(yy)*size+xx]>=0){next[at]=r.padding[size_t(yy)*size+xx];break;}}}r.padding=std::move(next);}
 }
 return r;
}
struct Frame {Vec3 t,b,n;};
std::optional<Frame> frame(const Mesh&m,const Hit&h,const std::array<std::array<float,2>,3>&q){
 auto a=m.indices[size_t(h.face)*3],b=m.indices[size_t(h.face)*3+1],c=m.indices[size_t(h.face)*3+2];auto e1=m.positions[b]-m.positions[a],e2=m.positions[c]-m.positions[a];double u1=double(q[1][0])-q[0][0],v1=double(q[1][1])-q[0][1],u2=double(q[2][0])-q[0][0],v2=double(q[2][1])-q[0][1],det=u1*v2-u2*v1,scale=std::hypot(u1,v1)*std::hypot(u2,v2);if(!scale||std::abs(det)<=scale*1e-12)return {};auto N=normal(m,h);Vec3 T=e1*float(v2/det)-e2*float(v1/det),B=e2*float(u1/det)-e1*float(u2/det);T=T-N*dot(N,T);if(length(T)<1e-10f)return {};T=normalized(T);return Frame{T,cross(N,T)*(dot(cross(N,T),B)<0?-1.f:1.f),N};
}
std::array<float,2> affine(std::array<float,2>q,const std::array<float,6>&a){return {a[0]*q[0]+a[1]*q[1]+a[4],a[2]*q[0]+a[3]*q[1]+a[5]};}
int coordinate(const MToonTexture &texture){
  const int set=texture.transform_texcoord>=0?texture.transform_texcoord:int(texture.texcoord);
  if(set<0||set>7)throw std::invalid_argument("Source UV bake needs an authored coordinate set from UV0 through UV7");
  return set;
}
std::optional<MToonMaterial> typed(const CreatorAppearance*a){
 if(!a)return {};
 auto parse=[](const std::string&s){if(s.size()>2*1024*1024)throw std::length_error("Source UV material metadata exceeds budget");size_t count=0;return nlohmann::json::parse(s,[&](int depth,nlohmann::json::parse_event_t,const nlohmann::json&){if(depth>32||++count>100000)throw std::length_error("Source UV material metadata exceeds budget");return true;});};
 if(!a->asset||!a->decoded_images||a->decoded_images->size()>256||a->decoded_images->size()!=a->asset->images.size()||a->material<0||size_t(a->material)>=a->asset->materials.size())throw std::invalid_argument("Source UV appearance payload is incomplete");
 if(!a->mtoon_json.empty()){auto j=parse(a->mtoon_json);if(j.value("shader",std::string{})=="VRM/MToon")return MToonMaterial::from_vrm0(j,a->asset->textures.size());}
 if(!a->material_json.empty()){auto j=parse(a->material_json);if(j.contains("extensions")&&j["extensions"].contains("VRMC_materials_mtoon"))return MToonMaterial::from_vrm1(j,a->asset->textures.size());}return {};
}
struct Plan {
 PaintSourceTexture view;bool srgb=false,normal=false,check_backface=false;int coord=0,role=-1;
 std::array<float,6> transform{1,0,0,1,0,0};bool animated=false,logical=false;
 const std::vector<std::array<float,2>> *domain=nullptr;
 std::span<const uint32_t> source_vertices;
};
bool same(const Plan&a,const Plan&b){return a.view.image==b.view.image&&a.srgb==b.srgb&&a.normal==b.normal&&a.check_backface==b.check_backface&&a.domain==b.domain&&a.source_vertices.data()==b.source_vertices.data()&&a.transform==b.transform&&!a.animated&&!b.animated&&a.view.wrap_s==b.view.wrap_s&&a.view.wrap_t==b.view.wrap_t&&a.view.min_filter==b.view.min_filter&&a.view.mag_filter==b.view.mag_filter;}
// Resampling source roles is independent from copying the editable grid.
// FLOAT layers can use the exact-copy branch even though ordinary UV edits
// still require linear paint transport.
bool same_independent_grid(const SourceUvBakeInput &input,const SourceUvBakeOptions &options,
                           bool preserve_bake) {
 const auto &paint=*input.paint;
 const auto &binding=input.current_material;
 const bool original=binding&&binding->uv_origin&&detail::same_source_primitive(
    binding->uv_origin->appearance.get(),input.appearance.get());
 const bool refined=!input.appearance&&binding&&!binding->has_mtoon&&binding->normal_frames&&
    binding->normal_frames->vertex_colors;
 if(options.resolution||input.polygon_authority||input.target_polygon||
    (!original&&!refined)||!paint.source_sampling_prepared()||
    !paint.valid_source_sampling_attachment()||paint.paint_sampling_domain()||
    bool(paint.baked())!=preserve_bake||paint.color_projection()||paint.normal_projection())
  return false;
 if(preserve_bake){
  const auto &bake=*paint.baked();
  if(bake.color_interpretation!=BakedColorInterpretation::VertexComponent||
     bake.normal_interpretation!=BakedNormalInterpretation::CanonicalMikk||
     bake.normal_field||bake.normal_authority||bake.resolved_normal_override||
     (!bake.maps.mtoon_normal.rgba.empty()&&
      (!original||!binding->has_mtoon||!binding->normal_frames||
       !binding->normal_frames->pbr||!binding->normal_frames->mtoon)))
   return false;
 }
 const auto &old=paint.mesh(),&target=input.target;
 if(old.positions.size()!=target.positions.size()||old.normals.size()!=target.normals.size()||
    old.positions.size()>options.max_vertices||old.indices.size()/3>options.max_triangles||
    input.source_vertices.size()!=old.positions.size()||old.indices!=target.indices||
    old.uv!=target.uv||old.uv_pins!=target.uv_pins||old.uv_seams!=target.uv_seams)
  return false;
 const auto equal=[](Vec3 a,Vec3 b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
 for(size_t v=0;v<old.positions.size();++v){
  if((v&1023)==0&&options.cancelled&&options.cancelled())throw std::runtime_error("Source UV bake cancelled");
  if(input.source_vertices[v]!=v||!equal(old.positions[v],target.positions[v]))return false;
 }
 return std::ranges::equal(old.normals,target.normals,equal);
}
void validate(const SourceUvBakeInput&i,const SourceUvBakeOptions&o,bool allow_exact_hdr_grid=false,
              bool preserve_bake=false){
 if(o.cancelled&&o.cancelled())throw std::runtime_error("Source UV bake cancelled");
 if(!i.paint)throw std::invalid_argument("Source UV input requires its actual original paint");
 if(i.paint->baked()&&i.paint->baked()->maps.mtoon_back_normal)
   throw std::invalid_argument("UV reprojection requires a transfer for both MToon Bake sides");
 if(i.paint->baked()&&i.paint->baked()->resolved_normal_override)
   throw std::invalid_argument("UV changes need an independent resolved Bake normal transfer");
 if(preserve_bake&&!same_independent_grid(i,o,true))
   throw std::invalid_argument("Source color preparation needs the exact writable grid and its compatible existing Bake");
 const auto canonical=i.current_material?i.current_material->canonical_attributes:nullptr;
 if(canonical){
  if(i.appearance||i.polygon_authority||i.paint->normal_projection()||i.paint->color_projection()||
      i.paint->paint_sampling_domain()||i.current_material->key_derivation||i.current_material->has_mtoon||
      i.current_material->normal_frames!=canonical->frames()||o.resolution)
    throw std::invalid_argument("Converted normal UV changes require their exact supported native attribute/field domain");
  detail::source_paint_pairing(i.paint.get(),i.current_material.get(),nullptr,true);
 }else if(i.paint&&i.paint->baked()&&i.paint->baked()->normal_field)
  throw std::invalid_argument("Converted normal UV input lost its authentic attribute origin");
 if(((i.current_material&&detail::physical_emission(*i.current_material))||
     (i.native_material&&detail::hdr_emission(i.native_material->emission))||i.paint->has_physical_emission())&&
    (!allow_exact_hdr_grid||(!preserve_bake&&!same_independent_grid(i,o,false))))
  throw std::invalid_argument("Physical emission requires an exact UV transfer adapter; source retained");
 if(size_t(o.normal_sampling)>1)throw std::invalid_argument("Invalid normal UV sampling method");
 if(o.normal_sampling==SourceNormalUvMethod::RetainSource&&!canonical&&(!i.paint||!i.paint->normal_projection()))
   throw std::invalid_argument("Retained normal sampling requires an owning prepared source");
 if(i.paint&&i.paint->paint_sampling_domain()&&o.resolution)
  throw std::invalid_argument("Retained paint detail needs an explicit sampling conversion before changing its resolution; original state retained");
 if(i.paint&&i.paint->normal_projection()){
  if(i.paint->normal_projection()->version==2&&o.normal_sampling!=SourceNormalUvMethod::RetainSource)throw std::invalid_argument("Retained normal UV fields require exact correspondence, not legacy raster reinterpretation");
  if(!i.current_material||!i.current_material->normal_preparation)throw std::invalid_argument("Prepared normal UV source requires its own material interpretation");
  i.current_material->validate();const auto &p=*i.current_material->normal_preparation;p.validate_current(i.paint->mesh(),i.appearance.get(),o.cancelled);
  if(!detail::normal_projection_identity(*i.paint->normal_projection(),*p.projection))throw std::invalid_argument("Prepared normal UV source differs from its owning intrinsic field");
 }
 if(!std::isfinite(o.max_normal_sample_error)||o.max_normal_sample_error<0||o.max_normal_sample_error>.25)throw std::invalid_argument("Invalid normal UV sample quality bound");
 if(o.cancelled&&o.cancelled())throw std::runtime_error("Source UV bake cancelled");
 if(!i.paint||i.paint->in_stroke())throw std::invalid_argument("Finish source paint stroke before UV baking");
 if(bool(i.paint->normal_projection())!=bool(i.current_material&&i.current_material->normal_preparation))throw std::invalid_argument("Source UV normal paint and its own material interpretation differ");
 if(i.polygon_authority){
  const bool prepared=bool(i.current_material&&i.current_material->color_preparation);
  if(!i.polygon_authority->active||!i.polygon_authority->colors||i.appearance||(!prepared&&(i.current_material||i.paint->color_projection()||i.paint->normal_projection()||!i.native_material)))
   throw std::invalid_argument("Corner UV transfer requires its own active field and explicit supported material authority");
  if(prepared){
    detail::require_corner_uv_domain(*i.paint);
    if(!i.target_polygon||!i.target_polygon->active||i.target_polygon->colors!=i.polygon_authority->colors||i.current_material->has_mtoon)
      throw std::invalid_argument("Prepared corner UV transfer requires its own exact target field/topology");
    // Both fields must be owned independently. A colour receipt never proves
    // a normal transfer; keep its exact source domain instead of deriving new
    // canonical axes from a deformed writable atlas.
    if(i.paint->normal_projection()&&o.normal_sampling!=SourceNormalUvMethod::RetainSource)
      throw std::invalid_argument("Prepared corner UV normals require the explicit Keep-detail sampling method");
    detail::polygon_color_owner(i.polygon_authority.get(),i.current_material->color_preparation.get(),true);
    PolygonColorSurface target{std::make_shared<const PolygonMesh>(i.target_polygon->topology),i.target_polygon->colors};
    detail::polygon_target_colors(i.target,target,o.cancelled);
  }else if(i.target_polygon)throw std::invalid_argument("Raw UV transfer cannot borrow a prepared target witness");
  PolygonLimits limits;limits.cancelled=o.cancelled;
  validate_polygon_derivative(*i.polygon_authority,i.paint.get(),true,limits);
  i.polygon_authority->colors->validate(i.polygon_authority->topology,limits);
 }
 if(i.paint->surface_diagnostics().policy==PaintUvPolicy::PolygonAuthored&&!i.polygon_authority)throw std::invalid_argument("Source UV baking requires explicit polygon source conversion with its owning authority; original paint was retained");
 const auto preparation=i.current_material?i.current_material->color_preparation:nullptr;
 if(preparation&&preparation->polygon_colors&&!i.polygon_authority)throw std::invalid_argument("Current corner color UV changes require their own actual polygon field remap");
 if(bool(i.paint->color_projection())!=bool(preparation))throw std::invalid_argument("Source UV color preparation authority differs from current paint");
 if(preparation){preparation->validate();preparation->validate_current(i.paint->mesh(),i.appearance.get(),o.cancelled);const auto &a=*i.paint->color_projection(),&b=*preparation->projection;if(a.vertex_rgba!=b.vertex_rgba||a.maximum_error!=b.maximum_error||a.quality_cells!=b.quality_cells)throw std::invalid_argument("Source UV projected field differs from retained preparation");}
 if(!o.max_vertices||o.max_vertices>2'000'000||!o.max_triangles||o.max_triangles>2'000'000||i.target.positions.size()>o.max_vertices||i.target.indices.size()/3>o.max_triangles||i.paint->mesh().positions.size()>o.max_vertices||i.paint->mesh().indices.size()/3>o.max_triangles)throw std::length_error("Source UV geometry budget exceeded");
 i.target.validate();auto &old=i.paint->mesh();old.validate();
 if(i.target.positions.size()>2'000'000||i.target.indices.size()/3>2'000'000||i.source_vertices.size()!=i.target.positions.size()||i.target.indices.size()!=old.indices.size()||i.target.uv.size()!=i.target.positions.size()||old.uv.size()!=old.positions.size())throw std::invalid_argument("Source UV bake requires exact ordered triangle identity");
 for(auto q:i.target.uv)if(q[0]<0||q[0]>1||q[1]<0||q[1]>1)throw std::invalid_argument("Destination UVs must fit the unit atlas");
 for(size_t n=0;n<i.source_vertices.size();++n){if((n&4095)==0&&o.cancelled&&o.cancelled())throw std::runtime_error("Source UV bake cancelled");auto v=i.source_vertices[n];if(v>=old.positions.size())throw std::invalid_argument("Source UV vertex remap is out of bounds");auto p=i.target.positions[n]-old.positions[v],q=i.target.normals[n]-old.normals[v];if(dot(p,p)!=0||dot(q,q)!=0)throw std::invalid_argument("Source UV bake cannot change geometry or normals");}
 for(size_t n=0;n<i.target.indices.size();++n){if((n&4095)==0&&o.cancelled&&o.cancelled())throw std::runtime_error("Source UV bake cancelled");if(i.source_vertices[i.target.indices[n]]!=old.indices[n])throw std::invalid_argument("Source UV corner order/remap differs");}
 if((o.resolution&&(o.resolution<64||o.resolution>4096))||o.padding>64||size_t(o.animation)>1||!std::isfinite(o.freeze_seconds)||o.freeze_seconds<0||o.freeze_seconds>1e9||!o.max_image_pixels||o.max_image_pixels>16*1024*1024||!o.max_output_bytes||o.max_output_bytes>1024ull*1024*1024||!o.max_layer_bytes||o.max_layer_bytes>128*1024*1024||!o.max_working_bytes||o.max_working_bytes>512*1024*1024||!o.max_raster_samples||o.max_raster_samples>1024ull*1024*1024||!o.max_sample_operations||o.max_sample_operations>1024ull*1024*1024)throw std::invalid_argument("Invalid source UV bake bounds");
 if(i.paint->source_maps())i.paint->source_maps()->validate_surface(old);
}
} // namespace
namespace detail {
std::shared_ptr<const NormalDetailAuthority> transfer_normal_detail(
    const PaintedMesh &paint,const Mesh &target,const SourceUvBakeOptions &options) {
  SourceUvBakeResult work;Budget budget{options,work};budget.cancel();
  if(!paint.normal_projection()||paint.in_stroke())
    throw std::invalid_argument("Normal detail transfer requires finished prepared normal input");
  const auto baked=paint.baked();const auto r=paint.resolution();
  if(!baked||baked->maps.normal.rgba.empty())return {};
  baked->validate(r);
  if(baked->normal_interpretation!=BakedNormalInterpretation::PreparedAttributes)
    throw std::invalid_argument("Normal detail transfer cannot reinterpret historical canonical pixels");
  if(baked->normal_authority&&paint.normal_projection()->version!=2)
    throw std::invalid_argument("Normal detail identity requires an owning retained sampling field");
  if(paint.normal_projection()->version==2&&
     (!baked->normal_authority||baked->normal_authority!=paint.normal_projection()->sampling_domain->detail))
    throw std::invalid_argument("Normal detail transfer lost its retained interpretation identity");
  const auto &normal_coverage=baked->normal_authority?baked->normal_authority->coverage:baked->coverage;
  const auto &old=paint.mesh();target.validate();
  if(target.positions.size()>2'000'000||target.indices.size()>6'000'000||
     target.indices.size()!=old.indices.size()||target.uv.size()!=target.positions.size())
    throw std::invalid_argument("Normal detail transfer requires exact ordered triangle correspondence");
  for(size_t v=0;v<target.uv.size();++v){
    if((v&1023)==0)budget.cancel();
    for(const auto q:target.uv[v])if(!std::isfinite(q)||q<0||q>1)
      throw std::invalid_argument("Normal detail target UV lies outside its unit atlas");
  }
  const size_t pixels=size_t(r)*r;
  if(!options.max_raster_samples||options.max_raster_samples>1024ull*1024*1024||
     !options.max_sample_operations||options.max_sample_operations>1024ull*1024*1024||
     !options.max_working_bytes||options.max_working_bytes>512*1024*1024||
     pixels>options.max_working_bytes/(sizeof(Hit)*2+sizeof(int32_t)*2+9))
    throw std::length_error("Normal detail replay exceeds cumulative scratch/image budget");
  const auto destination=raster(target,r,false,false,budget);
  const auto source=raster(old,r,true,true,budget);
  auto blank=[&]{auto image=std::make_shared<Image>();image->width=image->height=r;
    image->rgba.resize(pixels*4);for(size_t at=0;at<pixels;++at){
      if((at&1023)==0)budget.cancel();
      image->rgba[at*4]=image->rgba[at*4+1]=128;
      image->rgba[at*4+2]=image->rgba[at*4+3]=255;
    }return image;};
  auto pbr=blank(),toon=blank();auto output=std::make_shared<NormalDetailAuthority>();
  output->coverage.assign(pixels,0);
  for(uint32_t y=0;y<r;++y){budget.cancel();for(uint32_t x=0;x<r;++x){
    const auto &hit=destination.hits[size_t(y)*r+x];if(hit.face==UINT32_MAX)continue;
    const auto coordinate=uv(old,nullptr,hit);
    const float px=coordinate[0]*r-.5f,py=coordinate[1]*r-.5f;
    const int bx=int(std::floor(px)),by=int(std::floor(py));
    const float fx=px-bx,fy=py-by;
    std::array<float,6> values{};float coverage=0;budget.work();
    for(int k=0;k<4;++k){
      const int sx=std::clamp(bx+(k&1),0,int(r)-1),sy=std::clamp(by+(k>>1),0,int(r)-1);
      const size_t at=size_t(sy)*r+sx;
      const size_t owner=source.padding[at]>=0?size_t(source.padding[at]):at;
      const float weight=((k&1)?fx:1-fx)*((k>>1)?fy:1-fy);
      budget.work();budget.work();budget.work();
      const float a=normal_coverage[owner]/255.f*weight;if(a==0)continue;
      coverage+=a;
      for(size_t c=0;c<3;++c){
        values[c]+=(baked->maps.normal.rgba[owner*4+c]/255.f*2-1)*a;
        values[3+c]+=(baked->maps.mtoon_normal.rgba[owner*4+c]/255.f*2-1)*a;
      }
    }
    if(coverage>1e-8f){
      for(auto &value:values)value/=coverage;
      const size_t at=size_t(y)*r+x;output->coverage[at]=byte(coverage);
      for(size_t c=0;c<3;++c){
        pbr->rgba[at*4+c]=byte(values[c]*.5f+.5f);
        toon->rgba[at*4+c]=byte(values[3+c]*.5f+.5f);
      }
    }
  }}
  output->pbr=std::move(pbr);output->mtoon=std::move(toon);
  output->validate(r);budget.cancel();return output;
}
bool same_normal_detail(const NormalDetailAuthority *expected,const BakedTextures *baked,uint32_t r,bool content){
  if(!baked||baked->maps.normal.rgba.empty())return !expected;
  if(!expected)return false;
  expected->validate(r);baked->validate(r);
  if(baked->normal_authority.get()!=expected||baked->normal_interpretation!=BakedNormalInterpretation::PreparedAttributes)
    return false;
  if(!content)return true;
  const auto same=[](const Image &a,const Image &b){return a.width==b.width&&a.height==b.height&&a.rgba==b.rgba;};
  return same(baked->maps.normal,*expected->pbr)&&
    same(baked->maps.mtoon_normal,*expected->mtoon);
}
} // namespace detail
static SourceUvBakeResult bake_source_uv_impl(const SourceUvBakeInput&i,const SourceUvBakeOptions&requested,
                                             bool resolve_normal,bool preserve_bake=false){
 validate(i,requested,true,preserve_bake);auto limits=requested;
 if(const auto &bake=i.paint->baked();!preserve_bake&&bake&&bake->normal_interpretation==BakedNormalInterpretation::CanonicalMikk&&
    !bake->maps.mtoon_normal.rgba.empty())
  throw std::invalid_argument("UV transfer requires a frame adapter for both projected normal planes");
 if(i.paint->source_sampling_prepared()){
  const auto &mesh=i.target;size_t fixed=sizeof(SourceUvBakeResult)+(mesh.positions.size()+mesh.normals.size())*sizeof(Vec3)+mesh.uv.size()*sizeof(std::array<float,2>)+mesh.indices.size()*sizeof(uint32_t)+mesh.uv_pins.size()+mesh.uv_seams.size()+i.source_vertices.size()*sizeof(uint32_t);
  if(i.appearance)fixed+=i.source_vertices.size()*sizeof(uint32_t);
  for(const auto &layer:i.paint->layers())fixed+=sizeof(PaintLayer)+layer.name.size()+1+(layer.tiles.size()+layer.pbr_tiles.size()+layer.emission_tiles.size())*sizeof(std::shared_ptr<const PaintTile>);
  if(fixed>=limits.max_working_bytes)throw std::length_error("Source UV fixed geometry/layer staging exceeds working budget");
  limits.max_working_bytes-=fixed;
 }
 const auto &o=limits;SourceUvBakeResult result;Budget budget{o,result};budget.cancel();
 result.target=i.target;result.source_vertices=i.source_vertices;
 const bool prepared=bool(i.paint->color_projection()),normal_prepared=bool(i.paint->normal_projection());
 result.animation_policy=o.animation;result.freeze_seconds=o.freeze_seconds;
 result.original_paint=i.paint;result.original_appearance=i.appearance;result.original_deformation=i.current_deformation;result.original_material=i.current_material;result.active_layer=i.paint->active_layer();result.original_polygon=i.polygon_authority;result.target_polygon=i.target_polygon;
 if(i.current_material) {
  i.current_material->validate();
  if(i.current_material->normal_frames) {
   detail::normal_frame_current_authority(*i.current_material,i.paint->mesh(),i.current_deformation.get(),o.cancelled);
   result.normal_frames=i.current_material->normal_frames;
  }
  if(i.current_material->has_mtoon)result.mtoon=i.current_material->material;
  result.native_reference=i.current_material->native_reference;
 } else {
  result.mtoon=typed(i.appearance.get());
  if(i.native_material) {
   i.native_material->validate();result.native_reference=*i.native_material;
  } else if(i.appearance) {
   const auto &m=i.appearance->asset->materials.at(size_t(i.appearance->material));
   result.native_reference={m.color,m.emissive,m.alpha==ImportedMaterial::AlphaMode::Opaque?1:m.alpha==ImportedMaterial::AlphaMode::Mask?2:3,m.alpha_cutoff,m.double_sided};
  }
 }
 const auto &old=i.paint->mesh();std::vector<std::array<float,2>> authored_uv1;
 const bool independent=i.paint->source_sampling_prepared();
 const auto logical_coordinates=independent?detail::PaintOverlayFactory::source_coordinates(*i.paint):
   std::array<std::shared_ptr<const std::vector<std::array<float,2>>>,2>{};
 const std::vector<std::array<float,2>> *uv1=i.paint->source_maps()?i.paint->source_maps()->uv1.get():nullptr;
 if(i.current_deformation)result.deformation=detail::normal_frame_remap_deformation(i.current_deformation,old,i.target,i.source_vertices,o.cancelled);
 if(i.appearance){auto appearance=std::make_shared<CreatorAppearance>(*i.appearance);appearance->source_vertices.clear();appearance->source_vertices.reserve(i.source_vertices.size());for(auto v:i.source_vertices)appearance->source_vertices.push_back(i.appearance->source_vertices.at(v));result.appearance=std::move(appearance);}
 const auto old_bake=i.paint->baked();
 if(old_bake){
  if(!preserve_bake&&old_bake->normal_interpretation!=BakedNormalInterpretation::PreparedAttributes&&
     !old_bake->maps.normal.rgba.empty()&&result.normal_frames&&
     (!result.normal_frames->canonical||result.normal_frames->canonical->tangents.empty()))
   throw std::invalid_argument("Raw baked normal transfer requires retained canonical tangent authority");
  old_bake->validate(i.paint->resolution());
  result.baked_bytes=old_bake->storage_bytes();
  if(result.baked_bytes>o.max_layer_bytes)throw std::length_error("Source UV baked/editable storage budget exceeded");
  result.image_bytes=result.baked_bytes-old_bake->coverage.size();
  if(result.image_bytes>o.max_output_bytes)throw std::length_error("Source UV baked image budget exceeded");
 }
 if(prepared){const size_t pixels=size_t(i.paint->resolution())*i.paint->resolution();if(pixels>o.max_image_pixels)throw std::length_error("Source UV color projection pixel budget exceeded");const size_t bytes=pixels*4;if(bytes>o.max_layer_bytes-result.baked_bytes||bytes>o.max_output_bytes-result.image_bytes)throw std::length_error("Source UV color projection storage budget exceeded");result.layer_bytes=bytes;result.image_bytes+=bytes;}
 if(i.current_deformation && (i.current_deformation->skin || i.current_deformation->morphs) && !result.normal_frames &&
    ((i.paint->source_maps() && i.paint->source_maps()->normal.image) || (old_bake && !old_bake->maps.normal.rgba.empty()) ||
     (result.mtoon && result.mtoon->parameters.normal_enabled && result.mtoon->textures[size_t(MToonSlot::Normal)].index>=0)) &&
    !(i.target_polygon && detail::preserves_canonical_uv_derivatives(old,i.target,i.source_vertices,o.max_working_bytes,o.cancelled)))
  throw std::invalid_argument("Deformed normal transfer requires retained original attribute frames; derivative conversion is rest-only");
 bool animated=result.mtoon&&(result.mtoon->parameters.scroll!=std::array<float,2>{}||result.mtoon->parameters.rotation_speed!=0);
 if(animated&&o.animation==SourceUvAnimationPolicy::RejectAnimated)throw std::invalid_argument("Animated source UVs require explicit FreezeAtTime bake policy");
 bool sampling_animation=animated&&o.animation==SourceUvAnimationPolicy::FreezeAtTime;
 result.animation_frozen=sampling_animation;
 if(!animated&&i.current_material&&i.current_material->animation_frozen){if(o.animation==SourceUvAnimationPolicy::FreezeAtTime&&o.freeze_seconds!=i.current_material->freeze_seconds)throw std::invalid_argument("Restore the original animated material before choosing a different freeze time");result.animation_frozen=true;result.animation_policy=i.current_material->animation_policy;result.freeze_seconds=i.current_material->freeze_seconds;}
 if(result.animation_frozen)result.diagnostics.push_back("UV animation explicitly frozen at "+std::to_string(result.freeze_seconds)+" seconds; original animated source retained");
 auto original_role=[&](int role){PaintSourceTexture view;auto &t=result.mtoon->textures[size_t(role)];if(t.index<0)return view;if(role!=int(MToonSlot::Matcap))coordinate(t);if(i.current_material)return i.current_material->roles[size_t(role)];auto &a=*i.appearance;auto &texture=a.asset->textures.at(size_t(t.index));if(texture.image<0||size_t(texture.image)>=a.decoded_images->size())throw std::invalid_argument("Source UV MToon image reference is invalid");view.image=a.decoded_images->at(texture.image);view.wrap_s=texture.wrap_s;view.wrap_t=texture.wrap_t;view.min_filter=texture.min_filter;view.mag_filter=texture.mag_filter;view.validate();return view;};
 if(i.current_material&&i.current_material->uv_origin)result.uv_origin=i.current_material->uv_origin;
 else if(!i.polygon_authority||prepared) {
  auto origin=std::make_shared<SourceUvOrigin>();origin->paint=i.paint->snapshot();
  if(i.appearance)origin->appearance=std::make_shared<const CreatorAppearance>(*i.appearance);
  origin->material=result.mtoon;
  if(result.mtoon)for(size_t role=0;role<size_t(MToonSlot::Count);++role)origin->roles[role]=original_role(int(role));
  result.uv_origin=std::move(origin);
 }
 // Default-resolution retained normal authoring preserves the independent
 // writable paint grid as well. Resampling its fractional coverage would lose
 // colour/alpha under morphs even when the normal field remains exact.
 // An explicit resolution still requests the legacy raster transfer.
 if(o.resolution==0&&o.normal_sampling==SourceNormalUvMethod::RetainSource&&prepared&&normal_prepared&&
    i.polygon_authority&&i.target_polygon&&!i.appearance&&!result.mtoon&&
    (!i.paint->source_maps()||(!i.paint->source_maps()->uv1&&i.paint->source_maps()->extra_uv_sets.empty()))){
  // The retained SurfaceMap rebuild rasterizes its original paint coordinates,
  // not the new authored UV0. Charge that exact conservative bounding-box work
  // before either factory allocates a grid; its own default cap cannot replace
  // a tighter bound supplied by this caller.
  const auto domain=i.paint->paint_sampling_domain();
  const auto &basis=domain?*domain->basis():old;
  const auto r=i.paint->resolution();const uint64_t pixels=uint64_t(r)*r;
  const uint64_t fixed_work=pixels*16+uint64_t(old.indices.size())*16+uint64_t(old.positions.size())*8;
  if(fixed_work>o.max_sample_operations)throw std::length_error("Retained UV sampling work budget exceeded");
  result.sample_operations=size_t(fixed_work);
  for(size_t face=0;face<old.indices.size();face+=3){
   if((face&1023)==0)budget.cancel();
   std::array<std::array<float,2>,3> q;
   for(size_t k=0;k<3;++k){const auto c=domain?domain->source_corners()[face+k]:uint32_t(face+k);q[k]=basis.uv[basis.indices[c]];}
   auto extent=[&](size_t axis){
    const int low=std::max(0,int(std::floor(std::min({q[0][axis],q[1][axis],q[2][axis]})*r)));
    const int high=std::min(int(r)-1,int(std::ceil(std::max({q[0][axis],q[1][axis],q[2][axis]})*r)));
    return high<low?uint64_t(0):uint64_t(high-low+1);
   };
   const uint64_t samples=extent(0)*extent(1);
   if(samples>o.max_raster_samples-result.raster_samples)throw std::length_error("Retained UV paint raster budget exceeded");
   result.raster_samples+=size_t(samples);
   if(samples>o.max_sample_operations-result.sample_operations)throw std::length_error("Retained UV sampling work budget exceeded");
   result.sample_operations+=size_t(samples);
  }
  const size_t normal_bytes=size_t(pixels)*8;
  if(normal_bytes>o.max_output_bytes-result.image_bytes)throw std::length_error("Retained UV normal fields exceed image output budget");
  result.image_bytes+=normal_bytes;
  // Both owning stages coexist: reserve disjoint scratch shares instead of
  // allowing each factory to consume the entire caller budget.
  PaintSamplingLimits limits;limits.cancelled=o.cancelled;limits.max_vertices=o.max_vertices;limits.max_triangles=o.max_triangles;
  limits.max_working_bytes=o.max_working_bytes/2;limits.max_basis_bytes=std::min(limits.max_basis_bytes,limits.max_working_bytes);
  limits.max_work=std::min<uint64_t>(limits.max_work,o.max_sample_operations);
  auto descriptor=std::make_shared<const PolygonColorSurface>(PolygonColorSurface{
    std::shared_ptr<const PolygonMesh>(i.target_polygon,&i.target_polygon->topology),i.target_polygon->colors});
  auto retained=retain_source_corner_paint(i.paint,i.current_material,i.current_deformation,descriptor,i.target,i.source_vertices,limits);
  result.color_reprojection=retained.colors;
  auto normal_options=o;normal_options.max_working_bytes=o.max_working_bytes-limits.max_working_bytes;
  result.normal_sampling=detail::retain_normal_sampling(i,result,normal_options,retained.paint->paint_sampling_domain());
  auto paint=adopt_retained_paint_normal(*retained.paint,*result.normal_sampling,limits);
  result.maps=paint->source_maps();if(!result.maps)result.maps=std::make_shared<const PaintSourceMaps>();
  result.layers=paint->layers();result.baked=paint->baked();
  size_t tiles=0,colors=0;for(const auto &layer:result.layers){tiles+=std::count_if(layer.tiles.begin(),layer.tiles.end(),[](const auto &t){return bool(t);});colors+=std::count_if(layer.pbr_tiles.begin(),layer.pbr_tiles.end(),[](const auto &t){return bool(t);});}
  result.layer_bytes=tiles*sizeof(PaintTile)+colors*sizeof(PaintColorTile)+size_t(paint->resolution())*paint->resolution()*12;
  if(result.layer_bytes>o.max_layer_bytes-result.baked_bytes)throw std::length_error("Retained UV paint exceeds combined layer budget");
  result.diagnostics.push_back("Paint and normal detail preserved in their original sampling coordinates; edited UV layout retained independently");
  budget.cancel();return result;
 }
 // Typed roles use authored logical UVs. PBR roles use the genuine current
 // image carriers; a generated UV0 carrier1 is never original TEXCOORD_1.
 const auto *typed_uv1=independent?logical_coordinates[1].get():uv1;
 if(result.mtoon){
  bool needs=false;for(size_t role=0;role<size_t(MToonSlot::Count);++role){const auto &t=result.mtoon->textures[role];if(t.index>=0&&role!=size_t(MToonSlot::Matcap))needs|=coordinate(t)==1;}
  const bool native_typed_uv1=independent&&typed_uv1&&!i.appearance&&i.current_material&&
      i.current_material->uv_origin&&i.current_material->uv_origin->material&&
      !i.current_material->uv_origin->appearance&&i.current_material->normal_frames;
  if(needs&&native_typed_uv1){
   const auto &basis=i.current_material->uv_origin->paint->mesh();
   if(basis.positions.size()>o.max_working_bytes/sizeof(std::array<float,2>))
    throw std::length_error("Native MToon UV1 verification exceeds the working budget");
   const auto owner=detail::shapekey_frame_coordinates(*i.current_material,1,o.cancelled);
   const auto &indices=basis.indices;
   if(indices.size()!=old.indices.size()||typed_uv1->size()!=old.positions.size())
    throw std::invalid_argument("Native MToon UV1 lost its ordered source coordinate domain");
   for(size_t corner=0;corner<indices.size();++corner){
    budget.work();
    if(owner.at(indices[corner])!=typed_uv1->at(old.indices[corner]))
     throw std::invalid_argument("Native MToon UV1 differs from its authored frame coordinates");
   }
  }
  if(needs&&!native_typed_uv1){
   if(!i.appearance||!i.appearance->asset)throw std::invalid_argument("Resolved UV1 requires retained original primitive provenance");
   const ImportedPrimitive *primitive=nullptr;for(const auto &p:i.appearance->asset->primitives)if(p.source_mesh==i.appearance->source_mesh&&p.source_primitive==i.appearance->source_primitive){if(primitive)throw std::invalid_argument("Source UV primitive identity is ambiguous");primitive=&p;}
   if(!primitive||primitive->uv1.size()!=primitive->mesh.positions.size()||i.appearance->source_vertices.size()!=old.positions.size())throw std::invalid_argument("Source UV1 requires exact retained primitive/accessor remap");
   if(!typed_uv1)authored_uv1.reserve(old.positions.size());
   for(size_t vertex=0;vertex<i.appearance->source_vertices.size();++vertex){
    if((vertex&1023)==0)budget.cancel();
    const auto source=i.appearance->source_vertices[vertex];if(source>=primitive->uv1.size())throw std::invalid_argument("Source UV1 remap is invalid");const auto q=primitive->uv1[source];
    if(!std::isfinite(q[0])||!std::isfinite(q[1]))throw std::invalid_argument("Source UV1 is not finite");
    if(typed_uv1){if(typed_uv1->at(vertex)!=q)throw std::invalid_argument("PBR and MToon UV1 source domains differ");}else authored_uv1.push_back(q);
   }
   if(!typed_uv1)typed_uv1=&authored_uv1;
  }
 }
 const ImportedPrimitive *authored_primitive=nullptr;
 const auto use_authored_extra=[&](int coordinate,bool logical){
   return logical&&coordinate>=2&&bool(i.appearance);
 };
 auto coordinate_domain=[&](int coordinate,bool logical=false)->const std::vector<std::array<float,2>>*{
  if(logical&&independent&&coordinate<=1){const auto &owner=logical_coordinates[size_t(coordinate)];if(!owner||owner->size()!=old.positions.size())throw std::invalid_argument("Source UV bake requires its genuine logical source coordinate owner");return owner.get();}
  if(coordinate==0)return nullptr;
  if(coordinate==1){const auto *values=logical?typed_uv1:uv1;if(!values)throw std::invalid_argument("Source UV1 bake requires its exact coordinate domain");return values;}
  if(use_authored_extra(coordinate,logical)){
   if(!authored_primitive){
    authored_primitive=&detail::imported_sampling_primitive(*i.appearance,o.cancelled);
    if(i.appearance->source_vertices.size()!=old.positions.size())
     throw std::invalid_argument("Source MToon coordinate remap differs from the current mesh");
    for(const auto vertex:i.appearance->source_vertices){
     budget.work();
     if(vertex>=authored_primitive->mesh.positions.size())
      throw std::invalid_argument("Source MToon coordinate remap is outside the imported primitive");
    }
   }
   const auto *values=detail::imported_uv_set(*authored_primitive,coordinate);
   if(!values||values->size()!=authored_primitive->mesh.positions.size())
    throw std::invalid_argument("Source UV Bake cannot find the imported MToon coordinate set");
   return values;
  }
  const auto &maps=i.paint->source_maps();if(coordinate<2||coordinate>7||!maps)throw std::invalid_argument("Extra source UV bake requires its exact coordinate owner");auto found=maps->extra_uv_sets.find(uint32_t(coordinate));if(found==maps->extra_uv_sets.end()||!found->second||found->second->size()!=old.positions.size())throw std::invalid_argument("Extra source UV bake coordinate correspondence differs");return found->second.get();
 };
 if(result.mtoon)result.mtoon->validate();
 constexpr auto mask_slot=MToonSlot::UvMask;
 const auto mask_view=sampling_animation?original_role(int(mask_slot)):PaintSourceTexture{};
 const auto *mask_texture=mask_view.image?&result.mtoon->textures[size_t(mask_slot)]:nullptr;
 const auto *mask_domain=mask_texture?coordinate_domain(coordinate(*mask_texture),true):nullptr;
 const auto mask_vertices=mask_texture&&use_authored_extra(coordinate(*mask_texture),true)?
     std::span<const uint32_t>(i.appearance->source_vertices):std::span<const uint32_t>{};
 auto mapped=[&](const Plan &p,const Hit &h,float mask){
  const auto q=uv(old,p.domain,h,p.source_vertices);
  return p.animated
    ?detail::mtoon_uv_validated(*result.mtoon,MToonSlot(p.role),q,o.freeze_seconds,mask)
    :affine(q,p.transform);
 };
 constexpr float normal_step=.001f;
 const auto shift=[](Hit h,size_t axis){
  h.bary[0]-=normal_step;
  h.bary[axis]+=normal_step;
  return h;
 };
 std::vector<std::pair<Plan,std::shared_ptr<const Image>>> completed;std::optional<Raster> current;
 auto bake=[&](Plan p){
  if(!p.view.image)return p.view;
  p.domain=coordinate_domain(p.coord,p.logical);
  if(use_authored_extra(p.coord,p.logical))p.source_vertices=i.appearance->source_vertices;
  p.view.validate(unsigned(p.coord+1));p.view.image->validate();for(auto &[other,image]:completed)if(same(p,other)){auto out=p.view;out.image=image;out.texcoord=0;out.uv_transform={1,0,0,1,0,0};out.wrap_s=out.wrap_t=33071;return out;}
  uint32_t size=o.resolution?o.resolution:std::max({p.view.image->width,p.view.image->height,i.paint->resolution()});if(size_t(size)*size>o.max_image_pixels)throw std::length_error("Source UV output image pixel budget exceeded");size_t bytes=size_t(size)*size*4;if(bytes>o.max_output_bytes-result.image_bytes)throw std::length_error("Source UV output image budget exceeded");
  if(!current||current->size!=size){current.reset();current=raster(i.target,size,false,true,budget);}
  auto image=std::make_shared<Image>();image->width=image->height=size;image->rgba.assign(bytes,0);
  auto write_normal=[&](size_t at,std::array<float,4> value,std::array<float,2> q0,
                        float mask_x,float mask_y){
   const auto &h=current->hits[at];
   std::array<std::array<float,2>,3> oq,nq;
   for(size_t k=0;k<3;++k)nq[k]=i.target.uv[i.target.indices[size_t(h.face)*3+k]];
   if(p.animated){
    const auto qx=mapped(p,shift(h,1),mask_x),qy=mapped(p,shift(h,2),mask_y);
    oq[0]=q0;
    oq[1]={q0[0]+(qx[0]-q0[0])/normal_step,q0[1]+(qx[1]-q0[1])/normal_step};
    oq[2]={q0[0]+(qy[0]-q0[0])/normal_step,q0[1]+(qy[1]-q0[1])/normal_step};
   }else{
    for(size_t k=0;k<3;++k){
     Hit corner{h.face,{}};
     corner.bary[k]=1;
     oq[k]=mapped(p,corner,1);
    }
   }
    auto nf=frame(i.target,h,nq);if(!nf)throw std::runtime_error("Destination UV normal frame is degenerate");Vec3 world=nf->n;auto of=frame(old,h,oq);if(of){if(p.check_backface&&(std::abs(dot(of->t,nf->b))>1e-5f||std::abs(dot(of->b,nf->t))>1e-5f))throw std::invalid_argument("MToon1 backface normal frame rotates across UVs; preserve authored tangent transport before baking this material");Vec3 v{value[0]*2-1,value[1]*2-1,value[2]*2-1};if(length(v)>1e-8f)world=normalized(of->t*v.x+of->b*v.y+of->n*v.z);}Vec3 v{dot(world,nf->t),dot(world,nf->b),dot(world,nf->n)};value[0]=v.x*.5f+.5f;value[1]=v.y*.5f+.5f;value[2]=v.z*.5f+.5f;
   for(int k=0;k<4;++k)image->rgba[at*4+k]=byte(p.srgb&&k<3?linear_to_srgb(value[k]):value[k]);
  };
  using Sampler=detail::SourceUvSampler;
  const auto format=p.normal?Sampler::Output::LinearRgba:Sampler::Output::EncodedRgba;
  const size_t words_per_sample=Sampler::words(format);
  const size_t mask_probes=p.animated&&mask_texture?(p.normal?3:1):0;
  const size_t scratch_per_sample=2*(sizeof(Sampler::Coordinate)+words_per_sample*sizeof(uint32_t)+
    mask_probes*(sizeof(Sampler::Coordinate)+sizeof(uint32_t)))+sizeof(size_t);
  const size_t fixed_bytes=current->hits.size()*(sizeof(Hit)+sizeof(int32_t))+
    p.view.image->rgba.size()+Sampler::table_bytes+
    (mask_probes?mask_view.image->rgba.size()+Sampler::table_bytes:0);
  if(fixed_bytes>=o.max_working_bytes||(o.max_working_bytes-fixed_bytes)<scratch_per_sample)
   throw std::length_error("Source UV sampling working memory budget exceeded");
  const size_t capacity=std::min({Sampler::max_batch/std::max(size_t(1),mask_probes),current->hits.size(),
    (o.max_working_bytes-fixed_bytes)/scratch_per_sample});
  budget.cancel();
  auto sampler=detail::upload_source_uv_sampler(p.view,p.srgb,format,capacity);
  std::unique_ptr<Sampler> mask_sampler;
  if(mask_probes)
   mask_sampler=detail::upload_source_uv_sampler(mask_view,mask_texture->encoding==MToonEncoding::Srgb,
     Sampler::Output(mask_texture->channel),capacity*mask_probes);
  std::vector<Sampler::Coordinate> coordinates(capacity),mask_coordinates;
  std::vector<size_t> texels;
  std::vector<uint32_t> colors(capacity*words_per_sample),masks(capacity*mask_probes);
  mask_coordinates.reserve(capacity*mask_probes);
  texels.reserve(capacity);
  auto mask_at=[&](size_t index,size_t probe){
   return mask_probes?std::bit_cast<float>(masks[index*mask_probes+probe]):1.f;
  };
  auto flush=[&]{
   if(texels.empty())return;
   budget.cancel();
   if(mask_sampler){
    auto add_probe=[&](const Hit &hit){
     const auto q=detail::mtoon_uv_validated(*result.mtoon,mask_slot,uv(old,mask_domain,hit,mask_vertices),0,1);
     mask_coordinates.push_back({q[0],q[1]});
     budget.work();
    };
    for(const auto at:texels){
     const auto &h=current->hits[at];
     add_probe(h);
     if(p.normal){add_probe(shift(h,1));add_probe(shift(h,2));}
    }
    mask_sampler->read(mask_coordinates,std::span(masks).first(mask_coordinates.size()));
    budget.cancel();
   }
   for(size_t index=0;index<texels.size();++index){
    const auto q=mapped(p,current->hits[texels[index]],mask_at(index,0));
    coordinates[index]={q[0],q[1]};
   }
   sampler->read(std::span(coordinates).first(texels.size()),std::span(colors).first(texels.size()*words_per_sample));
   budget.cancel();
   if(p.normal){
    for(size_t index=0;index<texels.size();++index){
     std::array<float,4> color;
     for(size_t c=0;c<4;++c)color[c]=std::bit_cast<float>(colors[4*index+c]);
     const auto q0=coordinates[index];
     write_normal(texels[index],color,{q0.u,q0.v},mask_at(index,1),mask_at(index,2));
    }
   }else{
    for(size_t index=0;index<texels.size();++index)
     for(size_t c=0;c<4;++c)image->rgba[texels[index]*4+c]=uint8_t(colors[index]>>(8*c));
   }
   mask_coordinates.clear();
   texels.clear();
  };
  for(size_t at=0;at<current->hits.size();++at){
   if(at%size==0)budget.cancel();
   const auto &h=current->hits[at];
   if(h.face==UINT32_MAX)continue;
   texels.push_back(at);
   budget.work();
   if(texels.size()==capacity)flush();
  }
  flush();
  for(size_t at=0;at<current->hits.size();++at)if(current->hits[at].face==UINT32_MAX&&current->padding[at]>=0){auto from=size_t(current->padding[at]);std::copy_n(image->rgba.begin()+from*4,4,image->rgba.begin()+at*4);++result.padded_texels;}
  result.image_bytes+=bytes;completed.push_back({p,image});auto out=p.view;out.image=std::move(image);out.texcoord=0;out.uv_transform={1,0,0,1,0,0};out.wrap_s=out.wrap_t=33071;return out;
 };
 auto maps=std::make_shared<PaintSourceMaps>();if(auto source=i.paint->source_maps()){
  *maps=*source;
  PaintSourceTexture *dest[]={&maps->color,&maps->metal_rough,&maps->emission,&maps->normal,&maps->occlusion};
  for(size_t role=0;role<std::size(dest);++role){
   auto &slot=*dest[role];
   if(role==3&&!resolve_normal){slot={};continue;}
   Plan p;p.view=slot;p.coord=slot.texcoord;p.srgb=role==0||role==2;
   p.normal=role==3&&!result.normal_frames;p.transform=slot.uv_transform;slot=bake(p);
  }
  maps->uv1.reset();maps->extra_uv_sets.clear();
 }
 if(result.mtoon){auto original=*result.mtoon;for(size_t role=0;role<size_t(MToonSlot::Count);++role){Plan p;p.view=original_role(int(role));if(!p.view.image)continue;p.role=int(role);p.logical=true;auto &t=original.textures[role];p.coord=role==size_t(MToonSlot::Matcap)?0:coordinate(t);p.srgb=t.encoding==MToonEncoding::Srgb;p.normal=role==size_t(MToonSlot::Normal) && !result.normal_frames;p.check_backface=p.normal&&original.version()==MToonVersion::V1&&original.parameters.normal_enabled&&original.parameters.normal_scale!=0&&(original.parameters.cull!=MToonCull::Back||(original.parameters.outline!=MToonOutline::None&&original.parameters.outline_width>0));
   if(role==size_t(MToonSlot::Matcap)){result.mtoon_roles[role]=p.view;result.view_dependent[role]=true;continue;}
   auto q0=mtoon_uv(original,MToonSlot(role),{0,0},0,1),qx=mtoon_uv(original,MToonSlot(role),{1,0},0,1),qy=mtoon_uv(original,MToonSlot(role),{0,1},0,1);p.transform={qx[0]-q0[0],qy[0]-q0[0],qx[1]-q0[1],qy[1]-q0[1],q0[0],q0[1]};p.animated=sampling_animation&&role!=size_t(MToonSlot::UvMask)&&!(original.version()==MToonVersion::V0&&role==size_t(MToonSlot::OutlineWidth));result.mtoon_roles[role]=bake(p);
  }
  for(size_t role=0;role<size_t(MToonSlot::Count);++role)if(!result.view_dependent[role]){auto &t=result.mtoon->textures[role];t.texcoord=0;t.transform_texcoord=-1;t.offset={};t.scale={1,1};t.rotation=0;}
  if(result.animation_frozen){result.mtoon->parameters.scroll={};result.mtoon->parameters.rotation_speed=0;}
 }
 maps->validate_surface(i.target);result.maps=maps;current.reset();
 if(independent&&!prepared&&!normal_prepared&&(!old_bake||preserve_bake)&&i.target.indices==old.indices&&
    i.target.positions.size()==old.positions.size()&&i.target.uv==old.uv){
  bool identity=true;for(size_t v=0;v<i.source_vertices.size();++v){budget.work();identity&=i.source_vertices[v]==v;}
  if(identity){
   // The image roles move from their original logical sampling to this exact
   // writable atlas. Editable paint already lives here: preserve every sparse
   // owner/byte rather than roundtrip it through a second bilinear raster.
   result.layers=i.paint->layers();
   result.baked=old_bake;
   for(const auto &layer:result.layers){
    for(const auto &tile:layer.tiles)if(tile)result.layer_bytes+=sizeof(PaintTile);
    for(const auto &tile:layer.pbr_tiles)if(tile)result.layer_bytes+=sizeof(PaintColorTile);
    for(const auto &tile:layer.emission_tiles)if(tile)result.layer_bytes+=tile->storage_bytes();
   }
   if(result.layer_bytes>o.max_layer_bytes-result.baked_bytes)throw std::length_error("Source UV paint tile budget exceeded");
   budget.cancel();result.diagnostics.push_back("Original image roles explicitly resampled into the current atlas; editable paint layers retain exact sparse owners and bytes");
   return result;
  }
 }
 size_t tangent_bytes=old_bake&&!old_bake->maps.normal.rgba.empty()&&!result.normal_frames?old.indices.size()*sizeof(Tangent)*2:0;if(tangent_bytes>o.max_working_bytes||size_t(i.paint->resolution())*i.paint->resolution()*(sizeof(Hit)*2+sizeof(int32_t)*2)>o.max_working_bytes-tangent_bytes)throw std::length_error("Source UV layer transfer working memory budget exceeded");// A pristine captured source has no atlas-space edits to transfer. Its raw
 // UVs may be outside any unit tile; source textures above were sampled through
 // their exact own samplers, not through this legacy editable-layer raster.
 const bool transfer_layers=old_bake||std::any_of(i.paint->layers().begin(),i.paint->layers().end(),[](const auto &layer){
  return std::any_of(layer.tiles.begin(),layer.tiles.end(),[](const auto &tile){return bool(tile);})||
         std::any_of(layer.pbr_tiles.begin(),layer.pbr_tiles.end(),[](const auto &tile){return bool(tile);});
 });
 auto dest=raster(i.target,i.paint->resolution(),false,false,budget);auto source=transfer_layers?raster(old,i.paint->resolution(),true,true,budget):Raster{};uint32_t r=i.paint->resolution(),cols=r/32;result.layers=i.paint->layers();for(auto &layer:result.layers){layer.tiles.assign(size_t(cols)*cols,{});layer.pbr_tiles.assign(prepared?size_t(cols)*cols:0,{});}
 std::shared_ptr<BakedTextures> transferred;std::vector<Tangent> old_frames,new_frames;
 if(old_bake){transferred=std::make_shared<BakedTextures>();auto blank=[&](bool normal=false){Image m{r,r,std::vector<uint8_t>(size_t(r)*r*4)};if(normal)for(size_t n=0;n<m.rgba.size();n+=4){m.rgba[n]=m.rgba[n+1]=128;m.rgba[n+2]=m.rgba[n+3]=255;}return m;};transferred->maps.color=blank();transferred->maps.metal_rough=blank();transferred->maps.emission=blank();transferred->color_interpretation=old_bake->color_interpretation;transferred->normal_interpretation=old_bake->normal_interpretation;transferred->normal_field=old_bake->normal_field;if(prepared)transferred->maps.pbr_color=blank();transferred->coverage.assign(size_t(r)*r,0);if(!old_bake->maps.normal.rgba.empty()){transferred->maps.normal=blank(true);if(normal_prepared)transferred->maps.mtoon_normal=blank(true);if(!result.normal_frames){old_frames=tangent_corners(old,o.cancelled);new_frames=tangent_corners(i.target,o.cancelled);}}}
 std::vector<std::vector<std::shared_ptr<PaintTile>>> tiles(result.layers.size(),std::vector<std::shared_ptr<PaintTile>>(size_t(cols)*cols));
 std::vector<std::vector<std::shared_ptr<PaintColorTile>>> color_tiles(prepared?result.layers.size():0,std::vector<std::shared_ptr<PaintColorTile>>(prepared?size_t(cols)*cols:0));
 if(transfer_layers)for(uint32_t y=0;y<r;++y){budget.cancel();for(uint32_t x=0;x<r;++x){auto &h=dest.hits[size_t(y)*r+x];if(h.face==UINT32_MAX)continue;auto q=uv(old,nullptr,h);float px=q[0]*r-.5f,py=q[1]*r-.5f;int bx=int(std::floor(px)),by=int(std::floor(py));float fx=px-bx,fy=py-by;std::array<size_t,4> owners;std::array<float,4>w;for(int k=0;k<4;++k){int sx=std::clamp(bx+(k&1),0,int(r)-1),sy=std::clamp(by+(k>>1),0,int(r)-1);size_t at=size_t(sy)*r+sx;owners[k]=source.padding[at]>=0?size_t(source.padding[at]):at;w[k]=((k&1)?fx:1-fx)*((k>>1)?fy:1-fy);}
   if(transferred){budget.work();std::array<float,20> values{};float coverage=0;for(int k=0;k<4;++k){float a=old_bake->coverage[owners[k]]/255.f*w[k];if(a==0)continue;coverage+=a;size_t pos=owners[k]*4;for(int c=0;c<4;++c){float v=old_bake->maps.color.rgba[pos+c]/255.f;values[c]+=(c<3?srgb_to_linear(v):v)*a;if(prepared){float p=old_bake->maps.pbr_color.rgba[pos+c]/255.f;values[13+c]+=(c<3?srgb_to_linear(p):p)*a;}}for(int c=0;c<3;++c){values[4+c]+=old_bake->maps.metal_rough.rgba[pos+c]/255.f*a;values[7+c]+=srgb_to_linear(old_bake->maps.emission.rgba[pos+c]/255.f)*a;if(!old_bake->maps.normal.rgba.empty()){values[10+c]+=(old_bake->maps.normal.rgba[pos+c]/255.f*2-1)*a;if(normal_prepared)values[17+c]+=(old_bake->maps.mtoon_normal.rgba[pos+c]/255.f*2-1)*a;}}}
    if(coverage>1e-8f){for(auto &v:values)v/=coverage;if(!old_frames.empty()){auto of=tangent_frame(old,old_frames,h.face,h.bary),nf=tangent_frame(i.target,new_frames,h.face,h.bary);auto n=nf.to_tangent(of.to_world({values[10],values[11],values[12]}));values[10]=n.x;values[11]=n.y;values[12]=n.z;}size_t at=size_t(y)*r+x;transferred->coverage[at]=byte(coverage);for(int c=0;c<4;++c){transferred->maps.color.rgba[at*4+c]=byte(c<3?linear_to_srgb(values[c]):values[c]);if(prepared)transferred->maps.pbr_color.rgba[at*4+c]=byte(c<3?linear_to_srgb(values[13+c]):values[13+c]);}for(int c=0;c<3;++c){transferred->maps.metal_rough.rgba[at*4+c]=byte(values[4+c]);transferred->maps.emission.rgba[at*4+c]=byte(linear_to_srgb(values[7+c]));if(!old_bake->maps.normal.rgba.empty()){transferred->maps.normal.rgba[at*4+c]=byte(values[10+c]*.5f+.5f);if(normal_prepared)transferred->maps.mtoon_normal.rgba[at*4+c]=byte(values[17+c]*.5f+.5f);}}transferred->maps.metal_rough.rgba[at*4+3]=transferred->maps.emission.rgba[at*4+3]=255;}}
   for(size_t l=0;l<result.layers.size();++l){budget.work();std::array<PaintPixel,4> samples;for(int k=0;k<4;++k)samples[k]=i.paint->pixel(result.layers[l].id,uint32_t(owners[k]%r),uint32_t(owners[k]/r));PaintPixel value;for(int group=0;group<4;++group){int first=group==0?0:group==1?4:group==2?5:6,count=group==0?4:group==3?3:1;float coverage=0;for(int k=0;k<4;++k)coverage+=w[k]*samples[k].data[9+group]/255.f;value.data[9+group]=byte(coverage);if(coverage>1e-8f)for(int c=0;c<count;++c){bool srgb=(group==0&&c<3)||group==3;float sum=0;for(int k=0;k<4;++k){float v=samples[k].data[first+c]/255.f;if(srgb)v=srgb_to_linear(v);sum+=w[k]*samples[k].data[9+group]/255.f*v;}sum/=coverage;value.data[first+c]=byte(srgb?linear_to_srgb(sum):sum);}}
    float mask=0;for(int k=0;k<4;++k)mask+=w[k]*samples[k].data[13]/255.f;value.data[13]=byte(mask);if(value==PaintPixel{})continue;size_t at=size_t(y/32)*cols+x/32;if(!tiles[l][at]){if(sizeof(PaintTile)>o.max_layer_bytes-result.baked_bytes-result.layer_bytes)throw std::length_error("Source UV paint tile budget exceeded");result.layer_bytes+=sizeof(PaintTile);tiles[l][at]=std::make_shared<PaintTile>();result.layers[l].tiles[at]=tiles[l][at];}tiles[l][at]->pixels[size_t(y%32)*32+x%32]=value;
    if(prepared&&value.data[9]){budget.work();std::array<uint8_t,4> output{};float coverage=0;for(int k=0;k<4;++k)coverage+=w[k]*samples[k].data[9]/255.f;
     for(int c=0;c<4;++c){float sum=0;for(int k=0;k<4;++k){const auto p=i.paint->pbr_pixel(result.layers[l].id,uint32_t(owners[k]%r),uint32_t(owners[k]/r));float v=p[c]/255.f;if(c<3)v=srgb_to_linear(v);sum+=w[k]*samples[k].data[9]/255.f*v;}output[c]=byte(c<3?linear_to_srgb(sum/coverage):sum/coverage);}
     if(!color_tiles[l][at]){if(sizeof(PaintColorTile)>o.max_layer_bytes-result.baked_bytes-result.layer_bytes)throw std::length_error("Source UV PBR tile budget exceeded");result.layer_bytes+=sizeof(PaintColorTile);color_tiles[l][at]=std::make_shared<PaintColorTile>();result.layers[l].pbr_tiles[at]=color_tiles[l][at];}color_tiles[l][at]->pixels[size_t(y%32)*32+x%32]=output;
    }
   }
  }}
 if(transferred){transferred->validate(r);result.baked=std::move(transferred);}
 if(normal_prepared){
  // Layer transfer is complete. Do not keep its two scratch rasters alive
  // alongside the separately budgeted normal reprojection/replay workspace.
  dest=Raster{};source=Raster{};
  const size_t pixels=size_t(r)*r,bytes=pixels*8;if(pixels>o.max_image_pixels||bytes>o.max_output_bytes-result.image_bytes||bytes>o.max_layer_bytes-result.baked_bytes-result.layer_bytes)throw std::length_error("Intrinsic normal UV planes exceed output/storage budgets");
  auto layout=std::make_shared<SourceNormalUvLayout>();layout->source_vertices=i.source_vertices;layout->indices=i.target.indices;layout->uv=i.target.uv;layout->pins=i.target.uv_pins;layout->seams=i.target.uv_seams;const size_t mesh_bytes=layout->uv.size()*(2*sizeof(Vec3)+sizeof(std::array<float,2>))+layout->indices.size()*4+layout->pins.size()+layout->seams.size();if(mesh_bytes>=o.max_working_bytes)throw std::length_error("Normal UV replay geometry exceeds working budget");
  NormalPreparationOptions options;options.max_angular_error=o.max_normal_sample_error;options.max_working_bytes=o.max_working_bytes-mesh_bytes;options.max_samples=std::min<uint64_t>({64'000'000,o.max_raster_samples-result.raster_samples,(o.max_sample_operations-result.sample_operations)/12});options.cancelled=o.cancelled;if(!options.max_samples)throw std::length_error("Normal UV reprojection lacks raster/sampling budget");
  if(o.normal_sampling==SourceNormalUvMethod::RetainSource){
    result.normal_sampling=detail::retain_normal_sampling(i,result,o);
    if(result.baked&&result.normal_sampling->projection->sampling_domain->detail){
      auto baked=std::make_shared<BakedTextures>(*result.baked);
      const auto detail=result.normal_sampling->projection->sampling_domain->detail;
      baked->maps.normal=*detail->pbr;baked->maps.mtoon_normal=*detail->mtoon;
      baked->normal_authority=detail;baked->validate(r);result.baked=std::move(baked);
    }
    result.image_bytes+=bytes;result.layer_bytes+=bytes;
    if(result.mtoon){auto &normal=result.mtoon_roles[size_t(MToonSlot::Normal)];normal={};normal.image=result.normal_sampling->projection->mtoon;normal.wrap_s=normal.wrap_t=33071;normal.min_filter=normal.mag_filter=9729;}
  }else{
  auto projected=SourceNormalPreparationAccess::reproject(*i.paint,i.target,i.source_vertices,options);result.raster_samples+=size_t(projected.raster_samples);result.sample_operations+=8*pixels+2*size_t(projected.sampled_texels)+2*size_t(projected.source_constraints);if(result.raster_samples>o.max_raster_samples||result.sample_operations>o.max_sample_operations)throw std::length_error("Normal UV reprojection exceeds cumulative work budget");
  auto uv=std::make_shared<SourceNormalUvReprojection>();uv->layout=std::move(layout);uv->projection=projected.projection;uv->before_paint=i.paint;uv->before_material=i.current_material;uv->before_appearance=i.appearance;uv->before_deformation=i.current_deformation;uv->receipt.resolution=r;uv->receipt.accepted_sample_error=options.max_angular_error;uv->receipt.observed_sample_error=projected.observed_sample_error;uv->receipt.sampled_texels=projected.sampled_texels;uv->receipt.source_constraints=projected.source_constraints;uv->receipt.raster_samples=projected.raster_samples;uv->receipt.raster_budget=options.max_samples;uv->receipt.max_working_bytes=o.max_working_bytes;uv->validate(true,o.cancelled);result.normal_reprojection=std::move(uv);result.image_bytes+=bytes;result.layer_bytes+=bytes;
  if(result.mtoon){auto &normal=result.mtoon_roles[size_t(MToonSlot::Normal)];normal={};normal.image=result.normal_reprojection->projection->mtoon;normal.wrap_s=normal.wrap_t=33071;normal.min_filter=normal.mag_filter=9729;}
  }
  result.diagnostics.push_back("Intrinsic PBR/MToon and prepared detail normals retain fixed original attribute axes; source-aware sampled-quality UV receipt retained");
 }
 if(prepared&&i.target_polygon){
  // Release transfer scratch before the independently budgeted field raster.
  dest=Raster{};source=Raster{};
  auto descriptor=std::make_shared<PolygonColorSurface>();descriptor->topology=std::make_shared<const PolygonMesh>(i.target_polygon->topology);descriptor->field=i.target_polygon->colors;
  ColorPreparationOptions options;options.cancelled=o.cancelled;options.max_projection_error=i.current_material->color_preparation->receipt.accepted_projection_error;options.max_working_bytes=o.max_working_bytes;
  options.max_quality_cells=std::min<uint64_t>(options.max_quality_cells,o.max_sample_operations-result.sample_operations);
  if(!options.max_quality_cells)throw std::length_error("Current colour UV lacks quality-work budget");
  const auto remaining=o.max_raster_samples-result.raster_samples;if(!remaining)throw std::length_error("Current colour UV lacks raster budget");
  result.color_reprojection=reproject_source_corner_colors(i.paint,i.current_material,i.current_deformation,std::move(descriptor),i.target,i.source_vertices,options,remaining);
  result.raster_samples+=size_t(result.color_reprojection->uv_reprojection->receipt.raster_samples);
  result.sample_operations+=size_t(result.color_reprojection->projection->quality_cells);
  if(result.sample_operations>o.max_sample_operations)throw std::length_error("Current colour UV cumulative work exceeds policy");
 }
 budget.cancel();result.diagnostics.push_back("Original images/material IDs/raw avatar retained; derived RGBA8 textures resampled without material-factor flattening");result.diagnostics.push_back(result.normal_frames?"Raw source/canonical normal vectors retain original attribute frames through the sampling-atlas change":"Normal conversion matches current UV-derivative preview frames; original authored tangent4 remains retained");return result;
}
SourceUvBakeResult bake_source_uv(const SourceUvBakeInput &input,const SourceUvBakeOptions &options) {
  return bake_source_uv_impl(input,options,true);
}
static PaintSourceTexture resolve_polygon_base_color(const SculptObject &object,
    const PaintColorProjection &projection,Budget &budget) {
  const auto &paint=*object.painted;
  const auto &mesh=paint.mesh();
  const auto &source=*paint.source_maps();
  auto resolution=projection.vertex_rgba->width;
  if(source.color.image)resolution=std::max({resolution,source.color.image->width,source.color.image->height});
  const auto pixels=size_t(resolution)*resolution;
  if(pixels>budget.o.max_image_pixels||pixels*4>budget.o.max_output_bytes-budget.r.image_bytes||
     pixels*4>=budget.o.max_working_bytes)
    throw std::length_error("Prepared polygon color conversion exceeds its output budget");

  auto bounded=budget.o;
  bounded.max_working_bytes-=pixels*4;
  Budget work{bounded,budget.r};
  auto layout=raster(mesh,resolution,false,true,work);
  auto image=std::make_shared<Image>(Image{resolution,resolution,std::vector<uint8_t>(pixels*4)});
  PaintSourceTexture vertex;
  vertex.image=projection.vertex_rgba;
  vertex.wrap_s=vertex.wrap_t=33071;
  vertex.min_filter=vertex.mag_filter=9729;
  const std::array roles{RasterImageRole{&source.color,true},RasterImageRole{&vertex,false}};
  const auto mask=object.material.alpha==Material::AlphaMode::Mask?
      detail::PaintOverlayFactory::capture(paint,work.o.cancelled):nullptr;
  const auto mask_alpha=[&](size_t texel,const auto &samples,uint8_t rounded){
    if(!mask)return rounded;
    const auto r=paint.resolution();
    const size_t x=(2*(texel%resolution)+1)*r/(2*resolution);
    const size_t y=(2*(texel/resolution)+1)*r/(2*resolution);
    const auto owner=mask->padding()->at(y*r+x);
    const auto covers=[&](float base){
      std::array values{base,base};
      if(owner>=0){
        const auto at=size_t(owner);
        if(const auto &bake=mask->baked()){
          const float weight=bake->coverage.at(at)/255.f;
          values[1]=values[1]*(1-weight)+bake->maps.pbr_color.rgba.at(at*4+3)/255.f*weight;
        }
        for(const auto &layer:paint.layers())if(layer.visible&&layer.opacity>0){
          work.work();
          const auto &pixel=paint.pixel(layer.id,uint32_t(at%r),uint32_t(at/r));
          if(!pixel.data[9]||!pixel.data[13])continue;
          const float weight=(pixel.data[13]/255.f*layer.opacity)*(pixel.data[9]/255.f);
          const float alpha=paint.pbr_pixel(layer.id,uint32_t(at%r),uint32_t(at/r))[3]/255.f;
          for(auto &value:values)value=value*(1-weight)+alpha*weight;
        }
      }
      const auto threshold=object.material.alpha_cutoff;
      return std::array{byte(values[0])/255.f>=threshold,byte(values[1])/255.f>=threshold};
    };
    const float factor=object.material.color[3];
    const auto expected=covers((factor*samples[0][3])*samples[1][3]);
    const auto matches=[&](int value){
      return value>=0&&value<=255&&covers(factor*(value/255.f))==expected;
    };
    // Match both endpoints: leaving the Bake enabled and clearing it later
    // must agree with the source mask at covered texel centers.
    if(matches(rounded))return rounded;
    if(matches(rounded-1))return uint8_t(rounded-1);
    if(matches(rounded+1))return uint8_t(rounded+1);
    throw std::invalid_argument("Polygon color quantization cannot preserve both the intrinsic and baked alpha mask");
  };
  sample_material_raster(mesh,source,layout,roles,work,[&](size_t texel,const auto &samples){
    work.work();
    for(size_t channel=0;channel<4;++channel){
      const float linear=samples[0][channel]*samples[1][channel];
      image->rgba[texel*4+channel]=channel<3?byte(linear_to_srgb(linear)):mask_alpha(texel,samples,byte(linear));
    }
  });
  visit_material_padding(layout,work,[&](size_t texel,size_t owner){
    std::copy_n(image->rgba.begin()+owner*4,4,image->rgba.begin()+texel*4);
  });
  budget.r.image_bytes+=pixels*4;
  PaintSourceTexture result;
  result.image=std::move(image);
  result.wrap_s=result.wrap_t=33071;
  result.min_filter=result.mag_filter=9729;
  return result;
}
static std::vector<detail::NormalBakeVertex> polygon_bake_corners(const SculptObject &source,
    const Mesh &pose,const detail::AffineInteractionFrame &placement,const Budget &budget) {
  const auto &frames=*source.material_bindings->normal_frames;
  detail::PosedNormalFrames evaluated;
  if(frames.canonical){
    detail::NormalFrameLayout layout;
    layout.vertices=pose.indices;
    layout.corners.resize(layout.vertices.size());
    std::iota(layout.corners.begin(),layout.corners.end(),0u);
    evaluated=detail::normal_frame_preview(frames,layout,source.deformation.get(),budget.o.cancelled,4);
  }
  const auto tangents=frames.canonical?std::move(evaluated.tangents[2]):
                                      tangent_corners(pose,budget.o.cancelled);
  std::vector<detail::NormalBakeVertex> corners;
  corners.reserve(pose.indices.size());
  for(size_t c=0;c<pose.indices.size();++c){
    if((c&1023)==0)budget.cancel();
    const auto normal=frames.canonical?evaluated.normals[2].at(c):pose.normals.at(pose.indices[c]);
    const auto t=detail::placed_tangent(placement,tangents.at(c));
    corners.push_back(detail::normal_bake_vertex(detail::placed_normal(placement,normal),
        {t[0],t[1],t[2]},t[3],detail::NormalVertexBitangent::RawCross));
  }
  return corners;
}
detail::PolygonPaintConversion detail::resolve_polygon_source_maps(
    const SculptObject &source,const AffineTransform &world,const std::function<bool()> &cancelled,
    bool project_base_color) {
  const auto &rest=source.painted->mesh();
  const auto &raw=*source.painted->source_maps();
  SourceUvBakeOptions options;
  options.cancelled=cancelled;
  SourceUvBakeResult samples;
  auto maps=[&]{
    if(const auto &projection=source.painted->color_projection()){
      // Prepared UV0 roles already own the editable atlas. Fold the prepared
      // vertex factor into just the intrinsic PBR color, below all paint.
      auto result=std::make_shared<PaintSourceMaps>(raw);
      Budget budget{options,samples};
      if(project_base_color)result->color=resolve_polygon_base_color(source,*projection,budget);
      result->normal={};
      return result;
    }
    SourceUvBakeInput input;
    input.paint=source.painted;
    input.current_material=source.material_bindings;
    input.current_deformation=source.deformation;
    input.target=rest;
    input.source_vertices.resize(rest.positions.size());
    std::iota(input.source_vertices.begin(),input.source_vertices.end(),0u);
    const auto resolved=bake_source_uv_impl(input,options,false);
    samples.image_bytes=resolved.image_bytes;
    samples.raster_samples=resolved.raster_samples;
    samples.sample_operations=resolved.sample_operations;
    return std::make_shared<PaintSourceMaps>(*resolved.maps);
  }();

  // The polygon normal basis is the visible triangle's geometric UV0 frame.
  // Evaluate the original posed artist frame in the same placement, using
  // the original normal image and UV set, before encoding in that basis.
  auto normal_role=raw.normal;
  const auto bake=source.painted->baked();
  const auto &prepared=source.painted->normal_projection();
  if(prepared){
    // The intrinsic projection version 1 addresses the current writable UV0.
    normal_role={};
    normal_role.image=prepared->pbr;
    normal_role.wrap_s=normal_role.wrap_t=33071;
    normal_role.min_filter=normal_role.mag_filter=9729;
  }
  const auto paint_resolution=source.painted->resolution();
  auto resolution=paint_resolution;
  if(normal_role.image)resolution=std::max({resolution,normal_role.image->width,normal_role.image->height});
  const auto pixel_count=size_t(resolution)*resolution;
  PaintSourceTexture detail_role;
  if(bake&&!bake->maps.normal.rgba.empty()){
    detail_role.image=std::shared_ptr<const Image>(bake,&bake->maps.normal);
    detail_role.wrap_s=detail_role.wrap_t=33071;
    detail_role.min_filter=detail_role.mag_filter=9729;
  }
  if(pixel_count>options.max_image_pixels||pixel_count*4>options.max_output_bytes-samples.image_bytes)
    throw std::length_error("Polygon sampled normal conversion exceeds its output budget");
  const size_t detail_count=detail_role.image?size_t(paint_resolution)*paint_resolution:0;
  const size_t detail_bytes=detail_count*(sizeof(Vec3)+2*sizeof(uint32_t)+sizeof(uint8_t));
  const size_t canonical_bytes=detail_count&&!prepared?rest.indices.size()*
      (sizeof(NormalBakeVertex)+5*sizeof(Tangent)+3*sizeof(Vec3)+2*sizeof(uint32_t)):0;
  const size_t fixed=samples.image_bytes+pixel_count*4+detail_bytes+
      canonical_bytes+
      rest.indices.size()/3*sizeof(NormalBakeBasis)+
      rest.positions.size()*(2*sizeof(Vec3)+sizeof(std::array<float,2>))+
      rest.indices.size()*sizeof(uint32_t)+rest.uv_pins.size()+rest.uv_seams.size();
  const size_t raster_bytes=pixel_count*(sizeof(Hit)+2*sizeof(int32_t));
  if(fixed>=options.max_working_bytes||raster_bytes>=options.max_working_bytes-fixed)
    throw std::length_error("Polygon sampled normal conversion exceeds its working budget");
  const size_t normal_budget=(options.max_working_bytes-fixed-raster_bytes)/2;
  const auto placement=AffineInteractionFrame(world);
  auto intrinsic=source;
  if(bake){
    // The original prepared columns are identical with or without the
    // Bake. Capture them against the intrinsic plane and sample both roles
    // separately so Clear Bake can still expose the intrinsic result.
    intrinsic.painted=source.painted->snapshot();
    intrinsic.painted->clear_bake();
  }
  const auto normal=source_bake_normals(intrinsic,{},SourceBakeNormalOptions{
      normal_budget,cancelled,&placement,{},SourceBakeNormalPurpose::PolygonConversion});
  if(!normal||(normal_role.image&&!normal.accepts_filtered_textures()))
    throw std::invalid_argument("Polygon normal conversion lost its actual posed artist frame");
  options.max_working_bytes-=fixed+normal_budget;
  Budget budget{options,samples};
  auto layout=raster(rest,resolution,false,true,budget);
  const auto evaluated=source.deformation?std::optional{source.deformation->preview(rest)}:std::nullopt;
  const auto &pose=evaluated?*evaluated:rest;
  std::vector<NormalBakeBasis> bases;
  bases.reserve(rest.indices.size()/3);
  for(size_t c=0;c<rest.indices.size();c+=3){
    budget.cancel();
    std::array<Vec3,3> positions;
    std::array<std::array<float,2>,3> coordinates;
    for(size_t k=0;k<3;++k){
      const auto v=rest.indices[c+k];
      positions[k]=pose.positions[v];
      coordinates[k]=rest.uv[v];
    }
    bases.push_back(polygon_geometry_frame(positions,coordinates,world).basis);
  }
  Image projected{resolution,resolution,std::vector<uint8_t>(pixel_count*4)};
  constexpr std::array<uint8_t,4> neutral{128,128,255,255};
  for(size_t i=0;i<pixel_count;++i)
    std::copy(neutral.begin(),neutral.end(),projected.rgba.begin()+i*4);
  const std::array roles{RasterImageRole{&normal_role,false}};
  sample_material_raster(rest,raw,layout,roles,budget,[&](size_t at,const auto &values){
    budget.work();
    const auto &hit=layout.hits[at];
    const auto direction=normal_role.image
        ?normal.with_filtered_textures(hit.face,hit.bary,{values[0],{}})[0]
        :normal(hit.face,hit.bary)[0];
    const auto encoded=encode_normal_bake(bases[hit.face],direction);
    if(!encoded||encoded->quantized_angle_radians>.02)
      throw std::invalid_argument("Polygon normal conversion exceeds the atlas encoding tolerance");
    std::copy(encoded->rgba.begin(),encoded->rgba.end(),projected.rgba.begin()+at*4);
  });
  visit_material_padding(layout,budget,[&](size_t at,size_t owner){
    std::copy_n(projected.rgba.begin()+owner*4,4,projected.rgba.begin()+at*4);
  });
  std::vector<Vec3> baked_directions(detail_count);
  if(detail_count){
    if(resolution!=paint_resolution){
      layout={};
      layout=raster(rest,paint_resolution,false,true,budget);
    }
    const auto canonical=prepared?std::vector<NormalBakeVertex>{}:
                                  polygon_bake_corners(source,pose,placement,budget);
    const auto capture_detail=[&](const Hit &hit,const std::array<float,4> &sample){
      const Vec3 vector{sample[0]*2-1,sample[1]*2-1,sample[2]*2-1};
      const auto &basis=bases[hit.face];
      Vec3 direction;
      if(prepared){
        direction=normal.with_filtered_textures(hit.face,hit.bary,{sample,{}})[0];
      }else{
        const auto c=size_t(hit.face)*3;
        const auto frame=normal_bake_basis({canonical[c],canonical[c+1],canonical[c+2]},
            {hit.bary[0],hit.bary[1],hit.bary[2]},NormalFragmentBasis::RawColumns);
        direction=normalized(frame.t*vector.x+frame.b*vector.y+frame.n*vector.z);
      }
      // Preserve the encoded vector's magnitude for fractional coverage.
      return Vec3{dot(basis.t,direction),dot(basis.b,direction),
                  dot(basis.n,direction)}*length(vector);
    };
    const std::array detail_roles{RasterImageRole{&detail_role,false}};
    sample_material_raster(rest,raw,layout,detail_roles,budget,[&](size_t at,const auto &values){
      budget.work();
      baked_directions[at]=capture_detail(layout.hits[at],values[0]);
    });
    visit_material_padding(layout,budget,[&](size_t at,size_t owner){
      baked_directions[at]=baked_directions[owner];
    });
    // Bake padding has its own coverage and can extend past editable chart
    // padding. A topology edit can expose those previously hidden texels.
    // Resolve their frame from the same ordered, bounded Bake padding rule.
    std::vector<uint8_t> padding(detail_count,3);
    bool has_padding=false;
    for(size_t at=0;at<detail_count;++at){
      if((at&1023)==0)budget.cancel();
      if(!bake->coverage[at])continue;
      const bool on_chart=layout.hits[at].face!=UINT32_MAX;
      padding[at]=on_chart?1:0;
      has_padding|=!on_chart;
    }
    if(has_padding)detail::bake_padding::resolve(paint_resolution,64,padding,[&](auto pairs){
      for(const auto [target,source]:pairs){
        budget.work();
        const auto offset=size_t(target)*4;
        const auto &rgba=detail_role.image->rgba;
        const std::array value{rgba[offset]/255.f,rgba[offset+1]/255.f,rgba[offset+2]/255.f,1.f};
        baked_directions.at(target)=capture_detail(layout.hits.at(source),value);
      }
    },cancelled);
  }
  maps->normal.image=std::make_shared<const Image>(std::move(projected));
  maps->normal.wrap_s=maps->normal.wrap_t=33071;
  maps->normal.min_filter=maps->normal.mag_filter=9729;
  maps->normal_scale=1;
  maps->validate_surface(rest);
  budget.cancel();
  return {std::move(maps),std::move(baked_directions)};
}
SourcePaintBakeResult bake_source_paint(const SourceUvBakeInput &input,const Material &material,const SourceUvBakeOptions &options){
 material.validate();validate(input,options);
 if(!input.paint->source_sampling_prepared()||!input.paint->valid_source_sampling_attachment()||input.target.uv!=input.paint->mesh().uv||input.target.indices!=input.paint->mesh().indices||input.source_vertices.size()!=input.paint->mesh().positions.size())
  throw std::invalid_argument("Portable source material requires its exact current writable atlas");
 for(size_t v=0;v<input.source_vertices.size();++v){if((v&1023)==0&&options.cancelled&&options.cancelled())throw std::runtime_error("Portable source material cancelled");if(input.source_vertices[v]!=v)throw std::invalid_argument("Portable source material cannot relabel its writable vertex domain");}
 if(std::any_of(material.emissive.begin(),material.emissive.end(),[](float v){return v>1;}))throw std::invalid_argument("Portable HDR source material requires its precision-qualified export adapter");
 uint32_t r=options.resolution?options.resolution:input.paint->resolution();
 if(!options.resolution)if(const auto &source=input.paint->source_maps())for(const auto *role:{&source->color,&source->metal_rough,&source->emission,&source->normal,&source->occlusion})if(role->image)r=std::max({r,role->image->width,role->image->height});
 const size_t pixels=size_t(r)*r,bytes=pixels*20;
 if(pixels>options.max_image_pixels||bytes>options.max_output_bytes)throw std::length_error("Portable source material exceeds image output budget");
 const uint64_t operations=uint64_t(pixels)*(32+4*input.paint->layers().size());
 if(operations>=options.max_sample_operations)throw std::length_error("Portable source material exceeds sampling work budget");
 auto bounded=options;bounded.max_output_bytes-=bytes;bounded.max_sample_operations-=size_t(operations);
 if(!bounded.max_output_bytes)throw std::length_error("Portable source material lacks original-role output budget");
 SourcePaintBakeResult result;result.sampling=bake_source_uv(input,bounded);
 const auto retained=result.sampling.image_bytes+result.sampling.layer_bytes+result.sampling.baked_bytes+bytes;
 if(retained>=bounded.max_working_bytes)throw std::length_error("Portable source output exceeds raster working budget");
 bounded.max_working_bytes-=retained;
 Budget budget{bounded,result.sampling};
 auto layout=raster(input.target,r,false,true,budget);
 auto maps=std::make_shared<TextureMaps>();auto roles=std::make_shared<PaintSourceMaps>(*result.sampling.maps);
 // A finite portable paint image has its own linear, clamped sampling. Original
 // sampler metadata remains in the source and per-role preparation result.
 for(auto *slot:{&roles->color,&roles->metal_rough,&roles->emission,&roles->normal,&roles->occlusion})slot->min_filter=slot->mag_filter=9729;
 maps->source_maps=std::move(roles);
 for(auto *image:{&maps->color,&maps->metal_rough,&maps->emission,&maps->color_coverage,&maps->emission_coverage}){image->width=image->height=r;image->rgba.assign(pixels*4,0);}
 const PaintSourceMaps empty;const auto &source=input.paint->source_maps()?*input.paint->source_maps():empty;const auto &mesh=input.paint->mesh();
 const bool source_emission=material.emissive!=std::array<float,3>{};
 if(compute_backend()!="CPU"){
  const detail::SourceMaterialRaster::Roles roles{
      source.color.image?&source.color:nullptr,source.metal_rough.image?&source.metal_rough:nullptr,
      source_emission&&source.emission.image?&source.emission:nullptr,source.occlusion.image?&source.occlusion:nullptr};
  for(const auto *role:roles)if(role)role->validate(source.coordinate_count());
  const auto raster_bytes=layout.hits.capacity()*sizeof(Hit)+layout.padding.capacity()*sizeof(int32_t);
  if(raster_bytes>=bounded.max_working_bytes)
   throw std::length_error("Portable source material exceeds raster working budget");
  auto device=detail::create_source_material_raster(*input.paint,material,roles,source.occlusion_strength,r,
      bounded.max_working_bytes-raster_bytes,options.cancelled);
  std::vector<uint32_t> texels;
  texels.reserve(device->capacity());
  std::vector<paint_compute::Output> output(device->capacity());
  const auto flush=[&]{
   if(texels.empty())return;
   device->read_material(texels,[&](unsigned role,std::span<RoleSampler::Coordinate> coordinates){
    const int set=roles[role]->texcoord;
    for(size_t i=0;i<texels.size();++i){
     if((i&1023)==0)budget.cancel();
     const auto &hit=layout.hits[texels[i]];
     const auto uv=source_texture_uv(mesh,source,set,hit.face,hit.bary);
     coordinates[i]={uv[0],uv[1]};
    }
   },std::span(output).first(texels.size()),options.cancelled);
   for(size_t i=0;i<texels.size();++i){
    const auto offset=size_t(texels[i])*4;
    const auto &pixel=output[i];
    std::copy_n(pixel.color,4,maps->color.rgba.data()+offset);
    std::copy_n(pixel.orm,4,maps->metal_rough.rgba.data()+offset);
    std::copy_n(pixel.emission,4,maps->emission.rgba.data()+offset);
    maps->color_coverage.rgba[offset]=pixel.color_coverage;
    maps->emission_coverage.rgba[offset]=pixel.emission_coverage;
    maps->color_coverage.rgba[offset+3]=maps->emission_coverage.rgba[offset+3]=255;
    maps->transparent|=pixel.transparent!=0;
   }
   texels.clear();
  };
  for(size_t at=0;at<layout.padding.size();++at){
   if((at&1023)==0)budget.cancel();
   if(layout.padding[at]!=int32_t(at))continue;
   texels.push_back(uint32_t(at));
   if(texels.size()==device->capacity())flush();
  }
  flush();
 }else{
  const auto packet=detail::PaintOverlayFactory::capture(*input.paint,options.cancelled);
  const std::array roles_to_sample{RasterImageRole{&source.color,true},RasterImageRole{&source.metal_rough,false},
     RasterImageRole{source_emission?&source.emission:nullptr,true},RasterImageRole{&source.occlusion,false}};
  sample_material_raster(mesh,source,layout,roles_to_sample,budget,
    [&](size_t at,const auto &samples){
  const auto overlay=material_overlay(*packet,r,at);
  const auto &[base,orm,emission,occlusion]=samples;
  std::array<float,4> colour;for(size_t k=0;k<4;++k)colour[k]=material.color[k]*base[k]*(1-overlay[3][0])+overlay[0][k];
  const float ao=(1-source.occlusion_strength*(1-occlusion[0]))*(1-overlay[1][3])+overlay[1][0];
  const std::array<float,4> combined{ao,material.roughness*orm[1]*(1-overlay[3][2])+overlay[1][1],material.metallic*orm[2]*(1-overlay[3][1])+overlay[1][2],1};
  for(size_t k=0;k<4;++k){maps->color.rgba[at*4+k]=byte(k<3?linear_to_srgb(colour[k]):colour[k]);maps->metal_rough.rgba[at*4+k]=byte(combined[k]);}
  for(size_t k=0;k<3;++k){const float glow=material.emissive[k]*emission[k]*(1-overlay[3][3])+overlay[2][k]+overlay[4][k];if(glow>1)throw std::invalid_argument("Portable source paint radiance exceeds byte material representation");maps->emission.rgba[at*4+k]=byte(linear_to_srgb(glow));}
  maps->emission.rgba[at*4+3]=maps->color_coverage.rgba[at*4+3]=maps->emission_coverage.rgba[at*4+3]=255;
  maps->color_coverage.rgba[at*4]=byte(overlay[3][0]);maps->emission_coverage.rgba[at*4]=byte(overlay[3][3]);maps->transparent|=colour[3]<.999f;
  });
 }
 visit_material_padding(layout,budget,[&](size_t at,size_t owner){
  for(auto *image:{&maps->color,&maps->metal_rough,&maps->emission,&maps->color_coverage,&maps->emission_coverage})
   std::copy_n(image->rgba.data()+4*owner,4,image->rgba.data()+4*at);
 });
 result.sampling.image_bytes+=bytes;result.sampling.sample_operations+=size_t(operations);if(result.sampling.sample_operations>options.max_sample_operations)throw std::length_error("Portable source material exceeds cumulative sampling budget");
 auto adopted=adopt_source_uv_bake(result.sampling);
 if(adopted.material_bindings){
  auto binding=std::make_shared<SourceMaterialBindings>(*adopted.material_bindings);
  for(size_t role=0;role<binding->roles.size();++role)if(binding->roles[role].image&&!result.sampling.view_dependent[role])
    binding->roles[role].min_filter=binding->roles[role].mag_filter=9729;
  binding->validate();result.material_bindings=std::move(binding);
 }
 result.textures=std::move(maps);budget.cancel();return result;
}
detail::SourcePaintPhysicalResult detail::bake_source_paint_physical(
    const SourceUvBakeInput &input,const Material &material,
    const SourceUvBakeOptions &options) {
 material.validate();
 if(options.cancelled&&options.cancelled())throw std::runtime_error("Physical source material cancelled");
 if((options.resolution&&(options.resolution<64||options.resolution>4096))||options.padding>64||
    !options.max_vertices||options.max_vertices>2'000'000||
    !options.max_triangles||options.max_triangles>2'000'000||
    !options.max_layer_bytes||options.max_layer_bytes>128*1024*1024||
    size_t(options.normal_sampling)>1||size_t(options.animation)>1||
    !std::isfinite(options.freeze_seconds)||options.freeze_seconds<0||options.freeze_seconds>1e9||
    !std::isfinite(options.max_normal_sample_error)||options.max_normal_sample_error<0||options.max_normal_sample_error>.25||
    !options.max_image_pixels||options.max_image_pixels>16*1024*1024||
    !options.max_output_bytes||options.max_output_bytes>1024ull*1024*1024||
    !options.max_working_bytes||options.max_working_bytes>512*1024*1024||
    !options.max_raster_samples||options.max_raster_samples>1024ull*1024*1024||
    !options.max_sample_operations||options.max_sample_operations>1024ull*1024*1024)
  throw std::invalid_argument("Invalid physical source compilation bounds");
 if(!input.paint||input.paint->in_stroke()||!input.paint->source_sampling_prepared()||
    !input.paint->valid_source_sampling_attachment()||input.paint->paint_sampling_domain())
  throw std::invalid_argument("Physical portable material requires its owning original-source atlas");
 if(!(input.paint->has_physical_emission()||detail::hdr_emission(material.emissive)||
      (input.current_material&&detail::physical_emission(*input.current_material))))
  throw std::invalid_argument("Physical portable material has no actual float authority");
 if(input.target.positions.size()>options.max_vertices||input.paint->mesh().positions.size()>options.max_vertices||
    input.target.indices.size()/3>options.max_triangles||input.paint->mesh().indices.size()/3>options.max_triangles)
  throw std::length_error("Physical source geometry exceeds budget before staging");
 uint32_t r=options.resolution?options.resolution:input.paint->resolution();
 if(!options.resolution)if(const auto &source=input.paint->source_maps())
  for(const auto *role:{&source->color,&source->metal_rough,&source->emission,&source->normal,&source->occlusion})
   if(role->image)r=std::max({r,role->image->width,role->image->height});
 const uint64_t pixels=uint64_t(r)*r;
 // Keep the float source field until factorization completes. Reserve its
 // image and the emission-free staging copies before creating any of them.
 if(pixels>options.max_image_pixels||pixels>options.max_output_bytes/4||
    pixels>options.max_working_bytes/(sizeof(std::array<float,3>)+4))
  throw std::length_error("Physical source field exceeds image/working budget");
 const uint64_t physical_work=pixels*(32+4*input.paint->layers().size());
 if(physical_work>=options.max_sample_operations)
  throw std::length_error("Physical source field exceeds sampling budget before compilation");
 size_t scratch=size_t(pixels)*(sizeof(std::array<float,3>)+4)+sizeof(PaintedMesh);
 auto charge=[&](size_t n,size_t unit){
  if(scratch>options.max_working_bytes||n>(options.max_working_bytes-scratch)/unit)
   throw std::length_error("Physical source staging exceeds working budget");
  scratch+=n*unit;
 };
 charge(input.target.positions.size()+input.target.normals.size(),sizeof(Vec3));
 charge(input.target.uv.size(),sizeof(std::array<float,2>));
 charge(input.target.indices.size()+input.source_vertices.size(),sizeof(uint32_t));
 charge(input.target.uv_pins.size()+input.target.uv_seams.size(),1);
 charge(1,sizeof(detail::PaintOverlayPacket));
 charge(1,512); // Initial buckets for three bounded capture owner sets.
 for(const auto &layer:input.paint->layers()) {
  if(options.cancelled&&options.cancelled())throw std::runtime_error("Physical source material cancelled");
  charge(1,sizeof(PaintLayer));charge(layer.name.size()+1,1);
  charge(layer.tiles.size()+layer.pbr_tiles.size()+layer.emission_tiles.size(),sizeof(std::shared_ptr<const PaintTile>));
  // Capture copies the visible metadata vectors and builds three temporary
  // owner sets. Bound those allocations before entering its factory.
  if(layer.visible&&layer.opacity>0){
   charge(1,sizeof(detail::PaintOverlayLayer));
   charge(layer.tiles.size()+layer.pbr_tiles.size()+layer.emission_tiles.size(),sizeof(std::shared_ptr<const PaintTile>));
   for(const auto &tile:layer.tiles)if(tile)charge(1,64);
   for(const auto &tile:layer.pbr_tiles)if(tile)charge(1,64);
   for(const auto &tile:layer.emission_tiles)if(tile)charge(1,64);
  }
  for(const auto &tile:layer.tiles)if(tile&&std::any_of(tile->pixels.begin(),tile->pixels.end(),[](const auto &p){return p.data[6]||p.data[7]||p.data[8]||p.data[12];}))
   charge(1,sizeof(PaintTile));
 }
 auto packet=detail::PaintOverlayFactory::capture(*input.paint,options.cancelled);
 charge(packet->storage_bytes(),1);
 SourceUvBakeOptions bounded=options;
 bounded.max_sample_operations-=size_t(physical_work);
 if(scratch>=bounded.max_working_bytes||pixels*4>=bounded.max_output_bytes)
  throw std::length_error("Physical source compiler lacks remaining material budget");
 bounded.max_working_bytes-=scratch;bounded.max_output_bytes-=size_t(pixels)*4;
 auto safe=input;safe.paint=detail::EmissionExportAccess::without_emission(*input.paint);
 if(safe.current_material){auto binding=std::make_shared<SourceMaterialBindings>(*safe.current_material);
  binding->physical_emission.reset();binding->native_reference.emission={};safe.current_material=std::move(binding);}
 if(safe.native_material)safe.native_material->emission={};
 auto safe_material=material;safe_material.emissive={};
 SourcePaintPhysicalResult result;
 result.material=bake_source_paint(safe,safe_material,bounded);
 auto &sampling=result.material.sampling;
 sampling.sample_operations+=size_t(physical_work);
 // This second pass uses the identical owning triangle/barycentric/padding
 // raster as the other channels, with its work added to the same counters.
 auto raster_bounds=options;
 size_t held=sampling.image_bytes;
 if(sampling.layer_bytes>SIZE_MAX-held)throw std::length_error("Physical source staging byte overflow");
 held+=sampling.layer_bytes;
 if(sampling.baked_bytes>SIZE_MAX-held)throw std::length_error("Physical source staging byte overflow");
 held+=sampling.baked_bytes;
 if(held>=bounded.max_working_bytes)throw std::length_error("Physical source retained material exceeds working budget");
 raster_bounds.max_working_bytes=bounded.max_working_bytes-held;
 Budget budget{raster_bounds,sampling};
 const auto layout=raster(input.target,r,false,true,budget);
 std::vector<std::array<float,3>> radiance(size_t(pixels),std::array<float,3>{});
 std::array<float,3> peak{};
 const PaintSourceMaps empty;
 const auto &source=input.paint->source_maps()?*input.paint->source_maps():empty;
 auto background=material.emissive;
 if(input.current_material&&input.current_material->physical_emission)
  background=*input.current_material->physical_emission;
 const auto *emission=source.emission.image&&background!=std::array<float,3>{}?&source.emission:nullptr;
 const auto store=[&](size_t at,const std::array<float,3> &value){
  for(size_t k=0;k<3;++k){
   budget.work();
   radiance[at][k]=value[k];
   peak[k]=std::max(peak[k],value[k]);
  }
 };
 if(compute_backend()!="CPU"){
  using Device=detail::EmissionRasterDevice;
  constexpr auto per_sample=sizeof(Device::MappedSample)+sizeof(Device::Radiance);
  const auto staging=layout.hits.capacity()*sizeof(Hit)+layout.padding.capacity()*sizeof(int32_t)+
      detail::emission_raster_staging_bytes(*input.paint)+r*sizeof(detail::SourceTextureAxis)+
      (emission?emission->image->rgba.size():0);
  if(staging>=raster_bounds.max_working_bytes)
   throw std::length_error("Physical source emission exceeds raster sampling working budget");
  const size_t capacity=std::min({Device::mapped_batch,layout.padding.size(),
      (raster_bounds.max_working_bytes-staging)/(2*per_sample)});
  if(!capacity)throw std::length_error("Physical source emission lacks raster sampler batch storage");
  if(emission)emission->validate(source.coordinate_count());
  auto device=detail::create_mapped_emission_raster_device(*input.paint,emission,background,r,capacity,options.cancelled);
  std::vector<Device::MappedSample> samples;
  samples.reserve(capacity);
  std::vector<Device::Radiance> values(capacity);
  const auto flush=[&]{
   if(samples.empty())return;
   device->read_mapped(samples,std::span(values).first(samples.size()),options.cancelled);
   for(size_t i=0;i<samples.size();++i)store(samples[i].texel,values[i]);
   samples.clear();
  };
  for(size_t at=0;at<layout.padding.size();++at){
   if((at&1023)==0)budget.cancel();
   if(layout.padding[at]!=int32_t(at))continue;
   std::array<float,2> uv{};
   if(emission){
    const auto &hit=layout.hits[at];
    uv=source_texture_uv(input.paint->mesh(),source,emission->texcoord,hit.face,hit.bary);
   }
   samples.push_back({uint32_t(at),uv[0],uv[1]});
   if(samples.size()==capacity)flush();
  }
  flush();
 }else{
  const std::array roles_to_sample{RasterImageRole{emission,true}};
  sample_material_raster(input.paint->mesh(),source,layout,roles_to_sample,budget,
      [&](size_t at,const auto &samples){
   const auto overlay=material_overlay(*packet,r,at);
   std::array<float,3> value;
   for(size_t k=0;k<3;++k){
    const double channel=double(background[k])*samples[0][k]*(1-overlay[3][3])+overlay[2][k]+overlay[4][k];
    if(!std::isfinite(channel)||channel<0||channel>30000)
     throw std::invalid_argument("Physical portable radiance is outside its actual finite range");
    value[k]=float(channel);
   }
   store(at,value);
  });
 }
 visit_material_padding(layout,budget,[&](size_t at,size_t owner){
  for(size_t k=0;k<3;++k)budget.work();
  radiance[at]=radiance[owner];
 });
 result.strength=std::max({1.f,peak[0],peak[1],peak[2]});
 for(size_t k=0;k<3;++k)result.factor[k]=peak[k]/result.strength;
 result.emission={r,r,std::vector<uint8_t>(size_t(pixels)*4)};
 for(size_t at=0;at<pixels;++at){
  if((at&1023)==0)budget.cancel();
  for(size_t k=0;k<3;++k){budget.work();const auto actual=radiance[at][k];
   const auto q=byte(linear_to_srgb(peak[k]>0?actual/peak[k]:0));result.emission.rgba[at*4+k]=q;
   const double restored=double(srgb_to_linear(q/255.f))*result.factor[k]*result.strength;
   const double error=std::abs(double(actual)-restored);
   result.maximum_absolute_error=std::max(result.maximum_absolute_error,error);
   if(actual>0){++result.nonzero_samples;result.maximum_relative_error=std::max(result.maximum_relative_error,error/actual);
    if(restored==0)++result.erased_nonzero_samples;}
  }
  result.emission.rgba[at*4+3]=255;
 }
 sampling.image_bytes+=size_t(pixels)*4;
 if(sampling.image_bytes>options.max_output_bytes)throw std::length_error("Physical source aggregate images exceed output budget");
 budget.cancel();return result;
}
struct SourceUvBakeAccess {
 static std::shared_ptr<PaintedMesh> adopt(const SourceUvBakeResult &result,
                                         const std::function<bool()> &cancelled) {
  const auto &old=*result.original_paint;
  if(result.layers.size()!=old.layers_.size() || result.layers.empty() || result.layers.size()>16 ||
     result.active_layer!=old.active_ || old.revision_==UINT64_MAX)
    throw std::invalid_argument("Source UV adoption cannot replace layer identity or active selection");
  const size_t columns=old.resolution()/PaintTile::size, count=columns*columns;
  if((result.baked?result.baked->normal_field:nullptr)!=(old.baked_?old.baked_->normal_field:nullptr))
    throw std::invalid_argument("UV adoption cannot drop, invent or replace the original resolved normal field");
  if(old.baked_&&old.baked_->normal_field&&(!result.original_material||
      result.original_material->canonical_attributes!=old.baked_->normal_field->origin()))
    throw std::invalid_argument("UV adoption lost the original resolved normal attribute authority");
  size_t tiles=0,color_tiles=0,emission_bytes=0;const bool prepared=bool(old.color_projection_),normal_prepared=bool(old.normal_projection_);
  for(size_t layer=0;layer<result.layers.size();++layer) {
   const auto &a=result.layers[layer],&b=old.layers_[layer];
   if(a.id!=b.id || a.name!=b.name || a.visible!=b.visible || a.opacity!=b.opacity || a.tiles.size()!=count)
    throw std::invalid_argument("Source UV adoption differs from original editable layer metadata");
   tiles+=std::count_if(a.tiles.begin(),a.tiles.end(),[](const auto &tile){return bool(tile);});
   if(a.pbr_tiles.size()!=(prepared?count:0))throw std::invalid_argument("Source UV PBR layer grid differs from color preparation");
   color_tiles+=std::count_if(a.pbr_tiles.begin(),a.pbr_tiles.end(),[](const auto &tile){return bool(tile);});
   if(!std::ranges::equal(a.emission_tiles,b.emission_tiles,[](const auto &x,const auto &y){
       return x==y&&!x.owner_before(y)&&!y.owner_before(x);
     }))
    throw std::invalid_argument("Source UV adoption changed its exact FLOAT paint owners");
   for(const auto &tile:a.emission_tiles)if(tile)emission_bytes+=tile->storage_bytes();
  }
  if((bool(result.normal_reprojection)||bool(result.normal_sampling))!=normal_prepared||(result.normal_reprojection&&result.normal_sampling))throw std::invalid_argument("Source UV adoption cannot drop or invent intrinsic normal authority");
  if(result.baked&&result.baked->normal_authority&&!result.normal_sampling)
    throw std::invalid_argument("Retained normal identity requires source-owning sampling-domain adoption");
  if(result.normal_sampling){const auto &u=*result.normal_sampling;if(u.before_paint!=result.original_paint||u.before_material!=result.original_material||u.before_deformation!=result.original_deformation||u.before_appearance!=result.original_appearance||!u.layout||u.layout->source_vertices!=result.source_vertices)throw std::invalid_argument("Retained normal adoption differs from its own source lease");u.validate(true,cancelled);u.validate_current(result.target,result.appearance.get(),cancelled);}
  if(result.normal_reprojection){const auto &u=*result.normal_reprojection;if(u.before_paint!=result.original_paint||u.before_material!=result.original_material||u.before_deformation!=result.original_deformation||u.before_appearance!=result.original_appearance||!u.layout||u.layout->source_vertices!=result.source_vertices)throw std::invalid_argument("Normal UV adoption before-state differs from its detached source lease");u.validate(true,cancelled);u.validate_current(result.target,result.appearance.get(),cancelled);}
  if(bool(result.baked)!=bool(old.baked_) || (result.baked&&(result.baked->color_interpretation!=old.baked_->color_interpretation||result.baked->normal_interpretation!=old.baked_->normal_interpretation)))
   throw std::invalid_argument("Source UV adoption cannot drop or invent a baked base");
  size_t bytes=tiles*sizeof(PaintTile)+color_tiles*sizeof(PaintColorTile)+(prepared?size_t(old.resolution())*old.resolution()*4:0)+(normal_prepared?size_t(old.resolution())*old.resolution()*8:0);
  bytes+=emission_bytes;
  if(result.baked){result.baked->validate(old.resolution());bytes+=result.baked->storage_bytes();}
  if(bytes>128*1024*1024)throw std::length_error("Source UV adoption exceeds combined paint storage budget");
  if(!result.maps)throw std::invalid_argument("Source UV adoption lacks its generic source table");
  if(result.color_reprojection&&result.color_reprojection->paint_sampling){
   const auto &node=*result.color_reprojection->paint_sampling;
   if(!result.normal_sampling||!node.layout()||node.before_paint()!=result.original_paint||
      node.before_material()!=result.original_material||node.before_deformation()!=result.original_deformation||
      node.before_appearance()!=result.original_appearance||node.layout()->source_vertices!=result.source_vertices||
      result.normal_sampling->metadata_sampling_domain!=node.domain())
    throw std::invalid_argument("Lossless UV adoption lost its independent paint/normal source leases");
   PaintSamplingLimits limits;limits.cancelled=cancelled;
   node.validate(true,cancelled);node.validate_current(result.target,cancelled);
   auto replay=retain_source_corner_paint(result.original_paint,result.original_material,result.original_deformation,
     node.current_descriptor(),result.target,result.source_vertices,node.domain(),limits);
   auto paint=rebind_paint_sampling_geometry(*replay.paint,node.geometry_attachment(),limits);
   paint=adopt_retained_paint_normal(*paint,*result.normal_sampling,limits);
   // Result payloads must be the actual unchanged grid, not an independently
   // supplied raster that merely shares the recipe or a coverage checksum.
   const auto expected_maps=paint->source_maps();
   if(expected_maps?expected_maps!=result.maps:!result.maps->empty())
    throw std::invalid_argument("Lossless UV result replaced its retained maps or baked owner");
   if(result.baked){
    const auto &a=*paint->baked(),&b=*result.baked;
    auto images=[](const TextureMaps &m){return std::array<const Image*,10>{&m.color,&m.metal_rough,&m.emission,&m.color_coverage,&m.normal,&m.baked_normal,&m.baked_coverage,&m.emission_coverage,&m.pbr_color,&m.mtoon_normal};};
    if(a.coverage!=b.coverage||a.normal_authority!=b.normal_authority||a.maps.transparent!=b.maps.transparent||
       a.maps.pbr_transparent!=b.maps.pbr_transparent||a.maps.source_only!=b.maps.source_only||
       a.maps.source_maps!=b.maps.source_maps||a.maps.baked_base!=b.maps.baked_base||
       a.maps.color_projection!=b.maps.color_projection||a.maps.normal_projection!=b.maps.normal_projection)
     throw std::invalid_argument("Lossless UV result replaced its captured baked metadata");
    auto x=images(a.maps),y=images(b.maps);for(size_t n=0;n<x.size();++n)
     if(x[n]->width!=y[n]->width||x[n]->height!=y[n]->height||x[n]->rgba!=y[n]->rgba)
      throw std::invalid_argument("Lossless UV result replaced its captured baked pixels");
   }
   const auto &expected=paint->layers();for(size_t n=0;n<expected.size();++n)
    if(expected[n].tiles!=result.layers[n].tiles||expected[n].pbr_tiles!=result.layers[n].pbr_tiles)
     throw std::invalid_argument("Lossless UV result replaced its editable grid owners");
   result.color_reprojection->validate();
   return paint;
  }
  result.maps->validate();
  PaintSourceMaps empty;const auto &before=old.source_maps_?*old.source_maps_:empty;
  if(before.normal_scale!=result.maps->normal_scale || before.occlusion_strength!=result.maps->occlusion_strength)
   throw std::invalid_argument("Source UV adoption changed authored normal or AO strength");
  std::array<const PaintSourceTexture*,5> source{&before.color,&before.metal_rough,&before.emission,&before.normal,&before.occlusion};
  std::array<const PaintSourceTexture*,5> target{&result.maps->color,&result.maps->metal_rough,&result.maps->emission,&result.maps->normal,&result.maps->occlusion};
  for(size_t n=0;n<source.size();++n) {
   const auto &a=*source[n],&b=*target[n];
   if(bool(a.image)!=bool(b.image) || (b.image &&
      (b.texcoord!=0 || b.uv_transform!=std::array<float,6>{1,0,0,1,0,0} ||
       b.wrap_s!=33071 || b.wrap_t!=33071 || b.min_filter!=a.min_filter || b.mag_filter!=a.mag_filter)))
    throw std::invalid_argument("Source UV adoption changed slot presence or derived sampling contract");
  }
  PaintSurfaceOptions surface;surface.cancelled=cancelled;
  auto paint=std::shared_ptr<PaintedMesh>(new PaintedMesh(result.target,old.resolution(),surface));
  if(cancelled&&cancelled())throw std::runtime_error("Source UV adoption cancelled");
  paint->source_maps_=result.maps->empty()?nullptr:std::make_shared<const PaintSourceMaps>(*result.maps);
  paint->layers_=result.layers;paint->baked_=result.baked;if(normal_prepared)paint->normal_projection_=result.normal_sampling?result.normal_sampling->projection:result.normal_reprojection->projection;
  paint->active_=old.active_;paint->next_=old.next_;paint->revision_=old.revision_+1;
  paint->allocated_tiles_=tiles;paint->allocated_color_tiles_=color_tiles;
  if(prepared){if(!result.original_material||!result.original_material->color_preparation)throw std::invalid_argument("Source UV lost color preparation authority");
   ColorPreparationOptions options;options.cancelled=cancelled;options.max_projection_error=result.original_material->color_preparation->receipt.accepted_projection_error;
   if(result.color_reprojection){
    const auto &u=result.color_reprojection->uv_reprojection;
    if(!u||u->before_paint!=result.original_paint||u->before_material!=result.original_material||u->before_deformation!=result.original_deformation||u->before_appearance!=result.original_appearance||u->layout->source_vertices!=result.source_vertices)
      throw std::invalid_argument("Current colour UV adoption lost its exact detached source lease");
    result.color_reprojection->validate();result.color_reprojection->validate_current(paint->mesh(),result.appearance.get(),cancelled);paint->color_projection_=result.color_reprojection->projection;
   }else{auto colors=result.original_material->color_preparation->vertex_field(paint->mesh(),result.appearance.get(),cancelled);
    paint->color_projection_=SourceColorPreparationAccess::project(*paint,colors,options).projection;}

  }
  return paint;
 }
};
static SourceUvAdoption adopt_source_uv_bake_impl(const SourceUvBakeResult &result,
                                            const std::function<bool()> &cancelled,bool preserve_bake) {
 SourceUvBakeInput input;input.paint=result.original_paint;input.appearance=result.original_appearance;
 input.target=result.target;input.source_vertices=result.source_vertices;input.current_material=result.original_material;input.current_deformation=result.original_deformation;input.polygon_authority=result.original_polygon;input.target_polygon=result.target_polygon;if(input.polygon_authority)input.native_material=result.native_reference;
 SourceUvBakeOptions options;options.cancelled=cancelled;options.normal_sampling=result.normal_sampling?SourceNormalUvMethod::RetainSource:SourceNormalUvMethod::Rasterize;validate(input,options,true,preserve_bake);
 if(preserve_bake&&result.baked!=input.paint->baked())
   throw std::invalid_argument("Color preparation must keep its actual existing Bake");
 if(result.original_polygon&&!result.original_material){
  if(result.uv_origin||result.mtoon||result.normal_frames||result.normal_reprojection||result.animation_frozen||result.original_material||result.original_appearance)
   throw std::invalid_argument("Raw corner UV result cannot invent a borrowed material/source interpretation");
  auto paint=SourceUvBakeAccess::adopt(result,cancelled);
  if(result.deformation)result.deformation->validate(paint->mesh());
  return {std::move(paint),{},result.deformation,{}};
 }
 if(!result.uv_origin)throw std::invalid_argument("Source UV adoption lacks first-source provenance");
 if(result.normal_reprojection&&(!result.original_material||!result.original_material->normal_preparation||!result.original_paint->normal_projection()))throw std::invalid_argument("Source UV result cannot invent an unbound normal interpretation");
 // Populate the immutable proof through the cancellation-aware path before
 // generic binding validation can replay it without a worker callback.
 if(result.normal_reprojection)result.normal_reprojection->validate(true,cancelled);
 if(result.normal_sampling)result.normal_sampling->validate(true,cancelled);
 if(result.normal_frames!=(result.original_material?result.original_material->normal_frames:nullptr))throw std::invalid_argument("Source UV adoption cannot discard or replace original frame authority");
 if(result.color_reprojection&&result.color_reprojection->paint_sampling){
  auto paint=SourceUvBakeAccess::adopt(result,cancelled);
  auto binding=std::make_shared<SourceMaterialBindings>(*result.original_material);
  binding->color_preparation=result.color_reprojection;
  auto normal=std::make_shared<SourceNormalPreparation>(*binding->normal_preparation);
  normal->projection=result.normal_sampling->projection;normal->sampling_domain=result.normal_sampling;normal->uv_reprojection.reset();
  binding->normal_preparation=std::move(normal);binding->validate();
  if(result.normal_frames)detail::normal_frame_current_authority(*binding,paint->mesh(),result.deformation.get(),cancelled);
  if(result.deformation)result.deformation->validate(paint->mesh());
  return {std::move(paint),std::move(binding),result.deformation,result.appearance};
 }
 auto binding=std::make_shared<SourceMaterialBindings>();binding->has_mtoon=result.mtoon.has_value();
 if(result.mtoon)binding->material=*result.mtoon;
 binding->roles=result.mtoon_roles;binding->uv_origin=result.uv_origin;binding->sampling_reparameterized=true;
 binding->native_reference=result.native_reference;
 if(result.original_material)binding->physical_emission=result.original_material->physical_emission;
 if(result.normal_frames){binding->normal_frames=result.normal_frames;binding->normal_frame=SourceMaterialNormalFrame::OriginalAttributes;binding->key_derivation=result.original_material->key_derivation;}
 binding->animation_policy=result.animation_policy;binding->freeze_seconds=result.freeze_seconds;
 binding->animation_frozen=result.animation_frozen;
 if(result.normal_reprojection){auto normal=std::make_shared<SourceNormalPreparation>(*result.original_material->normal_preparation);normal->projection=result.normal_reprojection->projection;normal->uv_reprojection=result.normal_reprojection;normal->sampling_domain.reset();binding->normal_preparation=std::move(normal);}
 if(result.normal_sampling){auto normal=std::make_shared<SourceNormalPreparation>(*result.original_material->normal_preparation);normal->projection=result.normal_sampling->projection;normal->sampling_domain=result.normal_sampling;normal->uv_reprojection.reset();binding->normal_preparation=std::move(normal);}
 binding->validate();
 if(result.original_material&&result.original_material->canonical_attributes){
  const auto &original=*result.original_material;detail::CanonicalNormalUvOptions uv_options;uv_options.cancelled=cancelled;
  binding->canonical_attributes=original.canonical_attributes;
  binding->canonical_uv=original.canonical_uv?original.canonical_uv->reparameterize(result.target,result.source_vertices,uv_options):
    detail::CanonicalNormalUv::create(original.canonical_attributes,result.target,result.source_vertices,uv_options);
  binding->validate();
 }
 auto paint=SourceUvBakeAccess::adopt(result,cancelled);
 if(paint->color_projection()){if(result.color_reprojection)binding->color_preparation=result.color_reprojection;
  else{auto preparation=std::make_shared<SourceColorPreparation>(*result.original_material->color_preparation);preparation->projection=paint->color_projection();binding->color_preparation=std::move(preparation);}binding->validate();}
 if(result.normal_frames)detail::normal_frame_current_authority(*binding,paint->mesh(),result.deformation.get(),cancelled);
 if(result.deformation)result.deformation->validate(paint->mesh());
 return {std::move(paint),std::move(binding),result.deformation,result.appearance};
}
SourceUvAdoption adopt_source_uv_bake(const SourceUvBakeResult &result,
                                     const std::function<bool()> &cancelled) {
 return adopt_source_uv_bake_impl(result,cancelled,false);
}
SourceUvAdoption detail::resolve_source_color_atlas(const SourceUvBakeInput &input,
                                                   const SourceUvBakeOptions &options) {
 const bool preserve_bake=bool(input.paint->baked());
 return adopt_source_uv_bake_impl(bake_source_uv_impl(input,options,true,preserve_bake),
     options.cancelled,preserve_bake);
}
} // namespace dome
