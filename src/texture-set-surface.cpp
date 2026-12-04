// SPDX-License-Identifier: GPL-3.0-or-later
#include "texture-set-surface.hpp"
#include "texture-set-bake.hpp"
#include "source-bake-normal.hpp"
#include "polygon-color-target.hpp"
#include "native-paint-sampling.hpp"
#include "cut-color.hpp"
#include "texture-set-paint-access.hpp"
#include "texture-set-field-source.hpp"
#include "polygon-surface-preview.hpp"
#include "dome/material-bindings.hpp"
#include "dome/polygon-scene.hpp"
#include <algorithm>
#include <bit>
namespace dome::detail {
namespace {
void stop(const TextureSetLimits&l){if(l.cancelled&&l.cancelled())throw std::runtime_error("Texture-set surface preparation cancelled");}
void charge(size_t&total,size_t n,size_t unit,const TextureSetLimits&l){if(total>l.maximum_bytes||(unit&&n>(l.maximum_bytes-total)/unit))throw std::length_error("Texture-set surface staging exceeds its byte budget");total+=n*unit;}
void work(size_t&total,size_t n,const TextureSetLimits&l){if(n>l.maximum_work-total)throw std::length_error("Texture-set surface exceeds its work budget");total+=n;}
void bounded_product(size_t&total,size_t n,size_t unit,const TextureSetLimits&l){if(unit&&n>(l.maximum_work-total)/unit)throw std::length_error("Texture-set topology replay exceeds its work budget");total+=n*unit;}
bool ordinary(const PaintedMesh *paint, const CreatorAppearance *appearance,
           const SourceMaterialBindings *binding) noexcept {
 return paint && !appearance && !binding &&
        !paint->color_projection() && !paint->normal_projection() &&
        !paint->paint_sampling_domain() && !paint->source_sampling_prepared() &&
        (!paint->baked() || (!paint->baked()->normal_field && !paint->baked()->normal_authority));
}
bool plain(const PaintedMesh *paint, const CreatorAppearance *appearance,
           const SourceMaterialBindings *binding) noexcept {
 return ordinary(paint,appearance,binding)&&!paint->source_maps();
}
bool mapped_pbr(const auto &field) noexcept {
 return field.painted&&!field.appearance&&!field.material_bindings&&!field.material.toon&&
     native_texture_set_pbr_maps(*field.painted);
}
bool bits(float a,float b){return std::bit_cast<uint32_t>(a)==std::bit_cast<uint32_t>(b);}
bool bits(Vec3 a,Vec3 b){return bits(a.x,b.x)&&bits(a.y,b.y)&&bits(a.z,b.z);}
}
bool native_texture_set_pbr_maps(const PaintedMesh &paint) noexcept {
 const auto &maps=paint.source_maps();
 return maps&&!maps->empty()&&!maps->uses_alternate_uv()&&
     ordinary(&paint,nullptr,nullptr)&&paint.surface_diagnostics().policy==PaintUvPolicy::Strict;
}
bool texture_set_layer_editable(const TextureSetView &field) noexcept {
 const auto *paint=field.painted.get();
 const auto *appearance=field.appearance.get();
 const auto *binding=field.material_bindings.get();
 return paint&&!field.source&&
     (plain(paint,appearance,binding)||native_texture_set_mtoon(paint,appearance,binding)||
      mapped_pbr(field));
}
size_t texture_set_composite_pixels(const PaintedMesh &paint) noexcept {
 uint32_t width=paint.resolution(),height=width;
 if(native_texture_set_pbr_maps(paint)){
  const auto &maps=*paint.source_maps();
  for(const auto *role:{&maps.color,&maps.metal_rough,&maps.occlusion,&maps.emission})
   if(role->image){width=std::max(width,role->image->width);height=std::max(height,role->image->height);}
 }
 return size_t(width)*height;
}
bool texture_set_plain_fields(const SculptObject&o)noexcept{
 if (!o.mesh_active || !plain(o.painted.get(), o.appearance.get(), o.material_bindings.get()))
   return false;
 if (o.texture_sets)
   for (const auto &field : o.texture_sets->additional())
     if (!plain(field.painted.get(), field.appearance.get(), field.material_bindings.get()))
       return false;
 return true;
}
bool native_texture_set_mtoon(const PaintedMesh *paint,const CreatorAppearance *appearance,
                               const SourceMaterialBindings *binding) noexcept {
 if(!paint||appearance||!binding||!binding->has_mtoon||binding->uv_origin||
    binding->normal_frame!=SourceMaterialNormalFrame::UvDerivative||binding->normal_frames||
    binding->color_preparation||binding->normal_preparation||binding->key_derivation||
    binding->canonical_attributes||binding->canonical_uv||binding->native_paint_sampling||
    binding->native_paint_frames||binding->canonical_paint_sampling||binding->polygon_surface_transfer||
    paint->color_projection()||paint->normal_projection()||paint->paint_sampling_domain()||
    paint->source_sampling_prepared()||
    (paint->source_maps()&&paint->source_maps()->uses_alternate_uv())||
    (paint->baked()&&(paint->baked()->normal_field||paint->baked()->normal_authority||
                      paint->baked()->normal_interpretation!=BakedNormalInterpretation::CanonicalMikk)))
  return false;
 for(size_t role=0;role<binding->material.textures.size();++role){
  const auto &texture=binding->material.textures[role];
  if(texture.index<0||role==size_t(MToonSlot::Matcap))continue;
  if((texture.transform_texcoord>=0?texture.transform_texcoord:int(texture.texcoord))!=0)
   return false;
 }
 return true;
}
std::span<const std::array<float,2>> texture_set_mtoon_coordinates(const SculptObject &object) noexcept{
 if(!object.texture_sets)return {};
 return texture_set_mtoon_coordinates(*object.texture_sets,object.material_bindings.get());
}
std::span<const std::array<float,2>> texture_set_mtoon_coordinates(
    const TextureSetCollection &sets,const SourceMaterialBindings *primary) noexcept{
 const auto &topology=*sets.topology();
 if(!topology.mtoon_uv().empty())return topology.mtoon_uv();
 const auto animated=[](const SourceMaterialBindings *binding){
  return binding&&binding->has_mtoon&&(binding->material.parameters.scroll!=std::array<float,2>{}||
                                       binding->material.parameters.rotation_speed!=0);
 };
 if(animated(primary)||std::ranges::any_of(sets.additional(),[&](const auto &field){
       return animated(field.material_bindings.get());
     }))return topology.geometry()->uv;
 return {};
}
bool projected_polygon_mtoon(const SculptObject &object) noexcept {
 const auto &polygon=object.polygon;
 const auto &paint=object.painted;
 return object.mesh_active&&!object.texture_sets&&!object.deformation&&polygon&&polygon->active&&
     !polygon->colors&&polygon->origin&&polygon->origin->material_bindings&&
     polygon->origin->material_bindings->has_mtoon&&paint&&
     paint->surface_diagnostics().policy==PaintUvPolicy::Strict&&
     native_texture_set_mtoon(paint.get(),object.appearance.get(),object.material_bindings.get());
}
namespace {
bool editable_fields(const SculptObject &object, bool allow_mapped) noexcept {
 if(!object.mesh_active||!object.painted)return false;
 const auto eligible=[&](const auto &field){
  return plain(field.painted.get(),field.appearance.get(),field.material_bindings.get())||
      native_texture_set_mtoon(field.painted.get(),field.appearance.get(),field.material_bindings.get())||
      (allow_mapped&&object.texture_sets&&mapped_pbr(field));
 };
 return eligible(object)&&(!object.texture_sets||
     std::all_of(object.texture_sets->additional().begin(),object.texture_sets->additional().end(),eligible));
}
}
bool texture_set_editable_fields(const SculptObject &object) noexcept {
 return editable_fields(object,false);
}
bool texture_set_membership_editable(const SculptObject &object) noexcept {
 if(object.polygon&&!object.texture_sets)
  return object.polygon->active&&texture_set_plain_fields(object)&&!object.material.toon&&
      TextureSetPaintAccess::remesh_native_grid(*object.painted);
 return editable_fields(object,true);
}
bool texture_set_shape_editable(const SculptObject &object) noexcept {
 if(!object.texture_sets||!object.mesh_active||!object.painted||
    (object.polygon&&object.polygon->colors))return false;
 const auto eligible=[](const PaintedMesh *paint,const CreatorAppearance *appearance,
     const SourceMaterialBindings *binding,const TextureSetFieldSource *source){
  if(source)return bool(source->source_preview());
  return plain(paint,appearance,binding)||native_texture_set_mtoon(paint,appearance,binding)||
      (paint&&!appearance&&!binding&&native_texture_set_pbr_maps(*paint));
 };
 return eligible(object.painted.get(),object.appearance.get(),object.material_bindings.get(),
                 object.texture_sets->primary_source().get())&&
     std::ranges::all_of(object.texture_sets->additional(),[&](const auto &field){
      return eligible(field.painted.get(),field.appearance.get(),field.material_bindings.get(),field.source.get());
     });
}
bool bake_target_supported(const SculptObject &object) {
 if (!object.texture_sets) {
   const auto binding=object.material_bindings;
   if(binding&&binding->native_paint_sampling){
     const auto &owner=binding->native_paint_sampling;
     return object.mesh_active&&object.painted&&!object.polygon&&!object.appearance&&
         (!binding->normal_frames||binding->native_paint_frames)&&owner->valid_owner(owner)&&owner->matches_current(*object.painted);
   }
   return corner_bake_target_supported(object);
 }
 const auto field=active_texture_set(object);
 if((object.polygon&&object.polygon->colors)||!field.domain||field.domain->triangles().empty())
  return false;
 if(field.source)return bool(field.source->source_preview());
 return texture_set_layer_editable(field);
}

bool bake_source_supported(const SculptObject &object, bool affine) {
 if(!object.texture_sets){
  if(has_native_paired_bake(object)||retains_mtoon_sampling(object.material_bindings.get()))
    return native_paired_bake_source_supported(object);
  if(object.mesh_active&&native_intrinsic_mtoon_bake_supported(object.painted.get(),object.appearance.get(),
                                                               object.material_bindings.get()))return true;
  if(writable_bake_source_supported(object))return true;
  if(!cut_color_supported(object))return false;
  if(!affine)return true;
  // Color-decorated polygon topology has an independent corner adapter.
  if(object.polygon&&object.polygon->active&&object.polygon->colors)return false;
  if(object.mesh_active)return affine_source_normal_supported(object)||
    plain(object.painted.get(),object.appearance.get(),object.material_bindings.get());
  return !object.appearance&&!object.material_bindings;
 }
 if(!object.mesh_active||!object.painted)return false;
 const auto eligible=[](const auto &field){
  if(field.domain->triangles().empty())return true;
  if(field.source)return field.source->source_preview()&&
      field.material_bindings&&!field.material_bindings->has_mtoon;
  if(has_native_paired_bake(field.painted.get()))
   return native_paired_bake_material_supported(field.painted.get(),field.appearance.get(),field.material_bindings.get());
  if(native_intrinsic_mtoon_bake_supported(field.painted.get(),field.appearance.get(),field.material_bindings.get()))return true;
  return plain(field.painted.get(),field.appearance.get(),field.material_bindings.get())||mapped_pbr(field);
 };
 return eligible(texture_set_view(object,0))&&
    std::all_of(object.texture_sets->additional().begin(),object.texture_sets->additional().end(),eligible);
}
std::shared_ptr<const TextureSetSurfacePlan> prepare_texture_set_surface(const SculptObject&o,const TextureSetLimits&limits){
 limits.validate();stop(limits);
 if(!o.id||!o.mesh_active||!o.painted||!o.texture_sets||o.painted->in_stroke())throw std::invalid_argument("Texture-set surface needs its actual finished current collection");
 const auto colors=o.polygon&&o.polygon->active?o.polygon->colors:nullptr;
 const auto&m=o.painted->mesh();const auto corners=m.indices.size(),faces=corners/3;
 if(corners>limits.maximum_corners||faces>limits.maximum_triangles)throw std::length_error("Texture-set surface geometry exceeds its declared bounds");
 const auto validate_field=[&](const TextureSetView&field){
  if(!field.painted)throw std::invalid_argument("Texture-set surface field has no actual paint owner");
  if(field.source){
   field.source->authenticate_owner(field.source);
   field.source->validate_field(field,limits);
   if(!field.source->source_preview())throw std::invalid_argument("Retained texture-set field has no genuine before-role packet");
  }
  else if(!texture_set_layer_editable(field))
    throw std::invalid_argument("Texture-set complex frames need their complete corner-attribute surface adapter");
 };
 validate_field(texture_set_view(o,0));for(const auto&field:o.texture_sets->additional())validate_field(texture_set_view(o,field.id));
 size_t forecast=0;
 if(o.polygon&&o.polygon->active)for(const auto&face:o.polygon->topology.faces()){
  stop(limits);bounded_product(forecast,face.corners.size(),8*face.corners.size()+32,limits);
 }
 // Charge tree comparisons conservatively before the existing exact ID replay.
 // No topology/skin/normal field is replaced by this arithmetic forecast.
 bounded_product(forecast,faces,4*std::bit_width(faces)+16,limits);
 bounded_product(forecast,corners,2*std::bit_width(corners)+8,limits);
 bounded_product(forecast,m.positions.size(),8,limits);work(forecast,corners,limits);
 size_t bytes=2*sizeof(TextureSetSurfacePlan)+128;charge(bytes,corners,2*sizeof(uint32_t),limits);
 charge(bytes,o.texture_sets->additional().size()+1,sizeof(TextureSetView)+sizeof(TextureSetDraw),limits);
 charge(bytes,o.texture_sets->additional().size()+1,514,limits); // Two bounded names per captured field.
 // The primary snapshot copies layer directories and shares its immutable raster.
 charge(bytes,1,TextureSetPaintAccess::snapshot_bytes(*o.painted),limits);
 if(colors){
  charge(bytes,m.positions.size(),sizeof(PolygonRgba),limits);
  for(const auto &row:colors->corners()){
   stop(limits);
   bounded_product(forecast,row.provenance.size(),3*std::bit_width(colors->sources().size())+6,limits);
  }
 }
 size_t validation_scratch=0;
 // Exact raw-ID uniqueness and face-slot replay use bounded tree nodes. This
 // scratch is released before packet arrays are allocated; budget the peak.
 charge(validation_scratch,faces+corners,6*sizeof(void*)+sizeof(uint64_t),limits);
 charge(validation_scratch,faces,1,limits);
 if(colors){
  charge(validation_scratch,m.positions.size(),2*sizeof(Vec3)+sizeof(std::array<float,2>)+2*sizeof(uint64_t),limits);
  charge(validation_scratch,corners,sizeof(uint32_t),limits);
 }
 (void)bytes;(void)validation_scratch;
 // IDs, domains and source/material fields are authenticated before allocating
 // the packet. The fields below retain COW pixels rather than cloning them.
 o.texture_sets->validate(o,true,limits);
 auto plan=std::shared_ptr<TextureSetSurfacePlan>(new TextureSetSurfacePlan);
 plan->object_=o.id;plan->preparation_work_=forecast;plan->preparation_bytes_=bytes;plan->geometry_=o.painted->mesh_owner();plan->deformation_=o.deformation;plan->collection_=o.texture_sets;
 if(colors){
  plan->color_field_=colors;
  plan->colors_=colors->packed(o.polygon->topology,PolygonLimits{.maximum_work=limits.maximum_work,.cancelled=limits.cancelled});
  if(plan->colors_.size()!=m.positions.size())
   throw std::invalid_argument("Texture-set corner colours differ from the actual polygon vertices");
 }
 plan->fields_.reserve(o.texture_sets->additional().size()+1);plan->draws_.reserve(o.texture_sets->additional().size()+1);
 plan->indices_.reserve(corners);plan->corners_.reserve(corners);
 auto append=[&](TextureSetId id){
  stop(limits);auto field=texture_set_view(o,id);
  if(!field.domain||!field.domain->matches(plan->geometry_)||field.domain->set()!=id)throw std::invalid_argument("Texture-set surface field lost its exact domain");
  if(!id)field.painted=field.painted->snapshot();
  const auto first=plan->indices_.size();
  for(auto triangle:field.domain->triangles()){
   if((plan->indices_.size()&1023)==0)stop(limits);
   for(uint32_t c=0;c<3;++c){const auto logical=size_t(triangle)*3+c;if(logical>=corners)throw std::invalid_argument("Texture-set surface refers to a foreign logical corner");plan->indices_.push_back(m.indices[logical]);plan->corners_.push_back(uint32_t(logical));}
  }
  plan->draws_.push_back({id,first,plan->indices_.size()-first});plan->fields_.push_back(std::move(field));
 };
 append(0);for(const auto&field:o.texture_sets->additional())append(field.id);
 if(plan->indices_.size()!=corners)throw std::invalid_argument("Texture-set surface omitted actual current triangles");
 stop(limits);
 std::shared_ptr<const TextureSetSurfacePlan>sealed(new const TextureSetSurfacePlan(std::move(*plan)));
 sealed->self_=sealed;return sealed;
}
void TextureSetSurfacePlan::authenticate_owner(const std::shared_ptr<const TextureSetSurfacePlan>&owner)const{
 const auto expected=self_.lock();
 if(!expected||owner!=expected||owner.owner_before(expected)||expected.owner_before(owner))throw std::invalid_argument("Texture-set surface plan borrowed a foreign owner control block");
}
void TextureSetSurfacePlan::authenticate_rest(const Mesh&mesh,
    const std::shared_ptr<const DeformationState>&deformation,const TextureSetLimits&limits)const{
 limits.validate();stop(limits);
 if(!geometry_||!collection_||!collection_->topology()||geometry_!=collection_->topology()->geometry()||geometry_.owner_before(collection_->topology()->geometry())||collection_->topology()->geometry().owner_before(geometry_)||
    deformation_!=deformation||deformation_.owner_before(deformation)||deformation.owner_before(deformation_))
  throw std::invalid_argument("Texture-set surface lost its actual geometry/deformation owners");
 const auto &expected=*geometry_;
 size_t forecast=0;bounded_product(forecast,mesh.positions.size()+mesh.normals.size()+mesh.uv.size(),4,limits);work(forecast,mesh.indices.size(),limits);
 if(mesh.positions.size()!=expected.positions.size()||mesh.normals.size()!=expected.normals.size()||mesh.uv.size()!=expected.uv.size()||mesh.indices!=expected.indices||mesh.uv_pins!=expected.uv_pins||mesh.uv_seams!=expected.uv_seams)
  throw std::invalid_argument("Texture-set surface current REST topology/UV flags differ");
 for(size_t v=0;v<mesh.positions.size();++v){if((v&1023)==0)stop(limits);if(!bits(mesh.positions[v],expected.positions[v]))throw std::invalid_argument("Texture-set surface REST positions differ");}
 for(size_t v=0;v<mesh.normals.size();++v)if(!bits(mesh.normals[v],expected.normals[v]))throw std::invalid_argument("Texture-set surface authored REST normals differ");
 for(size_t v=0;v<mesh.uv.size();++v)if(!bits(mesh.uv[v][0],expected.uv[v][0])||!bits(mesh.uv[v][1],expected.uv[v][1]))throw std::invalid_argument("Texture-set surface authored UV0 differs");
 stop(limits);
}
} // namespace dome::detail
