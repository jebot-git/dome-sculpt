// SPDX-License-Identifier: GPL-3.0-or-later
#include "source-rest-scene.hpp"
#include "polygon-conversion.hpp"
#include "source-rigid-pose.hpp"
#include "source-skin-link.hpp"
#include <algorithm>
#include <set>
namespace dome::detail {
namespace {
void stop(const std::function<bool()> &cancelled){if(cancelled&&cancelled())throw std::runtime_error("Source rig authoring cancelled");}
void require(bool value,const char *message){if(!value)throw std::invalid_argument(message);}
void admission(const Scene &scene,uint64_t selected,const RigRestOptions &options){
 options.validate();require(options.linked,"Original-node REST edits require complete linked source authority");
 std::set<uint64_t> expected,actual;for(const auto id:source_rest_targets(scene,selected)){expected.insert(id);const auto &object=scene.object(id);require(!object.locked&&object.mesh_active&&object.painted,"A linked source part is locked or has no original mesh");if(id==selected)require(object.visible,"Select a visible original source rig");}
 if(!options.linked_objects.empty()){for(auto id:options.linked_objects)require(actual.insert(id).second,"Repeated linked source target identity");require(actual==expected,"Captured linked targets must include exactly this original model/instance, including its rigid parts");}
}
void set_joint_table(SculptObject &object,DeformationState &deformation,const CreatorAppearance &appearance,
    std::span<const uint32_t> nodes){
 const bool original=std::ranges::equal(appearance.source_joint_nodes,nodes);
 if(auto &refined=deformation.refined_skin_source){
   if(original)refined->joint_nodes.clear();
   else refined->joint_nodes.assign(nodes.begin(),nodes.end());
 }else if(!original){
   auto updated=std::make_shared<CreatorAppearance>(appearance);
   updated->source_joint_nodes.assign(nodes.begin(),nodes.end());
   object.appearance=std::move(updated);
 }
}

void remap_weights(SkinWeights &skin,std::span<const uint32_t> from,std::span<const uint32_t> to,
                   const std::function<bool()> &cancelled){
 if(std::ranges::equal(from,to))return;
 std::array<uint32_t,256> remap;
 for(size_t slot=0;slot<from.size();++slot){
   const auto match=std::ranges::find(to,from[slot]);
   remap[slot]=match==to.end()?UINT32_MAX:uint32_t(match-to.begin());
 }
 for(size_t v=0;v<skin.vertices.size();++v){
   if((v&1023)==0)stop(cancelled);
   auto &row=skin.vertices[v];
   for(auto &influence:row){
     require(influence.joint<from.size(),"A saved skin weight has no original joint slot");
     const auto joint=remap[influence.joint];
     require(joint!=UINT32_MAX,"The restored rig would remove a joint still carrying live skin weights");
     influence.joint=joint;
   }
   std::ranges::sort(row,{},&Influence::joint);
 }
}

void apply_rig_to_skin(SculptObject &mesh,const DeformationState &rig,const CreatorAppearance &rig_appearance,
                       const std::function<bool()> &cancelled){
 const auto appearance=source_rig_appearance(mesh);
 require(appearance&&appearance->asset==rig_appearance.asset&&appearance->source_node==rig_appearance.source_node&&
         mesh.deformation&&mesh.deformation->skin&&rig.skin&&rig.skeleton,
         "Shape and rig histories do not own the same original skin");
 const auto before=source_rig_nodes(mesh.deformation.get(),*appearance);
 const auto after=source_rig_nodes(&rig,rig_appearance);
 require(before.size()==mesh.deformation->skeleton->bones.size()&&after.size()==rig.skeleton->bones.size(),
         "Shape and rig histories have different joint table dimensions");
 auto result=std::make_shared<DeformationState>(*mesh.deformation);
 remap_weights(*result->skin,before,after,cancelled);
 result->skeleton=rig.skeleton;
 result->pose=rig.pose;
 result->humanoid=rig.humanoid;
 result->landmarks=rig.landmarks;
 set_joint_table(mesh,*result,*appearance,after);
 result->validate(mesh.painted->mesh());
 mesh.deformation=std::move(result);
}
void update_landmarks(DeformationState &deformation){if(deformation.landmarks&&deformation.humanoid){const auto segments=deformation.skeleton->segments();for(auto &[role,point]:deformation.landmarks->points){auto at=deformation.humanoid->joints.find(role);if(at!=deformation.humanoid->joints.end())point=segments.at(at->second)[0];}}}
AffineTransform frame(const Scene &scene,const SourceRestGraph &graph,const SourceRestPose &pose,uint64_t object,uint32_t node,const std::function<bool()> &cancelled){
 AffineTransform value;std::optional<AffineTransform> source_node;
 for(const auto &group:scene.group_path(scene.object(object).group)){stop(cancelled);value=value*group_local_matrix(group);const auto &placement=group.source_placement;if(placement&&placement->model==graph.model&&placement->source_instance==graph.instance&&placement->source_node==node)source_node=value;}
 require(source_node.has_value(),"Rigid attachment lost its native source-node placement endpoint");
 // The rigid implicit bind obeys exactly the same equation as skin binds.
 // P * inverse(R_current) * R_original is invariant under pure REST fitting,
 // including a mesh on the edited joint itself and an authored reparent.
 // Extra native subgroups below the source node remain relative artist offsets
 // in the actual object world, rather than being folded into the pose prefix.
 if(pose.world.at(node)==graph.rest_world.at(node))return *source_node;
 const auto original=AffineTransform(graph.model->asset->nodes.at(node).world);
 return *source_node*original.inverse()*AffineTransform(pose.world.at(node))*AffineTransform(graph.rest_world.at(node)).inverse()*original;
}
std::optional<uint32_t> accessory_node(const Scene &scene,const SculptObject &object,const SourceRestGraph &graph){
 if(!native_texture_set_accessory(object))return {};
 const auto attachment=source_accessory_attachment(scene.group_path(object.group));
 if(!attachment||attachment->model!=graph.model||attachment->source_instance!=graph.instance)return {};
 return attachment->source_node;
}
void rigid_delta(const Scene &before,Scene &after,const SourceRestGraph &graph,const SourceRestPose &old_pose,const SourceRestGraph &next_graph,const SourceRestPose &new_pose,const std::function<bool()> &cancelled,double maximum_world_error=.00002){
 const bool neutral=old_pose.local==graph.rest_local&&new_pose.local==next_graph.rest_local;
 auto move=[&](uint64_t object,uint32_t node){
  const auto old=frame(before,graph,old_pose,object,node,cancelled),now=frame(after,next_graph,new_pose,object,node,cancelled);
  if(old.matrix()==now.matrix())return;
  if(neutral&&old_pose.world.at(node)==new_pose.world.at(node)){
   // Exact authority, not a small-motion deadzone: both complete local pose
   // tables equal their own REST, and this rigid MODEL global is unchanged.
   // Compensating float locals may recompose slightly differently. Keep the
   // artist transform byte-exact after checking the declared reconstruction
   // bound. Any authored nonneutral delta, however small, takes the full path.
   for(size_t k=0;k<16;++k)require(std::abs(old.matrix()[k]-now.matrix()[k])<=maximum_world_error,"Neutral rigid attachment exceeds its declared WORLD reconstruction bound");return;
  }
  require(!before.object(object).locked,"A rigid source-rig descendant is locked");
  const auto world=now*old.inverse()*before.world_matrix(object);auto &target=after.object(object);target.affine_edit=std::make_shared<const NativeAffineEdit>(after.parent_matrix(object).inverse()*world*affine_similarity(target.transform).inverse());
 };
 for(const auto &part:graph.parts){stop(cancelled);if(part.original_skin<0)move(part.object,part.mesh_node);}
 for(const auto &object:before.objects()){
  stop(cancelled);
  if(const auto node=accessory_node(before,object,graph))move(object.id,*node);
 }
}
void restore(SculptObject &object,const PolygonOrigin &origin){
 object.volume=std::make_shared<Volume>(origin.volume->geometry_snapshot());object.painted=origin.paint?origin.paint->snapshot():nullptr;object.material=origin.material;
 object.deformation=origin.deformation;object.appearance=origin.appearance;object.material_bindings=origin.material_bindings;object.retopology=origin.retopology;object.polygon=origin.polygon;object.shape_source=origin.shape_source;object.rig_source=origin.rig_source;object.mesh_active=origin.mesh_active;
 // Live id/name/group/artist placement are retained. The source capsule is not
 // permission to reparent arbitrary current scene objects.
}
Quat rotation(Vec3 d){auto axis=[](Vec3 a,float degrees){const auto v=degrees*.008726646259971648f;return Quat{std::cos(v),a.x*std::sin(v),a.y*std::sin(v),a.z*std::sin(v)};};return axis({0,0,1},d.z)*axis({0,1,0},d.y)*axis({1,0,0},d.x);}
}
bool author_source_rig_rest(Scene &scene,uint64_t selected,std::span<const RigRestJointEdit> edits,RigRestOptions options,const std::function<bool()> &cancelled,std::span<const SourceRestParentEdit> parents){
 stop(cancelled);const auto graph=capture_source_rest_graph(scene,selected,cancelled);admission(scene,selected,options);const auto old_pose=source_rest_pose(graph,cancelled);const auto plan=plan_source_rest(graph,selected,edits,options,cancelled,parents);if(!plan.changed)return false;
 Scene next=scene;for(const auto &part:graph.parts){stop(cancelled);if(!next.object(part.object).rig_source)next.object(part.object).rig_source=capture_polygon_origin(scene,part.object);}
 for(const auto &skin:plan.skins){
  stop(cancelled);auto &target=next.object(skin.object);
  const auto appearance=source_rig_appearance(target);
  auto deformation=std::make_shared<DeformationState>(*target.deformation);
  deformation->skeleton=skin.skeleton;deformation->pose=skin.pose;update_landmarks(*deformation);
  set_joint_table(target,*deformation,*appearance,skin.source_nodes);
  deformation->validate(target.painted->mesh());target.deformation=std::move(deformation);
 }
 // Pivot fitting must retain current rigid world placement exactly, rather than
 // applying a tiny float reconstruction delta to the user's artist transform.
 const auto checked=capture_source_rest_graph(next,selected,cancelled);const auto new_pose=source_rest_pose(checked,cancelled);
 auto preserve=[&](uint64_t object,uint32_t node){const auto a=frame(scene,graph,old_pose,object,node,cancelled),b=frame(next,checked,new_pose,object,node,cancelled);for(size_t k=0;k<16;++k)require(std::abs(a.matrix()[k]-b.matrix()[k])<=options.maximum_world_error,"REST fitting cannot preserve the original rigid attachment within the explicit WORLD bound");};
 for(const auto &part:graph.parts)if(part.original_skin<0)preserve(part.object,part.mesh_node);
 for(const auto &object:scene.objects()){
  stop(cancelled);
  if(const auto node=accessory_node(scene,object,graph))preserve(object.id,*node);
 }
 update_native_source_skins(scene,next,*source_rest_identity(scene,scene.object(selected)),cancelled);
 next.validate();stop(cancelled);scene=std::move(next);return true;
}
void restore_source_rig_rest(Scene &scene,uint64_t selected,RigRestOptions options,const std::function<bool()> &cancelled){
 stop(cancelled);const auto graph=capture_source_rest_graph(scene,selected,cancelled);admission(scene,selected,options);const auto old_pose=source_rest_pose(graph,cancelled);Scene next=scene;
 const bool separate=std::ranges::any_of(graph.parts,[&](const SourceRestPart &part){
   const auto &history=scene.object(part.object).rig_source;
   return (part.deformation&&part.deformation->refined_skin_source)||
          (history&&history->deformation&&history->deformation->refined_skin_source);
 });
 for(const auto &part:graph.parts){
   stop(cancelled);const auto &object=scene.object(part.object);auto &target=next.object(part.object);
   require(bool(object.rig_source),"A linked source part has no first rig-fitting source");
   const auto &origin=*object.rig_source;
   if(!separate){restore(target,origin);continue;}
   if(part.original_skin>=0){
     const auto appearance=source_rig_appearance(origin);
     require(appearance&&origin.deformation,"The retained original rig lost its source joint table");
     apply_rig_to_skin(target,*origin.deformation,*appearance,cancelled);
   }
   target.rig_source=origin.rig_source;
 }
 const auto restored=capture_source_rest_graph(next,selected,cancelled);const auto restored_pose=source_rest_pose(restored,cancelled);rigid_delta(scene,next,graph,old_pose,restored,restored_pose,cancelled,options.maximum_world_error);
 update_native_source_skins(scene,next,*source_rest_identity(scene,scene.object(selected)),cancelled);
 next.validate();stop(cancelled);scene=std::move(next);
}
void edit_source_rest_pose(Scene &scene,uint64_t selected,const RigEdit &edit,const std::function<bool()> &cancelled){
 stop(cancelled);require(edit.linked_pose,"Fitted original-node poses require an explicit linked edit");const auto graph=capture_source_rest_graph(scene,selected,cancelled);RigRestOptions options;admission(scene,selected,options);const auto old_pose=source_rest_pose(graph,cancelled);
 const auto &object=scene.object(selected);require(object.deformation&&object.deformation->skeleton&&object.deformation->skin,"Select an authored source skin for joint editing");const auto &before=*object.deformation;std::optional<uint32_t> edited_node;std::optional<RigMatrix> edited_local;
 if(edit.joint){const auto &adjustment=*edit.joint;require(adjustment.joint<before.skeleton->bones.size()&&finite(adjustment.degrees)&&finite(adjustment.translation)&&std::max({std::abs(adjustment.degrees.x),std::abs(adjustment.degrees.y),std::abs(adjustment.degrees.z)})<=180&&std::max({std::abs(adjustment.translation.x),std::abs(adjustment.translation.y),std::abs(adjustment.translation.z)})<=10,"Invalid bounded source joint adjustment");
  edited_node=source_rig_nodes(&before,*source_rig_appearance(object))[adjustment.joint];auto joint=before.pose.empty()?before.skeleton->bones.at(adjustment.joint).rest:before.pose.at(adjustment.joint);
  // New REST may be sheared. Edit the actual absolute current local, retaining
  // the original editable TRS references instead of resetting to those axes.
  joint.full_local_matrix=(edit.reset_pose?graph.rest_local:old_pose.local).at(*edited_node);joint=adjust_joint_pose(std::move(joint),rotation(adjustment.degrees),adjustment.translation);edited_local=joint.full_local_matrix;
 }
 if(edit.morph)require(before.morphs&&edit.morph->target<before.morphs->targets.size()&&std::isfinite(edit.morph->weight)&&std::abs(edit.morph->weight)<=1,"Invalid source shapekey target or weight");
 Scene next=scene;for(const auto &part:graph.parts){stop(cancelled);if(part.original_skin<0)continue;const bool touches=edit.reset_pose||(edited_node&&std::find(part.joint_nodes.begin(),part.joint_nodes.end(),*edited_node)!=part.joint_nodes.end());if(!touches&&!(part.object==selected&&edit.morph))continue;
  auto deformation=std::make_shared<DeformationState>(*part.deformation);if(edit.reset_pose)deformation->pose.clear();if(edited_node){auto at=std::find(part.joint_nodes.begin(),part.joint_nodes.end(),*edited_node);if(at!=part.joint_nodes.end()){if(deformation->pose.empty())for(const auto &bone:deformation->skeleton->bones)deformation->pose.push_back(bone.rest);deformation->pose[size_t(at-part.joint_nodes.begin())].full_local_matrix=*edited_local;}}
  if(part.object==selected&&edit.morph){if(deformation->morph_weights.empty())deformation->morph_weights.resize(deformation->morphs->targets.size());deformation->morph_weights[edit.morph->target]=edit.morph->weight;}
  deformation->validate(*part.mesh);next.object(part.object).deformation=std::move(deformation);
 }
 const auto checked=capture_source_rest_graph(next,selected,cancelled);const auto new_pose=source_rest_pose(checked,cancelled);rigid_delta(scene,next,graph,old_pose,checked,new_pose,cancelled);
 update_native_source_skins(scene,next,*source_rest_identity(scene,scene.object(selected)),cancelled);
 next.validate();stop(cancelled);scene=std::move(next);
}

void retain_source_rig_on_shape_restore(const SculptObject &current,SculptObject &restored,
                                        const std::function<bool()> &cancelled){
 const auto appearance=source_rig_appearance(current);
 require(bool(appearance),"Refined shape lost its original skin joint table");
 apply_rig_to_skin(restored,*current.deformation,*appearance,cancelled);
 restored.rig_source=current.rig_source;
}
} // namespace dome::detail
