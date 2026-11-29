// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "affine-surface.hpp"
#include "source-rest-graph.hpp"
#include "source-rigid-pose.hpp"
#include "import-skin.hpp"
#include "morph-geometry.hpp"
namespace dome::detail {
// Source skinning is MODEL-joint-world * IBM. The imported float mesh-space
// inverse is a compatibility representation, not an extra glTF mesh transform.
// Recover this relationship only from the owning source graph/instance/path;
// never infer it from a matrix value or a matching joint name alone.
inline std::optional<std::vector<Vec3>> source_skin_world_positions(
    const ObjectSurface &surface,const std::function<bool()> &cancelled={},
    size_t maximum_bytes=256u*1024u*1024u,
    const AffineTransform *output_from_world=nullptr) {
  const auto &d=surface.deformation;
  const auto &appearance=surface.appearance?surface.appearance:surface.refined_skin_appearance;
  if(!d||!d->skin||!d->skeleton||!appearance||!appearance->asset||
      appearance->source_node<0||!d->skeleton->space_matrix||!d->skeleton->inverse_bind_override)return {};
  const auto &asset=*appearance->asset;const auto node=uint32_t(appearance->source_node);
  if(node>=asset.nodes.size()||asset.nodes[node].skin<0)return {};
  const auto &skeleton=*d->skeleton;
  if(*skeleton.space_matrix!=imported_inverse(asset.nodes[node].world))return {};
  std::shared_ptr<const SourceNodePlacement> identity;
  for(const auto &group:surface.groups)if(group.source_placement&&
      group.source_placement->source_node==node&&
      group.source_placement->model&&group.source_placement->model->asset==appearance->asset&&
      group.source_placement->model->original_bytes==appearance->original_bytes)
    identity=group.source_placement;
  if(!identity)return {};
  if(d->refined_skin_source&&(identity->source_instance!=d->refined_skin_source->instance||
     identity->source_node!=d->refined_skin_source->node))
    throw std::invalid_argument("Refined skin world placement differs from its original rig instance");
  auto stop=[&]{if(cancelled&&cancelled())throw std::runtime_error("Source skin world evaluation cancelled");};stop();
  std::vector<uint32_t> ancestry;int parent=int(node);
  while(parent>=0){stop();if(ancestry.size()==256||size_t(parent)>=asset.nodes.size())throw std::invalid_argument("Source skin world ancestry is cyclic or excessive");ancestry.push_back(uint32_t(parent));parent=asset.nodes[size_t(parent)].parent;}
  std::reverse(ancestry.begin(),ancestry.end());size_t at=0;
  for(const auto &group:surface.groups)if(const auto &placement=group.source_placement){
    if(placement->model!=identity->model||placement->source_instance!=identity->source_instance||
       at==ancestry.size()||placement->source_node!=ancestry[at++])
      throw std::invalid_argument("Source skin world placement lost its authenticated ancestry");
  }
  if(at!=ancestry.size())throw std::invalid_argument("Source skin world placement lacks complete original ancestry");
  if(surface.mesh.positions.size()>maximum_bytes/sizeof(Vec3))throw std::length_error("Source skin world position budget exceeded");
  const auto position_bytes=surface.mesh.positions.size()*sizeof(Vec3);
  size_t scratch_bytes=position_bytes;
  auto charge=[&](size_t count,size_t stride){if(count>(maximum_bytes-scratch_bytes)/stride)throw std::length_error("Source skin world scratch budget exceeded");scratch_bytes+=count*stride;};
  charge(surface.mesh.positions.size(),sizeof(Vec3));charge(surface.mesh.normals.size(),sizeof(Vec3));charge(surface.mesh.indices.size(),sizeof(uint32_t));charge(surface.mesh.uv.size(),sizeof(std::array<float,2>));charge(surface.mesh.uv_pins.size(),1);charge(surface.mesh.uv_seams.size(),1);
  charge(skeleton.bones.size(),sizeof(AffineTransform)*2+sizeof(RigMatrix)*3+sizeof(uint8_t));
  // The authenticated graph builds complete MODEL parent/rest/world tables,
  // including retained nodes outside the editable mesh ancestor closure.
  charge(asset.nodes.size(),sizeof(int)+2*sizeof(RigMatrix)+sizeof(uint64_t)+2*sizeof(uint8_t));
  std::vector<RigMatrix> local;
  {
    auto graph=capture_source_rest_graph(std::span<const ObjectSurface>(&surface,1),surface.id,maximum_bytes-position_bytes,cancelled);
    local=std::move(graph.parts.at(0).pose_local);
  }
  AffineTransform original_world;for(auto source:ancestry)original_world=original_world*AffineTransform(asset.nodes[source].local);
  const auto placement=placement_frame(surface).world();
  const auto object_to_output=output_from_world?*output_from_world*placement:placement;
  const auto model_to_output=object_to_output*original_world.inverse();
  std::vector<AffineTransform> world(local.size());std::vector<uint8_t> done(local.size());
  auto visit=[&](auto &&self,size_t bone,size_t depth)->void{
    stop();if(done[bone]==2)return;if(done[bone]||depth>256)throw std::invalid_argument("Source skin world joint hierarchy is cyclic or excessive");done[bone]=1;
    auto matrix=AffineTransform(local[bone]);const auto parent=skeleton.bones[bone].parent;
    if(parent>=0){self(self,size_t(parent),depth+1);matrix=world[size_t(parent)]*matrix;}world[bone]=matrix;done[bone]=2;
  };
  // capture_source_rest_graph authenticated this exact immutable explicit IBM
  // owner/count and finite affine values. Reuse it within this operation.
  const auto &binds=*skeleton.inverse_bind_override;std::vector<AffineTransform> matrices;matrices.reserve(local.size());
  for(size_t bone=0;bone<local.size();++bone){visit(visit,bone,1);matrices.push_back(model_to_output*world[bone]*AffineTransform(binds[bone]));}
  auto morphed=surface.mesh;
  if(d->morphs&&!d->morph_weights.empty()){
    const auto terms=active_morph_terms(*d->morphs,d->morph_weights);
    if(!terms.empty())morph_geometry(morphed,terms,{},cancelled);
    morphed.validate();
  }
  std::vector<Vec3> positions;positions.reserve(morphed.positions.size());
  for(size_t vertex=0;vertex<morphed.positions.size();++vertex){if((vertex&1023)==0)stop();AffineVector position{};
    bool influenced=false;for(const auto &influence:d->skin->vertices[vertex]){if(!influence.weight)continue;influenced=true;const auto p=matrices.at(influence.joint).point(affine_vector(morphed.positions[vertex]));for(size_t axis=0;axis<3;++axis)position[axis]+=p[axis]*influence.weight;}
    if(!influenced)position=object_to_output.point({0,0,0}); // Preserve existing native zero-influence policy.
    positions.push_back(affine_position(position));
  }
  stop();return positions;
}
inline std::optional<std::vector<Vec3>> source_skin_world_positions(
    const Scene &scene,const SculptObject &object,const AffineTransform &output_from_world,
    const std::function<bool()> &cancelled={}) {
  if(!object.mesh_active||!object.painted||!object.deformation||!object.deformation->skin||
      (!object.appearance&&!object.deformation->refined_skin_source))return {};
  if(cancelled&&cancelled())throw std::runtime_error("Source skin world capture cancelled");
  const auto &mesh=object.painted->mesh();
  constexpr size_t maximum_bytes=256u*1024u*1024u;
  const auto mesh_bytes=(mesh.positions.size()+mesh.normals.size())*sizeof(Vec3)+
      mesh.indices.size()*sizeof(uint32_t)+mesh.uv.size()*sizeof(std::array<float,2>)+
      mesh.uv_pins.size()+mesh.uv_seams.size();
  if(mesh_bytes>=maximum_bytes)throw std::length_error("Source skin world capture exceeds its mesh budget");
  ObjectSurface surface;
  surface.id=object.id;
  surface.transform=object.transform;
  surface.mesh=mesh;
  surface.deformation=object.deformation;
  surface.groups=scene.group_path(object.group);
  surface.appearance=object.appearance;
  surface.affine_edit=object.affine_edit;
  surface.rig_source=object.rig_source;
  if(!surface.appearance)surface.refined_skin_appearance=source_rig_appearance(object);
  return source_skin_world_positions(surface,cancelled,maximum_bytes-mesh_bytes,&output_from_world);
}
} // namespace dome::detail
