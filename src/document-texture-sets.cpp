// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "texture-set-stroke.hpp"
#include "texture-set-controls.hpp"
#include "texture-set-resample.hpp"
#include "texture-set-surface.hpp"
#include "document-authority.hpp"
#include "texture-set-range.hpp"
#include "text-utf8.hpp"
#include "dome/material-visibility.hpp"
#include "dome/material-bindings.hpp"
#include "dome/polygon-scene.hpp"
#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
namespace dome {
namespace {
SourceMaterialBindings default_texture_set_mtoon(const Material &material){
 using Alpha=Material::AlphaMode;
 const char *alpha=material.alpha==Alpha::Mask?"MASK":
     (material.alpha==Alpha::Blend||(material.alpha==Alpha::Automatic&&material.color[3]<.999f))?"BLEND":"OPAQUE";
 const float strength=std::max(1.f,*std::max_element(material.emissive.begin(),material.emissive.end()));
 auto emission=material.emissive;
 for(float &component:emission)component/=strength;
 const std::array<float,3> shade{material.color[0]*.65f,material.color[1]*.65f,material.color[2]*.65f};
 nlohmann::json extensions={{"VRMC_materials_mtoon",{{"specVersion","1.0"},{"shadeColorFactor",shade}}}};
 if(strength>1)extensions["KHR_materials_emissive_strength"]={{"emissiveStrength",strength}};
 SourceMaterialBindings binding;
 binding.material=MToonMaterial::from_vrm1({
     {"name",material.name},{"pbrMetallicRoughness",{{"baseColorFactor",material.color}}},
     {"alphaMode",alpha},{"alphaCutoff",material.alpha_cutoff},{"doubleSided",material.double_sided},
     {"emissiveFactor",emission},{"extensions",std::move(extensions)}});
 binding.native_reference={material.color,material.emissive,int(material.alpha),
                           material.alpha_cutoff,material.double_sided};
 if(strength>1)binding.physical_emission=material.emissive;
 return binding;
}
}
void Document::edit_texture_set(TextureSetEdit edit,AssetSource expected){
 std::lock_guard lock(model_mutex_);
 queue_texture_set_locked(std::move(edit),expected);
}
void Document::queue_texture_set_locked(TextureSetEdit edit, AssetSource expected, std::shared_ptr<AssetWork> work,
                                        bool mount_in_tools){
 if(edit.action<TextureSetAction::Create||edit.action>TextureSetAction::RenameLayer||edit.faces.size()>2'000'000||edit.name.size()>256||!std::isfinite(edit.value)||
    (edit.resolution&&(edit.resolution<64||edit.resolution>2048||(edit.resolution&(edit.resolution-1)))))throw std::invalid_argument("Invalid texture-set request");
 if(edit.action==TextureSetAction::Material)edit.material.validate();
 if(edit.action==TextureSetAction::Resolution&&!edit.resolution)throw std::invalid_argument("Choose a real target field resolution");
 require_authority_locked(expected);
 if((expected.generation&&expected.generation!=state_.generation)||(expected.revision&&expected.revision!=state_.revision)||(expected.object&&expected.object!=scene_.active().id))throw std::logic_error("The texture-set source changed; reopen its controls");
 finish_locked();require_authority_locked(expected);
 if((expected.generation&&expected.generation!=state_.generation)||(expected.revision&&expected.revision!=state_.revision)||(expected.object&&expected.object!=scene_.active().id))throw std::logic_error("The texture-set recipient changed while finishing its earlier gesture");
 const auto &active=scene_.active();
 const auto object=active.id;require_object_editable_locked(object);
 const bool rename_layer=edit.action==TextureSetAction::RenameLayer;
 const bool rename_field=edit.action==TextureSetAction::Rename;
 const bool delete_layer=edit.action==TextureSetAction::DeleteLayer;
 if((rename_layer||rename_field)&&(edit.name.empty()||edit.name.find('\0')!=std::string::npos||!text::valid_utf8(edit.name)))
  throw std::invalid_argument("Enter a nonempty UTF-8 name");
 const bool native_resize=edit.action==TextureSetAction::Resolution&&edit.set==0&&
   detail::can_resize_native_texture_grid(active);
 const bool set_resize=edit.action==TextureSetAction::Resolution&&active.texture_sets&&
   detail::can_resize_texture_set_grid(texture_set_view(active,edit.set));
 const bool layer_edit=(edit.action==TextureSetAction::SelectLayer||rename_layer||
   (edit.action>=TextureSetAction::LayerOpacity&&edit.action<=TextureSetAction::ToggleLayer))&&
   active.texture_sets&&
   detail::texture_set_layer_editable(texture_set_view(active,edit.set));
 const bool membership_edit=(edit.action==TextureSetAction::Create||edit.action==TextureSetAction::AssignFaces)&&
   detail::texture_set_membership_editable(active);
 if(edit.action==TextureSetAction::Select){
  if(!active.texture_sets)throw std::logic_error("Choose an object with material sets");
 }else if(edit.action==TextureSetAction::SelectLayer){
  if(!layer_edit||edit.set!=active.texture_sets->active())throw std::logic_error("Choose an editable layer in the active set");
 }else if(rename_layer||(delete_layer&&!active.texture_sets)){
  if(!active.mesh_active||!active.painted||
     (active.texture_sets?(!layer_edit||edit.set!=active.texture_sets->active()):edit.set!=0))
   throw std::logic_error("Choose an editable layer in the active set");
 }else if(rename_field){
  (void)texture_set_view(active,edit.set);
 }else if(!native_resize&&!set_resize&&!layer_edit&&!membership_edit&&!detail::texture_set_editable_fields(active))
  throw std::logic_error("This texture-set edit requires an editable native material");
 if(edit.action==TextureSetAction::MToon&&!scene_.active().texture_sets)
  throw std::logic_error("Choose an object with material sets");
 auto lease=native_resize?nullptr:detail::capture_texture_set_recipient(scene_,object);
 auto changed=std::make_shared<bool>(false);
 using spatial_workspace::Edit;
 const auto history_edit = [&] {
  switch (edit.action) {
  case TextureSetAction::DeleteLayer: return Edit::DeleteLayer;
  case TextureSetAction::RenameLayer: return Edit::RenameLayer;
  case TextureSetAction::Rename: return Edit::RenameMaterial;
  case TextureSetAction::Create: return Edit::CreateTextureSet;
  case TextureSetAction::AssignFaces: return Edit::AssignMaterialFaces;
  case TextureSetAction::Material: return Edit::MaterialProperties;
  case TextureSetAction::Resolution: return Edit::PaintResolution;
  case TextureSetAction::AddLayer: return Edit::AddPaintLayer;
  case TextureSetAction::NextLayer: case TextureSetAction::SelectLayer: return Edit::SelectLayer;
  case TextureSetAction::ToggleLayer: return Edit::PaintLayerVisibility;
  case TextureSetAction::LayerOpacity: return Edit::PaintLayerOpacity;
  case TextureSetAction::LayerOrder: return Edit::PaintLayerOrder;
  case TextureSetAction::MToon: return Edit::MToonMaterial;
  default: return Edit::None;
  }
 }();
 if (history_edit != Edit::None) {
  if(!work)work=std::make_shared<AssetWork>();
  work->scene_edit = history_edit;
  if (edit.action != TextureSetAction::Create) work->edited_field = edit.set;
 }
 const auto source=AssetSource{state_.generation,state_.revision,object,state_.edit_authority};
 const bool paint_layer_job = history_edit == Edit::AddPaintLayer || history_edit == Edit::SelectLayer ||
     history_edit == Edit::PaintLayerVisibility;
 const char*label=paint_layer_job?spatial_workspace::edit_label(history_edit):delete_layer?"Delete paint layer":rename_layer?"Rename paint layer":rename_field?"Rename material field":edit.action==TextureSetAction::Create?"Create texture set":edit.action==TextureSetAction::AssignFaces?"Assign material faces":edit.action==TextureSetAction::Select?"Select texture set":edit.action==TextureSetAction::Material?"Edit texture-set material":edit.action==TextureSetAction::Resolution?"Resize paint":edit.action==TextureSetAction::MToon?"Use MToon 1.0":"Edit texture-set layer";
 if (mount_in_tools && paint_layer_job)
  state_.workspace->tools_work = spatial_workspace::ToolsWork{spatial_workspace_source_locked(), work};
 queue_scene_operation_locked(label,[object,edit=std::move(edit),changed,native_resize](Scene&scene,const auto&cancelled){
  auto limits=edit.action==TextureSetAction::Resolution?detail::native_texture_grid_limits():TextureSetLimits{};
  limits.cancelled=cancelled;
  switch(edit.action){
  case TextureSetAction::Resolution:{
   TextureSetResolutionOptions options;options.resolution=edit.resolution;
   if(texture_set_view(scene.object(object),edit.set).painted->resolution()==2048&&options.resolution<2048) {
    // Full-size coarsening audits every authored source cell and its
    // reconstructed material on this cancellable worker. Keep the existing
    // byte and fidelity limits while allowing both passes for dense fields.
    limits.maximum_work=256'000'000;
   }
   const auto report=native_resize?resample_native_texture_grid(scene,object,options,limits):
     resample_texture_set(scene,object,edit.set,options,limits);
   *changed=report.changed;break;
  }
  case TextureSetAction::Create:dome::create_texture_set(scene,object,edit.faces,edit.name,edit.resolution,limits);*changed=true;break;
  case TextureSetAction::AssignFaces:*changed=assign_texture_set_faces(scene,object,edit.set,edit.faces,limits);break;
  case TextureSetAction::Select:if(cancelled())throw std::runtime_error("Texture-set selection cancelled");*changed=select_texture_set(scene,object,edit.set);break;
  case TextureSetAction::Rename:*changed=rename_texture_set(scene,object,edit.set,edit.name,limits);break;
  case TextureSetAction::RenameLayer:{
   auto &target=scene.object(object);
   const auto rename=[&](PaintedMesh &paint,Material &){
    if(paint.active_layer()!=edit.layer)throw std::invalid_argument("The selected paint layer changed");
    const auto &layers=paint.layers();
    const auto layer=std::ranges::find(layers,edit.layer,&PaintLayer::id);
    if(layer==layers.end())throw std::invalid_argument("Unknown selected paint layer");
    if(layer->name==edit.name)return false;
    paint.layer_properties(edit.name,layer->visible,layer->opacity);
    return true;
   };
   if(target.texture_sets)*changed=dome::edit_texture_set(scene,object,edit.set,rename,limits);
   else if(!cancelled())*changed=rename(*target.painted,target.material);
   break;
  }
  case TextureSetAction::SelectLayer:
   *changed=dome::edit_texture_set(scene,object,edit.set,[&](PaintedMesh &paint,Material &){
    if(paint.active_layer()==edit.layer)return false;
    paint.select_layer(edit.layer);
    return true;
   },limits);break;
  case TextureSetAction::DeleteLayer: {
   const auto erase = [&](PaintedMesh &paint, Material &) {
    if (paint.active_layer() != edit.layer) throw std::invalid_argument("The selected paint layer changed");
    paint.delete_layer();
    return true;
   };
   auto &target = scene.object(object);
   if (target.texture_sets) *changed = dome::edit_texture_set(scene, object, edit.set, erase, limits);
   else if (!cancelled()) *changed = erase(*target.painted, target.material);
   break;
  }
  case TextureSetAction::AddLayer:case TextureSetAction::NextLayer:case TextureSetAction::ToggleLayer:
   *changed=dome::edit_texture_set(scene,object,edit.set,[&](PaintedMesh&p,Material&){
    if(p.active_layer()!=edit.layer)throw std::invalid_argument("The selected texture-set layer changed");
    const auto&layers=p.layers();const auto at=std::find_if(layers.begin(),layers.end(),[&](const auto&l){return l.id==edit.layer;});
    if(at==layers.end())throw std::invalid_argument("Unknown selected texture-set layer");
    if(edit.action==TextureSetAction::AddLayer)p.add_layer("Paint "+std::to_string(layers.size()+1));
    else if(edit.action==TextureSetAction::NextLayer){if(layers.size()<2)return false;p.select_layer(layers[(size_t(at-layers.begin())+1)%layers.size()].id);}
    else p.layer_properties(at->name,!at->visible,at->opacity);return true;
   },limits);break;
  case TextureSetAction::LayerOpacity:
  case TextureSetAction::LayerOrder:
   *changed=dome::edit_texture_set(scene,object,edit.set,[&](PaintedMesh&p,Material&){
    if(p.active_layer()!=edit.layer)throw std::invalid_argument("The selected texture-set layer changed");
    const auto&layers=p.layers();const auto at=std::find_if(layers.begin(),layers.end(),[&](const auto&l){return l.id==edit.layer;});
    if(at==layers.end())throw std::invalid_argument("Unknown selected texture-set layer");
    if(edit.action==TextureSetAction::LayerOpacity){if(edit.value<0||edit.value>1)throw std::invalid_argument("Invalid texture-set layer opacity");if(at->opacity==edit.value)return false;p.layer_properties(at->name,at->visible,edit.value);}
    else{const int target=int(std::lround(edit.value));if(target<0||size_t(target)>=layers.size())throw std::invalid_argument("Invalid texture-set layer order");int index=int(at-layers.begin());if(index==target)return false;while(index!=target){const int direction=target>index?1:-1;p.move_layer(direction);index+=direction;}}
    return true;
   },limits);break;
  case TextureSetAction::Material:*changed=dome::edit_texture_set(scene,object,edit.set,[&](PaintedMesh&,Material&m){if(detail::same_texture_material(m,edit.material))return false;m=edit.material;return true;},limits);break;
  case TextureSetAction::MToon:{
   const auto field=texture_set_view(scene.object(object),edit.set);
   if(!field.material_bindings)
     *changed=bind_texture_set_mtoon(scene,object,edit.set,default_texture_set_mtoon(field.material),limits);
   break;
  }
  }
 },source,{},std::move(work),changed,{},0,0,{},{},0,{},std::move(lease));
}

bool Document::can_resize_native_paint()const{
 std::lock_guard lock(model_mutex_);
 return !control_before_&&parameter_enabled_locked(VrParameter::TextureResolution);
}
bool Document::can_select_texture_sets()const{
 std::lock_guard lock(model_mutex_);
 return texture_set_command_enabled_locked(SpatialCommand::TextureNext);
}
bool Document::texture_set_command_enabled_locked(SpatialCommand command)const{
 if(!texture_set_command(command)||state_.asset_busy||state_.recovery_busy||control_before_||action_active_locked()||state_.polygon||state_.retopology||state_.cut||uv_||!object_editable_locked(scene_.active().id))return false;
 const auto&o=scene_.active();
 if(command==SpatialCommand::TexturePrevious||command==SpatialCommand::TextureNext)
  return o.texture_sets&&!o.texture_sets->additional().empty();
 if(!detail::texture_set_membership_editable(o))return false;
 if(command==SpatialCommand::TextureMToon)
  return o.texture_sets&&detail::texture_set_editable_fields(o)&&!active_texture_set(o).material_bindings;
 if(command==SpatialCommand::TextureCreate)return !state_.texture_faces.empty()&&(!o.texture_sets||o.texture_sets->additional().size()<63);
 if(command==SpatialCommand::TextureAssign)return o.texture_sets&&!state_.texture_faces.empty();
 if(command==SpatialCommand::TextureClearFaces)return !state_.texture_faces.empty();return true;
}
void Document::texture_set_action(SpatialCommand command){
 std::lock_guard lock(model_mutex_);finish_locked();if(!texture_set_command_enabled_locked(command))throw std::logic_error("Texture-set action is unavailable");
 texture_set_command_locked(command);publish_locked(false,false);
}
void Document::texture_set_command_locked(SpatialCommand command, std::shared_ptr<AssetWork> work){
 if(!texture_set_command_enabled_locked(command))return;const auto&o=scene_.active();
 if ((command == SpatialCommand::TexturePickFaces || command == SpatialCommand::TextureClearFaces) &&
     state_.workspace_location) state_.workspace_location->texture_sets.reset();
 if(command==SpatialCommand::TexturePickFaces){state_.texture_face_select=!state_.texture_face_select;texture_face_geometry_=o.painted->mesh_owner();texture_face_object_=o.id;texture_face_pressed_={true,true};input_.cancel();state_.selection_mode=false;state_.object_grab_mode=false;return;}
 if(command==SpatialCommand::TextureClearFaces){state_.texture_faces.clear();return;}
 TextureSetEdit edit;
 if(command==SpatialCommand::TextureMToon){
  edit.action=TextureSetAction::MToon;edit.set=o.texture_sets->active();
 }else if(command==SpatialCommand::TexturePrevious||command==SpatialCommand::TextureNext){
  std::vector<TextureSetId>ids{0};for(const auto&s:o.texture_sets->additional())ids.push_back(s.id);const auto at=std::find(ids.begin(),ids.end(),o.texture_sets->active());
  const size_t index=size_t(at-ids.begin()),count=ids.size();edit.action=TextureSetAction::Select;edit.set=ids[(index+count+(command==SpatialCommand::TextureNext?1:-1))%count];
 }else{if(!texture_face_source_matches_locked(o))throw std::logic_error("Texture face selection belongs to an earlier geometry");
  edit.faces=state_.texture_faces;edit.set=o.texture_sets?o.texture_sets->active():0;
  edit.action=command==SpatialCommand::TextureCreate?TextureSetAction::Create:TextureSetAction::AssignFaces;
  edit.name="Material "+std::to_string(o.texture_sets?o.texture_sets->next_id():1);
 }
 queue_texture_set_locked(std::move(edit),{},std::move(work));
}
bool Document::texture_face_source_matches_locked(const SculptObject &object) const {
  if (texture_face_object_ != object.id || !object.mesh_active || !object.painted) return false;
  const auto &geometry = object.painted->mesh_owner();
  return texture_face_geometry_ == geometry && !texture_face_geometry_.owner_before(geometry) &&
      !geometry.owner_before(texture_face_geometry_);
}
void Document::texture_face_aim_locked(CanvasTransform aim, double time) {
  if (!ob::finite(aim)) return;
  const auto local = ob::inverse(state_.canvas);
  const auto p = ob::transform(local, aim.position);
  const auto d = ob::rotate(local.orientation, ob::rotate(aim.orientation, {0, 0, -1}));
  texture_face_pointer_locked({p.x, p.y, p.z}, {d.x, d.y, d.z}, true, time);
}
bool Document::texture_face_pointer(Vec3 origin,Vec3 direction,bool additive,double seconds){
 std::lock_guard lock(model_mutex_);if(!state_.texture_face_select)throw std::logic_error("Enable texture face selection first");
 const bool found=texture_face_pointer_locked(origin,direction,additive,seconds);publish_locked(false,false);return found;
}
bool Document::texture_face_pointer_locked(Vec3 origin,Vec3 direction,bool additive,double seconds){
 if(!std::isfinite(seconds)||!finite(origin)||!finite(direction)||length(direction)<1e-8f)throw std::invalid_argument("Invalid material-visible face ray");
 const auto&o=scene_.active();if(!texture_set_command_enabled_locked(SpatialCommand::TexturePickFaces))return false;
 const auto snapshot=mesh_.load();if(!snapshot->picking||snapshot->generation!=state_.generation||snapshot->revision!=state_.revision||snapshot->view_epoch!=state_.view_epoch)return false;
 const auto hit=snapshot->picking->raycast(origin,direction,100,seconds);if(!hit||snapshot->picking->material_identity(hit->triangle).object!=o.id)return false;
 const size_t corner=size_t(hit->triangle)*3;const auto range=std::find_if(snapshot->ranges.begin(),snapshot->ranges.end(),[&](const auto&r){return corner>=r.first&&corner-r.first<r.count;});if(range==snapshot->ranges.end())throw std::logic_error("Face ray lost its actual material range");
 if(o.texture_sets){if(!range->texture_set_proof)throw std::logic_error("Set face ray has no membership authority");range->texture_set_proof->authenticate(*range);
  const auto&plan=range->texture_set_proof->plan();if(plan->collection()!=o.texture_sets||plan->collection().owner_before(o.texture_sets)||o.texture_sets.owner_before(plan->collection()))throw std::logic_error("Set face ray belongs to an earlier membership");
 }
 const uint32_t triangle=snapshot->picking->logical_triangle(hit->triangle);if(triangle>=o.painted->mesh().indices.size()/3)throw std::logic_error("Face ray invented a logical triangle");
 uint64_t face=uint64_t(triangle)+1;
 if(o.texture_sets)face=o.texture_sets->topology()->triangle_faces()[triangle];
 else if(o.polygon&&o.polygon->active)face=o.polygon->topology.face_at_triangle(triangle);
 auto selected=additive&&texture_face_geometry_==o.painted->mesh_owner()?state_.texture_faces:std::vector<uint64_t>{};
 const auto at=std::lower_bound(selected.begin(),selected.end(),face);if(at!=selected.end()&&*at==face){if(additive)selected.erase(at);}else{if(selected.size()>=65536)throw std::length_error("Texture face selection exceeds 65536 faces");selected.insert(at,face);}
 texture_face_geometry_=o.painted->mesh_owner();texture_face_object_=o.id;state_.texture_faces=std::move(selected);return true;
}
} // namespace dome
