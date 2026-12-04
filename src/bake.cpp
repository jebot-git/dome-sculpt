#include "paint-overlay-packet.hpp"
#include "bake-texture-filter-kernel.hpp"
#include "source-texture-grid.hpp"
#include "source-uv-sampler.hpp"
#include "paint-composite-backend.hpp"
#include "emission-authority.hpp"
#include "source-bake-normal.hpp"
#include "bake-ray-device.hpp"
#include "bake-raster-device.hpp"
#include "bake-padding-device.hpp"
#include "bake-material-input.hpp"
#include "bake-emission-storage.hpp"
#include "bake-sampler-cache.hpp"
#include "bake-supersample.hpp"
#include "bake-mask.hpp"
#include "bake-ray-query.hpp"
#include "bake-paint-coordinates.hpp"
#include "emission-bake-source.hpp"
#include "normal-bake-encoding.hpp"
// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/bake.hpp"
#include "dome/brush.hpp"
#include "dome/mesh-processing.hpp"
#include "dome/normal-sampling.hpp"
#include "dome/tangents.hpp"
#include "dome/source-maps.hpp"
#include "dome/material-bindings.hpp"
#include "paint-overlay-sample.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <deque>
#include <limits>
#include <numeric>
namespace dome {
namespace {
constexpr float Pi = 3.14159265358979323846f;
const Image *normal_image(const BakeMaterial &material) {
  if (material.normal_map) return material.normal_map.get();
  return material.maps && !material.maps->normal.rgba.empty() ? &material.maps->normal : nullptr;
}
void cancel(const BakeOptions &o) {
  if (o.cancelled && o.cancelled()) throw std::runtime_error("Mesh baking cancelled");
}
Vec3 interpolate(const Mesh &mesh, size_t triangle, const std::array<float,3> &bary, bool normals) {
  const auto &values = normals ? mesh.normals : mesh.positions;
  Vec3 result;
  for (size_t i = 0; i < 3; ++i) result += values.at(mesh.indices.at(triangle*3+i)) * bary[i];
  if (!normals) return result;
  if (length(result)>1e-8f) return normalized(result);
  auto a=mesh.positions[mesh.indices[triangle*3]],b=mesh.positions[mesh.indices[triangle*3+1]],c=mesh.positions[mesh.indices[triangle*3+2]];
  return normalized(cross(b-a,c-a));
}
std::array<float,2> texcoord(const Mesh &mesh, size_t triangle, const std::array<float,3> &bary) {
  std::array<float,2> result{};
  for (size_t i = 0; i < 3; ++i) {
    auto uv = mesh.uv.at(mesh.indices.at(triangle*3+i));
    result[0] += uv[0]*bary[i]; result[1] += uv[1]*bary[i];
  }
  return result;
}
struct Basis { Vec3 tangent, bitangent, normal; };
Basis basis(const Mesh &mesh, size_t triangle, Vec3 normal, const std::array<float,3> &bary, const std::vector<std::array<float,4>> &supplied = {}) {
  if (!supplied.empty()) {
    Vec3 tangent;float hand=0;
    for(int i=0;i<3;++i){auto value=supplied[mesh.indices[triangle*3+i]];tangent+=Vec3{value[0],value[1],value[2]}*bary[i];hand+=value[3]*bary[i];}
    tangent=tangent-normal*dot(normal,tangent);if(length(tangent)<1e-10f)throw std::runtime_error("Invalid supplied tangent frame");
    tangent=normalized(tangent);return {tangent,cross(normal,tangent)*(hand<0?-1.f:1.f),normal};
  }
  auto a=mesh.indices[triangle*3], b=mesh.indices[triangle*3+1], c=mesh.indices[triangle*3+2];
  auto uv0=mesh.uv[a], uv1=mesh.uv[b], uv2=mesh.uv[c];
  double u1=double(uv1[0])-uv0[0], v1=double(uv1[1])-uv0[1], u2=double(uv2[0])-uv0[0], v2=double(uv2[1])-uv0[1];
  double determinant=u1*v2-u2*v1,uvscale=std::hypot(u1,v1)*std::hypot(u2,v2);
  if (!uvscale||std::abs(determinant)<=uvscale*1e-12) throw std::runtime_error("Degenerate UV tangent basis");
  auto e1=mesh.positions[b]-mesh.positions[a], e2=mesh.positions[c]-mesh.positions[a];
  auto direction=[&](double x,double y,double z){double size=std::sqrt(x*x+y*y+z*z);if(size<1e-100)throw std::runtime_error("Degenerate geometric tangent");double sign=determinant<0?-1:1;return Vec3{float(x/size*sign),float(y/size*sign),float(z/size*sign)};};
  auto raw_t=direction(e1.x*v2-e2.x*v1,e1.y*v2-e2.y*v1,e1.z*v2-e2.z*v1),
       raw_b=direction(e2.x*u1-e1.x*u2,e2.y*u1-e1.y*u2,e2.z*u1-e1.z*u2);
  auto tangent=raw_t-normal*dot(normal,raw_t);
  if (length(tangent)<1e-10f) throw std::runtime_error("Low normal has no valid UV tangent");
  tangent=normalized(tangent);
  auto bitangent=cross(normal,tangent)*(dot(cross(normal,tangent),raw_b)<0?-1.f:1.f);
  return {tangent,bitangent,normal};
}
std::array<float,4> sample(const Image &image, std::array<float,2> uv, bool repeat, bool srgb) {
  float x=uv[0]*image.width-.5f, y=uv[1]*image.height-.5f;
  if (!std::isfinite(x)||!std::isfinite(y)||std::abs(x)>1e9f||std::abs(y)>1e9f)
    throw std::runtime_error("Source UV sampling exceeds finite bounds");
  int left=int(std::floor(x)), top=int(std::floor(y)); float fx=x-left, fy=y-top;
  auto index=[&](int i,uint32_t limit){int n=int(limit);return repeat?((i%n)+n)%n:std::clamp(i,0,n-1);};
  std::array<float,4> result{};
  for (int dy=0;dy<2;++dy) for (int dx=0;dx<2;++dx) {
    auto at=(size_t(index(top+dy,image.height))*image.width+index(left+dx,image.width))*4;
    float weight=(dx?fx:1-fx)*(dy?fy:1-fy);
    for (int channel=0;channel<4;++channel) {
      float value=image.rgba.at(at+channel)/255.f;
      if (srgb&&channel<3) value=srgb_to_linear(value);
      result[channel]+=value*weight;
    }
  }
  return result;
}
uint8_t byte(float value) { return uint8_t(std::lround(std::clamp(value,0.f,1.f)*255)); }
struct Channels { std::array<float,4> color; std::array<float,3> emission; float roughness,metallic,ao=1; };
Channels material_base(const BakeMaterial &m,const Mesh &mesh,size_t triangle,
                       const std::array<float,3> &bary,std::array<float,2> uv,
                       const detail::SourceBakeNormalResolver &normals) {
  Channels result{normals.native_mtoon_base_color().value_or(m.material.color),m.material.emissive,
                  m.material.roughness,m.material.metallic,1};
  if (!m.maps) return result;
  if(m.maps->source_only){
    const auto &raw=*m.maps->source_maps;
    const auto color=sample_surface_texture(mesh,raw,raw.color,triangle,bary,true),
               orm=sample_surface_texture(mesh,raw,raw.metal_rough,triangle,bary,false);
    for(int c=0;c<4;++c)result.color[c]*=color[c];
    if(!m.emission_batch){
      const auto emission=sample_surface_texture(mesh,raw,raw.emission,triangle,bary,true);
      for(int c=0;c<3;++c)result.emission[c]*=emission[c];
    }
    result.roughness*=orm[1];result.metallic*=orm[2];
    if(raw.occlusion.image)result.ao=1-raw.occlusion_strength*(1-sample_surface_texture(mesh,raw,raw.occlusion,triangle,bary,false)[0]);
    return result;
  }
  const auto color=sample(m.maps->color,uv,m.repeat_uv,true), orm=sample(m.maps->metal_rough,uv,m.repeat_uv,false);
  for (int i=0;i<4;++i) result.color[i]=color[i]*(m.maps_are_composited?1:result.color[i]);
  if(!m.emission_batch&&!m.maps->emission.rgba.empty()){
    const auto emission=sample(m.maps->emission,uv,m.repeat_uv,true);
    for (int i=0;i<3;++i) result.emission[i]=emission[i]*(m.maps_are_composited?1:result.emission[i]);
  }
  result.roughness=orm[1]*(m.maps_are_composited?1:result.roughness);
  result.metallic=orm[2]*(m.maps_are_composited?1:result.metallic); result.ao=orm[0]; return result;
}
Channels material_overlay(const BakeMaterial &m,Channels result,std::array<float,2> uv,bool pbr){
  if(m.maps&&m.maps->source_only&&m.maps->overlay){
    const auto contribution=detail::sample_overlay_values(*m.maps->overlay,uv[0],uv[1],pbr);
    for(size_t c=0;c<4;++c)result.color[c]=result.color[c]*(1-contribution[3][0])+contribution[0][c];
    result.ao=result.ao*(1-contribution[1][3])+contribution[1][0];
    result.roughness=result.roughness*(1-contribution[3][2])+contribution[1][1];
    result.metallic=result.metallic*(1-contribution[3][1])+contribution[1][2];
    for(size_t c=0;c<3;++c)result.emission[c]=result.emission[c]*(1-contribution[3][3])+contribution[2][c];
  }
  return result;
}
float radical_inverse(uint32_t n) {
  n=(n<<16)|(n>>16); n=((n&0x55555555u)<<1)|((n&0xaaaaaaaau)>>1);
  n=((n&0x33333333u)<<2)|((n&0xccccccccu)>>2); n=((n&0x0f0f0f0fu)<<4)|((n&0xf0f0f0f0u)>>4);
  n=((n&0x00ff00ffu)<<8)|((n&0xff00ff00u)>>8); return float(double(n)/4294967296.0);
}
std::array<Vec3,256> ambient_pattern(uint32_t count) {
  std::array<Vec3,256> directions{};
  for(uint32_t i=0;i<count;++i){
    const float u=(i+.5f)/count,angle=radical_inverse(i)*2*Pi;
    const float radius=std::sqrt(u);
    directions[i]={radius*std::cos(angle),radius*std::sin(angle),std::sqrt(1-u)};
  }
  return directions;
}
detail::bake_rays::Frame ambient_frame(Vec3 position,Vec3 normal,float bias) {
  const auto tangent=normalized(cross(std::abs(normal.x)<.8f?Vec3{1,0,0}:Vec3{0,1,0},normal));
  return {position+normal*bias,tangent,cross(normal,tangent),normal};
}
#ifdef DOME_BAKE_RAY_REFERENCE
float ambient(const SurfaceQuery &query, Vec3 position, Vec3 normal,
    std::span<const Vec3> pattern,const BakeOptions &o,BakeResult &result) {
  const auto [origin,tangent,bitangent,axis]=ambient_frame(position,normal,o.ray_bias);
  uint32_t blocked=0;
  for(size_t i=0;i<pattern.size();++i){
    if (!(i%16)) cancel(o);
    const auto sample=pattern[i];
    const auto direction=tangent*sample.x+bitangent*sample.y+axis*sample.z;
    if (++result.rays>o.max_rays) throw std::length_error("Bake ray budget exceeded");
    blocked+=query.raycast(origin,direction,o.ao_distance).has_value();
  }
  return 1-float(blocked)/pattern.size();
}
#endif
double edge(std::array<float,2> a,std::array<float,2> b,std::array<float,2> p) {
  return (double(b[0])-a[0])*(double(p[1])-a[1])-(double(b[1])-a[1])*(double(p[0])-a[0]);
}
bool top_left(std::array<float,2> a,std::array<float,2> b) {
  return b[1]>a[1]||(b[1]==a[1]&&b[0]<a[0]);
}
struct BakeUvFace {
  std::array<std::array<float,2>,3> uv;
  double area;
  int left,right,bottom,top;

#ifndef DOME_BAKE_RAY_REFERENCE
  detail::bake_raster::Span span() const {
    detail::bake_raster::Span out{std::bit_cast<uint64_t>(area),{},0,uint32_t(left),
        uint32_t(bottom),uint32_t(right-left+1),0,0};
    for(unsigned k=0;k<3;++k){
      out.uv[k][0]=uv[k][0];out.uv[k][1]=uv[k][1];
      auto a=uv[(k+1)%3],b=uv[(k+2)%3];
      if(area<0)std::swap(a,b);
      if(top_left(a,b))out.top_left_edges|=1u<<k;
    }
    return out;
  }
#else
  std::optional<std::array<float,3>> sample(int x,int y,uint32_t resolution,bool exact) const {
    const std::array<float,2> pixel{(x+.5f)/resolution,(y+.5f)/resolution};
    std::array<float,3> bary{};
    for(size_t k=0;k<3;++k){
      auto a=uv[(k+1)%3],b=uv[(k+2)%3];
      const double side=edge(a,b,pixel);
      bary[k]=float(side/area);
      if(area<0)std::swap(a,b);
      const double oriented=area<0?-side:side;
      if(exact?(oriented<0||(oriented==0&&!top_left(a,b))):
          (bary[k]<-1e-7f||(std::abs(bary[k])<=1e-7f&&!top_left(a,b))))
        return {};
    }
    return bary;
  }
#endif
};
BakeUvFace bake_uv_face(const Mesh &mesh,size_t triangle,uint32_t resolution){
  std::array<std::array<float,2>,3> uv;
  for(size_t k=0;k<3;++k)uv[k]=mesh.uv[mesh.indices[triangle*3+k]];
  const double area=edge(uv[0],uv[1],uv[2]);
  const double scale=std::hypot(double(uv[1][0])-uv[0][0],double(uv[1][1])-uv[0][1])*
      std::hypot(double(uv[2][0])-uv[0][0],double(uv[2][1])-uv[0][1]);
  if(!scale||std::abs(area)<=scale*1e-12)throw std::runtime_error("Low mesh contains a degenerate UV triangle");
  const auto [minx,maxx]=std::ranges::minmax({uv[0][0],uv[1][0],uv[2][0]});
  const auto [miny,maxy]=std::ranges::minmax({uv[0][1],uv[1][1],uv[2][1]});
  const auto first=[=](float low){return std::max(0,int(std::ceil(low*resolution-.5f)));};
  const auto last=[=](float high){return std::min(int(resolution)-1,int(std::floor(high*resolution-.5f)));};
  return {uv,area,first(minx),last(maxx),first(miny),last(maxy)};
}
void validate_tangents(const Mesh &mesh,const std::vector<std::array<float,4>> &tangents){
    if(tangents.empty())return;
    if(tangents.size()!=mesh.positions.size())throw std::invalid_argument("Tangent attribute count mismatch");
    for(auto v:tangents)if(!finite(Vec3{v[0],v[1],v[2]})||length(Vec3{v[0],v[1],v[2]})<1e-8f||!std::isfinite(v[3])||std::abs(std::abs(v[3])-1)>1e-5f)throw std::invalid_argument("Invalid tangent attribute");
    for(size_t t=0;t<mesh.indices.size();t+=3)if(tangents[mesh.indices[t]][3]*tangents[mesh.indices[t+1]][3]<0||tangents[mesh.indices[t]][3]*tangents[mesh.indices[t+2]][3]<0)throw std::invalid_argument("Tangent handedness changes inside a triangle");
}
void validate_target(const Mesh &low,const BakeOptions &o){
  if(low.positions.size()>2'000'000||low.indices.size()/3>2'000'000)
    throw std::length_error("Low bake mesh exceeds surface limits");
  low.validate();
  for(auto n:low.normals)if(length(n)<1e-8f)throw std::invalid_argument("Low bake mesh contains a zero normal");
  validate_tangents(low,o.low_tangents);
  if (low.uv.size()!=low.positions.size()) throw std::invalid_argument("Baking requires low-mesh UV coordinates");
  for (auto uv:low.uv) if (uv[0]<0||uv[0]>1||uv[1]<0||uv[1]>1) throw std::invalid_argument("Low UVs must fit the unit texture tile");
  if (o.resolution<8||o.resolution>4096||uint64_t(o.resolution)*o.resolution>o.max_texels||o.max_texels>16'777'216||
      o.padding>64||o.ao_samples>256||!o.max_rays||o.max_rays>detail::bake_ray_limit||!o.max_raster_samples||o.max_raster_samples>1'000'000'000||
      !std::isfinite(o.front_distance)||!std::isfinite(o.back_distance)||o.front_distance<0||o.back_distance<0||
      o.front_distance+o.back_distance<=0||o.front_distance+o.back_distance>100||
      !std::isfinite(o.ray_bias)||o.ray_bias<=0||o.ray_bias>.1f||
      !std::isfinite(o.ao_distance)||o.ao_distance<0||(o.ao_samples&&o.ao_distance<=o.ray_bias)||o.ao_distance>100)
    throw std::invalid_argument("Invalid bake bounds or resource budget");
  if(o.supersample){
    if(4*uint64_t(o.resolution)*o.resolution>o.max_texels)
      throw std::length_error("Four-sample Bake exceeds the texel sample budget");
    if((!o.chart_corners.empty()&&o.chart_corners.size()!=low.indices.size())||
       (!o.chart_seams.empty()&&(o.chart_seams.size()!=low.indices.size()||
         std::ranges::any_of(o.chart_seams,[](auto flag){return flag>1;}))))
      throw std::invalid_argument("Bake chart topology differs from the original target corner order");
  }
  if ((!o.writable.empty()&&o.writable.size()!=size_t(o.resolution)*o.resolution)||std::any_of(o.writable.begin(),o.writable.end(),[](auto v){return v>1;})) throw std::invalid_argument("Invalid bake writable mask");
  if (!o.cage_positions.empty()) {
    if (o.cage_positions.size()!=low.positions.size()) throw std::invalid_argument("Cage vertex identities differ from low mesh");
    for (size_t i=0;i<o.cage_positions.size();++i) {
      auto delta=o.cage_positions[i]-low.positions[i];
      if (!finite(o.cage_positions[i])||length(delta)>o.front_distance+1e-6f||dot(delta,normalized(low.normals[i]))<-1e-6f)
        throw std::invalid_argument("Cage exceeds outward projection bounds");
    }
  }
}
const detail::SourceBakeNormalResolver &material_normal_resolver(
    std::span<const detail::RetainedSourceBakeField> fields,size_t material,
    const detail::SourceBakeNormalResolver &donor) {
  if(!fields.empty()&&fields[material].normals)return fields[material].normals;
  return donor;
}
void validate_source(const BakeSource &source,std::span<const detail::RetainedSourceBakeField> retained,
    const detail::SourceBakeNormalResolver &source_normals){
  source.mesh.validate();
  validate_tangents(source.mesh,source.tangents);
  if(!source.colors.empty()&&source.colors.size()!=source.mesh.positions.size())throw std::invalid_argument("Source color attribute count mismatch");
  for(auto value:source.colors)for(auto c:value)if(!std::isfinite(c)||c<0||c>1)throw std::invalid_argument("Invalid linear source vertex color");
  if (source.materials.empty()||source.materials.size()>4096||(!source.triangle_materials.empty()&&source.triangle_materials.size()!=source.mesh.indices.size()/3))
    throw std::invalid_argument("Invalid source material assignments");
  if(!retained.empty()&&retained.size()!=source.materials.size())
    throw std::invalid_argument("Retained Bake field count differs from the actual materials");
  for (auto id:source.triangle_materials) if (id>=source.materials.size()) throw std::out_of_range("Unknown source triangle material");
  for (size_t field=0;field<source.materials.size();++field) {
    const auto &m=source.materials[field];
    const bool owns_field=!retained.empty()&&bool(retained[field].sample);
    const auto *atlas=retained.empty()?nullptr:retained[field].atlas.get();
    if(atlas&&(!owns_field||!m.maps||m.maps->source_only||!m.maps_are_composited||!m.maps->overlay||
       atlas->resolution()!=m.maps->overlay->resolution()||
       bool(atlas->plane(2))==retained[field].emission_background.has_value()))
      throw std::invalid_argument("Resident atlas differs from its retained Bake material owner");
    m.material.validate();
    if(m.emission_batch){
      const auto &batch=*m.emission_batch;
      if(!m.resolved_emission||!batch.sample)
        throw std::invalid_argument("GPU emission Bake requires a complete immutable source");
      batch.source.validate(8);
    }
    if(!m.resolved_emission&&(!owns_field||!retained[field].emission_background)&&
       (detail::hdr_emission(m.material.emissive)||(!owns_field&&m.maps&&m.maps->overlay&&m.maps->overlay->native_geometry())))
      throw std::invalid_argument("Physical emission Bake requires its actual float sampling/output adapter");
    if(owns_field!=bool(m.maps&&m.maps->polygon_surface))
      throw std::invalid_argument("Retained polygon Bake maps require their actual source-field resolver");
    if(owns_field){
      const auto &owner=retained[field];
      if(!owner.transport_normal||(owner.emission_background&&!m.maps->overlay))
        throw std::invalid_argument("Retained polygon Bake lacks its captured normal or emission owner");
      owner.normal_image.validate();
    }
    if (!std::isfinite(m.normal_strength)||m.normal_strength<0||m.normal_strength>4) throw std::invalid_argument("Invalid normal-map strength");
    const bool paired=m.maps&&m.maps->overlay&&m.maps->overlay->requires_bake_source_frames();
    const auto &normals=material_normal_resolver(retained,field,source_normals);
    if((normals.requires_source_pairing()||paired)&&
        (!m.maps||!normals.matches_prepared_source(*m.maps)))
      throw std::invalid_argument("Prepared Bake requires its actual paired normal and material source");
    if (m.maps) {
      if(m.maps->baked_base&&m.maps->baked_base->normal_field&&!paired&&!owns_field)
        throw std::invalid_argument("Canonical source field requires its exact normal and material source");
      if(m.maps->overlay&&!paired&&((m.maps->source_only&&m.maps->overlay->source_maps()!=m.maps->source_maps)||(!m.maps->source_only&&!m.resolved_emission&&!owns_field)))
        throw std::invalid_argument("Bake overlay differs from its immutable source coordinate owner");
      if(m.maps->source_maps)m.maps->source_maps->validate_surface(source.mesh);
      if(m.maps->baked_base&&m.maps->source_only){
        if(!m.maps->overlay||m.maps->overlay->baked()!=m.maps->baked_base)
          throw std::invalid_argument("Raw Bake normal differs from its actual immutable overlay owner");
        const auto &b=*m.maps->baked_base;b.validate(m.maps->overlay->resolution());
        if(!paired&&(b.normal_interpretation!=BakedNormalInterpretation::CanonicalMikk||b.normal_field||b.normal_authority))
          throw std::invalid_argument("Raw Bake normal requires its explicit prepared frame adapter");
      }
      if(m.maps->source_only){
        // Explicit empty role bundles are valid untextured source captures.
        // The source-owned paint packet, when present, is independent of images.
        if(!m.maps->source_maps)throw std::invalid_argument("Raw bake source needs its explicit original texture role bundle");
        if(m.maps->overlay&&!m.resolved_emission)for(const auto &layer:m.maps->overlay->layers())
          for(const auto &tile:layer.emission_tiles)if(tile)for(size_t i=0;i<PaintEmissionTile::sample_count;++i) {
            const auto pixel=tile->texel(i);
            if(pixel.coverage>0&&std::any_of(pixel.physical.begin(),pixel.physical.end(),[](float v){return v!=0;}))
              throw std::invalid_argument("Physical source emission requires its explicit radiance-preserving bake adapter");
          }
        if(m.maps->color.width||m.maps->metal_rough.width||m.maps->emission.width||m.maps->normal.width)throw std::invalid_argument("Raw bake source cannot also contain derived maps");
      }else if(atlas){
        for(const auto *image:{&m.maps->color,&m.maps->metal_rough,&m.maps->emission,&m.maps->pbr_color})
          if(image->width||image->height||!image->rgba.empty())
            throw std::invalid_argument("Resident Bake atlas conflicts with a host material image");
      }else{
        m.maps->color.validate();
        m.maps->metal_rough.validate();
        // A retained FLOAT field supplies its own emission at the hit. Only
        // that authenticated path may omit the legacy image entirely.
        if(!owns_field||!retained[field].emission_background||m.maps->emission.width||
           m.maps->emission.height||!m.maps->emission.rgba.empty())m.maps->emission.validate();
      }
      if(m.maps->pbr_color.width||m.maps->pbr_color.height||!m.maps->pbr_color.rgba.empty()) {
        if(m.maps->source_only||!m.maps_are_composited)throw std::invalid_argument("Separate baked source PBR colors require an explicit resolved composite");
        m.maps->pbr_color.validate();
      }
      if (!m.maps->normal.rgba.empty() || m.maps->normal.width || m.maps->normal.height)
        m.maps->normal.validate();
    }
    if (m.normal_map) m.normal_map->validate();
    if ((m.maps||m.normal_map)&&source.mesh.uv.size()!=source.mesh.positions.size()) throw std::invalid_argument("Textured high mesh requires UV coordinates");
  }
}
void validate_provenance(const Mesh &low,const Mesh &source,const BakeOptions &o,bool corresponding) {
  if (!o.source_triangles.empty() || !o.source_corner_barycentrics.empty()) {
    if (o.source_triangles.size()!=low.indices.size()/3 || o.source_corner_barycentrics.size()!=low.indices.size())
      throw std::invalid_argument("Exact bake provenance count mismatch");
    for (size_t t=0;t<o.source_triangles.size();++t) {
      cancel(o);
      auto source_triangle=o.source_triangles[t];
      if(source_triangle>=source.indices.size()/3)throw std::out_of_range("Exact bake provenance source triangle is invalid");
      for(int k=0;k<3;++k){
        auto b=o.source_corner_barycentrics[t*3+k];float sum=0;
        for(auto value:b){if(!std::isfinite(value)||value<-.00001f||value>1.00001f)throw std::invalid_argument("Invalid exact bake barycentrics");sum+=value;}
        if(std::abs(sum-1)>1e-5f)throw std::invalid_argument("Exact bake barycentrics are not normalized");
        if(!corresponding){
          auto expected=interpolate(source,source_triangle,b,false),actual=low.positions[low.indices[t*3+k]];
          if(length(expected-actual)>1e-5f+1e-6f*length(actual))throw std::invalid_argument("Exact bake provenance does not match target geometry");
        }
      }
    }
  }
}
bool within_projection_bounds(Vec3 target, Vec3 source, Vec3 normal,
                              const BakeOptions &options) {
  const auto delta=source-target;
  const float tolerance=1e-5f+1e-6f*length(target);
  const float signed_distance=dot(delta,normal);
  return signed_distance<=options.front_distance+tolerance&&
      signed_distance>=-options.back_distance-tolerance&&
      length(delta)<=std::max(options.front_distance,options.back_distance)+tolerance;
}

double projection_rounding_radius(const Mesh &low,size_t triangle,
                                  const std::array<double,3> &origin) {
  std::array<double,3> extent{};
  for(size_t corner=0;corner<3;++corner){
    const auto p=low.positions[low.indices[triangle*3+corner]];
    const std::array<double,3> point{p.x,p.y,p.z};
    for(size_t axis=0;axis<3;++axis)
      extent[axis]=std::max({extent[axis],std::abs(point[axis]),std::abs(point[axis]+origin[axis])});
  }
  std::array<double,3> spacing;
  for(size_t axis=0;axis<3;++axis){
    const auto magnitude=float(extent[axis]);
    if(!std::isfinite(magnitude))return 0;
    spacing[axis]=double(std::nextafter(magnitude,std::numeric_limits<float>::max()))-magnitude;
  }
  // The recipient and donor enter the projection frame independently. Use
  // two float spacings per axis to cover staging and the weighted ray origin.
  return 2*std::hypot(spacing[0],spacing[1],spacing[2]);
}

void pad_texel(BakeResult &result,const BakeOptions &o,std::vector<std::array<float,3>> &emission,
               uint32_t at,uint32_t target){
  for(auto *image:{&result.maps.color,&result.maps.metal_rough,&result.maps.emission,&result.normal,&result.ambient_occlusion})
    if(!image->rgba.empty())std::copy_n(image->rgba.data()+size_t(at)*4,4,image->rgba.data()+size_t(target)*4);
  if(!emission.empty())emission[target]=emission[at];
  if(o.separate_pbr_color)std::copy_n(result.maps.pbr_color.rgba.data()+size_t(at)*4,4,result.maps.pbr_color.rgba.data()+size_t(target)*4);
  if(!result.maps.mtoon_normal.rgba.empty())std::copy_n(result.maps.mtoon_normal.rgba.data()+size_t(at)*4,4,result.maps.mtoon_normal.rgba.data()+size_t(target)*4);
  result.coverage[target]=2;
  ++result.padded;
}

void pad(BakeResult &result,const BakeOptions &o,std::vector<std::array<float,3>> &emission) {
  if(result.projected==result.coverage.size())return;
  detail::bake_padding::resolve(o.resolution,o.padding,result.coverage,[&](auto pairs){
    for(const auto [target,source]:pairs){
      if(target>=result.coverage.size()||source>=result.coverage.size()||
         result.coverage[target]||result.coverage[source]!=1)
        throw std::runtime_error("Invalid Bake padding owner");
      pad_texel(result,o,emission,source,target);
    }
  },o.cancelled);
}
} // namespace
#ifdef DOME_BAKE_RAY_REFERENCE
void detail::bake_padding::resolve(uint32_t resolution,uint32_t radius,
    std::span<const uint8_t> coverage,const Apply &apply,const std::function<bool()> &cancelled){
  if(resolution<8||resolution>4096||radius>64||coverage.size()!=size_t(resolution)*resolution||!apply)
    throw std::invalid_argument("Invalid Bake padding request");
  if(!radius)return;
  const auto stop=[&]{if(cancelled&&cancelled())throw std::runtime_error("Mesh baking cancelled");};
  auto visited=std::vector<uint8_t>(coverage.begin(),coverage.end());
  struct Entry {uint32_t at,source,distance;};
  std::deque<Entry> queue;
  for(uint32_t at=0;at<coverage.size();++at)
    if(coverage[at]==1)queue.push_back({at,at,0});
  uint64_t samples=0;
  while(!queue.empty()){
    const auto [at,source,distance]=queue.front();
    queue.pop_front();
    if((samples++%256)==0)stop();
    if(distance>=radius)continue;
    const int n=int(resolution),x=int(at%resolution),y=int(at/resolution);
    for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
      if((!dx&&!dy)||x+dx<0||x+dx>=n||y+dy<0||y+dy>=n)continue;
      const auto target=uint32_t((y+dy)*n+x+dx);
      if(visited[target])continue;
      visited[target]=2;
      const Pixel pixel{target,source};
      apply(std::span(&pixel,1));
      queue.push_back({target,source,distance+1});
    }
  }
  stop();
}
#endif
std::vector<uint8_t> detail::map_bake_writability(const Mesh &paint,const Mesh &normal,
    uint32_t paint_resolution,std::span<const uint8_t> writable,const BakeOptions &o,
    std::span<const uint32_t> faces,uint64_t &raster_samples){
  raster_samples=0;
  if(writable.empty())return {};
  if(!paint_resolution||paint_resolution>4096||o.resolution<8||o.resolution>4096||
     uint64_t(o.resolution)*o.resolution*(o.supersample?4u:1u)>o.max_texels)
    throw std::invalid_argument("Invalid retained Bake mask resolution");
  if(paint.indices.size()!=normal.indices.size()||
     writable.size()!=size_t(paint_resolution)*paint_resolution)
    throw std::invalid_argument("Bake mask needs corresponding paint and retained normal corners");
  if(paint_resolution==o.resolution&&paint.indices==normal.indices&&paint.uv==normal.uv)
    return {writable.begin(),writable.end()};

  normal.validate();
  for(const auto uv:normal.uv)
    if(uv[0]<0||uv[0]>1||uv[1]<0||uv[1]>1)
      throw std::invalid_argument("Retained Bake mask UVs must fit the unit texture tile");
  if(normal.uv.size()!=normal.positions.size()||paint.uv.size()!=paint.positions.size())
    throw std::invalid_argument("Invalid retained Bake mask UV layout");
  const auto scale=o.supersample?2u:1u;
  const auto resolution=o.resolution*scale;
  std::vector<uint8_t> mapped(size_t(o.resolution)*o.resolution);
  const auto visit=[&](uint32_t pixel,uint32_t triangle,const std::array<float,3> &bary){
    const auto uv=texcoord(paint,triangle,bary);
    const auto cell=[=](float value){
      return std::min(paint_resolution-1,uint32_t(std::clamp(value,0.f,1.f)*paint_resolution));
    };
    const auto dst=size_t(pixel/resolution/scale)*o.resolution+(pixel%resolution)/scale;
    mapped[dst]|=writable[size_t(cell(uv[1]))*paint_resolution+cell(uv[0])]?1:2;
  };
#if defined(DOME_BAKE_RAY_REFERENCE)
  std::vector<uint8_t> claimed(size_t(resolution)*resolution);
#else
  using namespace bake_raster;
  std::vector<float> axis(resolution);
  for(uint32_t i=0;i<resolution;++i)axis[i]=(i+.5f)/resolution;
  auto atlas=create(axis,{});
  std::vector<Span> spans;
  std::vector<uint32_t> ids;
  spans.reserve(span_capacity);ids.reserve(span_capacity);
  uint32_t pending=0;
  const auto flush=[&]{
    if(!pending)return;
    const auto batch=atlas->rasterize(spans,pending,o.cancelled);
    if(batch.overlaps)throw std::runtime_error("Overlapping retained UVs cannot authorize a Bake mask");
    for(const auto &block:batch.blocks){
      cancel(o);
      for(uint32_t i=block.offset;i<block.offset+block.count;++i){
        const auto &sample=batch.samples[i];
        visit(sample.pixel,ids[sample.span],{sample.barycentric[0],sample.barycentric[1],sample.barycentric[2]});
      }
    }
    pending=0;spans.clear();ids.clear();
  };
#endif
  const size_t count=faces.empty()?normal.indices.size()/3:faces.size();
  for(size_t i=0;i<count;++i){
    cancel(o);
    const uint32_t triangle=faces.empty()?uint32_t(i):faces[i];
    if(triangle>=normal.indices.size()/3)throw std::invalid_argument("Invalid retained Bake mask face");
    const auto face=bake_uv_face(normal,triangle,resolution);
    if(face.left>face.right||face.bottom>face.top)continue;
    const auto size=uint32_t(face.right-face.left+1)*uint32_t(face.top-face.bottom+1);
    if(size>o.max_raster_samples-raster_samples)throw std::length_error("Retained Bake mask raster budget exceeded");
    raster_samples+=size;
#ifdef DOME_BAKE_RAY_REFERENCE
    for(int y=face.bottom;y<=face.top;++y){
      cancel(o);
      for(int x=face.left;x<=face.right;++x)if(auto bary=face.sample(x,y,resolution,o.supersample)){
        const auto pixel=uint32_t(y)*resolution+uint32_t(x);
        if(claimed[pixel]++)throw std::runtime_error("Overlapping retained UVs cannot authorize a Bake mask");
        visit(pixel,triangle,*bary);
      }
    }
#else
    auto span=face.span();
    for(uint32_t first=0;first<size;){
      span.first=pending;span.rectangle_offset=first;
      spans.push_back(span);ids.push_back(triangle);
      const auto accepted=std::min(size-first,candidate_capacity-pending);
      first+=accepted;pending+=accepted;
      if(pending==candidate_capacity||spans.size()==span_capacity)flush();
    }
#endif
  }
#ifndef DOME_BAKE_RAY_REFERENCE
  flush();
#endif
  for(size_t i=0;i<mapped.size();++i){
    if((i&4095)==0)cancel(o);
    mapped[i]=mapped[i]==1; // No authorization for gutters or mixed sample coverage.
  }
  return mapped;
}
static BakeResult bake_mesh_impl(const Mesh &low,const BakeSource &source,const BakeOptions &o,
    const detail::SourceBakeNormalResolver &source_normals,
    std::span<const uint32_t> target_triangles = {},
    std::span<const detail::RetainedSourceBakeField> source_fields = {},
    detail::SourceBakePlacement source_placement = {},
    std::span<const Tangent> target_metric_corners = {},
    bool corresponding_topology = false,bool dual_normal = true,bool absolute_emission = false,
    std::optional<float> canonical_pair_error = {}) {
  if(o.progress)o.progress(0);
  cancel(o);
  validate_target(low,o);
  if(!source_placement.domains.empty()&&(corresponding_topology||!o.source_triangles.empty()||
      !o.source_corner_barycentrics.empty()))
    throw std::invalid_argument("Multiple Bake sources require ray projection");
  if(corresponding_topology&&(!o.cage_positions.empty()||(o.source_triangles.empty()&&
      low.indices.size()!=source.mesh.indices.size())))
    throw std::invalid_argument("Matching source triangles requires an intact corner order and no cage");
  if(!source_placement.tangent_corners.empty()&&
      source_placement.tangent_corners.size()!=source.mesh.indices.size())
    throw std::invalid_argument("Placed Bake tangents lost their original logical corners");
  if(!target_metric_corners.empty()&&
      (!o.low_tangents.empty()||target_metric_corners.size()!=low.indices.size()))
    throw std::invalid_argument("Placed target tangent corners differ from the actual Bake basis");
  if(!target_triangles.empty() &&
     (target_triangles.back()>=low.indices.size()/3 ||
      std::adjacent_find(target_triangles.begin(),target_triangles.end(),std::greater_equal<>{})!=target_triangles.end()))
    throw std::invalid_argument("Bake target faces must be ordered, unique triangles in the actual mesh");
  struct Donor {
    detail::SourceBakeDomain domain;
    uint32_t first_triangle;
    std::vector<Tangent> generated;
    std::span<const Tangent> frames() const {
      return domain.tangent_corners.empty()?std::span<const Tangent>(generated):domain.tangent_corners;
    }
  };
  const detail::SourceBakeDomain single{&source,&source_normals,source_placement.tangent_corners,
                                        source_placement.reverse_winding};
  const auto domains=source_placement.domains.empty()?std::span(&single,1):source_placement.domains;
  std::vector<Donor> donors;
  donors.reserve(domains.size());
  std::vector<size_t> donor_for_material;
  donor_for_material.reserve(source.materials.size());
  if(!source_fields.empty()&&source_fields.size()!=source.materials.size())
    throw std::invalid_argument("Retained Bake field count differs from the actual materials");
  const auto retained_field=[&](size_t index){return !source_fields.empty()&&bool(source_fields[index].sample);};
  const auto needs_map=[&](size_t index){
    const auto &material=source.materials[index];
    return !retained_field(index)&&normal_image(material)&&material.normal_strength>0;
  };
  size_t first_material=0,first_triangle=0;
  bool have_source_normals=false;
  for(const auto &domain:domains){
    cancel(o);
    const auto &donor=*domain.source;
    const auto &normals=*domain.normals;
    const auto count=donor.materials.size();
    if(count>source.materials.size()-first_material||
       donor.mesh.indices.size()/3>source.mesh.indices.size()/3-first_triangle||
       (!domain.tangent_corners.empty()&&domain.tangent_corners.size()!=donor.mesh.indices.size()))
      throw std::invalid_argument("Bake donor domains differ from the combined source");
    auto portion=source_fields.empty()?source_fields:source_fields.subspan(first_material,count);
    validate_source(donor,portion,normals);
    for(size_t i=0;i<count;++i){
      const auto &material=donor.materials[i];
      const auto &resolver=material_normal_resolver(portion,i,normals);
      have_source_normals|=bool(resolver);
      if(!material.maps||!material.maps->normal_projection)continue;
      const auto &maps=*material.maps;
      if(!resolver.matches_prepared_source(maps))
        throw std::invalid_argument("Prepared material source requires its actual paired normal-frame resolver");
      const auto &projection=*maps.normal_projection;
      projection.validate(projection.pbr?projection.pbr->width:0);
      if(maps.source_only){
        if(!maps.overlay||!maps.source_maps||(maps.baked_base&&!maps.overlay->requires_bake_source_frames()))
          throw std::invalid_argument("Prepared raw material lost its actual separate channel owners");
        projection.validate(maps.overlay->resolution());
        if(const auto &baked=maps.overlay->baked();baked&&
           (baked->normal_interpretation!=BakedNormalInterpretation::PreparedAttributes||
            baked->normal_field||(baked->normal_authority&&
            (!projection.sampling_domain||baked->normal_authority!=projection.sampling_domain->detail))))
          throw std::invalid_argument("Prepared raw material source has a conflicting retained normal event");
      }
    }
    auto &entry=donors.emplace_back(Donor{domain,uint32_t(first_triangle),{}});
    const bool raw_baked=!normals&&std::ranges::any_of(donor.materials,detail::bake_material::covered_normal_image);
    bool build_frames=raw_baked;
    if(!normals&&donor.tangents.empty())
      for(size_t i=0;i<count;++i)build_frames|=needs_map(first_material+i);
    if(build_frames){
      if(domain.tangent_corners.empty())entry.generated=tangent_corners(donor.mesh,o.cancelled);
      for(size_t t=0;t<donor.mesh.indices.size()/3;++t){
        const auto id=donor.triangle_materials.empty()?0:donor.triangle_materials[t];
        if(needs_map(first_material+id))
          basis(donor.mesh,t,normalized(donor.mesh.normals[donor.mesh.indices[t*3]]),{1,0,0});
      }
    }
    donor_for_material.insert(donor_for_material.end(),count,donors.size()-1);
    first_material+=count;
    first_triangle+=donor.mesh.indices.size()/3;
  }
  if(first_material!=source.materials.size()||first_triangle!=source.mesh.indices.size()/3)
    throw std::invalid_argument("Bake donor domains do not cover the combined surface");
  validate_provenance(low,source.mesh,o,corresponding_topology);
  const auto donor_at=[&](size_t material)->const Donor &{return donors[donor_for_material.at(material)];};
  const auto normals_at=[&](size_t material)->const detail::SourceBakeNormalResolver &{
    return material_normal_resolver(source_fields,material,*donor_at(material).domain.normals);
  };
  const bool float_emission=absolute_emission||std::any_of(source.materials.begin(),source.materials.end(),[](const auto &m){return bool(m.resolved_emission);})||
      std::ranges::any_of(source_fields,[](const auto &field){return field.emission_background.has_value();});
  constexpr size_t retained_limit=128*1024*1024;
  size_t emission_budget=0;
  if(float_emission){
    const uint64_t other=uint64_t(o.resolution)*o.resolution*(13+(o.separate_pbr_color?4:0)+
        ((o.encode_target_normal&&dual_normal)||canonical_pair_error?4:0));
    if(other>=retained_limit)
      throw std::length_error("FLOAT Bake retained channels exceed unchanged paint budget");
    emission_budget=retained_limit-size_t(other);
  }
  const bool ray_projection=!corresponding_topology&&o.source_triangles.empty();
  const auto ambient_directions=ambient_pattern(o.ao_samples);
  const auto ambient_samples=std::span(ambient_directions).first(o.ao_samples);
  std::optional<SurfaceQuery> query;
  if(!corresponding_topology||o.ao_samples)
    query.emplace(source.mesh,o.cancelled);
  cancel(o);
  const auto generated_low_frames=o.low_tangents.empty()&&target_metric_corners.empty()
      ? tangent_corners(low,o.cancelled) : std::vector<Tangent>{};
  const auto low_frames=target_metric_corners.empty()
      ? std::span<const Tangent>(generated_low_frames) : target_metric_corners;
  const size_t pixels=size_t(o.resolution)*o.resolution;
  const uint32_t raster_resolution=o.resolution*(o.supersample?2u:1u);
  const size_t sample_sites=size_t(raster_resolution)*raster_resolution;
  std::vector<detail::BakeSampleSum> sample_sums;
  std::vector<detail::BakeSampleSum::Color> pbr_sums;
  std::vector<uint32_t> chart;
  if(o.supersample){
    const auto corners=o.chart_corners.empty()?std::span(low.indices):o.chart_corners;
    const auto seams=o.chart_seams.empty()?std::span(low.uv_seams):o.chart_seams;
    chart=detail::bake_sample_charts(low,target_triangles,corners,seams,[&]{cancel(o);});
    sample_sums.resize(pixels);
    if(o.separate_pbr_color)pbr_sums.resize(pixels);
  }
  const auto sample_texel=[&](size_t at){
    return (at/raster_resolution/2)*o.resolution+(at%raster_resolution)/2;
  };
  BakeResult result; result.coverage.resize(pixels);
  std::vector<std::array<float,3>> emission;if(float_emission)emission.resize(pixels);
#ifndef DOME_BAKE_RAY_REFERENCE
  const bool summarize_radiance=!o.supersample&&float_emission&&(!target_triangles.empty()||
      pixels*sizeof(BakedEmissionSample)>emission_budget);
  detail::BakeRadianceSummary radiance_summary;
#endif
  const auto write_radiance=[&](size_t at,const std::array<float,3> &value){
    if(o.supersample){
      auto &sum=sample_sums[sample_texel(at)];
      for(size_t c=0;c<3;++c){
        if(!std::isfinite(value[c])||value[c]<0)
          throw std::invalid_argument("Invalid linear radiance in Bake sample");
        if(!sum.radiance_samples)sum.emission[c]=value[c];
        else sum.emission[c]+=value[c];
      }
      ++sum.radiance_samples;
    }else emission[at]=value;
  };
#ifndef DOME_BAKE_RAY_REFERENCE
  // Each sampler cache retains up to 32 MiB of tracked device buffers. An
  // individual larger job can use the original single-sampler path.
  constexpr size_t sampler_cache_bytes=32u*1024*1024;
  using RadianceDevice=detail::EmissionRasterDevice;
  struct EmissionHit {
    uint32_t material,texel;
    RadianceDevice::BakeRadianceSample sample;
  };
  const bool gpu_emission=std::ranges::any_of(source.materials,
      [](const auto &m){return bool(m.emission_batch);})||
      std::ranges::any_of(source_fields,[](const auto &field){return field.emission_background.has_value();});
  const size_t emission_capacity=gpu_emission?std::min(RadianceDevice::mapped_batch,sample_sites):0;
  std::vector<EmissionHit> pending;
  pending.reserve(emission_capacity);
  std::vector<RadianceDevice::BakeRadianceSample> emission_samples(emission_capacity);
  std::vector<RadianceDevice::Radiance> emission_values(emission_capacity);
  detail::BakeSamplerCache<RadianceDevice> radiance_cache(sampler_cache_bytes);
  detail::BakeSamplerCache<detail::bake_material::Sampler> material_cache(sampler_cache_bytes);
  auto flush_emission=[&]{
    if(pending.empty())return;
    cancel(o);
    // Matching-topology and single-material bakes commonly arrive grouped.
    if(!std::ranges::is_sorted(pending,{},&EmissionHit::material))
      std::ranges::sort(pending,{},&EmissionHit::material);
    for(size_t first=0;first<pending.size();){
      const uint32_t slot=pending[first].material;
      const auto &material=source.materials[slot];
      size_t end=first;
      while(end<pending.size()&&pending[end].material==slot){
        if((end&1023)==0)cancel(o);
        emission_samples[end-first]=pending[end].sample;
        ++end;
      }
      auto &radiance=radiance_cache.get(slot,[&](const auto &reserve){
        if(!source_fields.empty()&&source_fields[slot].emission_background){
          return detail::create_bake_radiance_device(material.maps->overlay.get(),nullptr,
              *source_fields[slot].emission_background,1,emission_capacity,o.cancelled,reserve,summarize_radiance);
        }
        const auto &batch=*material.emission_batch;
        return detail::create_bake_radiance_device(batch.overlay.get(),batch.source.image?&batch.source:nullptr,
            batch.background,batch.legacy_strength,emission_capacity,o.cancelled,reserve,summarize_radiance);
      },[&]{return material_cache.trim_idle();});
      const size_t count=end-first;
      radiance.read_bake_radiance(std::span(emission_samples).first(count),
          std::span(emission_values).first(count),o.cancelled,summarize_radiance?&radiance_summary:nullptr);
      cancel(o);
      for(size_t i=0;i<count;++i)write_radiance(pending[first+i].texel,emission_values[i]);
      first=end;
    }
    pending.clear();
  };
  const auto queue_emission=[&](uint32_t material,size_t at,RadianceDevice::BakeRadianceSample sample){
    pending.push_back({material,uint32_t(at),sample});
    if(pending.size()==emission_capacity)flush_emission();
  };
#endif
  namespace shade_device=detail::bake_material;
  if((o.encode_target_normal&&dual_normal)||canonical_pair_error)
    result.maps.mtoon_normal={o.resolution,o.resolution,std::vector<uint8_t>(pixels*4)};
  if (!o.writable.empty()) for (size_t i=0;i<pixels;++i) if (!o.writable[i]) result.coverage[i]=4;
  for (auto *image:{&result.maps.color,&result.maps.metal_rough,&result.maps.emission,&result.normal,&result.ambient_occlusion})
    if(image!=&result.maps.emission||!float_emission)*image={o.resolution,o.resolution,std::vector<uint8_t>(pixels*4)};
  if(o.separate_pbr_color)result.maps.pbr_color={o.resolution,o.resolution,std::vector<uint8_t>(pixels*4)};
  auto write_ambient=[&](size_t at,float ao){
    const auto value=byte(ao);
    result.maps.metal_rough.rgba[at*4]=value;
    std::fill_n(result.ambient_occlusion.rgba.data()+at*4,3,value);
    result.ambient_occlusion.rgba[at*4+3]=255;
  };
  const auto store_ambient=[&](size_t at,float ao){
    if(o.supersample)sample_sums[sample_texel(at)].ao+=ao;
    else write_ambient(at,ao);
  };
#ifndef DOME_BAKE_RAY_REFERENCE
  namespace device=detail::bake_rays;
  std::unique_ptr<device::Query> device_query;
  if(ray_projection||!ambient_samples.empty())
    device_query=detail::BakeRayQuery::upload(*query,ambient_samples,o.ao_distance,ray_projection,o.cancelled);
  struct AmbientTexel { uint32_t index;float material_ao; };
  std::vector<AmbientTexel> ambient_texels;
  std::vector<device::Frame> ambient_frames;
  std::vector<uint16_t> ambient_counts;
  size_t ambient_capacity=0;
  if(!ambient_samples.empty()){
    ambient_capacity=std::min({sample_sites,device::max_texels_per_batch,
                               device::max_rays_per_batch/ambient_samples.size()});
    ambient_texels.reserve(ambient_capacity);
    ambient_frames.reserve(ambient_capacity);
    ambient_counts.resize(ambient_capacity);
  }
  auto flush_ambient=[&]{
    if(ambient_frames.empty())return;
    device_query->count_blocked(ambient_frames,std::span(ambient_counts).first(ambient_frames.size()),o.cancelled);
    for(size_t i=0;i<ambient_frames.size();++i){
      const auto [at,material_ao]=ambient_texels[i];
      store_ambient(at,material_ao*(1-float(ambient_counts[i])/ambient_samples.size()));
    }
    ambient_texels.clear();
    ambient_frames.clear();
  };
#endif
  struct ShadePoint {
    size_t at,triangle;
    std::array<float,3> bary;
    TangentFrame frame;
    SurfaceHit hit;
    uint32_t material_id;
    std::optional<detail::RetainedSourceBakeHit> retained;
    std::array<float,2> high_uv,paint_uv;
    Vec3 toward_projector;
    bool backface;
    shade_device::MToonBakeSample animated;
  };
  const auto write_normal=[&](size_t at,size_t triangle,const std::array<float,3> &bary,
                              const TangentFrame &frame,const std::array<Vec3,2> &desired){
    if(canonical_pair_error){
      std::array<detail::NormalBakeVertex,3> columns;
      for(size_t k=0;k<3;++k){
        const auto corner=triangle*3+k,vertex=size_t(low.indices[corner]);
        const auto &t=o.low_tangents.empty()?low_frames[corner]:o.low_tangents[vertex];
        columns[k]=detail::normal_bake_vertex(low.normals[vertex],{t[0],t[1],t[2]},t[3],
            detail::NormalVertexBitangent::RawCross);
      }
      const auto basis=detail::normal_bake_basis(columns,{bary[0],bary[1],bary[2]},detail::NormalFragmentBasis::RawColumns);
      const std::array outputs{&result.normal,&result.maps.mtoon_normal};
      for(size_t role=0;role<outputs.size();++role){
        const auto encoded=detail::encode_normal_bake(basis,desired[role]);
        if(!encoded||encoded->quantized_angle_radians>*canonical_pair_error)
          throw std::invalid_argument("Projected normal exceeds the writable Mikk basis conditioning or quantization limit");
        std::copy_n(encoded->rgba.begin(),4,outputs[role]->rgba.data()+at*4);
      }
    }else if(o.encode_target_normal){
      const auto pbr=o.encode_target_normal(uint32_t(triangle),bary,desired[0]);
      if(pbr[0][3]!=255)throw std::invalid_argument("Explicit target normal encoder returned malformed normal data alpha");
      std::copy_n(pbr[0].begin(),4,result.normal.rgba.data()+at*4);
      if(o.normal_y_down)result.normal.rgba[at*4+1]=255-result.normal.rgba[at*4+1];
      if(dual_normal){
        const auto toon=have_source_normals?o.encode_target_normal(uint32_t(triangle),bary,desired[1]):pbr;
        if(toon[1][3]!=255)throw std::invalid_argument("Explicit target normal encoder returned malformed normal data alpha");
        std::copy_n(toon[1].begin(),4,result.maps.mtoon_normal.rgba.data()+at*4);
        if(o.normal_y_down)result.maps.mtoon_normal.rgba[at*4+1]=255-result.maps.mtoon_normal.rgba[at*4+1];
      }
    }else{
      auto mapped=frame.to_tangent(desired[0]);
      if(o.normal_y_down)mapped.y=-mapped.y;
      result.normal.rgba[at*4]=byte(mapped.x*.5f+.5f);
      result.normal.rgba[at*4+1]=byte(mapped.y*.5f+.5f);
      result.normal.rgba[at*4+2]=byte(mapped.z*.5f+.5f);
      result.normal.rgba[at*4+3]=255;
    }
  };
  const auto write_channels=[&](size_t at,const Channels &channels,const std::array<float,4> &pbr_color){
    for (int c=0;c<3;++c) {
      result.maps.color.rgba[at*4+c]=byte(linear_to_srgb(channels.color[c]));
      if(!float_emission)result.maps.emission.rgba[at*4+c]=byte(linear_to_srgb(channels.emission[c]));
    }
    result.maps.color.rgba[at*4+3]=byte(channels.color[3]);
    if(o.separate_pbr_color)for(int c=0;c<4;++c)result.maps.pbr_color.rgba[at*4+c]=byte(c<3?linear_to_srgb(pbr_color[c]):pbr_color[c]);
    if(!float_emission)result.maps.emission.rgba[at*4+3]=255;
    result.maps.metal_rough.rgba[at*4+1]=byte(channels.roughness);
    result.maps.metal_rough.rgba[at*4+2]=byte(channels.metallic); result.maps.metal_rough.rgba[at*4+3]=255;
    result.maps.transparent|=channels.color[3]<.9999f;
    result.coverage[at]=1; ++result.projected;
  };
  auto shade_resolved=[&](const ShadePoint &point,const shade_device::Values *sampled){
    const auto &[at,triangle,bary,frame,projection,material_id,retained,high_uv,paint_uv,toward_projector,backface,animated]=point;
    const auto *hit=&projection;
    const auto &m=source.materials[material_id];
    const auto &donor=donor_at(material_id);
    const auto &local=*donor.domain.source;
    const auto &normals=normals_at(material_id);
    const auto high_frames=donor.frames();
    const auto base=sampled?Channels{{sampled->color[0],sampled->color[1],sampled->color[2],sampled->color[3]},
        {sampled->emission[0],sampled->emission[1],sampled->emission[2]},sampled->roughness,sampled->metallic,sampled->occlusion}:
        material_base(m,local.mesh,hit->triangle,hit->barycentric,paint_uv,normals);
    auto channels=sampled?base:material_overlay(m,base,paint_uv,false);
    auto high_normal=normalized(hit->normal);
    if(float_emission){
      if(retained&&source_fields[material_id].emission_background){
#ifdef DOME_BAKE_RAY_REFERENCE
        const auto values=detail::sample_overlay_values(*m.maps->overlay,retained->paint_uv[0],retained->paint_uv[1],false);
        write_radiance(at,BakedEmissionSample{{values[2][0],values[2][1],values[2][2]},
            {values[4][0],values[4][1],values[4][2]},values[3][3]}.resolve(*source_fields[material_id].emission_background,1));
#else
        queue_emission(material_id,at,{{retained->paint_uv[0],retained->paint_uv[1]}, {}});
#endif
      }
#ifndef DOME_BAKE_RAY_REFERENCE
      else if(m.emission_batch){
        auto sample=m.emission_batch->sample(hit->triangle,hit->barycentric);
        if(normals.frozen_mtoon())std::ranges::copy(animated.emission,sample.image_uv);
        queue_emission(material_id,at,sample);
      }
#endif
      else{
        const auto value=m.resolved_emission?m.resolved_emission(hit->triangle,hit->barycentric):channels.emission;
        write_radiance(at,value);
#ifndef DOME_BAKE_RAY_REFERENCE
        if(summarize_radiance)radiance_summary.include(value);
#endif
      }
    }
    auto pbr_color=channels.color;
    const bool resolved_source=m.maps&&!m.maps->pbr_color.rgba.empty();
    if(o.separate_pbr_color){
      if(resolved_source)pbr_color=sampled?std::array<float,4>{sampled->pbr[0],sampled->pbr[1],sampled->pbr[2],sampled->pbr[3]}:
          sample(m.maps->pbr_color,paint_uv,false,true);
      else if(m.maps&&m.maps->source_only&&m.maps->overlay&&!m.maps->overlay->empty())
        pbr_color=sampled?std::array<float,4>{sampled->pbr[0],sampled->pbr[1],sampled->pbr[2],sampled->pbr[3]}:
            material_overlay(m,base,paint_uv,true).color;
    }
    if(!local.colors.empty()){
      std::array<float,4> tint{};for(int i=0;i<3;++i)for(int c=0;c<4;++c)tint[c]+=local.colors[local.mesh.indices[hit->triangle*3+i]][c]*hit->barycentric[i];
      for(int c=0;c<4;++c){if(!o.separate_pbr_color)channels.color[c]*=tint[c];else if(!resolved_source)pbr_color[c]*=tint[c];}
    }
    if(normals.native_mtoon_opaque())channels.color[3]=pbr_color[3]=1;
    if(retained){
      const auto &field=source_fields[material_id];
      std::array<float,4> encoded{};
      if(field.normal_image.image){
        if(sampled)std::copy_n(sampled->normal,4,encoded.begin());
        else encoded=sample_source_texture(field.normal_image,retained->normal_uv[0],retained->normal_uv[1],false);
      }
      high_normal=field.transport_normal(hit->triangle,hit->barycentric,encoded);
      if(backface)high_normal=high_normal*-1.f;
    }
    else if(!normals){
    if (normal_image(m)&&m.normal_strength>0) {
      TangentFrame tangent;
      if (local.tangents.empty())
        tangent = tangent_frame(local.mesh, high_frames, hit->triangle, hit->barycentric);
      else {
        auto supplied = basis(local.mesh,hit->triangle,high_normal,hit->barycentric,local.tangents);
        tangent = {supplied.tangent, supplied.bitangent, supplied.normal};
      }
      const auto normal_sample=sampled?std::array<float,4>{sampled->normal[0],sampled->normal[1],sampled->normal[2],0.f}:
          sample(*normal_image(m),high_uv,m.repeat_uv,false);
      auto detail=Vec3{(normal_sample[0]*2-1)*m.normal_strength,(normal_sample[1]*2-1)*m.normal_strength,normal_sample[2]*2-1};
      detail=length(detail)>1e-8f?normalized(detail):Vec3{0,0,1};
      high_normal=tangent.to_world(detail);
    }
    else if(m.maps && m.maps->source_maps && m.normal_strength>0){
      const auto &raw=*m.maps->source_maps;
      if(local.tangents.empty() || !raw.normal.image || raw.normal_scale==0)
        high_normal=detail::source_sampled_normal(local.mesh,raw,hit->triangle,hit->barycentric,m.normal_strength,
                                                sampled?sampled->normal:nullptr);
      else {
        // Explicit imported frames remain authoritative; affine UV applies to
        // the lookup, while the supplied XYZ/handedness defines its basis.
        auto supplied=basis(local.mesh,hit->triangle,high_normal,hit->barycentric,local.tangents);
        const auto encoded=sampled?std::array<float,4>{sampled->normal[0],sampled->normal[1],sampled->normal[2],0.f}:
            sample_surface_texture(local.mesh,raw,raw.normal,hit->triangle,hit->barycentric,false);
        double scale=double(raw.normal_scale)*m.normal_strength;
        double x=(encoded[0]*2-1)*scale,y=(encoded[1]*2-1)*scale,z=encoded[2]*2-1;
        double size=std::hypot(x,y,z);
        if(size>1e-20)high_normal=TangentFrame{supplied.tangent,supplied.bitangent,supplied.normal}.to_world(
          {float(x/size),float(y/size),float(z/size)});
      }
    }
    if(const auto *normal=shade_device::covered_normal_image(m)){
      float reference[4]{};
      const float *filtered=sampled?sampled->baked_normal:reference;
      if(!sampled){
        const auto &packet=*m.maps->overlay;
        const auto &baked=*m.maps->baked_base;
        const float normal_uv[]{high_uv[0],high_uv[1]};
        shade_device::sample_covered_normal({normal->rgba.data(),baked.coverage.data(),packet.padding()->data(),
            packet.resolution()},normal_uv,paint_compute::quantization(),reference);
      }
      const float coverage=filtered[3];
      if(coverage>0){
        const auto canonical=tangent_frame(local.mesh,high_frames,hit->triangle,hit->barycentric);
        const auto baked_world=canonical.to_world(Vec3{filtered[0],filtered[1],filtered[2]}/coverage);
        high_normal=normalized(high_normal*(1-coverage)+baked_world*coverage);
      }
    }
    }
    std::array<Vec3,2> desired{high_normal,high_normal};
    if(const auto &typed=normals.native_mtoon()){
      const auto &bake=m.maps->baked_base;
      const bool paired=bake&&!bake->maps.mtoon_normal.rgba.empty();
      const std::array maps{m.maps->source_maps.get(),typed.get()};
      shade_device::Values reference{};
#ifdef DOME_BAKE_RAY_REFERENCE
      if(paired){
        const auto &packet=*m.maps->overlay;
        shade_device::sample_covered_normal({bake->maps.normal.rgba.data(),bake->resolved_normal_override?nullptr:bake->coverage.data(),
            packet.padding()->data(),packet.resolution(),bake->maps.mtoon_normal.rgba.data()},
            high_uv,paint_compute::quantization(),reference.baked_normal,reference.baked_mtoon_normal);
      }
      const auto sample_intrinsic=[&](const PaintSourceMaps &maps,float (&output)[4]){
        if(!maps.normal.image)return;
        const auto sample=sample_surface_texture(local.mesh,maps,maps.normal,hit->triangle,hit->barycentric,false);
        std::ranges::copy(sample,output);
      };
      sample_intrinsic(*m.maps->source_maps,reference.normal);
      sample_intrinsic(*typed,reference.mtoon_normal);
      if(paired&&bake->maps.mtoon_back_normal){
        PaintSourceTexture view;
        view.image=bake->maps.mtoon_back_normal;
        view.wrap_s=view.wrap_t=33071;
        view.min_filter=view.mag_filter=9729;
        const auto value=sample_source_texture(view,high_uv[0],high_uv[1],false);
        std::ranges::copy(value,reference.mtoon_back_normal);
      }
      sampled=&reference;
#else
      if(!sampled){
        if(paired||maps[0]->normal.image||typed->normal.image)
          throw std::logic_error("Native MToon Bake donor requires GPU material samples");
        sampled=&reference;
      }
#endif
      const auto coverage=paired?sampled->baked_normal[3]:0.f;
      const auto canonical=paired?tangent_frame(local.mesh,high_frames,hit->triangle,hit->barycentric):
          TangentFrame{{},{},high_normal};
      const bool legacy=normals.toon_version()==MToonVersion::V0;
      const std::array intrinsic{sampled->normal,sampled->mtoon_normal};
      const std::array baked{sampled->baked_normal,sampled->baked_mtoon_normal};
      for(size_t role=0;role<desired.size();++role){
        const bool mtoon_back=role==1&&backface&&!legacy;
        const auto derivatives=role==1&&normals.frozen_mtoon()?&animated.normal_uv_derivatives:nullptr;
        const auto original=detail::source_sampled_normal_placed(local.mesh,*maps[role],hit->triangle,
            hit->barycentric,canonical.normal,AffineTransform{},intrinsic[role],1,mtoon_back,derivatives);
        desired[role]=original;
        if(coverage>1e-8f){
          const auto *rgb=baked[role];
          Vec3 detail;
          if(mtoon_back&&bake->maps.mtoon_back_normal){
            const auto *back=sampled->mtoon_back_normal;
            detail=canonical.to_world({back[0]*2-1,1-back[1]*2,1-back[2]*2});
          }else detail=mtoon_back?canonical.to_world({rgb[0],-rgb[1],-rgb[2]}):
                                   canonical.to_world({rgb[0],rgb[1],rgb[2]});
          desired[role]=normalized(original*(1-coverage)+detail*coverage);
        }
      }
      if(backface)desired[0]=desired[0]*-1.f;
      if(legacy&&dot(desired[1],toward_projector)<0)desired[1]=desired[1]*-1.f;
    }else if(normals){
#ifndef DOME_BAKE_RAY_REFERENCE
      if(normals.bake_normal_images()){
        if(!sampled)throw std::logic_error("Prepared Bake donor requires GPU normal samples");
        detail::SourceBakeNormalResolver::FilteredTextures filtered;
        std::ranges::copy(sampled->normal,filtered[0].begin());
        std::ranges::copy(sampled->mtoon_normal,filtered[1].begin());
        std::ranges::copy(sampled->mtoon_back_normal,filtered[2].begin());
        desired=normals.with_filtered_textures(hit->triangle,hit->barycentric,filtered,backface);
      }else
#endif
        desired=normals(hit->triangle,hit->barycentric,backface);
      if(backface){
        desired[0]=desired[0]*-1.f;
        const auto version=normals.toon_version();
        if(!version||(*version==MToonVersion::V0&&dot(desired[1],toward_projector)<0))
          desired[1]=desired[1]*-1.f;
      }
    }
    if(normals)for(auto &direction:desired){if(!finite(direction)||length(direction)<1e-10f)throw std::invalid_argument("Source normal resolver returned a singular direction");direction=normalized(direction);}
    if(!canonical_pair_error&&(!o.encode_target_normal||!dual_normal)&&normals&&length(desired[0]-desired[1])>1e-6f)
      throw std::invalid_argument("Source PBR/MToon normals differ; enable genuine target normal preparation to retain both roles");
    if(o.supersample){
      const auto output=sample_texel(at);
      auto &sum=sample_sums[output];
      if(!sum.hits){
        sum.triangle=uint32_t(triangle);
        sum.bary=bary;
      }
      ++sum.hits;
      for(size_t role=0;role<desired.size();++role)sum.normal[role]+=desired[role];
      sum.color.add(channels.color);
      if(o.separate_pbr_color)pbr_sums[output].add(pbr_color);
      sum.roughness+=channels.roughness;
      sum.metallic+=channels.metallic;
      if(!float_emission)
        for(size_t c=0;c<3;++c)sum.emission[c]+=channels.emission[c];
    }else write_normal(at,triangle,bary,frame,desired);
#ifdef DOME_BAKE_RAY_REFERENCE
    const float occlusion=ambient_samples.empty()?1:
        ambient(*query,hit->position,normalized(hit->normal),ambient_samples,o,result);
    store_ambient(at,channels.ao*occlusion);
#else
    if(!ambient_samples.empty()){
      if(ambient_samples.size()>o.max_rays-result.rays)throw std::length_error("Bake ray budget exceeded");
      result.rays+=ambient_samples.size();
      ambient_texels.push_back({uint32_t(at),channels.ao});
      ambient_frames.push_back(ambient_frame(hit->position,normalized(hit->normal),o.ray_bias));
      if(ambient_frames.size()==ambient_capacity)flush_ambient();
    }else store_ambient(at,channels.ao);
#endif
    if(!o.supersample)write_channels(at,channels,pbr_color);
  };
#ifndef DOME_BAKE_RAY_REFERENCE
  std::vector<shade_device::MaterialInput> material_inputs;
  material_inputs.reserve(source.materials.size());
  std::vector<uint8_t> device_material(source.materials.size());
  size_t maximum_coordinate_columns=0;
  bool animated_material=false,animated_mask=false;
  for(size_t i=0;i<source.materials.size();++i){
    const auto &normals=normals_at(i);
    if(const auto &frozen=normals.frozen_mtoon()){
      animated_material=true;
      animated_mask|=frozen->needs_mask();
    }
    const bool sample_normals=!normals&&!retained_field(i);
    const auto &material=source.materials[i];
    const PaintSourceTexture *retained_image=retained_field(i)?&source_fields[i].normal_image:nullptr;
    const auto &input=material_inputs.emplace_back(material,o.separate_pbr_color,
        sample_normals&&needs_map(i)?normal_image(material):nullptr,sample_normals,retained_image,
        retained_field(i)?source_fields[i].atlas.get():nullptr,
        retained_field(i)&&source_fields[i].emission_background.has_value(),normals);
    device_material[i]=input.needs_sampling();
    maximum_coordinate_columns=std::max(maximum_coordinate_columns,size_t(input.transfer.coordinates.count));
  }
  using MaskSampler=detail::SourceUvSampler;
  constexpr size_t probes=3;
  constexpr float derivative_step=.001f;
  const auto batch_limit=animated_mask?std::min(shade_device::batch_capacity,MaskSampler::max_batch/probes):
      shade_device::batch_capacity;
  const auto material_capacity=maximum_coordinate_columns||animated_material?std::min(sample_sites,batch_limit):0;
  std::vector<ShadePoint> material_points;
  material_points.reserve(material_capacity);
  std::vector<size_t> material_order;
  material_order.reserve(material_capacity);
  std::vector<shade_device::Uv> material_coordinates(material_capacity*maximum_coordinate_columns);
  std::vector<shade_device::Values> material_sampled(material_capacity),material_results(material_capacity);
  std::vector<std::array<float,2>> authored_uv(animated_material?material_capacity*probes:0);
  std::vector<MaskSampler::Coordinate> mask_coordinates(animated_mask?material_capacity*probes:0);
  std::vector<uint32_t> mask_samples(mask_coordinates.size());
  detail::BakeSamplerCache<MaskSampler> mask_cache(sampler_cache_bytes);
  auto flush_materials=[&]{
    if(material_points.empty())return;
    cancel(o);
    material_order.resize(material_points.size());
    std::iota(material_order.begin(),material_order.end(),size_t(0));
    const auto id=[&](size_t row){return material_points[row].material_id;};
    if(!std::ranges::is_sorted(material_order,{},id))std::ranges::sort(material_order,{},id);
    for(size_t first=0;first<material_order.size();){
      const auto material_id=id(material_order[first]);
      size_t end=first+1;
      while(end<material_order.size()&&id(material_order[end])==material_id)++end;
      const auto &mesh=donor_at(material_id).domain.source->mesh;
      const auto count=end-first;
      if(const auto &frozen=normals_at(material_id).frozen_mtoon()){
        for(size_t i=first;i<end;++i){
          if((i&255)==0)cancel(o);
          const auto &hit=material_points[material_order[i]].hit;
          auto *uv=authored_uv.data()+(i-first)*probes;
          uv[0]=frozen->uv(mesh,hit.triangle,hit.barycentric);
          for(size_t axis=1;axis<probes;++axis){
            auto bary=hit.barycentric;
            bary[0]-=derivative_step;bary[axis]+=derivative_step;
            uv[axis]=frozen->uv(mesh,hit.triangle,bary);
          }
        }
        const bool mask=frozen->needs_mask();
        if(mask){
          constexpr auto role=MToonSlot::UvMask;
          const auto &view=frozen->binding->roles[size_t(role)];
          const auto &texture=frozen->binding->material.textures[size_t(role)];
          auto &sampler=mask_cache.get(material_id,[&](const auto &reserve){
            reserve(view.image->rgba.size()+MaskSampler::table_bytes+
                    mask_coordinates.size()*(sizeof(MaskSampler::Coordinate)+sizeof(uint32_t)));
            return detail::upload_source_uv_sampler(view,texture.encoding==MToonEncoding::Srgb,
                MaskSampler::Output(texture.channel),mask_coordinates.size());
          },[&]{return material_cache.trim_idle()||radiance_cache.trim_idle();});
          for(size_t i=0;i<count*probes;++i){
            const auto uv=frozen->sample_uv(role,authored_uv[i]);
            mask_coordinates[i]={uv[0],uv[1]};
          }
          sampler.read(std::span(mask_coordinates).first(count*probes),std::span(mask_samples).first(count*probes));
          cancel(o);
        }
        for(size_t i=first;i<end;++i){
          if((i&255)==0)cancel(o);
          const auto offset=(i-first)*probes;
          const auto uv=[&](MToonSlot role,size_t probe=0){
            return frozen->sample_uv(role,authored_uv[offset+probe],mask?std::bit_cast<float>(mask_samples[offset+probe]):1.f);
          };
          auto &sample=material_points[material_order[i]].animated;
          if(frozen->use_base)sample.base=uv(MToonSlot::Base);
          sample.emission=uv(MToonSlot::Emission);
          if(normals_at(material_id).native_mtoon()->normal.image){
            sample.normal=uv(MToonSlot::Normal);
            for(size_t d=0;d<2;++d){
              const auto shifted=uv(MToonSlot::Normal,d+1);
              for(size_t k=0;k<2;++k)
                sample.normal_uv_derivatives[d*2+k]=(double(shifted[k])-sample.normal[k])/derivative_step;
            }
          }
        }
      }
      if(device_material[material_id]){
        const auto &input=material_inputs[material_id];
        const auto stride=input.transfer.coordinates.count;
        auto coordinates=std::span(material_coordinates).first(count*stride);
        for(size_t i=first;i<end;++i){
          if((i&255)==0)cancel(o);
          const auto &point=material_points[material_order[i]];
          input.coordinates(mesh,point.hit.triangle,point.hit.barycentric,point.paint_uv,point.high_uv,
              point.retained?point.retained->normal_uv:shade_device::Uv{},coordinates.subspan((i-first)*stride,stride),&point.animated);
        }
        auto &sampler=material_cache.get(material_id,[&](const auto &reserve){
          return shade_device::upload(input.images,input.parameters,input.transfer,input.overlay,o.cancelled,input.atlas,reserve);
        },[&]{return radiance_cache.trim_idle()||mask_cache.trim_idle();});
        sampler.read(coordinates,std::span(material_sampled).first(count),o.cancelled);
        for(size_t i=first;i<end;++i)material_results[material_order[i]]=material_sampled[i-first];
      }
      first=end;
    }
    for(size_t i=0;i<material_points.size();++i){
      if((i&63)==0)cancel(o);
      const auto &point=material_points[i];
      shade_resolved(point,device_material[point.material_id]?&material_results[i]:nullptr);
    }
    material_points.clear();
  };
#endif
  auto shade=[&](size_t at,size_t triangle,const std::array<float,3> &bary,Vec3 toward_projector,
                 const TangentFrame &frame,const std::optional<SurfaceHit> &hit){
    uint32_t material_id=0;
    bool backface=false;
    if(hit){
      material_id=source.triangle_materials.empty()?0:source.triangle_materials[hit->triangle];
      const auto first=size_t(hit->triangle)*3;
      const auto a=source.mesh.positions[source.mesh.indices[first]],
          b=source.mesh.positions[source.mesh.indices[first+1]],
          c=source.mesh.positions[source.mesh.indices[first+2]];
      auto facing=dot(cross(b-a,c-a),toward_projector);
      if(donor_at(material_id).domain.reverse_winding)facing=-facing;
      backface=facing<=0;
    }
    if(!hit||(!o.allow_backfaces&&backface)){
      if(o.supersample)++sample_sums[sample_texel(at)].misses;
      else {result.coverage[at]=3;++result.missed;}
      return;
    }
    const auto &donor=donor_at(material_id);
    const auto &local=donor.domain.source->mesh;
    auto local_hit=*hit;
    if(local_hit.triangle<donor.first_triangle||local_hit.triangle-donor.first_triangle>=local.indices.size()/3)
      throw std::logic_error("Bake hit material belongs to a different donor");
    local_hit.triangle-=donor.first_triangle;
    std::optional<detail::RetainedSourceBakeHit> retained;
    if(retained_field(material_id))
      retained=source_fields[material_id].sample(local_hit.triangle,local_hit.barycentric);
    auto high_uv=local.uv.empty()?std::array<float,2>{}:texcoord(local,local_hit.triangle,local_hit.barycentric);
    if(retained)high_uv=retained->paint_uv;
    const auto paint_uv=detail::bake_paint_coordinates(normals_at(material_id).paint_domain().get(),
        local_hit.triangle,local_hit.barycentric,high_uv);
    ShadePoint point{at,triangle,bary,frame,local_hit,material_id,std::move(retained),high_uv,paint_uv,toward_projector,backface,{}};
#ifndef DOME_BAKE_RAY_REFERENCE
    if(device_material[material_id]||normals_at(material_id).frozen_mtoon()||!material_points.empty()){
      material_points.push_back(std::move(point));
      if(material_points.size()==material_capacity)flush_materials();
      return;
    }
#else
    if(normals_at(material_id).frozen_mtoon())
      throw std::invalid_argument("Frozen MToon Bake requires GPU material sampling");
#endif
    shade_resolved(point,nullptr);
  };
#ifdef DOME_BAKE_RAY_REFERENCE
  SurfaceQueryOptions ray_options;
  ray_options.cancelled=o.cancelled;
#endif
  const auto target_frame=[&](size_t triangle,const std::array<float,3> &bary){
    if(o.low_tangents.empty()){
      auto frame=tangent_frame(low,low_frames,triangle,bary);
      return std::pair{frame,normalized(frame.normal)};
    }
    const auto normal=interpolate(low,triangle,bary,true);
    const auto supplied=basis(low,triangle,normal,bary,o.low_tangents);
    return std::pair{TangentFrame{supplied.tangent,supplied.bitangent,supplied.normal},normal};
  };
  auto project_texel=[&](size_t at,size_t triangle,const std::array<float,3> &bary,
#ifdef DOME_BAKE_RAY_REFERENCE
                         double rounding_radius){
#else
                         const device::ProjectionHit *projected){
#endif
#ifdef DOME_BAKE_RAY_REFERENCE
    if(ray_projection&&++result.rays>o.max_rays)throw std::length_error("Bake ray budget exceeded");
#endif
    if(o.supersample){
      auto &owner=sample_sums[sample_texel(at)].chart;
      if(owner==UINT32_MAX)owner=chart[triangle];
      if(owner!=chart[triangle])return;
    }
    const auto [frame,normal]=target_frame(triangle,bary);
    Vec3 toward_projector=normal;
    Vec3 cage_offset;
    if(!o.cage_positions.empty()){
      Vec3 cage;
      for(size_t i=0;i<3;++i)cage+=o.cage_positions[low.indices[triangle*3+i]]*bary[i];
      cage_offset=cage-interpolate(low,triangle,bary,false);
      // The cage ray can approach the donor from a different side than the
      // target normal points toward. Classify the side of the actual ray.
      if(length(cage_offset)>1e-8f)toward_projector=cage_offset;
    }
    std::optional<SurfaceHit> hit;
    if(!ray_projection){
      const auto source_triangle=o.source_triangles.empty()?uint32_t(triangle):o.source_triangles[triangle];
      auto source_bary=bary;
      if(!o.source_triangles.empty()){
        source_bary={};
        for(size_t k=0;k<3;++k)for(size_t axis=0;axis<3;++axis)
          source_bary[axis]+=bary[k]*o.source_corner_barycentrics[triangle*3+k][axis];
      }
      const auto matched=interpolate(source.mesh,source_triangle,source_bary,false);
      if(!corresponding_topology||within_projection_bounds(interpolate(low,triangle,bary,false),matched,normal,o))
        hit=SurfaceHit{source_triangle,matched,
                       interpolate(source.mesh,source_triangle,source_bary,true),source_bary,0};
    }else{
#ifdef DOME_BAKE_RAY_REFERENCE
      const auto position=interpolate(low,triangle,bary,false);
      const auto offset=o.cage_positions.empty()?normal*o.front_distance:cage_offset;
      const float front=length(offset);
      const auto direction=front>1e-8f?offset/front:normal;
      hit=detail::BakeRayQuery::cast(*query,position+offset,direction*-1,front+o.back_distance,
                                     rounding_radius,ray_options);
#else
      hit=detail::BakeRayQuery::resolve(*query,*projected);
#endif
    }
    shade(at,triangle,bary,toward_projector,frame,hit);
  };
#ifdef DOME_BAKE_RAY_REFERENCE
  std::vector<uint32_t> owner(sample_sites,UINT32_MAX);
#else
  namespace raster=detail::bake_raster;
  std::vector<float> axis(raster_resolution);
  for(uint32_t i=0;i<raster_resolution;++i)axis[i]=(i+.5f)/raster_resolution;
  const raster::ProjectionSettings projection_settings{o.front_distance,o.back_distance,
      !o.low_tangents.empty(),!o.cage_positions.empty()};
  auto atlas=[&]{
    std::span<const uint8_t> writable=o.writable;
    std::vector<uint8_t> expanded;
    if(o.supersample&&!writable.empty()){
      expanded.resize(sample_sites);
      for(size_t at=0;at<sample_sites;++at){
        if(at%raster_resolution==0)cancel(o);
        expanded[at]=writable[sample_texel(at)];
      }
      writable=expanded;
    }
    return ray_projection?device_query->create_projection_target(axis,writable,projection_settings):
                          raster::create(axis,writable);
  }();
  std::vector<raster::Span> raster_spans;
  std::vector<uint32_t> raster_faces;
  std::vector<raster::ProjectionFace> projection_faces;
  raster_spans.reserve(raster::span_capacity);
  raster_faces.reserve(raster::span_capacity);
  if(ray_projection)projection_faces.reserve(raster::span_capacity);
  uint32_t pending_candidates=0;
  auto flush_raster=[&]{
    if(!pending_candidates)return;
    const auto batch=ray_projection?
        atlas->rasterize_and_project(raster_spans,projection_faces,pending_candidates,o.max_rays-result.rays,
                                    uint32_t(SurfaceQueryOptions{}.max_triangle_tests),o.cancelled):
        atlas->rasterize(raster_spans,pending_candidates,o.cancelled);
    result.overlapping+=batch.overlaps;
    result.rays+=batch.hits.size();
    for(const auto &block:batch.blocks){
      cancel(o);
      for(uint32_t index=block.offset;index<block.offset+block.count;++index){
        const auto &sample=batch.samples[index];
        project_texel(sample.pixel,raster_faces[sample.span],
            {sample.barycentric[0],sample.barycentric[1],sample.barycentric[2]},
            ray_projection?&batch.hits[index]:nullptr);
      }
    }
    raster_spans.clear();
    raster_faces.clear();
    projection_faces.clear();
    pending_candidates=0;
  };
#endif
  const size_t triangle_count=target_triangles.empty()?low.indices.size()/3:target_triangles.size();
  for (size_t face=0;face<triangle_count;++face) {
    const size_t triangle=target_triangles.empty()?face:target_triangles[face];
    const double rounding_radius=ray_projection?
        projection_rounding_radius(low,triangle,source_placement.target_rounding_origin):0;
    if(o.progress && face%64==0)o.progress(.05f+.85f*float(face)/float(triangle_count));
    cancel(o);
    const auto uv=bake_uv_face(low,triangle,raster_resolution);
#ifdef DOME_BAKE_RAY_REFERENCE
    for(int y=uv.bottom;y<=uv.top;++y)for(int x=uv.left;x<=uv.right;++x){
      if (!(result.raster_samples++%64)) cancel(o);
      if (result.raster_samples>o.max_raster_samples) throw std::length_error("Bake UV raster budget exceeded");
      const auto bary=uv.sample(x,y,raster_resolution,o.supersample);
      if(!bary)continue;
      auto at=size_t(y)*raster_resolution+x;
      if(result.coverage[o.supersample?sample_texel(at):at]==4)continue;
      if (owner[at]!=UINT32_MAX) { ++result.overlapping; continue; }
      owner[at]=uint32_t(triangle);
      project_texel(at,triangle,*bary,rounding_radius);
    }
#else
    if(uv.left>uv.right||uv.bottom>uv.top)continue;
    const auto count=uint32_t(uv.right-uv.left+1)*uint32_t(uv.top-uv.bottom+1);
    if(count>o.max_raster_samples-result.raster_samples)
      throw std::length_error("Bake UV raster budget exceeded");
    result.raster_samples+=count;
    auto descriptor=uv.span();
    raster::ProjectionFace projection{};
    if(ray_projection){
      projection.radius_bits=std::bit_cast<uint64_t>(rounding_radius);
      for(unsigned i=0;i<3;++i){
        const auto vertex=low.indices[triangle*3+i];
        projection.positions[i]=low.positions[vertex];
        const auto normal=low.normals[vertex];
        projection.normals[i]=projection_settings.supplied_tangents?normal:normalized(normal);
        if(projection_settings.explicit_cage)projection.cage[i]=o.cage_positions[vertex];
      }
      if(projection_settings.supplied_tangents){
        const auto *p=projection.positions;
        projection.geometric_normal=normalized(cross(p[1]-p[0],p[2]-p[0]));
      }
    }
    for(uint32_t first=0;first<count;){
      const auto accepted=std::min(count-first,raster::candidate_capacity-pending_candidates);
      descriptor.first=pending_candidates;
      descriptor.rectangle_offset=first;
      raster_spans.push_back(descriptor);
      raster_faces.push_back(uint32_t(triangle));
      if(ray_projection)projection_faces.push_back(projection);
      first+=accepted;
      pending_candidates+=accepted;
      if(pending_candidates==raster::candidate_capacity||raster_spans.size()==raster::span_capacity)flush_raster();
    }
#endif
  }
#ifndef DOME_BAKE_RAY_REFERENCE
  flush_raster();
  atlas.reset();
  flush_materials();
  material_cache.clear();
#endif
  if(result.overlapping&&o.fail_on_overlap)
    throw std::runtime_error("Overlapping low UV coverage: "+std::to_string(result.overlapping)+
                             (o.supersample?" sample sites":" texels"));
  const auto validate_coverage=[&]{
    if(result.missed&&o.fail_on_miss)
      throw std::runtime_error("Projection missed "+std::to_string(result.missed)+" low UV texels");
    if(!result.projected)throw std::runtime_error(o.writable.empty()?"No low UV texels projected onto the high source":
                                                "No writable Bake texels projected onto the high source");
  };
  if(!o.supersample)validate_coverage();
#ifndef DOME_BAKE_RAY_REFERENCE
  flush_ambient();
  device_query.reset();
  flush_emission();
  radiance_cache.clear();
#endif
  if(o.supersample){
    for(size_t at=0;at<pixels;++at){
      if(at%o.resolution==0)cancel(o);
      const auto &sum=sample_sums[at];
      if(sum.misses)++result.missed;
      if(!sum.hits){
        if(sum.misses)result.coverage[at]=3;
        continue;
      }
      const auto mean_emission=std::array{float(sum.emission[0]/sum.hits),
          float(sum.emission[1]/sum.hits),float(sum.emission[2]/sum.hits)};
      if(float_emission){
        if(sum.radiance_samples!=sum.hits)throw std::logic_error("Incomplete Bake sample radiance");
        emission[at]=mean_emission;
#ifndef DOME_BAKE_RAY_REFERENCE
        radiance_summary.include(mean_emission);
#endif
      }
      const auto frame=target_frame(sum.triangle,sum.bary).first;
      std::array<Vec3,2> direction;
      // Opposite source directions can have no usable mean. The chosen
      // target frame supplies a deterministic, neutral normal in that case.
      for(size_t role=0;role<direction.size();++role)
        direction[role]=length(sum.normal[role])>1e-8f?normalized(sum.normal[role]):normalized(frame.normal);
      write_normal(at,sum.triangle,sum.bary,frame,direction);
      const Channels channels{sum.color.resolve(sum.hits),mean_emission,
          sum.roughness/float(sum.hits),sum.metallic/float(sum.hits)};
      write_channels(at,channels,o.separate_pbr_color?pbr_sums[at].resolve(sum.hits):std::array<float,4>{});
      write_ambient(at,float(sum.ao/sum.hits));
    }
    validate_coverage();
    std::vector<detail::BakeSampleSum>().swap(sample_sums);
    std::vector<detail::BakeSampleSum::Color>().swap(pbr_sums);
  }
  if(o.progress)o.progress(.9f);
  cancel(o); if (o.padding) pad(result,o,emission); cancel(o);
  if(float_emission){
#ifdef DOME_BAKE_RAY_REFERENCE
    const auto generate=target_triangles.empty()?BakedEmissionField::generate:BakedEmissionField::generate_compact;
    result.emission_field=generate(o.resolution,[&](size_t i){
      const bool covered=result.coverage[i]==1||result.coverage[i]==2;
      return BakedEmissionSample{{},emission[i],covered?1.f:0.f};
    },{emission_budget,o.cancelled});
#else
    result.emission_field=detail::BakeEmissionAccess::seal(o.resolution,emission,result.coverage,
        result.projected+result.padded,radiance_summary,!target_triangles.empty(),{emission_budget,o.cancelled});
#endif
  }
  cancel(o);
  if(o.progress)o.progress(1);
  return result;
}
BakeResult bake_mesh(const Mesh &low,const BakeSource &source,const BakeOptions &options){
 return bake_mesh_impl(low,source,options,{});
}
BakeResult detail::bake_mesh_source_normals(const Mesh &low,const BakeSource &source,const BakeOptions &options,
 const SourceBakeNormalResolver &normal,std::span<const uint32_t> target_triangles,
 std::span<const RetainedSourceBakeField> source_fields,SourceBakePlacement source_placement,
 std::span<const Tangent> target_metric_corners,bool corresponding_topology,bool absolute_emission,
 std::optional<float> canonical_pair_error){
 return bake_mesh_impl(low,source,options,normal,target_triangles,source_fields,source_placement,
                       target_metric_corners,corresponding_topology,true,absolute_emission,canonical_pair_error);
}
BakeResult detail::bake_mesh_native_attributes(const Mesh &low,const BakeSource &source,const BakeOptions &options,
 const SourceBakeNormalResolver &normal,std::span<const RetainedSourceBakeField> source_fields,
 SourceBakePlacement source_placement,std::span<const Tangent> target_metric_corners,bool corresponding_topology){
 if(!options.encode_target_normal)throw std::invalid_argument("Authored native Bake needs its exact target frame encoder");
 return bake_mesh_impl(low,source,options,normal,{},source_fields,source_placement,
                       target_metric_corners,corresponding_topology,false);
}
} // namespace dome
