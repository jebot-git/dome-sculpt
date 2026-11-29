// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "normal-frame-runtime.hpp"
#include "source-extra-uv-authority.hpp"
namespace dome::detail {
[[noreturn]] inline void vrm1_normal_frame_error(const char *reason) {
 throw std::invalid_argument(std::string("VRM1 normal-texture authored frame: ")+reason);
}

// A normal texture transform changes sampling and retains the authored tangent
// basis. Both consumers must have the same complete fixed direction streams.
inline const ImportedPrimitive &require_vrm1_original_normal_frame(const SourceMaterialBindings &binding,
 const CreatorAppearance &appearance,const Mesh &mesh,const DeformationState *deformation,
 const std::function<bool()> &cancelled) {
 const auto fail=vrm1_normal_frame_error;
 if(!binding.has_mtoon||binding.material.version()!=MToonVersion::V1)fail("actual typed MToon1 owner is required");
 if(binding.normal_frame!=SourceMaterialNormalFrame::OriginalAttributes||!binding.normal_frames||
    !binding.uv_origin||!binding.uv_origin->appearance||!binding.uv_origin->paint||
    binding.normal_preparation||binding.color_preparation||binding.key_derivation||binding.physical_emission)
  fail("unchanged imported attributes are required");
 const auto &origin=*binding.uv_origin->appearance;
 if(!appearance.asset||appearance.asset!=origin.asset||appearance.original_bytes!=origin.original_bytes||
    appearance.source_mesh!=origin.source_mesh||appearance.source_primitive!=origin.source_primitive||
    appearance.source_material!=origin.source_material||appearance.source_node!=origin.source_node)
  fail("retained original primitive identity differs");
 const auto &primitive=imported_sampling_primitive(appearance,cancelled);
 if(primitive.tangents.size()!=primitive.mesh.positions.size()||primitive.tangents.empty())
  fail("genuine authored source TANGENT is required");
 if(!primitive.normals_authored)fail("genuine authored source NORMAL is required");
 normal_frame_current_authority(binding,mesh,deformation,cancelled);
 const auto &pbr=binding.normal_frames->pbr,&toon=binding.normal_frames->mtoon;
 if(!pbr||!toon||pbr->generated_tangents||toon->generated_tangents||
    pbr->transport!=NormalFrameTransport::FixedAttributes||toon->transport!=NormalFrameTransport::FixedAttributes||
    pbr->tangents.empty()||pbr->tangents!=toon->tangents||pbr->normals.size()!=toon->normals.size()||pbr->targets.size()!=toon->targets.size())
  fail("PBR and MToon require compatible fixed authored N/T");
 auto equal=[&](const std::vector<Vec3>&a,const std::vector<Vec3>&b){if(a.size()!=b.size())return false;for(size_t i=0;i<a.size();++i){if((i&1023)==0&&cancelled&&cancelled())throw std::runtime_error("VRM1 normal frame validation cancelled");if(a[i].x!=b[i].x||a[i].y!=b[i].y||a[i].z!=b[i].z)return false;}return true;};
 if(!equal(pbr->normals,toon->normals))fail("original normal roles differ");
 for(size_t i=0;i<pbr->targets.size();++i)if(pbr->targets[i].id!=toon->targets[i].id||!equal(pbr->targets[i].normals,toon->targets[i].normals)||!equal(pbr->targets[i].tangents,toon->targets[i].tangents))fail("original morph direction roles differ");
 return primitive;
}

inline bool vrm1_shared_normal_sampler(const SourceMaterialBindings &binding,const PaintSourceMaps &maps) {
 const auto &role=binding.roles[size_t(MToonSlot::Normal)];
 const auto &normal=maps.normal;
 return role.image&&role.image==normal.image&&role.wrap_s==normal.wrap_s&&role.wrap_t==normal.wrap_t&&
     role.min_filter==normal.min_filter&&role.mag_filter==normal.mag_filter&&
     binding.material.parameters.normal_scale==maps.normal_scale;
}

inline void require_vrm1_authored_normal_frame(const SculptObject &object,
 const std::function<bool()> &cancelled={}) {
 if(!object.painted||!object.appearance||!object.material_bindings)vrm1_normal_frame_error("owning source is absent");
 if(!object.painted->source_sampling_prepared()||!object.painted->valid_source_sampling_attachment())
  vrm1_normal_frame_error("an independent source and unchanged imported attributes are required");
 const auto &binding=*object.material_bindings;
 require_vrm1_original_normal_frame(binding,*object.appearance,object.painted->mesh(),object.deformation.get(),cancelled);
 const auto maps=object.painted->source_sampling_original()->source_maps();
 if(!maps||!vrm1_shared_normal_sampler(binding,*maps))
  vrm1_normal_frame_error("typed and original core normal sampler/image authority differs");
}
struct NormalFrameExport;
class Vrm1AuthoringCompilation;
NormalFrameExport normal_frame_export_vrm1(const Vrm1AuthoringCompilation &,
 const ObjectSurface &,const std::function<bool()> &);
NormalFrameExport normal_frame_export_vrm1(const ObjectSurface &,const std::function<bool()> &);
// The VRM writers replay source authority before granting this private token.
// Ordinary glTF output cannot opt into the VRM-specific frame convention.
class Vrm1NormalFrameExportProof final {
 const ObjectSurface *surface_;
 std::shared_ptr<const SourceMaterialBindings> binding_;
 std::shared_ptr<const TextureMaps> textures_;
 Vrm1NormalFrameExportProof(const ObjectSurface &surface):surface_(&surface),binding_(surface.material_bindings),textures_(surface.textures){}
 friend NormalFrameExport normal_frame_export_vrm1(const Vrm1AuthoringCompilation &,const ObjectSurface &,const std::function<bool()> &);
 friend NormalFrameExport normal_frame_export_vrm1(const ObjectSurface &,const std::function<bool()> &);
public:
 Vrm1NormalFrameExportProof(const Vrm1NormalFrameExportProof&)=delete;
 bool matches(const ObjectSurface &surface)const{return &surface==surface_&&surface.material_bindings==binding_&&surface.textures==textures_;}
};
} // namespace dome::detail
