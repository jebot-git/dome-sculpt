// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "import-texture-transform.hpp"
#include "normal-frame-export.hpp"
#include "vrm1-authoring.hpp"
namespace dome::detail {
inline NormalFrameExport normal_frame_export_vrm1(const ObjectSurface &surface,
 const std::function<bool()> &cancelled) {
 const auto maps=surface.textures?surface.textures->source_maps:nullptr;
 const auto &binding=surface.material_bindings;
 if(!maps||!maps->normal.image||maps->normal_scale==0||
    maps->normal.uv_transform==std::array<float,6>{1,0,0,1,0,0}||
    !binding||!binding->has_mtoon||binding->material.version()!=MToonVersion::V1)
  return normal_frame_export(surface,SourceMorphSpace::Native,cancelled,true);

 const auto fail=vrm1_normal_frame_error;
 if(!surface.appearance||!surface.textures->source_only||surface.textures->overlay||
    binding->sampling_reparameterized||!binding->material.parameters.normal_enabled)
  fail("current output is missing the original normal sampling surface");
 const auto &appearance=*surface.appearance;
 const auto &primitive=require_vrm1_original_normal_frame(*binding,appearance,surface.mesh,
     surface.deformation.get(),cancelled);
 const auto &slot=binding->material.textures[size_t(MToonSlot::Normal)];
 const ImportedTextureTransform transform{true,slot.offset,slot.scale,slot.rotation,slot.transform_texcoord};
 const auto coordinate=imported_texture_coordinate(int(slot.texcoord),transform);
 if(!vrm1_shared_normal_sampler(*binding,*maps)||maps->normal.texcoord!=coordinate||
    maps->normal.uv_transform!=imported_texture_matrix(transform))
  fail("typed and core normal sampling differ");

 const auto &asset=*appearance.asset;
 const auto &material=asset.materials.at(primitive.material);
 if(material.normal_texture!=slot.index||slot.index<0||!appearance.decoded_images)
  fail("normal map has no original texture identity");
 const auto &sampler=asset.textures.at(size_t(slot.index));
 if(maps->normal.image!=appearance.decoded_images->at(size_t(sampler.image))||
    maps->normal.wrap_s!=sampler.wrap_s||maps->normal.wrap_t!=sampler.wrap_t||
    maps->normal.min_filter!=sampler.min_filter||maps->normal.mag_filter!=sampler.mag_filter)
  fail("normal map differs from its original image or sampler");

 const auto *source_uv=imported_uv_set(primitive,coordinate);
 const auto *current_uv=coordinate==0?&surface.mesh.uv:coordinate==1?maps->uv1.get():
     maps->extra_uv_sets.contains(unsigned(coordinate))?maps->extra_uv_sets.at(unsigned(coordinate)).get():nullptr;
 if(!source_uv||source_uv->size()!=primitive.mesh.positions.size()||!current_uv||
    current_uv->size()!=surface.mesh.positions.size()||appearance.source_vertices.size()!=current_uv->size())
  fail("normal texture is missing its authored coordinate stream");
 for(size_t vertex=0;vertex<current_uv->size();++vertex) {
  if((vertex&1023)==0&&cancelled&&cancelled())throw std::runtime_error("VRM1 normal coordinate replay cancelled");
  if(current_uv->at(vertex)!=source_uv->at(appearance.source_vertices[vertex]))
   fail("normal-map coordinates differ from the original stream");
 }

 const auto &frames=*binding->normal_frames;
 const auto &pbr=*frames.pbr;
 const auto &corners=primitive.mesh.indices;
 if(corners.size()!=surface.mesh.indices.size()||corners!=pbr.source_vertices||
    pbr.targets.size()!=primitive.morph_targets.size())
  fail("original normal corner or morph identity differs");
 const auto same=[](Vec3 a,Vec3 b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
 for(size_t corner=0;corner<corners.size();++corner) {
  if((corner&1023)==0&&cancelled&&cancelled())throw std::runtime_error("VRM1 authored normal replay cancelled");
  const auto vertex=corners[corner];
  if(appearance.source_vertices.at(surface.mesh.indices[corner])!=vertex||
     pbr.tangents.at(corner)!=primitive.tangents.at(vertex)||
     !same(pbr.normals.at(corner),primitive.mesh.normals.at(vertex)))
   fail("normal or tangent differs from the original attribute");
 }
 for(size_t target=0;target<pbr.targets.size();++target) {
  const auto &current=pbr.targets[target];
  const auto &original=primitive.morph_targets[target];
  if(current.id!=target+1||current.normals.empty()!=original.normals.empty()||
     current.tangents.empty()!=original.tangents.empty())
   fail("normal morph differs from the original target");
  if(current.normals.empty()&&current.tangents.empty())continue;
  for(size_t corner=0;corner<corners.size();++corner) {
   if((corner&1023)==0&&cancelled&&cancelled())throw std::runtime_error("VRM1 authored normal morph replay cancelled");
   if((!current.normals.empty()&&!same(current.normals.at(corner),original.normals.at(corners[corner])))||
      (!current.tangents.empty()&&!same(current.tangents.at(corner),original.tangents.at(corners[corner]))))
    fail("normal or tangent morph differs from the original attribute");
  }
 }
 Vrm1NormalFrameExportProof proof(surface);
 return normal_frame_export_impl(surface,SourceMorphSpace::Native,cancelled,true,&proof);
}

inline NormalFrameExport normal_frame_export_vrm1(const Vrm1AuthoringCompilation &owner,
 const ObjectSurface &surface,const std::function<bool()> &cancelled) {
 if(!owner.owns(surface))throw std::invalid_argument("VRM1 normal export requires its actual sealed compiled surface");
 if(!owner.compiled(surface))return normal_frame_export_vrm1(surface,cancelled);
 if(owner.prepared_bake(surface)||!surface.material_bindings||!surface.material_bindings->roles[size_t(MToonSlot::Normal)].image)
  return normal_frame_export(surface,SourceMorphSpace::Native,cancelled,true);
 const auto &source=owner.capture().scene().object(surface.id);
 require_vrm1_authored_normal_frame(source,cancelled);
 if(surface.material_bindings!=source.material_bindings||surface.deformation!=source.deformation||surface.appearance!=source.appearance||
    !surface.textures||!surface.textures->source_only||surface.textures->overlay||!surface.textures->source_maps||
    surface.textures->source_maps->normal.image!=source.material_bindings->roles[size_t(MToonSlot::Normal)].image)
  throw std::invalid_argument("VRM1 normal export lost its original object/attribute/sampling owner");
 Vrm1NormalFrameExportProof proof(surface);
 return normal_frame_export_impl(surface,SourceMorphSpace::Native,cancelled,true,&proof);
}
} // namespace dome::detail
