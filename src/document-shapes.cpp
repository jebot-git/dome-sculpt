// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/rig-edit.hpp"
#include "spatial-history-levels.hpp"
#include "document-transaction.hpp"
#include "texture-set-surface.hpp"
namespace dome {
void Document::select_shape_target(uint32_t target,AssetSource expected){
 std::lock_guard lock(model_mutex_);
 select_shape_target_locked(target,expected);
}
void Document::select_shape_target_locked(uint32_t target,AssetSource expected){
 const bool leased=expected.generation||expected.revision||expected.object||expected.edit_authority;
 if(leased&&(expected.generation!=state_.generation||expected.revision!=state_.revision||
     expected.object!=scene_.active().id||expected.edit_authority!=state_.edit_authority))
  throw std::logic_error("The shapekey source changed; reopen the selector");
 if(!shape_target_ready_locked()||native_stroke_||desktop_||navigation_.grabbing()||
     (state_.projection&&state_.projection->placing)||(state_.rig_fit&&state_.rig_fit->placing))
  throw std::logic_error("Finish the current gesture or tool before choosing a shapekey");
 const auto &deformation=scene_.active().deformation;
 if(!deformation||!deformation->morphs||target>=deformation->morphs->targets.size())
  throw std::out_of_range("Choose an existing shapekey");
 const bool different=target!=state_.morph_target;
 if(state_.input_epoch==UINT64_MAX||(different&&state_.shape_sculpt&&state_.view_epoch==UINT64_MAX))
  throw std::overflow_error("Shapekey view/input identity exhausted");
 const auto message="Selected shapekey: "+deformation->morphs->targets[target].name;
 Transaction transaction(*this);
 input_.cancel();++state_.input_epoch;transaction.rebind();
 state_.morph_target=target;state_.message=message;
 if(different&&state_.shape_sculpt)++state_.view_epoch;
 state_.selection_pressed={true,true};state_.selection_release={true,true};state_.selection_hover={};
 publish_locked(false,false);
 // No throwing work remains. A held trigger must release before it can sculpt
 // the newly chosen target, and obsolete queued samples use the retired epoch.
 shape_rearmed_={};
 transaction.commit(false);
}
void Document::configure_shape_sculpt(bool enabled){std::lock_guard lock(model_mutex_);configure_shape_sculpt_locked(enabled);}
void Document::configure_shape_sculpt_locked(bool enabled){
 if(state_.shape_sculpt==enabled)return;
 if(!shape_target_ready_locked()||(enabled&&(!scene_.active().deformation||!scene_.active().deformation->morphs||scene_.active().deformation->morphs->targets.empty())))
  throw std::logic_error("Finish current editing and select a mesh with a shapekey");
 if(enabled&&scene_.active().texture_sets&&!detail::texture_set_shape_editable(scene_.active()))
  throw std::logic_error("Shapekey sculpting needs supported texture-set fields");
 Transaction transaction(*this);input_.cancel();state_.shape_sculpt=enabled;state_.shape_sculpt_object=enabled?scene_.active().id:0;
 if(enabled){
  state_.weights.enabled=false;
  state_.selection_mode=false;
  state_.hierarchy_open=state_.hierarchy_anchored=false;
  state_.selection_hover={};
 }
 state_.message=enabled?"Sculpt selected shapekey":"Shapekey sculpt finished";
 shape_rearmed_={};publish_locked(true,false);transaction.commit();
}
bool Document::shape_target_ready_locked() const {
 const auto &o=scene_.active();
 return !state_.polygon&&!state_.cut&&!state_.retopology&&!uv_&&!state_.asset_busy&&!state_.recovery_busy&&
   !state_.object_grabbing&&!control_before_&&!action_active_locked()&&object_editable_locked(o.id)&&o.mesh_active&&o.painted;
}
void Document::queue_shape_locked(ShapeKeyEdit edit,AssetSource expected,std::shared_ptr<AssetWork> work){
 if(!shape_target_ready_locked())throw std::logic_error("Finish current editing or object motion, then choose an editable mesh");
 if(edit.action!=ShapeKeyAction::Restore&&scene_.active().texture_sets&&!detail::texture_set_shape_editable(scene_.active()))
  throw std::logic_error("Shapekey authoring needs supported texture-set fields");
 const auto object = scene_.active().id;
 if (!work) work = std::make_shared<AssetWork>();
 const auto changed = std::make_shared<bool>(false);
 using spatial_workspace::Edit;
 switch (edit.action) {
 case ShapeKeyAction::Create: work->scene_edit = Edit::CreateShape; break;
 case ShapeKeyAction::CaptureMix: work->scene_edit = Edit::CaptureShapeMix; break;
 case ShapeKeyAction::Duplicate: work->scene_edit = Edit::DuplicateShape; break;
 case ShapeKeyAction::Mirror: work->scene_edit = Edit::MirrorShape; break;
 case ShapeKeyAction::Replace: work->scene_edit = Edit::SculptShape; break;
 case ShapeKeyAction::Rename: work->scene_edit = Edit::RenameShape; break;
 case ShapeKeyAction::Restore: work->scene_edit = Edit::RestoreShape; break;
 default: throw std::invalid_argument("Unknown shape key action");
 }
 work->shape_before = mounted_shape_selection_locked();
 if (auto &view = state_.workspace; view && view->page == spatial_workspace::Page::Shapes &&
     view->object_nodes.object == object) view->object_nodes.edit = {spatial_workspace_source_locked(), work};
 queue_scene_operation_locked(spatial_workspace::edit_label(work->scene_edit),
     [object,edit=std::move(edit),work,changed](Scene &scene,const auto &cancelled){
  auto result=author_shapekey(scene,object,edit,cancelled);*changed=result.changed;work->morph_target.store(uint32_t(result.target));
 },expected,{},work,changed);
}
void Document::author_shape(ShapeKeyEdit edit,AssetSource expected){
 std::lock_guard lock(model_mutex_);queue_shape_locked(std::move(edit),expected);
}
void Document::queue_shape_weight_locked(uint32_t target, float weight, AssetSource expected) {
 auto work = std::make_shared<AssetWork>();
 work->scene_edit = spatial_workspace::Edit::ShapeWeight;
 work->morph_target.store(target);
 work->shape_before = mounted_shape_selection_locked();
 const auto object = scene_.active().id;
 if (auto &view = state_.workspace; view && view->page == spatial_workspace::Page::Shapes &&
     view->object_nodes.object == object) view->object_nodes.edit = {spatial_workspace_source_locked(), work};
 RigEdit edit;
 edit.morph = MorphWeightEdit{target, weight};
 queue_scene_operation_locked("Shape key weight",
     [object, edit](Scene &scene, const auto &cancelled) { edit_rig(scene, object, edit, cancelled); },
     expected, {}, std::move(work));
}
void Document::sample_shape_ray_locked(const SpatialFrame &frame, size_t pointer) {
 const auto &hand = frame.hands[pointer].tracked;
 const auto &pose = hand.aimValid ? hand.aim : hand.grip;
 const auto local_from_world = ob::inverse(state_.canvas);
 const auto origin = ob::transform(local_from_world, pose.position);
 const auto direction = ob::rotate(local_from_world.orientation, ob::rotate(pose.orientation, {0, 0, -1}));
 NativeStrokeSample sample;
 sample.origin = {origin.x, origin.y, origin.z};
 sample.direction = {direction.x, direction.y, direction.z};
 sample.material_time = frame.time;
 sample.brush.radius = state_.radius / state_.canvas.scale;
 sample.brush.tool = input_.tool();
 sample.brush.pressure = std::clamp(hand.trigger, 0.f, 1.f);
 sample.brush.strength = sample.brush.tool == Tool::Smooth ? .55f : 1;
 sample_native_locked(std::move(sample));
}

void Document::process_shape_spatial_locked(const SpatialFrame &f){
 const bool valid=f.focused&&f.head_valid&&ob::finite(f.head)&&std::isfinite(f.time)&&f.time>=0;
 state_.hands=valid?f.hands:detail::history_only_hands(state_.hands);
 if(native_stroke_&&native_stroke_->spatial_owner){
  auto session=native_stroke_;auto i=session->spatial_owner-1;const auto &h=f.hands[i];
  if(!valid||!h.tracked.valid||!ob::finite(h.tracked.grip)||!std::isfinite(h.tracked.trigger)||(h.tracked.aimValid&&!ob::finite(h.tracked.aim))){
   session->menu_after=false;shape_rearmed_={};if(!session->accepted.load())cancel_native_locked();publish_locked(false,false);return;
  }
  if(session->accepted.load())return;
  if(h.joystick){
   session->menu_after=true;state_.panel={h.tracked.grip.position,f.head.orientation,1};state_.panel.position=state_.panel.position+ob::rotate(f.head.orientation,{0,.08f,-.18f});
   end_native_locked(true);publish_locked(false,false);return;
  }
  if(h.tracked.trigger<=.02f){shape_rearmed_[i]=true;end_native_locked(true);publish_locked(false,false);return;}
  try{sample_shape_ray_locked(f,i);}catch(...){cancel_native_locked();throw;}
  return;
 }
 if(!valid||input_.menu_open()||state_.controls.parameter!=VrParameter::None||state_.asset_busy||state_.object_grabbing){shape_rearmed_={};return;}
 for(size_t i=0;i<2;++i){const auto &h=f.hands[i];
  if(!h.tracked.valid){shape_rearmed_[i]=false;continue;}
  if(!std::isfinite(h.tracked.trigger)||!ob::finite(h.tracked.grip)||(h.tracked.aimValid&&!ob::finite(h.tracked.aim))){shape_rearmed_[i]=false;continue;}
  if(h.tracked.trigger<=.02f&&!h.joystick){shape_rearmed_[i]=true;continue;}
  if(!shape_rearmed_[i]||h.joystick)continue;
  shape_rearmed_={};if(begin_native_locked(uint32_t(i+1))){try{sample_shape_ray_locked(f,i);}catch(...){cancel_native_locked();throw;}}return;
 }
}
} // namespace dome
