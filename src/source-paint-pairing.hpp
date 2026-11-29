// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/normal-preparation.hpp"
#include "dome/color-paint-sampling.hpp"
#include "dome/humanoid-creator.hpp"
#include "normal-projection-identity.hpp"
#include "baked-normal-field.hpp"
#include "canonical-normal-uv.hpp"
#include "color-bound-memo.hpp"
#include "native-paint-sampling.hpp"
#include "canonical-paint-sampling.hpp"
#include "polygon-surface-owner.hpp"
#include "texture-set-surface.hpp"
namespace dome::detail {
inline bool same_source_primitive(const CreatorAppearance *a,const CreatorAppearance *b) noexcept {
  return a&&b&&a->asset&&a->asset==b->asset&&a->original_bytes==b->original_bytes&&
      a->source_node==b->source_node&&a->source_mesh==b->source_mesh&&
      a->source_primitive==b->source_primitive&&a->source_material==b->source_material;
}
inline bool prepared_original_atlas(const PaintedMesh *paint,const SourceMaterialBindings *binding,
                                    const CreatorAppearance *appearance) noexcept {
  if(!paint||!appearance||!appearance->asset||!binding||!binding->sampling_reparameterized||
     !binding->color_preparation||!binding->color_preparation->original_material||
     !binding->color_preparation->original_paint||!paint->color_projection()||
     paint->source_sampling_prepared()||paint->paint_sampling_domain()||
     !binding->uv_origin||!binding->uv_origin->paint||!binding->uv_origin->appearance)
    return false;
  const auto &recipe=*binding->color_preparation;
  return same_source_primitive(recipe.original_appearance.get(),appearance)&&
      same_source_primitive(binding->uv_origin->appearance.get(),appearance)&&
      recipe.original_appearance->source_vertices==appearance->source_vertices&&
      recipe.original_material->uv_origin==binding->uv_origin&&
      recipe.original_material->sampling_reparameterized;
}
inline bool prepared_original_normals(const PaintedMesh *paint,const SourceMaterialBindings *binding,
                                      const CreatorAppearance *appearance) noexcept {
  if(!prepared_original_atlas(paint,binding,appearance)||!paint->normal_projection()||
     paint->normal_projection()->version!=1||!binding->normal_preparation)
    return false;
  const auto &normal=*binding->normal_preparation;
  return !normal.sampling_domain&&!normal.uv_reprojection&&!normal.canonical_conversion&&
      normal.target_frames==binding->normal_frames&&same_source_primitive(normal.original_appearance.get(),appearance)&&
      normal.original_material&&normal.original_material->uv_origin==binding->uv_origin&&
      normal.original_material->color_preparation==binding->color_preparation&&normal.original_paint&&
      normal.original_paint->mesh().indices==paint->mesh().indices;
}
inline bool prepared_original_bake(const PaintedMesh *paint,const SourceMaterialBindings *binding,
                                   const CreatorAppearance *appearance) noexcept {
  if(!prepared_original_atlas(paint,binding,appearance)||!binding->normal_frames||
     !paint->baked()||binding->canonical_attributes)
    return false;
  const auto &bake=*paint->baked();
  const bool prepared=bool(paint->normal_projection());
  return bake.color_interpretation==BakedColorInterpretation::ResolvedPbr&&
      (prepared?(prepared_original_normals(paint,binding,appearance)&&
                 bake.normal_interpretation==BakedNormalInterpretation::PreparedAttributes):
                 bake.normal_interpretation==BakedNormalInterpretation::CanonicalMikk)&&
      !bake.maps.normal.rgba.empty()&&
      !bake.normal_authority&&!bake.normal_field&&!bake.resolved_normal_override;
}
// Call after holder validation. A retained paint needs its OWN interpretation;
// a current object or a neighboring Origin cannot authenticate that before-state.
inline void source_paint_pairing(const PaintedMesh *paint,const SourceMaterialBindings *binding,
    const CreatorAppearance *appearance,bool deep,bool color_before_state=false){
  if(binding&&binding->polygon_surface_transfer){
    if(!paint||appearance)throw std::invalid_argument("Polygon surface paint lost its actual native current domain");
    binding->polygon_surface_transfer->validate_binding(*binding);
    binding->polygon_surface_transfer->validate_current(*paint);
    return; // This owning model retains its separate original normal field.
  }
  const auto color=paint?paint->color_projection():nullptr;
  const auto normal=paint?paint->normal_projection():nullptr;
  const auto color_recipe=binding?binding->color_preparation:nullptr;
  const auto normal_recipe=binding?binding->normal_preparation:nullptr;
  if(paint&&paint->baked()){
    const bool back=bool(paint->baked()->maps.mtoon_back_normal);
    const bool two_sided=normal_recipe&&normal_recipe->receipt.version==3&&!paint->baked()->maps.normal.rgba.empty();
    const bool native_back=back&&paint->baked()->resolved_normal_override&&
        native_texture_set_mtoon(paint,appearance,binding)&&binding->material.version()==MToonVersion::V1;
    const bool prepared_back=back&&normal&&normal->version==1&&normal_recipe&&binding->has_mtoon&&
        binding->material.version()==MToonVersion::V1&&
        (!two_sided||prepared_original_normals(paint,binding,appearance));
    if((two_sided&&!prepared_back)||(back&&!native_back&&!prepared_back))
      throw std::invalid_argument("MToon back-face normals lost their two-sided Bake authority");
  }
  if(paint&&paint->baked()&&paint->baked()->normal_interpretation==BakedNormalInterpretation::CanonicalMikk&&
     !paint->baked()->maps.mtoon_normal.rgba.empty()){
    const bool original=paint->source_sampling_prepared()&&paint->valid_source_sampling_attachment()&&
        binding&&binding->has_mtoon&&binding->uv_origin&&binding->normal_frames&&
        binding->normal_frames->pbr&&binding->normal_frames->mtoon;
    const bool retained=!appearance&&retains_mtoon_sampling(binding)&&binding->native_paint_sampling->matches_current(*paint);
    const bool prepared=prepared_original_atlas(paint,binding,appearance)&&binding->has_mtoon&&
        binding->normal_frames&&binding->normal_frames->pbr&&binding->normal_frames->mtoon;
    const bool color_origin=color_before_state&&!color&&!normal&&!paint->source_sampling_prepared()&&
        !paint->paint_sampling_domain()&&binding&&binding->sampling_reparameterized&&
        binding->has_mtoon&&binding->normal_frames&&binding->normal_frames->pbr&&binding->normal_frames->mtoon&&
        binding->uv_origin&&same_source_primitive(binding->uv_origin->appearance.get(),appearance)&&
        paint->surface_diagnostics().policy==PaintUvPolicy::Strict&&
        paint->baked()->color_interpretation==BakedColorInterpretation::VertexComponent&&
        !paint->baked()->resolved_normal_override;
    if(!original&&!retained&&!prepared&&!color_origin&&!native_texture_set_mtoon(paint,appearance,binding))
      throw std::invalid_argument("Paired Mikk normals lost their actual source and material frames");
  }
  if(paint&&paint->baked()&&paint->baked()->normal_interpretation==BakedNormalInterpretation::NativeAttributes&&
     (!binding||!binding->native_paint_sampling||!binding->native_paint_frames||!binding->normal_frames||
      !binding->normal_frames->pbr||binding->normal_frames->pbr->tangents.empty()||appearance))
    throw std::invalid_argument("Authored native Bake lost its actual writable paint and tangent owners");
  if(binding&&binding->canonical_uv){
    if(!paint||appearance||binding->canonical_uv->origin()!=binding->canonical_attributes)
      throw std::invalid_argument("Retained canonical UV paint lost its original native authority");
    if(deep)binding->canonical_uv->validate_current(paint->mesh());
  }
  if(paint&&paint->baked()&&paint->baked()->normal_field){
    const auto &field=paint->baked()->normal_field;field->validate();
    if(!binding||!binding->canonical_attributes||field->origin()!=binding->canonical_attributes||normal||normal_recipe)
      throw std::invalid_argument("Baked normal field lost its actual separate attribute origin");
    if(deep&&!binding->canonical_uv){
      const auto &before=field->origin()->before_paint()->mesh(),&current=paint->mesh();
      if(current.indices.size()!=before.indices.size())throw std::invalid_argument("Independent baked normals require their actual ordered surface domain");
      for(size_t c=0;c<current.indices.size();++c){
        const auto a=current.indices[c],b=before.indices[c];
        const auto x=current.positions.at(a),y=before.positions.at(b);
        if(current.uv.at(a)!=before.uv.at(b)||x.x!=y.x||x.y!=y.y||x.z!=y.z)
          throw std::invalid_argument("Independent baked normal geometry/UV edits require an owning sampling-domain adapter");
      }
    }
  }
  if(paint&&paint->baked()&&paint->baked()->normal_authority&&
     (!normal||normal->version!=2||!normal_recipe||!normal_recipe->sampling_domain))
    throw std::invalid_argument("Source normal detail identity requires its own complete field replay");
  if(bool(color)!=bool(color_recipe)||bool(normal)!=bool(normal_recipe))throw std::invalid_argument("Source paint and its own prepared material authority differ");
  if(paint&&bool(paint->paint_sampling_domain())!=bool((color_recipe&&color_recipe->paint_sampling)||(binding&&(binding->native_paint_sampling||binding->canonical_paint_sampling))))
    throw std::invalid_argument("Retained paint domain requires its own current-field material authority");
  if(color_recipe&&color_recipe->paint_sampling&&!color_recipe->paint_sampling->matches_current(*paint))
    throw std::invalid_argument("Retained paint and material lack the exact same geometry attachment");
  if(binding&&binding->native_paint_sampling){if(!paint)throw std::invalid_argument("Native paint owner requires its current Paint");if(deep)binding->native_paint_sampling->validate_current(*paint);else if(!binding->native_paint_sampling->matches_current(*paint))throw std::invalid_argument("Native paint lacks its own exact geometry attachment");}
  const auto canonical=binding?binding->canonical_paint_sampling:nullptr;
  if(canonical){if(!paint)throw std::invalid_argument("Canonical paint owner requires its current Paint");canonical->validate_binding(*binding,deep);if(!canonical->matches_current(*paint)||paint->source_maps()||paint->source_sampling_prepared()||!canonical_paint_color_matches(*paint,color_recipe.get()))throw std::invalid_argument("Canonical paint lost its actual current sampling attachment");}
  if(color){
    if(color->vertex_rgba!=color_recipe->projection->vertex_rgba||color->maximum_error!=color_recipe->projection->maximum_error||color->quality_cells!=color_recipe->projection->quality_cells)throw std::invalid_argument("Source PBR color field differs from its own retained receipt");
    // Canonical paint just replayed its before-binding chain, which validates
    // this exact color receipt in the original writable coordinates.
    if(deep&&!canonical){ColorBoundPaintScope context(*paint,color_recipe.get());color_recipe->validate_current(paint->mesh(),appearance);}
  }
  if(normal){if(!normal_projection_identity(*normal,*normal_recipe->projection))throw std::invalid_argument("Source normal planes differ from their own retained interpretation");if(normal_recipe->sampling_domain)normal_recipe->sampling_domain->validate_paint(*paint,*binding,deep);if(deep)normal_recipe->validate_current(paint->mesh(),appearance);}
}
} // namespace dome::detail
