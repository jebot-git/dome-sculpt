// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "normal-frame-runtime.hpp"
#include "normal-bake-frames.hpp"
#include "vrm1-normal-authority.hpp"
#include "export-corner-coordinates.hpp"
#include "native-paint-sampling.hpp"
#include "native-paint-bake.hpp"
#include "canonical-paint-sampling.hpp"
#include "native-paint-frame-source.hpp"
#include "native-paint-export-policy.hpp"
#include "dome/color-paint-sampling.hpp"
#include "source-morph.hpp"
#include "dome/humanoid-creator.hpp"
#include "normal-preparation-state.hpp"
#include <algorithm>
#include <map>
#include <numeric>
namespace dome::detail {
struct NormalFrameExport {
  ObjectSurface surface;
  // Exact original REST vertex for every expanded emitted vertex. Attribute
  // consumers validate against input authority before following this map.
  std::vector<uint32_t> rest_vertices;
  // Native core-PBR only: exact retained sampling coordinates, remapped by the
  // same full frame layout as every geometric and deformation attribute.
  std::vector<std::array<float,2>> normal_coordinates;
  std::vector<std::array<float,2>> paint_coordinates;
  std::shared_ptr<const PolygonColorSurface> input_polygon_colors;
  std::vector<Tangent> tangents;
  std::vector<std::vector<Vec3>> normal_targets,tangent_targets;
  const ImportedPrimitive *source=nullptr;
  PaintSourceTexture canonical_normal,prepared_normal;
};

inline bool native_mikk_texture(const ObjectSurface &surface) {
  const auto &maps=surface.textures;
  if (!maps || surface.appearance || surface.material_bindings || surface.material.toon ||
      maps->normal_projection || maps->color_projection)
    return false;
  const auto &bake=maps->baked_base;
  const bool canonical_bake=bake && bake->normal_interpretation==BakedNormalInterpretation::CanonicalMikk &&
      !bake->normal_field && !bake->normal_authority && !bake->maps.normal.rgba.empty();
  if (!maps->source_maps) return canonical_bake && !maps->normal.rgba.empty();
  // A static triangle polygon uses distinct vertices and one geometric normal
  // on each face. An untransformed UV0 derivative has the same tangent frame
  // as Mikk there, so portable output can carry the actual normal basis.
  const auto &source=*maps->source_maps;
  if (surface.deformation || source.uses_alternate_uv() || !source.normal.image || source.normal_scale<=0 ||
      source.normal.texcoord!=0 || source.normal.uv_transform!=std::array<float,6>{1,0,0,1,0,0} ||
      (!maps->normal.rgba.empty() && !canonical_bake)) return false;
  const auto &mesh=surface.mesh;
  if (mesh.indices.size()!=mesh.positions.size() || mesh.normals.size()!=mesh.positions.size() ||
      mesh.indices.size()%3) return false;
  for (size_t corner=0; corner<mesh.indices.size(); ++corner) {
    if (mesh.indices[corner]!=corner) return false;
    const auto normal=mesh.normals[corner], face=mesh.normals[corner-corner%3];
    if (normal.x!=face.x || normal.y!=face.y || normal.z!=face.z) return false;
  }
  return true;
}

// Static bakes can use the full native corner domain. Keep one representative
// per original vertex and allocate entries only for genuinely different hands
// or tangent directions. The exact rest vertex is part of the split identity.
inline NormalFrameLayout native_mikk_static_layout(const Mesh &rest,std::span<const Tangent> tangents,
    const std::function<bool()> &cancelled) {
  NormalFrameLayout layout;
  layout.indices.resize(rest.indices.size());
  layout.vertices.reserve(rest.positions.size());layout.corners.reserve(rest.positions.size());
  std::vector<uint32_t> by_vertex(rest.positions.size(),UINT32_MAX);
  const auto stop=[&](size_t i) {
    if ((i&1023)==0 && cancelled && cancelled()) throw std::runtime_error("Native Bake frame export cancelled");
  };
  // The first pass identifies the used rest vertices without allocating a
  // map entry for every corner of a large mesh.
  for (size_t c=rest.indices.size(); c-->0;) {
    stop(c);
    by_vertex[rest.indices[c]]=uint32_t(c);
  }
  for (size_t v=0; v<by_vertex.size(); ++v) {
    stop(v);
    auto &index=by_vertex[v];
    if (index==UINT32_MAX) continue;
    layout.corners.push_back(index);
    index=uint32_t(layout.vertices.size());
    layout.vertices.push_back(uint32_t(v));
  }
  std::map<std::pair<uint32_t,Tangent>,uint32_t> split;
  for (size_t c=0; c<rest.indices.size(); ++c) {
    stop(c);
    const auto vertex=rest.indices[c];
    const auto original=by_vertex[vertex];
    auto &index=layout.indices[c];
    index=original;
    if (tangents[layout.corners[original]]==tangents[c]) continue;
    auto [entry,added]=split.try_emplace({vertex,tangents[c]},uint32_t(layout.vertices.size()));
    if (added) {
      if (layout.vertices.size()==2'000'000)
        throw std::length_error("Split Bake tangents exceed the native geometry limit");
      layout.vertices.push_back(vertex);
      layout.corners.push_back(uint32_t(c));
    }
    index=entry->second;
  }
  return layout;
}

inline NormalFrameExport native_mikk_export(const ObjectSurface &input,
    const std::function<bool()> &cancelled) {
  const auto stop=[&](size_t i) {
    if ((i&1023)==0 && cancelled && cancelled()) throw std::runtime_error("Native Bake frame export cancelled");
  };
  const auto &rest=input.mesh;
  // Evaluate the native UV0 Mikk frame at rest and at every morph endpoint
  // before splitting. A shared rest vertex can have distinct corner tangents
  // even when its POSITION, NORMAL and UV0 are identical.
  const auto *morphs=input.deformation&&input.deformation->morphs?&*input.deformation->morphs:nullptr;
  const auto frames=morphs&&!morphs->targets.empty()?normal_bake_frame_candidate(rest,input.deformation.get(),nullptr,
      {128*1024*1024,128*1024*1024,cancelled}).frames:nullptr;
  const auto generated=frames?std::vector<Tangent>{}:tangent_corners(rest,cancelled);
  const auto &tangents=frames?frames->pbr->tangents:generated;
  const std::span<const NormalFrameTarget> targets=frames?std::span(frames->pbr->targets):std::span<const NormalFrameTarget>{};
  auto layout=frames?normal_frame_layout(rest,*frames,cancelled):native_mikk_static_layout(rest,tangents,cancelled);
  if (frames && layout.vertices.size()==rest.positions.size()) {
    // Keep original indexing whenever there is no split or unused vertex.
    std::vector<uint32_t> order(rest.positions.size(),UINT32_MAX);
    bool one_to_one=true;
    for (size_t i=0; i<layout.vertices.size(); ++i) {
      stop(i);
      auto &corner=order[layout.vertices[i]];
      one_to_one&=corner==UINT32_MAX;
      corner=layout.corners[i];
    }
    if (one_to_one) {
      std::iota(layout.vertices.begin(),layout.vertices.end(),uint32_t(0));
      layout.corners=std::move(order);
      layout.indices=rest.indices;
    }
  }
  NormalFrameExport out;
  out.surface={input.id,input.name,input.transform,input.material,{},input.textures,{},input.groups};
  out.surface.affine_edit=input.affine_edit;
  out.surface.rig_source=input.rig_source;
  out.input_polygon_colors=input.polygon_colors;
  auto &mesh=out.surface.mesh;
  mesh.indices=std::move(layout.indices);
  mesh.uv_seams=rest.uv_seams;
  mesh.positions.reserve(layout.vertices.size());mesh.normals.reserve(layout.vertices.size());
  mesh.uv.reserve(layout.vertices.size());out.tangents.reserve(layout.vertices.size());
  if (!rest.uv_pins.empty()) mesh.uv_pins.reserve(layout.vertices.size());
  out.normal_targets.resize(targets.size());out.tangent_targets.resize(targets.size());
  for (size_t key=0; key<targets.size(); ++key) {
    out.normal_targets[key].reserve(layout.vertices.size());
    out.tangent_targets[key].reserve(layout.vertices.size());
  }
  for (size_t i=0; i<layout.vertices.size(); ++i) {
    stop(i);
    const auto vertex=layout.vertices[i],corner=layout.corners[i];
    mesh.positions.push_back(rest.positions[vertex]);
    mesh.normals.push_back(rest.normals[vertex]);
    mesh.uv.push_back(rest.uv[vertex]);
    if (!rest.uv_pins.empty()) mesh.uv_pins.push_back(rest.uv_pins[vertex]);
    out.tangents.push_back(tangents[corner]);
    for (size_t key=0; key<targets.size(); ++key) {
      out.normal_targets[key].push_back(targets[key].normals[corner]);
      out.tangent_targets[key].push_back(targets[key].tangents[corner]);
    }
  }
  out.rest_vertices=std::move(layout.vertices);
  out.surface.deformation=normal_frame_remap_deformation(input.deformation,rest,mesh,out.rest_vertices,cancelled);
  mesh.validate();
  stop(0);
  return out;
}

// Plain native paint owns real geometry and a writable coordinate domain; it
// does not acquire imported/artist normal frames merely to emit that domain.
inline NormalFrameExport native_paint_export(const ObjectSurface &input,SourceMorphSpace space,
    const std::function<bool()> &cancelled={}) {
  auto stop=[&]{if(cancelled&&cancelled())throw std::runtime_error("Native paint coordinate export cancelled");};
  stop();
  const auto binding=input.material_bindings;const auto owner=binding?binding->native_paint_sampling:nullptr;
  const auto attachment=owner?owner->attachment():nullptr;
  const bool typed=retains_mtoon_sampling(binding.get());
  native_paint_export_working_bytes(input.mesh,input.deformation.get(),typed);
  input.mesh.validate();
  if(space!=SourceMorphSpace::Native||!owner||!owner->valid_owner(owner)||!attachment||
      attachment!=input.paint_sampling_attachment||attachment.owner_before(input.paint_sampling_attachment)||input.paint_sampling_attachment.owner_before(attachment)||
      (binding->has_mtoon&&!typed)||binding->normal_frames||binding->normal_preparation||binding->color_preparation||binding->key_derivation||
      input.appearance||input.polygon_colors)
    throw std::invalid_argument("Native paint export requires its own supported geometry, material and coordinate owners");
  const auto baked=input.textures?input.textures->baked_base:nullptr;
  const bool baked_normal=baked&&!baked->maps.normal.rgba.empty();
  if(input.textures&&((input.textures->source_maps&&(!typed||input.textures->source_maps->uses_alternate_uv()))||
      input.textures->normal_projection||input.textures->color_projection||
      (!input.textures->normal.rgba.empty())!=baked_normal||(!typed&&!input.textures->mtoon_normal.rgba.empty())||
      (!input.textures->baked_normal.rgba.empty())!=baked_normal))
    throw std::invalid_argument("Native paint normal/source export still requires its genuine role-frame adapter");
  if(baked){
    if(baked->normal_interpretation!=BakedNormalInterpretation::CanonicalMikk||
        baked->color_interpretation!=BakedColorInterpretation::VertexComponent||
        baked->normal_authority||baked->normal_field)
      throw std::invalid_argument("Native writable Bake export requires the original Mikk field");
    baked->validate(owner->before_paint()->resolution());
  }
  binding->validate();PaintSamplingLimits limits;limits.cancelled=cancelled;owner->validate(limits);owner->validate_mesh(input.mesh,limits);
  const auto corners=attachment->domain()->corner_coordinates(input.mesh,limits);
  if(corners!=input.paint_corner_coordinates)throw std::invalid_argument("Native export paint coordinates differ from their exact current owner");
  NormalFrameLayout base;
  std::vector<Tangent> corner_tangents;
  if(baked_normal){
    const auto raster=native_paint_bake_mesh(input.mesh,*attachment->domain(),cancelled);
    corner_tangents=tangent_corners(raster,cancelled);
    // Mirrored charts can assign distinct tangent signs to one REST vertex.
    base.indices=raster.indices;
    base.corners=raster.indices;
    base.vertices=input.mesh.indices;
  }else{
    base.indices.reserve(input.mesh.indices.size());
    const auto capacity=std::min(input.mesh.positions.size(),input.mesh.indices.size());
    base.vertices.reserve(capacity);base.corners.reserve(capacity);
    std::vector<uint32_t> seen(input.mesh.positions.size(),UINT32_MAX);
    for(size_t c=0;c<input.mesh.indices.size();++c){if((c&1023)==0)stop();auto v=input.mesh.indices[c];auto &slot=seen[v];if(slot==UINT32_MAX){slot=uint32_t(base.vertices.size());base.vertices.push_back(v);base.corners.push_back(uint32_t(c));}base.indices.push_back(slot);}
  }
  auto split=split_frame_corner_coordinates(input.mesh,base,corners,cancelled);NormalFrameExport out;
  out.rest_vertices=std::move(split.frames.vertices);out.paint_coordinates=std::move(split.coordinates);
  out.surface={input.id,input.name,input.transform,input.material,{},input.textures,{},input.groups,{},input.material_bindings,input.source_dormant};
  out.surface.affine_edit=input.affine_edit;out.surface.rig_source=input.rig_source;
  auto &mesh=out.surface.mesh;mesh.positions.reserve(out.rest_vertices.size());mesh.normals.reserve(out.rest_vertices.size());mesh.uv.reserve(out.rest_vertices.size());
  if(!input.mesh.uv_pins.empty())mesh.uv_pins.reserve(out.rest_vertices.size());
  for(size_t v=0;v<out.rest_vertices.size();++v){if((v&1023)==0)stop();const auto from=out.rest_vertices[v];mesh.positions.push_back(input.mesh.positions[from]);mesh.normals.push_back(input.mesh.normals[from]);mesh.uv.push_back(input.mesh.uv.at(from));if(!input.mesh.uv_pins.empty())mesh.uv_pins.push_back(input.mesh.uv_pins[from]);}
  mesh.indices=std::move(split.frames.indices);mesh.uv_seams=input.mesh.uv_seams;mesh.validate();
  if(baked_normal){
    out.tangents.reserve(split.frames.corners.size());
    for(auto c:split.frames.corners)out.tangents.push_back(corner_tangents.at(c));
  }
  // This is only a coordinate split. Carry the actual native skin/pose/IBM
  // through its exact REST vertex map without inventing normal-frame authority.
  out.surface.deformation=normal_frame_remap_deformation(input.deformation,input.mesh,mesh,out.rest_vertices,cancelled);
  if(out.surface.deformation&&out.surface.deformation->morphs){
    const auto count=out.surface.deformation->morphs->targets.size();
    out.normal_targets.resize(count);
    out.tangent_targets.resize(count);
  }
  stop();return out;
}
inline bool normal_frame_attribute_equal(const NormalFrames &a,const NormalFrames &b,bool compare_tangent,
    const std::function<bool()> &cancelled={}) {
  if(a.normals.size()!=b.normals.size() || a.origin_vertex_count!=b.origin_vertex_count || a.origin_vertices!=b.origin_vertices || a.targets.size()!=b.targets.size())return false;
  size_t work=0;auto vector_equal=[&](const std::vector<Vec3> &x,const std::vector<Vec3> &y) {
    if(x.empty() || y.empty()){const auto &present=x.empty()?y:x;for(auto v:present){if((++work&1023)==0 && cancelled && cancelled())throw std::runtime_error("Normal export comparison cancelled");if(v.x!=0 || v.y!=0 || v.z!=0)return false;}return true;}
    if(x.size()!=y.size())return false;
    for(size_t n=0;n<x.size();++n){if((++work&1023)==0 && cancelled && cancelled())throw std::runtime_error("Normal export comparison cancelled");if(x[n].x!=y[n].x || x[n].y!=y[n].y || x[n].z!=y[n].z)return false;}return true;
  };
  if(!vector_equal(a.normals,b.normals))return false;
  if(compare_tangent && a.tangents!=b.tangents)return false;
  for(size_t t=0;t<a.targets.size();++t)if(a.targets[t].id!=b.targets[t].id || !vector_equal(a.targets[t].normals,b.targets[t].normals) || (compare_tangent && !vector_equal(a.targets[t].tangents,b.targets[t].tangents)))return false;
  return true;
}
// Sufficient, deliberately conservative proof that the native raw interpolated
// canonical TBN equals the standard normalized-column TBN for every pose.
// Constant orthogonal per-triangle directions plus one shared rigid joint keep
// the columns orthogonal under inverse-transpose N / linear T transport.
inline PaintSourceTexture normal_frame_canonical_export(const ObjectSurface &input,
    const NormalFrames &selected,bool legacy,const std::function<bool()> &cancelled) {
  const auto &maps=*input.textures;const auto &set=*input.material_bindings->normal_frames;
  auto fail=[](const char *reason) {throw std::invalid_argument(std::string("Canonical normal export: ")+reason+"; retain the native project or explicitly convert to a standard representable target basis");};
  if(!set.canonical || set.canonical->tangents.empty() || !maps.baked_base || maps.baked_normal.rgba.empty() || maps.baked_coverage.rgba.empty())fail("retained canonical frame and raw bake payload are required");
  maps.baked_normal.validate();maps.baked_coverage.validate();
  if(maps.baked_normal.width!=maps.baked_coverage.width || maps.baked_normal.height!=maps.baked_coverage.height)fail("normal and coverage grids differ");
  if(!normal_frame_attribute_equal(selected,*set.canonical,true,cancelled))fail("selected and canonical complete direction channels differ");
  bool opaque=true;for(size_t p=0;p<maps.baked_coverage.rgba.size();p+=4){if((p&4095)==0 && cancelled && cancelled())throw std::runtime_error("Canonical normal export cancelled");opaque&=maps.baked_coverage.rgba[p]==255;}
  if(!opaque) {
    // Prove every bilinear footprint touched by the continuous triangle UV
    // domain. Merely checking covered texel centers misses filtered edges.
    // A texel has nonzero bilinear weight inside its center +/- one texel;
    // conservative closed rectangle/triangle SAT also checks boundary zeros.
    if(input.mesh.uv.size()!=input.mesh.positions.size())fail("canonical sampling UVs are unavailable");
    size_t work=0;const double width=maps.baked_coverage.width,height=maps.baked_coverage.height;
    for(size_t c=0;c<input.mesh.indices.size();c+=3) {
      std::array<std::array<double,2>,3> triangle;
      for(size_t k=0;k<3;++k){const auto uv=input.mesh.uv.at(input.mesh.indices[c+k]);if(uv[0]<0 || uv[0]>1 || uv[1]<0 || uv[1]>1)fail("full-coverage proof currently requires unit-atlas UVs");triangle[k]={uv[0]*width,uv[1]*height};}
      double lowx=triangle[0][0],highx=lowx,lowy=triangle[0][1],highy=lowy;for(auto p:triangle){lowx=std::min(lowx,p[0]);highx=std::max(highx,p[0]);lowy=std::min(lowy,p[1]);highy=std::max(highy,p[1]);}
      const int x0=std::max(0,int(std::ceil(lowx-1.5))),x1=std::min(int(width)-1,int(std::floor(highx+.5)));
      const int y0=std::max(0,int(std::ceil(lowy-1.5))),y1=std::min(int(height)-1,int(std::floor(highy+.5)));
      for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x) {
        if(++work>64*1024*1024)throw std::length_error("Canonical coverage proof exceeds its bounded sampling work quota");
        if((work&1023)==0 && cancelled && cancelled())throw std::runtime_error("Canonical coverage proof cancelled");
        if(maps.baked_coverage.rgba[(size_t(y)*size_t(width)+x)*4]==255)continue;
        const double left=std::max(0.,x-.5),right=std::min(width,x+1.5),bottom=std::max(0.,y-.5),top=std::min(height,y+1.5);
        bool overlap=!(highx<left || lowx>right || highy<bottom || lowy>top);
        for(size_t k=0;k<3 && overlap;++k){const auto a=triangle[k],b=triangle[(k+1)%3];const double ax=a[1]-b[1],ay=b[0]-a[0];double lo=ax*triangle[0][0]+ay*triangle[0][1],hi=lo;for(auto p:triangle){const double d=ax*p[0]+ay*p[1];lo=std::min(lo,d);hi=std::max(hi,d);}const double r0=ax*(ax>=0?left:right)+ay*(ay>=0?bottom:top),r1=ax*(ax>=0?right:left)+ay*(ay>=0?top:bottom);const double tolerance=1e-10*std::max({1.,std::abs(lo),std::abs(hi),std::abs(r0),std::abs(r1)});if(hi<r0-tolerance || lo>r1+tolerance)overlap=false;}
        if(overlap)fail("coverage is not fully opaque throughout a triangle's bilinear footprint");
      }
    }
  }
  auto zero=[](const auto &values){for(auto v:values)if(v.x!=0 || v.y!=0 || v.z!=0)return false;return true;};
  for(const auto &target:selected.targets)if(!zero(target.normals) || !zero(target.tangents))fail("direction targets are not constant");
  for(size_t c=0;c<input.mesh.indices.size();c+=3) {
    if((c&1023)==0 && cancelled && cancelled())throw std::runtime_error("Canonical normal export cancelled");
    const auto n=selected.normals[c];const auto t=selected.tangents[c];
    if(std::abs(dot(n,Vec3{t[0],t[1],t[2]}))>1e-6f)fail("base normal and tangent are not orthogonal");
    for(size_t k=1;k<3;++k){const auto v=selected.normals[c+k];if(v.x!=n.x || v.y!=n.y || v.z!=n.z || selected.tangents[c+k]!=t)fail("direction columns vary within a triangle");}
    if(input.deformation && input.deformation->skin) {
      std::optional<uint32_t> joint;
      for(size_t k=0;k<3;++k){const auto &w=input.deformation->skin->vertices.at(input.mesh.indices[c+k]);if(w.size()!=1 || w[0].weight!=1)fail("a vertex does not have one rigid joint");if(joint && *joint!=w[0].joint)fail("triangle vertices use different rigid joints");joint=w[0].joint;}
    }
  }
  if(legacy) {
    const auto &m=input.material_bindings->material;
    if(m.textures[0].offset!=std::array<float,2>{} || m.textures[0].scale!=std::array<float,2>{1,1} || m.parameters.scroll!=std::array<float,2>{} || m.parameters.rotation_speed!=0)fail("legacy shared sampling ST or animation is not identity");
  }
  PaintSourceTexture view;view.image=std::shared_ptr<const Image>(input.textures,&maps.baked_normal);
  view.wrap_s=view.wrap_t=33071;view.min_filter=view.mag_filter=9729;
  return view;
}
inline NormalFrameExport normal_frame_export_impl(const ObjectSurface &input,SourceMorphSpace space,
    const std::function<bool()> &cancelled,bool retain_pbr_sampling,const Vrm1NormalFrameExportProof *normal_proof) {
  if(!input.material_bindings || !input.material_bindings->normal_frames)throw std::invalid_argument("Missing original frame export payload");
  const auto &binding=*input.material_bindings;binding.validate();const auto &set=*binding.normal_frames;
  if(binding.native_paint_frames&&(!input.paint_sampling_attachment||input.paint_corner_coordinates.empty()))
    throw std::invalid_argument("Native key export requires its complete independent paint stream");
  const auto normal_domain=retained_normal_coordinates(&binding,input.textures.get());
  const bool retained=bool(normal_domain);
  if(retained&&(!retain_pbr_sampling||space!=SourceMorphSpace::Native))throw std::invalid_argument("Retained normal domains require an explicitly compiled format-specific sampling export; original source retained");
  if(retained){
    prepared_normal_state(&binding,input.textures.get(),true);
    if(binding.canonical_uv)binding.canonical_uv->validate_current(input.mesh,cancelled);
    else binding.normal_preparation->sampling_domain->validate_current(input.mesh,input.appearance.get(),cancelled);
  }
  const bool prepared=prepared_normal_state(&binding,input.textures.get(),false);
  const bool legacy=space==SourceMorphSpace::Original;const auto selected=legacy?set.mtoon:set.pbr;auto tangent_source=selected;
  if(!selected)throw std::invalid_argument("Selected export material has no retained normal frame");
  const bool native_attributes=input.textures&&input.textures->baked_base&&
      input.textures->baked_base->normal_interpretation==BakedNormalInterpretation::NativeAttributes;
  if(native_attributes&&(legacy||!binding.native_paint_frames||!binding.native_paint_sampling||
      binding.has_mtoon||selected->tangents.empty()||input.textures->normal.rgba.empty()))
    throw std::invalid_argument("Authored native normal export requires its actual retained tangent and paint owners");
  const bool pbr_normal=prepared||(input.textures && input.textures->source_maps && input.textures->source_maps->normal.image && input.textures->source_maps->normal_scale!=0);
  if(!prepared && pbr_normal && input.textures->source_maps->normal.uv_transform!=std::array<float,6>{1,0,0,1,0,0} && !(normal_proof&&normal_proof->matches(input)))throw std::invalid_argument("Normal texture transform needs a proven PBR consumer frame convention before export");
  const bool mtoon_normal=binding.has_mtoon && binding.material.parameters.normal_enabled && binding.material.parameters.normal_scale!=0 && binding.material.textures[size_t(MToonSlot::Normal)].index>=0;
  if(legacy && (!binding.has_mtoon || binding.material.version()!=MToonVersion::V0))throw std::invalid_argument("Original frame VRM0 export requires an explicit legacy MToon0 material");
  if((legacy?mtoon_normal:pbr_normal) && selected->tangents.empty())throw std::invalid_argument("Normal mapped export has no retained authoritative tangents");
  PaintSourceTexture canonical_normal;
  if(!prepared && !native_attributes && input.textures &&
      (!input.textures->baked_normal.rgba.empty() || !input.textures->normal.rgba.empty()))
    canonical_normal=normal_frame_canonical_export(input,*selected,legacy,cancelled);
  Quat to_native{};if(legacy){if(!input.appearance || !input.appearance->source_basis_quaternion)throw std::invalid_argument("Original frame export has no coordinate basis authority");to_native=input.appearance->source_basis_quaternion->unit();}
  if(!legacy)normal_frame_current_authority(binding,input.mesh,input.deformation.get(),cancelled);
  else {
    // VRM already converted the mesh and current POSITION targets to source
    // axes. Check against retained native authority through its explicit basis.
    const auto &origin=frame_position_basis(binding);const size_t active=input.deformation && input.deformation->morphs?input.deformation->morphs->targets.size():0;
    if(input.mesh.indices.size()!=origin.indices.size() || set.current_targets.size()!=active)throw std::invalid_argument("Original frame export target/corner identity differs");
    for(size_t c=0;c<input.mesh.indices.size();++c){if((c&1023)==0 && cancelled && cancelled())throw std::runtime_error("Normal frame export cancelled");auto a=input.mesh.indices[c],b=origin.indices[c];if(length(to_native.rotate(input.mesh.positions.at(a))-origin.positions.at(b))>1e-5f)throw std::invalid_argument("Export rest positions differ from retained frame authority");for(size_t slot=0;slot<active;++slot){auto id=set.current_targets[slot];auto t=std::find_if(set.targets.begin(),set.targets.end(),[&](const auto &t){return t.id==id;});const auto &delta=t->positions.empty()?binding.uv_origin->deformation->morphs->targets.at(*t->origin_slot).delta:t->positions;if(length(to_native.rotate(input.deformation->morphs->targets[slot].delta.at(a))-delta.at(b))>1e-5f)throw std::invalid_argument("Export morph positions differ from retained frame authority");}}
    if(set.pbr) {
      const bool pbr_t=pbr_normal || (!set.pbr->generated_tangents && !set.pbr->tangents.empty());
      const bool mtoon_t=mtoon_normal || (!selected->generated_tangents && !selected->tangents.empty());
      if(pbr_normal && set.pbr->tangents.empty())throw std::invalid_argument("PBR fallback normal map has no retained tangent authority");
      if(!normal_frame_attribute_equal(*selected,*set.pbr,pbr_t&&mtoon_t,cancelled))throw std::invalid_argument("PBR fallback and MToon require different retained normal attributes; one glTF primitive cannot silently replace either frame");
      if(pbr_t && !mtoon_t)tangent_source=set.pbr;
    }
  }
  auto layout=normal_frame_layout(input.mesh,set,cancelled);NormalFrameExport out;
  if(input.paint_sampling_attachment||!input.paint_corner_coordinates.empty()) {
    const auto node=binding.color_preparation?binding.color_preparation->paint_sampling:nullptr;
    const auto native=binding.native_paint_frames;
    const auto sampling=native?binding.native_paint_sampling:nullptr;
    const auto canonical=binding.canonical_paint_sampling;
    const auto expected=sampling?sampling->attachment():canonical?canonical->attachment():node?node->geometry_attachment():nullptr;
    if(legacy||binding.has_mtoon||(!native&&!canonical&&!retained)||!expected||expected!=input.paint_sampling_attachment||
        expected.owner_before(input.paint_sampling_attachment)||input.paint_sampling_attachment.owner_before(expected))
      throw std::invalid_argument("Paint sampling export requires its own supported native colour/normal attachment");
    PaintSamplingLimits limits;limits.cancelled=cancelled;
    if(native){
      // The normal source was captured from the CURRENT geometry at key
      // creation. Its older writable paint source is an independent domain;
      // never reinterpret either origin as the other one's UV coordinates.
      if(canonical||node||retained||!retain_pbr_sampling||input.appearance||input.polygon_colors||
          !sampling->valid_owner(sampling))
        throw std::invalid_argument("Native key export requires its exact independent frame and paint owners");
      native->validate_binding(binding,true,cancelled);
      sampling->validate(limits);sampling->validate_mesh(input.mesh,limits);
    }else if(canonical){
      canonical->validate_binding(binding,true);
      canonical->normal_uv()->validate_current(input.mesh,cancelled);
    }else node->validate_current(input.mesh,cancelled);
    auto corners=expected->domain()->corner_coordinates(input.mesh,limits);
    if(corners!=input.paint_corner_coordinates)throw std::invalid_argument("Paint export corner stream differs from its own REST/domain proof");
    auto split=split_frame_corner_coordinates(input.mesh,layout,corners,cancelled);
    layout=std::move(split.frames);out.paint_coordinates=std::move(split.coordinates);
  }
  out.canonical_normal=std::move(canonical_normal);out.rest_vertices=layout.vertices;out.input_polygon_colors=input.polygon_colors;
  if(prepared){out.prepared_normal.image=std::shared_ptr<const Image>(input.textures,legacy?&input.textures->mtoon_normal:&input.textures->normal);out.prepared_normal.wrap_s=out.prepared_normal.wrap_t=33071;out.prepared_normal.min_filter=out.prepared_normal.mag_filter=9729;}
  if(retained&&input.textures->normal_projection){
    const auto &projection=*input.textures->normal_projection;
    out.prepared_normal.image=input.textures->baked_base&&!input.textures->baked_base->maps.normal.rgba.empty()
      ?projection.sampling_domain->resolved_pbr:projection.pbr;
  }
  out.surface={input.id,input.name,input.transform,input.material,{},input.textures,input.deformation,input.groups,input.appearance,input.material_bindings,input.source_dormant};out.surface.affine_edit=input.affine_edit;out.surface.rig_source=input.rig_source;auto &mesh=out.surface.mesh;
  Quat from_native=legacy?to_native.inverse():Quat{};
  std::vector<size_t> targets;for(auto id:set.current_targets){auto t=std::find_if(selected->targets.begin(),selected->targets.end(),[&](const auto &t){return t.id==id;});if(t==selected->targets.end())throw std::invalid_argument("Export target normal identity is missing");targets.push_back(size_t(t-selected->targets.begin()));}
  if(binding.native_paint_frames){
    size_t directions=0;
    for(auto slot:targets){directions+=!selected->targets.at(slot).normals.empty();directions+=!tangent_source->targets.at(slot).tangents.empty();}
    if(directions&&layout.vertices.size()>8'000'000/directions)
      throw std::length_error("Native paint key export exceeds expanded shading resource policy before allocation");
  }
  out.normal_targets.resize(targets.size());out.tangent_targets.resize(targets.size());
  for(size_t v=0;v<layout.vertices.size();++v) {
    if((v&1023)==0 && cancelled && cancelled())throw std::runtime_error("Normal frame export cancelled");
    auto vertex=layout.vertices[v],corner=layout.corners[v];
    if(retained)out.normal_coordinates.push_back(normal_domain->coordinates.at(vertex));
    mesh.positions.push_back(input.mesh.positions.at(vertex));mesh.normals.push_back(from_native.rotate(selected->normals.at(corner)));
    if(!input.mesh.uv.empty())mesh.uv.push_back(input.mesh.uv.at(vertex));
    if(!input.mesh.uv_pins.empty())mesh.uv_pins.push_back(input.mesh.uv_pins.at(vertex));
    if(!tangent_source->tangents.empty()){auto t=tangent_source->tangents[corner];auto T=from_native.rotate({t[0],t[1],t[2]});out.tangents.push_back({T.x,T.y,T.z,t[3]});}
    for(size_t slot=0;slot<targets.size();++slot){const auto &target=selected->targets[targets[slot]];if(!target.normals.empty())out.normal_targets[slot].push_back(from_native.rotate(target.normals[corner]));const auto &tangent_target=tangent_source->targets[targets[slot]];if(!tangent_target.tangents.empty())out.tangent_targets[slot].push_back(from_native.rotate(tangent_target.tangents[corner]));}
  }
  mesh.indices=layout.indices;mesh.uv_seams=input.mesh.uv_seams;mesh.validate();
  out.surface.deformation=normal_frame_remap_deformation(input.deformation,input.mesh,mesh,layout.vertices,cancelled);
  if(input.appearance) {
    if(!input.appearance->asset || input.appearance->source_vertices.size()!=input.mesh.positions.size())throw std::invalid_argument("Frame export source attribute mapping is incomplete");
    if(binding.uv_origin->appearance && (binding.uv_origin->appearance->asset!=input.appearance->asset || binding.uv_origin->appearance->source_mesh!=input.appearance->source_mesh || binding.uv_origin->appearance->source_primitive!=input.appearance->source_primitive))throw std::invalid_argument("Current primitive identity differs from retained normal source authority");
    auto appearance=std::make_shared<CreatorAppearance>(*input.appearance);appearance->source_vertices.clear();
    for(size_t v=0;v<layout.vertices.size();++v){auto corner=layout.corners[v];uint32_t id;
      if(!selected->source_vertices.empty())id=selected->source_vertices.at(corner);
      else if(binding.uv_origin->appearance){
        auto original=selected->origin_vertices.at(corner);
        // These are derived native POSITION vertices, not raw asset indices.
        // Compose the authenticated original-native map before the owning
        // appearance maps that separate domain into the actual source asset.
        if(set.position_domain)original=set.position_domain->source_frame_vertices().at(original);
        id=binding.uv_origin->appearance->source_vertices.at(original);
      }
      else id=input.appearance->source_vertices.at(layout.vertices[v]);
      appearance->source_vertices.push_back(id);}

    for(const auto &p:appearance->asset->primitives)if(p.source_mesh==appearance->source_mesh && p.source_primitive==appearance->source_primitive){if(out.source)throw std::invalid_argument("Frame export source primitive is ambiguous");out.source=&p;}
    if(!out.source)throw std::invalid_argument("Frame export source primitive is unavailable");
    out.surface.appearance=std::move(appearance);
  }
  return out;
}
inline NormalFrameExport normal_frame_export(const ObjectSurface &input,SourceMorphSpace space,
 const std::function<bool()> &cancelled={},bool retain_pbr_sampling=false){
 return normal_frame_export_impl(input,space,cancelled,retain_pbr_sampling,nullptr);
}
} // namespace dome::detail
