// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/import-authoring.hpp"
#include "dome/creation.hpp"
#include "dome/source-placement.hpp"
#include "dome/material-visibility.hpp"
#include "dome/native-authoring.hpp"
#include "dome/native-scene-append.hpp"
#include "dome/rig-edit.hpp"
#include "dome/texture-set-resolution.hpp"
#include "dome/texture-sets.hpp"
#include "polygon-fixture.hpp"
#include "../src/sculpt-scene-chunks.hpp"
#include "../src/spatial-text-grid.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <cstdlib>
#include <new>
#include <numbers>
#include <ranges>
#include <semaphore>
#include <thread>
thread_local int64_t allocation_budget=-1;
void *operator new(std::size_t size){if(allocation_budget==0)throw std::bad_alloc();if(allocation_budget>0)--allocation_budget;if(auto p=std::malloc(size?size:1))return p;throw std::bad_alloc();}
void *operator new[](std::size_t n){return ::operator new(n);}
void *operator new(std::size_t n,const std::nothrow_t&)noexcept{try{return ::operator new(n);}catch(...){return nullptr;}}
void *operator new[](std::size_t n,const std::nothrow_t&)noexcept{try{return ::operator new(n);}catch(...){return nullptr;}}
void operator delete(void*p)noexcept{std::free(p);}void operator delete(void*p,std::size_t)noexcept{std::free(p);}
void operator delete[](void*p)noexcept{std::free(p);}void operator delete[](void*p,std::size_t)noexcept{std::free(p);}
void operator delete(void*p,const std::nothrow_t&)noexcept{std::free(p);}void operator delete[](void*p,const std::nothrow_t&)noexcept{std::free(p);}
using namespace dome;
namespace {
enum class AuthoringWork { None, Delete, DeleteObjects, DuplicateObjects, Properties, PolygonApply, Retopology, PaintWeights, UvTransfer, Ungroup, ShapeKey, ShapeWeight, PoseJoint, Expressions, AvatarView, AssignMaterialFaces, CreateTextureSet, ResizeTextureSet, EditTextureSet, FillMask, CleanSkin, CreateHumanoid, ImportScan, ImportModel, ExportGlb };
std::atomic<AuthoringWork> authoring_work = AuthoringWork::None;
std::binary_semaphore authoring_worker_entered{0}, authoring_worker_released{0};
struct HoldAuthoringWorker {
 explicit HoldAuthoringWorker(AuthoringWork operation) { authoring_work = operation; }
 ~HoldAuthoringWorker() {
   if (authoring_work.exchange(AuthoringWork::None) == AuthoringWork::None) authoring_worker_released.release();
 }
 void wait_for_worker() {
   if (!authoring_worker_entered.try_acquire_for(std::chrono::seconds(10)))
     throw std::runtime_error("Authoring worker did not start");
 }
};
void pause_authoring_worker(AuthoringWork operation) {
 if (!authoring_work.compare_exchange_strong(operation, AuthoringWork::None)) return;
 authoring_worker_entered.release();
 if (!authoring_worker_released.try_acquire_for(std::chrono::seconds(20)))
   throw std::runtime_error("Authoring worker test gate timed out");
}
int checks=0;
void check(bool ok,const char*label){if(!ok)throw std::runtime_error(label);++checks;std::cout<<"PASS "<<label<<'\n';}
template<class F>bool rejects(F f){try{f();return false;}catch(const std::exception&){return true;}}
Mesh face(){Mesh m;m.positions={{-.075f,-.08f,0},{.075f,-.08f,0},{.075f,.08f,0},{-.075f,.08f,0}};m.normals.assign(4,{0,0,1});m.uv={{{0,0}},{{1,0}},{{1,1}},{{0,1}}};m.indices={0,1,2,0,2,3};return m;}
Scene fixture(){
 Scene s;auto a=s.active().id;auto top=s.add_group("Avatar");auto child=s.add_group("Parts",{},top);
 auto make=[&](uint64_t id,float x,std::array<float,4> color){auto &o=s.object(id);o.mesh_active=true;o.painted=std::make_shared<PaintedMesh>(face(),64);o.transform.position.x=x;o.material.color=color;o.material.unlit=true;};
 make(a,-.16f,{1,.1f,.1f,1});s.active().group=top;s.active().name="Body";
 auto b=s.add("Hair",Volume{});make(b,.16f,{.1f,1,.1f,1});s.object(b).group=child;
 auto c=s.add("Reference",Volume{});make(c,.52f,{.1f,.1f,1,1});s.object(c).locked=true;
 auto hidden=s.add("Hidden source",Volume{});s.object(hidden).group=child;s.object(hidden).visible=false;
 for(int i=0;i<12;++i)s.add("Extra "+std::to_string(i),Volume{});
 s.select(a);return s;
}
const ObjectInfo &info(const Document &d,uint64_t id){static ObjectInfo copy;auto state=d.frame().state;copy=*std::find_if(state->objects.begin(),state->objects.end(),[&](const auto&o){return o.id==id;});return copy;}
struct Controller {
 Document &d;SpatialFrame f;
 Controller(Document &doc):d(doc){f.focused=f.head_valid=true;f.head.position={0,1.6f,0};for(auto &h:f.hands){h.tracked.valid=h.tracked.aimValid=true;h.tracked.grip.position={-.8f,1.4f,-.4f};h.tracked.aim=h.tracked.grip;}send();}
 void send(bool check_error=true){++f.sequence;f.time+=.04;d.submit(f);if(!d.wait_input())throw std::runtime_error("Controller input timeout");if(check_error&&!d.frame().state->error.empty())throw std::runtime_error(d.frame().state->error);}
 void point(size_t hand,Vec3 local,bool near){auto canvas=d.frame().state->canvas;auto p=ob::transform(canvas,{local.x,local.y,local.z});auto &h=f.hands[hand].tracked;h.grip={p+ob::rotate(canvas.orientation,{0,0,near?.02f:.6f}),canvas.orientation,1};h.aim=h.grip;}
 void click(size_t hand,bool additive=false){f.hands[hand].tracked.squeeze=additive?1:0;f.hands[hand].tracked.trigger=0;send();f.hands[hand].tracked.trigger=1;send();f.hands[hand].tracked.trigger=0;send();f.hands[hand].tracked.squeeze=0;}
 void panel(float u,float v,size_t hand=1){auto p=d.frame().state->hierarchy_panel;f.hands[hand].tracked.grip={ob::transform(p,{(u-.5f)*.6f,(.5f-v)*.6f,.4f}),p.orientation,1};f.hands[hand].tracked.aim=f.hands[hand].tracked.grip;}
 void mount(size_t owner) {
   auto &holder = f.hands[owner];
   send();
   holder.tracked.squeeze = 1; send();
   holder.joystick = true; send();
   holder.joystick = false; holder.tracked.squeeze = 0; send();
 }
 void aim_tray(size_t hand, spatial_workspace::Tile tile) {
   const auto panel = d.frame().state->workspace->panel;
   const auto u = tile.x + tile.width / 2, v = tile.y + tile.height / 2;
   f.hands[hand].tracked.aim = {ob::transform(panel, {(u-.5f)*.6f, (.5f-v)*.6f, .32f}),
                               panel.orientation, 1};
 }
};

void workspace(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "workspace.dsculpt";
 fixture().save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "The workspace opens on the normal document mesh");
 const auto original = doc.copy_scene().encode();
 doc.add_object(false);
 const auto edited = doc.copy_scene().encode();
 Controller input(doc);
 const auto button = [&](size_t hand, float squeeze = 0.f) {
   auto &h = input.f.hands[hand];
   h.tracked.squeeze = squeeze; input.send();
   h.joystick = true; input.send();
   h.tracked.squeeze = 0; h.joystick = false; input.send();
 };
 const auto aim = [&](CanvasTransform panel, Tile tile) {
   const auto at = ob::transform(panel, {(tile.x + tile.width/2 - .5f) * .6f,
                                         (.5f - tile.y - tile.height/2) * .6f, .32f});
   input.f.hands[1].tracked.aim = {at, panel.orientation, 1};
 };
 const auto click = [&](Tile tile) {
   check(bool(doc.frame().state->workspace), "The workspace owns the pointer");
   aim(doc.frame().state->workspace->panel, tile);
   input.click(1);
 };

 button(0);
 check(doc.frame().state->menu && !doc.frame().state->workspace, "Ordinary stick click still opens the radial menu");
 aim(doc.frame().state->panel, root_tab);
 input.click(1);
 check(doc.frame().state->workspace && doc.frame().state->workspace->owner == 0 && !doc.frame().state->menu,
       "The radial Trays tab opens on the menu controller");
 const auto anchor = doc.frame().state->workspace->panel.position;
 input.f.hands[0].tracked.grip.position.x += .2f;
 input.send();
 check(std::abs(doc.frame().state->workspace->panel.position.x - anchor.x - .2f) < .001f,
       "The panel follows its controller");

 click(tab(3));
 check(doc.frame().state->workspace->page == Page::History && doc.frame().state->workspace->undo == 1 &&
       doc.frame().state->workspace->previous_edit == Edit::Scene, "History shows the actual adjacent scene edit");
 click(history_node(0));
 check(doc.copy_scene().encode() == original && doc.frame().state->workspace->redo == 1 &&
       doc.frame().state->workspace->next_edit == Edit::Scene, "The earlier node undoes the exact authored entry");
 click(history_node(2));
 check(doc.copy_scene().encode() == edited && doc.frame().state->workspace->undo == 1 &&
       !doc.frame().state->workspace->redo, "The later node redoes the exact authored entry");
 click(tab(0));
 doc.add_object(false);
 const auto two_edits = doc.copy_scene().encode();
 auto &history_hand = input.f.hands[1];
 history_hand.undo = true; input.send(); input.send();
 check(doc.copy_scene().encode() == edited && doc.frame().state->workspace->page == Page::Tools,
       "Controller Undo steps once while held and leaves Tools mounted");
 history_hand.undo = false; input.send();
 history_hand.undo = history_hand.redo = true; input.send();
 check(doc.copy_scene().encode() == edited, "Simultaneous Undo and Redo leave History unchanged");
 history_hand.undo = history_hand.redo = false; input.send();
 history_hand.tracked.valid = false; input.send();
 history_hand.redo = true; input.send();
 history_hand.tracked.valid = true; input.send(); input.send();
 check(doc.copy_scene().encode() == edited, "Regaining tracking with Redo held does not step History");
 history_hand.redo = false; input.send();
 history_hand.redo = true; input.send(); input.send();
 check(doc.copy_scene().encode() == two_edits && doc.frame().state->workspace->page == Page::Tools,
       "A fresh Redo restores exactly one entry without leaving Tools");
 history_hand.redo = false; input.send();
 history_hand.undo = true; input.send();
 history_hand.undo = false; input.send();
 click(tab(3));
 // The card owns its release even if Redo rises on the same frame.
 aim(doc.frame().state->workspace->panel, history_card_tile(0));
 history_hand.tracked.trigger = 1; input.send();
 history_hand.tracked.trigger = 0; history_hand.redo = true; input.send(); input.send();
 check(doc.copy_scene().encode() == original && doc.frame().state->workspace->redo == 2,
       "A history card release keeps priority over a simultaneous controller shortcut");
 history_hand.redo = false; input.send();
 history_hand.redo = true; input.send();
 history_hand.redo = false; input.send();
 check(doc.copy_scene().encode() == edited && doc.frame().state->workspace->page == Page::History,
       "A new shortcut remains available after the panel gesture");
 click(tab(1));
 const auto radius = doc.frame().state->radius;
 click(slot(4));
 check(doc.frame().state->radius > radius && doc.copy_scene().encode() == edited,
       "The functions tray adjusts brush size without modifying the project");
 click(slot(2));
 doc.save_async(directory / "ordered.dsculpt").get();
 check(Scene::load(project).encode() == edited, "Tray Save goes through the ordered project writer");
 click(tab(0));
 aim(doc.frame().state->workspace->panel, tool_slot(1));
 input.f.hands[1].tracked.trigger = 1;
 input.send();
 check(!doc.frame().state->workspace && doc.frame().state->tool == Tool::Carve, "The tool tray selects Carve and returns to the scene");
 input.point(1,{-.16f,0,0},true);
 input.send(); input.send();
 check(!doc.frame().state->stroking && !doc.frame().state->native_pending && doc.copy_scene().encode() == edited,
       "A held tray trigger cannot leak into a stroke after dismissing the tray");
 input.f.hands[1].tracked.trigger = 0; input.send();
 input.f.hands[0].joystick = true; input.send();
 check(doc.frame().state->menu, "One neutral frame rearms ordinary controller input after dismissing the tray");
 input.f.hands[0].joystick = false; input.send();
 doc.cancel_spatial_menu();

 button(0, 1);
 check(doc.frame().state->workspace && doc.frame().state->workspace->owner == 0, "Grip and stick click reopen trays directly");
 click(tab(2));
 click(selection_control(SelectDirect));
 check(doc.frame().state->selection_mode && !doc.frame().state->hierarchy_open &&
       doc.frame().state->workspace && doc.frame().state->workspace->page == Page::Selection,
       "Direct Select keeps the mounted selection page and enables the shared picker");
 input.f.hands[0].tracked.valid = false; input.send();
 check(!doc.frame().state->workspace, "Losing the tray controller closes the workspace");
 input.f.hands[0].tracked.valid = true; input.send(); input.send(); button(0, 1);
 check(bool(doc.frame().state->workspace), "The tray can open again after neutral tracking returns");
 doc.rebase_space({});
 check(!doc.frame().state->workspace, "A change of tracking space dismisses controller UI");
 input.send(); input.send(); button(0, 1);
 check(bool(doc.frame().state->workspace), "A released controller can reopen the tray after rebasing");
 input.f.focused = false; input.send();
 check(!doc.frame().state->workspace && doc.copy_scene().encode() == edited,
       "Focus loss dismisses the tray and preserves accepted document state");
 doc.finish_spatial();
}

Scene texture_tray_scene(bool multiple) {
 Scene scene;
 const auto plane = face();
 scene.active().material.name = "Base";
 if (!multiple) {
   scene.active().mesh_active = true;
   scene.active().painted = std::make_shared<PaintedMesh>(plane, 64);
   return scene;
 }
 Mesh mesh;
 std::array<TextureSetInitialField, 8> fields;
 std::vector<TextureSetId> assignments;
 for (size_t i = 0; i < fields.size(); ++i) {
   auto &field = fields[i];
   field.resolution = 64;
   field.material.name = "Field " + std::to_string(i);
   const auto offset = uint32_t(mesh.positions.size());
   for (auto point : plane.positions) {
     point.x += .20f * float(i % 4);
     point.y += .20f * float(i / 4);
     mesh.positions.push_back(point);
   }
   mesh.normals.insert(mesh.normals.end(), plane.normals.begin(), plane.normals.end());
   mesh.uv.insert(mesh.uv.end(), plane.uv.begin(), plane.uv.end());
   for (auto index : plane.indices) mesh.indices.push_back(offset + index);
   assignments.insert(assignments.end(), 2, TextureSetId(i));
 }
 initialize_texture_sets(scene, scene.active().id, mesh, fields, assignments);
 return scene;
}

void texture_set_tray(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "texture-sets.dsculpt";
 texture_tray_scene(true).save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "The texture-set tray opens a native mesh with eight real sets");
 Controller input(doc);
 const auto open = [&] {
   input.f.hands[0].tracked.squeeze = 1; input.send();
   input.f.hands[0].joystick = true; input.send();
   input.f.hands[0].joystick = false; input.f.hands[0].tracked.squeeze = 0; input.send();
 };
 const auto aim = [&](Tile tile) {
   const auto state = doc.frame().state;
   if (!state->workspace) throw std::runtime_error("Expected a mounted texture-set tray");
   const auto panel = state->workspace->panel;
   const auto at = ob::transform(panel, {(tile.x + tile.width/2 - .5f) * .6f,
                                         (.5f - tile.y - tile.height/2) * .6f, .32f});
   input.f.hands[1].tracked.aim = {at, panel.orientation, 1};
 };
 const auto click = [&](Tile tile) { aim(tile); input.click(1); };
 const auto tray = [&] { return doc.frame().state->workspace.value().texture_sets; };
 const auto ready = [&] {
   if (!doc.wait_asset() || !doc.wait_mesh() || !doc.frame().state->error.empty())
     throw std::runtime_error("Texture-set worker: " + doc.frame().state->error);
 };
 open(); click(texture_sets_tab);
 check(doc.frame().state->workspace->page == Page::TextureSets && tray().count == 6 && tray().pages == 2,
       "The mounted selector shows six named choices and a second page");
 check(!tray().controls[2].enabled && !tray().controls[3].enabled,
       "Membership operations require a face selection");
 click(projection_page_tile(true));
 check(tray().page == 1 && tray().count == 2, "Next page exposes the remaining stable set IDs");
 aim(texture_set_tile(1));
 input.f.hands[1].tracked.trigger = 1; input.send();
 check(tray().press && tray().press->set == 7, "The press captures the named field before release");
 aim(texture_set_tile(0));
 input.f.hands[1].tracked.trigger = 0; input.send();
 check(!tray().press && tray().active == 0, "Releasing on another set cancels the queued choice");
 aim(texture_set_tile(1));
 input.f.hands[1].tracked.trigger = 1; input.send();
 doc.edit_scene("Rename tray mesh", [](Scene &scene, const auto &) { scene.active().name = "Renamed mesh"; });
 ready();
 input.f.hands[1].tracked.trigger = 0; input.send();
 check(!tray().press && tray().active == 0, "An intervening document revision invalidates the pressed set card");
 click(texture_set_tile(1)); ready();
 check(tray().active == 7 && doc.copy_scene().active().texture_sets->active() == 7,
       "A valid release selects the exact field through the native worker");
 const auto selected = doc.copy_scene().encode();
 click(texture_set_control_tile(0));
 check(tray().picking && doc.frame().state->texture_face_select && doc.frame().state->texture_faces.empty(),
       "Pick faces stays mounted and its trigger does not hit the mesh behind the tray");
 click(tab(0));
 check(doc.frame().state->workspace->page == Page::TextureSets,
       "Paint shortcuts remain disabled during face picking");
 input.point(1, {.03f,-.03f,0}, false); input.click(1);
 check(doc.frame().state->texture_faces == std::vector<uint64_t>{1} && tray().controls[2].enabled &&
       tray().controls[3].enabled && doc.copy_scene().encode() == selected,
       "Pointing off the tray picks the visible logical face and leaves paint unchanged");
 input.f.hands[1].tracked.trigger = 1; input.send(); input.send();
 check(doc.frame().state->texture_faces.empty() && !tray().controls[2].enabled,
       "A second press toggles the face once while a held trigger leaves it alone");
 input.f.hands[1].tracked.trigger = 0; input.send(); input.click(1);
 {
   HoldAuthoringWorker hold(AuthoringWork::CreateTextureSet);
   click(texture_set_control_tile(2)); hold.wait_for_worker();
   click(close_tab);
   input.mount(1);
   check(tray().membership_busy && tray().active == 7 && tray().page == 1 && tray().picking,
         "The Tools texture tray follows its pending create and face draft to the other hand");
   click(close_tab);
 }
 ready();
 check(!doc.frame().state->workspace, "Creating a field can finish with the Tools tray closed");
 input.mount(0);
 const auto forked = doc.copy_scene();
 check(!tray().membership_busy && tray().active == 8 && tray().page == 1 &&
       forked.active().texture_sets->triangle_sets()[0] == 8 &&
       forked.active().texture_sets->triangle_sets()[1] == 0,
       "Reopening Texture Sets focuses the new authored set and preserves the exact membership");
 click(texture_set_tile(1)); ready();
 check(tray().active == 7 && tray().controls[3].enabled,
       "Existing face choices can be reassigned to another directly selected field");
 const auto before_assign = doc.copy_scene().encode();
 click(texture_set_control_tile(3)); ready();
 const auto assigned = doc.copy_scene();
 check(assigned.active().texture_sets->triangle_sets()[0] == 7 &&
       assigned.active().texture_sets->triangle_sets()[1] == 0,
       "Assign sends only selected membership to the active field");
 if (tray().picking) click(texture_set_control_tile(0));
 click(tab(3)); click(history_node(0));
 check(doc.copy_scene().encode() == before_assign, "History Undo restores the exact former field and geometry");
 click(history_node(2));
 check(doc.copy_scene().encode() == assigned.encode(), "History Redo restores the exact assigned membership");
 click(tab(1)); click(slot(2)); doc.save_async(directory / "ordered.dsculpt").get();
 check(Scene::load(project).encode() == assigned.encode(), "Mounted Save writes the accepted material assignments");
 click(tab(0)); click(texture_sets_tab);
 check(tray().controls[5].enabled, "The active native field exposes its real resolution control");
 click(texture_set_control_tile(5));
 check(!doc.frame().state->workspace && doc.frame().state->controls.parameter == VrParameter::TextureResolution,
       "The mounted resolution shortcut opens the shared scalar control");
 doc.cancel_spatial_menu(); input.send(); input.send();
 check(doc.copy_scene().encode() == assigned.encode(), "Cancelling texture resolution leaves the native fields exact");
 open(); click(texture_sets_tab); click(texture_set_control_tile(0));
 input.point(1, {.03f,-.03f,0}, false); input.click(1);
 if (doc.frame().state->texture_faces.empty()) input.click(1);
 check(!doc.frame().state->texture_faces.empty(), "The reopened picker can select an assigned face");
 click(texture_set_control_tile(1));
 check(doc.frame().state->texture_faces.empty() && tray().picking && !tray().controls[3].enabled,
       "Clear faces clears the draft immediately while keeping the picker active");
 input.f.hands[0].tracked.valid = false; input.send();
 check(!doc.frame().state->workspace && !doc.frame().state->texture_face_select,
       "Tracking loss releases the tray-owned face mode");
 doc.finish_spatial();
}

Scene material_node_scene(bool wide_stroke = false) {
 auto scene = texture_tray_scene(true);
 const auto primary = scene.active().id;
 scene.active().name = "Painted parts";
 edit_texture_set(scene, primary, 7, [wide_stroke](PaintedMesh &paint, Material &material) {
   paint.add_layer("Accent");
   PaintSettings ink;
   ink.front_only = false;
   ink.color = {.1f,.8f,.3f,1};
   Brush brush;
   brush.from = brush.to = {.6f,.2f,0};
   brush.normal = {0,0,1};
   // The resizing fixture covers the whole field with radial paint that can
   // meet the native reconstruction bound at the larger grid.
   brush.radius = wide_stroke ? .5f : .1f;
   paint.begin_stroke();
   paint.stamp(brush, ink);
   material.roughness = .4f;
   if (!paint.end_stroke()) throw std::runtime_error("Expected real paint on material field");
   return true;
 });
 auto reference = texture_tray_scene(true);
 edit_texture_set(reference, reference.active().id, 7, [](PaintedMesh &paint, Material &) {
   paint.add_layer("Reference ink");
   return true;
 });
 const auto id = scene.add("Locked materials", Volume{}, {{1.3f,0,0},{},1});
 auto &locked = scene.object(id);
 locked.material = reference.active().material;
 locked.painted = reference.active().painted;
 locked.texture_sets = reference.active().texture_sets;
 locked.mesh_active = locked.locked = true;
 scene.select(primary);
 return scene;
}

Scene material_membership_result() {
 auto scene = material_node_scene();
 const auto object = scene.active().id;
 const std::array<uint64_t, 1> faces{1};
 if (!select_texture_set(scene, object, 7) || !assign_texture_set_faces(scene, object, 7, faces))
   throw std::runtime_error("Expected the first face to join Field 7");
 return scene;
}

Scene paint_layer_handoff_source() {
 auto scene = material_node_scene();
 if (!select_texture_set(scene, scene.active().id, 7))
   throw std::runtime_error("Expected a separate paint field for the handoff");
 return scene;
}

void spatial_paint_layer_handoff(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "layers.dsculpt";
 const auto original = paint_layer_handoff_source();
 const auto object = original.active().id;
 constexpr TextureSetId field = 7;
 const auto source = original.encode();
 const auto accent = active_texture_set(original.active()).painted->active_layer();
 original.save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "A painted mesh with an independent texture field opens");
 Controller input(doc);
 size_t pointer = 1;
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 const auto aim = [&](Tile tile) { input.aim_tray(pointer, tile); };
 const auto click = [&](Tile tile) { aim(tile); input.click(pointer); };
 const auto tool = [&](std::string_view label) {
   const auto state = view();
   for (size_t i = 0; i < state.tool_count; ++i) {
     if (state.tool_controls[i].label != label) continue;
     check(state.tool_controls[i].enabled, "The requested paint layer control is available");
     click(tool_slot(i));
     return;
   }
   throw std::runtime_error("Missing paint layer control " + std::string(label));
 };
 const auto pending = [&](size_t owner) {
   const auto state = doc.frame().state;
   return state->workspace && state->workspace->owner == owner && state->workspace->page == Page::Tools &&
       state->workspace->tools_busy && state->workspace->paint_target == PaintBrushTarget{object, field, accent} &&
       state->can_save_after_asset && state->can_cancel_asset;
 };
 input.mount(0);
 click(tab(size_t(Page::Nodes))); click(node_paint_tile);
 check(view().page == Page::Tools && view().paint_target == PaintBrushTarget{object, field, accent} &&
       view().tool_context.find("Field 7 / Accent") != std::string::npos, "Nodes arms the actual material field and its painted layer");
 const auto rejected_path = directory / "cancelled.dsculpt";
 std::future<void> rejected_save;
 {
   HoldAuthoringWorker hold(AuthoringWork::EditTextureSet);
   tool("Add paint layer"); hold.wait_for_worker();
   check(pending(0) && doc.copy_scene().encode() == source, "A confirmed Add shows progress and leaves accepted paint intact");
   auto &lost = input.f.hands[0].tracked;
   lost.valid = lost.aimValid = false; lost.trigger = 1; input.send();
   check(!doc.frame().state->workspace, "Grip tracking loss parks the layer work");
   input.mount(1); pointer = 0;
   check(pending(1), "The remaining hand recovers Add with both progress controls");
   aim(asset_tray_cancel_tile); lost.valid = lost.aimValid = true; input.send();
   lost.trigger = 0; input.send();
   check(pending(1) && !doc.asset_status().cancelling, "The returning hand must release a held trigger before cancelling");
   click(asset_tray_save_tile);
   rejected_save = doc.save_async(rejected_path);
   click(asset_tray_cancel_tile);
   check(doc.asset_status().cancelling, "Cancel work targets the recovered layer job");
 }
 check(rejects([&] { rejected_save.get(); }) && !std::filesystem::exists(rejected_path) && doc.wait_asset() &&
       Scene::load(project).encode() == source && doc.copy_scene().encode() == source &&
       view().paint_target == PaintBrushTarget{object, field, accent}, "Cancelling Add also cancels its saves and restores the same paint brush");
 input.send();
 {
   HoldAuthoringWorker hold(AuthoringWork::EditTextureSet);
   tool("Add paint layer"); hold.wait_for_worker();
   doc.cancel_spatial_menu(); input.send();
   input.mount(0); pointer = 1;
   check(pending(0), "Escape also lets the other hand recover Add");
   click(asset_tray_save_tile); click(close_tab);
 }
 check(doc.wait_asset() && doc.wait_mesh() && !doc.frame().state->workspace,
       "Accepted Add publishes with Tools closed");
 input.mount(1); pointer = 0;
 const auto added = doc.copy_scene();
 const auto added_paint = active_texture_set(added.active()).painted;
 const auto new_layer = added_paint->active_layer();
 check(view().page == Page::Tools && view().paint_target == PaintBrushTarget{object, field, new_layer} &&
       new_layer != accent && added_paint->layers().size() == 3 && view().previous_edit == Edit::AddPaintLayer,
       "Remounting after Add arms the accepted layer and History names the operation");
 auto expected = original;
 edit_texture_set(expected, object, field, [](PaintedMesh &paint, Material &) {
   paint.add_layer("Paint 3");
   return true;
 });
 const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
 while (doc.frame().state->dirty && std::chrono::steady_clock::now() < deadline)
   std::this_thread::sleep_for(std::chrono::milliseconds(10));
 check(added.encode() == expected.encode() && Scene::load(project).encode() == expected.encode(),
       "Ordered Save writes only the intended layer addition with all existing paint and fields intact");
 tool("Next paint layer");
 check(doc.wait_asset() && doc.wait_mesh() && !view().tools_busy && view().paint_target &&
       view().paint_target->layer == added_paint->layers().front().id && view().previous_edit == Edit::SelectLayer,
       "Next updates the armed layer of the same field on completion");
 const auto before_hiding = doc.copy_scene().encode();
 input.send();
 tool("Layer visible");
 check(doc.wait_asset() && doc.wait_mesh() && !view().paint_target && !view().paint_available &&
       view().previous_edit == Edit::PaintLayerVisibility, "Hiding the active layer disarms the brush and records the visibility edit");
 input.send();
 check(doc.undo() && doc.copy_scene().encode() == before_hiding && view().paint_available && !view().paint_target,
       "Undo makes the layer editable again and waits for explicit arming");
 click(paint_with_tray_tile); click(close_tab);
 TextureSetEdit select;
 select.action = TextureSetAction::Select;
 select.set = 0;
 doc.edit_texture_set(select);
 check(doc.wait_asset() && doc.wait_mesh(), "A material-field change can finish while Tools is closed");
 input.mount(0);
 check(view().page == Page::Tools && !view().paint_target && doc.frame().state->active_texture_set == 0,
       "Reopening on a different material field disarms the original brush");
 doc.finish_spatial();
}

void spatial_material_membership(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "material-membership.dsculpt";
 const auto source = material_node_scene();
 source.save(project);
 Document doc;
 doc.open(project);
 const auto ready = [&] {
   if (!doc.wait_asset() || !doc.wait_mesh() || !doc.frame().state->error.empty())
     throw std::runtime_error("Material membership worker: " + doc.frame().state->error);
 };
 ready();
 Controller input(doc);
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 const auto aim = [&](Tile tile) {
   const auto panel = view().panel;
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(tile.x + tile.width/2 - .5f) * .6f,
       (.5f - tile.y - tile.height/2) * .6f, .32f}), panel.orientation, 1};
 };
 const auto click = [&](Tile tile) { aim(tile); input.click(1); };
 const auto trigger = [&](bool down) { input.f.hands[1].tracked.trigger = down ? 1.f : 0.f; input.send(); };
 const auto pick = [&] { input.point(1, {.03f,-.03f,0}, false); input.click(1); };
 const auto focused = [&](TextureSetId field) {
   const auto current = view();
   return current.page == Page::Materials && current.object_nodes.page == 1 &&
       current.object_nodes.active == field && current.object_nodes.object == source.active().id;
 };
 auto &hand = input.f.hands[0];
 hand.tracked.squeeze = 1; input.send();
 hand.joystick = true; input.send();
 hand.joystick = false; hand.tracked.squeeze = 0; input.send();
 click(tab(4)); click(materials_tab); click(projection_page_tile(true)); click(object_node_tile(1)); ready();
 const auto base = doc.copy_scene().encode();
 check(focused(7), "Materials opens the paged painted destination field");
 click(material_faces_tile); pick();
 check(view().page == Page::TextureSets && doc.frame().state->texture_faces == std::vector<uint64_t>{1},
       "The mounted picker stages one real logical face from the material graph");
 const auto assign = texture_set_control_tile(3);
 const auto create = texture_set_control_tile(2);
 aim(create); trigger(true);
 check(view().texture_sets.press && view().texture_sets.press->faces && !doc.frame().state->asset_busy &&
       doc.copy_scene().encode() == base, "A held membership command does not edit or enqueue work");
 aim(assign); trigger(false);
 check(!view().texture_sets.press && doc.copy_scene().encode() == base,
       "Releasing over a different membership command preserves the staged faces and paint");
 aim(assign); trigger(true);
 doc.texture_set_action(SpatialCommand::TextureClearFaces);
 trigger(false);
 check(!view().texture_sets.press && doc.frame().state->texture_faces.empty() && doc.copy_scene().encode() == base,
       "A changed face draft invalidates an already armed membership command");
 pick(); aim(assign); trigger(true);
 input.f.hands[1].tracked.valid = false; input.send();
 input.f.hands[1].tracked.valid = true; trigger(false);
 check(!view().texture_sets.press && doc.frame().state->texture_faces == std::vector<uint64_t>{1} &&
       doc.copy_scene().encode() == base, "Losing the pointing hand cancels the command and retains the picker draft");
 aim(assign); trigger(true);
 input.f.hands[0].joystick = true; input.send();
 input.f.hands[0].joystick = false; trigger(false);
 check(!doc.frame().state->workspace && !doc.frame().state->texture_face_select &&
       doc.frame().state->texture_faces.empty() && doc.copy_scene().encode() == base,
       "Closing while holding Assign parks the faces and discards the unfinished press");
 input.mount(1);
 check(view().owner == 1 && view().page == Page::TextureSets && view().texture_sets.picking &&
       !view().texture_sets.press && doc.frame().state->texture_faces == std::vector<uint64_t>{1},
       "The other controller recovers the exact staged face with a fresh press state");

 const auto rejected_path = directory / "cancelled-membership.dsculpt";
 std::future<void> rejected_save;
 {
   HoldAuthoringWorker hold(AuthoringWork::AssignMaterialFaces);
   click(assign); hold.wait_for_worker();
   check(view().texture_sets.membership_busy && doc.frame().state->can_save_after_asset,
         "The exact repack offers Cancel work and Save when ready");
   click(close_tab); input.mount(0);
   check(view().owner == 0 && view().texture_sets.membership_busy && view().texture_sets.active == 7 &&
         view().texture_sets.page == 1 && doc.frame().state->texture_faces == std::vector<uint64_t>{1},
         "Closing and remounting keeps the pending assignment, destination and highlighted face");
   click(asset_tray_save_tile);
   rejected_save = doc.save_async(rejected_path);
   click(asset_tray_cancel_tile);
   check(doc.asset_status().cancelling, "Cancel stops the current membership repack");
 }
 check(rejects([&] { rejected_save.get(); }) && !std::filesystem::exists(rejected_path),
       "Cancelling a repack rejects its dependent Save");
 ready();
 check(view().page == Page::TextureSets && view().texture_sets.picking &&
       doc.frame().state->texture_faces == std::vector<uint64_t>{1} && doc.copy_scene().encode() == base &&
       Scene::load(project).encode() == source.encode(), "Cancellation preserves the exact draft, scene and original file");
 {
   HoldAuthoringWorker hold(AuthoringWork::AssignMaterialFaces);
   click(assign); hold.wait_for_worker();
   input.f.hands[0].tracked.valid = false;
   input.f.hands[0].tracked.trigger = 1;
   input.send();
   check(!doc.frame().state->workspace && !doc.frame().state->texture_face_select,
         "Losing the holding controller parks the accepted assignment");
   input.mount(1);
   check(view().owner == 1 && view().texture_sets.membership_busy && doc.frame().state->can_save_after_asset,
         "The remaining controller recovers the accepted assignment and its Save control");
   input.aim_tray(0, asset_tray_cancel_tile);
   input.f.hands[0].tracked.valid = true; input.send();
   input.f.hands[0].tracked.trigger = 0; input.send();
   check(view().texture_sets.membership_busy && !doc.asset_status().cancelling,
         "Reacquiring a held trigger over Cancel does not cancel the assignment");
   click(asset_tray_save_tile);
   check(Scene::load(project).encode() == source.encode(), "The queued Save leaves the original archive intact during the repack");
   click(close_tab);
 }
 ready();
 check(!doc.frame().state->workspace, "Finishing the assignment keeps the parked tray closed");
 input.mount(0);
 for (size_t i = 0; i < 1000 && doc.frame().state->dirty; ++i)
   std::this_thread::sleep_for(std::chrono::milliseconds(2));
 const auto expected = material_membership_result().encode();
 check(focused(7) && !doc.frame().state->texture_face_select && view().previous_edit == Edit::AssignMaterialFaces,
       "The accepted assignment opens Field 7 in Materials and records a named history entry");
 check(!doc.frame().state->dirty && doc.copy_scene().encode() == expected && Scene::load(project).encode() == expected,
       "Ordered Save and in-memory project exactly match the native paint and membership result");
 input.send();
 click(node_document_tile(Page::Materials, 0));
 check(focused(7) && doc.copy_scene().encode() == base, "Undo in Materials restores the exact former membership and paint");
 click(node_document_tile(Page::Materials, 1));
 check(focused(7) && doc.copy_scene().encode() == expected, "Redo in Materials restores the exact accepted field");
 click(material_faces_tile); pick(); click(create); ready();
 check(focused(8) && view().previous_edit == Edit::CreateTextureSet &&
       doc.copy_scene().active().texture_sets->triangle_sets()[0] == 8,
       "Creating a field from Materials focuses the new authored field on its page");
 click(material_faces_tile); pick(); click(close_tab);
 doc.object_visibility(source.objects().back().id, false);
 input.mount(1);
 check(view().page == Page::Materials && !doc.frame().state->texture_face_select &&
       doc.frame().state->texture_faces.empty(),
       "An intervening scene edit discards the parked face draft before remounting");
 doc.finish_spatial();
 std::cout << "material-membership checks " << checks << '\n';
}

spatial_workspace::HistoryCard displayed_history_card(const Document &doc, int steps);

void spatial_material_nodes(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "material-nodes.dsculpt";
 const auto source = material_node_scene(true);
 const auto primary = source.active().id, reference = source.objects().back().id;
 source.save(project);
 Document doc;
 doc.open(project);
 const auto ready = [&] {
   if (!doc.wait_asset() || !doc.wait_mesh() || !doc.frame().state->error.empty())
     throw std::runtime_error("Material worker: " + doc.frame().state->error);
 };
 ready();
 Controller input(doc);
 const auto point = [&](CanvasTransform panel, float u, float v) {
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(u-.5f)*.6f,(.5f-v)*.6f,.32f}), panel.orientation, 1};
 };
 const auto aim = [&](Tile tile) {
   const auto state = doc.frame().state;
   if (!state->workspace) throw std::runtime_error("Expected a mounted material graph");
   point(state->workspace->panel, tile.x + tile.width/2, tile.y + tile.height/2);
 };
 const auto click = [&](Tile tile) { aim(tile); input.click(1); };
 const auto mount = [&](size_t owner = 0) {
   auto &hand = input.f.hands[owner];
   hand.tracked.squeeze = 1; input.send();
   hand.joystick = true; input.send();
   hand.joystick = false; hand.tracked.squeeze = 0; input.send();
 };
 const auto nodes = [&] { return doc.frame().state->workspace.value().object_nodes; };
 const auto choose = [&](size_t row) { click(object_node_tile(row)); };
 const auto control = [&](size_t row) { click(object_node_control_tile(Page::Materials, row)); };
 mount(); click(tab(4)); click(materials_tab);
 check(doc.frame().state->workspace->page == Page::Materials && nodes().pages == 2 &&
       nodes().object == primary && nodes().nodes[0].detail == "PBR / 64 px",
       "The selected mesh opens the native material fields with their model and resolution");
 click(projection_page_tile(true));
 check(nodes().nodes[1].id == 7 && nodes().nodes[1].name == "Field 7",
       "The second page contains the real named material slots");
 aim(object_node_tile(1)); input.f.hands[1].tracked.trigger = 1; input.send();
 aim(object_node_tile(0)); input.f.hands[1].tracked.trigger = 0; input.send();
 check(nodes().active == 0, "Off-card release cancels field selection");
 aim(object_node_tile(1)); input.f.hands[1].tracked.trigger = 1; input.send();
 doc.object_visibility(reference, false);
 input.f.hands[1].tracked.trigger = 0; input.send();
 check(!nodes().press && nodes().active == 0, "An intervening edit rejects the pressed material card");
 doc.object_visibility(reference, true);
 choose(1); ready();
 const auto selected = doc.copy_scene();
 check(nodes().active == 7 && selected.active().texture_sets->active() == 7 &&
       nodes().material.find("2 triangles") != std::string::npos, "Releasing on the field sets the native paint target");
 click(material_layers_tile);
 check(doc.frame().state->workspace->page == Page::Layers && nodes().field == 7 &&
       nodes().nodes[1].name == "Accent", "Paint layers opens the selected material's own stack");
 click(material_layers_tile);
 check(doc.frame().state->workspace->page == Page::Materials && nodes().page == 1 && nodes().active == 7,
       "Returning to Materials keeps the chosen field in view");
 click(tab(size_t(Page::History))); click(history_return_tile);
 check(doc.frame().state->workspace->page == Page::Materials && nodes().page == 1 && nodes().active == 7 &&
       doc.copy_scene().encode() == selected.encode(), "History returns to the same material field without editing it");
 control(2);
 check(doc.frame().state->controls.parameter == VrParameter::Roughness &&
       doc.frame().state->controls.title.find("Field 7") != std::string::npos &&
       doc.frame().state->controls.value[0] == .4f, "Roughness opens the shared control for the named field");
 const auto slider = [&](float u, float v) { point(doc.frame().state->panel, u/640.f, v/640.f); input.click(1); };
 slider(415, 300);
 check(doc.copy_scene().encode() == selected.encode(), "The pending slider value preserves accepted paint and material");
 slider(160, 609); input.send();
 check(doc.frame().state->workspace && doc.frame().state->workspace->page == Page::Materials &&
       nodes().page == 1 && nodes().active == 7 &&
       doc.copy_scene().encode() == selected.encode(),
       "Cancel returns to the same material page and leaves the project exact");
 control(2);
 slider(415, 300);
 input.f.hands[0].tracked.trigger = 1; input.send();
 slider(470, 609); ready(); input.send();
 check(!doc.frame().state->workspace && !doc.frame().state->menu &&
       doc.frame().state->controls.parameter == VrParameter::None,
       "The accepted control waits for the other trigger before remounting");
 input.f.hands[0].tracked.trigger = 0; input.send();
 check(doc.frame().state->workspace && doc.frame().state->workspace->page == Page::Materials &&
       nodes().page == 1 && nodes().active == 7,
       "The material worker returns to the same paged field after release");
 const auto edited = doc.copy_scene();
 const auto roughness = edited.active().texture_sets->at(7).material.roughness;
 auto expected = selected;
 edit_texture_set(expected, primary, 7, [&](PaintedMesh &, Material &material) { material.roughness = roughness; return true; });
 check(std::abs(roughness - .75f) < 1e-5f && edited.encode() == expected.encode(),
       "Apply changes just the selected material's roughness and retains every paint field");
 click(node_document_tile(Page::Materials, 0));
 check(doc.copy_scene().encode() == selected.encode() && nodes().active == 7 && nodes().page == 1,
       "Undo in Materials restores the edited field without leaving its page");
 click(node_document_tile(Page::Materials, 1));
 check(doc.copy_scene().encode() == edited.encode() && doc.frame().state->workspace->page == Page::Materials && nodes().active == 7,
       "Redo in Materials restores the exact field and keeps it focused");
 click(tab(size_t(Page::History)));
 check(displayed_history_card(doc, -1).edit == Edit::MaterialProperties &&
       displayed_history_card(doc, -1).target.field == "Field 7", "History names the material edit and its field");
 click(history_return_tile);
 doc.save_async(project).get();
 const auto resize = [&] {
   control(4);
   check(doc.frame().state->controls.parameter == VrParameter::TextureResolution, "The selected field opens its paint resolution control");
   slider(184, 300);
   slider(470, 609);
 };
 const auto pending_resize = [&](size_t page) {
   const auto state = doc.frame().state;
   return state->workspace && state->workspace->page == Page::Materials && nodes().edit_busy &&
       nodes().active == 7 && nodes().page == page && state->can_save_after_asset && state->can_cancel_asset;
 };
 {
   HoldAuthoringWorker hold(AuthoringWork::ResizeTextureSet);
   resize(); hold.wait_for_worker();
   check(pending_resize(1) && doc.copy_scene().encode() == edited.encode(),
         "A pending resize keeps the selected material and worker controls mounted");
   click(close_tab);
   check(!doc.frame().state->workspace, "Close parks the material worker and hides its tray");
   input.mount(1);
   check(pending_resize(1) && doc.frame().state->workspace->owner == 1 && !nodes().press,
         "Reopening Materials restores Field 7 and its work controls with fresh input");
   click(asset_tray_save_tile); click(asset_tray_cancel_tile);
   check(doc.asset_status().cancelling && !doc.frame().state->can_save_after_asset,
         "Cancelling the material worker retires its queued Save");
 }
 ready();
 check(nodes().active == 7 && !nodes().edit_busy && doc.copy_scene().encode() == edited.encode() &&
       Scene::load(project).encode() == edited.encode(), "Cancelled resize preserves the field, its paint, and its saved archive");
 click(projection_page_tile(false));
 {
   HoldAuthoringWorker hold(AuthoringWork::ResizeTextureSet);
   resize(); hold.wait_for_worker(); mount(0);
   check(pending_resize(0) && doc.frame().state->workspace->owner == 0,
         "The other controller inherits the pending field edit, browsed page, and ordered Save");
   click(asset_tray_save_tile);
   check(Scene::load(project).encode() == edited.encode(), "Ordered material Save waits for the accepted resize");
   click(close_tab);
 }
 ready();
 check(!doc.frame().state->workspace, "Completing the parked resize keeps the tray closed");
 input.mount(1);
 check(nodes().active == 7 && nodes().page == 0 && !nodes().edit_busy,
       "Reopening after completion preserves the browsed page even with the edited field off-page");
 click(projection_page_tile(true));
 for (size_t i = 0; i < 1000 && doc.frame().state->dirty; ++i)
   std::this_thread::sleep_for(std::chrono::milliseconds(2));
 auto resized = edited;
 check(resample_texture_set(resized, primary, 7, TextureSetResolutionOptions{128}).changed &&
       !doc.frame().state->dirty && doc.copy_scene().encode() == resized.encode() &&
       Scene::load(project).encode() == resized.encode(), "Save writes the exact selected field resize and preserves other fields");
 mount(0); click(tab(size_t(Page::History)));
 check(displayed_history_card(doc, -1).edit == Edit::PaintResolution && displayed_history_card(doc, 0).target.field == "Field 7",
       "History names the accepted paint resize and its field");
 click(history_return_tile); click(node_document_tile(Page::Materials, 0));
 check(doc.copy_scene().encode() == edited.encode() && nodes().active == 7 && nodes().page == 1,
       "Undo restores the original grid and keeps the selected material page");
 TextureSetEdit inactive;
 inactive.action = TextureSetAction::Material;
 inactive.set = 6;
 inactive.material = edited.active().texture_sets->at(6).material;
 inactive.material.roughness = .83f;
 doc.edit_texture_set(inactive); ready();
 click(tab(size_t(Page::History)));
 check(displayed_history_card(doc, -1).target.field == "Field 6" && displayed_history_card(doc, 0).target.field == "Field 6" &&
       doc.copy_scene().active().texture_sets->active() == 7, "History identifies the edited field when another field stays selected");
 click(history_return_tile); click(node_document_tile(Page::Materials, 0));
 check(doc.copy_scene().encode() == edited.encode(), "Undo restores the exact material on the unselected field");
 click(material_faces_tile);
 check(doc.frame().state->workspace->page == Page::TextureSets && doc.frame().state->texture_face_select,
       "Edit faces opens the existing native face picker");
 input.point(1, {.03f,-.03f,0}, false); input.click(1);
 check(doc.frame().state->texture_faces == std::vector<uint64_t>{1}, "The linked picker selects the actual logical face");
 click(texture_set_control_tile(1)); click(texture_set_control_tile(0));
 check(doc.frame().state->workspace->page == Page::Materials && !doc.frame().state->texture_face_select &&
       nodes().active == 7 && doc.copy_scene().encode() == edited.encode(),
       "Done picking returns to the same material and leaves its accepted content intact");
 control(5); ready();
 const auto converted = doc.copy_scene();
 check(converted.active().texture_sets->at(7).material_bindings && nodes().nodes[1].detail == "MToon / 64 px" &&
       !nodes().controls[5].enabled && converted.active().texture_sets->at(7).painted->has_paint_data(),
       "Use MToon converts the selected field and reflects its native shader while retaining paint");
 click(tab(4));
 const auto state = doc.frame().state;
 const auto &graph = state->workspace->graph;
 const auto ref = std::ranges::find(graph.nodes, NodeKey{reference, false}, &Node::key);
 if (ref == graph.nodes.end()) throw std::runtime_error("Expected the locked reference card");
 click(node_tile(graph, *ref)); click(materials_tab);
 check(!nodes().editable && !nodes().can_activate && !nodes().can_edit_faces && nodes().object == reference,
       "A locked mesh exposes its material cards without editing controls");
 click(projection_page_tile(true)); choose(1); click(material_layers_tile);
 check(nodes().field == 7 && nodes().nodes[1].name == "Reference ink" && !nodes().editable &&
       doc.copy_scene().encode() == converted.encode(), "Inspecting a locked field opens its own layers without retargeting the scene");
 const auto inspected_layer = nodes().nodes[0];
 check(nodes().active != inspected_layer.id, "The locked field initially shows its authored active layer");
 choose(0);
 check(nodes().active == inspected_layer.id && nodes().inspected_name == inspected_layer.name &&
       !nodes().can_brush_layer && !nodes().can_delete && nodes().rename_name.empty() &&
       doc.copy_scene().encode() == converted.encode(), "A local paint-layer inspection preserves the locked field and its active layer");
 click(material_layers_tile); choose(0); click(material_layers_tile);
 check(nodes().field == 6 && nodes().inspected_name.empty() && doc.copy_scene().encode() == converted.encode(),
       "A different field does not inherit the inspection even if it reuses the same layer ID");
 click(material_layers_tile); choose(1); click(material_layers_tile);
 check(nodes().field == 7 && nodes().inspected_name == inspected_layer.name,
       "The original field retains the inspection when reopened");
 click(node_document_tile(Page::Layers, 2)); doc.save_async(directory / "ordered.dsculpt").get();
 check(Scene::load(project).encode() == converted.encode() && doc.frame().state->workspace->page == Page::Layers &&
       nodes().object == reference && !nodes().editable, "Save in Layers writes the project without redirecting the locked inspector");
 click(close_tab); mount();
 check(doc.frame().state->workspace->page == Page::Layers && nodes().object == reference &&
       nodes().field == 7 && nodes().nodes[1].name == "Reference ink" && !nodes().editable &&
       nodes().active == inspected_layer.id && nodes().inspected_name == inspected_layer.name &&
       doc.copy_scene().encode() == converted.encode(),
       "Reopening Layers keeps the inspected field of a locked mesh without changing the editable object");
 click(tab(4));
 const auto scene_after_save = doc.frame().state;
 const auto &after_save_graph = scene_after_save->workspace->graph;
 const auto editable = std::ranges::find(after_save_graph.nodes, NodeKey{primary, false}, &Node::key);
 if (editable == after_save_graph.nodes.end()) throw std::runtime_error("Expected the editable material card");
 click(node_tile(after_save_graph, *editable)); click(materials_tab); control(2);
 input.f.hands[0].tracked.valid = false; input.send();
 slider(160, 609);
 input.f.hands[0].tracked.valid = true; input.send(); input.send();
 check(!doc.frame().state->workspace && doc.copy_scene().encode() == converted.encode(),
       "Losing the tray hand while the other hand edits retires the return point");
 doc.cancel_spatial_menu(); input.send(); input.send();
 mount(); click(tab(4)); click(materials_tab); control(2);
 doc.replace(source); input.send(); input.send();
 check(!doc.frame().state->workspace && doc.frame().state->controls.parameter == VrParameter::None &&
       doc.copy_scene().encode() == source.encode(), "Replacing the document retires its suspended tray");
 doc.finish_spatial();
}

const Vec3 layer_node_detail{.28f, 0, 0};
Scene layer_node_scene() {
 auto scene = texture_tray_scene(true);
 const auto material_mesh = scene.active().id;
 scene.active().name = "Layered material";
 select_texture_set(scene, material_mesh, 1);
 edit_texture_set(scene, material_mesh, 1, [](PaintedMesh &paint, Material &) {
   const auto base = paint.active_layer();
   paint.add_layer("Ink");
   paint.add_layer("Highlights");
   paint.select_layer(base);
   return true;
 });
 Volume clay(.04f);
 Brush brush; brush.radius = .12f;
 clay.begin_stroke(); clay.stamp(brush); clay.end_stroke();
 const auto base = clay.active_layer();
 for (size_t i = 2; i <= 9; ++i) clay.add_layer("Sculpt " + std::to_string(i));
 clay.select_layer(clay.layers()[7].id);
 brush.radius = .1f;
 brush.from = brush.to = layer_node_detail;
 clay.begin_stroke(); clay.stamp(brush); clay.end_stroke();
 clay.select_layer(base);
 const auto sculpt = scene.add("Layered sculpt", std::move(clay), {{-.35f, 0, 0}, {}, 1});
 const auto ordinary = scene.add("Plain paint", Volume{}, {{.9f, 0, 0}, {}, 1});
 auto paint = std::make_shared<PaintedMesh>(face(), 64);
 const auto start = paint->active_layer();
 paint->add_layer("Plain overlay");
 paint->select_layer(start);
 scene.object(ordinary).painted = std::move(paint);
 scene.object(ordinary).mesh_active = true;
 const auto locked = scene.add("Locked sculpt", Volume{}, {{-1.0f, 0, 0}, {}, 1});
 scene.object(locked).locked = true;
 scene.select(sculpt);
 return scene;
}

void spatial_layer_nodes(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 auto source = layer_node_scene();
 const auto sculpt = source.active().id, split = source.objects()[0].id, plain = source.objects()[2].id;
 auto &clay = *source.active().volume;
 const auto original_layer = clay.active_layer();
 auto &plain_paint = *source.object(plain).painted;
 const auto plain_base = plain_paint.active_layer();
 plain_paint.select_layer(plain_paint.layers().back().id);
 Brush brush;
 brush.radius = .06f;
 PaintSettings ink;
 ink.color = {.15f, .55f, .85f, 1};
 ink.front_only = false;
 plain_paint.begin_stroke(); plain_paint.stamp(brush, ink);
 if (!plain_paint.end_stroke()) throw std::runtime_error("Unable to paint the standalone overlay fixture");
 plain_paint.select_layer(plain_base);
 std::filesystem::create_directories(directory);
 const auto project = directory / "layer-nodes.dsculpt";
 source.save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "The layer graph opens a project with native sculpt and painted meshes");
 Controller input(doc);
 const auto mount = [&] {
   auto &hand = input.f.hands[0];
   hand.tracked.squeeze = 1; input.send();
   hand.joystick = true; input.send();
   hand.joystick = false; hand.tracked.squeeze = 0; input.send();
 };
 const auto aim = [&](Tile tile) {
   const auto state = doc.frame().state;
   if (!state->workspace) throw std::runtime_error("Expected a mounted layer graph");
   const auto panel = state->workspace->panel;
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(tile.x + tile.width/2 - .5f) * .6f,
       (.5f - tile.y - tile.height/2) * .6f, .32f}), panel.orientation, 1};
 };
 const auto click = [&](Tile tile) { aim(tile); input.click(1); };
 const auto pick_object = [&](uint64_t id) {
   const auto state = doc.frame().state;
   const auto &graph = state->workspace->graph;
   const auto node = std::ranges::find(graph.nodes, NodeKey{id, false}, &Node::key);
   if (node == graph.nodes.end()) throw std::runtime_error("Expected an object card");
   click(node_tile(graph, *node));
   click(layers_tab);
 };
 const auto layers = [&] { return doc.frame().state->workspace.value().object_nodes; };
 const auto ready = [&] {
   if (!doc.wait_asset() || !doc.wait_mesh() || !doc.frame().state->error.empty())
     throw std::runtime_error("Authoring worker: " + doc.frame().state->error);
 };
 const auto wait_saved = [&] {
   const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
   while (doc.frame().state->dirty && std::chrono::steady_clock::now() < deadline)
     std::this_thread::sleep_for(std::chrono::milliseconds(10));
   check(!doc.frame().state->dirty, "Ordered layer Save completes");
 };
 mount(); click(tab(4)); click(layers_tab);
 check(doc.frame().state->workspace->page == Page::Layers && layers().object == sculpt && layers().pages == 2,
       "The selected object opens its own paged sculpt layer graph");
 click(projection_page_tile(true));
 const auto wanted = source.active().volume->layers()[7].id;
 check(layers().page == 1 && layers().nodes[1].id == wanted, "The second page exposes the real sculpt layer IDs");
 click(close_tab); mount();
 check(doc.frame().state->workspace->page == Page::Layers && layers().page == 1 && layers().nodes[1].id == wanted &&
       layers().active == source.active().volume->active_layer(),
       "Reopening a browsed Layers page does not jump back to the untouched active layer");
 click(tab(size_t(Page::History))); click(history_return_tile);
 check(doc.frame().state->workspace->page == Page::Layers && layers().page == 1 && layers().nodes[1].id == wanted &&
       layers().active == original_layer, "History returns to the browsed layers even when the active layer is off-page");
 aim(object_node_tile(1)); input.f.hands[1].tracked.trigger = 1; input.send();
 check(layers().press && layers().press->node == wanted, "The card press captures its stable layer ID");
 aim(object_node_tile(0)); input.f.hands[1].tracked.trigger = 0; input.send();
 check(layers().active == source.active().volume->active_layer(), "Off-card release leaves the active layer untouched");
 aim(object_node_tile(1)); input.f.hands[1].tracked.trigger = 1; input.send();
 doc.object_visibility(plain, false);
 input.f.hands[1].tracked.trigger = 0; input.send();
 check(!layers().press && layers().active == source.active().volume->active_layer(),
       "A newer scene revision rejects an outstanding layer choice");
 click(object_node_tile(1));
 check(layers().active == wanted && doc.copy_scene().active().volume->active_layer() == wanted &&
       doc.frame().state->workspace->previous_edit == Edit::SelectLayer,
       "Selecting an exact sculpt node commits its native layer as a history entry");
 const auto selected_layer = doc.copy_scene().encode();
 ready();
 click(layer_brush_tile);
 check(doc.frame().state->workspace->page == Page::Tools && doc.frame().state->workspace->sculpt_target.has_value() &&
       doc.frame().state->workspace->tool_context.find("Sculpt 8") != std::string::npos &&
       doc.copy_scene().encode() == selected_layer, "Sculpt layer arms the mounted brush on the named sculpt layer");
 click(layer_brush_tile);
 check(doc.frame().state->workspace->page == Page::Layers && layers().active == wanted && layers().page == 1 &&
       doc.copy_scene().encode() == selected_layer, "Tools reopens the layer stack at the current layer's page");
 const auto accepted_surface = doc.frame().surface;
 const auto revision = doc.frame().state->revision;
 const auto opacity = object_node_control_tile(Page::Layers, 2);
 const auto slider = [&](float u, float v) {
   const auto panel = doc.frame().state->panel;
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(u/640.f-.5f)*.6f,
       (.5f-v/640.f)*.6f,.32f}), panel.orientation, 1};
   input.click(1);
 };
 click(opacity);
 {
   HoldAuthoringWorker hold(AuthoringWork::Properties);
   slider(205, 300);
   hold.wait_for_worker();
   slider(310, 300);
   const auto state = doc.frame().state;
   check(state->sculpt_layer_preview && std::abs(state->sculpt_layer_preview->opacity - .5f) < 1e-5f &&
         state->revision == revision && doc.copy_scene().encode() == selected_layer &&
         doc.frame().surface == accepted_surface,
         "The controller can change the requested opacity while recomposition is still running");
 }
 check(doc.wait_mesh(), "The latest requested opacity produces an immutable preview");
 const auto preview = doc.frame();
 const auto volume = [&](const std::shared_ptr<const MeshSnapshot> &surface) {
   const auto *object = surface->sculpt_chunks->find(sculpt);
   return object->geometry->source_owner();
 };
 check(preview.surface->sculpt_layer_preview == preview.state->sculpt_layer_preview &&
       volume(preview.surface)->voxels() != volume(accepted_surface)->voxels() &&
       doc.copy_scene().encode() == selected_layer, "Live opacity changes the rendered field without editing the accepted scene");
 slider(170, 609); input.send();
 check(doc.frame().surface == accepted_surface && doc.copy_scene().encode() == selected_layer &&
       doc.frame().state->workspace && layers().active == wanted && doc.frame().state->revision == revision,
       "Cancel restores the exact surface, active layer and revision");

 click(opacity);
 {
   HoldAuthoringWorker hold(AuthoringWork::Properties);
   slider(205, 300);
   hold.wait_for_worker();
   input.f.hands[0].tracked.valid = false; input.send();
   check(!doc.frame().state->sculpt_layer_preview && doc.frame().surface == accepted_surface &&
         doc.copy_scene().encode() == selected_layer, "Tracking loss cancels an outstanding opacity preview");
 }
 input.f.hands[0].tracked.valid = true; input.send(); input.send();
 mount(); click(tab(4)); click(layers_tab);
 check(doc.frame().surface == accepted_surface && layers().active == wanted,
       "Retired opacity work cannot appear after returning to the layer tray");

 click(opacity);
 slider(310, 300);
 check(doc.wait_mesh(), "Opacity preview is ready before Apply");
 {
   HoldAuthoringWorker hold(AuthoringWork::Properties);
   slider(470, 609); input.send();
   hold.wait_for_worker();
   check(layers().edit_busy && doc.copy_scene().encode() == selected_layer,
         "Apply returns to a responsive tray while the strength change is prepared");
   click(close_tab); input.mount(0);
   check(layers().edit_busy && layers().active == wanted && layers().page == 1,
         "Sculpt strength can be reopened while its accepted edit is running");
   click(asset_tray_save_tile);
   check(Scene::load(project).encode() == source.encode(), "Mounted Save waits for the accepted strength change");
 }
 ready();
 wait_saved();
 const auto saved_opacity = doc.copy_scene().encode();
 check(doc.frame().state->workspace && doc.frame().state->workspace->page == Page::Layers &&
       layers().page == 1 && layers().active == wanted && std::abs(layers().nodes[1].value - .5f) < 1e-5f &&
       doc.frame().state->workspace->previous_edit == Edit::SculptLayerStrength &&
       doc.copy_volume().voxels() == volume(preview.surface)->voxels() &&
       Scene::load(project).encode() == saved_opacity,
       "Apply commits the exact preview as one named history and Save endpoint");
 check(doc.undo() && doc.copy_scene().encode() == selected_layer,
       "Undo restores the exact layer before the direct scalar edit");
 click(opacity);
 slider(205, 300);
 doc.save_async(project).get();
 ready(); input.send();
 const auto saved_from_preview = doc.copy_scene().encode();
 check(std::abs(doc.frame().state->sculpt_layer_opacity - .25f) < 1e-5f &&
       Scene::load(project).encode() == saved_from_preview && saved_from_preview != saved_opacity,
       "Save invoked during the preview drains the newly accepted strength to disk");
 check(doc.undo() && doc.copy_scene().encode() == selected_layer,
       "Undo after Save returns to the original strength and composed field");
 const auto visibility = object_node_control_tile(Page::Layers, 1);
 {
   HoldAuthoringWorker hold(AuthoringWork::Properties);
   click(visibility);
   hold.wait_for_worker();
   check(layers().edit_busy && doc.copy_scene().encode() == selected_layer,
         "Hiding a populated layer leaves the accepted field visible during recomposition");
   click(asset_tray_cancel_tile);
   check(doc.asset_status().cancelling, "The mounted controller cancels the exact visibility worker");
 }
 ready();
 check(doc.copy_scene().encode() == selected_layer && layers().nodes[1].visible,
       "Cancel preserves the original selected layer and composed field");
 {
   HoldAuthoringWorker hold(AuthoringWork::Properties);
   click(visibility);
   hold.wait_for_worker();
   click(asset_tray_save_tile);
   check(Scene::load(project).encode() == saved_from_preview, "Mounted Save waits for layer visibility to commit");
 }
 ready();
 wait_saved();
 const auto hidden_layer = doc.copy_scene();
 check(hidden_layer.active().volume->sample(layer_node_detail) > 0 &&
       doc.frame().state->workspace->previous_edit == Edit::SculptLayerVisibility &&
       Scene::load(project).encode() == hidden_layer.encode(),
       "One named visibility edit removes the visible detail and saves its hidden layer");
 click(node_document_tile(Page::Layers, 0));
 check(doc.copy_scene().encode() == selected_layer && layers().active == wanted && layers().page == 1,
       "Undo in Layers restores the exact visible field and keeps its page");
 click(node_document_tile(Page::Layers, 1));
 check(doc.copy_scene().encode() == hidden_layer.encode() && doc.frame().state->workspace->page == Page::Layers,
       "Redo in Layers restores the exact hidden field with the tray mounted");
 click(object_node_control_tile(Page::Layers, 3));
 check(!layers().nodes[1].visible && layers().nodes[1].locked,
       "The graph shows the real visibility and lock of the selected sculpt layer");
 click(object_node_control_tile(Page::Layers, 2));
 check(!doc.frame().state->workspace && doc.frame().state->controls.parameter == VrParameter::SculptOpacity,
       "Opacity opens the existing native scalar control");
 doc.cancel_spatial_menu(); input.send(); input.send();
 mount(); click(tab(4)); click(layers_tab);
 check(doc.frame().state->workspace && !layers().can_delete && !layers().can_brush_layer,
       "A locked sculpt layer can be inspected with its editing shortcuts disabled");
 click(object_node_control_tile(Page::Layers, 3));
 click(visibility);
 ready();
 const auto sculpt_before_delete = doc.copy_scene();
 const auto delete_layer = [&] {
   click(layer_delete_tile); click(asset_tray_save_tile);
 };
 click(layer_delete_tile);
 check(layers().delete_review && layers().delete_review->target.node == wanted &&
       layers().delete_review->name == "Sculpt 8", "Delete review names the exact selected sculpt layer");
 aim(asset_tray_save_tile); input.f.hands[1].tracked.trigger = 1; input.send();
 aim(asset_tray_cancel_tile); input.f.hands[1].tracked.trigger = 0; input.send();
 check(layers().delete_review && doc.copy_scene().encode() == sculpt_before_delete.encode(),
       "Releasing over Cancel does not confirm the proposed deletion");
 click(asset_tray_cancel_tile);
 check(!layers().delete_review && !doc.frame().state->asset_busy, "Cancel returns to the layer graph");
 click(layer_delete_tile);
 aim(asset_tray_save_tile); input.f.hands[1].tracked.trigger = 1; input.send();
 input.f.hands[1].tracked.valid = false; input.send();
 input.f.hands[1].tracked.valid = true; input.f.hands[1].tracked.trigger = 0; input.send();
 check(!layers().delete_review && doc.copy_scene().encode() == sculpt_before_delete.encode(),
       "Tracking loss clears a held deletion confirmation");
 click(layer_delete_tile);
 aim(asset_tray_save_tile); input.f.hands[1].tracked.trigger = 1; input.send();
 doc.object_visibility(plain, true);
 input.f.hands[1].tracked.trigger = 0; input.send();
 check(!layers().delete_review && doc.copy_scene().active().volume->active_layer() == wanted,
       "Changing scene authority clears the pressed confirmation");
 check(doc.undo() && doc.copy_scene().encode() == sculpt_before_delete.encode(), "Undo returns to the exact sculpt source");
 {
   HoldAuthoringWorker hold(AuthoringWork::Delete);
   delete_layer();
   hold.wait_for_worker();
   check(layers().edit_busy && doc.frame().state->can_cancel_asset &&
         doc.copy_scene().encode() == sculpt_before_delete.encode(),
         "The cancellable recomposition runs beside the unchanged live scene");
   click(asset_tray_cancel_tile);
   check(doc.asset_status().cancelling, "Cancel reaches the exact layer worker");
 }
 ready();
 check(doc.copy_scene().encode() == sculpt_before_delete.encode() && layers().can_delete,
       "Canceled recomposition never publishes partial geometry or removes the layer");
 {
   HoldAuthoringWorker hold(AuthoringWork::Delete);
   delete_layer();
   hold.wait_for_worker();
   check(doc.frame().state->can_save_after_asset, "The layer worker offers ordered Save");
   click(asset_tray_save_tile);
   check(Scene::load(project).encode() == hidden_layer.encode(), "Queued Save waits for the accepted deletion");
 }
 ready();
 wait_saved();
 const auto sculpt_deleted = doc.copy_scene();
 const auto &remaining = sculpt_deleted.active().volume->layers();
 check(std::ranges::find(remaining, wanted, &Volume::Layer::id) == remaining.end() &&
       sculpt_deleted.active().volume->stored_samples() < sculpt_before_delete.active().volume->stored_samples() &&
       sculpt_before_delete.active().volume->sample(layer_node_detail) < 0 &&
       sculpt_deleted.active().volume->sample(layer_node_detail) > 0 &&
       layers().active == original_layer && doc.frame().state->workspace->previous_edit == Edit::DeleteLayer &&
       !doc.frame().state->dirty && Scene::load(project).encode() == sculpt_deleted.encode(),
       "Deleting the sculpt layer removes its samples, selects a surviving layer and saves one named edit");
 check(doc.undo() && doc.copy_scene().encode() == sculpt_before_delete.encode() && doc.redo() &&
       doc.copy_scene().encode() == sculpt_deleted.encode(), "Sculpt deletion Undo and Redo restore exact geometry and layer selection");
 doc.object_visibility(plain, true);
 click(layers_tab); pick_object(plain);
 check(layers().paint && layers().can_activate && !layers().editable && doc.copy_scene().active().id == sculpt,
       "Inactive objects can be inspected without redirecting the edit target");
 click(object_node_activate_tile);
 check(layers().editable && doc.copy_scene().active().id == plain, "Make active invokes native object selection");
 click(object_node_tile(1));
 check(doc.copy_scene().active().painted->active_layer() == layers().nodes[1].id,
       "A plain painted mesh selects the exact named paint layer");
 const auto plain_before = doc.copy_scene();
 delete_layer(); ready();
 check(!layers().can_delete && doc.copy_scene().active().painted->layers().size() == 1 &&
       doc.frame().state->workspace->previous_edit == Edit::DeleteLayer,
       "Standalone paint deletion keeps its last layer and records the edit");
 check(doc.undo() && doc.copy_scene().encode() == plain_before.encode(),
       "Standalone paint Undo restores the selected overlay");
 click(layers_tab); pick_object(split); click(object_node_activate_tile);
 check(layers().material == "Field 1" && layers().field == 1 && layers().nodes[2].name == "Highlights",
       "The material child graph shows layers of the actual active texture set");
 const auto before_set_edit = doc.copy_scene().encode();
 click(object_node_tile(2)); ready();
 const auto painted = doc.copy_scene();
 const auto field = active_texture_set(painted.active());
 const auto after_set_edit = painted.encode();
 check(layers().active == field.painted->layers()[2].id && field.painted->active_layer() == layers().active &&
       after_set_edit.at("objects").front().at("texture_sets").at("primary") ==
       before_set_edit.at("objects").front().at("texture_sets").at("primary"),
       "The native field worker selects the named layer and preserves the primary paint field exactly");
 click(tab(3)); click(history_node(0));
 check(doc.copy_scene().encode() == before_set_edit, "One Undo restores the previous active field layer exactly");
 click(history_node(2));
 check(doc.copy_scene().encode() == painted.encode(), "Redo restores the chosen field layer exactly");
 click(tab(4)); click(layers_tab);
 delete_layer(); ready();
 const auto field_deleted = doc.copy_scene();
 const auto deleted_field = active_texture_set(field_deleted.active());
 check(deleted_field.id == field.id && deleted_field.painted->layers().size() == field.painted->layers().size() - 1 &&
       deleted_field.painted->active_layer() == field.painted->layers()[1].id &&
       field_deleted.encode()["objects"][0]["texture_sets"]["primary"] ==
       painted.encode()["objects"][0]["texture_sets"]["primary"],
       "Deleting a field layer preserves its material scope and the primary field exactly");
 click(tab(3)); click(history_node(0));
 check(doc.copy_scene().encode() == painted.encode(), "Field deletion Undo restores the complete field");
 click(history_node(2));
 check(doc.copy_scene().encode() == field_deleted.encode(), "Field deletion Redo removes the same active layer");
 click(tab(4)); click(layers_tab);
 click(node_document_tile(Page::Layers, 2)); doc.save_async(directory / "ordered.dsculpt").get();
 check(Scene::load(project).encode() == field_deleted.encode(), "Ordered Save preserves layer deletion and sculpt flags");
 click(tab(4)); pick_object(plain); click(object_node_activate_tile);
 click(node_document_tile(Page::Layers, 0));
 check(doc.copy_scene().encode() == painted.encode() && doc.frame().state->workspace->page == Page::Nodes &&
       doc.frame().state->workspace->graph.selected == NodeKey{split, false},
       "Undo from another active mesh's Layers follows the restored mesh back to its scene card");
 click(node_document_tiles[1]);
 check(doc.copy_scene().encode() == field_deleted.encode(), "Redo from the focused mesh restores the exact field deletion");
 click(tab(4)); pick_object(source.objects().back().id);
 check(!layers().editable && !layers().can_activate && !layers().can_delete && layers().count == 1,
       "Locked objects keep their layer graph available for read-only inspection");
 const auto before_inspection = doc.copy_scene().encode();
 click(layers_tab); pick_object(sculpt); click(projection_page_tile(true));
 const auto inactive_layer = layers().nodes[0];
 click(object_node_tile(0));
 check(layers().active == inactive_layer.id && layers().inspected_name == inactive_layer.name &&
       layers().can_activate && !layers().can_brush_layer && !layers().can_delete && layers().rename_name.empty() &&
       doc.copy_scene().encode() == before_inspection, "Inspecting an inactive sculpt layer leaves composition and the live editing target exact");
 aim(object_node_tile(1)); input.f.hands[1].tracked.trigger = 1; input.send();
 doc.select_object(sculpt);
 input.f.hands[1].tracked.trigger = 0; input.send();
 check(layers().editable && !layers().press && layers().inspected_name.empty() &&
       doc.copy_scene().active().volume->active_layer() == original_layer,
       "An inspection pressed before activation cannot select a live sculpt layer upon release");
 doc.finish_spatial();
}

Scene shape_node_scene() {
 Scene scene;
 const auto mesh = face();
 const auto primary = scene.active().id;
 scene.active().name = "Expression mesh";
 scene.active().mesh_active = true;
 scene.active().painted = std::make_shared<PaintedMesh>(mesh, 64);
 const auto &rest = scene.active().painted->mesh();
 DeformationState deformation(rest);
 deformation.morphs.emplace(rest);
 for (size_t i = 0; i < 9; ++i) {
   auto posed = rest.positions;
   posed[0].z += float(i + 1) * .003f;
   deformation.morphs->set_target(rest, "Key " + std::to_string(i + 1), posed);
 }
 deformation.morph_weights.resize(9);
 deformation.morph_weights[7] = -.25f;
 scene.set_deformation(primary, deformation);
 const auto blank = scene.add("Unshaped mesh", Volume{}, {{.30f, 0, 0}, {}, 1});
 scene.object(blank).mesh_active = true;
 scene.object(blank).painted = std::make_shared<PaintedMesh>(mesh, 64);
 const auto reference = scene.add("Locked shapes", Volume{}, {{-.30f, 0, 0}, {}, 1});
 scene.object(reference).mesh_active = true;
 scene.object(reference).painted = std::make_shared<PaintedMesh>(mesh, 64);
 scene.set_deformation(reference, std::move(deformation));
 scene.object(reference).locked = true;
 scene.select(primary);
 return scene;
}

Scene readonly_node_scene() {
 auto scene = shape_node_scene();
 auto &reference = scene.object(scene.objects().back().id);
 auto painted = std::make_shared<PaintedMesh>(reference.painted->mesh(), 64);
 painted->add_layer("Reference ink");
 PaintSettings ink;
 ink.color = {.1f,.8f,.3f,1};
 ink.front_only = false;
 Brush brush;
 brush.normal = {0, 0, 1};
 brush.radius = .1f;
 painted->begin_stroke();
 painted->stamp(brush, ink);
 if (!painted->end_stroke()) throw std::runtime_error("Expected a visible reference layer");
 reference.painted = std::move(painted);
 return scene;
}

void spatial_shape_weight_load() {
 using namespace spatial_workspace;
 using Clock = std::chrono::steady_clock;
 constexpr uint32_t cells = 384;
 constexpr uint32_t row = cells + 1;
 constexpr size_t targets = 12;
 Mesh grid;
 grid.positions.reserve(row * row);
 grid.normals.assign(row * row, {0, 0, 1});
 grid.uv.reserve(row * row);
 grid.indices.reserve(cells * cells * 6);
 for (uint32_t y = 0; y < row; ++y) {
   for (uint32_t x = 0; x < row; ++x) {
     const auto u = float(x) / cells, v = float(y) / cells;
     grid.positions.push_back({u - .5f, v - .5f, 0});
     grid.uv.push_back({u, v});
     if (x != cells && y != cells) {
       const auto corner = y * row + x;
       grid.indices.insert(grid.indices.end(), {corner, corner + 1, corner + row + 1,
                                               corner, corner + row + 1, corner + row});
     }
   }
 }
 Scene scene;
 auto &part = scene.active();
 part.name = "Dense expression mesh";
 part.mesh_active = true;
 part.painted = std::make_shared<PaintedMesh>(std::move(grid), 128);
 const auto &rest = part.painted->mesh();
 DeformationState deformation(rest);
 deformation.morphs.emplace(rest);
 for (size_t key = 0; key < targets; ++key) {
   MorphTarget target{"Key " + std::to_string(key + 1), {}};
   target.delta.reserve(rest.positions.size());
   for (const auto &vertex : rest.positions)
     target.delta.push_back({0, 0, .03f * float(key + 1) * (.5f - vertex.y)});
   deformation.morphs->targets.push_back(std::move(target));
 }
 scene.set_deformation(part.id, std::move(deformation));
 const auto rest_vertices = rest.positions.size(), triangles = rest.indices.size() / 3;
 Document doc;
 doc.replace(std::move(scene), true);
 check(doc.wait_mesh(std::chrono::seconds(15)), "Dense authored pose and its picking surface are ready");
 Controller input(doc);
 auto &tray_hand = input.f.hands[0];
 tray_hand.tracked.squeeze = 1; input.send();
 tray_hand.joystick = true; input.send();
 tray_hand.joystick = false; tray_hand.tracked.squeeze = 0; input.send();
 const auto aim = [&](float u, float v) {
   const auto panel = doc.frame().state->workspace->panel;
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(u - .5f) * .6f, (.5f - v) * .6f, .32f}), panel.orientation, 1};
 };
 const auto click = [&](Tile tile) {
   aim(tile.x + tile.width / 2, tile.y + tile.height / 2);
   input.click(1);
 };
 click(tab(size_t(Page::Nodes)));
 click(shapes_tab);
 const auto slider = object_node_control_tile(Page::Shapes, 0);
 const auto aim_weight = [&](float value) {
   aim(slider.x + shape_weight_inset + (value + 1) * .5f * (slider.width - 2 * shape_weight_inset),
       slider.y + slider.height / 2);
 };
 const auto authored = doc.frame();
 const auto authored_deformation = doc.copy_scene().active().deformation;
 check(authored.state->workspace->page == Page::Shapes && authored.surface->picking,
       "The mounted slider starts from the accepted dense geometry and picking index");
 std::vector<double> input_ms, ready_ms;
 size_t indexed_previews = 0;
 constexpr std::array weights{.23f, -.34f, .61f, -.77f, .48f, -.19f, .34f, -.54f, .69f, -.87f, .75f,
                             -.42f, .53f, -.63f, .95f, -.28f, .14f, -.12f, .81f, -.71f, .59f, -.49f, .39f};
 input.f.hands[1].tracked.trigger = 1;
 for (size_t i = 0; i < weights.size(); ++i) {
   aim_weight(weights[i]);
   const auto begin = Clock::now();
   input.send();
   const auto acknowledged = Clock::now();
   if (!doc.wait_mesh(std::chrono::seconds(15))) throw std::runtime_error("Dense shape preview timed out");
   const auto arrival = Clock::now();
   const auto frame = doc.frame();
   const auto &preview = frame.surface->shape_weight_preview;
   if (!preview || preview->target != 0 || std::abs(preview->weight - weights[i]) > 1e-5f ||
       frame.state->revision != authored.state->revision ||
       std::abs(frame.surface->mesh.positions.front().z - .03f * preview->weight) > 1e-6f)
     throw std::runtime_error("Dense preview published the wrong weight, geometry or revision");
   if (i < 3) continue;
   indexed_previews += bool(frame.surface->picking);
   input_ms.push_back(std::chrono::duration<double, std::milli>(acknowledged - begin).count());
   ready_ms.push_back(std::chrono::duration<double, std::milli>(arrival - begin).count());
 }
 aim(slider.x + slider.width / 2, slider.y - .03f);
 input.f.hands[1].tracked.trigger = 0; input.send();
 check(doc.frame().surface == authored.surface && doc.copy_scene().active().deformation == authored_deformation,
       "Cancelling the dense drag restores the exact accepted surface and authored deformation");
 const auto percentiles = [](std::vector<double> samples) {
   std::ranges::sort(samples);
   return nlohmann::json{{"median", samples[samples.size() / 2]},
                         {"p95", samples[size_t(std::ceil(samples.size() * .95)) - 1]}};
 };
 std::cout << nlohmann::json{{"vertices", rest_vertices}, {"triangles", triangles}, {"targets", targets},
     {"samples", ready_ms.size()}, {"indexed_previews", indexed_previews},
     {"input_ms", percentiles(input_ms)}, {"preview_ms", percentiles(ready_ms)}}.dump() << '\n';
 doc.finish_spatial();
}

spatial_workspace::HistoryCard displayed_history_card(const Document &doc, int steps) {
 const auto frame = doc.frame();
 const auto &timeline = frame.state->workspace->history;
 const auto cards = std::span(timeline.cards).first(timeline.count);
 const auto card = std::ranges::find(cards, steps, &spatial_workspace::HistoryCard::steps);
 if (card == cards.end()) throw std::runtime_error("Expected a visible History card");
 return *card;
}

void spatial_shape_nodes(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "shape-nodes.dsculpt";
 const auto source = shape_node_scene();
 source.save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "The shape graph opens an actual mesh with native morphs");
 Controller input(doc);
 const auto grip_click = [&](size_t owner) {
   auto &hand = input.f.hands[owner];
   hand.tracked.squeeze = 1; input.send();
   hand.joystick = true; input.send();
   hand.joystick = false; hand.tracked.squeeze = 0; input.send();
 };
 const auto open = [&](bool shapes = true) {
   grip_click(0);
   const auto at = [&](Tile tile) {
     const auto panel = doc.frame().state->workspace.value().panel;
     input.f.hands[1].tracked.aim = {ob::transform(panel, {(tile.x + tile.width/2 - .5f) * .6f,
         (.5f - tile.y - tile.height/2) * .6f, .32f}), panel.orientation, 1};
     input.click(1);
   };
   at(tab(4));
   if (shapes) at(shapes_tab);
 };
 const auto point = [&](CanvasTransform panel, float u, float v) {
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(u - .5f) * .6f, (.5f - v) * .6f, .32f}),
                                 panel.orientation, 1};
 };
 const auto aim = [&](Tile tile) {
   point(doc.frame().state->workspace.value().panel, tile.x + tile.width/2, tile.y + tile.height/2);
 };
 const auto click = [&](Tile tile) { aim(tile); input.click(1); };
 const auto control = [&](size_t i) { click(object_node_control_tile(Page::Shapes, i)); };
 const auto key_graph = [&] { return doc.frame().state->workspace.value().object_nodes; };
 const auto ready = [&] {
   if (!doc.wait_asset() || !doc.wait_mesh() || !doc.frame().state->error.empty())
     throw std::runtime_error("Shape worker: " + doc.frame().state->error);
 };
 const auto pick_mesh = [&](uint64_t object) {
   const auto state = doc.frame().state;
   const auto &graph = state->workspace.value().graph;
   const auto node = std::ranges::find(graph.nodes, NodeKey{object, false}, &Node::key);
   if (node == graph.nodes.end()) throw std::runtime_error("Expected a mesh card");
   click(node_tile(graph, *node));
   click(shapes_tab);
 };
 open();
 check(doc.frame().state->workspace->page == Page::Shapes && key_graph().pages == 2,
       "The object node opens its paged shape keys");
 click(projection_page_tile(true));
 check(key_graph().nodes[1].name == "Key 8" && key_graph().nodes[1].value == -.25f,
       "The second page names keys and displays their signed authored weights");
 aim(object_node_tile(1)); input.f.hands[1].tracked.trigger = 1; input.send();
 aim(object_node_tile(0)); input.f.hands[1].tracked.trigger = 0; input.send();
 check(doc.frame().state->morph_target == 0, "An off-card release does not change the selected shape");
 aim(object_node_tile(1)); input.f.hands[1].tracked.trigger = 1; input.send();
 doc.object_visibility(source.objects()[1].id, false);
 input.f.hands[1].tracked.trigger = 0; input.send();
 check(!key_graph().press && doc.frame().state->morph_target == 0, "A changed scene rejects a held shape card");
 doc.object_visibility(source.objects()[1].id, true);
 const auto base = doc.copy_scene().encode();
 click(object_node_tile(1));
 check(key_graph().active == 7 && doc.frame().state->morph_target == 7 && doc.copy_scene().encode() == base,
       "Selecting a key updates the shared sculpt target independently of the authored mesh");
 click(projection_page_tile(false));
 check(key_graph().material == "Key 8" && key_graph().active == 7,
       "The weight slider identifies its key when the selected card is on another page");
 click(tab(size_t(Page::History))); click(history_return_tile);
 check(doc.frame().state->workspace->page == Page::Shapes && key_graph().page == 0 && key_graph().material == "Key 8" &&
       doc.copy_scene().encode() == base, "History returns to the browsed shape key page and retains the active target");
 click(projection_page_tile(true));
 control(2);
 check(doc.frame().state->controls.parameter == VrParameter::ShapeMirror && doc.frame().state->controls.value[3] == 7,
       "The existing Mirror panel captures the key picked by its name");
 input.f.hands[0].tracked.valid = false; input.send();
 input.f.hands[0].tracked.valid = true; input.send();
 check(doc.frame().state->controls.parameter == VrParameter::None && doc.copy_scene().encode() == base,
       "Losing the tray-side controller cancels the unaccepted Mirror controls");
 open();
 check(doc.wait_mesh(), "The accepted shape surface is ready before changing the weight");
 const auto authored_surface = doc.frame().surface;
 const auto body = source.active().id;
 const auto pick_body = [&] { return doc.pick_object({0, 0, 1}, {0, 0, -1}); };
 const auto weight_depth = doc.frame().state->workspace->undo;
 const auto vertex_z = [&](const std::shared_ptr<const MeshSnapshot> &surface) {
   const auto range = std::ranges::find(surface->ranges, source.active().id, &SurfaceRange::object);
   if (range == surface->ranges.end()) throw std::runtime_error("Missing shape surface range");
   return surface->mesh.positions.at(range->first_vertex).z;
 };
 const auto aim_weight = [&](float value) {
   const auto box = object_node_control_tile(Page::Shapes, 0);
   const auto u = box.x + shape_weight_inset + (value + 1) * .5f * (box.width - 2 * shape_weight_inset);
   point(doc.frame().state->workspace->panel, u, box.y + box.height / 2);
 };
 const auto press_weight = [&](float value) {
   aim_weight(value); input.f.hands[1].tracked.trigger = 1; input.send();
 };
 const auto release_weight = [&] { input.f.hands[1].tracked.trigger = 0; input.send(); };
 press_weight(-.75f);
 check(doc.wait_mesh(), "The mounted slider prepares a detached shape weight preview");
 const auto negative = doc.frame();
 check(negative.state->controls.parameter == VrParameter::None && negative.surface->shape_weight_preview &&
       std::abs(negative.surface->shape_weight_preview->weight + .75f) < 1e-5f &&
       std::abs(vertex_z(negative.surface) - vertex_z(authored_surface) + .012f) < 1e-5f &&
       negative.state->revision == authored_surface->revision && negative.state->workspace->undo == weight_depth &&
       doc.copy_scene().encode() == base, "Negative weight previews the native deformation without changing scene or History");
 check(!negative.surface->picking && authored_surface->picking && pick_body() == body,
       "The visual preview omits the picking index while scene picking uses the accepted mesh");
 doc.save_async(project).get();
 check(Scene::load(project).encode() == base, "Save during the slider gesture uses the authored weights");
 aim_weight(1); input.send();
 check(doc.wait_mesh() && std::abs(vertex_z(doc.frame().surface) - vertex_z(authored_surface) - .030f) < 1e-5f,
       "Dragging from negative to positive weight updates the posed mesh on the worker");
 aim(object_node_tile(0)); release_weight();
 check(!key_graph().weight_drag && !doc.frame().surface->shape_weight_preview && doc.copy_scene().encode() == base,
       "Releasing away from the slider restores the accepted mesh immediately");
 press_weight(-1);
 input.f.hands[1].tracked.valid = false; input.send();
 input.f.hands[1].tracked.valid = true; release_weight();
 check(!key_graph().weight_drag && !doc.frame().state->shape_weight_preview && doc.copy_scene().encode() == base,
       "Losing the pointing controller discards the slider preview");
 press_weight(.25f);
 doc.select_shape_target(8);
 release_weight();
 check(!key_graph().weight_drag && !doc.frame().state->shape_weight_preview && doc.copy_scene().encode() == base,
       "Changing the active key invalidates the previously armed slider");
 doc.select_shape_target(7);
 input.send();
 press_weight(.5f);
 check(doc.wait_mesh(), "The final shape weight preview finishes before release");
 {
   HoldAuthoringWorker hold(AuthoringWork::ShapeWeight);
   release_weight(); hold.wait_for_worker();
   check(key_graph().edit_busy && doc.frame().state->can_save_after_asset,
         "Released shape weight keeps Cancel work and Save when ready on the graph");
   click(close_tab); input.mount(1);
   check(key_graph().edit_busy && key_graph().active == 7 && key_graph().page == 1 &&
         !key_graph().weight_drag && !key_graph().press,
         "Reopening Shape keys restores the work and card without restarting the slider drag");
   click(asset_tray_save_tile);
   check(Scene::load(project).encode() == base, "Queued shape weight Save waits for the worker result");
 }
 ready();
 input.mount(0);
 for (size_t i = 0; i < 1000 && doc.frame().state->dirty; ++i)
   std::this_thread::sleep_for(std::chrono::milliseconds(2));
 check(!doc.frame().state->dirty, "The ordered weight Save publishes the accepted project state");
 check(doc.frame().state->workspace && doc.frame().state->workspace->page == Page::Shapes &&
       key_graph().page == 1 && key_graph().active == 7,
       "Weight acceptance retains the original page and named key");
 const auto weighted = doc.copy_scene();
 check(std::abs(weighted.active().deformation->morph_weights[7] - .5f) < 1e-5f &&
       doc.frame().state->workspace->undo == weight_depth + 1 && Scene::load(project).encode() == weighted.encode(),
       "One signed weight edit and ordered Save retain the accepted pose");
 check(doc.frame().surface->picking && pick_body() == body,
       "The accepted shape weight publishes a pickable mesh");
 check(doc.frame().state->workspace->previous_edit == Edit::ShapeWeight, "History names the mounted weight edit");
 doc.select_shape_target(8);
 click(node_document_tile(Page::Shapes, 0));
 check(doc.copy_scene().encode() == base && key_graph().active == 7 && key_graph().page == 1,
       "Undo in Shape keys restores the original pose and its exact key");
 click(node_document_tile(Page::Shapes, 1));
 check(doc.copy_scene().encode() == weighted.encode() && key_graph().active == 7 &&
       doc.frame().state->workspace->page == Page::Shapes, "Redo in Shape keys restores the pose without leaving the graph");
 doc.configure_selection(true);
 control(1);
 const auto tools = [&] { return doc.frame().state->workspace.value(); };
 check(tools().page == Page::Tools && tools().shape_brush.object == body &&
       doc.frame().state->shape_sculpt && doc.frame().state->morph_target == 7 &&
       !doc.frame().state->selection_mode && !doc.frame().state->hierarchy_open && doc.frame().state->selection_focus,
       "Sculpt key mounts Tools on the selected key and keeps object focus");
 check(doc.wait_mesh(), "The selected key's immutable sculpt surface is ready");
 click(tool_slot(1));
 check(tools().page == Page::Tools && tools().tool_controls[1].active && doc.frame().state->morph_target == 7,
       "Selecting Carve keeps Tools mounted on the current key");
 click(tool_slot(0));
 click(joints_tab);
 check(tools().page == Page::Shapes && key_graph().page == 1 && key_graph().active == 7,
       "Shape keys returns to the same named key and graph page");
 click(tab(0));
 const auto original_preview = doc.frame().surface;
 const auto depth = tools().undo;
 const auto tip = [&] { input.point(1, {-.073f, -.077f, 0}, false); input.send(); };
 const auto squeeze = [&](float pressure) { input.f.hands[1].tracked.trigger = pressure; input.send(); };
 aim({.45f, .29f, .1f, .02f}); input.send(); squeeze(.3f);
 tip(); squeeze(1);
 check(!doc.frame().state->native_pending, "An in-progress tray press cannot start a shape stroke");
 squeeze(0); squeeze(.3f);
 check(tools().shape_brush.pointer == 1 && doc.frame().state->native_pending,
       "Light pressure off the tray admits the actual native shape stroke");
 aim(tool_slot(2)); input.send();
 tip(); squeeze(1); squeeze(0);
 check(doc.wait_native_stroke() && !tools().shape_brush.pointer && doc.frame().surface == original_preview &&
       tools().undo == depth && doc.copy_scene().encode() == weighted.encode(),
       "Crossing the tray cancels the stroke exactly and requires a fresh squeeze");
 squeeze(.3f);
 input.f.hands[1].tracked.aimValid = false; input.send();
 input.f.hands[1].tracked.aimValid = true; squeeze(0);
 check(doc.wait_native_stroke() && !tools().shape_brush.pointer && doc.frame().surface == original_preview &&
       tools().undo == depth && doc.copy_scene().encode() == weighted.encode(),
       "Losing the painting hand's aim cancels the draft without changing History");
 squeeze(.3f);
 input.f.hands[0].joystick = true; input.send();
 input.f.hands[0].joystick = false; squeeze(0);
 check(doc.wait_native_stroke() && !doc.frame().state->workspace && doc.copy_scene().encode() == weighted.encode(),
       "Closing the tray with the other controller cancels the held shape stroke");
 open(); click(tab(0));
 check(tools().shape_brush.available && !tools().shape_brush.object,
       "Reopening Tools requires a deliberate choice before sculpting with the tray");
 click(paint_with_tray_tile); tip();
 const auto rejected_path = directory / "cancelled-shape-stroke.dsculpt";
 std::future<void> rejected_save;
 {
   HoldAuthoringWorker hold(AuthoringWork::ShapeKey);
   squeeze(1); input.send(); squeeze(0); hold.wait_for_worker();
   auto &lost = input.f.hands[0].tracked;
   lost.valid = lost.aimValid = false; lost.trigger = 1; input.send();
   check(!doc.frame().state->workspace, "Losing the tray hand parks an accepted shape stroke");
   input.mount(1);
   check(tools().owner == 1 && tools().shape_brush.finishing && tools().shape_brush.can_save &&
         tools().tool_context == "Shape sculpt / Key 8",
         "The remaining hand recovers pending Tools on the exact shape key");
   input.aim_tray(0, weight_tray_cancel_tile);
   lost.valid = lost.aimValid = true; input.send();
   lost.trigger = 0; input.send();
   check(tools().shape_brush.finishing, "A returning controller must release before cancelling the accepted stroke");
   input.aim_tray(0, paint_tray_save_tile); input.click(0);
   rejected_save = doc.save_async(rejected_path);
   input.aim_tray(0, weight_tray_cancel_tile); input.click(0);
   check(!tools().shape_brush.finishing, "Cancel work retires the recovered stroke");
 }
 check(doc.wait_native_stroke() && rejects([&] { rejected_save.get(); }) &&
       !std::filesystem::exists(rejected_path) && Scene::load(project).encode() == weighted.encode() &&
       doc.copy_scene().encode() == weighted.encode() && doc.frame().surface == original_preview &&
       tools().undo == depth && tools().shape_brush.object == body,
       "Cancelling a recovered stroke preserves the exact scene, preview, History and previous Save");
 input.mount(0); tip();
 {
   HoldAuthoringWorker hold(AuthoringWork::ShapeKey);
   squeeze(1); input.send(); squeeze(0); hold.wait_for_worker();
   check(tools().page == Page::Tools && tools().shape_brush.finishing && tools().shape_brush.can_save,
         "Releasing while the native worker runs leaves Save when ready on mounted Tools");
   grip_click(1);
   check(tools().owner == 1 && tools().shape_brush.finishing && tools().shape_brush.can_save,
         "Switching hands keeps the released native stroke and its ordered Save");
   input.f.hands[0].undo = true; input.send();
   check(tools().shape_brush.finishing && tools().undo == depth,
         "Undo leaves an already released shape stroke and its ordered Save available");
   input.f.hands[0].undo = false; input.send();
   doc.cancel_spatial_menu();
   check(!doc.frame().state->workspace, "Escape parks accepted shape work");
   input.mount(0);
   check(tools().owner == 0 && tools().shape_brush.finishing && tools().tool_context == "Shape sculpt / Key 8",
         "Remounting after Escape retains the same key and accepted stroke");
   click(paint_tray_save_tile);
   check(Scene::load(project).encode() == weighted.encode(), "The queued Save leaves the adopted file intact during the stroke");
   click(close_tab);
   check(!doc.frame().state->workspace, "Close leaves the queued shape stroke and Save running");
 }
 check(doc.wait_native_stroke(), "The tracked shape stroke reaches its accepted endpoint");
 ready();
 check(!doc.frame().state->workspace, "The accepted shape stroke can finish with the tray closed");
 input.mount(0);
 const auto sculpted = doc.copy_scene();
 const auto &old_keys = weighted.active().deformation->morphs->targets;
 const auto &new_keys = sculpted.active().deformation->morphs->targets;
 const auto same_deltas = [](const MorphTarget &a, const MorphTarget &b) {
   return std::ranges::equal(a.delta, b.delta, [](Vec3 u, Vec3 v) { return u.x == v.x && u.y == v.y && u.z == v.z; });
 };
 check(new_keys[7].delta[0].z > old_keys[7].delta[0].z && same_deltas(new_keys[6], old_keys[6]) &&
       sculpted.active().painted->encode() == weighted.active().painted->encode() &&
       sculpted.active().deformation->morph_weights == weighted.active().deformation->morph_weights,
       "The tracked stroke alters the selected key and preserves paint, saved weight and its neighbor");
 for (size_t i = 0; i < 1000 && doc.frame().state->dirty; ++i)
   std::this_thread::sleep_for(std::chrono::milliseconds(2));
 check(tools().page == Page::Tools && !tools().shape_brush.finishing && tools().shape_brush.object == body &&
       tools().tool_context == "Shape sculpt / Key 8" && tools().undo == depth + 1 &&
       Scene::load(project).encode() == sculpted.encode(), "The mounted Save writes the exact accepted key in one scene edit");
 check(doc.undo() && tools().shape_brush.object == body && doc.copy_scene().encode() == weighted.encode() &&
       doc.redo() && tools().shape_brush.object == body && doc.copy_scene().encode() == sculpted.encode(),
       "Undo and Redo keep mounted sculpting armed on the same shape key");
 click(close_tab); doc.select_shape_target(0); input.mount(0);
 check(tools().page == Page::Tools && !tools().shape_brush.object && doc.frame().state->morph_target == 0,
       "Changing the shape key while the tray is closed disarms its parked brush");
 click(paint_with_tray_tile);
 doc.select_shape_target(0);
 check(tools().shape_brush.object == body, "An explicit key selection keeps the mounted brush available");
 click(tab(size_t(Page::History))); click(history_node(0)); click(tab(size_t(Page::Tools)));
 check(tools().page == Page::Tools && tools().shape_brush.available && !tools().shape_brush.object &&
       doc.frame().state->morph_target == 7 && doc.copy_scene().encode() == weighted.encode(),
       "Undo disarms mounted sculpting when it restores a different selected key");
 ready();
 tip(); squeeze(1); squeeze(0);
 check(!doc.frame().state->native_pending && doc.copy_scene().encode() == weighted.encode(),
       "Off-tray input cannot sculpt the restored key before rearming");
 check(doc.redo() && doc.copy_scene().encode() == sculpted.encode(), "Redo restores the accepted stroke");
 click(joints_tab); control(1);
 check(!doc.frame().state->shape_sculpt && doc.frame().state->workspace->page == Page::Shapes,
       "Finish sculpting restores the regular view with the key graph in reach");
 check(doc.frame().state->workspace->previous_edit == Edit::SculptShape,
       "The accepted tracked stroke appears as Sculpt shape key in History");
 doc.select_shape_target(0);
 click(node_document_tile(Page::Shapes, 0));
 check(key_graph().active == 7 && key_graph().page == 1 && doc.copy_scene().encode() == weighted.encode(),
       "Undo restores the mounted stroke's key and exact original scene after selecting a different key");
 click(node_document_tile(Page::Shapes, 1));
 check(key_graph().active == 7 && doc.copy_scene().encode() == sculpted.encode(),
       "Redo restores the mounted stroke's exact accepted scene and key");
 control(2);
 {
   HoldAuthoringWorker hold(AuthoringWork::ShapeKey);
   point(doc.frame().state->panel, 470.f / 640, 609.f / 640); input.click(1); hold.wait_for_worker();
   check(doc.frame().state->workspace && key_graph().edit_busy && doc.copy_scene().encode() == sculpted.encode(),
         "Mirror Apply returns to Shape keys while its worker prepares the mirrored key");
   click(asset_tray_cancel_tile);
 }
 check(doc.wait_asset() && key_graph().active == 7 && doc.copy_scene().encode() == sculpted.encode(),
       "Cancel work restores the prior key and authored geometry");
 {
   HoldAuthoringWorker hold(AuthoringWork::ShapeKey);
   control(4); hold.wait_for_worker();
   check(key_graph().edit_busy && doc.frame().state->can_save_after_asset,
         "Duplicate keeps the shape graph mounted with Save when ready");
   click(asset_tray_save_tile);
   check(Scene::load(project).encode() == sculpted.encode(), "Queued shape Save waits for the authored result");
 }
 ready();
 const auto duplicated = doc.copy_scene();
 check(duplicated.active().deformation->morphs->targets.size() == 10 && key_graph().active == 9 &&
       same_deltas(duplicated.active().deformation->morphs->targets[9], new_keys[7]) &&
       doc.frame().state->workspace->previous_edit == Edit::DuplicateShape,
       "Native Duplicate creates a new key from the named sculpted target");
 doc.save_async(directory / "ordered.dsculpt").get();
 check(Scene::load(project).encode() == duplicated.encode(), "Ordered Save preserves the accepted key changes exactly");
 check(doc.undo() && doc.copy_scene().encode() == sculpted.encode() && key_graph().active == 7 &&
       doc.redo() && doc.copy_scene().encode() == duplicated.encode() && key_graph().active == 9,
       "Undo and Redo restore the exact original and duplicated key selections");
 const auto duplicate_name = duplicated.active().deformation->morphs->targets[9].name;
 click(tab(size_t(Page::History)));
 check(displayed_history_card(doc, -1).target.shape_key == "Key 8" &&
       displayed_history_card(doc, 0).target.shape_key == duplicate_name,
       "History names the source and duplicate shape keys at their respective scene states");
 doc.select_shape_target(1);
 check(displayed_history_card(doc, 0).target.shape_key == "Key 2" &&
       displayed_history_card(doc, -1).target.shape_key == "Key 8",
       "Changing the live key leaves the historical shape label intact");
 check(doc.undo() && doc.frame().state->morph_target == 7 &&
       displayed_history_card(doc, 1).target.shape_key == duplicate_name,
       "Undo restores the original key and the Redo card names the duplicate");
 click(tab(size_t(Page::Nodes))); click(shapes_tab);
 control(5); ready();
 const auto captured = doc.copy_scene();
 check(key_graph().active == 9 && doc.frame().state->workspace->previous_edit == Edit::CaptureShapeMix,
       "Capture mix publishes its resulting key and named edit");
 click(tab(size_t(Page::History))); click(history_branches_tab);
 check(tools().history.branches[0].target.shape_key == "Key 2",
       "The archived branch labels the exact key that was selected before abandoning it");
 click(history_browse_tile(0));
 check(tools().history.fork && tools().history.fork->target.shape_key == "Key 8" &&
       tools().history.cards[0].target.shape_key == "Key 2", "The archived fork and tip name distinct restored keys");
 click(history_fork_tile);
 check(doc.copy_scene().encode() == sculpted.encode() && doc.frame().state->morph_target == 7,
       "The branch fork restores the original key selection with its exact scene");
 check(doc.undo() && doc.copy_scene().encode() == captured.encode() && doc.frame().state->morph_target == 9,
       "Undo of a fork restore returns to the capture and its active key");
 click(history_branches_tab); click(history_branch_tile(0));
 check(doc.copy_scene().encode() == duplicated.encode() && doc.frame().state->morph_target == 1,
       "The branch tip restores the key selected when that path was abandoned");
 click(tab(4)); click(shapes_tab);
 doc.select_shape_target(7);
 control(2);
 point(doc.frame().state->panel, 470.f / 640, 609.f / 640); input.click(1); ready(); input.send();
 const auto mirrored = doc.copy_scene();
 check(key_graph().active == 10 && doc.frame().state->workspace->previous_edit == Edit::MirrorShape &&
       std::abs(mirrored.active().deformation->morphs->targets[10].delta[1].z - new_keys[7].delta[0].z) < 1e-5f,
       "Mirror publishes a named key with the sculpted displacement on the opposite side");
 click(tab(4)); pick_mesh(source.objects().back().id);
 check(!key_graph().editable && !key_graph().can_activate && key_graph().count == 6,
       "A locked mesh exposes its real keys for inspection");
 const auto live_key = doc.frame().state->morph_target;
 click(projection_page_tile(true));
 aim(object_node_tile(1)); input.f.hands[1].tracked.trigger = 1; input.send();
 aim(object_node_tile(0)); input.f.hands[1].tracked.trigger = 0; input.send();
 check(key_graph().inspected_name.empty() && doc.frame().state->morph_target == live_key,
       "Releasing on another read-only key cancels inspection");
 click(object_node_tile(1));
 check(key_graph().active == 7 && key_graph().inspected_name == "Key 8" && key_graph().shape_weight == -.25f &&
       !key_graph().weight_drag && !key_graph().can_open_expressions && key_graph().rename_name.empty() &&
       doc.frame().state->morph_target == live_key && doc.copy_scene().encode() == mirrored.encode(),
       "Inspecting a locked key highlights the real signed weight without posing or retargeting the scene");
 click(tab(size_t(Page::History))); click(history_return_tile);
 click(close_tab); grip_click(1);
 check(doc.frame().state->workspace->page == Page::Shapes && key_graph().page == 1 &&
       key_graph().inspected_name == "Key 8" && doc.frame().state->morph_target == live_key,
       "History return and reopening on the other hand preserve read-only key focus");
 click(layers_tab); pick_mesh(source.objects()[1].id); click(object_node_activate_tile);
 check(key_graph().count == 0 && key_graph().controls[3].enabled && !key_graph().controls[0].enabled,
       "An active blank mesh can create its first key and guards selection-only actions");
 control(3); ready();
 check(key_graph().count == 1 && key_graph().active == 0,
       "New key publishes its actual first target to the graph");
 doc.finish_spatial();
}

Scene joint_node_scene() {
 Scene scene;
 const auto primary = scene.active().id;
 const auto mesh = face();
 scene.active().name = "Rigged mesh";
 scene.active().mesh_active = true;
 scene.active().painted = std::make_shared<PaintedMesh>(mesh, 64);
 DeformationState deformation(scene.active().painted->mesh());
 deformation.skeleton.emplace();
 const std::array names{"Root", "Shoulder", "Elbow", "Hand", "Hip", "Knee", "Foot", "Wrist", "Finger"};
 const std::array parents{-1, 0, 1, 7, 0, 4, 5, 2, 3};
 for (size_t i = 0; i < names.size(); ++i) {
   Bone bone;
   bone.name = names[i];
   bone.parent = parents[i];
   bone.rest.translation.y = .008f * float(i % 3);
   deformation.skeleton->bones.push_back(std::move(bone));
 }
 deformation.skin.emplace();
 deformation.skin->vertices.assign(mesh.positions.size(), {{0,.6f},{7,.4f}});
 scene.set_deformation(primary, deformation);
 const auto reference = scene.add("Locked rig", Volume{}, {{-.30f, 0, 0}, {}, 1});
 scene.object(reference).mesh_active = true;
 scene.object(reference).painted = std::make_shared<PaintedMesh>(mesh, 64);
 scene.set_deformation(reference, std::move(deformation));
 scene.object(reference).locked = true;
 scene.add("Reference clay", Volume{}, {{.30f, 0, 0}, {}, 1});
 scene.select(primary);
 return scene;
}

void spatial_joint_nodes(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 const auto source = joint_node_scene();
 std::filesystem::create_directories(directory);
 const auto project = directory / "joint-nodes.dsculpt";
 source.save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "The joint graph opens a real native skinned mesh");
 Controller input(doc);
 const auto point = [&](CanvasTransform panel, float u, float v) {
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(u - .5f) * .6f, (.5f - v) * .6f, .32f}),
                                 panel.orientation, 1};
 };
 const auto aim = [&](Tile tile) {
   point(doc.frame().state->workspace.value().panel, tile.x + tile.width/2, tile.y + tile.height/2);
 };
 const auto click = [&](Tile tile) { aim(tile); input.click(1); };
 const auto mount = [&](size_t owner = 0) {
   auto &hand = input.f.hands[owner];
   hand.tracked.squeeze = 1; input.send();
   hand.joystick = true; input.send();
   hand.joystick = false; hand.tracked.squeeze = 0; input.send();
 };
 const auto open = [&] { mount(); click(tab(4)); click(joints_tab); };
 const auto control = [&](size_t i) { click(object_node_control_tile(Page::Joints, i)); };
 const auto graph = [&] { return doc.frame().state->workspace.value().object_nodes; };
 const auto ready = [&] {
   if (!doc.wait_asset() || !doc.wait_mesh() || !doc.frame().state->error.empty())
     throw std::runtime_error("Rig worker: " + doc.frame().state->error);
 };
 open();
 check(doc.frame().state->workspace->page == Page::Joints && graph().pages == 2 &&
       graph().nodes[3].name == "Hand" && graph().nodes[3].parent_name == "Wrist",
       "Joint cards retain their named parent even when that parent is on a different page");
 click(projection_page_tile(true));
 aim(object_node_tile(1)); input.f.hands[1].tracked.trigger = 1; input.send();
 aim(object_node_tile(0)); input.f.hands[1].tracked.trigger = 0; input.send();
 check(doc.frame().state->rig_joint == 0, "Off-card release leaves the brush and pose targets alone");
 aim(object_node_tile(1)); input.f.hands[1].tracked.trigger = 1; input.send();
 doc.object_visibility(source.objects()[2].id, false);
 input.f.hands[1].tracked.trigger = 0; input.send();
 check(!graph().press && doc.frame().state->rig_joint == 0, "A changed document rejects a held joint card");
 doc.object_visibility(source.objects()[2].id, true);
 const auto base = doc.copy_scene().encode();
 click(object_node_tile(1));
 check(graph().active == 7 && doc.frame().state->rig_joint == 7 && doc.copy_scene().encode() == base,
       "Selecting Wrist updates the existing joint target without changing the saved scene");
 click(joint_children_tile);
 check(graph().joints.scope == 7 && graph().nodes[0].id == 3 && graph().count == 1,
       "Children displays the selected joint's immediate hierarchy");
 click(object_node_tile(0));
 check(graph().active == 3 && graph().joints.parent == 7, "The child becomes the actual active rig joint");
 click(tab(size_t(Page::History)));
 const auto return_graph = doc.frame().state->workspace->history.return_graph;
 check(return_graph && return_graph->page == Page::Joints,
       "History offers a direct return to the originating joint graph");
 click(close_tab); mount(1);
 check(doc.frame().state->workspace->page == Page::History &&
       doc.frame().state->workspace->history.return_graph.has_value(),
       "Closing and reopening History on the other hand keeps the return control");
 click(history_return_tile);
 check(doc.frame().state->workspace->owner == 1 && doc.frame().state->workspace->page == Page::Joints &&
       graph().joints.scope == 7 && graph().active == 3 && graph().count == 1 && !graph().press &&
       doc.copy_scene().encode() == base,
       "Reopening on the other hand keeps the joint branch and focused child with a fresh press state");
 click(joint_parent_tile);
 check(graph().active == 7 && graph().page == 1 && !graph().joints.scope,
       "Parent returns to its real card on the other page");
 click(joint_children_tile); click(object_node_tile(0)); click(joint_all_tile);
 check(graph().active == 3 && graph().page == 0 && !graph().joints.scope,
       "All joints preserves the chosen joint and reveals its original page");
 click(joint_parent_tile); click(joint_children_tile); click(object_node_tile(0));
 click(close_tab);
 doc.object_visibility(source.objects()[2].id, false);
 mount();
 check(doc.frame().state->workspace->page == Page::Joints && !graph().joints.scope && graph().active == 3 &&
       graph().pages == 2 && !graph().press, "An edit while closed rebuilds the joint browse context from the live rig");
 doc.object_visibility(source.objects()[2].id, true);
 click(joint_parent_tile);
 const auto pose_slider = [&](float fraction) {
   point(doc.frame().state->panel, (100.f + 420.f * fraction) / 640.f, 240.f / 640.f);
   input.click(1);
 };
 const auto &pointer = input.f.hands[1];
 const auto trigger = [&](bool held) { input.f.hands[1].tracked.trigger = held ? 1.f : 0.f; input.send(); };
 for (size_t lost : {size_t(0), size_t(1)}) {
   control(0);
   pose_slider(.75f);
   const auto before_loss = doc.frame().state;
   check(before_loss->controls.parameter == VrParameter::RigRotation && before_loss->controls.value[0] > 45,
         "A changed Wrist rotation is staged before the tracking interruption");
   point(before_loss->panel, 470.f / 640.f, 609.f / 640.f);
   trigger(true);
   check(doc.frame().state->controls.pressed_button == VrControlButton::Apply &&
         !doc.frame().state->asset_busy && doc.copy_scene().encode() == base,
         "A held Apply is visible and queues no joint edit");
   input.f.hands[lost].tracked.valid = false;
   input.send();
   const auto interrupted = doc.frame().state;
   check(!interrupted->workspace && interrupted->controls.parameter == VrParameter::None &&
         !interrupted->asset_busy && doc.copy_scene().encode() == base,
         "Losing either controller cancels the mounted joint pose even as Apply is pressed");
   input.f.hands[lost].tracked.valid = true;
   input.send();
   check(doc.frame().state->controls.parameter == VrParameter::None && !doc.frame().state->asset_busy &&
         doc.copy_scene().encode() == base, "Tracking recovery cannot reuse the held Apply trigger");
   input.f.hands[1].tracked.trigger = 0;
   input.send();
   open();
   check(graph().active == 7 && graph().page == 1, "A deliberate reopen finds the live Wrist card");
 }
 control(0);
 check(doc.frame().state->controls.parameter == VrParameter::RigRotation &&
       doc.frame().state->controls.title == "Wrist rotation delta", "Pose rotation binds the named joint to the shared control");
 pose_slider(.75f);
 const auto panel = doc.frame().state->panel;
 const auto apply = [&] { point(panel, 470.f / 640.f, 609.f / 640.f); };
 const auto cancel = [&] { point(panel, 170.f / 640.f, 609.f / 640.f); };
 apply(); trigger(true);
 const auto old_other_aim = input.f.hands[0].tracked.aim;
 input.f.hands[0].tracked.aim = pointer.tracked.aim;
 input.click(0);
 input.f.hands[0].tracked.aim = old_other_aim;
 check(doc.frame().state->controls.pressed_button == VrControlButton::Apply &&
       !doc.frame().state->asset_busy && doc.copy_scene().encode() == base,
       "The second hand cannot release or replace a held Apply");
 cancel(); trigger(false);
 check(doc.frame().state->controls.parameter == VrParameter::RigRotation &&
       doc.frame().state->controls.pressed_button == VrControlButton::None && doc.copy_scene().encode() == base,
       "Releasing on Cancel after pressing Apply leaves the staged rotation open");
 apply(); trigger(true);
 point(panel, .5f, .8f); input.send();
 apply(); trigger(false);
 check(doc.frame().state->controls.parameter == VrParameter::RigRotation && doc.copy_scene().encode() == base,
       "Leaving the confirmation and returning with the trigger held disarms it");
 cancel(); trigger(true);
 check(doc.frame().state->controls.pressed_button == VrControlButton::Cancel &&
       doc.frame().state->controls.parameter == VrParameter::RigRotation, "Cancel also waits for release");
 trigger(false); input.send();
 check(doc.frame().state->workspace && graph().active == 7 && doc.copy_scene().encode() == base,
       "Releasing Cancel returns to the same joint without changing the pose");
 control(0); pose_slider(.75f);
 input.f.hands[1].joystick = true; input.send();
 check(doc.frame().state->controls.pressed_button == VrControlButton::Apply && doc.copy_scene().encode() == base,
       "The thumbstick confirms only after its release");
 input.f.hands[1].joystick = false; input.send(); ready();
 input.send();
 check(doc.frame().state->workspace && doc.copy_scene().encode() != base && doc.undo() && doc.wait_mesh(),
       "Releasing the thumbstick publishes the staged pose and Undo restores its starting point");
 const auto accept_pose = [&] {
   control(0); pose_slider(.75f);
   point(doc.frame().state->panel, 470.f / 640.f, 609.f / 640.f);
   input.click(1);
 };
 const auto pending_pose = [&] {
   const auto state = doc.frame().state;
   return state->workspace && state->workspace->page == Page::Joints && state->workspace->object_nodes.edit_busy &&
       state->workspace->object_nodes.active == 7 && state->workspace->object_nodes.page == 1 &&
       state->can_cancel_asset && state->can_save_after_asset;
 };
 {
   HoldAuthoringWorker hold(AuthoringWork::PoseJoint);
   accept_pose(); hold.wait_for_worker();
   check(pending_pose() && doc.copy_scene().encode() == base,
         "A pending pose keeps Wrist and the worker controls in the original joint tray");
   input.f.hands[0].tracked.valid = false;
   input.f.hands[0].tracked.trigger = 1;
   input.send();
   check(!doc.frame().state->workspace, "Grip loss parks the accepted pose");
   input.mount(1);
   check(pending_pose() && doc.frame().state->workspace->owner == 1 && !graph().press,
         "Wrist and the same pose worker reopen with the remaining tracked controller");
   input.aim_tray(0, asset_tray_cancel_tile);
   input.f.hands[0].tracked.valid = true; input.send();
   input.f.hands[0].tracked.trigger = 0; input.send();
   check(pending_pose() && !doc.asset_status().cancelling,
         "A held trigger on the recovered controller cannot cancel the parked pose");
   click(asset_tray_save_tile);
   click(asset_tray_cancel_tile);
   check(doc.asset_status().cancelling && !doc.frame().state->can_save_after_asset,
         "Cancelling the pending pose disarms its queued Save");
 }
 ready();
 check(!graph().edit_busy && graph().page == 1 && graph().active == 7 && doc.copy_scene().encode() == base &&
       Scene::load(project).encode() == source.encode(), "Cancelled pose preserves the selected joint, scene, and open file");
 {
   HoldAuthoringWorker hold(AuthoringWork::PoseJoint);
   accept_pose(); hold.wait_for_worker();
   mount(0);
   check(pending_pose() && doc.frame().state->workspace->owner == 0,
         "Switching controllers keeps Wrist and its pending pose work controls");
   click(asset_tray_save_tile);
   check(Scene::load(project).encode() == source.encode(), "Queued pose Save waits for the worker result");
   click(close_tab);
 }
 ready();
 for (size_t i = 0; i < 1000 && doc.frame().state->dirty; ++i)
   std::this_thread::sleep_for(std::chrono::milliseconds(2));
 check(!doc.frame().state->dirty && Scene::load(project).encode() == doc.copy_scene().encode(),
       "Ordered Save writes the exact accepted pose to the open file after the handoff");
 check(!doc.frame().state->workspace, "Completing the parked pose keeps its tray closed");
 input.mount(1);
 check(doc.frame().state->workspace && doc.frame().state->workspace->page == Page::Joints &&
       graph().page == 1 && graph().active == 7,
       "Pose Apply returns to the original joint graph page");
 input.mount(0);
 const auto posed = doc.copy_scene();
 const auto &pose = posed.active().deformation->pose;
 check(std::abs(pose.at(7).rotation.x - std::sqrt(.5f)) < 1e-4f && pose.at(3).rotation.x == 0,
       "The pose worker rotates Wrist around its local axis and preserves the child's local rotation");
 click(node_document_tile(Page::Joints, 0));
 check(doc.copy_scene().encode() == base && graph().active == 7 && graph().page == 1,
       "Undo in Rig joints restores the exact pose and retains the selected joint's page");
 click(node_document_tile(Page::Joints, 1));
 check(doc.copy_scene().encode() == posed.encode() && doc.frame().state->workspace->page == Page::Joints,
       "Redo in Rig joints keeps the pose controls in reach");
 click(tab(size_t(Page::History)));
 check(displayed_history_card(doc, -1).edit == Edit::PoseJoint &&
       displayed_history_card(doc, -1).target.joint == "Wrist" && displayed_history_card(doc, 0).target.joint == "Wrist",
       "History records the authored pose as a joint edit and names Wrist");
 click(history_node(0));
 check(doc.copy_scene().encode() == base && doc.frame().state->workspace->history.return_graph.has_value(),
       "Undo in History keeps the same joint graph available");
 click(history_node(2));
 click(history_return_tile);
 check(doc.copy_scene().encode() == posed.encode() && doc.frame().state->workspace->page == Page::Joints &&
       graph().page == 1 && graph().active == 7, "Redo and return recover the live pose and original joint page");
 check(doc.undo() && doc.wait_mesh(), "The weight stroke starts from the original rig pose");
 doc.save_async(project).get();
 control(2);
 check(doc.frame().state->weights.locks[7] && graph().nodes[1].locked,
       "The mounted lock control changes the actual weight lock for Wrist");
 control(2);
 check(!doc.frame().state->weights.locks[7], "Unlock clears only the selected influence lock");
 doc.configure_selection(true);
 control(1);
 const auto tools = [&] { return doc.frame().state->workspace.value(); };
 check(tools().page == Page::Tools && tools().weight_paint.object == source.active().id &&
       doc.frame().state->weights.enabled && doc.frame().state->rig_joint == 7 &&
       !doc.frame().state->selection_mode && !doc.frame().state->hierarchy_open && doc.frame().state->selection_focus,
       "Paint weights opens mounted Tools on the selected joint and keeps object focus");
 check(doc.wait_mesh(), "The matching joint heatmap and picking surface are ready");
 click(joints_tab);
 check(tools().page == Page::Joints && graph().page == 1 && graph().active == 7,
       "Tools returns to the same named joint and graph page");
 click(tab(0));
 click(tool_slot(1));
 check(tools().page == Page::Tools && tools().tool_controls[1].active && doc.frame().state->rig_joint == 7,
       "Changing the weight brush keeps Tools mounted on Wrist");
 click(tool_slot(0));
 click(tool_slot(4)); click(tool_slot(5));
 check(tools().page == Page::Tools && doc.frame().state->rig_joint == 7 && doc.wait_mesh(),
       "Previous and Next joint stay on mounted Tools and restore Wrist's weight view");
 const auto tip = [&] {
   input.point(1, {-.073f, -.077f, 0}, true);
   input.f.hands[1].tracked.grip.position.z -= .016f;
   input.send();
 };
 const auto squeeze = [&](float pressure) { input.f.hands[1].tracked.trigger = pressure; input.send(); };
 // A press on an empty part of the panel is still reserved to the tray.
 aim({.45f, .29f, .1f, .02f}); input.send(); squeeze(.3f);
 tip(); squeeze(1);
 check(!tools().weight_paint.pointer && !doc.frame().state->weight_samples,
       "An in-progress tray press cannot become a weight stroke");
 squeeze(0); squeeze(.3f);
 check(tools().weight_paint.pointer == 1 && doc.frame().state->weight_samples > 0,
       "A light squeeze off the panel contributes an actual weight sample");
 aim(tool_slot(2)); input.send();
 tip(); squeeze(1); squeeze(0);
 check(!tools().weight_paint.pointer && !doc.frame().state->asset_busy &&
       doc.copy_scene().encode() == base && tools().tool_controls[0].active,
       "Crossing the panel cancels exactly, preserves the brush and requires a fresh squeeze");
 squeeze(.3f);
 input.f.hands[1].tracked.aimValid = false; input.send();
 input.f.hands[1].tracked.aimValid = true; squeeze(0);
 check(!tools().weight_paint.pointer && !doc.frame().state->asset_busy && doc.copy_scene().encode() == base,
       "Losing the painting hand's aim cancels without a history entry");
 squeeze(.3f);
 input.f.hands[0].tracked.valid = false; input.send();
 check(!doc.frame().state->workspace && !doc.frame().state->stroking && doc.copy_scene().encode() == base,
       "Losing the tray hand cancels the painting hand's held stroke");
 input.f.hands[0].tracked.valid = true; squeeze(0); mount();
 check(!tools().weight_paint.object, "A freshly mounted tray requires arming the weight brush");
 click(paint_with_tray_tile); tip(); squeeze(1);
 check(tools().weight_paint.pointer == 1 && doc.frame().state->weight_samples > 0,
       "The rearmed Tools tray admits a separate intentional stroke");
 const auto recovered = [&](size_t owner) {
   const auto state = doc.frame().state;
   return state->workspace && state->workspace->owner == owner && state->workspace->page == Page::Tools &&
       state->workspace->weight_paint.object == source.active().id && state->workspace->weight_paint.finishing &&
       state->workspace->weight_paint.can_save && state->workspace->weight_paint.can_cancel && state->rig_joint == 7;
 };
 const auto rejected_path = directory / "cancelled-stroke.dsculpt";
 std::future<void> rejected_save;
 {
   HoldAuthoringWorker hold(AuthoringWork::PaintWeights);
   squeeze(0); hold.wait_for_worker();
   auto &lost = input.f.hands[0].tracked;
   lost.valid = lost.aimValid = false; lost.trigger = 1; input.send();
   check(!doc.frame().state->workspace && doc.copy_scene().encode() == base,
         "Grip tracking loss parks the accepted weight stroke");
   input.send();
   mount(1);
   check(recovered(1), "The tracked hand recovers Cancel and Save for the same Wrist stroke");
   input.aim_tray(0, weight_tray_cancel_tile); lost.valid = lost.aimValid = true; input.send();
   lost.trigger = 0; input.send();
   check(recovered(1) && !doc.asset_status().cancelling,
         "The recovered controller must release a held trigger before cancelling the stroke");
   click(paint_tray_save_tile);
   rejected_save = doc.save_async(rejected_path);
   click(weight_tray_cancel_tile);
   check(doc.asset_status().cancelling && !tools().weight_paint.can_save,
         "Cancel work retires the pending weight result and disables its Save");
 }
 ready();
 check(rejects([&] { rejected_save.get(); }) && !std::filesystem::exists(rejected_path) &&
       tools().page == Page::Tools && !tools().weight_paint.finishing && doc.copy_scene().encode() == base &&
       Scene::load(project).encode() == source.encode(), "Cancelling the worker preserves the scene and the adopted file");
 input.send(); mount(0);
 tip(); squeeze(1);
 check(tools().owner == 0 && tools().weight_paint.pointer == 1 && doc.frame().state->weight_samples > 0,
       "The next stroke uses the free controller while the other hand holds Tools");
 {
   HoldAuthoringWorker hold(AuthoringWork::PaintWeights);
   squeeze(0); hold.wait_for_worker();
   const auto state = doc.frame().state;
   check(tools().page == Page::Tools && tools().weight_paint.finishing && tools().weight_paint.can_save &&
         state->can_save_after_asset && doc.copy_scene().encode() == base,
         "The mounted Tools tray can queue Save while the released weight stroke prepares its result");
   doc.cancel_spatial_menu(); input.send();
   mount(1);
   check(recovered(1), "The other controller recovers the pending Wrist stroke after Escape");
   mount(0);
   check(recovered(0), "Moving the live tray back retains the armed brush and ordered Save");
   click(paint_tray_save_tile);
   check(Scene::load(project).encode() == source.encode(), "Queued weight Save has not overwritten the accepted file early");
   click(close_tab);
 }
 ready();
 check(!doc.frame().state->workspace, "Accepted weight work can publish while the tray stays closed");
 mount(0);
 check(tools().page == Page::Tools && tools().weight_paint.object == source.active().id &&
       !tools().weight_paint.finishing && doc.frame().state->rig_joint == 7,
       "Remounting after publication restores the accepted Wrist brush");
 const auto painted = doc.copy_scene();
 const auto &row = painted.active().deformation->skin->vertices[0];
 const auto wrist = std::ranges::find(row, 7u, &Influence::joint);
 check(wrist != row.end() && wrist->weight > .4f &&
       painted.active().painted->encode() == source.active().painted->encode(),
       "The tracked weight stroke increases Wrist's real influence and preserves texture paint");
 check(doc.undo() && doc.copy_scene().encode() == base && tools().weight_paint.object == source.active().id &&
       doc.redo() && doc.copy_scene().encode() == painted.encode() && tools().weight_paint.object == source.active().id,
       "Undo and Redo restore the exact weights and keep mounted painting armed on the same joint");
 doc.save_async(directory / "ordered.dsculpt").get();
 check(Scene::load(project).encode() == painted.encode() && tools().page == Page::Tools &&
       !tools().weight_paint.finishing && tools().previous_edit == Edit::PaintWeights,
       "Ordered Save preserves the accepted wrist weights and the mounted History records the stroke by name");
 click(tool_slot(4)); click(tab(size_t(Page::History)));
 check(doc.frame().state->rig_joint == 6 && displayed_history_card(doc, -1).target.joint == "Wrist" &&
       displayed_history_card(doc, 0).target.joint == "Wrist",
       "History names the joint painted by the stroke after the live joint changes");
 click(tab(size_t(Page::Tools))); click(tool_slot(5));
 click(close_tab);
 doc.weight_settings(doc.frame().state->weights, 6);
 ready(); mount(0);
 check(tools().page == Page::Tools && !tools().weight_paint.object && doc.frame().state->rig_joint == 6,
       "Changing the active joint while Tools is closed disarms the previous brush");
 click(tool_slot(5));
 click(paint_with_tray_tile);
 check(doc.undo(), "The weight stroke can become an archived branch");
 doc.object_visibility(source.objects()[2].id, false);
 const auto forked = doc.copy_scene().encode();
 click(joints_tab); click(tab(size_t(Page::History))); click(history_branches_tab);
 check(tools().history.return_graph.has_value(), "The originating graph remains available while browsing branches");
 check(tools().history.branches[0].target.joint == "Wrist", "The branch list keeps the accepted stroke's joint");
 click(history_browse_tile(0));
 check(tools().history.cards[0].target.joint == "Wrist", "Browsing the archived state previews the painted joint");
 click(history_card_tile(0));
 check(!tools().history.return_graph && !tools().object_nodes.object,
       "Restoring an archived branch drops the old graph even when it reuses the same object and joint indices");
 click(tab(size_t(Page::Tools)));
 check(tools().weight_paint.available && !tools().weight_paint.object && doc.frame().state->rig_joint == 7 &&
       doc.copy_scene().encode() == painted.encode(),
       "An archived branch restores the scene and disarms weight painting even when the joint index matches");
 ready();
 tip(); squeeze(1); squeeze(0);
 check(!doc.frame().state->weight_samples && doc.copy_scene().encode() == painted.encode(),
       "Off-tray input cannot paint weights on the restored branch before rearming");
 click(paint_with_tray_tile);
 check(doc.undo() && !tools().weight_paint.object && doc.copy_scene().encode() == forked,
       "Undo across the archived branch restore disarms the rearmed weight brush");
 click(paint_with_tray_tile);
 check(doc.redo() && !tools().weight_paint.object && doc.copy_scene().encode() == painted.encode(),
       "Redo across the archived branch restore also disarms the rearmed weight brush");
 click(tab(4));
 const auto state = doc.frame().state;
 const auto &object_nodes = state->workspace->graph;
 const auto reference = std::ranges::find(object_nodes.nodes, NodeKey{source.objects()[1].id, false}, &Node::key);
 if (reference == object_nodes.nodes.end()) throw std::runtime_error("Expected a locked rig object card");
 click(node_tile(object_nodes, *reference)); click(joints_tab); click(object_node_tile(3));
 check(!graph().editable && !graph().can_activate && graph().active == 3 && doc.frame().state->rig_joint == 7,
       "Locked rig hierarchy inspection leaves the active mesh's joint target intact");
 click(tab(size_t(Page::History))); click(history_return_tile);
 check(tools().page == Page::Joints && graph().active == 3 && graph().object == source.objects()[1].id &&
       !graph().editable && doc.frame().state->rig_joint == 7,
       "History returns to the read-only rig without taking the editing target");
 click(tab(size_t(Page::History)));
 doc.select_object(source.objects()[2].id);
 click(history_return_tile);
 check(tools().page == Page::History && !tools().history.return_graph,
       "Changing the active mesh removes the old return action");
 doc.finish_spatial();
}

Scene tool_scene(bool paint) {
 Scene scene;
 const auto clay = scene.active().id;
 Volume field(.04f);
 Brush seed; seed.radius = .24f; seed.blend = 0;
 field.begin_stroke(); field.stamp(seed); field.end_stroke(); field.fill_mask(.7f);
 scene.active().volume = std::make_shared<Volume>(field.geometry_snapshot());
 const auto group = scene.add_group("Rig");
 const auto mesh = scene.add("Skinned surface", Volume{});
 const auto plane = face();
 auto painted = std::make_shared<PaintedMesh>(plane, 64);
 Brush ink; ink.radius = .065f; ink.normal = {0, 0, 1};
 painted->begin_stroke(); painted->stamp(ink, PaintSettings{});
 if (!painted->end_stroke()) throw std::runtime_error("Tool tray fixture did not retain the painted base layer");
 scene.object(mesh).painted = std::move(painted);
 scene.object(mesh).mesh_active = true;
 scene.object(mesh).group = group;
 DeformationState deform(plane);
 deform.skeleton = Skeleton{{{"Root", -1, {}, .25f}, {"Tip", 0, {{0, .1f, 0}}, .1f}}};
 deform.skin = SkinWeights{};
 deform.skin->vertices.assign(plane.positions.size(), {{0, 1}});
 scene.set_deformation(mesh, deform);
 scene.select(paint ? mesh : clay);
 return scene;
}

void spatial_mask_tray(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "mask.dsculpt";
 auto source = tool_scene(false);
 const auto first = source.active().id, painted = source.objects()[1].id;
 const auto second = source.duplicate(first);
 source.object(second).name = "Secondary clay";
 source.object(second).transform.position = {.8f, 0, 0};
 const auto detail = source.object(second).volume->add_layer("Detail");
 source.select(first);
 source.save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "The multi-object project with a partial sculpt mask opens");
 Controller input(doc);
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 size_t pointing = 1;
 const auto aim = [&](Tile box) { input.aim_tray(pointing, box); };
 const auto click = [&](Tile box) { aim(box); input.click(pointing); };
 const auto tool = [&](std::string_view label) {
   const auto tray = view();
   for (size_t i = 0; i < tray.tool_count; ++i) {
     if (label != tray.tool_controls[i].label) continue;
     click(tool_slot(i));
     return;
   }
   throw std::runtime_error("Missing mask tool " + std::string(label));
 };
 auto &driver = input.f.hands[0];
 driver.tracked.squeeze = 1; input.send();
 driver.joystick = true; input.send();
 driver.joystick = false; driver.tracked.squeeze = 0; input.send();
 click(sculpt_with_tray_tile);
 tool("Edit mask");
 tool("Remove protection");
 const auto masked = doc.copy_scene().encode();
 const size_t owner = view().owner;
 auto &holder = input.f.hands[owner].tracked;
 const auto still_working = [&](size_t controller) {
   const auto state = doc.frame().state;
   return state->workspace && state->workspace->owner == controller && state->workspace->page == Page::Tools &&
       state->workspace->tools_busy && state->workspace->sculpt_target == SculptBrushTarget{first, std::nullopt} &&
       state->can_save_after_asset && state->can_cancel_asset;
 };
 {
   HoldAuthoringWorker hold(AuthoringWork::FillMask);
   tool("Fill mask"); hold.wait_for_worker();
   check(still_working(owner) && doc.copy_scene().encode() == masked,
         "Fill keeps Tools mounted while only the detached mask changes");
   holder.valid = holder.aimValid = false; holder.trigger = 1; input.send();
   check(!doc.frame().state->workspace, "Losing the tray holder parks the accepted mask job");
   input.mount(1); pointing = 0;
   check(still_working(1), "The tracked hand recovers the original mask job and its Save control");
   aim(asset_tray_cancel_tile); holder.valid = holder.aimValid = true; input.send();
   holder.trigger = 0; input.send();
   check(still_working(1) && !doc.asset_status().cancelling,
         "A trigger held across recovery cannot cancel the mask job");
   click(asset_tray_save_tile);
   click(asset_tray_cancel_tile);
 }
 check(doc.wait_asset() && !view().tools_busy && view().sculpt_target == SculptBrushTarget{first, std::nullopt} &&
       doc.copy_scene().encode() == masked, "Cancel returns to the same brush with the exact source mask");
 input.send();
 {
   HoldAuthoringWorker hold(AuthoringWork::FillMask);
   tool("Fill mask"); hold.wait_for_worker();
   check(Scene::load(project).encode() == source.encode(), "Cancellation skips its queued Save");
   doc.cancel_spatial_menu(); input.send();
   check(!doc.frame().state->workspace, "Escape closes Tools while its accepted mask job keeps running");
   input.mount(owner); pointing = 1;
   check(still_working(owner), "Remounting after Escape recovers the same pending Fill controls");
   click(asset_tray_save_tile);
   input.point(1, {.12f, 0, .18f}, true);
   input.f.hands[1].tracked.trigger = .8f;
   input.send();
 }
 check(doc.wait_asset() && doc.wait_mesh(), "Fill publishes its accepted mask");
 input.send();
 check(view().page == Page::Tools && view().owner == owner && view().sculpt_target == SculptBrushTarget{first, std::nullopt} &&
       !view().sculpt_stroke && !doc.frame().state->stroking && view().previous_edit == Edit::FillSculptMask,
       "The mounted brush cannot start while a trigger is held across worker completion");
 input.f.hands[1].tracked.trigger = 0; input.send();
 const auto filled = doc.copy_scene().encode();
 check(doc.copy_volume().mask_sample({}) == 1 && filled["objects"][1] == masked["objects"][1] &&
       filled["objects"][2] == masked["objects"][2] &&
       filled["objects"][0]["volume"]["samples"] == masked["objects"][0]["volume"]["samples"],
       "Fill changes only the intended object's protection");
 const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
 while (doc.frame().state->dirty && std::chrono::steady_clock::now() < deadline)
   std::this_thread::sleep_for(std::chrono::milliseconds(10));
 check(!doc.frame().state->dirty && Scene::load(project).encode() == filled, "Save when ready writes the exact accepted mask");
 check(doc.undo() && doc.copy_scene().encode() == masked && doc.redo() && doc.copy_scene().encode() == filled,
       "Undo and Redo restore the exact mask and scene");
 tool("Invert mask");
 check(doc.wait_asset() && doc.copy_volume().mask_sample({}) == 0 && view().previous_edit == Edit::InvertSculptMask &&
       view().sculpt_target == SculptBrushTarget{first, std::nullopt}, "Invert returns to the armed mask brush and records its own history entry");
 input.send();
 tool("Fill mask"); check(doc.wait_asset(), "A second Fill completes");
 input.send();
 {
   HoldAuthoringWorker hold(AuthoringWork::FillMask);
   tool("Clear mask"); hold.wait_for_worker();
   click(close_tab);
 }
 check(doc.wait_asset() && !doc.frame().state->workspace && doc.copy_volume().mask_sample({}) == 0,
       "An accepted Clear can finish with the tray closed");
 input.mount(1); pointing = 0;
 check(view().page == Page::Tools && view().owner == 1 && view().previous_edit == Edit::ClearSculptMask &&
       view().sculpt_target == SculptBrushTarget{first, std::nullopt}, "Clear returns to the same brush on the other hand");
 input.mount(owner); pointing = 1;
 input.send();
 click(tab(size_t(Page::Selection)));
 doc.select_objects(std::array{painted, first, second}, ObjectSelection::Replace);
 click(tab(size_t(Page::Tools)));
 check(!view().sculpt_target && !view().sculpt_save_available && view().sculpt_available,
       "Changing the active sculpt object in Selection disarms the previous brush");
 const auto before_handoff = doc.copy_scene().encode();
 input.point(1, {.92f, 0, .18f}, true); input.click(1);
 check(doc.copy_scene().encode() == before_handoff, "An off-tray press cannot edit the newly selected sculpt");
 click(tab(size_t(Page::Nodes)));
 const std::vector<uint64_t> selection{painted, second, first};
 doc.select_objects(selection, ObjectSelection::Replace);
 check(view().graph.selected == NodeKey{second, false} && view().graph.can_sculpt && doc.copy_scene().active().id == first,
       "Nodes offers Sculpt for the eligible inspected card while another object is active");
 const auto before_launch = doc.copy_scene().encode();
 auto &pointer = input.f.hands[1].tracked;
 aim(node_sculpt_tile); pointer.trigger = 1; input.send();
 check(view().graph.editor_press && view().page == Page::Nodes && doc.copy_scene().encode() == before_launch,
       "A held Sculpt shortcut keeps the current object active");
 aim(tab(size_t(Page::Tools))); pointer.trigger = 0; input.send();
 check(!view().graph.editor_press && view().page == Page::Nodes && view().graph.selected == NodeKey{second, false} &&
       doc.frame().state->selected_objects == selection && doc.copy_scene().encode() == before_launch,
       "Releasing away from Sculpt keeps the inspected card and selection intact");
 click(node_sculpt_tile);
 check(view().page == Page::Tools && view().sculpt_target == SculptBrushTarget{second, detail} && view().owner == owner &&
       doc.frame().state->active_sculpt_layer == detail && doc.frame().state->selected_objects == selection &&
       view().tool_context == "Secondary clay / Detail", "The Sculpt shortcut arms the exact card and its named layer");
 tool("Carve");
 input.point(1, {.92f, 0, .18f}, true); input.send(); input.click(1);
 const auto edited = doc.copy_scene().encode();
 check(edited["objects"][0] == before_handoff["objects"][0] && edited["objects"][1] == before_handoff["objects"][1] &&
       edited["objects"][2] != before_handoff["objects"][2] && view().previous_edit == Edit::Sculpt,
       "The next stroke edits the named sculpt layer and preserves the other objects");
 click(paint_tray_save_tile);
 const auto handoff_save = std::chrono::steady_clock::now() + std::chrono::seconds(10);
 while (doc.frame().state->dirty && std::chrono::steady_clock::now() < handoff_save)
   std::this_thread::sleep_for(std::chrono::milliseconds(10));
 check(Scene::load(project).encode() == edited && doc.undo() && doc.copy_scene().encode() == before_handoff,
       "Mounted Save and Undo follow the explicitly armed sculpt object");
 check(view().sculpt_target == SculptBrushTarget{second, detail}, "Undo keeps sculpt input armed on the same layer");
 tool("Next sculpt layer");
 const auto base_layer = doc.frame().state->active_sculpt_layer;
 check(base_layer != detail && view().sculpt_target == SculptBrushTarget{second, base_layer},
       "Next sculpt layer explicitly retargets the armed brush");
 tool("Next sculpt layer");
 check(view().sculpt_target == SculptBrushTarget{second, detail}, "The mounted brush can explicitly cycle back to Detail");
 click(layer_brush_tile);
 click(object_node_control_tile(Page::Layers, 0));
 const auto layered = doc.copy_scene().encode();
 click(tab(size_t(Page::Tools)));
 input.point(1, {.92f, 0, .18f}, true); input.click(1);
 check(!view().sculpt_target && doc.copy_scene().encode() == layered,
       "A changed Layers target requires explicit arming before an off-tray press");
 click(layer_brush_tile);
 click(layer_brush_tile);
 check(view().sculpt_target == SculptBrushTarget{second, doc.frame().state->active_sculpt_layer} &&
       doc.frame().state->active_sculpt_layer != detail,
       "The mounted brush can explicitly arm a new sculpt layer");
 click(tab(size_t(Page::History)));
 click(history_node(0));
 click(tab(size_t(Page::Tools)));
 check(!view().sculpt_target && doc.frame().state->active_sculpt_layer == detail &&
       doc.copy_scene().encode() == before_handoff, "Undo disarms sculpt input when it restores another layer");
 click(sculpt_with_tray_tile);
 tool("Edit mask");
 check(view().sculpt_target == SculptBrushTarget{second, std::nullopt} && doc.frame().state->sculpt_settings.mask_edit,
       "The user can explicitly switch an armed sculpt brush to mask editing");
 check(doc.undo() && !view().sculpt_target && !doc.frame().state->sculpt_settings.mask_edit &&
       doc.copy_scene().encode() == before_handoff, "Undo disarms a mask brush when it restores sculpt mode");
 click(sculpt_with_tray_tile);
 auto mask = doc.frame().state->sculpt_settings;
 mask.mask_edit = true;
 doc.sculpt_settings(mask);
 check(view().page == Page::Tools && !view().sculpt_target,
       "A mask mode change from outside mounted Tools retires the armed sculpt layer");
 input.send(); click(sculpt_with_tray_tile);
 check(view().sculpt_target == SculptBrushTarget{second, std::nullopt}, "The current object can arm its own mask");
 doc.cancel_spatial_menu(); input.send();
 doc.select_object(first);
 input.mount(1);
 check(view().page == Page::Tools && !view().sculpt_target,
       "An active object change while Tools is closed retires its previous mask brush");
 doc.finish_spatial();
}

void tool_trays() {
 using namespace spatial_workspace;
 Document doc;
 const auto original = tool_scene(false);
 const auto clay = original.active().id, mesh = original.objects().back().id;
 doc.replace(original);
 auto ready = [&] { check(doc.wait_mesh() && doc.frame().state->error.empty(), "The accepted tool state has a current surface"); };
 ready();
 Controller input(doc);
 const auto open = [&] {
   auto &hand = input.f.hands[0];
   hand.tracked.squeeze = 1; input.send();
   hand.joystick = true; input.send();
   hand.joystick = false; hand.tracked.squeeze = 0; input.send();
 };
 const auto aim = [&](Tile box) {
   const auto state = doc.frame().state;
   if (!state->workspace) throw std::runtime_error("Expected a mounted tool tray");
   const auto &panel = state->workspace->panel;
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(box.x + box.width/2 - .5f) * .6f,
       (.5f - box.y - box.height/2) * .6f, .32f}), panel.orientation, 1};
 };
 const auto click = [&](Tile box) { aim(box); input.click(1); };
 const auto control = [&](std::string_view label) {
   const auto state = doc.frame().state;
   if (!state->workspace) throw std::runtime_error("Expected mounted tools");
   const auto &view = *state->workspace;
   for (size_t i = 0; i < view.tool_count; ++i)
     if (label == view.tool_controls[i].label) return std::pair{i, view.tool_controls[i]};
   throw std::runtime_error("Missing mounted tool " + std::string(label));
 };
 const auto tool = [&](std::string_view label) { click(tool_slot(control(label).first)); };

 open();
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 const auto point = [&] { input.point(1, {.12f, 0, .18f}, true); };
 const auto trigger = [&](float pressure) {
   input.f.hands[1].tracked.trigger = pressure;
   input.send();
 };
 const auto initial = doc.copy_scene().encode();
 const auto initial_geometry = doc.copy_volume().voxels();
 point(); input.click(1);
 check(view().sculpt_available && !view().sculpt_target && doc.copy_scene().encode() == initial,
       "An off-tray press leaves the scene exact until Sculpt with tray is enabled");
 click(sculpt_with_tray_tile);
 tool("Carve");
 check(view().sculpt_target == SculptBrushTarget{clay, original.active().volume->active_layer()} && doc.frame().state->tool == Tool::Carve,
       "Choosing a sculpt brush keeps live Tools on the controller");
 aim(tool_slot(control("Carve").first)); input.send(); trigger(.8f);
 point(); input.send(); trigger(0);
 check(!view().sculpt_stroke && doc.copy_scene().encode() == initial,
       "A press begun on a brush tile cannot become a scene stroke");
 trigger(.8f);
 check(view().sculpt_stroke && doc.frame().state->stroking &&
       doc.copy_volume().voxels() != initial_geometry, "The mounted brush previews a real carve");
 aim(tool_slot(control("Carve").first)); input.send();
 point(); input.send(); trigger(0);
 check(view().sculpt_target == SculptBrushTarget{clay, original.active().volume->active_layer()} && !view().sculpt_stroke && doc.copy_scene().encode() == initial &&
       !doc.frame().state->can_undo, "Crossing the tray rolls back the complete unaccepted stroke");
 trigger(.8f);
 input.f.hands[1].tracked.aimValid = false; input.send();
 input.f.hands[1].tracked.aimValid = true; input.send(); trigger(0);
 check(!view().sculpt_stroke && doc.copy_scene().encode() == initial,
       "Losing the pointing hand cancels the stroke and blocks reentry while held");
 point(); input.send(); trigger(.8f);
 input.f.hands[0].joystick = true; input.send();
 input.f.hands[0].joystick = false; input.send();
 check(!doc.frame().state->workspace && !doc.frame().state->stroking && doc.copy_scene().encode() == initial,
       "Closing Tools cancels the stroke and a held trigger cannot restart it after dismissal");
 trigger(0); open();
 check(!view().sculpt_target, "Reopening Tools starts with its ordinary controls");
 click(sculpt_with_tray_tile);
 point(); input.send(); trigger(.28f); trigger(0);
 const auto carved = doc.copy_scene().encode();
 check(carved != initial && view().previous_edit == Edit::Sculpt && !view().sculpt_stroke && view().sculpt_save_available &&
       carved["objects"][1] == initial["objects"][1],
       "A pressure stroke below the panel threshold commits one edit and preserves the other object's paint and rig");
 trigger(.8f);
 check(view().sculpt_stroke.has_value(), "Tools owns the next held stroke");
 input.f.hands[0].redo = true; input.send();
 check(view().sculpt_stroke.has_value(), "Redo leaves a held sculpt stroke in progress");
 input.f.hands[0].redo = false; input.send();
 input.f.hands[0].undo = true; input.send(); input.send();
 input.f.hands[0].undo = false; input.send(); trigger(0);
 check(!view().sculpt_stroke && view().undo == 1 && doc.copy_scene().encode() == carved,
       "Undo during a held stroke cancels the draft without rewinding the accepted stroke or rearming the trigger");
 click(tab(size_t(Page::History))); click(history_node(0));
 check(doc.copy_scene().encode() == initial, "Mounted History undoes the exact carve");
 click(history_node(2));
 check(doc.copy_scene().encode() == carved, "Mounted History redoes the exact carve");
 click(history_node(0)); click(tab(size_t(Page::Tools)));
 check(view().sculpt_target == SculptBrushTarget{clay, original.active().volume->active_layer()} && doc.copy_scene().encode() == initial,
       "Tools resumes with its sculpt mode after a trip through History");
 tool("Clay");
 click(sculpt_with_tray_tile);

 tool("Mirror X");
 check(control("Mirror X").second.active && doc.copy_volume().sculpt_settings().symmetry_axes == 1,
       "The mounted sculpt controls toggle the real mask and sculpt mirror axis");
 tool("Edit mask");
 check(control("Add protection").second.active && control("Mask overlay").second.active,
       "The Tools tray switches to mask brushes and shows the active settings");
 tool("Mask overlay");
 check(!control("Mask overlay").second.active && !doc.copy_volume().sculpt_settings().mask_visible,
       "Mask visibility changes through the shared sculpt setting");
 tool("Remove protection");
 check(!doc.frame().state->workspace && doc.copy_volume().sculpt_settings().mask_tool == Volume::MaskTool::Subtract,
       "Picking the subtract mask brush returns to sculpting with the chosen operation");
 const auto geometry = doc.copy_volume().voxels();
 Brush mask; mask.from = mask.to = {.12f, 0, .18f}; mask.radius = .085f;
 check(doc.begin_desktop(), "The selected subtract mask brush can start a real stroke");
 doc.stamp_desktop(mask); doc.end_desktop(); ready();
 const auto field = doc.copy_volume();
 check(field.voxels() == geometry && field.mask_sample(mask.to) < .7f && field.mask_sample({-.12f, 0, .18f}) < .7f,
       "The selected subtract operation paints both sides while preserving geometry");
 check(doc.undo() && doc.copy_volume().mask_values().empty(), "The resulting mask stroke undoes exactly");

 doc.select_object(mesh); ready(); open();
 check(control("Color").second.active && !control("Next paint layer").second.enabled && control("Weight paint").second.enabled,
       "The painted selection exposes texture channels and enables weights for its rig");
 tool("Add paint layer");
 const auto created = doc.copy_scene().encode();
 check(doc.frame().state->paint_layers.size() == 2 && control("Next paint layer").second.enabled,
       "Adding a paint layer publishes an authored layer and enables switching");
 tool("Next paint layer");
 check(doc.copy_scene().encode() != created && doc.frame().state->workspace->tool_context.find("Paint 2") == std::string::npos,
       "Switching paint layers updates the actual layer and its tray label");
 click(tab(3)); click(history_node(0));
 check(doc.copy_scene().encode() == created, "Undo restores the exact former paint layer and its contents");
 click(tab(0));
 tool("Eraser"); check(control("Eraser").second.active && doc.frame().state->paint.erase, "The tray eraser shares the paint brush state");
 tool("Eraser"); tool("Roughness");
 check(!doc.frame().state->workspace && doc.frame().state->paint.channel == PaintChannel::Roughness,
       "Selecting a paint channel returns to the scene with that channel active");
 const auto before_weight = doc.copy_scene();
 open(); tool("Weight paint"); ready();
 check(control("Add").second.active && !control("Mirror weights").second.enabled,
       "The weight tray opens with the actual brush and respects the humanoid mirror requirement");
 tool("Next joint"); ready();
 check(doc.frame().state->rig_joint == 1 && doc.frame().state->workspace->tool_context.find("Tip") != std::string::npos,
       "Joint selection updates the weight overlay target and the tray label");
 tool("Lock joint"); check(control("Lock joint").second.active, "Weight joint locks are reflected on the mounted controls");
 tool("Lock joint"); tool("Replace");
 check(!doc.frame().state->workspace && doc.frame().state->weights.mode == WeightBrushMode::Replace,
       "Replace directly sets the native weight brush and returns to the scene");
 Brush weight; weight.from = weight.to = face().positions.front(); weight.radius = .08f;
 check(doc.begin_desktop(), "The selected weight brush can start a real stroke");
 doc.stamp_desktop(weight); doc.end_desktop();
 check(doc.wait_asset(), "Weight transaction drained"); ready();
 const auto after_weight = doc.copy_scene();
 check(after_weight.active().deformation->skin->vertices.front() != before_weight.active().deformation->skin->vertices.front() &&
       after_weight.active().painted->encode() == before_weight.active().painted->encode(),
       "The selected brush changes joint weights while retaining the exact texture paint archive");
 check(doc.undo() && doc.copy_scene().encode() == before_weight.encode(), "The accepted weight stroke undoes without changing paint or masks");
 const auto locked = doc.copy_scene().object(mesh);
 doc.object_properties(mesh, locked.name, true, true, locked.transform, locked.material); ready(); open();
 const auto readonly = doc.copy_scene().encode();
 check(!control("Add paint layer").second.enabled, "The tray displays disabled commands on a locked object");
 tool("Add paint layer");
 check(doc.copy_scene().encode() == readonly && doc.copy_scene().object(clay).volume->voxels() == geometry,
       "A locked tray action leaves both authored objects exact");
 doc.finish_spatial();
}

void spatial_brush_sliders() {
 using namespace spatial_workspace;
 Document doc;
 const auto original = tool_scene(false);
 const auto mesh = original.objects().back().id;
 doc.replace(original);
 check(doc.wait_mesh(), "The brush fixture opens on the sculpt surface");
 Controller input(doc);
 auto &driver = input.f.hands[0];
 auto &pointer = input.f.hands[1].tracked;
 const auto open = [&] {
   driver.tracked.squeeze = 1; input.send();
   driver.joystick = true; input.send();
   driver.joystick = false; driver.tracked.squeeze = 0; input.send();
 };
 const auto aim = [&](float u, float v) {
   const auto panel = doc.frame().state->workspace->panel;
   pointer.aim = {ob::transform(panel, {(u-.5f)*.6f, (.5f-v)*.6f, .32f}), panel.orientation, 1};
 };
 const auto slider = [&](size_t index, float fraction) {
   const auto box = brush_slider_tile(index);
   aim(box.x + brush_slider_inset + fraction * (box.width - 2 * brush_slider_inset), box.y + box.height / 2);
 };
 const auto press = [&] { input.send(); pointer.trigger = 1; input.send(); };
 const auto release = [&] { pointer.trigger = 0; input.send(); };
 const auto set = [&](size_t index, float fraction) { slider(index, fraction); press(); release(); };
 const auto click = [&](Tile box) { aim(box.x + box.width / 2, box.y + box.height / 2); input.click(1); };
 const auto tool = [&](std::string_view label) {
   const auto state = doc.frame().state;
   const auto &view = state->workspace.value();
   for (size_t i = 0; i < view.tool_count; ++i)
     if (view.tool_controls[i].label == label) { click(tool_slot(i)); return; }
   throw std::runtime_error("Missing mounted brush action " + std::string(label));
 };
 const auto approx = [](float a, float b) { return std::abs(a - b) < 2e-5f; };
 open();
 const auto radius = doc.frame().state->radius;
 slider(0, .25f); press(); slider(0, .75f); input.send();
 auto state = doc.frame().state;
 check(state->workspace->brush_slider_count == 1 && state->workspace->brush_slider_press &&
       approx(state->workspace->brush_slider_press->fraction, .75f) && state->radius == radius &&
       state->controls.parameter == VrParameter::None && !state->stroking,
       "Dragging radius previews on the mounted tray without changing the brush or entering a modal");
 aim(.5f, .5f); release();
 check(doc.frame().state->radius == radius && !doc.frame().state->workspace->brush_slider_press,
       "Releasing away from the original slider cancels the draft");
 set(0, .5f);
 check(approx(doc.frame().state->radius, .1f) && doc.copy_scene().encode() == original.encode() &&
       !doc.frame().state->can_undo && doc.frame().state->workspace,
       "Radius reaches the logarithmic midpoint without changing the project or leaving Tools");
 slider(0, .9f); press();
 pointer.aimValid = false; input.send();
 pointer.aimValid = true; release();
 check(approx(doc.frame().state->radius, .1f), "Losing the pointing ray discards a pending radius edit");
 slider(0, .7f); press();
 doc.configure(Tool::Clay, .12f);
 release();
 check(approx(doc.frame().state->radius, .12f), "A pending slider cannot overwrite a newer brush setting");
 tool("Edit mask");
 const auto mask_before = doc.copy_scene();
 slider(1, .6f); press();
 input.f.focused = false; input.send(); release();
 input.f.focused = true; input.send(); input.send();
 check(!doc.frame().state->workspace && doc.copy_scene().encode() == mask_before.encode(),
       "Focus loss dismisses Tools without applying the staged mask strength");
 open(); set(1, .35f);
 const auto mask_after = doc.copy_scene();
 check(approx(mask_after.active().volume->sculpt_settings().mask_strength, .35f) &&
       mask_after.active().volume->voxels() == mask_before.active().volume->voxels() &&
       mask_after.active().volume->mask_values() == mask_before.active().volume->mask_values(),
       "Mask strength commits to the sculpt object without changing its samples or protection mask");
 click(tab(size_t(Page::History))); click(history_node(0));
 check(doc.copy_scene().encode() == mask_before.encode(), "One Undo restores the exact former mask state");
 click(history_node(2));
 check(doc.copy_scene().encode() == mask_after.encode(), "Redo restores the accepted mask strength");
 doc.select_object(mesh);
 click(tab(size_t(Page::Tools)));
 const auto paint_before = doc.copy_scene().encode();
 const auto edits = doc.frame().state->workspace->undo;
 set(1, .22f);
 check(approx(doc.frame().state->paint.flow, .22f) && doc.copy_scene().encode() == paint_before &&
       doc.frame().state->workspace->undo == edits,
       "Paint flow applies directly without authoring a paint layer or a history entry");
 tool("Weight paint");
 check(doc.frame().state->weights.enabled && doc.wait_mesh(), "The native weight tool is available on the rig");
 const auto weight_before = doc.copy_scene().encode();
 set(1, .3f); set(2, .6f);
 check(approx(doc.frame().state->weights.strength, .3f) && approx(doc.frame().state->weights.value, .6f) &&
       doc.copy_scene().encode() == weight_before && doc.frame().state->workspace->undo == edits,
       "Both weight sliders update the shared brush settings without modifying vertices");
 tool("Next joint"); check(doc.wait_mesh(), "The tip joint is ready for weight paint");
 tool("Replace");
 Brush weight; weight.from = weight.to = face().positions.front(); weight.radius = .08f;
 check(doc.begin_desktop(), "The configured weight brush accepts a real stroke");
 doc.stamp_desktop(weight); doc.end_desktop();
 check(doc.wait_asset() && doc.wait_mesh(), "The weight stroke publishes through the native worker");
 const auto result = doc.copy_scene();
 const auto &influences = result.active().deformation->skin->vertices.front();
 const auto tip = std::ranges::find(influences, 1u, &Influence::joint);
 check(tip != influences.end() && approx(tip->weight, .18f) &&
       result.active().painted->encode() == original.object(mesh).painted->encode(),
       "The weight stroke uses both accepted values and preserves the paint archive");
 doc.finish_spatial();
}

Scene retopo_tool_source() {
 Scene scene;
 scene.active().painted = std::make_shared<PaintedMesh>(face(), 64);
 scene.active().mesh_active = true;
 return scene;
}

Scene uv_tray_source() {
 auto scene = retopo_tool_source();
 auto &paint = *scene.active().painted;
 paint.add_layer("UV test ink");
 PaintSettings ink;
 ink.color = {.05f, .14f, .95f, 1};
 ink.front_only = false;
 Brush brush;
 brush.from = brush.to = {-.032f, .023f, 0};
 brush.radius = .025f;
 paint.begin_stroke();
 paint.stamp(brush, ink);
 if (!paint.end_stroke()) throw std::runtime_error("Expected real UV paint data");
 return scene;
}

Scene object_node_names_source() {
 auto scene = material_node_scene();
 const auto split = scene.active().id;
 select_texture_set(scene, split, 7);
 const auto append = [&](const SculptObject &source) {
   const auto id = scene.add(source.name, Volume{});
   auto &object = scene.object(id);
   object = source;
   object.id = id;
   object.transform.position.x = .3f * float(scene.objects().size());
 };
 append(uv_tray_source().active());
 append(layer_node_scene().active());
 append(shape_node_scene().active());
 scene.select(split);
 return scene;
}

void spatial_object_node_names(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "node-names.dsculpt";
 const auto original = object_node_names_source();
 const auto split = original.active().id, plain = original.objects()[2].id;
 const auto sculpt = original.objects()[3].id, shaped = original.objects()[4].id;
 original.save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "A project with partitioned paint, plain paint, sculpt, and shapes opens");
 Controller input(doc);
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 size_t pointing = 1;
 const auto mount = [&](size_t owner) { input.mount(owner); pointing = 1 - owner; };
 const auto click = [&](Tile tile) {
   input.aim_tray(pointing, tile);
   input.click(pointing);
 };
 const auto key_tile = [&](int index) {
   using namespace detail;
   return Tile{spatial_text_left + (index % spatial_text_columns) * spatial_text_cell_w,
          spatial_text_top + (index / spatial_text_columns) * spatial_text_cell_h,
          spatial_text_cell_w - spatial_text_gap, spatial_text_cell_h - spatial_text_gap};
 };
 const auto key = [&](int index) { click(key_tile(index)); };
 const auto press_use = [&] {
   input.aim_tray(pointing, key_tile(detail::spatial_text_use_key));
   input.f.hands[pointing].tracked.trigger = 1;
   input.send();
 };
 const auto ready = [&] {
   if (!doc.wait_asset() || !doc.wait_mesh() || !doc.frame().state->error.empty())
     throw std::runtime_error("Rename worker: " + doc.frame().state->error);
 };
 const auto rename = [&](int letter) {
   click(object_node_rename_tile);
   key(46); key(letter); key(49);
   ready();
 };
 const auto object_page = [&](uint64_t object, Tile page) {
   if (view().page != Page::Nodes) click(tab(size_t(Page::Nodes)));
   const auto graph = view().graph;
   const auto node = std::ranges::find(graph.nodes, NodeKey{object, false}, &Node::key);
   if (node == graph.nodes.end()) throw std::runtime_error("Expected a visible node card");
   click(node_tile(graph, *node)); click(page);
   if (view().object_nodes.can_activate) click(object_node_activate_tile);
 };
 const auto only_name_changed = [](auto after, const auto &before, const char *entries, size_t index,
                                   const std::string &name) {
   auto &member = after.at(entries).at(index).at("name");
   if (member != name) return false;
   member = before.at(entries).at(index).at("name");
   return after == before;
 };
 mount(0);
 click(tab(size_t(Page::Nodes))); click(materials_tab);
 check(view().object_nodes.active == 7 && view().object_nodes.rename_name == "Field 7",
       "Rename targets the exact active field on its second page");
 click(object_node_rename_tile);
 key(46); key(10); key(48);
 check(doc.copy_scene().encode() == original.encode() && view().page == Page::Materials,
       "Closing the keyboard discards the material name draft and returns to the same field");
 click(object_node_rename_tile); key(46); key(10);
 press_use();
 check(view().name_use_pointer == pointing && doc.copy_scene().encode() == original.encode(),
       "Holding Use leaves the material name and authored scene unchanged");
 input.f.hands[0].tracked.valid = false; input.send();
 check(!doc.frame().state->workspace && doc.copy_scene().encode() == original.encode(),
       "Losing the tray holder while Use is held preserves the scene");
 input.f.hands[1].tracked.trigger = 0; input.send();
 mount(1);
 input.f.hands[0].tracked.valid = true; input.send();
 check(view().owner == 1 && view().page == Page::Materials && view().object_nodes.page == 1 &&
       view().object_nodes.active == 7 && view().object_nodes.rename &&
       view().object_nodes.rename->text.display() == "q|" && !view().name_use_pointer,
       "The other controller remounts the same field, name and caret after grip loss");
 press_use();
 input.aim_tray(pointing, key_tile(48));
 input.f.hands[pointing].tracked.trigger = 0; input.send();
 check(view().object_nodes.rename && !view().name_use_pointer && doc.copy_scene().encode() == original.encode(),
       "Releasing over Back cancels the held Use without discarding the name draft");
 key(49); ready();
 auto after = doc.copy_scene();
 auto expected = original.encode();
 auto &field = expected["objects"][0]["texture_sets"]["additional"][6];
 field["name"] = "q";
 check(after.encode() == expected && view().previous_edit == Edit::RenameMaterial &&
       view().object_nodes.page == 1 && view().object_nodes.active == 7,
       "The material name changes alone and keeps membership, paint, selection and page exact");

 click(material_layers_tile);
 click(object_node_rename_tile);
 key(46); key(47); key(5); key(6);
 click(close_tab);
 check(!doc.frame().state->workspace && doc.copy_scene().encode() == expected,
       "Close parks a partial Unicode sequence without editing its painted layer");
 mount(0);
 check(view().object_nodes.rename && view().object_nodes.rename->text.display() == "U+67|" &&
       view().object_nodes.field == 7, "Remount preserves Unicode entry on the same painted field");
 key(1); key(7); key(49); key(49); ready();
 const auto edited_layer = doc.copy_scene();
 field["painted"]["payload"]["layers"][1]["name"] = "木";
 check(edited_layer.encode() == expected &&
       view().previous_edit == Edit::RenameLayer && view().object_nodes.field == 7,
       "Renaming a field's painted layer preserves every other raster and stage");
 click(object_node_rename_tile); key(46); key(11); click(close_tab);
 TextureSetEdit select_base;
 select_base.action = TextureSetAction::Select;
 doc.edit_texture_set(std::move(select_base));
 ready();
 mount(0);
 expected["objects"][0]["texture_sets"]["active"] = 0;
 check(!view().object_nodes.rename && view().object_nodes.field == 0 &&
       doc.copy_scene().encode() == expected,
       "A field selection change while closed invalidates the parked layer name draft");

 object_page(plain, materials_tab);
 const auto plain_start = doc.copy_scene();
 rename(11);
 check(doc.copy_scene().active().material.name == "w" &&
       doc.copy_scene().active().painted->encode() == plain_start.active().painted->encode(),
       "The original material of a plain painted mesh is directly nameable");
 click(material_layers_tile);
 rename(12);
 check(only_name_changed(doc.copy_scene().active().painted->encode(), plain_start.active().painted->encode(),
                         "layers", 1, "e"),
       "The plain paint layer worker preserves its painted tiles and attributes");

 object_page(sculpt, layers_tab);
 const auto sculpt_start = doc.copy_scene();
 rename(13);
 check(only_name_changed(doc.copy_scene().active().volume->encode(), sculpt_start.active().volume->encode(),
                         "sculpt_layers", 0, "r"),
       "The sculpt layer keeps its geometry, opacity and locks");

 object_page(shaped, shapes_tab);
 click(projection_page_tile(true)); click(object_node_tile(1));
 const auto shape_start = doc.copy_scene();
 check(view().object_nodes.active == 7 && view().object_nodes.rename_name == "Key 8",
       "Rename resolves the chosen shape key beyond the first page");
 click(object_node_rename_tile);
 key(46); key(40); key(27); key(40); key(40); key(12); key(15); key(41); key(0); key(49);
 check(view().object_nodes.rename && view().object_nodes.edit_error == "Choose a unique shape key name",
       "A duplicate shape name stays in the keyboard with its draft intact");
 doc.cancel_spatial_menu();
 mount(0);
 check(view().page == Page::Shapes && view().object_nodes.active == 7 && !view().object_nodes.rename &&
       doc.copy_scene().encode() == shape_start.encode(), "Escape discards the draft and keeps the selected key");
 click(object_node_rename_tile);
 key(46); key(14); key(49); ready();
 const auto renamed = doc.copy_scene();
 const auto &shape = *renamed.active().deformation;
 check(only_name_changed(shape.morphs->encode(), shape_start.active().deformation->morphs->encode(),
                         "targets", 7, "t") &&
       shape.morph_weights == shape_start.active().deformation->morph_weights &&
       view().object_nodes.page == 1 && view().previous_edit == Edit::RenameShape,
       "Renaming the selected key keeps every delta, weight and the selected page");
 check(doc.undo() && doc.copy_scene().encode() == shape_start.encode() &&
       doc.redo() && doc.copy_scene().encode() == renamed.encode(),
       "Name edits round-trip through the native history");
 click(tab(size_t(Page::Functions))); click(slot(2));
 for (size_t i = 0; i < 1000 && doc.frame().state->dirty; ++i)
   std::this_thread::sleep_for(std::chrono::milliseconds(10));
 check(!doc.frame().state->dirty && Scene::load(project).encode() == renamed.encode(),
       "The normal tray Save persists the renamed fields, layers and shape key");
 doc.finish_spatial();
}

Scene node_actions_source() {
 auto scene = uv_tray_source();
 scene.active().name = "Painted panel";
 scene.active().group = scene.add_group("Panels");
 const auto reference = scene.add("Reference", Volume{});
 scene.object(reference).locked = true;
 scene.object(reference).transform.position.x = .55f;
 scene.select(scene.objects().front().id);
 return scene;
}

void spatial_node_actions(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "node-actions.dsculpt";
 auto original = node_actions_source();
 const auto painted = original.active().id, group = original.active().group;
 const auto reference = original.objects().back().id;
 original.select(reference);
 original.save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "A project with a painted panel and locked reference opens");
 Controller input(doc);
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 size_t pointing = 1;
 const auto mount = [&](size_t owner) { input.mount(owner); pointing = 1 - owner; };
 const auto aim = [&](Tile tile) { input.aim_tray(pointing, tile); };
 const auto click = [&](Tile tile) { aim(tile); input.click(pointing); };
 const auto card = [&](NodeKey key) {
   auto graph = view().graph;
   const auto found = std::ranges::find(graph.nodes, key, &Node::key);
   if (found == graph.nodes.end()) throw std::runtime_error("Expected a visible node card");
   click(node_tile(graph, *found));
 };
 const auto action = [&](NodeAction choice) { click(node_actions_tile(size_t(choice))); };
 const auto key = [&](int index) {
   using namespace detail;
   click({spatial_text_left + (index % spatial_text_columns) * spatial_text_cell_w,
          spatial_text_top + (index / spatial_text_columns) * spatial_text_cell_h,
          spatial_text_cell_w - spatial_text_gap, spatial_text_cell_h - spatial_text_gap});
 };
 mount(0);
 click(tab(4));
 click(node_actions_entry_tile);
 check(view().page == Page::NodeActions && view().node_actions.locked &&
       !view().node_actions.enabled[size_t(NodeAction::Delete)] &&
       !view().node_actions.enabled[size_t(NodeAction::Duplicate)],
       "A locked node offers visibility and unlock while structural actions stay disabled");
 action(NodeAction::Visibility);
 check(!doc.copy_scene().object(reference).visible && view().previous_edit == Edit::ObjectVisibility,
       "Hide records a named history entry for the selected card");
 action(NodeAction::Visibility);
 action(NodeAction::Lock);
 check(!doc.copy_scene().object(reference).locked && view().previous_edit == Edit::ObjectLock,
       "The mounted action toggles the selected object's lock");
 action(NodeAction::Lock);
 click(node_actions_back_tile);
 card({group, true});
 click(node_actions_entry_tile);
 action(NodeAction::Rename);
 key(46); key(10); key(49);
 check(doc.copy_scene().group(group).name == "q" && doc.copy_scene().active().id == reference,
       "Renaming a group preserves the active editing object");
 click(node_actions_back_tile);
 card({painted, false});
 click(node_actions_entry_tile);
 action(NodeAction::Rename);
 key(46); key(10); key(48);
 check(doc.copy_scene().object(painted).name == "Painted panel",
       "The shared keyboard Back action discards the draft name");
 action(NodeAction::Rename);
 key(46); key(49);
 check(view().node_actions.rename && view().node_actions.error == "Enter a name",
       "An empty object name stays in the editor");
 key(47); key(5); key(6);
 click(close_tab);
 check(!doc.frame().state->workspace && doc.copy_scene().object(painted).name == "Painted panel",
       "Closing Manage node parks its Unicode name draft without publishing a rename");
 mount(1);
 check(view().owner == 1 && view().page == Page::NodeActions && view().node_actions.target == NodeKey{painted, false} &&
       view().node_actions.rename && view().node_actions.rename->display() == "U+67|",
       "Manage node remounts the same inactive object and unfinished Unicode name");
 key(1); key(7); key(49); key(49);
 check(doc.copy_scene().object(painted).name == "木" && doc.copy_scene().active().id == reference &&
       view().previous_edit == Edit::RenameNode,
       "The shared Unicode keyboard renames the exact inactive object as one edit");
 action(NodeAction::Rename);
 key(46); key(10);
 input.f.hands[0].tracked.valid = false; input.send();
 check(view().node_actions.rename && view().node_actions.rename->display() == "q|" &&
       doc.copy_scene().object(painted).name == "木", "Losing only the pointing hand keeps the mounted name draft");
 input.f.hands[0].tracked.valid = true; input.send();
 key(48);
 check(!view().node_actions.rename && doc.copy_scene().object(painted).name == "木",
       "Back cancels the retained name without another History entry");
 mount(0);
 action(NodeAction::Delete);
 check(view().node_actions.review == NodeAction::Delete && doc.copy_scene().objects().size() == 2,
       "Choosing Delete opens confirmation without touching the scene");
 doc.object_visibility(painted, false);
 check(!view().node_actions.review && doc.copy_scene().objects().size() == 2,
       "A newer scene revision disarms the pending delete");
 action(NodeAction::Visibility);
 const auto before_copy = doc.copy_scene();
 action(NodeAction::Duplicate);
 check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(),
       "Duplicate runs through the background scene worker");
 const auto copied = doc.copy_scene();
 const auto copy = copied.active().id;
 check(copy != painted && copy != reference && view().node_actions.target == NodeKey{copy, false} &&
       view().previous_edit == Edit::DuplicateObject &&
       copied.active().name == "木 copy" && copied.active().group == group &&
       copied.active().painted->encode() == before_copy.object(painted).painted->encode(),
       "The exact copy owns its paint, stays in the source group and receives scene focus");
 action(NodeAction::Delete);
 click(asset_tray_cancel_tile);
 check(doc.copy_scene().encode() == copied.encode(),
       "The cancel-default confirmation preserves the complete copy");
 const std::vector<uint64_t> pair{painted, copy};
 doc.select_objects(pair, ObjectSelection::Replace);
 action(NodeAction::Delete);
 auto &pointer = input.f.hands[1].tracked;
 const auto press_confirm = [&] {
   aim(node_actions_confirm_tile); input.send();
   input.f.hands[pointing].tracked.trigger = 1; input.send();
 };
 press_confirm();
 check(view().node_actions.confirm_pointer && !doc.frame().state->asset_busy && doc.copy_scene().encode() == copied.encode(),
       "Pressing confirmation leaves the named copy and its selection intact");
 aim(asset_tray_cancel_tile); pointer.trigger = 0; input.send();
 check(view().node_actions.review == NodeAction::Delete && !view().node_actions.confirm_pointer &&
       doc.copy_scene().encode() == copied.encode(), "Releasing over a different control cancels the triggering gesture");
 press_confirm();
 pointer.valid = false; input.send();
 pointer.valid = true; pointer.trigger = 0; input.send();
 check(!view().node_actions.review && doc.copy_scene().encode() == copied.encode(),
       "Losing the review controller leaves the scene exact");
 action(NodeAction::Delete);
 press_confirm();
 input.f.hands[0].joystick = true; input.send();
 input.f.hands[0].joystick = false; pointer.trigger = 0; input.send();
 mount(1);
 check(view().owner == 1 && view().page == Page::NodeActions && view().node_actions.target == NodeKey{copy, false} &&
       !view().node_actions.review && !view().node_actions.confirm_pointer && doc.copy_scene().encode() == copied.encode(),
       "Remount preserves the inspected copy and clears its unconfirmed Delete");
 action(NodeAction::Delete);
 const auto dependent = directory / (new_recovery_id() + "-cancelled-node-delete.dsculpt");
 std::future<void> rejected_save;
 {
   HoldAuthoringWorker hold(AuthoringWork::DeleteObjects);
   click(node_actions_confirm_tile); hold.wait_for_worker();
   check(view().node_actions.busy && doc.frame().state->can_save_after_asset &&
         doc.copy_scene().encode() == copied.encode(), "The worker erases only its detached scene while preparing Delete");
   const auto work = view().node_actions.work.lock();
   click(asset_tray_save_tile);
   rejected_save = doc.save_async(dependent);
   pointer.trigger = 1; pointer.valid = false; input.send();
   check(!doc.frame().state->workspace && doc.frame().state->asset_busy, "Losing the holder leaves Delete running");
   mount(0);
   check(view().owner == 0 && view().page == Page::NodeActions && view().node_actions.target == NodeKey{copy, false} &&
         view().node_actions.work.lock() == work && view().node_actions.busy,
         "The tracked controller mounts the same Delete, with the original copy as its target");
   aim(asset_tray_cancel_tile); pointer.valid = true; input.send();
   check(!doc.asset_status().cancelling, "A held trigger on the returning controller cannot cancel Delete");
   pointer.trigger = 0; input.send();
   click(asset_tray_cancel_tile);
   check(doc.asset_status().cancelling, "A fresh press reaches Cancel on the remounted worker");
 }
 check(rejects([&] { rejected_save.get(); }) && doc.wait_asset() && doc.frame().state->error.empty() &&
       doc.copy_scene().encode() == copied.encode() && !std::filesystem::exists(dependent),
       "Cancel leaves the live scene exact and rejects dependent saves after removal from the worker draft");
 action(NodeAction::Delete);
 {
   HoldAuthoringWorker hold(AuthoringWork::DeleteObjects);
   click(node_actions_confirm_tile); hold.wait_for_worker();
   check(Scene::load(project).encode() == original.encode(), "Cancellation also skips its queued Save");
   const auto work = view().node_actions.work.lock();
   click(close_tab); mount(1);
   check(view().owner == 1 && view().node_actions.busy && view().node_actions.work.lock() == work,
         "After an explicit Close the other hand can recover the same Delete");
   click(asset_tray_save_tile);
   click(close_tab);
 }
 check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty() && !doc.frame().state->workspace,
       "The released Delete completes while the tray is closed");
 mount(0);
 check(view().page == Page::Nodes && view().previous_edit == Edit::DeleteObject &&
       doc.copy_scene().objects().size() == 2 && doc.copy_scene().active().id == painted &&
       doc.frame().state->selected_objects == std::vector<uint64_t>{painted},
       "Confirm removes only the named copy and returns to a surviving node");
 const auto deleted = doc.copy_scene();
 for (size_t i = 0; i < 1000 && doc.frame().state->dirty; ++i)
   std::this_thread::sleep_for(std::chrono::milliseconds(10));
 check(!doc.frame().state->dirty && Scene::load(project).encode() == deleted.encode(),
       "Save when ready persists the accepted removal and native paint exactly");
 check(doc.undo() && doc.copy_scene().encode() == copied.encode() && doc.frame().state->selected_objects == pair &&
       doc.undo() && doc.copy_scene().encode() == before_copy.encode() &&
       doc.redo() && doc.copy_scene().encode() == copied.encode() &&
       doc.redo() && doc.copy_scene().encode() == deleted.encode(),
       "Duplicate and delete round-trip exact native scenes through Undo and Redo");
 doc.finish_spatial();
}

Scene node_ungroup_source() {
 auto scene = uv_tray_source();
 const auto parent = scene.add_group("Assembly", {{.12f, .10f, -.03f}, {}, 1});
 const auto group = scene.add_group("Panel group", {{.24f, -.08f, .04f}, {}, 1}, parent);
 const auto subgroup = scene.add_group("Panel details", {{-.25f, .03f, .02f}, {}, 1}, group);
 const auto painted = scene.active().id;
 const auto directly_grouped = scene.duplicate(painted);
 scene.group(subgroup).node_position = std::array{1.f, 0.f};
 scene.object(painted).group = subgroup;
 scene.object(directly_grouped).group = group;
 scene.object(directly_grouped).transform.position = {.17f, .07f, .01f};
 scene.object(directly_grouped).node_position = std::array{.5f, 1.f};
 const auto reference = scene.add("Locked reference", Volume{});
 scene.object(reference).locked = true;
 scene.select(painted);
 return scene;
}

void spatial_node_ungroup(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "ungroup.dsculpt";
 auto original = node_ungroup_source();
 const auto parent = original.groups()[0].id, group = original.groups()[1].id, subgroup = original.groups()[2].id;
 const auto painted = original.active().id, directly_grouped = original.objects()[1].id;
 original.group(group).affine_edit = std::make_shared<const NativeAffineEdit>(AffineTransform(
     std::array<double, 16>{-1, 0, 0, 0, .23, .95, 0, 0, .09, .12, 1.15, 0, .08, -.04, .03, 1}));
 original.save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "The nested affine group and its painted meshes open");
 const std::vector<uint64_t> selection{directly_grouped, painted};
 doc.select_objects(selection, ObjectSelection::Replace);
 Controller input(doc);
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 size_t pointing = 1;
 const auto mount = [&](size_t owner) { input.mount(owner); pointing = 1 - owner; };
 const auto aim = [&](Tile tile) { input.aim_tray(pointing, tile); };
 const auto click = [&](Tile tile) { aim(tile); input.click(pointing); };
 auto &pointer = input.f.hands[1].tracked;
 mount(0);
 click(tab(size_t(Page::Nodes)));
 const auto graph = view().graph;
 const auto target = std::ranges::find(graph.nodes, NodeKey{group, true}, &Node::key);
 check(target != graph.nodes.end(), "The graph shows the selected group on its native page");
 click(node_tile(graph, *target)); click(node_actions_entry_tile);
 click(node_actions_tile(1));
 check(view().node_actions.review == NodeAction::Ungroup && view().node_actions.destination == "Assembly",
       "Ungroup reviews the parent that will receive the group's contents");
 click(asset_tray_cancel_tile);
 check(!view().node_actions.review && doc.copy_scene().encode() == original.encode(), "Cancel preserves the full subtree");
 click(node_actions_tile(1));
 aim(node_actions_confirm_tile); input.send(); pointer.trigger = 1; input.send();
 check(!doc.frame().state->asset_busy && doc.copy_scene().encode() == original.encode(),
       "Pressing the confirmation alone preserves the accepted scene");
 aim(asset_tray_cancel_tile); pointer.trigger = 0; input.send();
 check(view().node_actions.review == NodeAction::Ungroup && !view().node_actions.confirm_pointer &&
       doc.copy_scene().encode() == original.encode(), "Off-target release disarms the ungroup gesture");
 aim(node_actions_confirm_tile); input.send(); pointer.trigger = 1; input.send();
 pointer.valid = false;
 input.send(); pointer.trigger = 0; pointer.valid = true; input.send();
 check(!view().node_actions.review && doc.copy_scene().encode() == original.encode(),
       "Losing the review controller cancels the gesture and its confirmation");
 const auto mesh = original.object(painted);
 click(node_actions_tile(1));
 aim(node_actions_confirm_tile); input.send(); pointer.trigger = 1; input.send();
 doc.object_properties(painted, mesh.name, mesh.visible, true, mesh.transform, mesh.material);
 pointer.trigger = 0; input.send();
 check(!view().node_actions.review && !view().node_actions.enabled[size_t(NodeAction::Ungroup)] &&
       doc.copy_scene().group(subgroup).parent == group, "Locking a descendant rejects a stale confirmation and protects the group");
 doc.object_properties(painted, mesh.name, mesh.visible, false, mesh.transform, mesh.material);
 const auto before = doc.copy_scene();
 click(node_actions_tile(1));
 {
   HoldAuthoringWorker hold(AuthoringWork::Ungroup);
   click(node_actions_confirm_tile); hold.wait_for_worker();
   check(view().node_actions.busy && doc.frame().state->can_save_after_asset &&
         doc.copy_scene().encode() == before.encode(), "The detached ungroup prepares while the live hierarchy stays intact");
   const auto work = view().node_actions.work.lock();
   click(close_tab); mount(1);
   check(view().owner == 1 && view().node_actions.busy && view().node_actions.work.lock() == work &&
         view().node_actions.target == NodeKey{group, true} && view().node_actions.destination == "Assembly",
         "The other hand reopens the exact Ungroup and its destination");
   click(asset_tray_cancel_tile);
 }
 check(doc.wait_asset() && doc.frame().state->error.empty() && doc.copy_scene().encode() == before.encode(),
       "Cancelling after the worker reparents its draft preserves the original hierarchy");
 click(node_actions_tile(1));
 {
   HoldAuthoringWorker hold(AuthoringWork::Ungroup);
   click(node_actions_confirm_tile); hold.wait_for_worker();
   click(asset_tray_save_tile);
   check(Scene::load(project).encode() == original.encode(), "Save waits for the accepted group edit");
   click(close_tab);
 }
 check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty() && !doc.frame().state->workspace,
       "Ungroup completes while the tray is closed");
 mount(0);
 const auto after = doc.copy_scene();
 check(after.groups().size() == 2 && after.group(subgroup).parent == parent && after.object(painted).group == subgroup &&
       after.object(directly_grouped).group == parent && after.active().id == painted,
       "Only the selected group dissolves while its subgroup and active object survive");
 for (const auto &object : after.objects()) {
   const auto a = before.world_matrix(object.id).matrix(), b = after.world_matrix(object.id).matrix();
   check(std::equal(a.begin(), a.end(), b.begin(), [](double x, double y) { return std::abs(x - y) < 1e-8; }),
         "Ungroup preserves each object's reflected and sheared world placement");
   const auto &prior = before.object(object.id);
   check(object.node_position == prior.node_position &&
         (!object.painted || object.painted->encode() == prior.painted->encode()), "Ungroup preserves the card layout and exact paint");
 }
 check(view().page == Page::Nodes && view().graph.children_of == parent && view().graph.selected == NodeKey{parent, true} &&
       view().previous_edit == Edit::Ungroup &&
       doc.frame().state->selected_objects == selection, "The tray opens the former parent's children and keeps the selected meshes");
 doc.save_async(directory / "ordered.dsculpt").get();
 check(Scene::load(project).encode() == after.encode(), "Ordered Save writes the exact promoted subtree");
 check(doc.undo() && doc.copy_scene().encode() == before.encode() && doc.frame().state->selected_objects == selection &&
       doc.redo() && doc.copy_scene().encode() == after.encode() && doc.frame().state->selected_objects == selection,
       "Undo and Redo restore the exact hierarchy and selection in one edit");
 const auto editable = directory / "ungroup-editable.glb";
 doc.export_asset(editable, AssetExportFormat::EditableGlb256).get();
 const auto recovered = load_scene_file(editable);
 check(recovered.kind == SceneFileKind::AuthoringPackage && recovered.scene.encode() == after.encode(),
       "Editable GLB recovers the promoted hierarchy, exact affine placements and layered paint");
 doc.finish_spatial();
}

void spatial_creator_tray(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "creator-tray.dsculpt";
 const auto original = uv_tray_source();
 original.save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "A painted project opens for the avatar creator");
 Controller input(doc);
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 size_t pointing = 1;
 const auto aim = [&](float u, float v) {
   const auto panel = view().panel;
   input.f.hands[pointing].tracked.aim = {ob::transform(panel, {(u-.5f)*.6f, (.5f-v)*.6f, .32f}),
                                        panel.orientation, 1};
 };
 const auto click = [&](Tile tile) { aim(tile.x + tile.width/2, tile.y + tile.height/2); input.click(pointing); };
 const auto pressure = [&](float value) { input.f.hands[pointing].tracked.trigger = value; input.send(); };
 const auto mount = [&](size_t owner) {
   auto &holder = input.f.hands[owner];
   holder.tracked.squeeze = 1; input.send();
   holder.joystick = true; input.send();
   holder.joystick = false; holder.tracked.squeeze = 0; input.send();
   pointing = 1 - owner;
 };
 mount(0);
 click(tab(1));
 click(function_creator_tile);
 check(view().page == Page::Creator && view().creator.controls.baseline == vroid_baselines[0] &&
       view().creator.preset == HumanoidPreset::Neutral, "Functions opens a neutral VRoid female draft");
 click(creator_baseline_tile(1));
 click(creator_preset_tile(size_t(HumanoidPreset::Anime)));
 const auto anime = humanoid_preset(HumanoidPreset::Anime, vroid_baselines[1]);
 check(view().creator.controls.encode() == anime.encode(), "The other base and anime preset compose in the draft");
 aim(.66f, .77f); pressure(1);
 check(view().creator.controls.height != anime.height, "The held ray changes the draft slider");
 aim(.66f, .70f); pressure(0);
 check(view().creator.controls.encode() == anime.encode() && view().creator.preset == HumanoidPreset::Anime,
       "Releasing off the slider restores the exact preset value");
 aim(.66f, .77f); pressure(1);
 auto &holder = input.f.hands[0];
 holder.joystick = true; input.send();
 holder.joystick = false; pressure(0); input.send();
 check(!doc.frame().state->workspace, "The holder can close Creator during an unfinished slider gesture");
 mount(1);
 check(view().owner == 1 && view().page == Page::Creator && !view().creator.press &&
       view().creator.controls == anime && view().creator.preset == HumanoidPreset::Anime,
       "Remount preserves the preset and rolls back the unfinished slider");
 click(creator_slider_tile);
 check(std::abs(view().creator.controls.height - 1.7f) < 1e-5f && !view().creator.preset,
       "Committing a slider gesture sets the height and marks the preset customized");
 click(projection_page_tile(true));
 aim(.5f, .50f); pressure(1);
 aim(.81f, .50f); pressure(0);
 check(view().creator.field == 6, "Cross-card release leaves the active field exact");
 click(asset_source_tile(1));
 check(view().creator.field == 7, "Field cards use the paged controller selection");
 click(asset_tray_back_tile);
 check(view().page == Page::Functions && doc.copy_scene().encode() == original.encode() && !doc.frame().state->can_undo,
       "Cancel discards all staged creation settings without touching scene or history");

 click(function_creator_tile);
 click(creator_baseline_tile(1));
 click(creator_preset_tile(size_t(HumanoidPreset::Anime)));
 click(creator_slider_tile);
 for (size_t page = 1; page < creator_pages; ++page) click(projection_page_tile(true));
 click(asset_source_tile(1));
 click(creator_decrease_tile);
 const auto draft = view().creator.controls;
 check(view().creator.field == 25 && std::abs(draft.hair_color[2] - .99f) < 1e-5f,
       "The last color channel can be edited in fine steps");
 aim(.5f, .927f); pressure(1);
 check(view().creator.applying && !doc.frame().state->asset_busy, "Create captures a draft and waits for release");
 aim(.82f, .88f); pressure(0);
 check(!view().creator.applying && view().creator.controls == draft && doc.copy_scene().encode() == original.encode(),
       "Releasing Create away from its button preserves the exact draft");
 aim(.5f, .927f); pressure(1);
 auto &pointer = input.f.hands[pointing].tracked;
 pointer.aimValid = false; input.send();
 pointer.aimValid = true; pressure(0);
 check(!view().creator.applying && !doc.frame().state->asset_busy, "Losing aim disarms a held Create");
 const auto aborted_path = directory / "cancelled-avatar.dsculpt";
 std::future<void> aborted;
 {
   HoldAuthoringWorker hold(AuthoringWork::CreateHumanoid);
   click(fit_apply_tile); hold.wait_for_worker();
   auto &lost = input.f.hands[1].tracked;
   lost.valid = lost.aimValid = false; lost.trigger = 1; input.send(); input.send();
   check(!doc.frame().state->workspace && doc.frame().state->asset_busy,
         "Losing the tray holder keeps the accepted avatar job running");
   mount(0);
   check(view().owner == 0 && view().creator.busy && view().creator.controls == draft &&
         view().creator.field == 25 && doc.frame().state->can_save_after_asset,
         "The tracked hand reopens the same avatar worker and color page");
   aim(.26f, .78f); lost.valid = lost.aimValid = true; input.send();
   check(!doc.asset_status().cancelling, "A held trigger on the returning controller cannot cancel the avatar job");
   pressure(0);
   click(asset_tray_save_tile);
   aborted = doc.save_async(aborted_path);
   click(asset_tray_cancel_tile);
 }
 check(rejects([&] { aborted.get(); }) && doc.wait_asset() && !std::filesystem::exists(aborted_path) &&
       view().creator.controls == draft && Scene::load(project).encode() == original.encode(),
       "Cancel preserves the Creator draft and rejects the dependent project writes");
 {
   HoldAuthoringWorker hold(AuthoringWork::CreateHumanoid);
   click(fit_apply_tile); hold.wait_for_worker();
   click(close_tab);
   check(!doc.frame().state->workspace && doc.frame().state->asset_busy, "The retry can finish with the Creator tray closed");
 }
 check(doc.wait_asset(std::chrono::seconds(55)) && doc.wait_mesh() && doc.frame().state->error.empty(),
       "The retry publishes the real bundled VRoid avatar through the scene worker");
 mount(1);
 const auto accepted = doc.copy_scene();
 const auto instance = view().creator.instance;
 check(view().owner == 1 && view().page == Page::Creator && view().previous_edit == Edit::CreateHumanoid &&
       instance && accepted.group(instance).humanoid->encode() == draft.encode() &&
       accepted.active().group == instance && accepted.active().appearance &&
       accepted.active().deformation && accepted.active().deformation->skin &&
       accepted.objects().size() > 2 && accepted.groups().size() == 1,
       "The remounted result owns its exact controls, rig, and source materials and names the creation in History");
 check(accepted.object(original.active().id).painted->encode() == original.active().painted->encode(),
       "The existing object's paint remains byte equivalent");
 click(asset_tray_save_tile);
 for (size_t i = 0; i < 1000 && doc.frame().state->dirty; ++i)
   std::this_thread::sleep_for(std::chrono::milliseconds(10));
 check(!doc.frame().state->dirty && Scene::load(project).encode() == accepted.encode(),
       "Ordered project save retains the complete authored avatar");
 click(fit_apply_tile);
 check(view().page == Page::Avatar && view().avatar.instance == instance && view().graph.selected == NodeKey{instance, true} &&
       view().avatar.target == accepted.active().id && view().avatar.can_copy_style,
       "Open Avatar mounts the new instance and its source editors");
 const auto original_part_page = view().avatar.page;
 click(projection_page_tile(original_part_page == 0));
 const auto part_page = view().avatar.page;
 check(part_page != original_part_page, "The avatar has another page of parts");
 click(avatar_copy_tile);
 check(view().page == Page::Creator && view().creator.controls.encode() == draft.encode() &&
       view().creator.name == "Humanoid copy", "Copy style stages a new draft using the exact creator parameters");
 click(close_tab); mount(0);
 check(view().page == Page::Creator && view().creator.controls == draft &&
       view().creator.name == "Humanoid copy" && view().creator.back == Page::Avatar,
       "A remounted copy retains its name, exact style and avatar return action");
 click(asset_tray_back_tile);
 check(view().page == Page::Avatar && view().avatar.instance == instance && view().avatar.page == part_page,
       "Cancel returns to the original avatar's parts page");
 click(close_tab); mount(1);
 check(view().page == Page::Avatar && view().avatar.instance == instance && view().avatar.page == part_page &&
       doc.undo() && doc.copy_scene().encode() == original.encode() &&
       doc.redo() && doc.copy_scene().encode() == accepted.encode(),
       "A discarded copy leaves the exact single creation edit undoable and redoable");
 doc.finish_spatial();
}

void spatial_avatar_tray(const std::filesystem::path &fixture, const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "avatar-tray.dsculpt";
 const auto original = Scene::load(fixture);
 original.save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "A source-backed VRM 1.0 avatar opens for the spatial tray");
 Controller input(doc);
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 const auto aim = [&](Tile tile) {
   const auto panel = view().panel;
   const auto u = tile.x + tile.width/2, v = tile.y + tile.height/2;
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(u-.5f)*.6f, (.5f-v)*.6f,.32f}),
                                 panel.orientation, 1};
 };
 const auto click = [&](Tile tile) { aim(tile); input.click(1); };
 auto &driver = input.f.hands[0];
 auto &pointer = input.f.hands[1];
 const auto mount = [&] {
   input.send();
   driver.tracked.squeeze = 1; input.send();
   driver.joystick = true; input.send();
   driver.joystick = false; driver.tracked.squeeze = 0; input.send();
   click(tab(4));
 };
 const auto sector = [&](int index) {
   const float angle = float(index) * 3.14159265358979323846f / 6;
   pointer.x = std::cos(angle); pointer.y = std::sin(angle); input.send();
   pointer.joystick = true; input.send();
   pointer.x = pointer.y = 0; pointer.joystick = false; input.send(); input.send();
 };
 mount();
 check(view().avatar.available && !view().graph.editable, "The original body has an Avatar action in the scene graph");
 const auto instance = view().avatar.instance;
 while (view().graph.page) click(graph_control(PageBack));
 const auto root_on_page = [&]() -> std::optional<Tile> {
   const auto graph = view().graph;
   const auto at = std::ranges::find(graph.nodes, NodeKey{instance, true}, &Node::key);
   if (at == graph.nodes.end()) return {};
   return node_tile(graph, *at);
 };
 while (!root_on_page() && view().graph.page + 1 < view().graph.pages) click(graph_control(PageForward));
 click(root_on_page().value());
 check(view().avatar.available && view().avatar.instance == instance, "Selecting the root group resolves the same exact avatar instance");
 click(graph_control(DragTransform));
 check(view().page == Page::Avatar && view().avatar.target == original.active().id && view().avatar.count == 3,
       "The mounted avatar lists its three original mesh parts without the ordinary scene mesh");
 const auto base_part = original.active().id;
 const auto subjects = view().avatar.rows;
 const auto alternate = std::ranges::find_if(subjects, [&](const auto &row) { return row.enabled && row.object != base_part; });
 const auto base = std::ranges::find(subjects, base_part, &AssetSourceRow::object);
 if (alternate == subjects.end() || base == subjects.end()) throw std::runtime_error("Missing avatar part cards");
 const auto alternate_row = size_t(alternate - subjects.begin()), base_row = size_t(base - subjects.begin());
 aim(asset_source_tile(alternate_row)); pointer.tracked.trigger = 1; input.send();
 aim(asset_source_tile(base_row)); pointer.tracked.trigger = 0; input.send();
 check(view().avatar.target == base_part, "An off-card release keeps the current authoring part");
 click(asset_source_tile(alternate_row));
 check(view().avatar.target == alternate->object && doc.copy_scene().active().id == alternate->object,
       "A named part becomes the native authoring target for the same avatar");
 click(asset_source_tile(base_row));
 check(doc.copy_scene().encode() == original.encode(), "Selecting the original body does not change authoring content");
 const auto cancel_editor = [&](size_t slot, int menu, int cancel) {
   click(asset_tray_control_tile(slot));
   check(doc.frame().state->menu && doc.frame().state->menu_page == menu, "The named Avatar control opens its real native editor");
   sector(cancel);
   check(view().page == Page::Avatar && view().avatar.instance == instance && view().avatar.target == base_part &&
         doc.copy_scene().encode() == original.encode(), "Cancel from the pointing hand returns to the same part with no scene edit");
 };
 cancel_editor(0, vrm_meta_page, 8);
 cancel_editor(4, vrm_spring_settings_page, 8);
 cancel_editor(5, vrm_spring_structure_page, 8);
 cancel_editor(6, vrm_constraint_page, 8);
 click(asset_tray_control_tile(3));
 check(view().page == Page::Expressions && !doc.frame().state->menu && doc.wait_mesh(),
       "Expressions load directly on the mounted controller");
 click(asset_tray_back_tile);
 check(view().page == Page::Avatar && view().avatar.instance == instance &&
       !doc.frame().state->expressions && doc.copy_scene().encode() == original.encode(),
       "Cancel returns to the same avatar without changing its authored pose");
 click(asset_tray_control_tile(2));
 sector(0); sector(7);
 driver.tracked.valid = false; input.send();
 check(!doc.frame().state->vrm_authoring() && !doc.frame().state->workspace && doc.copy_scene().encode() == original.encode(),
       "Losing the tray hand cancels the still-tracked editor's staged mesh change");
 driver.tracked.valid = true; input.send();
 mount(); click(graph_control(DragTransform));
 click(asset_tray_control_tile(2));
 sector(0); sector(7);
 doc.cancel_spatial_menu(); input.send();
 check(!doc.frame().state->vrm_authoring() && !doc.frame().state->workspace && doc.copy_scene().encode() == original.encode(),
       "Closing an unconfirmed avatar modal clears the draft and keeps the original scene");
 mount(); click(graph_control(DragTransform));
 const auto prepare_first_person = [&] {
   click(asset_tray_control_tile(2));
   check(doc.frame().state->menu_page == vrm_view_settings_page, "The same tray directly opens first-person authoring");
   sector(0); sector(7);
 };
 const auto pending_avatar = [&](size_t owner) {
   const auto state = doc.frame().state;
   return state->workspace && state->workspace->owner == owner && state->workspace->page == Page::Avatar &&
       state->workspace->avatar.busy && state->workspace->avatar.instance == instance &&
       state->workspace->avatar.target == base_part && state->can_cancel_asset && state->can_save_after_asset;
 };
 const auto rejected_view = directory / "cancelled-view.dsculpt";
 std::future<void> rejected_view_save;
 prepare_first_person();
 {
   HoldAuthoringWorker hold(AuthoringWork::AvatarView);
   driver.tracked.trigger = 1; input.send(); sector(11); hold.wait_for_worker();
   check(!doc.frame().state->workspace && !doc.frame().state->vrm_authoring(),
         "Confirmed Apply waits for neutral input before returning from the modal");
   doc.cancel_spatial_menu();
   driver.tracked.trigger = 0; input.send();
   input.mount(1);
   check(pending_avatar(1), "Closing before the modal returns retains the same avatar worker on remount");
   click(asset_tray_save_tile);
   rejected_view_save = doc.save_async(rejected_view);
   click(asset_tray_cancel_tile);
   check(doc.asset_status().cancelling, "The Avatar progress tray can cancel the recovered worker");
 }
 check(rejects([&] { rejected_view_save.get(); }) && !std::filesystem::exists(rejected_view) &&
       doc.wait_asset() && doc.wait_mesh() && Scene::load(project).encode() == original.encode() &&
       doc.copy_scene().encode() == original.encode() && view().page == Page::Avatar &&
       view().avatar.instance == instance && view().avatar.target == base_part && !view().avatar.busy,
       "Cancelling Apply rejects its saved result and returns to the original avatar part");

 prepare_first_person();
 {
   HoldAuthoringWorker hold(AuthoringWork::AvatarView);
   driver.tracked.trigger = 1; input.send(); sector(11); hold.wait_for_worker();
   pointer.tracked.valid = false;
   pointer.tracked.trigger = 1;
   input.send();
   check(!doc.frame().state->workspace, "Losing the modal controller parks the confirmed view update");
   driver.tracked.trigger = 0; input.send();
   input.mount(0);
   check(pending_avatar(0), "The remaining controller recovers the first-person job and its Save control");
   input.aim_tray(1, asset_tray_cancel_tile);
   pointer.tracked.valid = true; input.send();
   pointer.tracked.trigger = 0; input.send();
   check(pending_avatar(0) && !doc.asset_status().cancelling,
         "A held trigger on the recovered controller cannot press Cancel work");
   click(asset_tray_save_tile);
   check(Scene::load(project).encode() == original.encode(), "The queued Save leaves the original avatar file intact");
   click(close_tab);
 }
 check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(),
       "The VRM view transaction finishes on the ordered worker");
 const auto view_ordered = directory / "view-ordered.dsculpt";
 doc.save_async(view_ordered).get();
 check(!doc.frame().state->workspace, "Finishing a parked avatar edit leaves the tray closed");
 input.mount(1);
 const auto accepted = doc.copy_scene();
 const auto accepted_project = accepted.encode();
 const auto &record = accepted_project.at("view_edits").at(0);
 const auto &annotations = record.at("settings").at("firstPerson").at("meshAnnotations");
 check(view().page == Page::Avatar && view().owner == 1 && view().avatar.instance == instance &&
       view().avatar.target == base_part && !view().avatar.busy &&
       Scene::load(project).encode() == accepted_project &&
       record.at("group") == instance && annotations[0].at("type") == "firstPersonOnly",
       "Reopening restores the avatar part and Save retains the exact first-person policy");
 input.mount(0);
 click(asset_tray_control_tile(7));
 check(view().page == Page::Files && view().files.selection == "Standard VRM", "Export opens Files on the chosen avatar's VRM format");
 click(asset_source_tile(5));
 check(view().files.selection == "Editable VRM · 256", "The mounted export offers the source-backed editable VRM");
 click(close_tab);
 check(!doc.frame().state->workspace, "The avatar export tray closes before confirmation");
 input.mount(1);
 check(view().owner == 1 && view().page == Page::Files && view().files.selection == "Editable VRM · 256" &&
       view().files.back == Page::Avatar && doc.copy_scene().encode() == accepted_project,
       "The other controller restores the avatar export with the same format and source");
 click(fit_apply_tile);
 for (size_t i = 0; i < 2500 && doc.frame().state->pending_exports; ++i)
   std::this_thread::sleep_for(std::chrono::milliseconds(2));
 if (!doc.frame().state->error.empty()) throw std::runtime_error(doc.frame().state->error);
 auto output = view_ordered;
 output.replace_extension(".vrm");
 std::ifstream file(output, std::ios::binary);
 const std::vector<uint8_t> bytes(std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{});
 const auto editable = extract_native_authoring(bytes);
 check(editable && editable->encode().at("view_edits") == accepted_project.at("view_edits") &&
       editable->object(base_part).painted->encode() == accepted.object(base_part).painted->encode(),
       "Editable VRM retains the actual first-person record and exact paint");
 click(files_back_tile);
 check(view().page == Page::Avatar && view().avatar.instance == instance && view().avatar.target == base_part,
       "Files returns to the originating avatar and part after remount");
 input.mount(0);
 click(asset_tray_back_tile);
 check(view().page == Page::Nodes && doc.undo() && doc.copy_scene().encode() == original.encode() &&
       doc.redo() && doc.copy_scene().encode() == accepted.encode(),
       "The mounted VRM edit has exact document Undo and Redo");
 click(graph_control(DragTransform));
 click(asset_tray_control_tile(3));
 const auto expressions_ready = [&] {
   check(doc.wait_mesh() && doc.frame().state->expressions && doc.frame().state->expressions->ready &&
         view().page == Page::Expressions, "The mounted preview evaluates the real source expressions");
 };
 const auto pick_expression = [&](std::string_view name) {
   const auto state = doc.frame().state->expressions;
   const auto entry = std::ranges::find(state->entries, name, &VrmExpressionEntry::name);
   if (entry == state->entries.end()) throw std::runtime_error("Missing test expression");
   const auto index = size_t(entry - state->entries.begin());
   const auto page = index / asset_source_page_size;
   while (view().expressions.page < page) click(projection_page_tile(true));
   while (view().expressions.page > page) click(projection_page_tile(false));
   click(asset_source_tile(index % asset_source_page_size));
 };
 expressions_ready();
 pick_expression("Soft smile 6");
 check(view().expressions.page > 0 && !view().expressions.binary && view().expressions.name == "Soft smile 6",
       "A continuous custom expression can be picked by name on the next page");
 aim(expression_weight_tile); pointer.tracked.trigger = 1; input.send();
 check(view().expressions.press && view().expressions.press->weight > .45f && view().expressions.weight == 0,
       "Holding the slider stages a value before release");
 aim(asset_source_tile(0)); pointer.tracked.trigger = 0; input.send();
 check(view().expressions.weight == 0 && doc.copy_scene().encode() == accepted_project,
       "Off-slider release leaves both expression weight and scene unchanged");
 click(expression_weight_tile); expressions_ready();
 check(std::abs(view().expressions.weight - .5f) < .001f && doc.copy_scene().encode() == accepted_project,
       "The continuous weight previews without changing saved authoring content");
 const auto depth = view().undo;
 const auto linked = std::ranges::find_if(original.objects(), [](const auto &part) {
   return part.appearance && part.appearance->source_node == 2;
 });
 if (linked == original.objects().end()) throw std::runtime_error("Missing linked expression part");
 const auto linked_part = linked->id;
 const auto duplicated = append_native_scene(original, original);
 const auto both_avatars = Scene::decode(duplicated.scene.encode());
 const auto original_body = std::ranges::find(original.objects(), base_part, &SculptObject::id);
 const auto other_body = duplicated.objects.at(size_t(original_body - original.objects().begin()));
 const auto other_link = duplicated.objects.at(size_t(linked - original.objects().begin()));
 const auto scoped_bindings = [&](uint64_t object, uint64_t expected_link) {
   const auto catalog = describe_vrm1_expressions(both_avatars, object);
   const auto item = std::ranges::find(catalog, "Soft smile 6", &Vrm1ExpressionDescription::name);
   return item != catalog.end() && item->morph_rows == 2 && item->morph_bindings && item->morph_bindings->size() == 2 &&
       item->morph_bindings->at(0).targets && item->morph_bindings->at(1).targets &&
       *item->morph_bindings->at(0).targets == std::vector<Vrm1ExpressionShapeTarget>{{object, 0}} &&
       *item->morph_bindings->at(1).targets == std::vector<Vrm1ExpressionShapeTarget>{{expected_link, 0}};
 };
 check(scoped_bindings(base_part, linked_part) && scoped_bindings(other_body, other_link),
       "Repeated source node IDs resolve within each independent avatar after native restart");
 click(expression_bindings_tile);
 const auto bindings = view().expressions;
 check(bindings.inspecting_bindings && bindings.count == 2 &&
       bindings.binding_targets[0] == Vrm1ExpressionShapeTarget{base_part, 0} &&
       bindings.binding_targets[1] == Vrm1ExpressionShapeTarget{linked_part, 0} &&
       bindings.binding_details[1].starts_with("25%"), "The expression lists the exact source keys and binding weights on both parts");
 aim(expression_binding_tile(1)); pointer.tracked.trigger = 1; input.send();
 aim(expression_binding_tile(0)); pointer.tracked.trigger = 0; input.send();
 check(view().expressions.inspecting_bindings && doc.copy_scene().encode() == accepted_project,
       "An off-card release keeps the expression preview and original editing target");
 click(expression_binding_tile(1));
 auto linked_scene = accepted;
 linked_scene.select(linked_part);
 check(view().page == Page::Shapes && view().object_nodes.object == linked_part && view().object_nodes.active == 0 &&
       !doc.frame().state->expressions && view().undo == depth && doc.copy_scene().encode() == linked_scene.encode(),
       "Following a bound key focuses its native part without committing the preview or adding History");
 click(shape_expressions_tile); expressions_ready();
 click(asset_tray_back_tile);
 check(view().page == Page::Shapes && view().object_nodes.object == linked_part && view().object_nodes.active == 0,
       "Cancelling Expressions returns to the originating shape key");
 click(shape_expressions_tile); expressions_ready();
 pick_expression("Soft smile 6"); click(expression_bindings_tile);
 click(expression_binding_tile(0));
 check(view().page == Page::Shapes && view().object_nodes.object == base_part && view().undo == depth &&
       doc.copy_scene().encode() == accepted_project, "A binding on another part returns to the exact original authored mesh");
 click(shape_expressions_tile); expressions_ready();
 pick_expression("Soft smile 6"); click(expression_weight_tile); expressions_ready();
 click(expression_reset_tile); expressions_ready();
 check(!view().expressions.has_weights, "Reset clears the staged expression mix");
 click(expression_weight_tile); expressions_ready();
 driver.tracked.valid = false; input.send();
 check(!doc.frame().state->workspace && !doc.frame().state->expressions && doc.copy_scene().encode() == accepted_project,
       "Losing the tray controller discards the weighted preview without publishing it");
 driver.tracked.valid = true; input.send();
 mount(); click(graph_control(DragTransform)); click(asset_tray_control_tile(3)); expressions_ready();
 pick_expression("happy");
 click(expression_weight_tile); expressions_ready();
 check(view().expressions.binary && view().expressions.weight == 1,
       "The binary controller toggle switches the original happy expression on");
 aim(expression_apply_tile); pointer.tracked.trigger = 1; input.send();
 pointer.tracked.valid = false; input.send();
 pointer.tracked.valid = true; pointer.tracked.trigger = 0; input.send();
 check(view().page == Page::Expressions && !view().expressions.press && doc.copy_scene().encode() == accepted_project,
       "Losing the pointing controller disarms an unconfirmed pose Apply");
 const auto rejected_path = directory / "cancelled-expression.dsculpt";
 std::future<void> rejected_save;
 {
   HoldAuthoringWorker hold(AuthoringWork::Expressions);
   click(expression_apply_tile); hold.wait_for_worker();
   click(close_tab);
   check(!doc.frame().state->workspace && !doc.frame().state->expressions,
         "Close parks the accepted expression job with the preview cleared");
   input.mount(1);
   check(view().page == Page::Expressions && view().owner == 1 && view().expressions.busy &&
         view().avatar.instance == instance && view().avatar.target == base_part &&
         doc.frame().state->can_cancel_asset && doc.frame().state->can_save_after_asset,
         "Remounting restores the same Apply job and source avatar on the other hand");
   click(asset_tray_save_tile);
   rejected_save = doc.save_async(rejected_path);
   click(asset_tray_cancel_tile);
   check(doc.asset_status().cancelling, "The remounted Cancel stops the same accepted expression job");
 }
 check(rejects([&] { rejected_save.get(); }) && !std::filesystem::exists(rejected_path) &&
       Scene::load(view_ordered).encode() == accepted_project, "Cancelling the remounted Apply rejects its dependent saves");
 check(doc.wait_asset() && doc.wait_mesh() && view().page == Page::Avatar && doc.copy_scene().encode() == accepted_project,
       "Cancel work restores the prior authored pose and avatar scope");
 click(asset_tray_control_tile(3)); expressions_ready();
 pick_expression("happy");
 click(expression_weight_tile); expressions_ready();
 {
   HoldAuthoringWorker hold(AuthoringWork::Expressions);
   click(expression_apply_tile); hold.wait_for_worker();
   check(view().expressions.busy && doc.frame().state->can_save_after_asset,
         "Pose Apply keeps Cancel work and Save when ready on the mounted tray");
   pointer.tracked.valid = false;
   pointer.tracked.trigger = 1;
   input.send();
   check(!doc.frame().state->workspace, "Losing the holder parks a confirmed expression Apply");
   input.mount(0);
   check(view().page == Page::Expressions && view().owner == 0 && view().expressions.busy &&
         doc.frame().state->can_save_after_asset, "The remaining controller recovers the same Apply and Save controls");
   input.aim_tray(1, asset_tray_cancel_tile);
   pointer.tracked.valid = true; input.send();
   pointer.tracked.trigger = 0; input.send();
   check(view().expressions.busy && !doc.asset_status().cancelling,
         "A held trigger on the recovered controller cannot press Cancel");
   click(asset_tray_save_tile);
   check(Scene::load(view_ordered).encode() == accepted_project, "Queued Save waits for the authored pose");
   click(close_tab);
 }
 check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(),
       "Static expression Apply finishes on the source worker");
 check(!doc.frame().state->workspace, "Finishing a parked expression leaves the tray closed");
 input.mount(1);
 doc.save_async(directory / "expression-ordered.dsculpt").get();
 input.send();
 const auto posed = doc.copy_scene().encode();
 Vrm1ExpressionWeights weights;
 weights.preset["happy"] = 1;
 check(view().page == Page::Avatar && view().avatar.instance == instance && view().avatar.target == base_part &&
       view().previous_edit == Edit::ApplyExpressions && posed == bake_vrm1_expression_pose(accepted, base_part, weights).encode() &&
       Scene::load(view_ordered).encode() == posed, "The authored pose matches the native evaluator and ordered Save exactly");
 check(doc.undo() && doc.copy_scene().encode() == accepted_project && doc.redo() && doc.copy_scene().encode() == posed,
       "The mounted pose has exact Undo and Redo");
 check(doc.undo() && doc.wait_mesh(), "The source pose is ready for an Apply from Shapes");
 click(asset_tray_control_tile(3)); expressions_ready();
 pick_expression("Soft smile 6");
 click(expression_bindings_tile);
 click(expression_binding_tile(0));
 const auto origin = view().object_nodes;
 check(view().page == Page::Shapes && origin.object == base_part, "The original bound key opens its native Shapes graph");
 click(shape_expressions_tile); expressions_ready();
 pick_expression("happy");
 click(expression_weight_tile); expressions_ready();
 {
   HoldAuthoringWorker hold(AuthoringWork::Expressions);
   click(expression_apply_tile); hold.wait_for_worker();
   click(close_tab); input.mount(0);
   check(view().expressions.busy && view().expressions.back == Page::Shapes &&
         view().object_nodes.active == origin.active && view().object_nodes.page == origin.page,
         "A remounted Apply from Shapes keeps the original key and browsed page");
   click(close_tab);
 }
 check(doc.wait_asset() && doc.wait_mesh() && !doc.frame().state->workspace,
       "Apply from Shapes can finish with the tray closed");
 input.mount(1);
 check(view().page == Page::Shapes && view().object_nodes.object == base_part &&
       view().object_nodes.active == origin.active && view().object_nodes.page == origin.page &&
       doc.copy_scene().encode() == posed, "Reopening returns to the original Shapes graph and exact accepted pose");
 doc.finish_spatial();
}

void files_tray_fixture(const std::filesystem::path &project) {
 uv_tray_source().save(project);
 const auto assets = project.parent_path() / "Models";
 std::filesystem::create_directories(assets);
 for (size_t i = 0; i < 7; ++i) {
   const auto name = i < 6 ? "Sample " + std::to_string(i + 1) : "Target triangle";
   std::ofstream model(assets / (name + ".obj"));
   model << "o " << name << "\nv 0 0 0\nv .3 0 0\nv 0 .4 0\nvt 0 0\nvt 1 0\nvt 0 1\nvn 0 0 1\nf 1/1/1 2/2/1 3/3/1\n";
   if (!model) throw std::runtime_error("Could not write OBJ fixture");
 }
 std::filesystem::copy_file(std::filesystem::path(__FILE__).parent_path() / "fixtures/import-named-uv.fbx",
                           assets / "UV reference.fbx", std::filesystem::copy_options::overwrite_existing);
 const auto write_image = [&](const char *name, const Image &image) {
   const auto png = image.png();
   std::ofstream file(assets / name, std::ios::binary);
   file.write(reinterpret_cast<const char *>(png.data()), png.size());
   if (!file) throw std::runtime_error("Could not write an FBX fixture texture");
 };
 write_image("color.png", Image{2,2,{255,0,0,255,0,255,0,255,0,0,255,255,255,255,0,255}});
 write_image("normal.png", Image{1,1,{230,153,204,255}});
}

void spatial_files_tray(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "files-tray.dsculpt";
 files_tray_fixture(project);
 auto output = project;
 output.replace_extension(".glb");
 std::filesystem::remove(output);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "A painted native project opens for the Files tray");
 const auto original = doc.copy_scene();
 Controller input(doc);
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 const auto aim = [&](CanvasTransform panel, float u, float v, size_t hand = 1) {
   input.f.hands[hand].tracked.aim = {ob::transform(panel, {(u-.5f)*.6f, (.5f-v)*.6f, .32f}),
                                 panel.orientation, 1};
 };
 const auto tile_aim = [&](Tile tile) { aim(view().panel, tile.x + tile.width/2, tile.y + tile.height/2); };
 const auto click = [&](Tile tile) { tile_aim(tile); input.click(1); };
 const auto modal = [&](float x, float y) {
   aim(doc.frame().state->panel, x/640.f, y/640.f);
   input.click(1); input.send();
 };
 const auto wait_folder = [&] {
   for (size_t i = 0; i < 500 && view().files.scanning; ++i)
     std::this_thread::sleep_for(std::chrono::milliseconds(2));
   if (view().files.scanning || !doc.frame().state->importing) throw std::runtime_error("Folder scan timed out");
 };
 const auto wait_export = [&](std::string_view expected_error = {}) {
   for (size_t i = 0; i < 2500 && doc.frame().state->pending_exports; ++i)
     std::this_thread::sleep_for(std::chrono::milliseconds(2));
   const auto state = doc.frame().state;
   if (state->pending_exports) throw std::runtime_error("Mounted export did not finish");
   if (!expected_error.empty()) {
     check(state->error.find(expected_error) != std::string::npos, "The named export reports the expected refusal");
     return;
   }
   if (!state->error.empty()) throw std::runtime_error(state->error);
   if (!state->message.starts_with("Exported "))
     throw std::runtime_error("Expected the mounted export to finish");
   if (state->workspace) input.send();
 };
 input.mount(0);
 click(tab(1)); click(function_files_tile); wait_folder();
 check(view().page == Page::Files && view().files.rows[0].name == "Models/" && !doc.frame().state->menu,
       "Files mounts the native project folder and names its child directory");
 click(fit_apply_tile); wait_folder();
 check(view().files.pages == 2 && std::filesystem::path(view().files.folder).filename() == "Models",
       "Opening a named folder pages its real import entries");
 click(projection_page_tile(true));
 auto &trigger = input.f.hands[1].tracked.trigger;
 tile_aim(asset_source_tile(0)); trigger = 1; input.send();
 tile_aim(asset_source_tile(1)); trigger = 0; input.send();
 check(view().files.selection == "Sample 1.obj", "Off-card release retains the selected file");
 tile_aim(asset_source_tile(0)); trigger = 1; input.send();
 doc.object_visibility(original.active().id, false);
 trigger = 0; input.send();
 doc.object_visibility(original.active().id, true);
 check(view().files.selection == "Sample 1.obj" && !view().files.can_apply && !view().files.press,
       "A scene change rejects the pressed filename and requires a fresh import source");
 click(asset_tray_control_tile(1)); wait_folder();
 click(projection_page_tile(true));
 click(asset_source_tile(0));
 check(view().files.selection == "Target triangle.obj", "Releasing over a named second-page OBJ selects it");
 click(asset_tray_control_tile(2));
 click(fit_apply_tile);
 check(doc.frame().state->controls.parameter == VrParameter::ImportUnitScale, "Custom scale opens the shared native parameter editor");
 modal(160, 609);
 check(view().page == Page::Files && view().files.mode == FileMode::Options &&
       doc.import_settings().choices.units == ImportUnits::FromFile, "Cancel returns to import options without changing units");
 click(fit_apply_tile); modal(470, 609);
 check(view().files.mode == FileMode::Options && doc.import_settings().choices.units == ImportUnits::Custom,
       "Apply sets the shared import units and returns to the mounted options");
 click(files_back_tile);
 check(view().files.page == 1 && view().files.selection == "Target triangle.obj", "Back returns to the selected file and page");
 click(fit_apply_tile);
 check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(), "The real OBJ import worker finishes");
 input.send();
 const auto imported_obj = doc.copy_scene();
 check(imported_obj.objects().size() == original.objects().size() + 1 && imported_obj.active().painted &&
       imported_obj.active().painted->mesh().indices.size() == 3 && view().files.can_apply,
       "OBJ import publishes a real triangle and keeps the browser ready for the new scene");
 click(asset_source_tile(1));
 check(view().files.selection == "UV reference.fbx", "The mounted browser selects a standard FBX from the same folder");
 click(fit_apply_tile);
 check(doc.wait_asset() && doc.wait_mesh(), "The real FBX import worker finishes");
 if (!doc.frame().state->error.empty()) throw std::runtime_error(doc.frame().state->error);
 input.send();
 const auto imported = doc.copy_scene();
 check(imported.objects().size() > imported_obj.objects().size() &&
       imported.object(original.active().id).painted->encode() == original.active().painted->encode(),
       "Repeated import retains the existing mesh and its exact paint");
 click(files_export_tile);
 check(view().files.mode == FileMode::Export && view().files.selection == "Standard GLB" &&
       std::filesystem::path(view().files.destination) == output,
       "The mounted export shows the exact GLB destination before writing");
 tile_aim(fit_apply_tile); trigger = 1; input.send();
 check(view().files.press && !doc.frame().state->pending_exports && !std::filesystem::exists(output),
       "Holding Export stages the action without queuing a write");
 tile_aim(files_back_tile); trigger = 0; input.send();
 check(view().page == Page::Files && !view().files.press && !std::filesystem::exists(output),
       "Releasing Export away from the button discards the action");
 tile_aim(fit_apply_tile); trigger = 1; input.send();
 input.f.hands[0].tracked.valid = false; input.send();
 check(!doc.frame().state->workspace && !doc.frame().state->pending_exports,
       "Losing the tray holder while Export is held leaves no accepted export");
 trigger = 0; input.send();
 input.mount(1);
 check(view().owner == 1 && view().files.mode == FileMode::Export && !view().files.press &&
       std::filesystem::path(view().files.folder).filename() == "Models" && view().files.selection == "Standard GLB" &&
       !std::filesystem::exists(output), "Remount preserves the export format and folder and requires a fresh press");
 input.f.hands[0].tracked.valid = true; input.send();
 click(fit_apply_tile); wait_export();
 std::ifstream glb(output, std::ios::binary);
 std::string magic(4, '\0');
 glb.read(magic.data(), magic.size());
 check(glb && magic == "glTF" && std::filesystem::file_size(output) > 1024 &&
       doc.copy_scene().encode() == imported.encode(), "The worker writes a standard GLB and preserves the accepted scene");
 glb.seekg(0);
 const std::vector<uint8_t> original_standard(std::istreambuf_iterator<char>{glb}, std::istreambuf_iterator<char>{});
 click(asset_source_tile(1));
 check(view().files.selection == "Editable GLB · 256", "The mounted export exposes the native editable format");
 const auto models = std::filesystem::canonical(directory / "Models");
 const auto named = models / "é.glb";
 std::filesystem::remove(named);
 const auto key = [&](int index) {
   using namespace detail;
   click({spatial_text_left + index % spatial_text_columns * spatial_text_cell_w,
          spatial_text_top + index / spatial_text_columns * spatial_text_cell_h,
          spatial_text_cell_w - spatial_text_gap, spatial_text_cell_h - spatial_text_gap});
 };
 const auto review_name = [&] {
   click(asset_tray_control_tile(FilesTray::save_as_slot));
   key(47); key(14); key(8); key(49); key(49);
   check(view().files.save_as && view().files.save_as->destination == named.string(),
         "Export review names the Unicode file in the browsed folder and adds the selected extension");
 };
 const auto refresh_output_folder = [&] {
   tile_aim(asset_tray_control_tile(1)); trigger = 1; input.send(false);
   trigger = 0; input.send(); wait_folder();
   check(view().files.controls[FilesTray::save_as_slot].enabled && view().files.error.empty(),
         "Refreshing the export folder restores named export after a refusal");
 };
 click(projection_page_tile(true));
 check(view().files.page == 1 && view().files.selection == "Editable GLB · 256",
       "Browsing another format page leaves the chosen format active");
 review_name();
 input.f.hands[1].joystick = true; input.send();
 input.f.hands[1].joystick = false; input.send();
 input.mount(1);
 check(view().files.page == 1 && view().files.selection == "Editable GLB · 256" &&
       !view().files.save_as && !std::filesystem::exists(named),
       "Remount keeps the browsed format page and discards an unconfirmed filename review");
 review_name();
 tile_aim(asset_tray_save_tile); trigger = 1; input.send();
 tile_aim(asset_tray_cancel_tile); trigger = 0; input.send();
 check(view().files.save_as && !std::filesystem::exists(named), "An off-target release leaves the named export unwritten");
 tile_aim(asset_tray_save_tile); trigger = 1; input.send();
 std::filesystem::create_symlink("unrelated.glb", named);
 trigger = 0; input.send(false); wait_export("already exists");
 check(std::filesystem::read_symlink(named) == "unrelated.glb" && !std::filesystem::exists(models / "unrelated.glb"),
       "An entry created during review survives and the export leaves its target absent");
 std::filesystem::remove(named);
 refresh_output_folder();
 review_name();
 {
   HoldAuthoringWorker hold(AuthoringWork::ExportGlb);
   click(asset_tray_save_tile);
   hold.wait_for_worker();
   check(view().files.can_cancel_export && view().files.destination == named.string(),
         "An accepted named export displays its exact path while preparing");
   const auto accepted = view().files.export_work.lock();
   input.f.hands[1].tracked.valid = false; input.send();
   check(!doc.frame().state->workspace && doc.frame().state->pending_exports == 1,
         "Losing tracking leaves the confirmed named export running");
   input.mount(0);
   check(view().owner == 0 && view().files.mode == FileMode::Export && view().files.can_cancel_export &&
         view().files.export_work.lock() == accepted && view().files.destination == named.string() &&
         view().files.page == 1 && view().files.selection == "Editable GLB · 256" &&
         view().files.folder == models.string(),
         "The other controller recovers the exact export, folder and selected format");
   const auto cancel = asset_tray_control_tile(7);
   aim(view().panel, cancel.x + cancel.width/2, cancel.y + cancel.height/2, 0);
   input.click(0);
   check(accepted->cancelled(), "Cancel changes only the exact accepted export token");
   input.f.hands[1].tracked.valid = true; input.send();
 }
 for (size_t i = 0; i < 2500 && doc.frame().state->pending_exports; ++i)
   std::this_thread::sleep_for(std::chrono::milliseconds(2));
 check(!doc.frame().state->pending_exports && !std::filesystem::exists(named) &&
       doc.copy_scene().encode() == imported.encode() && doc.frame().state->error.empty(),
       "A cancelled export writes no file and keeps the accepted scene exact");
 review_name();
 {
   HoldAuthoringWorker hold(AuthoringWork::ExportGlb);
   click(asset_tray_save_tile);
   hold.wait_for_worker();
   input.f.hands[0].joystick = true; input.send();
   input.f.hands[0].joystick = false; input.send();
   check(!doc.frame().state->workspace && doc.frame().state->pending_exports == 1,
         "Close parks the export context while the worker finishes");
 }
 wait_export();
 input.mount(1);
 check(view().page == Page::Files && view().files.mode == FileMode::Export &&
       view().files.page == 1 && view().files.selection == "Editable GLB · 256" &&
       view().files.folder == models.string() &&
       !view().files.can_cancel_export && view().files.can_apply && !view().files.save_as,
       "An export can finish while closed and remount restores ready controls in the same folder and format");
 std::ifstream editable(named, std::ios::binary);
 const std::vector<uint8_t> package(std::istreambuf_iterator<char>{editable}, std::istreambuf_iterator<char>{});
 const auto restored = extract_native_authoring(package);
 check(restored && restored->encode() == imported.encode() && doc.frame().state->project_path == project &&
       doc.copy_scene().encode() == imported.encode(), "The named Editable GLB embeds the exact authored project and retains its native path");
 std::ifstream standard(output, std::ios::binary);
 const std::vector<uint8_t> standard_bytes(std::istreambuf_iterator<char>{standard}, std::istreambuf_iterator<char>{});
 check(standard_bytes == original_standard, "The previously exported Standard GLB remains byte-identical");
 review_name();
 const auto renamed_folder = models.parent_path() / "Moved models";
 tile_aim(asset_tray_save_tile); trigger = 1; input.send();
 std::filesystem::rename(models, renamed_folder);
 std::filesystem::create_directory(models);
 trigger = 0; input.send(false); wait_export("Refresh the folder");
 check(std::filesystem::is_empty(models) && std::filesystem::is_regular_file(renamed_folder / named.filename()) &&
       std::ranges::none_of(std::filesystem::directory_iterator(renamed_folder), [](const auto &entry) {
         return entry.path().filename().string().starts_with(".dome-sculpt-");
       }), "Replacing the reviewed directory leaves the new folder empty and no staging files");
 std::filesystem::remove(models);
 std::filesystem::rename(renamed_folder, models);
 refresh_output_folder();
 click(asset_tray_control_tile(0)); doc.save_async(directory / "ordered.dsculpt").get();
 check(Scene::load(project).encode() == imported.encode(), "Files Save writes the exact accepted project");
 click(files_back_tile);
 check(view().page == Page::Functions && !doc.frame().state->importing, "Back leaves no orphaned native browser");
 check(doc.undo() && doc.copy_scene().encode() == imported_obj.encode() &&
       doc.undo() && doc.copy_scene().encode() == original.encode(), "OBJ and FBX import are separate exact history steps");
 doc.finish_spatial();
}

void spatial_files_import_handoff(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 const auto project = directory / "import-handoff.dsculpt";
 std::filesystem::create_directories(directory);
 files_tray_fixture(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "A painted project opens for the import handoff");
 const auto original = doc.copy_scene();
 const auto original_selection = doc.frame().state->selected_objects;
 Controller input(doc);
 size_t pointing = 1;
 const auto state = [&] { return doc.frame().state; };
 const auto view = [&] { return state()->workspace.value(); };
 const auto mount = [&](size_t owner) { input.mount(owner); pointing = 1 - owner; };
 const auto aim = [&](Tile tile) { input.aim_tray(pointing, tile); };
 const auto pressure = [&](float value) { input.f.hands[pointing].tracked.trigger = value; input.send(); };
 const auto click = [&](Tile tile) { aim(tile); input.click(pointing); };
 const auto wait_folder = [&] {
   for (size_t i = 0; i < 500 && view().files.scanning; ++i)
     std::this_thread::sleep_for(std::chrono::milliseconds(2));
   check(!view().files.scanning && state()->importing && state()->error.empty(), "The real folder scan is ready");
 };
 const auto open_files = [&] { click(tab(size_t(Page::Functions))); click(function_files_tile); wait_folder(); };
 const auto select_second_page = [&](size_t row) {
   click(projection_page_tile(true));
   click(asset_source_tile(row));
 };
 mount(0);
 open_files();
 uint64_t request = 0;
 {
   HoldAuthoringWorker hold(AuthoringWork::ImportScan);
   click(fit_apply_tile); hold.wait_for_worker();
   request = view().files.request;
   check(view().files.scanning, "The child-folder scan owns a distinct request");
   click(close_tab);
   check(!state()->workspace && !state()->importing, "Closing during a scan releases the live browser");
 }
 doc.save_async(project).get();
 mount(1);
 check(view().owner == 1 && view().page == Page::Files && view().files.request == request && !view().files.scanning &&
       std::filesystem::path(view().files.folder).filename() == "Models",
       "The other controller receives the same folder scan after it completes with the tray closed");
 select_second_page(0);
 check(view().files.selection == "Target triangle.obj" && view().files.page == 1, "The draft identifies the second-page OBJ");
 aim(fit_apply_tile); pressure(1);
 check(view().files.press && view().files.press->import && !state()->asset_busy &&
       doc.copy_scene().encode() == original.encode(), "Import begins only after release on the captured button");
 aim(asset_source_tile(1)); pressure(0);
 check(!view().files.press && !state()->asset_busy, "Releasing over a file row leaves the exact selection and scene");
 aim(fit_apply_tile); pressure(1);
 auto settings = doc.import_settings();
 settings.paint_resolution = 256;
 doc.configure_import(settings);
 pressure(0);
 check(!view().files.press && !state()->asset_busy && view().files.selection == "Target triangle.obj",
       "A change to the captured import settings disarms the held command");
 const auto dependent = directory / (new_recovery_id() + "-cancelled-import.dsculpt");
 std::future<void> rejected_save;
 {
   HoldAuthoringWorker hold(AuthoringWork::ImportModel);
   click(fit_apply_tile); hold.wait_for_worker();
   const auto work = view().files.work.lock();
   check(view().files.importing && state()->can_save_after_asset && doc.copy_scene().encode() == original.encode(),
         "The native OBJ worker prepares a detached scene");
   click(asset_tray_save_tile);
   rejected_save = doc.save_async(dependent);
   auto &lost = input.f.hands[1].tracked;
   lost.valid = false; lost.trigger = 1; input.send();
   check(!state()->workspace && state()->asset_busy, "Losing the holder leaves the same import running");
   mount(0);
   check(view().owner == 0 && view().page == Page::Files && view().files.importing && view().files.work.lock() == work,
         "The tracked controller mounts the same import worker");
   check(view().files.page == 1 && view().files.request == request,
         "The pending import retains its page and browser request");
   check(view().files.selection == "Target triangle.obj", "The remounted worker names the exact OBJ");
   aim(asset_tray_cancel_tile); lost.valid = true; input.send();
   check(!doc.asset_status().cancelling, "A returning held trigger cannot cancel the import");
   pressure(0);
   click(asset_tray_cancel_tile);
   check(doc.asset_status().cancelling, "A fresh press reaches Cancel on the remounted import");
 }
 check(rejects([&] { rejected_save.get(); }) && doc.wait_asset() && state()->error.empty() &&
       doc.copy_scene().encode() == original.encode() && state()->selected_objects == original_selection &&
       !std::filesystem::exists(dependent) && Scene::load(project).encode() == original.encode(),
       "Cancelling import preserves the project and rejects dependent saves");
 check(view().files.can_apply && view().files.selection == "Target triangle.obj" && doc.import_settings() == settings,
       "Cancel preserves the parsed browser and its accepted import settings for retry");
 click(fit_apply_tile);
 check(doc.wait_asset() && doc.wait_mesh() && state()->error.empty(), "The OBJ retry finishes while Files is mounted");
 const auto obj = doc.copy_scene();
 check(view().files.controls[FilesTray::show_import_slot].enabled && view().files.imported_object == obj.active().id &&
       obj.active().painted->mesh().indices.size() == 3 && view().previous_edit == Edit::ImportMesh,
       "Show imported identifies the new OBJ and History names the import");
 click(asset_tray_control_tile(FilesTray::show_import_slot));
 check(view().page == Page::Nodes && view().graph.selected == NodeKey{obj.active().id, false} && !state()->importing,
       "Show imported focuses the exact object in Nodes and releases the active browser");
 check(doc.undo() && doc.copy_scene().encode() == original.encode() && doc.redo() && doc.copy_scene().encode() == obj.encode() &&
       view().graph.selected == NodeKey{obj.active().id, false},
       "The imported OBJ and original paint are exact across Undo and Redo");
 open_files();
 click(fit_apply_tile); wait_folder();
 select_second_page(1);
 check(view().files.selection == "UV reference.fbx", "The same mounted workflow can import a standard FBX");
 {
   HoldAuthoringWorker hold(AuthoringWork::ImportModel);
   click(fit_apply_tile); hold.wait_for_worker();
   const auto work = view().files.work.lock();
   click(close_tab); mount(1);
   check(view().files.importing && view().owner == 1 && view().files.work.lock() == work, "Close also preserves the FBX worker");
   click(asset_tray_save_tile);
   check(Scene::load(project).encode() == original.encode(), "Save when ready leaves the file intact until FBX acceptance");
   click(close_tab);
 }
 check(doc.wait_asset() && doc.wait_mesh() && state()->error.empty() && !state()->workspace,
       "The real FBX worker finishes while the tray is closed");
 mount(0);
 const auto added = doc.copy_scene();
 check(view().page == Page::Nodes && view().graph.selected == NodeKey{added.active().id, false} &&
       view().graph.children_of == (added.active().group ? std::optional{added.active().group} : std::nullopt) &&
       view().previous_edit == Edit::ImportMesh && added.objects().size() > obj.objects().size(),
       "Remount focuses the imported FBX on its Nodes page");
 for (size_t i = 0; i < 500 && state()->dirty; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(2));
 check(Scene::load(project).encode() == added.encode() &&
       added.object(original.active().id).painted->encode() == original.active().painted->encode(),
       "Ordered Save and cold reopen preserve the new FBX and the exact original paint");
 doc.finish_spatial();
}

Scene skin_tray_scene() {
 auto scene = uv_tray_source();
 const auto target = scene.active().id;
 scene.active().name = "Painted recipient";
 const auto mesh = scene.active().painted->mesh();
 for (size_t i = 0; i < 7; ++i) {
   const auto id = scene.add(i == 6 ? "Transfer rig" : "Donor " + std::to_string(i + 1), Volume{});
   auto &object = scene.object(id);
   object.visible = false;
   object.mesh_active = true;
   object.painted = std::make_shared<PaintedMesh>(mesh, 64);
   DeformationState rig(mesh);
   rig.skeleton = Skeleton{{{"Pelvis", -1, {{0, -.08f, 0}}, .08f}, {"Spine", 0, {{0, .08f, 0}}, .08f}}};
   rig.skin.emplace();
   rig.skin->vertices.assign(mesh.positions.size(), i == 6 ? std::vector<Influence>{{0, .25f}, {1, .75f}} :
                                                            std::vector<Influence>{{0, 1.f}});
   scene.set_deformation(id, std::move(rig));
 }
 const auto sibling = scene.add("Second mesh", Volume{});
 scene.object(sibling).painted = std::make_shared<PaintedMesh>(mesh, 64);
 scene.object(sibling).mesh_active = true;
 scene.select(target);
 return scene;
}

void spatial_skin_tray(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "skin-tray.dsculpt";
 skin_tray_scene().save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "A painted recipient and seven hidden source rigs load");
 const auto source = doc.copy_scene();
 const auto target = source.active().id, donor = source.objects()[7].id, sibling = source.objects().back().id;
 Controller input(doc);
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 const auto aim = [&](CanvasTransform panel, float u, float v) {
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(u-.5f)*.6f, (.5f-v)*.6f, .32f}),
                                 panel.orientation, 1};
 };
 const auto tile_aim = [&](Tile tile) { aim(view().panel, tile.x + tile.width/2, tile.y + tile.height/2); };
 const auto click = [&](Tile tile) { tile_aim(tile); input.click(1); };
 const auto mount = [&] {
   auto &hand = input.f.hands[0];
   hand.tracked.squeeze = 1; input.send();
   hand.joystick = true; input.send();
   hand.joystick = false; hand.tracked.squeeze = 0; input.send();
   click(tab(1)); click(function_skin_tile);
 };
 mount();
 check(view().page == Page::Skin && view().skin.target == target && view().skin.pages == 2,
       "Functions opens the active recipient's paged skin tray");
 click(skin_method_tile(1));
 check(doc.frame().state->skin_options.mode == SkinAuthoringMode::Transfer && !view().skin.allow_batch,
       "Transfer offers eligible weighted sources for the active mesh");
 click(projection_page_tile(true));
 check(view().skin.rows[0].object == donor && view().skin.rows[0].name == "Transfer rig [hidden]",
       "The next page exposes the named hidden donor");
 auto &trigger = input.f.hands[1].tracked.trigger;
 tile_aim(asset_source_tile(0)); trigger = 1; input.send();
 tile_aim(asset_source_tile(1)); trigger = 0; input.send();
 check(view().skin.reference != donor, "An off-card release keeps the previous donor");
 tile_aim(asset_source_tile(0)); trigger = 1; input.send();
 doc.object_visibility(sibling, false);
 trigger = 0; input.send();
 check(!view().skin.press && view().skin.reference != donor, "A stale donor press is rejected");
 doc.object_visibility(sibling, true);
 click(asset_source_tile(0));
 check(view().skin.reference == donor && view().skin.rows[0].selected, "Releasing over the same card selects its rig");
 click(asset_tray_control_tile(0));
 check(doc.frame().state->controls.parameter == VrParameter::SkinDistances, "Distances opens the native parameter editor");
 aim(doc.frame().state->panel, 160.f/640, 609.f/640); input.click(1); input.send();
 check(view().page == Page::Skin && view().skin.page == 1 && view().skin.reference == donor &&
       doc.copy_scene().encode() == source.encode(), "Cancel restores the donor page and keeps the accepted scene exact");
 const auto run = asset_tray_control_tile(skin_run_slot);
 tile_aim(run); trigger = 1; input.send();
 check(view().skin.command_press && !doc.frame().state->asset_busy, "Transfer captures its donor without starting on press");
 tile_aim(asset_tray_control_tile(7)); trigger = 0; input.send();
 check(!view().skin.command_press && doc.copy_scene().encode() == source.encode(),
       "Releasing away from Transfer preserves the source and accepted scene");
 tile_aim(run); trigger = 1; input.send();
 input.f.hands[1].tracked.aimValid = false; input.send();
 input.f.hands[1].tracked.aimValid = true; trigger = 0; input.send();
 check(!view().skin.command_press && doc.copy_scene().encode() == source.encode(),
       "Losing aim cancels Transfer even if the pointer returns to the button");
 click(run);
 check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(), "The skin worker accepts the controller transfer");
 input.send();
 const auto transferred = doc.copy_scene();
 check(view().previous_edit == Edit::TransferSkin, "History names the accepted weight transfer");
 check(transferred.active().deformation && transferred.active().deformation->skin &&
       transferred.active().deformation->skin->encode() == source.object(donor).deformation->skin->encode(),
       "The active mesh receives the explicitly chosen donor weights");
 auto remainder = transferred;
 remainder.active().deformation = source.active().deformation;
 remainder.active().rig_source = source.active().rig_source;
 check(remainder.encode() == source.encode(), "Transfer preserves exact paint, mesh and donor data");
 click(asset_tray_control_tile(7));
 doc.save_async(directory / "ordered.dsculpt").get();
 check(Scene::load(project).encode() == transferred.encode(), "Tray Save writes the accepted transfer");
 click(skin_joints_tile);
 check(view().page == Page::Joints && view().object_nodes.count == 2, "The accepted rig opens directly in the joint graph");
 click(joint_children_tile);
 check(view().object_nodes.joints.scope == 0, "The recipient's root opens its child branch");
 click(joint_skin_tile);
 click(skin_back_tile);
 check(view().page == Page::Joints && view().object_nodes.object == target && view().object_nodes.joints.scope == 0,
       "Binding can return to the originating joint branch");
 click(node_document_tile(Page::Joints, 0));
 check(doc.copy_scene().encode() == source.encode() && view().page == Page::Nodes &&
       view().graph.selected == NodeKey{target, false} && !view().graph.has_joint_nodes,
       "Undo of a first binding returns to the restored mesh card when its joint graph no longer exists");
 click(node_document_tiles[1]);
 check(doc.copy_scene().encode() == transferred.encode() && view().graph.has_joint_nodes,
       "Redo from that card restores the complete binding in one step");
 click(close_tab);
 doc.configure_selection(true);
 doc.select_objects(std::array{sibling, target});
 check(doc.wait_mesh(), "Both explicitly selected meshes are ready");
 mount();
 click(skin_method_tile(3));
 check(view().skin.allow_batch && !view().skin.batch && view().skin.selected_count == 2,
       "The surface-heat tray defaults to the active mesh even with a multi-selection");
 click(asset_tray_control_tile(skin_scope_slot));
 check(view().skin.batch && view().skin.controls[skin_run_slot].enabled, "The controller explicitly opts into binding both meshes");
 click(asset_tray_control_tile(skin_run_slot));
 check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(), "The selected surface-heat worker accepts both meshes");
 const auto bound = doc.copy_scene();
 check(bound.object(sibling).deformation && bound.object(sibling).deformation->skin &&
       bound.object(target).deformation && bound.object(target).deformation->skin,
       "The accepted operation publishes normalized skin on both targets");
 check(view().previous_edit == Edit::BindSkin, "History records the batch as one named bind");
 check(doc.undo() && doc.copy_scene().encode() == transferred.encode(), "Batch binding undoes both targets as one step");
 doc.finish_spatial();
}

Scene skin_cleanup_scene() {
 auto scene = uv_tray_source();
 const auto object = scene.active().id;
 scene.active().name = "Weighted study";
 const auto &mesh = scene.active().painted->mesh();
 DeformationState rig(mesh);
 rig.skeleton = Skeleton{{{"Root", -1, {}, .12f}, {"Spine", 0, {{0, .1f, 0}}, .1f},
                         {"Neck", 1, {{0, .08f, 0}}, .08f}, {"Head", 2, {{0, .06f, 0}}, .06f},
                         {"Jaw", 3, {{0, .04f, 0}}, .04f}}};
 rig.skin.emplace();
 rig.skin->vertices.assign(mesh.positions.size(), {{0, .25f}, {1, .5f}, {2, .125f}, {3, .09375f}, {4, .03125f}});
 rig.morphs.emplace(mesh);
 auto positions = mesh.positions;
 positions[0].z += .01f;
 rig.morphs->set_target(mesh, "Profile", positions);
 rig.morph_weights = {.25f};
 for (const auto &bone : rig.skeleton->bones) rig.pose.push_back(bone.rest);
 rig.pose[3].translation.z += .01f;
 scene.set_deformation(object, std::move(rig));
 scene.add("Clay reference", Volume{}, {{.8f, 0, 0}, {}, 1});
 scene.select(object);
 return scene;
}

void spatial_skin_cleanup(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "skin-cleanup.dsculpt";
 const auto source = skin_cleanup_scene();
 source.save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "The painted project opens with its original rig and shape key");
 auto weights = doc.frame().state->weights;
 weights.locks = {1, 0, 0, 0, 0};
 doc.weight_settings(weights);
 check(doc.wait_mesh(), "The root influence is locked for the cleanup");
 Controller input(doc);
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 size_t pointer_hand = 1;
 const auto point = [&](CanvasTransform panel, float u, float v) {
   input.f.hands[pointer_hand].tracked.aim = {ob::transform(panel, {(u-.5f)*.6f, (.5f-v)*.6f, .32f}), panel.orientation, 1};
 };
 const auto aim = [&](Tile tile) { point(view().panel, tile.x + tile.width/2, tile.y + tile.height/2); };
 const auto click = [&](Tile tile) { aim(tile); input.click(pointer_hand); };
 const auto mount = [&](size_t owner) {
   auto &holder = input.f.hands[owner];
   holder.tracked.squeeze = 1; input.send();
   holder.joystick = true; input.send();
   holder.joystick = false; holder.tracked.squeeze = 0; input.send();
   pointer_hand = 1 - owner;
 };
 mount(0);
 click(tab(size_t(Page::Nodes))); click(joints_tab); click(joint_children_tile);
 check(view().page == Page::Joints && view().object_nodes.joints.scope == 0,
       "The cleanup originates from the root joint's child branch");
 click(joint_skin_tile); click(skin_cleanup_tile);
 check(view().skin.cleanup && view().skin.target == source.active().id && view().skin.controls[skin_run_slot].enabled,
       "Skin cleanup opens for the active skinned mesh without a donor");
 click(asset_tray_control_tile(2));
 check(doc.frame().state->controls.parameter == VrParameter::SkinInfluences, "Cleanup opens the shared influence limit");
 point(doc.frame().state->panel, (100.f + 420.f / 31.f) / 640.f, 300.f / 640.f); input.click(pointer_hand);
 point(doc.frame().state->panel, 470.f / 640.f, 609.f / 640.f); input.click(pointer_hand); input.send();
 check(view().skin.cleanup && doc.frame().state->skin_options.limits.max_influences == 2,
       "The shared influence editor returns to the cleanup panel with a cap of two");

 const auto apply = asset_tray_control_tile(skin_run_slot);
 auto &pointer = input.f.hands[1].tracked;
 aim(apply); pointer.trigger = 1; input.send();
 check(view().skin.command_press && !doc.frame().state->asset_busy, "Cleanup waits for the confirmation release");
 aim(asset_tray_control_tile(7)); pointer.trigger = 0; input.send();
 check(!view().skin.command_press && !doc.frame().state->asset_busy && doc.copy_scene().encode() == source.encode(),
       "Releasing away keeps the complete rig and its history exact");
 aim(apply); pointer.trigger = 1; input.send();
 doc.object_visibility(source.objects().back().id, false);
 pointer.trigger = 0; input.send();
 check(!view().skin.command_press && !doc.frame().state->asset_busy, "A changed scene invalidates the held confirmation");
 doc.object_visibility(source.objects().back().id, true);

 {
   HoldAuthoringWorker hold(AuthoringWork::CleanSkin);
   click(apply); hold.wait_for_worker();
   check(view().skin.busy && doc.frame().state->can_save_after_asset && doc.copy_scene().encode() == source.encode(),
         "The mounted worker exposes ordered Save while the source weights remain live");
   auto &lost = input.f.hands[0].tracked;
   lost.valid = lost.aimValid = false; lost.trigger = 1; input.send(); input.send();
   check(!doc.frame().state->workspace && doc.frame().state->asset_busy,
         "Losing the tray holder leaves the accepted cleanup running");
   mount(1);
   check(view().owner == 1 && view().skin.busy && view().skin.cleanup && view().skin.back == Page::Joints,
         "The tracked controller mounts the same cleanup job and origin");
   aim(asset_tray_cancel_tile); lost.valid = lost.aimValid = true; input.send();
   check(view().skin.busy, "The returning controller's held trigger cannot cancel the job");
   lost.trigger = 0; input.send();
   click(asset_tray_save_tile); click(asset_tray_cancel_tile);
 }
 check(doc.wait_asset() && doc.wait_mesh() && Scene::load(project).encode() == source.encode() &&
       doc.copy_scene().encode() == source.encode(), "Cancel aborts cleanup and its queued Save");
 input.send();
 {
   HoldAuthoringWorker hold(AuthoringWork::CleanSkin);
   click(apply); hold.wait_for_worker(); click(asset_tray_save_tile);
   click(close_tab);
   check(!doc.frame().state->workspace && doc.frame().state->asset_busy,
         "Closing the tray keeps the retry and its ordered Save running");
 }
 check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(), "The GPU publishes the accepted cleanup");
 doc.save_async(directory / "ordered.dsculpt").get();
 auto expected = source;
 auto rig = *expected.active().deformation;
 for (auto &row : rig.skin->vertices) row = {{0, .25f}, {1, .75f}};
 expected.set_deformation(expected.active().id, std::move(rig));
 mount(0);
 check(view().skin.cleanup && view().previous_edit == Edit::CleanSkinWeights &&
       Scene::load(project).encode() == expected.encode() && doc.copy_scene().encode() == expected.encode(),
       "Cleanup retains the locked root, rest rig, pose, shape key and paint in the exact ordered project");
 click(skin_joints_tile);
 check(view().page == Page::Joints && view().object_nodes.joints.scope == 0,
       "Returning from the remounted cleanup reveals the original joint branch");
 click(joint_skin_tile); click(skin_cleanup_tile);
 check(doc.undo() && doc.copy_scene().encode() == source.encode() &&
       doc.redo() && doc.copy_scene().encode() == expected.encode(), "Undo and Redo move between exact weight states");
 input.send();
 const auto steps = view().undo;
 click(apply);
 check(doc.wait_asset() && doc.wait_mesh() && view().undo == steps && doc.copy_scene().encode() == expected.encode(),
       "Repeating the same cleanup leaves an already compliant scene and history exact");
 auto impossible = source;
 check(rejects([&] { dome::clean_skin_weights(impossible, source.active().id, {1, 0.f}, weights.locks); }) &&
       impossible.encode() == source.encode(), "An impossible locked influence cap leaves the entire source unchanged");
 doc.finish_spatial();

 Scene batched;
 Mesh mesh;
 const auto quad = face();
 for (size_t i = 0; i < 520; ++i) {
   const auto first = uint32_t(mesh.positions.size());
   for (auto p : quad.positions) mesh.positions.push_back(p + Vec3{float(i % 26) * .2f, float(i / 26) * .2f, 0});
   mesh.normals.insert(mesh.normals.end(), quad.normals.begin(), quad.normals.end());
   for (auto uv : quad.uv)
     mesh.uv.push_back({(float(i % 26) + .1f + .8f * uv[0]) / 26.f, (float(i / 26) + .1f + .8f * uv[1]) / 20.f});
   for (auto index : quad.indices) mesh.indices.push_back(first + index);
 }
 batched.active().mesh_active = true;
 batched.active().painted = std::make_shared<PaintedMesh>(mesh, 64);
 DeformationState batched_rig(mesh);
 batched_rig.skeleton = source.active().deformation->skeleton;
 batched_rig.skin.emplace();
 batched_rig.skin->vertices.assign(mesh.positions.size(), {{4, .25f}, {0, .25f}, {2, .25f}, {1, .25f}});
 batched.set_deformation(batched.active().id, batched_rig);
 const auto count = dome::clean_skin_weights(batched, batched.active().id, {2, 0.f}, weights.locks);
 check(count == mesh.positions.size() && std::ranges::all_of(batched.active().deformation->skin->vertices,
       [](const auto &row) { return row == VertexWeights{{0, .25f}, {1, .75f}}; }),
       "Across device batches tied weights pick the smaller joint ID and keep locked weights exact");
 batched_rig.skin->vertices.assign(mesh.positions.size(), {{0, .25f}, {4, .75f}});
 batched_rig.skin->vertices.back() = {{0, .25f}, {1, .25f}, {2, .25f}, {4, .25f}};
 batched.set_deformation(batched.active().id, std::move(batched_rig));
 const auto before_failure = batched.active().deformation;
 check(rejects([&] { dome::clean_skin_weights(batched, batched.active().id, {2, 0.f}, std::array<uint8_t, 5>{1, 1, 1, 0, 0}); }) &&
       batched.active().deformation == before_failure, "A locked cap failure in a later batch publishes none of the earlier rows");
}

void uv_tray_return(const std::filesystem::path &directory, bool from_nodes = false) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "uv-tray.dsculpt";
 auto fixture = uv_tray_source();
 uint64_t reference = 0, group = 0, standby = 0;
 if (from_nodes) {
   const auto active = fixture.active().id;
   group = fixture.add_group("Study");
   fixture.object(active).group = group;
   standby = fixture.add("Clay standby", Volume{}, CanvasTransform{{-.6f, 0, 0}, {}, 1});
   reference = fixture.add("Locked UV reference", Volume{});
   auto &object = fixture.object(reference);
   object.mesh_active = true;
   object.painted = fixture.object(active).painted;
   object.transform.position.x = .33f;
   object.locked = true;
   fixture.select(active);
 }
 fixture.save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "The UV tray opens a painted native mesh");
 const auto original = doc.copy_scene();
 Controller input(doc);
 const auto aim = [&](CanvasTransform panel, float u, float v) {
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(u-.5f)*.6f,(.5f-v)*.6f,.32f}), panel.orientation, 1};
 };
 const auto point = [&](CanvasTransform panel, float u, float v) {
   aim(panel, u, v);
   input.click(1);
 };
 const auto click = [&](Tile tile) {
   const auto state = doc.frame().state;
   if (!state->workspace) throw std::runtime_error("Expected a mounted tray");
   point(state->workspace->panel, tile.x + tile.width/2, tile.y + tile.height/2);
 };
 const auto modal = [&](float x, float y) { point(doc.frame().state->panel, x/640.f, y/640.f); };
 auto &hand = input.f.hands[0];
 const auto mount = [&](size_t owner) { input.mount(owner); };
 mount(0);
 const auto origin = from_nodes ? Page::Nodes : Page::Functions;
 const auto open_uv = [&] { click(from_nodes ? graph_control(EditUvs) : slot(7)); };
 const auto focused_tray = [&] {
   const auto state = doc.frame().state;
   return state->workspace && state->workspace->page == origin &&
       (!from_nodes || (state->workspace->graph.selected == NodeKey{original.active().id, false} &&
                       state->workspace->graph.children_of == group &&
                       state->workspace->graph.transform_mode == TransformMode::Rotate));
 };
 const auto focus = [&](NodeKey key) {
   const auto snapshot = doc.frame().state;
   const auto &graph = snapshot->workspace->graph;
   const auto node = std::ranges::find(graph.nodes, key, &Node::key);
   if (node == graph.nodes.end()) throw std::runtime_error("Expected a visible node card");
   click(node_tile(graph, *node));
 };
 click(tab(size_t(origin)));
 if (from_nodes) {
   const auto check_shortcut = [&] {
     const auto snapshot = doc.frame().state;
     const auto &view = snapshot->workspace.value();
     const auto uv = graph_control(EditUvs);
     const auto anchor = node_tile(view.graph, view.graph.nodes.front());
     check(hit(view, uv.x + .006f, uv.y + uv.height / 2) == first_slot + EditUvs &&
           hit(view, uv.x + uv.width - .006f, uv.y + uv.height / 2) == first_slot + EditUvs &&
           hit(view, anchor.x + anchor.width / 2, anchor.y + anchor.height / 2) == first_slot + graph_first_node,
           "The complete UV shortcut and the graph anchor have separate controller targets");
   };
   check_shortcut();
   focus({reference, false});
   open_uv();
   check(!doc.frame().state->uv && !doc.frame().state->workspace->graph.can_activate &&
         doc.frame().state->active_object == original.active().id,
         "A focused reference cannot redirect UV editing to the active mesh");
   focus({group, true});
   click(graph_control(ShowChildren));
   focus({original.active().id, false});
   click(graph_control(RotateMode));
   doc.select_objects(std::span{&standby, 1}, ObjectSelection::Replace);
   check(focused_tray() && doc.frame().state->workspace->graph.can_activate &&
         doc.frame().state->workspace->graph.can_edit_uv && doc.frame().state->active_object == standby,
         "An inspected ghosted mesh offers Edit UVs while another object stays active");
   check_shortcut();
   const auto before_launch = doc.copy_scene().encode();
   const auto uv = graph_control(EditUvs);
   const auto panel = doc.frame().state->workspace->panel;
   aim(panel, uv.x + uv.width / 2, uv.y + uv.height / 2);
   auto &pointer = input.f.hands[1].tracked;
   pointer.trigger = 1; input.send();
   check(doc.frame().state->workspace->graph.editor_press && !doc.frame().state->uv &&
         doc.copy_scene().encode() == before_launch, "A held Edit UVs shortcut preserves the previous editing authority");
   const auto functions = tab(size_t(Page::Functions));
   aim(panel, functions.x + functions.width / 2, functions.y + functions.height / 2);
   pointer.trigger = 0; input.send();
   check(focused_tray() && doc.copy_scene().encode() == before_launch && !doc.frame().state->uv,
         "Releasing away preserves the inspected node, selection and existing project");
 }
 open_uv();
 check(doc.frame().state->controls.parameter == VrParameter::UvEdit && doc.wait_uv(),
       "Edit UVs uses the native UV worker and canvas");
 if (from_nodes)
   check(doc.frame().state->active_object == original.active().id &&
         doc.frame().state->selected_objects == std::vector<uint64_t>{standby, original.active().id} &&
         doc.copy_scene().encode() == original.encode() && !doc.frame().state->can_undo,
         "Direct Edit UVs activates the exact inspected mesh and preserves the other selection member");
 modal(366, 85);
 check(doc.wait_uv(), "The UV worker publishes the rotated draft");
 modal(160, 609); input.send();
 check(focused_tray() && doc.copy_scene().encode() == original.encode(),
       "Cancel returns to the originating tray and keeps the original painted atlas exact");
 open_uv();
 check(doc.wait_uv(), "The same tray can reopen the UV editor directly");
 modal(366, 85);
 check(doc.wait_uv(), "The rotated draft validates before the second Apply");
 modal(272, 85);
 check(doc.frame().state->uv->tool == 2, "The detached draft records the Turn tool");
 const auto uv_draft = doc.frame().state->uv->mesh;
 const auto dependent = directory / (new_recovery_id() + "-cancelled-uv-transfer.dsculpt");
 std::future<void> rejected_save;
 {
   HoldAuthoringWorker hold(AuthoringWork::UvTransfer);
   modal(470, 609);
   hold.wait_for_worker();
   const auto state = doc.frame().state;
   check(focused_tray() && state->workspace->functions_work &&
         state->can_save_after_asset && state->can_cancel_asset &&
         state->message.find(original.active().name) != std::string::npos,
         "A pending UV transfer restores the originating tray with ordered Save and Cancel work");
   const auto work = state->workspace_resume->work.lock();
   mount(1);
   hand.tracked.valid = false; input.send();
   check(focused_tray() && doc.frame().state->workspace->owner == 1 && doc.frame().state->workspace->functions_work &&
         doc.frame().state->can_save_after_asset, "Losing the original controller leaves UV progress with the new tray holder");
   click(close_tab);
   input.send();
   auto closed = doc.frame().state;
   check(!closed->workspace && closed->workspace_resume && closed->workspace_resume->uv_parked &&
         closed->workspace_resume->work.lock() == work && closed->asset_busy,
         "Close parks the exact running transfer and the tray stays closed at rest");
   hand.tracked.valid = true; input.send();
   mount(0);
   check(focused_tray() && doc.frame().state->workspace->owner == 0 &&
         doc.frame().state->workspace_resume->work.lock() == work,
         "The opposite hand remounts the exact transfer on its originating tray");
   click(slot(2));
   rejected_save = doc.save_async(dependent);
   hand.tracked.trigger = 1; hand.tracked.valid = false; input.send();
   closed = doc.frame().state;
   check(!closed->workspace && closed->workspace_resume && closed->workspace_resume->uv_parked &&
         closed->workspace_resume->work.lock() == work,
         "Losing the current holder parks the same pending transfer");
   mount(1);
   check(focused_tray() && doc.frame().state->workspace->owner == 1 && doc.frame().state->can_save_after_asset,
         "A held trigger on the lost hand leaves the remounted controls available");
   input.aim_tray(0, slot(3)); hand.tracked.valid = true; input.send();
   check(!doc.asset_status().cancelling, "A returning held trigger cannot cancel the transfer");
   hand.tracked.trigger = 0; hand.tracked.valid = false; input.send();
   click(slot(3));
   check(doc.asset_status().cancelling && !doc.frame().state->can_save_after_asset,
         "Cancelling on the remounted tray disarms Save for that transfer");
 }
 check(rejects([&] { rejected_save.get(); }) && doc.wait_asset() && !std::filesystem::exists(dependent) &&
       Scene::load(project).encode() == original.encode(), "Cancellation ends the transfer and rejects dependent saves");
 const auto cancelled = doc.frame().state;
 check(cancelled->uv && !cancelled->workspace, "Cancellation returns to the UV editor from the tray");
 check(cancelled->uv->mesh == uv_draft && cancelled->uv->tool == 2 && cancelled->workspace_resume &&
       cancelled->workspace_resume->owner == 1 && cancelled->workspace_resume->pointer == 1,
       "Cancellation restores the draft and Turn tool to the surviving controller");
 check(doc.copy_scene().encode() == original.encode(), "Cancellation preserves the accepted scene");
 input.send();
 input.f.hands[1].x = .9f; input.send();
 input.f.hands[1].x = 0; input.send();
 check(doc.wait_uv() && doc.frame().state->uv && doc.frame().state->uv->mesh->uv != uv_draft->uv,
       "The surviving controller can adjust the recovered draft with its thumbstick");
 modal(460, 85);
 check(doc.wait_uv() && doc.frame().state->uv->mesh->uv == uv_draft->uv,
       "Draft Undo restores the detached chart before the transfer retry");
 {
   HoldAuthoringWorker hold(AuthoringWork::UvTransfer);
   modal(470, 609);
   hold.wait_for_worker();
   click(slot(2));
   check(Scene::load(project).encode() == original.encode(), "Queued Save waits for the accepted UV result");
 }
 check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(),
       "The UV transfer worker accepts the rotated atlas");
 input.send();
 const auto edited = doc.copy_scene();
 const auto &a = original.active(), &b = edited.active();
 const auto &before_mesh = a.painted->mesh(), &after_mesh = b.painted->mesh();
 bool rotated = before_mesh.indices == after_mesh.indices && before_mesh.positions.size() == after_mesh.positions.size();
 for (size_t i = 0; i < before_mesh.uv.size() && rotated; ++i)
   rotated = std::abs(after_mesh.uv[i][0] - (1 - before_mesh.uv[i][1])) < 1e-6f &&
             std::abs(after_mesh.uv[i][1] - before_mesh.uv[i][0]) < 1e-6f;
 check(focused_tray() && !doc.frame().state->workspace->functions_work &&
       doc.frame().state->workspace->previous_edit == Edit::EditUvs && rotated,
       "The accepted UV worker returns to the originating tray with the rotated atlas and a named History entry");
 check(doc.frame().state->workspace->owner == 1, "The accepted transfer returns to the new tray holder");
 hand.tracked.valid = true; input.send(); mount(0);
 if (from_nodes) {
   check(original.encode().at("objects").back() == edited.encode().at("objects").back(),
         "UV transfer leaves the inspected reference and its paint exact");
 }
 const auto first = a.painted->composite(a.material), second = b.painted->composite(b.material);
 const auto blue = [](const Image &image, size_t x, size_t y) {
   const auto px = (y*64+x)*4;
   return image.rgba.at(px+2) > 160 && image.rgba.at(px+2) > 2*image.rgba.at(px);
 };
 size_t marked = 0, transferred = 0;
 for (size_t y = 0; y < 64; ++y) for (size_t x = 0; x < 64; ++x)
   if (blue(first->color, x, y)) {
     ++marked;
     transferred += blue(second->color, 63-y, x);
   }
 check(marked > 20 && transferred * 10 >= marked * 8 && a.painted->layers().size() == b.painted->layers().size(),
       "The real painted mark follows the rotated UV island");
 check(doc.undo() && doc.copy_scene().encode() == original.encode() && doc.redo() &&
       doc.copy_scene().encode() == edited.encode(), "UV transfer remains one exact document edit");
 doc.save_async(directory / "ordered.dsculpt").get();
 check(Scene::load(project).encode() == edited.encode(), "Save when ready writes the exact accepted atlas to the open project");
 open_uv();
 check(doc.wait_uv() && doc.frame().state->uv, "The UV editor can reopen on the accepted atlas");
 modal(366, 85);
 check(doc.wait_uv() && doc.frame().state->uv && doc.frame().state->uv->can_undo,
       "The reopened editor holds an unaccepted draft");
 hand.tracked.valid = false;
 input.send();
 check(!doc.frame().state->uv && !doc.frame().state->workspace && doc.copy_scene().encode() == edited.encode(),
       "Losing the tray-side controller cancels the draft without changing the saved atlas");
 if (from_nodes) {
   hand.tracked.valid = true; input.send();
   mount(0);
   click(tab(size_t(origin)));
   focus({group, true});
   click(graph_control(ShowChildren));
   focus({original.active().id, false});
   click(graph_control(RotateMode));
   check(focused_tray(), "The new UV session starts on the scoped node and rotation tool");
   open_uv();
   check(doc.wait_uv(), "The controller can reopen the accepted atlas after tracking returns");
   modal(366, 85);
   check(doc.wait_uv(), "A second rotation is ready to transfer");
   const auto accepted_uv = doc.frame().state->uv->mesh->uv;
   const auto save_target = doc.frame().state->project_path;
   {
     HoldAuthoringWorker hold(AuthoringWork::UvTransfer);
     modal(470, 609);
     hold.wait_for_worker();
     click(slot(2));
     hand.tracked.valid = false;
     input.send();
     check(!doc.frame().state->workspace && doc.frame().state->asset_busy &&
           doc.copy_scene().encode() == edited.encode(),
           "Tracking loss closes the progress tray and leaves the accepted UV transfer running");
   }
   check(doc.wait_asset() && doc.wait_mesh() && !doc.frame().state->uv && !doc.frame().state->workspace &&
         !doc.frame().state->workspace_resume && doc.frame().state->workspace_location &&
         doc.copy_scene().active().painted->mesh().uv == accepted_uv,
         "The UV coordinates publish with the tray closed and retain the Nodes return location");
   for (size_t i = 0; i < 500 && doc.frame().state->dirty; ++i)
     std::this_thread::sleep_for(std::chrono::milliseconds(2));
   check(!doc.frame().state->dirty && Scene::load(save_target).encode() == doc.copy_scene().encode(),
         "Save when ready persists the accepted UV transfer after losing tracking");
   const auto accepted_scene = doc.copy_scene().encode();
   hand.tracked.valid = true; input.send(); mount(0);
   check(focused_tray(), "Remount after completion reveals the same node, group and transform mode");
   open_uv();
   check(doc.wait_uv() && doc.frame().state->uv, "UV editing reopens after the accepted transfer finishes");
   modal(366, 85);
   check(doc.wait_uv() && doc.frame().state->uv->can_undo, "A new UV draft validates for cancellation");
   {
     HoldAuthoringWorker hold(AuthoringWork::UvTransfer);
     modal(470, 609); hold.wait_for_worker();
     click(slot(2)); click(slot(3));
     hand.tracked.valid = false; input.send();
     check(!doc.frame().state->workspace && doc.asset_status().cancelling,
           "Losing the current tray holder abandons the cancelled transfer UI");
   }
   check(doc.wait_asset() && !doc.frame().state->uv && !doc.frame().state->menu && !doc.frame().state->workspace &&
         doc.copy_scene().encode() == accepted_scene && Scene::load(save_target).encode() == accepted_scene,
         "A cancelled transfer cannot resurrect an abandoned UV draft or overwrite the open file");
 }
 doc.finish_spatial();
}

void topology_trays(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 Document doc;
 auto fixture = polygon_test::fixture();
 const auto group = fixture.add_group("Study");
 const auto mesh = fixture.active().id;
 fixture.active().group = group;
 const auto original = fixture.encode();
 doc.replace(std::move(fixture));
 const auto project = directory / "committed.dsculpt";
 doc.save_async(project).get();
 check(doc.wait_mesh(), "The polygon tray has an accepted source");
 Controller input(doc);
 const auto open = [&](size_t owner = 0) {
   auto &hand = input.f.hands[owner];
   hand.tracked.squeeze = 1; input.send();
   hand.joystick = true; input.send();
   hand.joystick = false; hand.tracked.squeeze = 0; input.send();
   const auto view = doc.frame().state->workspace;
   check(view && view->owner == owner, "Expected a topology workspace on the chosen controller");
 };
 const auto aim = [&](Tile box, size_t pointer = 1) {
   const auto state = doc.frame().state;
   if (!state->workspace) throw std::runtime_error("Expected a mounted topology tray");
   const auto &panel = state->workspace->panel;
   input.f.hands[pointer].tracked.aim = {ob::transform(panel, {(box.x + box.width/2 - .5f) * .6f,
       (.5f - box.y - box.height/2) * .6f, .32f}), panel.orientation, 1};
 };
 const auto click = [&](Tile box, size_t pointer = 1) { aim(box, pointer); input.click(pointer); };
 const auto tile_named = [&](std::string_view label) {
   const auto state = doc.frame().state;
   if (!state->workspace) throw std::runtime_error("Expected mounted topology controls");
   const auto &view = *state->workspace;
   const bool functions = view.page == Page::Functions;
   const auto &controls = functions ? view.function_controls : view.tool_controls;
   const auto count = functions ? view.function_count : view.tool_count;
   for (size_t i = 0; i < count; ++i)
     if (label == controls[i].label) return std::pair{functions ? function_slot(view, i) : tool_slot(i), controls[i]};
   throw std::runtime_error("Missing topology control " + std::string(label));
 };
 const auto command = [&](std::string_view label) { click(tile_named(label).first); };
 const auto modal = [&](float u, float v) {
   const auto panel = doc.frame().state->panel;
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(u-.5f)*.6f,(.5f-v)*.6f,.32f}), panel.orientation, 1};
   input.click(1);
 };
 const auto polygon_ready = [&] { check(doc.wait_polygon() && doc.frame().state->error.empty(), "Polygon worker consumes the tray action"); };
 const auto retopo_ready = [&] { check(doc.wait_retopology() && doc.frame().state->error.empty(), "Retopology worker consumes the tray action"); };
 const auto focus_node = [&](NodeKey key) {
   const auto state = doc.frame().state;
   const auto &graph = state->workspace->graph;
   const auto node = std::ranges::find(graph.nodes, key, &Node::key);
   if (node == graph.nodes.end()) throw std::runtime_error("Expected a visible topology card");
   click(node_tile(graph, *node));
 };
 const auto on_origin = [&] {
   const auto view = doc.frame().state->workspace;
   return view && view->page == Page::Nodes && view->graph.children_of == group &&
       view->graph.selected == NodeKey{mesh, false} && view->graph.transform_mode == TransformMode::Rotate &&
       view->graph.can_edit_polygons;
 };

 open(); click(tab(size_t(Page::Nodes)));
 focus_node({group, true}); click(graph_control(ShowChildren)); focus_node({mesh, false});
 click(graph_control(RotateMode));
 check(on_origin(), "The editable mesh in a scoped graph has a direct Polygons control");
 auto &pointer = input.f.hands[1].tracked;
 aim(graph_control(EditPolygons)); pointer.trigger = 1; input.send();
 check(on_origin() && doc.frame().state->workspace->graph.editor_press && !doc.frame().state->polygon,
       "Holding Polygons stages the source card without opening or editing the draft");
 aim(graph_control(Retopologize)); pointer.trigger = 0; input.send();
 check(on_origin() && !doc.frame().state->workspace->graph.editor_press && !doc.frame().state->polygon &&
       !doc.frame().state->retopology && doc.copy_scene().encode() == original,
       "Releasing on another shortcut cancels the draft launch and preserves the exact scene");
 aim(graph_control(EditPolygons)); pointer.trigger = 1; input.send();
 pointer.aimValid = false; input.send(); pointer.aimValid = true; input.send();
 pointer.trigger = 0; input.send();
 check(on_origin() && !doc.frame().state->workspace->graph.editor_press && !doc.frame().state->polygon,
       "Tracking loss cancels a held editor shortcut and reacquisition cannot open it");
 click(graph_control(EditPolygons)); polygon_ready();
 check(doc.frame().state->polygon && doc.frame().state->workspace &&
       doc.frame().state->workspace->page == Page::Tools && doc.copy_scene().encode() == original,
       "Polygons opens the native draft with its Tools tray still mounted and the source intact");
 const auto polygon_context = doc.frame().state->workspace->draft;
 check(polygon_context.kind == Draft::Polygon && !tile_named("Extrude faces").second.enabled,
       "The mounted polygon controls expose selection-aware edit availability");
 click(tab(2)); click(tab(4));
 check(doc.frame().state->workspace->page == Page::Tools && !doc.frame().state->selection_mode,
       "Selection and graph tabs respect the live polygon draft");
 aim(tile_named("Faces").first); input.send();
 pointer.trigger = 1; input.send(); polygon_ready();
 input.point(1,{0,0,3},false); input.send();
 check(doc.frame().state->workspace->page == Page::Tools && doc.frame().state->polygon->selection->ids.empty(),
       "A held tray press cannot pick through to the mesh and the selected mode keeps Tools mounted");
 pointer.trigger = 0; input.send();
 click(tab(1)); input.point(1,{0,0,3},false); input.click(1);
 check(doc.frame().state->polygon->selection->ids.empty(), "Only the Tools tab admits scene picks through the mounted tray");
 click(tab(0)); input.point(1,{0,0,3},false); input.click(1); polygon_ready();
 check(doc.frame().state->polygon->selection->ids.size() == 1 && doc.frame().state->workspace->draft == polygon_context,
       "A fresh off-panel press picks a real face on the mounted draft");
 const auto before_move = doc.frame().state->polygon->topology->encode();
 command("Move selection");
 const auto start_move = [&] {
   input.point(1,{0,0,3},false); input.send();
   pointer.trigger = 1; input.send(); polygon_ready();
   input.point(1,{.10f,0,3},false); input.send(); polygon_ready();
   check(doc.frame().state->workspace->page == Page::Tools && doc.frame().state->polygon->moving &&
         doc.frame().state->polygon->move_delta.x > .09f && doc.copy_scene().encode() == original,
         "A mesh drag previews the move while Tools stays mounted");
 };
 start_move();
 aim(tile_named("Extrude faces").first); input.send(); polygon_ready();
 pointer.trigger = 0; input.send();
 check(!doc.frame().state->stroking && !doc.frame().state->polygon->moving &&
       doc.frame().state->polygon->topology->encode() == before_move && doc.frame().state->workspace->draft == polygon_context,
       "Crossing the tray cancels the move without invoking the control beneath the pointer");
 start_move();
 pointer.aimValid = false; input.send(); polygon_ready();
 pointer.aimValid = true; input.send();
 check(!doc.frame().state->polygon->moving && doc.frame().state->polygon->topology->encode() == before_move,
       "Tracking loss cancels the move and reacquisition while held cannot start another");
 pointer.trigger = 0; input.send();
 start_move();
 input.f.hands[0].joystick = true; input.send(); polygon_ready();
 input.f.hands[0].joystick = false; input.send();
 check(!doc.frame().state->workspace && doc.frame().state->workspace_release && !doc.frame().state->polygon->moving &&
       doc.frame().state->polygon->topology->encode() == before_move,
       "Closing Tools cancels its preview and captures the held trigger until release");
 pointer.trigger = 0; input.send(); open();
 start_move(); pointer.trigger = 0; input.send(); polygon_ready();
 check(!doc.frame().state->polygon->moving && doc.frame().state->polygon->topology->encode() != before_move,
       "Releasing off the panel commits one move to the polygon draft");
 const auto moved = doc.frame().state->polygon->topology->encode();
 input.f.hands[1].undo = true; input.send(); polygon_ready();
 input.f.hands[1].undo = false; input.send();
 check(doc.frame().state->polygon->topology->encode() == before_move && doc.copy_scene().encode() == original &&
       doc.frame().state->workspace->page == Page::Tools, "Controller Undo steps the open polygon draft from Tools");
 input.f.hands[1].redo = true; input.send(); polygon_ready();
 input.f.hands[1].redo = false; input.send();
 check(doc.frame().state->polygon->topology->encode() == moved && doc.copy_scene().encode() == original &&
       doc.frame().state->workspace->page == Page::Tools, "Controller Redo restores the polygon draft without applying it");
 click(tab(3)); click(history_node(0)); polygon_ready();
 check(doc.frame().state->polygon->topology->encode() == before_move && doc.copy_scene().encode() == original,
       "Draft History restores the exact vertices without changing the document");
 click(tab(0));
 start_move(); pointer.trigger = 0; input.send(); polygon_ready();
 command("Move selection"); command("Extrude faces"); polygon_ready();
 const auto extruded = doc.frame().state->polygon->topology->encode();
 check(doc.frame().state->polygon->topology->faces().size() == 10 && doc.copy_scene().encode() == original,
       "Mounted extrusion changes the worker-owned draft and preserves the exact accepted project");
 click(tab(3)); click(history_node(0)); polygon_ready();
 check(doc.frame().state->polygon->topology->faces().size() == 6, "Polygon tray History undoes the draft extrusion");
 click(history_node(2)); polygon_ready();
 check(doc.frame().state->polygon->topology->encode() == extruded, "Polygon tray History redoes the exact draft topology");
 const auto polygon_timeline = doc.frame().state->workspace->history;
 check(polygon_timeline.count == 3 && polygon_timeline.cards[0].draft_edit == "Initial draft" &&
       polygon_timeline.cards[1].draft_edit == "Move selection" && polygon_timeline.cards[2].draft_edit == "Extrude faces",
       "Polygon History names each retained checkpoint in draft order");
 aim(history_card_tile(0)); pointer.trigger = 1; input.send();
 check(doc.frame().state->workspace->history.press && doc.frame().state->polygon->topology->encode() == extruded,
       "Pressing a polygon history card stages its jump");
 aim(history_card_tile(1)); pointer.trigger = 0; input.send();
 check(!doc.frame().state->workspace->history.press && doc.frame().state->polygon->topology->encode() == extruded,
       "Releasing on another card cancels the polygon history jump");
 click(history_card_tile(0)); polygon_ready();
 check(doc.frame().state->polygon->topology->encode() == before_move && doc.copy_scene().encode() == original,
       "One polygon card jumps back over two draft edits and keeps the accepted scene exact");
 click(history_card_tile(2)); polygon_ready();
 check(doc.frame().state->polygon->topology->encode() == extruded,
       "Jumping forward restores the exact polygon draft endpoint");
 click(tab(1)); command("Save project"); doc.save_async(project).get();
 check(Scene::load(project).encode() == original && doc.frame().state->polygon->topology->encode() == extruded,
       "Save from the polygon tray writes the accepted scene and keeps the open draft");
 command("Operation distance");
 check(!doc.frame().state->workspace && doc.frame().state->controls.parameter == VrParameter::PolygonDistance,
       "The tray hands off to the shared polygon distance control");
 modal(170.f / 640, 609.f / 640); input.send();
 check(doc.frame().state->workspace && doc.frame().state->workspace->page == Page::Functions &&
       doc.frame().state->workspace->draft == polygon_context && doc.frame().state->polygon->topology->encode() == extruded,
       "Cancelling the polygon distance control returns to the same draft and Functions tray");
 const auto original_time = std::filesystem::last_write_time(project);
 const auto rejected_copy = directory / "cancelled-polygon.dsculpt";
 std::future<void> rejected_save;
 {
   HoldAuthoringWorker hold(AuthoringWork::PolygonApply);
   command("Apply polygons"); hold.wait_for_worker();
   const auto state = doc.frame().state;
   check(state->workspace && state->workspace->page == Page::Functions && state->workspace->functions_work &&
         state->workspace->draft == polygon_context && state->can_save_after_asset,
         "Polygon Apply keeps the mounted Functions tray open with ordered Save");
   click(slot(2));
   rejected_save = doc.save_async(rejected_copy);
   auto &lost_holder = input.f.hands[0].tracked;
   lost_holder.valid = lost_holder.aimValid = false; lost_holder.trigger = 1; input.send(); input.send();
   check(!doc.frame().state->workspace && doc.frame().state->can_save_after_asset,
         "Losing the Functions holder leaves the accepted polygons and their queued Save running");
   open(1);
   const auto reopened = doc.frame().state->workspace;
   check(reopened && reopened->owner == 1 && reopened->page == Page::Functions &&
         reopened->functions_work && reopened->draft == polygon_context,
         "The other hand reopens Functions on the same publishing polygon draft");
   lost_holder.valid = lost_holder.aimValid = true;
   aim(slot(3), 0); input.send();
   check(doc.frame().state->can_save_after_asset,
         "A trigger held through tracking loss cannot activate Cancel on the remounted polygon tray");
   lost_holder.trigger = 0; input.send();
   click(slot(3), 0);
   check(!doc.frame().state->can_save_after_asset, "Cancelling polygon Apply disarms its Save control");
 }
 check(doc.wait_polygon() && rejects([&] { rejected_save.get(); }) && !std::filesystem::exists(rejected_copy) &&
       std::filesystem::last_write_time(project) == original_time && Scene::load(project).encode() == original,
       "An ordered Save behind cancelled polygons leaves the existing project file untouched");
 check(doc.frame().state->workspace && !doc.frame().state->workspace->functions_work &&
       doc.frame().state->polygon->topology->encode() == extruded && doc.copy_scene().encode() == original,
       "Cancel work restores the mounted polygon draft exactly for retry");
 open();
 {
   HoldAuthoringWorker hold(AuthoringWork::PolygonApply);
   command("Apply polygons"); hold.wait_for_worker();
   click(slot(2));
   check(Scene::load(project).encode() == original, "Queued polygon Save waits for the accepted topology");
 }
 polygon_ready();
 const auto applied = doc.copy_scene().encode();
 const auto finished_polygon = doc.frame().state;
 check(!finished_polygon->polygon && applied != original && doc.copy_scene().active().polygon->topology.faces().size() == 10 &&
       finished_polygon->workspace && finished_polygon->workspace->draft == DraftContext{} &&
       finished_polygon->workspace->previous_edit == Edit::PolygonApply && on_origin(),
       "Apply publishes one named edit and restores the same mesh card, group and transform mode in Nodes");
 doc.save_async(directory / "polygon-save-barrier.dsculpt").get();
 check(Scene::load(project).encode() == applied, "Mounted Save writes the exact accepted polygon archive");
 input.send(); click(graph_control(EditPolygons));
 check(doc.frame().state->controls.parameter == VrParameter::PolygonConversion &&
       doc.frame().state->controls.value[0] == 0 && doc.frame().state->controls.maximum == 2,
       "Reopening a retained source through the tray gives the existing Cancel-default conversion choice");
 input.f.hands[1].joystick = true; input.send();
 input.f.hands[1].joystick = false; input.send();
 input.send();
 check(!doc.frame().state->polygon && doc.frame().state->controls.parameter == VrParameter::None && on_origin() &&
       doc.copy_scene().encode() == applied, "The safe default returns to the originating mesh card without changing the source");
 click(graph_control(EditPolygons));
 modal(320.f / 640, 300.f / 640);
 const auto choice = doc.frame().state->controls;
 check(choice.parameter == VrParameter::PolygonConversion && std::lround(choice.value[0]) == 1,
       "A pointer press selects Edit current polygons on its retained-source control");
 modal(470.f / 640, 609.f / 640); polygon_ready();
 check(doc.frame().state->polygon && doc.frame().state->workspace && doc.frame().state->workspace->page == Page::Tools,
       "Committing the choice mounts the originating mesh's polygon Tools");
 click(tab(1)); command("Discard draft"); input.send();
 check(!doc.frame().state->polygon && on_origin() && doc.copy_scene().encode() == applied,
       "Discard returns to the same scoped card and preserves the accepted topology");
 click(graph_control(EditPolygons)); modal(520.f / 640, 300.f / 640);
 check(doc.frame().state->controls.value[0] > 1.5f, "The retained-source Restore choice is staged before confirmation");
 input.f.hands[0].tracked.valid = false; input.send();
 check(doc.frame().state->controls.parameter == VrParameter::None && !doc.frame().state->workspace &&
       !doc.frame().state->polygon && doc.copy_scene().encode() == applied,
       "Losing the tray-side controller cancels the staged Restore choice");
 input.f.hands[0].tracked.valid = true; input.send();
 doc.cancel_spatial_menu();
 check(doc.undo() && doc.copy_scene().encode() == original, "One document Undo restores the original paint and hidden sculpt source");
 open(); click(tab(1)); command("Edit polygons"); polygon_ready();
 open(); click(tab(1)); command("Discard draft");
 check(!doc.frame().state->polygon && doc.frame().state->workspace &&
       doc.frame().state->workspace->draft == DraftContext{} && doc.copy_scene().encode() == original,
       "Discard keeps Functions mounted on the exact accepted scene");
 input.send(); click(close_tab); input.send();
 open(); click(tab(1)); command("Edit polygons"); polygon_ready();
 open(); click(tab(3)); doc.end_polygon(false);
 check(!doc.frame().state->workspace && doc.frame().state->workspace_release,
       "Retiring the polygon draft closes its history tray before document history can take over");
 input.f.hands[1].redo = true; input.send();
 check(doc.copy_scene().encode() == original, "A held history input from a retired draft cannot redo a document edit");
 input.f.hands[1].redo = false; input.send();

 auto guide_scene = retopo_tool_source();
 const auto guide_group = guide_scene.add_group("Guide parts");
 for (size_t i = 1; i < graph_page_size; ++i) guide_scene.add_group("Other group " + std::to_string(i));
 const auto guide = guide_scene.active().id;
 guide_scene.active().group = guide_group;
 const auto reference = guide_scene.encode();
 doc.replace(guide_scene.snapshot()); check(doc.wait_mesh(), "The retopology tray has a current surface");
 const auto retopo_project = directory / "retopology.dsculpt";
 doc.save_async(retopo_project).get();
 const auto focus_guide = [&] {
   click(graph_control(ShowParent)); click(graph_control(ShowChildren)); focus_node({guide, false});
   click(graph_control(RotateMode));
 };
 const auto at_guide = [&] {
   const auto state = doc.frame().state;
   return state->workspace && state->workspace->page == Page::Nodes && state->workspace->draft == DraftContext{} &&
       state->workspace->graph.children_of == guide_group && state->workspace->graph.selected == NodeKey{guide, false} &&
       state->workspace->graph.page == 0 && state->workspace->graph.transform_mode == TransformMode::Rotate &&
       state->workspace->graph.can_retopologize;
 };
 input.send(); input.send(); open(); click(tab(size_t(Page::Nodes))); focus_guide();
 check(at_guide(), "Nodes offers Retopology directly from the active guide in its scoped group");
 click(graph_control(Retopologize)); retopo_ready();
 const auto retopo_context = doc.frame().state->workspace->draft;
 check(doc.frame().state->retopology && doc.frame().state->workspace->page == Page::Tools &&
       retopo_context == DraftContext{Draft::Retopology, doc.frame().state->retopology->session},
       "Starting retopology from Nodes mounts Tools on the admitted worker session");
 check(tile_named("Place points").second.active &&
       !tile_named("Extrude edge").second.enabled, "The retopology tray tracks mode and selected edge requirements");
 command("Move points"); retopo_ready();
 check(doc.frame().state->retopology->moving && doc.frame().state->workspace->draft == retopo_context,
       "Move points selects the native mode with Tools still mounted");
 const Vec3 first{-.053f,-.058f,0}, second{.054f,-.055f,0}, third{0,.061f,0};
 const auto touch = [&](Vec3 p) { input.point(1, p, true); };
 const auto tap = [&](Vec3 p) { touch(p); input.click(1); retopo_ready(); };
 aim(tile_named("Place points").first); input.send();
 pointer.trigger = 1; input.send(); retopo_ready();
 touch(first); input.send();
 check(doc.frame().state->retopology->topology->vertices().empty(),
       "A retopology mode press stays captured when the held trigger reaches the guide");
 pointer.trigger = 0; input.send();
 for (auto position : {first, second, third}) { touch(position); input.click(1); }
 retopo_ready();
 const auto points = doc.frame().state->retopology;
 check(points->selected.size() == 3 && points->topology->vertices().size() == 3 &&
       doc.frame().state->workspace->draft == retopo_context && doc.copy_scene().encode() == reference,
       "Three fresh off-panel presses place and select projected guide points with the tray mounted");
 const auto before_retopo_move = points->topology->encode();
 command("Move points"); retopo_ready();
 const auto preview_retopo_move = [&] {
   touch(first); input.send();
   pointer.trigger = 1; input.send(); retopo_ready();
   touch({-.027f,-.039f,0}); input.send(); retopo_ready();
   check(doc.frame().state->retopology->topology->encode() != before_retopo_move && doc.frame().state->stroking &&
         doc.frame().state->workspace->draft == retopo_context, "A held tip move previews on the guide with the tray mounted");
 };
 preview_retopo_move();
 aim(tile_named("Place points").first); input.send(); retopo_ready();
 pointer.trigger = 0; input.send();
 check(doc.frame().state->retopology->moving && doc.frame().state->retopology->topology->encode() == before_retopo_move &&
       doc.frame().state->retopology->selected == points->selected,
       "Crossing the tray cancels a preview and restores the exact vertices and selection");
 preview_retopo_move();
 pointer.aimValid = false; input.send(); retopo_ready();
 pointer.aimValid = true; input.send();
 check(!doc.frame().state->stroking && doc.frame().state->retopology->topology->encode() == before_retopo_move,
       "Losing the tip aim cancels the gesture and a held trigger on reacquisition cannot start another");
 pointer.trigger = 0; input.send();
 preview_retopo_move();
 input.f.hands[0].joystick = true; input.send(); retopo_ready();
 input.f.hands[0].joystick = false; input.send();
 check(!doc.frame().state->workspace && doc.frame().state->workspace_release &&
       doc.frame().state->retopology->topology->encode() == before_retopo_move,
       "Closing Tools cancels the retopology move and captures the held trigger");
 pointer.trigger = 0; input.send(); open();
 preview_retopo_move();
 pointer.trigger = 0; input.send(); retopo_ready();
 click(tab(3)); click(history_node(0)); retopo_ready();
 check(doc.frame().state->retopology->topology->encode() == before_retopo_move &&
       doc.frame().state->retopology->selected == points->selected, "One draft Undo restores the vertices and selection after a committed move");
 click(tab(0)); command("Place points"); retopo_ready();
 command("Make face"); retopo_ready();
 const auto patch = doc.frame().state->retopology->topology->encode();
 check(doc.frame().state->retopology->topology->faces().size() == 1 && doc.copy_scene().encode() == reference,
       "The mounted Face action builds a draft patch and leaves the source exact");
 click(tab(3)); click(history_node(0)); retopo_ready();
 check(doc.frame().state->retopology->topology->faces().empty(), "Retopology tray History undoes its own face");
 click(history_node(2)); retopo_ready();
 check(doc.frame().state->retopology->topology->encode() == patch, "Retopology tray History redoes the exact patch");
 const auto retopo_timeline = doc.frame().state->workspace->history;
 check(retopo_timeline.count == 5 && retopo_timeline.cards[0].draft_edit == "Initial draft" &&
       retopo_timeline.cards[2].draft_edit == "Place point" && retopo_timeline.cards[4].draft_edit == "Make face",
       "Retopology History names placed points and the completed face");
 aim(history_card_tile(0)); pointer.trigger = 1; input.send();
 doc.edit_retopology(RetopoAction::Undo); retopo_ready();
 pointer.trigger = 0; input.send();
 check(doc.frame().state->retopology->topology->encode() == before_retopo_move,
       "A changed worker checkpoint invalidates a held retopology history card");
 click(history_card_tile(0)); retopo_ready();
 check(doc.frame().state->retopology->topology->vertices().empty() && doc.copy_scene().encode() == reference,
       "One retopology card rewinds all placed points without changing the guide");
 click(history_card_tile(4)); retopo_ready();
 check(doc.frame().state->retopology->topology->encode() == patch,
       "Jumping forward restores the exact completed patch");
 click(tab(0)); tap({-.061f,.063f,0}); tap({.061f,.063f,0});
 const auto expanded = doc.frame().state->retopology->topology->encode();
 click(tab(3));
 check(doc.frame().state->workspace->history.pages == 2 && doc.frame().state->workspace->history.page == 1,
       "A longer draft opens History on the page containing the current state");
 click(history_page_tile(false)); click(close_tab); input.send(); open(1);
 check(doc.frame().state->workspace->history.page == 0,
       "Remounting on the other controller preserves the older draft page");
 click(history_card_tile(0), 0); retopo_ready();
 check(doc.frame().state->retopology->topology->vertices().empty() && doc.frame().state->workspace->history.page == 0,
       "A cross-page jump follows the restored draft checkpoint");
 click(history_page_tile(true), 0); click(history_card_tile(0), 0); retopo_ready();
 check(doc.frame().state->retopology->topology->encode() == expanded && doc.frame().state->workspace->history.page == 1,
       "A forward jump restores the exact six-edit draft and follows its page");
 open(); click(history_page_tile(false)); click(history_card_tile(4)); retopo_ready();
 check(doc.frame().state->retopology->topology->encode() == patch,
       "Reviewing and jumping to the face card restores the exact patch for Apply");
 click(tab(0)); tap(first); tap(second);
 check(tile_named("Extrude edge").second.enabled, "A picked boundary edge exposes the mounted Extrude tool");
 command("Extrude edge"); retopo_ready();
 touch((first + second) * .5f); input.send();
 pointer.trigger = 1; input.send(); retopo_ready();
 touch({0,-.074f,0}); input.send(); retopo_ready();
 check(doc.frame().state->retopology->topology->faces().size() == 2 &&
       doc.frame().state->workspace->draft == retopo_context, "Dragging a selected boundary edge previews a projected strip on the mounted tray");
 pointer.trigger = 0; input.send(); retopo_ready();
 click(tab(3)); click(history_node(0)); retopo_ready();
 check(doc.frame().state->retopology->topology->encode() == patch, "One draft Undo removes the entire mounted extrusion");
 click(tab(1));
 {
   HoldAuthoringWorker hold(AuthoringWork::Retopology);
   command("Apply patch"); hold.wait_for_worker();
   click(slot(3));
   check(!doc.frame().state->can_save_after_asset, "Cancelling from Functions disarms the pending patch Save");
 }
 check(doc.wait_asset() && doc.frame().state->workspace && doc.frame().state->retopology &&
       doc.frame().state->retopology->topology->encode() == patch && doc.copy_scene().encode() == reference,
       "Cancellation keeps the exact draft mounted and preserves the accepted scene");
 {
   HoldAuthoringWorker hold(AuthoringWork::Retopology);
   command("Apply patch"); hold.wait_for_worker();
   const auto state = doc.frame().state;
   check(state->workspace && state->workspace->page == Page::Functions && state->workspace->functions_work &&
         state->workspace->draft.kind == Draft::Retopology && state->can_save_after_asset,
         "Apply keeps Functions mounted with Save while the retopology worker prepares the patch");
   auto &lost_holder = input.f.hands[0].tracked;
   lost_holder.valid = lost_holder.aimValid = false; lost_holder.trigger = 1; input.send(); input.send();
   check(!doc.frame().state->workspace && doc.frame().state->can_save_after_asset,
         "Losing the holder parks the patch tray while Apply keeps running");
   open(1);
   const auto reopened = doc.frame().state->workspace;
   check(reopened && reopened->owner == 1 && reopened->page == Page::Functions &&
         reopened->functions_work && reopened->draft == retopo_context,
         "The other hand can recover Functions during patch publication");
   lost_holder.valid = lost_holder.aimValid = true; lost_holder.trigger = 0; input.send();
   click(slot(2), 0);
   check(Scene::load(retopo_project).encode() == reference, "Queued retopology Save preserves the file until acceptance");
 }
 check(doc.wait_asset() && !doc.frame().state->retopology && doc.frame().state->error.empty(),
       "Retopology tray Apply completes the real publication worker");
 const auto accepted = doc.copy_scene();
 check(accepted.objects().size() == 2 && accepted.active().retopology->topology.encode() == patch &&
       accepted.object(guide).group == guide_group && !accepted.object(guide).visible &&
       accepted.object(guide).painted->encode() == guide_scene.active().painted->encode(),
       "The applied patch retains the editable topology and exact original source");
 doc.save_async(directory / "retopology-barrier.dsculpt").get();
 const auto finished = doc.frame().state;
 check(Scene::load(retopo_project).encode() == accepted.encode() && finished->workspace &&
       finished->workspace->owner == 1 &&
       finished->workspace->draft.kind == Draft::None && !finished->workspace->functions_work &&
       finished->workspace->previous_edit == Edit::Retopology && finished->workspace->page == Page::Nodes &&
       finished->workspace->graph.selected == NodeKey{accepted.active().id, false} &&
       finished->workspace->graph.page == 1 && !finished->workspace->graph.children_of &&
       finished->workspace->graph.transform_mode == TransformMode::Rotate && finished->workspace->graph.can_retopologize,
       "Ordered Save writes the exact patch and Nodes focuses the new root card on its actual page");
 click(tab(size_t(Page::History))); click(history_node(0));
 check(doc.copy_scene().encode() == reference, "One document Undo restores the original grouped guide exactly");
 click(history_node(2));
 check(doc.copy_scene().encode() == accepted.encode(), "Document Redo restores the exact derived patch");
 click(history_node(0)); click(tab(size_t(Page::Nodes))); focus_guide();
 click(graph_control(Retopologize)); retopo_ready();
 click(close_tab); doc.end_retopology(false); open();
 check(at_guide() && doc.copy_scene().encode() == reference,
       "Discarding a suspended draft returns to the exact guide card when the tray is reopened");
 click(graph_control(Retopologize)); retopo_ready();
 click(tab(1)); command("Discard draft");
 check(at_guide() && doc.copy_scene().encode() == reference, "Discard restores the same guide card, group and transform mode");
 click(tab(1)); command("Retopology"); retopo_ready();
 click(tab(1)); command("Discard draft");
 check(!doc.frame().state->retopology && doc.frame().state->workspace && doc.frame().state->workspace->page == Page::Functions &&
       doc.frame().state->workspace->draft == DraftContext{} && doc.copy_scene().encode() == reference,
       "Discard keeps Functions mounted with the exact accepted source");

 const auto uv_ready = [&] {
   check(doc.wait_uv() && doc.frame().state->uv && doc.frame().state->uv->valid,
         "The native UV draft is valid after its worker completes");
 };
 command("Edit UVs"); uv_ready();
 check(doc.frame().state->controls.parameter == VrParameter::UvEdit && !doc.frame().state->workspace &&
       !doc.frame().state->uv->can_undo && doc.copy_scene().encode() == reference,
       "The Functions shortcut opens the selected mesh in the native UV editor without modifying it");
 modal(366.f / 640, 85.f / 640); uv_ready();
 check(doc.frame().state->uv->can_undo && doc.copy_scene().encode() == reference,
       "A separate panel press can edit the UV draft without changing the saved mesh");
 modal(460.f / 640, 85.f / 640); uv_ready();
 check(!doc.frame().state->uv->can_undo && doc.frame().state->uv->can_redo,
       "UV history after a tray launch stays within its own draft");
 modal(554.f / 640, 85.f / 640); uv_ready();
 check(doc.frame().state->uv->can_undo && doc.copy_scene().encode() == reference,
       "UV Redo restores the draft while the accepted source stays exact");
 modal(170.f / 640, 609.f / 640); input.send();
 check(!doc.frame().state->uv && doc.frame().state->workspace &&
       doc.frame().state->workspace->page == Page::Functions && doc.copy_scene().encode() == reference,
       "The native UV Cancel discards the edited draft and returns to Functions");
 command("Edit UVs"); uv_ready();
 modal(366.f / 640, 85.f / 640); uv_ready();
 modal(470.f / 640, 609.f / 640);
 doc.save_async(project).get();
 check(doc.wait_asset() && !doc.frame().state->uv && doc.copy_scene().encode() != reference,
       "Apply after tray entry commits the UVs through the existing worker");
 check(Scene::load(project).encode() == doc.copy_scene().encode(), "Ordered Save includes the accepted UV change");
 check(doc.undo() && doc.copy_scene().encode() == reference, "Document Undo restores the exact pre-UV scene");
 doc.cancel_spatial_menu();
 auto locked = doc.copy_scene();
 locked.active().locked = true;
 doc.replace(std::move(locked));
 input.send(); input.send();
 open(); click(tab(1));
 check(!tile_named("Edit UVs").second.enabled, "A locked mesh disables the UV shortcut");
 command("Edit UVs");
 check(!doc.frame().state->uv && doc.frame().state->workspace, "Pressing the disabled UV shortcut leaves the tray open");
 click(tab(size_t(Page::Nodes)));
 check(!doc.frame().state->workspace->graph.can_retopologize, "Nodes withholds Retopo for a locked guide");
 auto without_guide = accepted.snapshot();
 without_guide.erase(guide);
 doc.replace(std::move(without_guide)); check(doc.wait_mesh(), "The orphaned patch remains available for inspection");
 input.send(); input.send(); open(); click(tab(size_t(Page::Nodes)));
 check(doc.frame().state->workspace->graph.selected == NodeKey{accepted.active().id, false} &&
       !doc.frame().state->workspace->graph.can_retopologize,
       "An orphaned patch still appears in Nodes with Retopo unavailable");
 auto study = retopo_tool_source();
 const auto panel_object = study.active().id;
 study.active().name = "Inspected panel";
 const auto other = study.add("Standby", Volume{});
 study.select(panel_object);
 const auto activated = study.encode();
 study.select(other);
 doc.replace(study.snapshot()); check(doc.wait_mesh(), "The inspected-source fixture has a surface");
 input.send(); input.send(); open(); click(tab(size_t(Page::Nodes))); focus_node({panel_object, false});
 const auto inspected = [&] {
   const auto state = doc.frame().state;
   return state->workspace && state->workspace->page == Page::Nodes &&
       state->workspace->graph.selected == NodeKey{panel_object, false};
 };
 const auto graph = doc.frame().state->workspace->graph;
 const auto center = [](Tile tile) { return std::pair{tile.x + tile.width / 2, tile.y + tile.height / 2}; };
 const auto [make_u, make_v] = center(graph_control(MakeActive));
 const auto [cut_u, cut_v] = center(node_cut_button(graph));
 check(inspected() && doc.frame().state->active_object == other && graph.can_activate &&
       graph.can_remesh && graph.can_cut && graph.can_edit_polygons && graph.can_retopologize &&
       hit(*doc.frame().state->workspace, make_u, make_v) == first_slot + MakeActive &&
       hit(*doc.frame().state->workspace, cut_u, cut_v) == cut_entry_hit,
       "An inactive mesh exposes its editors with separate Make active and Plane cut targets");
 const auto select_standby = [&] { doc.select_object(other); input.send(); };
 click(node_remesh_tile);
 check(doc.frame().state->workspace->page == Page::Remesh && doc.frame().state->workspace->remesh.object == "Inspected panel" &&
       doc.frame().state->workspace->remesh.available && doc.copy_scene().encode() == activated,
       "Direct Remesh opens the inspected mesh settings without applying geometry");
 click(remesh_back_tile); select_standby();
 click(node_cut_button(doc.frame().state->workspace->graph));
 check(doc.wait_cut() && doc.frame().state->cut && doc.frame().state->cut->ready && doc.copy_scene().encode() == activated,
       "Direct Plane cut prepares the inspected mesh without cutting it");
 doc.end_cut(false); input.send();
 check(inspected() && !doc.frame().state->cut, "Discarding the direct cut returns to its inspected node");
 select_standby();
 click(graph_control(EditPolygons)); polygon_ready();
 check(doc.frame().state->polygon && doc.frame().state->polygon_object == panel_object &&
       doc.copy_scene().encode() == activated, "Direct Polygons opens the exact inspected mesh draft");
 click(tab(1)); command("Discard draft"); input.send(); select_standby();
 click(graph_control(Retopologize)); retopo_ready();
 check(doc.frame().state->retopology && doc.frame().state->retopology->source && doc.copy_scene().encode() == activated,
       "Direct Retopo projects on the inspected guide and preserves its authored surface");
 click(tab(1)); command("Discard draft"); input.send();
 check(inspected() && !doc.frame().state->retopology && !doc.frame().state->can_undo && doc.copy_scene().encode() == activated,
       "Discarding the inspected drafts leaves geometry and document History exact");
 doc.finish_spatial();
}

Scene node_scene() {
 auto scene = fixture();
 auto &parent = scene.group(scene.groups()[0].id);
 parent.transform = {{.13f, -.04f, .08f}, {0, 0, .25881905f, .96592583f}, 1.1f};
 scene.group(scene.groups()[1].id).transform.position = {.17f, .02f, .06f};
 scene.object(scene.objects()[3].id).visible = true;
 return scene;
}

Scene node_navigation_scene() {
 auto scene = node_scene();
 for (size_t i = scene.groups().size(); i < 6; ++i)
   scene.add_group("Group " + std::to_string(i + 1));
 const auto parent = scene.add_group("Body parts", {{.18f, .06f, .02f}, {}, 1.2f});
 scene.add_group("Reference groups");
 const auto nested = scene.add_group("Small details", {}, parent);
 for (size_t i = scene.groups().size(); i < 12; ++i)
   scene.add_group("Group " + std::to_string(i + 1));
 scene.add_group("Delivery group", {{-.19f, -.02f, .08f}, {}, .8f});
 scene.add_group("Other parts", {{1, 0, 0}, {}, .001f});
 scene.active().group = parent;
 for (size_t i = 4; i < 12; ++i) scene.object(scene.objects()[i].id).group = parent;
 scene.object(scene.objects()[12].id).group = nested;
 return scene;
}

Scene node_values_scene() {
 auto scene = node_scene();
 scene.active().affine_edit = std::make_shared<const NativeAffineEdit>(
     AffineTransform(std::array<double, 16>{-1, .2, 0, 0, .35, 1, 0, 0, 0, 0, 1, 0, .05, -.04, 0, 1}));
 return scene;
}

void node_values(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 Document doc;
 auto original = node_values_scene();
 original.group(original.groups()[1].id).transform.scale = 1.2f;
 const auto id = original.active().id, hair = original.objects()[1].id, locked = original.objects()[2].id;
 doc.replace(original.snapshot());
 check(doc.wait_mesh(), "A reflected affine node with paint is ready");
 Controller input(doc);
 const auto graph = [&] { return doc.frame().state->workspace->graph; };
 const auto aim = [&](Tile box) {
   const auto panel = doc.frame().state->workspace->panel;
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(box.x + box.width/2 - .5f) * .6f,
       (.5f - box.y - box.height/2) * .6f, .35f}), panel.orientation, 1};
 };
 const auto click = [&](Tile box) { aim(box); input.click(1); };
 const auto control = [&](int id) { click(graph_control(id)); };
 const auto key = [&](std::string_view label) {
   const auto found = std::ranges::find(transform_value_keys, label);
   if (found == transform_value_keys.end()) throw std::runtime_error("Missing transform keypad button");
   click(transform_value_key_tile(size_t(found - transform_value_keys.begin())));
 };
 const auto set = [&](size_t axis, std::string_view number) {
   click(transform_value_axis_tile(axis, graph().values->mode == TransformMode::Scale));
   key("Clear");
   for (const auto digit : number) key(digit == '-' ? std::string_view("±") : std::string_view(&digit, 1));
 };
 const auto select = [&](NodeKey id) {
   const auto g = graph();
   const auto card = std::ranges::find(g.nodes, id, &Node::key);
   if (card == g.nodes.end()) throw std::runtime_error("Missing transform target");
   click(node_tile(g, *card));
 };
 const auto matrix_close = [](const AffineTransform &a, const AffineTransform &b) {
   for (size_t i = 0; i < 16; ++i) if (std::abs(a.matrix()[i] - b.matrix()[i]) > 2e-6) return false;
   return true;
 };
 const auto displayed = [&](uint64_t id) {
   const auto state = doc.frame().state;
   const auto object = std::ranges::find(state->objects, id, &ObjectInfo::id);
   if (object == state->objects.end()) throw std::runtime_error("Missing placement in the draw snapshot");
   return object->affine_world ? *object->affine_world : affine_similarity(object->world_transform);
 };
 auto &driver = input.f.hands[0];
 auto &pointer = input.f.hands[1].tracked;
 const auto trigger = [&](float value) { pointer.trigger = value; input.send(); };
 driver.tracked.squeeze = 1; input.send();
 driver.joystick = true; input.send();
 driver.joystick = false; driver.tracked.squeeze = 0; input.send();
 click(tab(size_t(Page::Nodes)));
 control(SetTransformValues);
 check(graph().values && graph().values->values[0] == "-0.16", "Move starts with the actual local position");
 click(transform_value_apply_tile);
 check(!graph().values && !doc.frame().state->can_undo, "Applying unchanged values adds no history");
 control(SetTransformValues); set(0, "");
 click(transform_value_apply_tile);
 check(graph().values && !graph().values->error.empty() && doc.copy_scene().encode() == original.encode(),
       "A blank decimal stays editable without touching the scene");
 set(0, "-.1374"); set(1, ".023");
 auto expected = original;
 expected.active().transform.position.x = -.1374f;
 expected.active().transform.position.y = .023f;
 const auto accepted_frame = doc.frame();
 aim(transform_value_apply_tile); trigger(1);
 check(graph().values->apply_pointer && graph().values->preview &&
       matrix_close(displayed(id), expected.world_matrix(id)) &&
       matrix_close(displayed(locked), original.world_matrix(locked)) &&
       doc.frame().surface == accepted_frame.surface && doc.frame().state->revision == accepted_frame.state->revision &&
       doc.copy_scene().encode() == original.encode(),
       "Holding Apply previews the exact affine placement without rebuilding geometry or editing the document");
 std::filesystem::create_directories(directory);
 const auto preview_path = directory / "node-values-while-held.dsculpt";
 doc.save_async(preview_path).get();
 check(Scene::load(preview_path).encode() == original.encode() && graph().values->apply_pointer &&
       matrix_close(displayed(id), expected.world_matrix(id)) && !doc.frame().state->can_undo,
       "Save during the preview writes the accepted scene and the held viewport preview remains visible");
 aim(transform_value_cancel_tile); trigger(0);
 check(graph().values && !graph().values->apply_pointer && !graph().values->preview &&
       matrix_close(displayed(id), original.world_matrix(id)) && !doc.frame().state->can_undo,
       "An off-target release restores the original placement and keeps the entered values");
 aim(transform_value_apply_tile); trigger(1);
 driver.tracked.valid = driver.tracked.aimValid = false;
 driver.tracked.trigger = 1; input.send();
 check(!doc.frame().state->workspace && matrix_close(displayed(id), original.world_matrix(id)) &&
       doc.copy_scene().encode() == original.encode(), "Grip loss rolls back the held preview before the tray disappears");
 trigger(0);
 input.mount(1);
 check(doc.frame().state->workspace->owner == 1 && graph().values && graph().values->node == NodeKey{id, false} &&
       graph().values->values[0] == "-.1374" && graph().values->values[1] == ".023" &&
       graph().values->component == 1 && !graph().values->apply_pointer && !graph().values->preview,
       "The other hand reopens Set values on the same node, numbers and axis");
 input.aim_tray(0, transform_value_apply_tile);
 driver.tracked.valid = driver.tracked.aimValid = true; input.send();
 driver.tracked.trigger = 0; input.send();
 check(graph().values && !graph().values->apply_pointer && doc.copy_scene().encode() == original.encode(),
       "A stale trigger from the recovered hand cannot confirm the remounted values");
 input.aim_tray(0, close_tab); input.click(0);
 check(!doc.frame().state->workspace, "Close parks the staged values without an edit");
 input.mount(0);
 check(graph().values && graph().values->values[0] == "-.1374" && graph().values->component == 1 &&
       !doc.frame().state->can_undo, "Reopening after Close retains the staged values and prior History");
 click(transform_value_apply_tile);
 const auto moved = doc.copy_scene();
 check(!graph().values && moved.active().transform.position.x == -.1374f && moved.active().transform.position.y == .023f &&
       moved.active().affine_edit->matrix().matrix() == original.active().affine_edit->matrix().matrix() &&
       moved.active().painted->encode() == original.active().painted->encode() &&
       doc.frame().state->workspace->previous_edit == Edit::Move,
       "Exact local translation publishes once with the mirrored shear and paint preserved");
 check(doc.undo() && doc.copy_scene().encode() == original.encode() &&
       doc.redo() && doc.copy_scene().encode() == moved.encode(), "Undo and Redo restore the exact numeric move");

 control(ScaleMode); control(SetTransformValues); set(0, "0"); click(transform_value_apply_tile);
 check(graph().values && graph().values->error == "Scale must be positive", "Zero is rejected with a usable scale error");
 set(0, "105"); click(transform_value_apply_tile);
 check(graph().values && graph().values->error == "The transform would exceed the placement limits" &&
       doc.copy_scene().encode() == moved.encode(), "An out-of-bounds scale keeps all authored values intact");
 set(0, "2.25"); click(transform_value_apply_tile);
 check(!graph().values && doc.copy_scene().active().transform.scale == 2.25f, "Uniform scale accepts the exact factor");
 control(RotateMode); control(SetTransformValues); set(2, "-22.5"); click(transform_value_apply_tile);
 const auto turned = doc.copy_scene();
 const auto q = turned.active().transform.orientation;
 check(std::abs(q.z + .19509032f) < 1e-6 && std::abs(q.w - .98078528f) < 1e-6 &&
       turned.active().affine_edit->matrix().matrix() == moved.active().affine_edit->matrix().matrix(),
       "A typed local angle rotates the editable offsets and preserves reflected shear");
 control(SetTransformValues); set(2, "10.5");
 aim(transform_value_apply_tile); trigger(1);
 pointer.valid = false; trigger(0);
 pointer.valid = true; input.send();
 check(graph().values && graph().values->values[2] == "10.5" && !graph().values->apply_pointer &&
       !graph().values->preview && doc.copy_scene().encode() == turned.encode(),
       "Losing the pointing hand clears the held confirmation and retains the typed angle");
 check(matrix_close(displayed(id), turned.world_matrix(id)), "Tracking loss restores the accepted viewport pose");
 doc.cancel_spatial_menu(); input.mount(0);
 check(!graph().values, "Escape discards the numeric edit before closing the tray");
 control(SetTransformValues); set(2, "18"); click(close_tab);
 doc.object_visibility(locked, false); input.mount(0);
 check(!graph().values && doc.copy_scene().active().transform.orientation.z == q.z,
       "Reopening after a scene revision drops the staged transform");
 check(doc.undo() && doc.copy_scene().encode() == turned.encode(), "Shelving a stale transform adds no History entry");
 control(SetTransformValues); set(2, "12");
 aim(transform_value_apply_tile); trigger(1);
 doc.object_visibility(locked, false); trigger(0);
 check(!graph().values && doc.copy_scene().active().transform.orientation.z == q.z,
       "An intervening document edit invalidates the remembered source before release");
 check(doc.undo() && doc.copy_scene().encode() == turned.encode(), "The abandoned transform created no history");

 const auto group = original.active().group;
 select({group, true});
 control(ScaleMode); control(SetTransformValues); set(0, "100");
 aim(transform_value_apply_tile); trigger(1);
 check(graph().values && !graph().values->apply_pointer && !graph().values->preview &&
       !graph().values->error.empty() && matrix_close(displayed(hair), turned.world_matrix(hair)),
       "A group scale that would exceed a descendant's world scale limit cannot preview");
 trigger(0); set(0, "1.25");
 const auto base_group = turned.group(group).transform;
 auto scaled_group = base_group;
 scaled_group.scale = 1.25f;
 const auto group_delta = affine_similarity(scaled_group) * affine_similarity(base_group).inverse();
 aim(transform_value_apply_tile); trigger(1);
 check(matrix_close(displayed(id), group_delta * turned.world_matrix(id)) &&
       matrix_close(displayed(hair), group_delta * turned.world_matrix(hair)) &&
       doc.copy_scene().encode() == turned.encode(),
       "A group preview positions both ordinary and affine descendants without editing them");
 trigger(0);
 const auto group_scaled = doc.copy_scene();
 check(group_scaled.group(group).transform.scale == 1.25f &&
       matrix_close(group_scaled.world_matrix(id), group_delta * turned.world_matrix(id)) &&
       matrix_close(group_scaled.world_matrix(hair), group_delta * turned.world_matrix(hair)),
       "A group value moves its descendants through the same native hierarchy");
 check(doc.undo() && doc.copy_scene().encode() == turned.encode(), "Undo from a group value restores its full subtree");

 control(SelectObjects);
 select({hair, false});
 check(graph().selection_count == 2 && graph().editable, "Two selected objects expose the shared numeric transform");
 const auto before_batch = doc.copy_scene();
 control(MoveMode); control(SetTransformValues); set(2, ".0185"); click(transform_value_apply_tile);
 const auto batch_moved = doc.copy_scene();
 const auto delta = affine_similarity({{0, 0, .0185f}, {}, 1});
 check(matrix_close(batch_moved.world_matrix(id), delta * before_batch.world_matrix(id)) &&
       matrix_close(batch_moved.world_matrix(hair), delta * before_batch.world_matrix(hair)),
       "Selection translation uses the typed offset in world metres");
 const auto p = batch_moved.world_matrix(id).point({}), r = batch_moved.world_matrix(hair).point({});
 const ob::Vec3 pivot{float((p[0] + r[0]) / 2), float((p[1] + r[1]) / 2), float((p[2] + r[2]) / 2)};
 control(RotateMode); control(SetTransformValues); set(0, "30"); set(2, "22.5"); click(transform_value_apply_tile);
 const auto batch_rotated = doc.copy_scene();
 const auto spin = ob::multiply({0, 0, .19509032f, .98078528f}, {.25881905f, 0, 0, .96592583f});
 const auto rotation = affine_similarity({pivot - ob::rotate(spin, pivot), spin, 1});
 check(matrix_close(batch_rotated.world_matrix(id), rotation * batch_moved.world_matrix(id)) &&
       matrix_close(batch_rotated.world_matrix(hair), rotation * batch_moved.world_matrix(hair)),
       "Numeric selection rotation applies X then Z in world axes around the common pivot");
 control(ScaleMode); control(SetTransformValues); set(0, "200"); click(transform_value_apply_tile);
 check(graph().values && !graph().values->error.empty() && doc.copy_scene().encode() == batch_rotated.encode(),
       "A batch scale beyond the tracked transform range preserves the entire selection");
 set(0, "1.25");
 const auto scaling = affine_similarity({pivot * -.25f, {}, 1.25f});
 aim(transform_value_apply_tile); trigger(1);
 check(matrix_close(displayed(id), scaling * batch_rotated.world_matrix(id)) &&
       matrix_close(displayed(hair), scaling * batch_rotated.world_matrix(hair)) &&
       doc.copy_scene().encode() == batch_rotated.encode(), "A mixed batch previews one shared centre without changing history");
 trigger(0);
 const auto batch_scaled = doc.copy_scene();
 check(matrix_close(batch_scaled.world_matrix(id), scaling * batch_rotated.world_matrix(id)) &&
       matrix_close(batch_scaled.world_matrix(hair), scaling * batch_rotated.world_matrix(hair)) &&
       matrix_close(batch_scaled.world_matrix(locked), original.world_matrix(locked)),
       "Selection scale preserves its common pivot and leaves unrelated objects alone");
 check(doc.undo() && doc.copy_scene().encode() == batch_rotated.encode() &&
       doc.redo() && doc.copy_scene().encode() == batch_scaled.encode(), "Batch values are one exact undoable edit");
 const auto path = directory / "node-values.dsculpt";
 doc.save_async(path).get();
 check(Scene::load(path).encode() == batch_scaled.encode(), "The accepted values round-trip in the native archive");
 const auto editable = directory / "node-values-editable.glb";
 doc.export_asset(editable, AssetExportFormat::EditableGlb256).get();
 const auto recovered = load_scene_file(editable);
 check(recovered.kind == SceneFileKind::AuthoringPackage && recovered.scene.encode() == batch_scaled.encode(),
       "Editable GLB recovers the exact typed transforms, hierarchy and paint");
}

void node_navigation(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 Document doc;
 const auto original = node_navigation_scene();
 const auto body = NodeKey{original.active().id, false};
 const auto parent = NodeKey{original.active().group, true};
 const auto named_group = [&](std::string_view name) {
   return NodeKey{std::ranges::find(original.groups(), name, &SceneGroup::name)->id, true};
 };
 const auto nested = named_group("Small details"), remote = named_group("Delivery group");
 const auto too_small = named_group("Other parts");
 doc.replace(original);
 check(doc.wait_mesh(), "A scene spanning multiple graph pages is ready");
 Controller input(doc);
 input.f.hands[0].tracked.squeeze = 1; input.send();
 input.f.hands[0].joystick = true; input.send();
 input.f.hands[0].joystick = false; input.f.hands[0].tracked.squeeze = 0; input.send();
 const auto aim = [&](Tile box) {
   const auto state = doc.frame().state;
   const auto &panel = state->workspace->panel;
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(box.x + box.width/2 - .5f) * .6f,
       (.5f - box.y - box.height/2) * .6f, .35f}), panel.orientation, 1};
 };
 const auto click = [&](Tile box) { aim(box); input.click(1); };
 auto &pointer = input.f.hands[1].tracked;
 const auto trigger = [&](float value) { pointer.trigger = value; input.send(); };
 const auto graph = [&] { return doc.frame().state->workspace->graph; };
 const auto card = [&](NodeKey key) {
   const auto view = graph();
   const auto found = std::ranges::find(view.nodes, key, &Node::key);
   if (found == view.nodes.end()) throw std::runtime_error("Expected a visible node for page navigation");
   return *found;
 };
 const auto select = [&](NodeKey key) { click(node_tile(graph(), card(key))); };

 click(tab(4));
 check(graph().selected == body && graph().page == 2 && card(body).parent_page == 1,
       "The active object card names the page of its actual parent");
 click(graph_control(ShowParent));
 check(graph().selected == parent && graph().page == 1 && graph().has_children && !doc.frame().state->can_undo,
       "Go to parent selects the connected group across pages without adding history");
 click(graph_control(ShowChildren));
 check(graph().children_of == parent.id && graph().pages == 2 && graph().nodes.front().key == parent &&
       graph().nodes.front().anchor && !card(body).parent_page,
       "Children brings the parent and its direct children into the same view");
 check(std::ranges::all_of(graph().nodes | std::views::drop(1), [&](const auto &node) {return node.parent == parent.id;}),
       "The focused graph excludes unrelated groups and branches");
 click(graph_control(PageForward));
 check(graph().page == 1 && graph().nodes.size() == 5, "Larger child lists retain their own pages");
 click(graph_control(PageBack));
 select(nested); click(graph_control(ShowChildren));
 check(graph().children_of == nested.id && graph().nodes.size() == 2 && graph().nodes.front().key == nested,
       "The controller can follow a child group into its own branch");
 check(graph().can_show_active, "A different group exposes Show active");
 click(tab(size_t(Page::Nodes)));
 check(graph().children_of == parent.id && graph().selected == body && card(body).parent == parent.id &&
       !graph().can_show_active && doc.copy_scene().encode() == original.encode() && !doc.frame().state->can_undo,
       "Show active reveals the unchanged editing mesh in its group without recording an edit");
 select(nested); click(graph_control(ShowChildren));
 click(graph_control(ShowChildren));
 check(!graph().children_of && graph().selected == nested && graph().page == 1,
       "All nodes restores the selected card on its full graph page");

 select(parent); click(graph_control(ShowChildren));
 select(body); click(graph_control(Parent));
 check(!graph().children_of && graph().link && graph().page == 1 && graph().pages == 3 &&
       std::ranges::all_of(graph().nodes, [](const auto &node) { return node.key.group; }),
       "Parent picking starts on the current parent's page and shows the group destinations");
 click(graph_control(Parent));
 check(graph().children_of == parent.id && graph().page == 0 && graph().selected == body &&
       doc.copy_scene().encode() == original.encode(), "Cancel restores the focused branch exactly");
 click(graph_control(Parent)); click(tab(0)); click(tab(4));
 check(graph().children_of == parent.id && !graph().link,
       "Leaving the graph cancels parent picking and keeps the browsing context");
 click(graph_control(Parent)); click(graph_control(PageForward));
 aim(node_tile(graph(), card(remote))); trigger(1);
 check(graph().link && graph().card_press && doc.copy_scene().encode() == original.encode() &&
       !doc.frame().state->can_undo, "Pressing a parent card leaves the scene and history unchanged");
 aim(node_tile(graph(), card(too_small))); trigger(0);
 check(graph().link && !graph().card_press && doc.copy_scene().encode() == original.encode(),
       "Releasing over a different group discards the parent candidate");
 aim(node_tile(graph(), card(remote))); trigger(1);
 pointer.valid = false; trigger(0);
 pointer.valid = true; input.send();
 check(graph().link && !graph().card_press && doc.copy_scene().encode() == original.encode(),
       "A tracking interruption cannot publish the pending parent connection");
 const auto destination_page = graph().page;
 aim(node_tile(graph(), card(remote))); trigger(1);
 auto &holder = input.f.hands[0].tracked;
 holder.valid = holder.aimValid = false;
 holder.trigger = 1; input.send();
 check(!doc.frame().state->workspace && doc.copy_scene().encode() == original.encode(),
       "Losing the tray while pointing to a parent cancels the held destination");
 trigger(0); input.mount(1);
 check(doc.frame().state->workspace->owner == 1 && graph().link && graph().link->node == body &&
       graph().page == destination_page && !graph().card_press && card(remote).parent_candidate,
       "The other controller reopens the same parent destination page without a pending press");
 input.aim_tray(0, node_tile(graph(), card(remote)));
 holder.valid = holder.aimValid = true; input.send();
 holder.trigger = 0; input.send();
 check(graph().link && !graph().card_press && doc.copy_scene().encode() == original.encode(),
       "A stale trigger from the recovered hand cannot make a parent connection");
 input.aim_tray(0, close_tab); input.click(0);
 input.mount(0);
 check(graph().link && graph().page == destination_page && graph().selected == body &&
       !doc.frame().state->can_undo, "Close also preserves the unconfirmed parent choice on remount");
 doc.cancel_spatial_menu(); input.mount(0);
 check(!graph().link && graph().children_of == parent.id && graph().page == 0 && graph().selected == body,
       "Escape returns to the original branch and discards parent picking");
 click(graph_control(Parent)); click(graph_control(PageForward));
 aim(node_tile(graph(), card(remote))); trigger(1);
 doc.object_visibility(original.objects()[2].id, false);
 trigger(0);
 check(graph().children_of == parent.id && !graph().link && !graph().card_press &&
       doc.copy_scene().active().group == parent.id,
       "A newer scene edit revokes a held destination before release");
 check(doc.undo() && doc.copy_scene().encode() == original.encode(), "Only the intervening edit entered history");
 click(graph_control(Parent)); click(graph_control(PageForward));
 select(too_small);
 check(graph().page == 2 && graph().link && doc.copy_scene().encode() == original.encode(),
       "A parent that requires an out-of-range placement leaves picking active and authoring intact");
 select(remote);
 const auto linked = doc.copy_scene();
 check(linked.active().group == remote.id && graph().selected == body && !graph().children_of &&
       !graph().link && linked.active().painted->encode() == original.active().painted->encode(),
       "Linking across pages lands on the changed node with its paint intact");
 const auto from = original.world_matrix(body.id).matrix(), to = linked.world_matrix(body.id).matrix();
 check(std::equal(from.begin(), from.end(), to.begin(), [](double a, double b) {return std::abs(a - b) < 1e-6;}),
       "Connecting to an off-page parent preserves world placement");
 click(tab(3)); click(history_node(0));
 check(doc.copy_scene().encode() == original.encode() && !doc.frame().state->can_undo,
       "The cross-page connection is the only authored edit and undoes exactly");
 click(history_node(2));
 check(doc.copy_scene().encode() == linked.encode(), "Redo restores the accepted cross-page hierarchy");
 click(history_node(0)); click(tab(4)); click(graph_control(ShowParent));
 click(graph_control(Parent)); click(graph_control(PageForward));
 check(!card(nested).parent_candidate, "A descendant is marked unavailable as a parent");
 select(nested);
 check(graph().link && doc.copy_scene().encode() == original.encode(), "An unavailable connection leaves the graph untouched");
 click(graph_control(Parent)); click(graph_control(ShowChildren)); click(graph_control(AddGroup));
 const auto with_child = doc.copy_scene();
 check(with_child.groups().back().parent == parent.id && graph().selected == NodeKey{with_child.groups().back().id, true},
       "Creating a group from the focused branch makes it a native child group");
 const auto project = directory / "node-navigation.dsculpt";
 std::filesystem::create_directories(directory);
 doc.save_async(project).get();
 check(Scene::load(project).encode() == with_child.encode(), "The edited hierarchy round-trips through ordered Save and Open");

 auto boundary = node_scene();
 while (boundary.groups().size() < graph_page_size - 1)
   boundary.add_group("Folder " + std::to_string(boundary.groups().size() + 1));
 const std::array pair{boundary.objects()[1].id, body.id};
 const auto before_group = boundary.encode();
 doc.replace(std::move(boundary));
 doc.select_objects(pair, ObjectSelection::Replace);
 input.send(); input.send();
 input.f.hands[0].tracked.squeeze = 1; input.send();
 input.f.hands[0].joystick = true; input.send();
 input.f.hands[0].joystick = false; input.f.hands[0].tracked.squeeze = 0; input.send();
 click(tab(size_t(Page::Nodes)));
 check(graph().page == 0 && graph().selected == body, "The editing mesh starts at the end of the first graph page");
 click(graph_control(AddGroup));
 const auto after_group = doc.copy_scene().encode();
 check(graph().can_show_active && doc.frame().state->active_object == body.id,
       "A new group can move the same editing mesh onto another page");
 click(tab(size_t(Page::Nodes)));
 const std::vector<uint64_t> membership(pair.begin(), pair.end());
 check(graph().selected == body && graph().page == 1 && card(body).key == body &&
       doc.frame().state->selected_objects == membership && doc.copy_scene().encode() == after_group,
       "Show active finds the editing mesh on the next page and keeps both selected meshes");
 click(tab(size_t(Page::History))); click(history_node(0)); click(tab(size_t(Page::Nodes)));
 check(graph().selected == body && graph().page == 0 && card(body).key == body &&
       doc.copy_scene().encode() == before_group && doc.frame().state->selected_objects == membership,
       "History Undo shows the same editing mesh on its restored earlier page");
 click(tab(size_t(Page::History))); click(history_node(2)); click(tab(size_t(Page::Nodes)));
 check(graph().selected == body && graph().page == 1 && card(body).key == body &&
       doc.copy_scene().encode() == after_group && doc.frame().state->selected_objects == membership,
       "History Redo follows the restored later page without changing selection");
 const auto history_button = [&](bool redo) {
   pointer.aimValid = false;
   auto &button = redo ? input.f.hands[0].redo : input.f.hands[0].undo;
   input.send(); button = true; input.send(); button = false; input.send();
   pointer.aimValid = true;
 };
 click(tab(size_t(Page::Tools))); history_button(false);
 check(doc.frame().state->workspace->page == Page::Tools && doc.copy_scene().encode() == before_group,
       "Controller Undo keeps Tools mounted while restoring the previous layout");
 click(tab(size_t(Page::Nodes)));
 check(graph().selected == body && graph().page == 0 && card(body).key == body,
       "Returning from Tools after Undo reveals the card on its earlier page");
 click(close_tab);
 check(!doc.frame().state->workspace && doc.redo() && doc.copy_scene().encode() == after_group,
       "Redo can restore the later layout while the tray is closed");
 input.send(); input.send();
 input.f.hands[0].tracked.squeeze = 1; input.send();
 input.f.hands[0].joystick = true; input.send();
 input.f.hands[0].joystick = false; input.f.hands[0].tracked.squeeze = 0; input.send();
 check(doc.frame().state->workspace->page == Page::Nodes && graph().selected == body && graph().page == 1 &&
       card(body).key == body, "Reopening Nodes reveals the earlier inspection target on its new page");

 auto inspection = node_scene();
 while (inspection.groups().size() < graph_page_size - 2)
   inspection.add_group("Folder " + std::to_string(inspection.groups().size() + 1));
 const NodeKey accessory{inspection.objects()[1].id, false};
 const auto before_inspection = inspection.encode();
 doc.replace(std::move(inspection));
 input.send(); input.send();
 input.f.hands[0].tracked.squeeze = 1; input.send();
 input.f.hands[0].joystick = true; input.send();
 input.f.hands[0].joystick = false; input.f.hands[0].tracked.squeeze = 0; input.send();
 click(tab(size_t(Page::Nodes))); click(graph_control(AddGroup));
 const auto divergent_group = graph().selected;
 const auto after_inspection = doc.copy_scene().encode();
 click(graph_control(PageForward)); select(accessory);
 click(tab(size_t(Page::History))); click(history_node(0)); click(tab(size_t(Page::Nodes)));
 check(graph().selected == accessory && graph().page == 0 && card(accessory).key == accessory &&
       doc.copy_scene().encode() == before_inspection && doc.frame().state->active_object == body.id,
       "History follows an inspected inactive card when it moves between pages");
 click(graph_control(ShowParent)); click(graph_control(ShowChildren)); click(graph_control(AddGroup));
 check(graph().selected == divergent_group && graph().children_of && doc.copy_scene().encode() != after_inspection,
       "The divergent group reuses the archived group's ID in another parent");
 click(tab(size_t(Page::History))); click(history_branches_tab); click(history_branch_tile(0));
 click(tab(size_t(Page::Nodes)));
 check(doc.copy_scene().encode() == after_inspection && graph().selected == body && card(body).key == body,
       "An archived restore reveals the active mesh instead of an unrelated card that reused an ID");
}

void tray_location() {
 using namespace spatial_workspace;
 Document doc;
 const auto original = node_navigation_scene();
 const auto body = original.active().id, parent = original.active().group;
 doc.replace(original.snapshot());
 check(doc.wait_mesh(), "The grouped painting fixture is ready");
 Controller input(doc);
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 const auto stick = [&](size_t owner, float squeeze = 0.f) {
   auto &hand = input.f.hands[owner];
   hand.tracked.squeeze = squeeze; input.send();
   hand.joystick = true; input.send();
   hand.joystick = false; hand.tracked.squeeze = 0; input.send();
 };
 const auto aim = [&](Tile tile, size_t hand = 1) {
   const auto panel = view().panel;
   input.f.hands[hand].tracked.aim = {ob::transform(panel, {(tile.x + tile.width/2 - .5f) * .6f,
       (.5f - tile.y - tile.height/2) * .6f, .32f}), panel.orientation, 1};
 };
 const auto click = [&](Tile tile) { aim(tile); input.click(1); };
 stick(0, 1);
 click(tab(size_t(Page::Nodes)));
 click(graph_control(ShowParent));
 click(graph_control(ShowChildren));
 click(graph_control(PageForward));
 click(graph_control(RotateMode));
 check(view().graph.children_of == parent && view().graph.page == 1 &&
       view().graph.selected == NodeKey{parent, true} && view().graph.transform_mode == TransformMode::Rotate,
       "Nodes browses the second child page with its own transform mode");
 click(graph_control(Parent));
 while (view().graph.page + 1 < view().graph.pages) click(graph_control(PageForward));
 const auto linking = view().graph;
 const auto destination = std::ranges::find(linking.nodes, "Delivery group", &Node::name);
 if (destination == linking.nodes.end()) throw std::runtime_error("Expected a visible parent choice");
 const auto destination_tile = node_tile(linking, *destination);
 const auto old_panel = view().panel.position;
 auto &recipient = input.f.hands[1];
 recipient.tracked.grip.position.x += .63f;
 recipient.tracked.squeeze = 1; input.send();
 recipient.joystick = true; input.send();
 check(view().owner == 1 && view().page == Page::Nodes && view().graph.link &&
       view().graph.page == linking.page && view().graph.selected == linking.selected &&
       view().graph.transform_mode == TransformMode::Rotate &&
       std::abs(view().panel.position.x - old_panel.x - .73f) < .001f,
       "The other controller takes the live tray, including its graph page and pending parent mode");
 aim(destination_tile, 0); input.f.hands[0].tracked.trigger = 1; input.send();
 recipient.joystick = false; recipient.tracked.squeeze = 0; input.send();
 check(doc.frame().state->workspace_release && !view().graph.card_press && doc.copy_scene().encode() == original.encode(),
       "A trigger held across the handoff cannot choose a destination");
 input.f.hands[0].tracked.trigger = 0; input.send();
 aim(graph_control(PageBack), 0); input.click(0);
 check(view().owner == 1 && view().graph.link && view().graph.page + 1 == linking.page,
       "The previous tray hand can now point at and use the new panel");
 aim(graph_control(PageForward), 0); input.click(0);
 stick(0, 1);
 check(view().owner == 0 && view().graph.link && view().graph.page == linking.page &&
       doc.copy_scene().encode() == original.encode(), "The tray can move back without restarting the link");
 aim(destination_tile, 0); input.f.hands[0].tracked.trigger = 1; input.send();
 stick(1, 1);
 check(view().owner == 0 && view().graph.card_press && doc.copy_scene().encode() == original.encode(),
       "Moving the tray waits for an existing panel press to finish");
 aim(close_tab, 0); input.f.hands[0].tracked.trigger = 0; input.send();
 aim(node_tile(linking, *destination));
 input.f.hands[1].tracked.trigger = 1; input.send();
 check(view().graph.card_press && view().graph.link, "Holding a destination arms the parent choice");
 stick(0);
 const auto p = original.world_matrix(body).point({});
 input.point(1, {float(p[0]), float(p[1]), float(p[2])}, true);
 input.send(); input.send();
 check(!doc.frame().state->workspace && !doc.frame().state->stroking && !doc.frame().state->native_pending &&
       doc.copy_scene().encode() == original.encode(), "Closing while held cancels the destination press and captures the trigger");
 auto &pointer = input.f.hands[1].tracked;
 pointer.trigger = 0;
 pointer.grip.position.z -= .02f;
 input.send();
 pointer.trigger = 1; input.send();
 check(doc.frame().state->stroking || doc.frame().state->native_pending, "A fresh trigger starts a paint gesture");
 pointer.grip.position.x += .03f; input.send();
 pointer.trigger = 0; input.send();
 check(doc.wait_native_stroke() && doc.wait_mesh() &&
       doc.copy_scene().active().painted->encode() != original.active().painted->encode(),
       "A fresh trigger starts and completes a real paint stroke while the tray is closed");
 stick(1, 1);
 check(view().owner == 1 && view().page == Page::Nodes && view().graph.page == 1 &&
       view().graph.children_of == parent && view().graph.selected == NodeKey{parent, true} &&
       view().graph.transform_mode == TransformMode::Rotate && !view().graph.link && !view().graph.card_press &&
       doc.copy_scene().active().group == parent && view().previous_edit == Edit::Paint,
       "Reopening on the other controller returns to the branch after painting with the old link cleared");
 click(tab(size_t(Page::History)));
 const auto painted = doc.copy_scene().encode();
 auto &previous_holder = input.f.hands[1].tracked;
 previous_holder.valid = previous_holder.aimValid = false; previous_holder.trigger = 1;
 input.send(); input.send();
 input.f.hands[1].undo = true; input.send();
 check(doc.copy_scene().encode() == painted, "An untracked controller's History buttons cannot change the scene while the tray is parked");
 stick(0, 1);
 check(view().owner == 0 && view().page == Page::History && view().undo == 1 &&
       view().previous_edit == Edit::Paint, "The other hand reopens History after tracking loss");
 previous_holder.valid = previous_holder.aimValid = true;
 aim(history_node(0)); input.send();
 check(doc.copy_scene().encode() == painted, "A held trigger on the recovered hand cannot undo the paint edit");
 previous_holder.trigger = 0; input.f.hands[1].undo = false; input.send();
 click(history_node(0));
 check(doc.copy_scene().encode() == original.encode(), "Undo from the reopened tray restores the exact source");
 click(history_node(2));
 check(doc.copy_scene().encode() == painted, "Redo from the reopened tray restores the exact paint");
 click(close_tab);
 const auto hidden = original.objects()[2].id;
 doc.object_visibility(hidden, false);
 stick(1, 1);
 check(view().page == Page::History && view().undo == 2 && !doc.copy_scene().object(hidden).visible,
       "Reopening History follows the accepted timeline after an edit while closed");
 click(history_node(0));
 check(doc.copy_scene().encode() == painted, "The reopened timeline undoes only the intervening edit");

 click(tab(size_t(Page::Selection)));
 click(selection_control(SelectMulti));
 const bool browse_forward = view().selection_tray.page == 0;
 click(selection_page_tile(browse_forward));
 const size_t browse_page = browse_forward ? 1 : 0;
 doc.cancel_spatial_menu(); input.send(); stick(0, 1);
 check(view().page == Page::Selection && view().selection_tray.page == browse_page && view().selection_tray.multi,
       "Closing from the keyboard keeps Selection's browse page and multi-select preference");
 click(close_tab);
 input.f.focused = false; input.send();
 input.f.focused = true; input.send();
 stick(0, 1);
 check(view().page == Page::Tools, "Losing session focus discards the saved tray location");

 click(tab(size_t(Page::Nodes))); click(layers_tab);
 check(view().page == Page::Layers && view().object_nodes.object == body, "The active mesh exposes its layer graph");
 click(close_tab); stick(0, 1);
 check(view().page == Page::Layers && view().object_nodes.object == body,
       "The layer graph reopens on the live mesh and field");
 click(close_tab);
 const auto other = original.objects()[1].id;
 doc.select_object(other);
 stick(0, 1);
 check(view().page == Page::Nodes && view().graph.selected == NodeKey{other, false},
       "Changing the active object drops the old layer target and follows the current node");
 click(close_tab);
 doc.rebase_space({});
 input.send(); input.send(); stick(0, 1);
 check(view().page == Page::Tools, "A new reference space starts at Tools");
 click(tab(size_t(Page::Functions)));
 click(close_tab); doc.replace(original);
 input.send(); input.send(); stick(0, 1);
 check(view().page == Page::Tools && !doc.frame().state->can_undo && doc.copy_scene().encode() == original.encode(),
       "Replacing the document discards the old location and its history");
}

void history_tray(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "history.dsculpt";
 Document doc;
 auto scene = retopo_tool_source();
 const auto mesh = scene.active().id;
 scene.active().name = "Paint study";
 const auto original_paint_layer = scene.active().painted->layers().front().name;
 const auto clay = scene.add("Clay", Volume(.03f));
 scene.select(clay);
 doc.replace(std::move(scene));
 doc.save_async(project).get();
 const auto original = doc.copy_scene().encode();
 const auto stroke = [&](uint64_t id, Vec3 point, float radius) {
   doc.select_object(id);
   const auto before = doc.frame().state->revision;
   check(doc.begin_desktop(), "History fixture begins the real stroke");
   Brush brush;
   brush.from = brush.to = point;
   brush.radius = radius;
   brush.normal = {0, 0, 1};
   doc.stamp_desktop(brush);
   doc.end_desktop();
   check(doc.wait_mesh() && doc.frame().state->revision > before, "History fixture publishes the authored stroke");
 };
 stroke(clay, {}, .12f);
 stroke(mesh, {-.04f, 0, 0}, .04f);
 doc.paint_command(SpatialCommand::AddLayer);
 stroke(mesh, {.04f, 0, 0}, .04f);
 const auto painted_intermediate = doc.copy_scene().encode();
 stroke(clay, {.12f, 0, 0}, .08f);
 const auto intermediate = doc.copy_scene().encode();
 doc.add_object(false);
 const auto hidden = doc.add_object(false);
 const auto latest = doc.copy_scene().encode();
 check(original != intermediate && latest != intermediate, "History fixture contains sculpt, paint and scene changes");

 Controller input(doc);
 const auto mount = [&] {
   auto &hand = input.f.hands[0];
   hand.tracked.squeeze = 1; input.send();
   hand.joystick = true; input.send();
   hand.tracked.squeeze = 0; hand.joystick = false; input.send();
 };
 const auto aim = [&](Tile tile) {
   const auto state = doc.frame().state;
   const auto &panel = state->workspace->panel;
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(tile.x + tile.width/2 - .5f) * .6f,
       (.5f - tile.y - tile.height/2) * .6f, .32f}), panel.orientation, 1};
 };
 const auto click = [&](Tile tile) { aim(tile); input.click(1); };
 const auto card_index = [&](int steps) {
   const auto state = doc.frame().state;
   const auto &timeline = state->workspace->history;
   for (size_t i = 0; i < timeline.count; ++i)
     if (timeline.cards[i].steps == steps) return i;
   throw std::runtime_error("Expected a visible history endpoint");
 };
 const auto card = [&](int steps) { return history_card_tile(card_index(steps)); };
 const auto press = [&](Tile tile) {
   aim(tile); input.send();
   input.f.hands[1].tracked.trigger = 1; input.send();
 };
 const auto release = [&] { input.f.hands[1].tracked.trigger = 0; input.send(); };
 const auto browse_branch = [&](uint64_t tip) {
   const auto timeline = doc.frame().state->workspace->history;
   const auto branches = std::span(timeline.branches).first(timeline.branch_count);
   const auto branch = std::ranges::find(branches, tip, &HistoryBranchCard::tip);
   check(branch != branches.end(), "The requested branch remains in the archive");
   click(history_browse_tile(size_t(branch - branches.begin())));
 };
 mount(); click(tab(3));
 check(doc.frame().state->workspace->undo == 7 && doc.frame().state->workspace->history.page == 1,
       "History opens at the latest retained page");
 click(history_page_tile(false));
 auto view = doc.frame().state->workspace;
 check(view->history.page == 0 && view->history.cards[card_index(-7)].saved &&
       view->history.cards[card_index(-6)].edit == Edit::Paint &&
       view->history.cards[card_index(-5)].edit == Edit::AddPaintLayer,
       "Paging exposes the saved state and real types of older edits without changing the scene");
 check(view->history.cards[card_index(-7)].target.object == "Clay" &&
       view->history.cards[card_index(-6)].target.object == "Paint study" &&
       view->history.cards[card_index(-5)].target.object == "Paint study",
       "Earlier cards name the restored sculpt and paint objects before their edits");
 click(history_node(1));
 check(doc.frame().state->workspace->history.page == 1 && card_index(0) == 1 &&
       doc.copy_scene().encode() == latest, "Show current returns to its page without changing the document");
 click(history_page_tile(false));
 const auto revision = doc.frame().state->revision;
 press(card(-7));
 check(doc.copy_scene().encode() == latest, "Pressing a history card preserves the current state until release");
 release();
 check(doc.frame().state->revision == revision + 1 && doc.copy_scene().encode() == original &&
       !doc.frame().state->dirty, "A seven-edit jump publishes one exact saved endpoint");
 click(card(5));
 check(doc.copy_scene().encode() == intermediate && doc.frame().state->dirty,
       "Redo to a chosen intermediate state restores both stroke owners and the new paint layer");
 click(history_page_tile(true)); click(card(2));
 check(doc.copy_scene().encode() == latest, "Redo across pages restores the final scene byte for byte");
 input.f.hands[1].undo = true; input.send();
 input.f.hands[1].undo = false; input.send();
 check(doc.frame().state->workspace->undo == 6 && doc.frame().state->workspace->history.page == 1 &&
       card_index(0) == 0, "Controller Undo keeps the current card visible at the page boundary");
 click(history_node(2));
 check(doc.copy_scene().encode() == latest, "Redo returns to the exact latest scene");

 click(history_page_tile(false));
 press(card(-7)); input.f.hands[1].tracked.aimValid = false; input.send(); release();
 check(doc.copy_scene().encode() == latest, "Tracking loss cancels a held history choice");
 input.f.hands[1].tracked.aimValid = true; input.send();
 press(card(-7)); aim(history_page_tile(false)); release();
 check(doc.copy_scene().encode() == latest, "Releasing away from the destination cancels the history choice");
 press(card(-7));
 doc.object_visibility(hidden, false);
 const auto newer = doc.copy_scene().encode();
 release();
 check(doc.copy_scene().encode() == newer && !doc.frame().state->workspace->redo,
       "An intervening authoring transaction cancels a stale history choice");
 doc.save_async(project).get();
 click(card(-5));
 const auto branch_point = doc.copy_scene().encode();
 stroke(mesh, {0, .04f, 0}, .035f);
 check(doc.copy_scene().encode() != branch_point && !doc.frame().state->can_redo,
       "Editing after a jump branches from the chosen state and keeps adjacent Redo empty");
 click(history_branches_tab);
 const auto branch = doc.frame().state->workspace->history.branches[0];
 check(doc.frame().state->workspace->history.show_branches &&
       doc.frame().state->workspace->history.branch_count == 1 && branch.saved && branch.tip > branch.fork,
       "The former saved tip appears as a branch with its original fork point");
 const auto divergent = doc.copy_scene().encode();
 press(history_branch_tile(0));
 check(doc.copy_scene().encode() == divergent, "Pressing a branch leaves the current document intact");
 aim(history_branches_tab); release();
 check(doc.copy_scene().encode() == divergent, "Releasing off the branch cancels restoration");
 press(history_branch_tile(0));
 input.f.hands[1].tracked.aimValid = false; input.send(); release();
 input.f.hands[1].tracked.aimValid = true; input.send();
 check(doc.copy_scene().encode() == divergent, "Tracking loss cancels a pressed branch card");
 press(history_branch_tile(0));
 doc.object_visibility(mesh, false);
 const auto prior_restore = doc.copy_scene().encode();
 release();
 check(doc.copy_scene().encode() == prior_restore, "An intervening edit rejects the stale branch gesture");
 click(history_browse_tile(0));
 const auto browsed = doc.frame().state->workspace->history;
 check(browsed.open_branch == branch.tip && browsed.count == 5 && browsed.cards[0].edit == Edit::Paint &&
       browsed.cards[1].edit == Edit::Sculpt && browsed.cards[4].saved &&
       doc.copy_scene().encode() == prior_restore, "Browse shows the abandoned edits in order without changing the scene");
 check(browsed.fork && browsed.fork->target.object == "Paint study" &&
       browsed.cards[0].target.object == "Paint study" && browsed.cards[1].target.object == "Clay" &&
       browsed.cards[0].target.layer == browsed.fork->target.layer &&
       browsed.cards[0].target.layer != original_paint_layer,
       "The fork and archived states retain their own objects and active layers");
 press(history_save_tile); aim(history_branches_tab); release();
 check(doc.frame().state->dirty && Scene::load(project).encode() == newer,
       "Releasing away from Save writes neither the current scene nor the browsed branch");
 click(history_save_tile);
 const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
 while (doc.frame().state->dirty && std::chrono::steady_clock::now() < deadline)
   std::this_thread::sleep_for(std::chrono::milliseconds(10));
 check(!doc.frame().state->dirty && doc.frame().state->workspace->history.open_branch == branch.tip &&
       Scene::load(project).encode() == prior_restore,
       "Save writes the live scene and leaves the abandoned branch open for inspection");
 press(history_card_tile(1)); aim(history_branches_tab); release();
 check(doc.copy_scene().encode() == prior_restore, "Off-card release cancels an intermediate restoration");
 click(history_card_tile(1));
 check(doc.copy_scene().encode() == intermediate, "An intermediate sculpt state restores exactly, including its paint");
 click(history_node(0)); click(history_node(2));
 check(doc.copy_scene().encode() == intermediate, "Redo restores the chosen intermediate state exactly");
 click(history_branches_tab); click(history_browse_tile(0)); click(history_card_tile(0));
 check(doc.copy_scene().encode() == painted_intermediate, "The preceding paint state restores without the later sculpt");
 doc.save_async(project).get();
 check(Scene::load(project).encode() == painted_intermediate, "Ordered Save and cold Open preserve the chosen intermediate state");
 click(history_branches_tab);
 const auto branch_revision = doc.frame().state->revision;
 click(history_branch_tile(0));
 check(doc.frame().state->revision == branch_revision + 1 &&
       doc.frame().state->workspace->previous_edit == Edit::RestoreBranch && doc.copy_scene().encode() == newer,
       "The alternate tip restores exactly in one transaction across sculpt, paint and scene edits");
 check(doc.frame().state->selected_objects == std::vector<uint64_t>{doc.frame().state->active_object} &&
       !doc.frame().state->held_object, "Restored scenes take selection authority from their own active object");
 click(history_node(0));
 check(doc.copy_scene().encode() == painted_intermediate, "One Undo returns to the exact scene before branch restoration");
 click(history_node(2));
 check(doc.copy_scene().encode() == newer, "One Redo restores the alternate tip exactly");
 stroke(mesh, {0, -.04f, 0}, .04f);
 check(doc.copy_scene().encode() != newer, "The restored tip has its own editable paint owner");
 click(history_branches_tab); click(history_branch_tile(0));
 check(doc.copy_scene().encode() == newer, "Editing a restored scene does not mutate the archived tip");
 doc.save_async(project).get();
 check(Scene::load(project).encode() == newer, "Ordered Save and cold Open use the chosen branch endpoint");

 doc.select_object(clay);
 const auto object = doc.copy_scene().active();
 for (size_t edit = 0; edit < 130; ++edit) {
   doc.object_properties(object.id, "History edit " + std::to_string(edit), object.visible, object.locked,
                         object.transform, object.material);
   if (doc.frame().state->workspace->undo > 128)
     throw std::runtime_error("A history publication exposed an already pruned entry");
 }
 check(doc.frame().state->workspace->undo == 128 && doc.frame().state->workspace->history.pages == 22,
       "History stays within its retained limit across transactional publication");
 const auto full_history = doc.copy_scene().encode();
 const auto initial_page = doc.frame().state->workspace->history.page;
 for (size_t page = 0; page < initial_page; ++page) click(history_page_tile(false));
 check(doc.frame().state->workspace->history.cards[card_index(-128)].target.object == "History edit 1",
       "An older card keeps the original object name after later renames and retention");
 click(card(-128));
 check(doc.copy_scene().active().name == "History edit 1" && doc.frame().state->workspace->redo == 128,
       "The oldest displayed card is the exact endpoint of all retained edits");
 for (size_t page = 1; page < 22; ++page) click(history_page_tile(true));
 click(card(128));
 check(doc.copy_scene().encode() == full_history,
       "One forward jump restores the exact state across all 128 retained edits");

 const auto live_page = doc.frame().state->workspace->history.page;
 for (size_t page = 0; page < live_page; ++page) click(history_page_tile(false));
 click(card(-128)); click(card(1));
 const auto partial_fork = doc.copy_scene().encode();
 doc.object_properties(object.id, "Diverge after partial Redo", object.visible, object.locked,
                       object.transform, object.material);
 const auto partial_redo_branch = doc.copy_scene().encode();
 click(history_branches_tab); click(history_browse_tile(0));
 auto branch_timeline = doc.frame().state->workspace->history;
 check(branch_timeline.branch_page == 0 && branch_timeline.pages == 22 &&
       branch_timeline.branches[0].states == 127,
       "Partial Redo removes its accepted prefix from the abandoned path");
 check(branch_timeline.branch_count == 2 && branch_timeline.branches[1].states == 1,
       "The shared checkpoint budget preserves older tips when intermediate states expire");
 click(history_page_tile(true));
 branch_timeline = doc.frame().state->workspace->history;
 check(branch_timeline.branch_page == 1 && branch_timeline.count == history_page_size,
       "The mounted branch view pages across a long alternate path");
 click(history_card_tile(0));
 check(doc.copy_scene().active().name == "History edit 9", "A later page restores the correct archived edit");
 click(history_node(0));
 check(doc.copy_scene().encode() == partial_redo_branch, "Undo preserves the exact divergent scene after a paged restore");

 click(history_branches_tab); click(history_browse_tile(0)); click(history_fork_tile);
 check(doc.copy_scene().encode() == partial_fork && doc.frame().state->workspace->previous_edit == Edit::RestoreBranch,
       "The fork follows the endpoint of partial Redo and restores as an ordinary edit");
 click(history_node(0));
 click(history_branches_tab); browse_branch(branch.tip);
 branch_timeline = doc.frame().state->workspace->history;
 check(branch_timeline.open_branch == branch.tip && branch_timeline.count == 1 && branch_timeline.fork &&
       branch_timeline.fork->content == branch.fork, "Browse exposes the older tip and fork after checkpoint eviction");
 click(history_card_tile(0));
 check(doc.copy_scene().encode() == newer, "The tip still restores from the one-card branch details");
 click(history_node(0));
 click(history_branches_tab); browse_branch(branch.tip); click(history_fork_tile);
 check(doc.copy_scene().encode() == branch_point, "The fork retains its exact painted and sculpted state after eviction");
 click(history_node(0));
 check(doc.copy_scene().encode() == partial_redo_branch, "Undo returns to the exact scene before restoring the older fork");

 click(history_branches_tab);
 const auto first_branch = doc.frame().state->workspace->history.branches[0].tip;
 for (size_t i = 0; i < history_branch_limit + 1; ++i) {
   doc.undo();
   doc.object_properties(object.id, "Divergent history " + std::to_string(i), object.visible, object.locked,
                         object.transform, object.material);
 }
 const auto archive = doc.frame().state->workspace->history;
 check(archive.branch_count == history_branch_limit &&
       std::ranges::none_of(archive.branches, [first_branch](const auto &entry) { return entry.tip == first_branch; }),
       "The branch archive retains its six newest tips and releases the oldest");

 Scene small_budget;
 small_budget.active().volume = std::make_shared<Volume>(.03f, 1);
 const auto bounded = small_budget.active().id;
 doc.replace(std::move(small_budget));
 doc.add_object(false);
 stroke(bounded, {}, .12f);
 const auto after_first_stroke = doc.copy_scene().encode();
 const auto bounded_object = doc.copy_scene().active();
 doc.object_properties(bounded, "Retained rename", true, false, bounded_object.transform, bounded_object.material);
 stroke(bounded, {.12f, 0, 0}, .08f);
 const auto after_eviction = doc.copy_scene().encode();
 input.send(); input.send();
 mount(); click(tab(3));
 check(doc.frame().state->workspace->undo == 2 && !doc.frame().state->workspace->history.branch_count,
       "Stroke eviction retires its unreachable prefix and a new scene clears the old branches");
 click(card(-2));
 check(doc.copy_scene().encode() == after_first_stroke,
       "The earliest reachable state retains the exact geometry of the evicted stroke");
 click(card(2));
 check(doc.copy_scene().encode() == after_eviction, "Redo after eviction restores the exact final scene");
}

Scene node_selection_scene(bool affine) {
 auto scene = uv_tray_source();
 const auto first = scene.active().id;
 const auto left = scene.add_group("Left branch", {{-.25f, .05f, 0}, {}, 1});
 scene.add_group("Destination", {{.1f, -.2f, 0}, {}, 1});
 for (size_t i = 3; i <= 6; ++i) scene.add_group("Folder " + std::to_string(i));
 const auto right = scene.add_group("Right branch", {{.28f, .1f, .03f}, {}, 1});
 const auto locked = scene.add_group("Locked branch");
 if (affine)
   scene.group(right).affine_edit = std::make_shared<const NativeAffineEdit>(
       AffineTransform(std::array<double, 16>{-1, 0, 0, 0, .23, 1.3, 0, 0, .09, .12, .8, 0, .1, -.2, .15, 1}));
 scene.active().name = "Painted panel A";
 scene.active().group = left;
 const auto second = scene.duplicate(first);
 scene.object(second).name = "Painted panel B";
 scene.object(second).group = right;
 scene.object(second).transform.position = {.04f, .06f, .02f};
 const auto reserve = scene.add("Reserve", Volume{}, {{.4f, -.12f, .1f}, {}, 1});
 scene.object(reserve).group = left;
 const auto reference = scene.add("Locked reference", Volume{}, {{.5f, .05f, .13f}, {}, 1});
 scene.object(reference).group = locked;
 scene.object(reference).locked = true;
 scene.select(first);
 return scene;
}

Scene selection_drawer_scene() {
 auto scene = node_selection_scene(false);
 scene.object(scene.objects()[2].id).visible = false;
 return scene;
}

void spatial_selection_drawer(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "selection-drawer.dsculpt";
 const auto original = selection_drawer_scene();
 const auto first = original.objects()[0].id, second = original.objects()[1].id;
 const auto reserve = original.objects()[2].id, reference = original.objects()[3].id;
 const auto left = original.groups()[0].id;
 original.save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "The mounted selection fixture opens");
 Controller input(doc);
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 const auto selected = [&] { return doc.frame().state->selected_objects; };
 const auto row = [&](NodeKey key) {
   const auto tray = view().selection_tray;
   for (size_t i = 0; i < tray.count; ++i)
     if (key == NodeKey{tray.rows[i].id, tray.rows[i].group}) return i;
   throw std::runtime_error("Expected a visible mounted hierarchy row");
 };
 const auto item = [&](NodeKey key) { return selection_row_tile(row(key), key.group); };
 const auto inspect = [&](NodeKey key) { return selection_inspect_tile(row(key)); };
 const auto aim = [&](Tile box, size_t hand = 1) {
   const auto panel = view().panel;
   const auto u = box.x + box.width / 2, v = box.y + box.height / 2;
   input.f.hands[hand].tracked.aim = {ob::transform(panel, {(u-.5f)*.6f, (.5f-v)*.6f, .32f}),
                                    panel.orientation, 1};
 };
 const auto click = [&](Tile box, size_t hand = 1) { aim(box, hand); input.click(hand); };
 auto &driver = input.f.hands[0];
 auto &pointer = input.f.hands[1].tracked;
 driver.tracked.squeeze = 1; input.send();
 driver.joystick = true; input.send();
 driver.joystick = false; driver.tracked.squeeze = 0; input.send();
 click(tab(size_t(Page::Selection)));
 check(view().selection_tray.pages == 2 && !doc.frame().state->hierarchy_open &&
       !view().selection_tray.rows[row({reserve, false})].visible,
       "Selection opens the shared hierarchy on the controller, including hidden rows");
 aim(item({first, false})); input.send();
 pointer.trigger = 1; input.send();
 aim(item({reserve, false})); pointer.trigger = 0; input.send();
 check(selected().empty() && !view().selection_tray.press, "Releasing on another row leaves selection intact");
 click(item({first, false}));
 check(selected() == std::vector<uint64_t>{first} && info(doc, second).ghost &&
       view().selection_tray.rows[row({left, true})].partial && view().selection_tray.rows[row({first, false})].active,
       "A single row selects the mesh, marks its active role and ghosts other meshes");
 click(selection_control(SelectMulti));
 click(selection_disclosure_tile(row({left, true})));
 check(!view().selection_tray.rows[row({left, true})].expanded && selected() == std::vector<uint64_t>{first} &&
       doc.frame().state->collapsed_groups == std::vector<uint64_t>{left},
       "A disclosure click changes shared expansion without changing membership");
 const auto focus_card = [&](NodeKey key) {
   const auto graph = view().graph;
   const auto node = std::ranges::find(graph.nodes, key, &Node::key);
   if (node == graph.nodes.end()) throw std::runtime_error("Expected a visible graph card");
   click(node_tile(graph, *node));
 };
 click(tab(size_t(Page::Nodes)));
 focus_card({reserve, false});
 const auto before_reveal = doc.copy_scene().encode();
 click(tab(size_t(Page::Selection)));
 check(view().selection_tray.revealed_node && view().selection_tray.revealed_node->key == NodeKey{reserve, false} &&
       view().selection_tray.rows[row({left, true})].expanded &&
       !view().selection_tray.rows[row({reserve, false})].visible &&
       !view().selection_tray.rows[row({reserve, false})].selected && selected() == std::vector<uint64_t>{first} &&
       doc.copy_scene().encode() == before_reveal && !doc.frame().state->can_undo,
       "Selection expands the hidden node's branch without changing native selection or adding an edit");
 click(tab(size_t(Page::Nodes)));
 check(view().graph.selected == NodeKey{reserve, false} && !view().graph.editable,
       "A round trip preserves the original read-only graph card");
 focus_card({reference, false});
 click(tab(size_t(Page::Selection)));
 check(view().selection_tray.page == 1 && view().selection_tray.revealed_node &&
       view().selection_tray.revealed_node->key == NodeKey{reference, false} &&
       view().selection_tray.rows[row({reference, false})].locked && selected() == std::vector<uint64_t>{first},
       "Selection jumps to the focused locked node's page without giving it edit authority");
 aim(inspect({reference, false})); pointer.trigger = 1; input.send();
 driver.tracked.valid = false; input.send();
 check(!doc.frame().state->workspace && selected() == std::vector<uint64_t>{first},
       "Tracking loss before Inspect releases closes the tray without changing the selection");
 pointer.trigger = 0; input.send();
 input.mount(1);
 check(view().owner == 1 && view().page == Page::Selection && view().selection_tray.page == 1 &&
       view().selection_tray.multi && view().selection_tray.revealed_node &&
       view().selection_tray.revealed_node->key == NodeKey{reference, false} &&
       !view().selection_tray.press && selected() == std::vector<uint64_t>{first} &&
       doc.copy_scene().encode() == before_reveal,
       "The other controller sees the same locked row and multiselect mode with no stale Inspect press");
 driver.tracked.valid = true;
 input.mount(0);
 click(selection_page_tile(false));
 click(selection_disclosure_tile(row({left, true})));
 click(item({left, true}));
 check(selected() == std::vector<uint64_t>{first, reserve} && doc.frame().state->active_object == first &&
       view().selection_tray.rows[row({left, true})].selected,
       "Multi-select fills a partial collapsed group and keeps its hidden descendant selected");
 click(close_tab);
 check(!doc.frame().state->workspace, "Close parks the accepted selection before opening Nodes");
 input.mount(1);
 check(view().page == Page::Selection && view().owner == 1 && view().selection_tray.node_target &&
       view().selection_tray.node_target->key == NodeKey{left, true} &&
       selected() == std::vector<uint64_t>{first, reserve},
       "Remount preserves the accepted group as the destination for Nodes");
 input.mount(0);
 click(tab(size_t(Page::Nodes)));
 check(view().graph.selected == NodeKey{left, true} && view().graph.page == 0 && !view().graph.selecting &&
       selected() == std::vector<uint64_t>{first, reserve},
       "Nodes opens the collapsed group card without replacing its selection with an individual mesh");
 click(tab(size_t(Page::Selection)));
 check(view().selection_tray.can_show_active, "A revealed group offers Show active for its editing mesh");
 click(tab(size_t(Page::Selection)));
 check(view().selection_tray.revealed_node && view().selection_tray.revealed_node->key == NodeKey{first, false} &&
       view().selection_tray.node_target && view().selection_tray.node_target->key == NodeKey{first, false},
       "Show active reveals the editing mesh and uses it as the destination for Nodes");
 click(tab(size_t(Page::Nodes)));
 check(view().graph.selected == NodeKey{first, false} && selected() == std::vector<uint64_t>{first, reserve},
       "Nodes follows Show active and keeps the selected group members");
 click(tab(size_t(Page::Selection)));
 click(selection_disclosure_tile(row({left, true})));
 click(selection_page_tile(true));
 const auto lock_row = view().selection_tray.rows[row({reference, false})];
 check(view().selection_tray.page == 1 && lock_row.locked, "Paging reaches the other branch and reports the locked mesh");
 const auto scene_before_inspect = doc.copy_scene().encode();
 const auto members_before_inspect = selected();
 const auto inspect_reference = inspect({reference, false});
 aim(inspect_reference); pointer.trigger = 1; input.send();
 check(view().page == Page::Selection && view().selection_tray.press && selected() == members_before_inspect,
       "An Inspect press keeps the selection active until release");
 aim(item({reference, false})); pointer.trigger = 0; input.send();
 check(view().page == Page::Selection && selected() == members_before_inspect,
       "Releasing Inspect on the same row's selection area cannot select or inspect it");
 aim(inspect_reference); pointer.trigger = 1; input.send();
 pointer.aimValid = false; input.send();
 pointer.aimValid = true; pointer.trigger = 0; input.send();
 check(view().page == Page::Selection && selected() == members_before_inspect,
       "Losing the pointing ray cancels the held Inspect action");
 aim(inspect_reference); pointer.trigger = 1; input.send();
 doc.select_objects(std::array{first}, ObjectSelection::Replace);
 pointer.trigger = 0; input.send();
 check(view().page == Page::Selection && selected() == std::vector<uint64_t>{first} &&
       !view().selection_tray.press, "A changed selection invalidates the pressed Inspect control");
 doc.select_group(left, ObjectSelection::Extend);
 click(inspect_reference, 0);
 check(view().page == Page::Nodes && view().graph.page == 1 && view().graph.selected == NodeKey{reference, false} &&
       !view().graph.editable && !view().graph.can_activate && !view().graph.selecting &&
       selected() == members_before_inspect && doc.copy_scene().encode() == scene_before_inspect &&
       !doc.frame().state->can_undo && info(doc, reference).ghost,
       "The tray hand can inspect the locked reference without changing the active object, ghosting or history");
 click(tab(size_t(Page::Selection)));
 click(selection_page_tile(false));
 click(inspect({left, true}));
 check(view().page == Page::Nodes && view().graph.selected == NodeKey{left, true} &&
       view().graph.has_children && selected() == members_before_inspect && doc.copy_scene().encode() == scene_before_inspect,
       "Inspecting a collapsed group opens its card and keeps the selected members exact");
 click(tab(size_t(Page::Selection)));
 click(selection_page_tile(true));
 click(item({second, false}), 0);
 check(selected() == std::vector<uint64_t>{first, reserve, second} && doc.frame().state->active_object == second,
       "The tray hand can add another row without losing membership across pages");
 const auto selected_set = selected();
 const auto project_before_isolation = doc.copy_scene().encode();
 const auto isolation = selection_control(SelectIsolate);
 aim(isolation); input.send(); pointer.trigger = 1; input.send();
 check(!view().selection_tray.isolated, "Pressing Isolate leaves editing authority unchanged until release");
 aim(item({second, false})); pointer.trigger = 0; input.send();
 check(!view().selection_tray.isolated, "Releasing away leaves isolation off");
 aim(isolation); input.send(); pointer.trigger = 1; input.send();
 pointer.aimValid = false; input.send(); pointer.trigger = 0; input.send();
 pointer.aimValid = true; input.send();
 check(!view().selection_tray.isolated, "Tracking loss cancels a held isolation choice");
 aim(isolation); input.send(); pointer.trigger = 1; input.send();
 doc.select_objects(std::array{second, first}, ObjectSelection::Replace);
 pointer.trigger = 0; input.send();
 check(!view().selection_tray.isolated && doc.frame().state->active_object == first,
       "A stale isolation gesture cannot lock the newer active mesh");
 doc.select_objects(selected_set, ObjectSelection::Replace);
 doc.configure_selection(true);
 click(isolation);
 check(view().selection_tray.isolated == second && doc.frame().state->held_object == second &&
       !doc.frame().state->selection_mode && selected() == selected_set,
       "Isolate keeps the selection and hands control from direct selection to editing the active mesh");
 check(doc.object_editable(second) && !doc.object_editable(first) && !info(doc, second).ghost &&
       info(doc, first).ghost && info(doc, first).visible && !info(doc, reserve).visible,
       "Only the isolated mesh is editable and other visible meshes remain ghosted");
 click(isolation);
 check(!view().selection_tray.isolated && !doc.frame().state->held_object && doc.object_editable(first) &&
       !info(doc, first).ghost && selected() == selected_set && doc.copy_scene().encode() == project_before_isolation &&
       !doc.frame().state->can_undo, "Ending isolation restores selection-based editing without a scene edit");
 doc.show_object_hierarchy(false);
 click(tab(size_t(Page::Nodes)));
 check(view().graph.selected == NodeKey{second, false} && view().graph.page == 1 &&
       selected() == std::vector<uint64_t>{first, reserve, second},
       "The second-page mesh opens on its graph page and keeps the full viewport selection");
 click(tab(size_t(Page::Selection)));
 click(item({reference, false}));
 check(!view().selection_tray.can_toggle_isolation, "A locked active mesh cannot start isolation");
 click(tab(size_t(Page::Nodes)));
 check(view().graph.selected == NodeKey{reference, false} && !view().graph.editable,
       "The locked reference opens on its read-only card");
 click(tab(size_t(Page::Selection)));
 click(selection_control(SelectMulti));
 click(item({second, false}));
 click(selection_control(SelectMulti));
 click(close_tab);
 doc.select_objects(std::array{first, reserve, second}, ObjectSelection::Replace);
 input.mount(1);
 input.mount(0);
 click(tab(size_t(Page::Nodes)));
 check(view().graph.selected == NodeKey{second, false} && selected() == std::vector<uint64_t>{first, reserve, second},
       "A selection changed while closed uses the newer active mesh when Nodes opens");
 click(tab(size_t(Page::Selection)));
 aim(item({reference, false})); input.send();
 pointer.trigger = 1; input.send();
 pointer.aimValid = false; input.send();
 pointer.trigger = 0; input.send();
 pointer.aimValid = true; input.send();
 check(selected() == std::vector<uint64_t>{first, reserve, second}, "Losing the pointing ray cancels the pending selection");
 aim(item({reference, false})); input.send();
 pointer.trigger = 1; input.send();
 doc.select_objects(std::array{first, second}, ObjectSelection::Replace);
 pointer.trigger = 0; input.send();
 check(selected() == std::vector<uint64_t>{first, second}, "A stale row cannot override a newer native selection");
 click(selection_control(SelectMulti));
 pointer.squeeze = 1;
 aim(item({second, false})); input.send();
 pointer.trigger = 1; input.send();
 pointer.squeeze = 0; pointer.trigger = 0; input.send();
 check(selected() == std::vector<uint64_t>{first}, "Grip and trigger toggles the row with the mode sampled on press");
 click(tab(size_t(Page::Nodes)));
 check(view().graph.selected == NodeKey{first, false}, "Removing an object hands off the remaining active mesh");
 click(tab(size_t(Page::Selection)));

 click(selection_control(SelectDirect));
 check(view().page == Page::Selection && doc.frame().state->selection_mode && !doc.frame().state->hierarchy_open,
       "Direct Select enables the shared picker and keeps the Selection tray mounted");
 check(doc.wait_mesh(), "The current immutable picking snapshot is available to the tray");
 const auto geometry = doc.frame().surface;
 const auto point = [&](uint64_t id, bool near = false) {
   const auto at = original.world_matrix(id).point({0, 0, 0});
   input.point(1, {float(at[0]), float(at[1]), float(at[2])}, near);
 };
 point(second); input.send();
 check(doc.frame().state->selection_hover[1] == second && info(doc, second).hovered && info(doc, second).ghost,
       "A ray past the tray highlights the unselected mesh without hiding it");
 pointer.trigger = 1; input.send();
 check(selected() == std::vector<uint64_t>{first}, "Pressing on a mesh previews the choice until release");
 aim(selection_control(SelectVisible)); input.send();
 point(second); input.send();
 pointer.trigger = 0; input.send();
 check(selected() == std::vector<uint64_t>{first}, "Crossing the tray cancels a scene press even if it returns before release");
 // A press on an inert part of the panel stays captured even after leaving it.
 aim(Tile{.48f, .445f, .04f, .008f}); input.send();
 pointer.trigger = 1; input.send();
 point(second); input.send();
 pointer.trigger = 0; input.send();
 check(selected() == std::vector<uint64_t>{first}, "A press that begins on the tray cannot leak into a scene selection");
 pointer.trigger = 1; input.send();
 pointer.aimValid = false; input.send();
 pointer.aimValid = true; input.send();
 pointer.trigger = 0; input.send();
 check(selected() == std::vector<uint64_t>{first}, "Reacquiring the ray while held cannot accept the interrupted selection");
 pointer.trigger = 1; input.send();
 doc.select_objects(std::array{first, reserve}, ObjectSelection::Replace);
 pointer.trigger = 0; input.send();
 check(selected() == std::vector<uint64_t>{first, reserve}, "An older scene press cannot replace a newer selection");
 input.click(1);
 check(selected() == std::vector<uint64_t>{second} && view().page == Page::Selection &&
       info(doc, first).ghost && info(doc, second).active && doc.frame().surface == geometry,
       "A fresh release selects the mesh and changes only the selection presentation");
 click(close_tab);
 input.mount(0);
 check(view().page == Page::Selection && doc.frame().state->selection_mode &&
       view().selection_tray.node_target && view().selection_tray.node_target->key == NodeKey{second, false},
       "Remount preserves Direct Select and its accepted scene pick");
 click(tab(size_t(Page::Nodes)));
 check(view().graph.selected == NodeKey{second, false} && view().graph.page == 1,
       "Nodes opens the mesh picked directly by the controller, including across pages");
 click(tab(size_t(Page::Selection)));
 point(first, true); pointer.squeeze = 1; input.send();
 pointer.trigger = 1; input.send();
 pointer.squeeze = 0; pointer.trigger = 0; input.send();
 check(selected() == std::vector<uint64_t>{second, first} && info(doc, first).active,
       "A grip-modified touch extends selection even if grip releases before the trigger");
 click(selection_control(SelectDirect));
 check(view().page == Page::Selection && !doc.frame().state->selection_mode &&
       selected() == std::vector<uint64_t>{second, first}, "Turning Direct Select off keeps the tray and selection");
 point(second); input.click(1);
 check(selected() == std::vector<uint64_t>{second, first} && !doc.frame().state->stroking,
       "With Direct Select off, an off-tray press cannot change the scene or selection");

 click(selection_control(SelectVisible));
 check(selected() == std::vector<uint64_t>{first, second, reference}, "Select visible skips hidden rows across the entire hierarchy");
 click(selection_control(SelectClear));
 check(selected().empty() && info(doc, first).ghost && info(doc, second).ghost,
       "Clear selection preserves the ghosting preference and keeps the tray open");
 check(!view().selection_tray.revealed_node, "A new scene selection clears the old graph focus marker");
 click(selection_control(SelectGhost));
 check(!doc.frame().state->selection_focus && !info(doc, first).ghost, "The ghosting control stays in the mounted tray");
 if (view().selection_tray.page) click(selection_page_tile(false));
 if (view().selection_tray.rows[row({left, true})].expanded)
   click(selection_disclosure_tile(row({left, true})));
 click(selection_control(SelectFloating));
 check(!doc.frame().state->workspace && doc.frame().state->hierarchy_open &&
       !doc.frame().state->hierarchy.front().expanded, "The floating hierarchy uses the same collapsed groups");
 auto unchanged = doc.copy_scene();
 unchanged.select(original.active().id);
 check(unchanged.encode() == original.encode() && !doc.frame().state->dirty && !doc.frame().state->can_undo,
       "The complete selection workflow leaves authored scene data and history intact");
 doc.finish_spatial();
}

void spatial_native_history() {
 using namespace spatial_workspace;
 Document doc;
 Volume field(.04f);
 field.begin_stroke();
 Brush seed;
 seed.radius = .237f;
 seed.blend = 0;
 field.stamp(seed);
 field.end_stroke();
 doc.replace(field.geometry_snapshot());
 const auto original = doc.copy_scene().encode();
 const auto stroke = [&](float x) {
   check(doc.wait_mesh(), "The current sculpt surface is ready for a detached gesture");
   const auto before = doc.frame().state->revision;
   NativeStrokeSample sample;
   sample.origin = {x, 0, 1};
   sample.direction = {0, 0, -1};
   sample.brush.tool = Tool::Carve;
   sample.brush.radius = .08f;
   sample.brush.blend = 0;
   check(doc.begin_native_stroke() && doc.sample_native_stroke(sample), "Detached sculpt gesture starts");
   doc.end_native_stroke();
   check(doc.wait_native_stroke() && doc.wait_mesh() && doc.frame().state->revision > before,
         "Detached sculpt gesture publishes its authored endpoint");
   return doc.copy_scene().encode();
 };
 const auto first = stroke(-.08f);
 const auto second = stroke(.08f);
 check(original != first && first != second, "The two accepted strokes have distinct geometry");

 Controller input(doc);
 const auto click = [&](Tile tile) {
   const auto state = doc.frame().state;
   check(bool(state->workspace), "The controller tray is mounted before pointing");
   const auto panel = state->workspace->panel;
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(tile.x + tile.width/2 - .5f) * .6f,
       (.5f - tile.y - tile.height/2) * .6f, .32f}), panel.orientation, 1};
   input.click(1);
 };
 const auto mount_history = [&] {
   auto &hand = input.f.hands[0];
   hand.tracked.squeeze = 1; input.send();
   hand.joystick = true; input.send();
   hand.tracked.squeeze = 0; hand.joystick = false; input.send();
   click(tab(3));
 };
 mount_history();
 check(doc.frame().state->workspace->previous_edit == Edit::Sculpt, "History identifies the detached sculpt edit");
 click(history_node(0));
 check(doc.copy_scene().encode() == first, "Controller Undo restores the first native stroke");
 click(history_node(0));
 check(doc.copy_scene().encode() == original, "A second controller Undo restores the original native object");

 doc.cancel_spatial_menu();
 input.send();
 const auto divergent = stroke(0);
 check(divergent != first && divergent != second && !doc.frame().state->can_redo,
       "A divergent detached sculpt gesture closes adjacent Redo");
 mount_history();
 click(history_branches_tab);
 const auto branches = doc.frame().state->workspace->history;
 check(branches.show_branches && branches.branch_count == 1 && branches.branches[0].states == 2,
       "The mounted History tray retains both former native endpoints");
 click(history_browse_tile(0));
 const auto browsed = doc.frame().state->workspace->history;
 check(browsed.count == 2 && browsed.cards[0].edit == Edit::Sculpt && browsed.cards[1].edit == Edit::Sculpt,
       "Both archived native endpoints retain their sculpt labels");
 click(history_card_tile(0));
 check(doc.copy_scene().encode() == first, "The tray restores the intermediate native endpoint exactly");
 click(history_node(0));
 check(doc.copy_scene().encode() == divergent, "Undo of branch restoration returns to the divergent sculpt exactly");
 click(history_branches_tab);
 click(history_branch_tile(0));
 check(doc.copy_scene().encode() == second, "The archived native tip restores exactly");
}

void spatial_history_selection(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "history-selection.dsculpt";
 const auto original = node_selection_scene(true);
 const auto first = original.objects()[0].id, second = original.objects()[1].id, reserve = original.objects()[2].id;
 original.save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "The spatial History selection fixture opens");
 Controller input(doc);
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 const auto selected = [&] { return doc.frame().state->selected_objects; };
 const auto aim = [&](Tile box) {
   const auto panel = view().panel;
   const auto u = box.x + box.width / 2, v = box.y + box.height / 2;
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(u-.5f)*.6f, (.5f-v)*.6f, .32f}),
                                 panel.orientation, 1};
 };
 const auto click = [&](Tile box) { aim(box); input.click(1); };
 const auto reveals_active = [&](uint64_t id, bool member) {
   const auto state = doc.frame().state;
   const auto &workspace = *state->workspace;
   const auto &tray = workspace.selection_tray;
   const auto rows = std::span(tray.rows).first(tray.count);
   return workspace.page == Page::Selection && state->active_object == id && tray.revealed_node &&
       tray.revealed_node->key == NodeKey{id, false} && std::ranges::any_of(rows, [&](const auto &row) {
         return row.id == id && !row.group && row.selected == member;
       });
 };
 auto &driver = input.f.hands[0];
 driver.tracked.squeeze = 1; input.send();
 driver.joystick = true; input.send();
 driver.joystick = false; driver.tracked.squeeze = 0; input.send();
 click(tab(size_t(Page::Nodes)));
 const auto origin_graph = view().graph;
 const auto origin_scene = doc.copy_scene().encode();
 click(tab(size_t(Page::History)));
 check(view().history.return_graph && view().history.return_graph->page == Page::Nodes,
       "History exposes its originating Nodes graph");
 aim(history_return_tile); input.send();
 input.f.hands[1].tracked.trigger = 1; input.send();
 check(view().history.press && view().history.press->hit == history_return_hit,
       "History Back waits for a release over the return tile");
 driver.tracked.valid = false; input.send();
 check(!doc.frame().state->workspace && doc.copy_scene().encode() == origin_scene,
       "Grip loss closes History without applying the held Back action");
 input.f.hands[1].tracked.trigger = 0; input.send();
 input.mount(1);
 check(view().owner == 1 && view().page == Page::History && view().history.return_graph && !view().history.press,
       "History remounts on the other hand with its return route and no held press");
 driver.tracked.valid = true; input.mount(0);
 click(history_return_tile);
 check(view().page == Page::Nodes && view().graph.selected == origin_graph.selected &&
       view().graph.children_of == origin_graph.children_of && view().graph.page == origin_graph.page &&
       doc.copy_scene().encode() == origin_scene, "A fresh Back gesture restores the original Nodes graph");
 click(graph_control(SelectObjects));
 const std::vector<uint64_t> pair{first, second};
 doc.select_objects(pair, ObjectSelection::Replace);
 const auto fork = doc.copy_scene().encode();
 click(node_actions_entry_tile);
 const auto duplicate = std::ranges::find(batch_node_actions, NodeAction::Duplicate);
 click(node_actions_tile(size_t(duplicate - batch_node_actions.begin())));
 check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(), "Both painted copies land in history");
 const auto copied = doc.copy_scene().encode();
 const auto copies = selected();
 check(copies.size() == 2 && doc.copy_scene().active().id == copies.back(), "Duplicate records the exact active copy");
 click(node_actions_back_tile);
 click(graph_control(ClearObjects));
 doc.focus_selection(false);
 doc.object_visibility(reserve, false);
 const auto tip = doc.copy_scene().encode();
 check(selected().empty() && view().graph.selecting && !doc.frame().state->selection_focus,
       "The abandoned tip has an explicitly empty selection with ghosting disabled");
 click(tab(size_t(Page::History)));
 check(view().history.cards[0].steps == -2 && displayed_history_card(doc, -2).selected_count == 2 &&
       displayed_history_card(doc, -1).selected_count == 0 && displayed_history_card(doc, 0).selected_count == 0,
       "History previews the restored batch selection, the adjacent empty selection and the empty current state");
 click(history_card_tile(0));
 check(doc.copy_scene().encode() == fork && selected() == pair, "The jump retains the native selection at the fork");
 check(displayed_history_card(doc, 1).selected_count == 2 && displayed_history_card(doc, 2).selected_count == 2,
       "Both Redo paths preview the batch selection carried through the later visibility edit");
 doc.select_objects(std::array{reserve, second}, ObjectSelection::Replace);
 doc.object_visibility(first, false);
 click(history_branches_tab);
 const auto abandoned_tip = view().history.branches[0].tip;
 check(view().history.branch_count == 1 && view().history.branches[0].states == 2 &&
       view().history.branches[0].selected_count == 0, "The archived tip reports an empty selection");
 click(history_browse_tile(0));
 check(view().history.cards[0].edit == Edit::DuplicateObject && view().history.cards[0].selected_count == 2 &&
       view().history.cards[1].selected_count == 0, "Browse distinguishes the two-copy checkpoint from the cleared tip");
 check(view().history.fork && view().history.fork->saved && view().history.fork->selected_count == pair.size(),
       "Browse reports the saved fork and its selection at the history jump");
 aim(history_fork_tile); input.send();
 input.f.hands[1].tracked.trigger = 1; input.send();
 const std::vector<uint64_t> divergent_selection{first, reserve};
 doc.select_objects(divergent_selection, ObjectSelection::Replace);
 const auto divergent = doc.copy_scene().encode();
 input.f.hands[1].tracked.trigger = 0; input.send();
 check(doc.copy_scene().encode() == divergent && selected() == divergent_selection,
       "Changing selection authority disarms the pressed fork");
 click(history_fork_tile);
 check(doc.copy_scene().encode() == fork && selected() == pair && doc.frame().state->selection_focus &&
       view().previous_edit == Edit::RestoreBranch, "Restore recovers the exact fork and selection with current ghosting");
 click(history_node(0));
 check(doc.copy_scene().encode() == divergent && selected() == divergent_selection,
       "Undo of a fork restore recovers the exact divergent scene and selection");
 click(history_branches_tab); click(history_browse_tile(0));
 click(history_card_tile(0));
 check(doc.copy_scene().encode() == copied && selected() == copies &&
       doc.frame().state->active_object == copies.back() && info(doc, first).ghost &&
       view().previous_edit == Edit::RestoreBranch, "Restore recovers the checkpoint geometry, paint, selection and ghosting");
 check(view().history.return_graph && view().history.return_graph->page == Page::Nodes,
       "Restoring another active object retains the route to Nodes");
 click(history_return_tile);
 check(view().page == Page::Nodes && view().graph.selected == NodeKey{copies.back(), false},
       "Back to Nodes follows the restored active copy");
 click(tab(size_t(Page::Selection)));
 check(view().selection_tray.page > 0 && reveals_active(copies.back(), true) && selected() == copies,
       "Selection opens at the restored editing row on a later page and retains both copies");
 click(selection_page_tile(false));
 const auto left_group = original.object(reserve).group;
 const auto earlier_page = view().selection_tray;
 const auto rows = std::span(earlier_page.rows).first(earlier_page.count);
 const auto left_row = std::ranges::find_if(rows, [&](const auto &row) { return row.group && row.id == left_group; });
 check(left_row != rows.end(), "The earlier hierarchy page exposes the other selected copy's group");
 click(selection_disclosure_tile(size_t(left_row - rows.begin())));
 const auto browsed = view().selection_tray;
 auto &pointer = input.f.hands[1].tracked;
 click(tab(size_t(Page::History)));
 check(view().history.return_graph && view().history.return_graph->page == Page::Selection,
       "History exposes its originating Selection page");
 aim(history_return_tile); input.send();
 pointer.trigger = 1; input.send();
 aim(history_node(1)); pointer.trigger = 0; input.send();
 check(view().page == Page::History && !view().history.press && doc.copy_scene().encode() == copied,
       "Releasing away from Back keeps History and leaves the scene exact");
 click(history_return_tile);
 check(view().page == Page::Selection && view().selection_tray.page == browsed.page &&
       view().selection_tray.revealed_node && browsed.revealed_node &&
       view().selection_tray.revealed_node->key == browsed.revealed_node->key && selected() == copies &&
       doc.frame().state->collapsed_groups == std::vector<uint64_t>{left_group},
       "Back restores the browsed hierarchy, reveal marker, and selection");
 click(tab(size_t(Page::Selection)));
 check(reveals_active(copies.back(), true) && selected() == copies && doc.copy_scene().encode() == copied &&
       doc.frame().state->collapsed_groups == std::vector<uint64_t>{left_group},
       "Show active returns to the restored row and leaves the other selected copy's group collapsed");
 pointer.aimValid = false; input.send();
 driver.undo = true; input.send(); driver.undo = false; input.send();
 check(doc.copy_scene().encode() == divergent && selected() == divergent_selection && reveals_active(reserve, true) &&
       doc.frame().state->collapsed_groups.empty(),
       "Controller Undo expands the restored editing object's branch while Selection stays mounted");
 driver.redo = true; input.send(); driver.redo = false; input.send();
 pointer.aimValid = true; input.send();
 check(doc.copy_scene().encode() == copied && selected() == copies && reveals_active(copies.back(), true),
       "Controller Redo updates the visible hierarchy row and keeps the restored multi-selection");
 click(tab(size_t(Page::Nodes)));
 check(view().graph.selected == NodeKey{copies.back(), false} && selected() == copies,
       "Nodes focuses the restored active copy without changing the restored multiselection");
 click(tab(size_t(Page::History)));
 click(history_node(0));
 check(doc.copy_scene().encode() == divergent && selected() == divergent_selection,
       "Undo of a restore recovers both members of the divergent selection");
 click(history_node(2));
 check(doc.copy_scene().encode() == copied && selected() == copies, "Redo restores both selected copies");
 doc.select_objects(divergent_selection, ObjectSelection::Replace);
 const auto before_empty_restore = doc.copy_scene().encode();
 click(history_branches_tab);
 const auto branch_list = view().history;
 const auto branches = std::span(branch_list.branches).first(branch_list.branch_count);
 const auto empty_branch = std::ranges::find(branches, abandoned_tip, &HistoryBranchCard::tip);
 check(empty_branch != branches.end(), "The branch with the cleared selection remains available");
 click(history_branch_tile(size_t(empty_branch - branches.begin())));
 check(doc.copy_scene().encode() == tip && selected().empty() && info(doc, copies.back()).ghost &&
       doc.frame().state->selection_focus && doc.frame().state->active_object == copies.back(),
       "An explicitly empty selection restores while retaining its active object and ghosting mode");
 click(tab(size_t(Page::Selection)));
 check(reveals_active(copies.back(), false) && selected().empty() && doc.copy_scene().encode() == tip,
       "The editing row is revealed even when History restores an empty selection");
 click(tab(size_t(Page::History)));
 check(displayed_history_card(doc, -1).selected_count == divergent_selection.size() &&
       displayed_history_card(doc, 0).selected_count == 0, "The live timeline distinguishes a branch restore from its earlier selection");
 click(history_node(0));
 check(doc.copy_scene().encode() == before_empty_restore && selected() == divergent_selection,
       "Undo restores the prior selection with its different active object");
 check(displayed_history_card(doc, 1).selected_count == 0, "Redo previews the archived state's explicitly empty selection");
 click(history_node(2));
 check(doc.copy_scene().encode() == tip && selected().empty(), "An empty selection round-trips through Undo and Redo");
 click(history_return_tile);
 check(reveals_active(copies.back(), false) && selected().empty(),
       "Back to Selection reveals the accepted History result without adding a selection");
 click(tab(size_t(Page::History)));
 doc.save_async(project).get();
 check(Scene::load(project).encode() == tip, "Ordered Save and cold Open preserve the accepted authored scene");
 doc.select_objects(copies, ObjectSelection::Replace);
 doc.object_visibility(reserve, true);
 const auto multi_tip = doc.copy_scene().encode();
 click(history_node(0));
 doc.select_objects(pair, ObjectSelection::Replace);
 doc.object_visibility(first, false);
 click(history_branches_tab);
 check(view().history.branches[0].states == 1 && view().history.branches[0].selected_count == 2,
       "A single-edit branch reports the selection held at its tip");
 click(history_branch_tile(0));
 check(doc.copy_scene().encode() == multi_tip && selected() == copies,
       "Direct branch restore returns both selected objects from the abandoned tip");
 doc.select_object(reserve);
 const auto before_add = doc.copy_scene().encode();
 const auto added = doc.add_object(false);
 doc.select_objects(std::array{copies.front(), added}, ObjectSelection::Replace);
 doc.focus_selection(false);
 click(history_node(1));
 check(displayed_history_card(doc, 0).selected_count == 2, "Current shows both live selected IDs");
 if (view().undo % history_page_size == 0) click(history_page_tile(false));
 check(displayed_history_card(doc, -1).selected_count == 1,
       "An adjacent Undo preview filters selected IDs absent from its destination scene");
 click(history_node(0));
 check(selected() == std::vector<uint64_t>{copies.front()} && doc.copy_scene().encode() == before_add,
       "The actual Undo retains only the selected object that still exists");

 Scene clay;
 const auto left = clay.active().id;
 clay.active().name = "Left clay";
 const auto right = clay.add("Right clay", Volume(.03f));
 doc.replace(std::move(clay));
 const auto stroke = [&](uint64_t object) {
   doc.select_object(object);
   check(doc.begin_desktop(), "The selection preview fixture begins a detached clay stroke");
   Brush brush;
   brush.radius = .12f;
   doc.stamp_desktop(brush);
   doc.end_desktop();
   check(doc.wait_mesh(), "The detached clay stroke has published");
 };
 stroke(left); stroke(right);
 doc.select_objects(std::array{left, right}, ObjectSelection::Replace);
 input.send(); input.send();
 driver.tracked.squeeze = 1; input.send();
 driver.joystick = true; input.send();
 driver.joystick = false; driver.tracked.squeeze = 0; input.send();
 click(tab(size_t(Page::History)));
 check(displayed_history_card(doc, -1).selected_count == 2 &&
       displayed_history_card(doc, -2).selected_count == 1 && displayed_history_card(doc, -2).target.object == "Left clay",
       "The distant detached stroke previews the single object made active by the jump");
 click(history_card_tile(0));
 check(selected() == std::vector<uint64_t>{left} && displayed_history_card(doc, 2).selected_count == 1 &&
       displayed_history_card(doc, 2).target.object == "Right clay",
       "Undo and the next Redo preview follow the stroke objects without borrowing the live selection");
 click(history_card_tile(2));
 check(selected() == std::vector<uint64_t>{right}, "A Redo jump reactivates the exact object shown in its preview");
 doc.finish_spatial();
}

void spatial_batch_node_actions(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "node-batch-actions.dsculpt";
 auto original = node_selection_scene(true);
 const auto first = original.objects()[0].id, second = original.objects()[1].id;
 const auto reserve = original.objects()[2].id, locked = original.objects()[3].id;
 original.object(first).visible = false;
 original.save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "The mixed-affine batch fixture opens");
 Controller input(doc);
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 size_t pointing = 1;
 const auto mount = [&](size_t owner) { input.mount(owner); pointing = 1 - owner; };
 const auto click = [&](Tile box) {
   input.aim_tray(pointing, box);
   input.click(pointing);
 };
 const auto choose = [&](NodeAction kind) {
   const auto at = std::ranges::find(batch_node_actions, kind);
   click(node_actions_tile(size_t(at - batch_node_actions.begin())));
 };
 const auto selected = [&] { return doc.frame().state->selected_objects; };
 const auto ready = [&](NodeAction kind) { return view().node_actions.enabled[size_t(kind)]; };
 mount(0);
 click(tab(size_t(Page::Nodes)));
 click(graph_control(SelectObjects));
 const std::vector<uint64_t> pair{first, second};
 doc.select_objects(pair, ObjectSelection::Replace);
 const auto before_show = doc.copy_scene();
 click(node_actions_entry_tile);
 check(view().page == Page::NodeActions && view().node_actions.selection == pair &&
       ready(NodeAction::Show) && ready(NodeAction::Visibility) && !ready(NodeAction::Duplicate),
       "Mixed visibility offers Hide and Show while blocking structural edits");
 choose(NodeAction::Show);
 check(doc.copy_scene().object(first).visible && doc.copy_scene().object(second).visible &&
       selected() == pair && view().previous_edit == Edit::ObjectVisibility,
       "Show changes the exact shared selection in one history entry");
 choose(NodeAction::Visibility);
 check(!doc.copy_scene().object(first).visible && !doc.copy_scene().object(second).visible &&
       doc.copy_scene().object(reserve).visible && selected() == pair,
       "Hide retains native selection and preserves unselected objects");
 choose(NodeAction::Show);
 choose(NodeAction::Lock);
 check(doc.copy_scene().object(first).locked && doc.copy_scene().object(second).locked &&
       !ready(NodeAction::Delete) && !ready(NodeAction::Duplicate) && view().previous_edit == Edit::ObjectLock,
       "Lock affects both selected objects and guards the structural actions");
 choose(NodeAction::Unlock);
 const auto before_copy = doc.copy_scene();
 choose(NodeAction::Delete);
 check(view().node_actions.review == NodeAction::Delete && doc.copy_scene().encode() == before_copy.encode(),
       "Delete stages a confirmation for the whole selection");
 click(asset_tray_cancel_tile);
 check(!view().node_actions.review && doc.copy_scene().encode() == before_copy.encode(),
       "Cancel preserves the scene and both memberships");
 choose(NodeAction::Delete);
 doc.select_objects(std::array{first, locked}, ObjectSelection::Replace);
 click(node_actions_confirm_tile);
 check(view().page == Page::Nodes && doc.copy_scene().objects().size() == 4,
       "Changing the shared selection disarms a pending Delete");
 click(node_actions_entry_tile);
 check(ready(NodeAction::Unlock) && !ready(NodeAction::Delete) && !ready(NodeAction::Duplicate),
       "One read-only member blocks structural changes to the complete set");
 doc.select_objects(pair, ObjectSelection::Replace);
 const auto source = doc.copy_scene();
 check(before_show.object(first).painted->encode() == source.object(first).painted->encode(),
       "Batch visibility and lock edits preserve the authored paint");
 click(node_actions_entry_tile);
 {
   HoldAuthoringWorker hold(AuthoringWork::DuplicateObjects);
   choose(NodeAction::Duplicate); hold.wait_for_worker();
   const auto work = view().node_actions.work.lock();
   click(close_tab); mount(1);
   check(view().owner == 1 && view().node_actions.busy && view().node_actions.work.lock() == work &&
         view().node_actions.selection == pair && doc.copy_scene().encode() == source.encode(),
         "Remount preserves both source objects and the same Duplicate worker");
   click(close_tab);
 }
 check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty() && !doc.frame().state->workspace,
       "The duplicate worker publishes both copies with the tray closed");
 mount(0);
 const auto copied = doc.copy_scene();
 const auto copies = selected();
 check(copies.size() == 2 && copies[0] != first && copies[1] != second && copied.objects().size() == 6 &&
       copied.active().id == copies[1] && view().page == Page::Nodes && view().graph.selected == NodeKey{copies[1], false} &&
       view().previous_edit == Edit::DuplicateObject,
       "The copied set receives shared selection, active focus and one Duplicate entry");
 const auto offset = affine_similarity({{.6f, 0, 0}, {}, 1});
 for (size_t i = 0; i < pair.size(); ++i) {
   const auto &prior = source.object(pair[i]);
   const auto &copy = copied.object(copies[i]);
   const auto expected = offset * source.world_matrix(pair[i]);
   const auto actual = copied.world_matrix(copies[i]);
   check(copy.group == prior.group && copy.name == prior.name + " copy" &&
         copy.painted->encode() == prior.painted->encode() &&
         std::ranges::equal(expected.matrix(), actual.matrix(), [](double a, double b) { return std::abs(a-b) < 2e-5; }),
         "A duplicate preserves its paint, group, world basis and shared offset");
 }
 click(node_actions_entry_tile);
 check(view().node_actions.selection == copies, "The reopened management actions use the copied batch");
 choose(NodeAction::Delete);
 {
   HoldAuthoringWorker hold(AuthoringWork::DeleteObjects);
   click(node_actions_confirm_tile); hold.wait_for_worker();
   const auto work = view().node_actions.work.lock();
   click(close_tab); mount(1);
   check(view().owner == 1 && view().node_actions.busy && view().node_actions.work.lock() == work &&
         view().node_actions.selection == copies && selected() == copies,
         "Remount preserves the exact batch and its Delete worker");
   click(asset_tray_save_tile);
   click(close_tab);
 }
 check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty() && !doc.frame().state->workspace,
       "Batch Delete completes through the file worker with the tray closed");
 mount(0);
 const auto deleted = doc.copy_scene();
 check(deleted.objects().size() == 4 && selected() == std::vector<uint64_t>{first} &&
       deleted.active().id == first && view().page == Page::Nodes && view().graph.selected == NodeKey{first, false} &&
       view().previous_edit == Edit::DeleteObject,
       "Delete removes both copies and returns to a surviving active node");
 doc.save_async(directory / "ordered-batch-delete.dsculpt").get();
 check(Scene::load(project).encode() == deleted.encode(), "The remounted Save persists the accepted batch Delete");
 check(doc.undo() && selected() == copies && doc.copy_scene().encode() == copied.encode() &&
       doc.undo() && selected() == pair && doc.copy_scene().encode() == source.encode() &&
       doc.redo() && selected() == copies && doc.copy_scene().encode() == copied.encode() &&
       doc.redo() && selected() == std::vector<uint64_t>{first} && doc.copy_scene().encode() == deleted.encode(),
       "Undo and Redo restore the exact scene, active object and native selection for both operations");
 doc.finish_spatial();
}

void spatial_node_selection(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "node-selection.dsculpt";
 const auto original = node_selection_scene(true);
 const auto first = original.objects()[0].id, second = original.objects()[1].id, reserve = original.objects()[2].id;
 const auto locked = original.objects()[3].id;
 const auto left = original.groups()[0].id, destination = original.groups()[1].id;
 original.save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "A mixed-affine project with objects on a second graph page opens");
 Controller input(doc);
 const auto graph = [&] { return doc.frame().state->workspace->graph; };
 const auto aim = [&](Tile box) {
   const auto panel = doc.frame().state->workspace->panel;
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(box.x + box.width/2 - .5f) * .6f,
       (.5f - box.y - box.height/2) * .6f, .35f}), panel.orientation, 1};
 };
 const auto click = [&](Tile box) { aim(box); input.click(1); };
 const auto action = [&](int id) { click(graph_control(id)); };
 const auto tile_for = [&](NodeKey key) {
   const auto view = graph();
   const auto at = std::ranges::find(view.nodes, key, &Node::key);
   if (at == view.nodes.end()) throw std::runtime_error("Expected a visible node for selection");
   return node_tile(view, *at);
 };
 const auto selected = [&](std::initializer_list<uint64_t> ids) {
   const auto state = doc.frame().state;
   const auto &objects = state->selected_objects;
   return objects.size() == ids.size() &&
       std::ranges::all_of(ids, [&](uint64_t id) { return std::ranges::find(objects, id) != objects.end(); });
 };
 const auto matrix_close = [](const AffineTransform &a, const AffineTransform &b) {
   for (size_t i = 0; i < 16; ++i)
     if (std::abs(a.matrix()[i] - b.matrix()[i]) > 2e-5) return false;
   return true;
 };
 const auto same_pair = [&](const Scene &before, const Scene &after, AffineTransform delta = {}) {
   return matrix_close(after.world_matrix(first), delta * before.world_matrix(first)) &&
          matrix_close(after.world_matrix(second), delta * before.world_matrix(second));
 };
 const auto center = [&](const Scene &scene) {
   const auto a = scene.world_matrix(first).point({}), b = scene.world_matrix(second).point({});
   return ob::Vec3{float((a[0]+b[0])*.5), float((a[1]+b[1])*.5), float((a[2]+b[2])*.5)};
 };
 const auto about = [](ob::Vec3 pivot, ob::Quat turn, float scale = 1.f) {
   return affine_similarity({pivot - ob::rotate(turn, pivot * scale), turn, scale});
 };
 const auto begin = [&] {
   aim(graph_control(DragTransform));
   input.f.hands[1].tracked.trigger = 1; input.send();
 };
 const auto release = [&] { input.f.hands[1].tracked.trigger = 0; input.send(); };
 const auto displayed = [&](uint64_t id) {
   const auto state = doc.frame().state;
   const auto object = std::ranges::find(state->objects, id, &ObjectInfo::id);
   if (object == state->objects.end()) throw std::runtime_error("Expected an object in the draw snapshot");
   return object->affine_world ? *object->affine_world : affine_similarity(object->world_transform);
 };
 auto &driver = input.f.hands[0];
 auto &pointer = input.f.hands[1].tracked;
 driver.tracked.grip.position = {-.2f, 1.4f, -.5f};
 pointer.grip.position = {.2f, 1.4f, -.5f};
 const auto mount = [&](size_t owner) {
   auto &hand = input.f.hands[owner];
   hand.tracked.squeeze = 1; input.send();
   hand.joystick = true; input.send();
   hand.joystick = false; hand.tracked.squeeze = 0; input.send();
   check(doc.frame().state->workspace && doc.frame().state->workspace->owner == owner,
         "Nodes mounts on the chosen controller");
 };
 mount(0);
 click(tab(size_t(Page::Nodes)));
 click(tile_for({locked, false}));
 check(!graph().can_activate && doc.frame().state->active_object == first,
       "A locked card stays available for inspection with its activation disabled");
 click(tile_for({second, false}));
 check(graph().can_activate && doc.frame().state->active_object == first,
       "Inspecting the second card leaves the first object active");
 aim(graph_control(MakeActive)); pointer.trigger = 1; input.send();
 check(graph().card_press && doc.copy_scene().encode() == original.encode(),
       "Pressing Make active waits for release before changing the active object");
 aim(tile_for({reserve, false})); release();
 check(!graph().card_press && doc.copy_scene().encode() == original.encode(),
       "Releasing away leaves the scene and active object exact");
 aim(graph_control(MakeActive)); pointer.trigger = 1; input.send();
 pointer.aimValid = false; input.send();
 pointer.aimValid = true; release();
 check(!graph().card_press && doc.frame().state->active_object == first,
       "Losing the pointing ray cancels a held activation");
 aim(graph_control(MakeActive)); pointer.trigger = 1; input.send();
 doc.select_object(reserve);
 doc.select_object(first);
 release();
 check(!graph().card_press && doc.copy_scene().encode() == original.encode(),
       "Changing the active object and returning still cancels the previous press");
 aim(graph_control(MakeActive)); pointer.trigger = 1; input.send();
 doc.select_objects(std::array{reserve, first}, ObjectSelection::Replace);
 release();
 check(!graph().card_press && selected({first, reserve}) && doc.frame().state->active_object == first,
       "Changing selection authority cancels a held activation");
 action(MakeActive);
 auto activated = original;
 activated.select(second);
 check(graph().selected == NodeKey{second, false} && !graph().can_activate && graph().page == 1 &&
       selected({first, second, reserve}) && doc.copy_scene().encode() == activated.encode() &&
       !doc.frame().state->can_undo,
       "Make active brings the inspected object into the native selection without changing other members or history");
 doc.select_objects(std::span<const uint64_t>(&first, 1));
 click(tile_for({first, false}));
 action(SelectObjects);
 check(graph().selecting && graph().page == 1 && selected({first}) && info(doc,second).ghost,
       "Select objects begins with the native active object and ghosts other meshes");
 const auto driver_before = driver.tracked;
 const auto pointer_before = pointer;
 const auto point_at = [&](size_t hand, uint64_t id, bool near) {
   const auto at = original.world_matrix(id).point({});
   input.point(hand, {float(at[0]), float(at[1]), float(at[2])}, near);
 };
 action(PageBack);
 check(graph().page == 0, "The Nodes tray is browsing the page before the mesh cards");
 driver.tracked.grip.position.x = -.8f; input.send();
 point_at(1, second, false); input.send();
 check(doc.frame().state->selection_hover[1] == second && info(doc,second).hovered &&
       info(doc,second).ghost && selected({first}),
       "A ray from Nodes highlights the ghosted mesh even when its card is on another page");
 pointer.trigger = 1; input.send();
 check(doc.frame().state->workspace->selection_tray.press && selected({first}),
       "A held scene pick stages selection without changing membership");
 aim(graph_control(PageForward)); release();
 check(graph().page == 0 && selected({first}) && !doc.frame().state->can_undo,
       "Releasing on Nodes cancels the scene pick and does not activate the control beneath it");
 point_at(1, second, true); input.send(); pointer.trigger = 1; input.send();
 pointer.aimValid = false; input.send(); pointer.aimValid = true; release();
 check(selected({first}) && !doc.frame().state->workspace->selection_tray.press,
       "Losing tracking cancels a held scene pick and release does not rearm it");
 point_at(1, second, false); input.click(1);
 check(graph().selecting && graph().page == 1 && graph().selected == NodeKey{second, false} &&
       selected({first, second}) && doc.frame().state->active_object == second && !info(doc,second).ghost &&
       !doc.frame().state->can_undo,
       "A confirmed ray pick adds the mesh and reveals its card without leaving Nodes or inserting a history edit");
 mount(1);
 point_at(0, first, true); input.click(0);
 check(selected({second}) && info(doc,first).ghost && doc.frame().state->active_object == second,
       "Touching a selected mesh with the other controller toggles it out of the batch");
 mount(0);
 input.point(1, {3, 0, 0}, false); input.click(1);
 check(selected({second}), "Pointing at empty space keeps the Nodes selection intact");
 action(SelectObjects);
 point_at(1, first, true); input.click(1);
 check(!graph().selecting && selected({second}) && !doc.frame().state->can_undo,
       "The existing Nodes toggle ends direct picking");
 driver.tracked = driver_before; pointer = pointer_before; input.send();
 doc.select_objects(std::span<const uint64_t>(&first, 1));
 click(tile_for({first, false})); action(SelectObjects);
 aim(tile_for({second, false})); pointer.trigger = 1; input.send();
 aim(tile_for({reserve, false})); release();
 check(selected({first}) && !doc.frame().state->can_undo,
       "Releasing over a different card leaves native selection and history exact");
 action(PageBack);
 const auto front = graph();
 const auto branch = std::ranges::find(front.nodes, NodeKey{left, true}, &Node::key);
 check(branch != front.nodes.end() && branch->membership == NodeMembership::Partial,
       "A group card indicates that some of its descendants are selected");
 click(tile_for({left, true}));
 check(selected({first, reserve}), "The group card extends selection to its full subtree");
 click(tile_for({left, true}));
 check(selected({}), "Toggling a fully selected group clears its descendants together");
 action(PageForward);
 click(tile_for({first, false})); click(tile_for({second, false}));
 check(selected({first, second}) && doc.frame().state->active_object == second &&
       !info(doc,first).ghost && !info(doc,second).ghost && info(doc,reserve).ghost,
       "Object cards build the same selection and active editing target used in the scene");
 click(tile_for({locked, false}));
 check(selected({first, second, locked}) && !graph().editable && !graph().can_add_group,
       "A read-only member disables transforms and grouping for the whole selection");
 click(tile_for({locked, false}));
 const auto before_group = doc.copy_scene();
 action(AddGroup);
 const auto grouped = doc.copy_scene();
 const auto new_group = grouped.object(first).group;
 check(grouped.groups().size() == original.groups().size() + 1 && new_group == grouped.object(second).group &&
       grouped.object(reserve).group == original.object(reserve).group &&
       same_pair(before_group, grouped) && doc.frame().state->workspace->previous_edit == Edit::GroupSelection,
       "Group selected preserves both world placements and leaves nonmembers in their original group");
 check(doc.undo() && doc.copy_scene().encode() == before_group.encode() &&
       doc.redo() && doc.copy_scene().encode() == grouped.encode() && selected({first, second}),
       "Grouping remains one exact document edit with the native selection retained");
 action(XUp);
 const auto moved = doc.copy_scene();
 check(same_pair(grouped, moved, affine_similarity({{.05f, 0, 0}, {}, 1})),
       "A move step offsets both world transforms by 5 cm");
 action(RotateMode);
 action(ZUp);
 const auto rotated = doc.copy_scene();
 const auto half = std::numbers::pi_v<float> / 24.f;
 check(same_pair(moved, rotated, about(center(moved), {0, 0, std::sin(half), std::cos(half)})),
       "The rotation step turns both objects around their common center and retains shear");
 action(ScaleMode);
 begin();
 pointer.grip.position.x += .2f;
 input.send();
 const auto scale = about(center(rotated), {}, 1.5f);
 check(graph().drag && graph().drag->selection.size() == 2 &&
       matrix_close(displayed(first), scale * rotated.world_matrix(first)) &&
       matrix_close(displayed(second), scale * rotated.world_matrix(second)) &&
       doc.copy_scene().encode() == rotated.encode(),
       "Two-hand scale previews the whole selection without changing the saved scene");
 release();
 const auto scaled = doc.copy_scene();
 check(same_pair(rotated, scaled, scale) && doc.frame().state->workspace->previous_edit == Edit::Scale &&
       doc.undo() && doc.copy_scene().encode() == rotated.encode() &&
       doc.redo() && doc.copy_scene().encode() == scaled.encode(),
       "Releasing the scale gesture commits one exact, reversible batch edit");
 action(MoveMode);
 begin();
 pointer.grip.position.y += .10f;
 input.send();
 pointer.valid = false; input.send();
 pointer.valid = true; release();
 check(!graph().drag && doc.copy_scene().encode() == scaled.encode(),
       "Tracking loss clears the selection preview without moving either object");
 action(Parent);
 check(graph().link.has_value(), "Connect parent opens the group targets for the batch");
 while (graph().page) action(PageBack);
 aim(tile_for({destination, true})); pointer.trigger = 1; input.send();
 check(graph().card_press && doc.copy_scene().encode() == scaled.encode(), "A held destination makes no batch edit");
 aim(tile_for({left, true})); release();
 check(!graph().card_press && graph().link && doc.copy_scene().encode() == scaled.encode(),
       "An off-target release keeps the exact batch selection and placement");
 const auto members = doc.frame().state->selected_objects;
 const auto destination_page = graph().page;
 click(close_tab); input.mount(1);
 check(graph().link && graph().link->selection == members && graph().page == destination_page &&
       selected({first, second}) && doc.copy_scene().encode() == scaled.encode(),
       "The other controller reopens parent picking for the exact selected batch");
 input.mount(0);
 click(tile_for({destination, true}));
 const auto reparented = doc.copy_scene();
 check(reparented.object(first).group == destination && reparented.object(second).group == destination &&
       same_pair(scaled, reparented) && reparented.object(locked).locked &&
       reparented.object(first).painted->encode() == original.object(first).painted->encode() &&
       reparented.object(second).painted->encode() == original.object(second).painted->encode(),
       "Batch reparenting preserves both world placements, paint, and unrelated locks");
 check(doc.undo() && doc.copy_scene().encode() == scaled.encode() &&
       doc.redo() && doc.copy_scene().encode() == reparented.encode(),
       "Batch reparenting is exactly reversible as one history entry");
 action(ClearObjects);
 check(selected({}) && graph().selection_count == 0 && !graph().editable,
       "Clear selection disables the batch controls");
 click(tab(size_t(Page::Functions))); click(slot(2));
 for (size_t i = 0; i < 1000 && doc.frame().state->dirty; ++i)
   std::this_thread::sleep_for(std::chrono::milliseconds(10));
 check(!doc.frame().state->dirty && Scene::load(project).encode() == reparented.encode(),
       "Saving from the tray retains the exact accepted batch edits");

 auto limited = original;
 auto &edge = limited.object(second);
 edge.group = 0;
 edge.transform.position = {99.99f, 0, 0};
 edge.transform.scale = .05f;
 doc.replace(std::move(limited));
 input.send(); input.send();
 driver.tracked.squeeze = 1; input.send();
 driver.joystick = true; input.send();
 driver.joystick = false; driver.tracked.squeeze = 0; input.send();
 click(tab(size_t(Page::Nodes)));
 action(SelectObjects);
 click(tile_for({second, false}));
 const auto before_limit = doc.copy_scene().encode();
 action(XUp);
 check(selected({first, second}) && doc.copy_scene().encode() == before_limit && !doc.frame().state->can_undo &&
       graph().notice == "The selection would exceed the placement limits.",
       "One out-of-range placement rejects the entire batch before history publication");
 action(Parent);
 check(graph().link.has_value(), "The valid selection can still open parent targets after a rejected step");
 click(close_tab);
 doc.select_objects(std::span<const uint64_t>(&first, 1));
 input.mount(0);
 check(!graph().link && selected({first}),
       "Changing the shared selection while closed invalidates the batch parent choice");
 doc.finish_spatial();
}

void node_drags(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 Document doc;
 const auto original = node_scene();
 const auto body = original.active().id;
 const auto group = original.groups().front().id;
 const auto reference = original.objects()[2].id;
 doc.replace(original);
 check(doc.wait_mesh(), "The accepted scene is ready before direct node manipulation");
 Controller input(doc);
 const auto pose = [&](float left, float right) {
   input.f.hands[0].tracked.grip = {{left, 1.4f, -.5f}, {}, 1};
   input.f.hands[1].tracked.grip = {{right, 1.4f, -.5f}, {}, 1};
 };
 pose(-.2f, .2f);
 const auto aim = [&](Tile box) {
   const auto state = doc.frame().state;
   const auto &panel = state->workspace->panel;
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(box.x + box.width/2 - .5f) * .6f,
       (.5f - box.y - box.height/2) * .6f, .35f}), panel.orientation, 1};
 };
 const auto click = [&](Tile box) { aim(box); input.click(1); };
 const auto enable = [&] {
   auto &hand = input.f.hands[0];
   hand.tracked.squeeze = 1; input.send();
   hand.joystick = true; input.send();
   hand.joystick = false; hand.tracked.squeeze = 0; input.send();
   click(tab(4));
 };
 const auto select_node = [&](NodeKey key) {
   const auto state = doc.frame().state;
   const auto &graph = state->workspace->graph;
   const auto selected = std::ranges::find(graph.nodes, key, &Node::key);
   if (selected == graph.nodes.end()) throw std::runtime_error("Expected a visible node for direct manipulation");
   click(node_tile(graph, *selected));
 };
 const auto begin = [&] {
   aim(graph_control(DragTransform));
   input.f.hands[1].tracked.trigger = 1; input.send();
 };
 const auto release = [&] { input.f.hands[1].tracked.trigger = 0; input.send(); };
 const auto matrix_close = [](const AffineTransform &a, const AffineTransform &b) {
   for (size_t i = 0; i < 16; ++i) if (std::abs(a.matrix()[i] - b.matrix()[i]) > 2e-6) return false;
   return true;
 };
 const auto displayed = [&](uint64_t id) {
   const auto state = doc.frame().state;
   const auto object = std::ranges::find(state->objects, id, &ObjectInfo::id);
   if (object == state->objects.end()) throw std::runtime_error("Expected object placement in the draw snapshot");
   return object->affine_world ? *object->affine_world : affine_similarity(object->world_transform);
 };
 const auto about = [](ob::Vec3 pivot, ob::Quat turn, float scale = 1.f) {
   return affine_similarity({pivot - ob::rotate(turn, pivot * scale), turn, scale});
 };
 const auto pivot_of = [](const AffineTransform &matrix) {
   const auto point = matrix.point({});
   return ob::Vec3{float(point[0]), float(point[1]), float(point[2])};
 };

 enable();
 const auto before_drag = doc.frame();
 begin(); release();
 check(doc.frame().state->revision == before_drag.state->revision && !doc.frame().state->can_undo,
       "A press and release without controller motion creates no edit");
 const ob::Vec3 motion{.12f, .05f, -.06f};
 begin();
 input.f.hands[1].tracked.grip.position = input.f.hands[1].tracked.grip.position + motion;
 input.send();
 const auto moved_world = affine_similarity({motion, {}, 1}) * original.world_matrix(body);
 check(doc.frame().state->workspace->graph.drag && matrix_close(displayed(body), moved_world) &&
       doc.frame().surface == before_drag.surface && doc.frame().state->revision == before_drag.state->revision,
       "Tracked motion previews world translation through the existing draw snapshot");
 check(matrix_close(displayed(reference), original.world_matrix(reference)), "The unrelated locked object stays in place");
 const auto staged_save = directory / "during-drag.dsculpt";
 doc.save_async(staged_save).get();
 check(Scene::load(staged_save).encode() == original.encode(), "Ordered Save during a drag writes the accepted scene exactly");
 release();
 const auto moved = doc.copy_scene();
 check(doc.wait_mesh() && matrix_close(moved.world_matrix(body), moved_world) &&
       doc.frame().state->revision == before_drag.state->revision + 1,
       "Releasing applies one translation through the rotated and scaled parent");

 click(graph_control(RotateMode));
 begin();
 const ob::Quat turn{0, .25881905f, 0, .96592583f};
 input.f.hands[1].tracked.grip.orientation = turn;
 input.send();
 const auto rotated_world = about(pivot_of(moved_world), turn) * moved_world;
 check(matrix_close(displayed(body), rotated_world) && doc.copy_scene().encode() == moved.encode(),
       "Controller rotation previews a rigid turn about the node's origin");
 release();
 const auto rotated = doc.copy_scene();
 check(matrix_close(rotated.world_matrix(body), rotated_world) &&
       rotated.object(body).transform.scale == moved.object(body).transform.scale &&
       ob::length(rotated.object(body).transform.position - moved.object(body).transform.position) == 0,
       "Releasing rotation preserves the editable local translation and scale exactly");

 pose(-.2f, .2f); input.send();
 select_node({group, true});
 click(graph_control(ScaleMode));
 begin();
 input.f.hands[0].tracked.grip.position.x = -.4f;
 input.send();
 const auto scale = about(rotated.group(group).transform.position, {}, 1.5f);
 const auto hair = rotated.objects()[1].id;
 check(matrix_close(displayed(body), scale * rotated.world_matrix(body)) &&
       matrix_close(displayed(hair), scale * rotated.world_matrix(hair)) &&
       matrix_close(displayed(reference), rotated.world_matrix(reference)),
       "Two-controller scaling previews all descendants and leaves other branches unchanged");
 release();
 const auto scaled = doc.copy_scene();
 check(matrix_close(scaled.world_matrix(body), scale * rotated.world_matrix(body)) &&
       std::abs(scaled.group(group).transform.scale - rotated.group(group).transform.scale * 1.5f) < 1e-6f &&
       scaled.object(body).painted->encode() == original.object(body).painted->encode(),
       "Group scaling commits one hierarchy edit with exact retained paint");
 const auto finished = directory / "direct-transforms.dsculpt";
 doc.save_async(finished).get();
 check(Scene::load(finished).encode() == scaled.encode(), "Cold Open preserves the accepted controller transforms");

 click(tab(3));
 for (int step = 0; step < 3; ++step) click(history_node(0));
 check(doc.copy_scene().encode() == original.encode(), "Three history steps undo all three controller transforms exactly");
 for (int step = 0; step < 3; ++step) click(history_node(2));
 check(doc.copy_scene().encode() == scaled.encode(), "Three history steps redo the exact accepted result");
 click(tab(4)); click(graph_control(MoveMode));
 begin();
 input.f.hands[1].tracked.grip.position.x += .05f; input.send();
 input.f.hands[0].undo = true; input.send(); input.send();
 input.f.hands[0].undo = false; input.send(); release();
 check(!doc.frame().state->workspace->graph.drag && doc.copy_scene().encode() == scaled.encode() &&
       matrix_close(displayed(body), scaled.world_matrix(body)),
       "Controller Undo cancels only the held transform and keeps the accepted placement");
 begin();
 input.f.hands[1].tracked.grip.position.x += .05f; input.send();
 input.f.hands[1].tracked.valid = false; input.send(); release();
 check(doc.copy_scene().encode() == scaled.encode() && matrix_close(displayed(body), scaled.world_matrix(body)),
       "Pointer tracking loss removes the preview and preserves the accepted scene");
 input.f.hands[1].tracked.valid = true; input.send();
 begin(); input.f.hands[1].tracked.grip.position.x += .05f; input.send();
 doc.object_visibility(reference, false);
 release();
 check(!doc.copy_scene().object(reference).visible &&
       matrix_close(doc.copy_scene().world_matrix(body), scaled.world_matrix(body)) &&
       matrix_close(displayed(body), scaled.world_matrix(body)),
       "A newer authority cancels the draft without overwriting the newer scene");
 check(doc.undo() && doc.copy_scene().encode() == scaled.encode(),
       "Only the intervening visibility edit entered history");
 begin(); input.f.hands[1].tracked.grip.position.x += .05f; input.send();
 doc.rebase_space(CanvasTransform{}); release();
 check(!doc.frame().state->workspace && doc.copy_scene().encode() == scaled.encode(),
       "A reference-space change cancels a held transform");
 input.send(); enable();
 select_node({reference, false});
 begin();
 check(!doc.frame().state->workspace->graph.drag, "Locked nodes cannot acquire the transform gesture");
 release();

 auto affine = original;
 affine.active().affine_edit = std::make_shared<const NativeAffineEdit>(
     AffineTransform(std::array<double, 16>{-1, 0, 0, 0, .23, 1.3, 0, 0, .09, .12, .8, 0, .1, -.2, .15, 1}));
 const auto affine_world = affine.world_matrix(body);
 doc.replace(affine);
 check(doc.wait_mesh(), "The reflected affine placement is ready");
 pose(-.2f, .2f); input.send(); input.send();
 enable(); click(graph_control(RotateMode)); begin();
 input.f.hands[1].tracked.grip.orientation = turn; input.send();
 const auto expected = about(pivot_of(affine_world), turn) * affine_world;
 check(matrix_close(displayed(body), expected) && doc.copy_scene().encode() == affine.encode(),
       "The exact shear and reflection follow the controller's rigid rotation in the preview");
 release();
 const auto turned_affine = doc.copy_scene();
 check(matrix_close(turned_affine.world_matrix(body), expected) &&
       turned_affine.world_matrix(body).orientation() == AffineOrientation::Reversing &&
       turned_affine.active().painted->encode() == affine.active().painted->encode(),
       "The committed affine placement retains the reflected shear and original paint");
 check(doc.undo() && doc.copy_scene().encode() == affine.encode(), "The affine gesture undoes to the exact original prefix");
 doc.finish_spatial();
}

void nodes(const std::filesystem::path &directory) {
 using namespace spatial_workspace;
 std::filesystem::create_directories(directory);
 const auto project = directory / "original.dsculpt";
 const auto initial = node_scene();
 initial.save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "The node graph opens the native document");
 const auto body = NodeKey{initial.objects()[0].id, false};
 const auto reference = NodeKey{initial.objects()[2].id, false};
 const auto avatar = NodeKey{initial.groups()[0].id, true};
 const auto parts = NodeKey{initial.groups()[1].id, true};
 Controller input(doc);
 const auto enable = [&] {
   auto &hand = input.f.hands[0];
   hand.tracked.squeeze = 1; input.send();
   hand.joystick = true; input.send();
   hand.joystick = false; hand.tracked.squeeze = 0; input.send();
 };
 const auto aim = [&](float u, float v) {
   const auto &panel = doc.frame().state->workspace->panel;
   input.f.hands[1].tracked.aim = {ob::transform(panel, {(u - .5f) * .6f, (.5f - v) * .6f, .35f}), panel.orientation, 1};
 };
 const auto tile_for = [&](NodeKey key) {
   const auto state = doc.frame().state;
   const auto &graph = state->workspace->graph;
   const auto pos = std::ranges::find(graph.nodes, key, &Node::key);
   if (pos == graph.nodes.end()) throw std::runtime_error("Expected a visible scene node");
   return node_tile(graph, *pos);
 };
 const auto click = [&](Tile box) { aim(box.x + box.width/2, box.y + box.height/2); input.click(1); };
 const auto hold = [&](Tile box) {
   aim(box.x + box.width/2, box.y + box.height/2);
   input.f.hands[1].tracked.trigger = 1; input.send();
 };
 const auto release = [&] { input.f.hands[1].tracked.trigger = 0; input.send(); };
 const auto world_close = [](const AffineTransform &a, const AffineTransform &b, double tolerance = 1e-6) {
   for (size_t i = 0; i < 16; ++i) if (std::abs(a.matrix()[i] - b.matrix()[i]) > tolerance) return false;
   return true;
 };

 enable(); click(tab(4));
 check(doc.frame().state->workspace->graph.selected == body && doc.frame().state->workspace->graph.parent == "Avatar",
       "The graph shows the active object and its actual parent");
 auto geometry = doc.frame().surface;
 hold(tile_for(body)); aim(.78f, .54f); input.send();
 check(doc.frame().state->workspace->graph.move.has_value() && doc.copy_scene().encode() == initial.encode(),
       "Dragging a card previews its location while the accepted project stays exact");
 const auto drag_save = directory / "during-drag.dsculpt";
 doc.save_async(drag_save).get();
 check(Scene::load(drag_save).encode() == initial.encode(), "Ordered Save excludes an unconfirmed layout drag");
 release();
 auto arranged = doc.copy_scene();
 check(arranged.object(body.id).node_position.has_value() && doc.frame().surface == geometry,
       "Releasing commits the card placement without re-extracting geometry");
 check(!arranged.object(reference.id).node_position, "Moving one object card leaves other placements unset");

 click(graph_control(Parent)); click(tile_for(parts));
 const auto rewired = doc.copy_scene();
 check(rewired.object(body.id).group == parts.id && world_close(arranged.world_matrix(body.id), rewired.world_matrix(body.id)),
       "Reconnecting the parent changes the true hierarchy and keeps world placement");
 click(graph_control(XUp));
 auto translated = doc.copy_scene();
 check(std::abs(translated.object(body.id).transform.position.x - rewired.object(body.id).transform.position.x - .05f) < 1e-6,
       "The X control makes one authored parent-local translation edit");
 check(translated.encode()["payload"]["objects"][0]["painted"] == initial.encode()["objects"][0]["painted"],
       "Graph transform editing preserves the paint archive byte for byte");
 const auto revision = doc.frame().state->revision;
 click(graph_control(RotateMode));
 check(doc.frame().state->workspace->graph.transform_mode == TransformMode::Rotate &&
       doc.frame().state->revision == revision, "Changing the graph transform mode leaves document history untouched");
 click(graph_control(ZUp));
 const auto rotated = doc.copy_scene();
 const auto &prior_transform = translated.object(body.id).transform;
 const auto &rotated_transform = rotated.object(body.id).transform;
 constexpr float cosine = .96592583f, sine = .25881905f;
 const auto turn = [=](ob::Vec3 p) { return ob::Vec3{cosine*p.x - sine*p.y, sine*p.x + cosine*p.y, p.z}; };
 check(ob::length(ob::rotate(rotated_transform.orientation, {1, 0, 0}) -
       turn(ob::rotate(prior_transform.orientation, {1, 0, 0}))) < 1e-6f &&
       ob::length(rotated_transform.position - prior_transform.position) == 0 && rotated_transform.scale == prior_transform.scale,
       "Rotation steps around the parent axis without moving the object origin");
 click(graph_control(ScaleMode)); click(graph_control(ScaleUp));
 const auto transformed = doc.copy_scene();
 const auto &scaled = transformed.object(body.id).transform;
 check(std::abs(scaled.scale - rotated_transform.scale * 1.1f) < 1e-6f &&
       ob::length(scaled.position - rotated_transform.position) == 0 &&
       ob::length(ob::rotate(scaled.orientation, {1, 0, 0}) - ob::rotate(rotated_transform.orientation, {1, 0, 0})) == 0 &&
       transformed.encode()["payload"]["objects"][0]["painted"] == initial.encode()["objects"][0]["painted"],
       "Uniform scale preserves orientation, origin and the exact paint archive");
 hold(node_document_tiles[0]);
 check(doc.copy_scene().encode() == transformed.encode(), "Holding Undo keeps the accepted scene intact");
 aim(.6f, .66f); release();
 check(doc.copy_scene().encode() == transformed.encode(), "Releasing away from Undo leaves the edit intact");
 hold(node_document_tiles[0]); input.f.hands[1].tracked.aimValid = false; input.send();
 input.f.hands[1].tracked.aimValid = true; release();
 check(doc.copy_scene().encode() == transformed.encode(), "Tracking loss cancels a held document action");
 click(node_document_tiles[0]);
 check(doc.copy_scene().encode() == rotated.encode() && doc.frame().state->workspace->page == Page::Nodes &&
       doc.frame().state->workspace->graph.selected == body, "Nodes undoes the last edit and keeps the selected card");
 click(node_document_tiles[1]);
 check(doc.copy_scene().encode() == transformed.encode() &&
       doc.frame().state->workspace->graph.transform_mode == TransformMode::Scale,
       "Nodes redoes the edit and keeps the transform mode");
 hold(node_document_tiles[2]); aim(.6f, .66f); release();
 doc.save_async(directory / "after-save-cancel.dsculpt").get();
 check(Scene::load(drag_save).encode() == initial.encode(), "Releasing away from Save leaves the project file untouched");
 click(node_document_tiles[0]);
 doc.save_async(project).get();
 click(node_document_tiles[1]);
 click(node_document_tiles[2]);
 doc.save_async(directory / "after-node-save.dsculpt").get();
 check(Scene::load(project).encode() == transformed.encode() && doc.frame().state->workspace->page == Page::Nodes,
       "Nodes saves the exact accepted project without switching trays");
 click(tab(3)); click(history_node(0));
 check(doc.copy_scene().encode() == rotated.encode(), "Undo restores the exact state before scaling");
 click(history_node(0));
 check(doc.copy_scene().encode() == translated.encode(), "Undo restores the exact state before rotation");
 click(history_node(0));
 check(doc.copy_scene().encode() == rewired.encode(), "Spatial history restores the exact state before the transform edit");
 click(history_node(0));
 check(doc.copy_scene().encode() == arranged.encode(), "Undo of parenting restores the previous link and keeps the card layout");
 click(history_node(0));
 check(doc.copy_scene().encode() == initial.encode(), "Undo of a card drag restores the legacy archive exactly");
 for (int step = 0; step < 5; ++step) click(history_node(2));
 check(doc.copy_scene().encode() == transformed.encode(), "Redo restores layout, connection and all three transforms exactly");

 click(tab(4)); click(tile_for(avatar)); click(graph_control(Parent)); click(tile_for(parts));
 check(doc.copy_scene().encode() == transformed.encode() && doc.frame().state->workspace->graph.link.has_value(),
       "The graph refuses a parent cycle without creating history");
 click(graph_control(Parent)); click(tile_for(parts)); click(graph_control(Parent)); click(tile_for({}));
 auto linked = doc.copy_scene();
 check(linked.group(parts.id).parent == 0 && world_close(linked.world_matrix(body.id), transformed.world_matrix(body.id)),
       "The scene root socket detaches a real group while preserving descendant placement");
 const auto pivot = linked.group(parts.id).transform.position;
 const auto before_origin = linked.world_transform(body.id).position;
 click(graph_control(RotateMode)); click(graph_control(ZDown));
 click(graph_control(ScaleMode)); click(graph_control(ScaleDown));
 auto group_edited = doc.copy_scene();
 const auto offset = before_origin - pivot;
 const auto expected = pivot + ob::Vec3{cosine*offset.x + sine*offset.y, -sine*offset.x + cosine*offset.y, offset.z} * (1.f / 1.1f);
 check(ob::length(group_edited.world_transform(body.id).position - expected) < 1e-6f &&
       ob::length(group_edited.group(parts.id).transform.position - pivot) == 0,
       "The group's rotation and scale move its child around the actual group origin");
 hold(tile_for(parts)); aim(.49f, .52f); input.send(); release();
 linked = doc.copy_scene();
 check(linked.group(parts.id).node_position.has_value(), "Group cards use their own persistent positions");
 click(tile_for(reference)); click(graph_control(ScaleUp));
 click(graph_control(RotateMode)); click(graph_control(XUp));
 click(graph_control(MoveMode)); click(graph_control(XUp));
 check(doc.copy_scene().encode() == linked.encode() && !doc.frame().state->workspace->graph.editable,
       "Locked nodes remain visible with disabled authored parameters");
 click(graph_control(PageForward));
 check(doc.frame().state->workspace->graph.page == 1, "Paging reaches objects beyond the initial graph page");
 click(graph_control(PageBack));

 hold(tile_for(body)); aim(.99f, .60f); input.send();
 input.f.hands[1].tracked.aimValid = false; input.send(); release();
 check(doc.copy_scene().encode() == linked.encode(), "Losing the dragging pointer discards its unconfirmed layout");
 input.f.hands[1].tracked.aimValid = true; input.send();
 hold(tile_for(body)); aim(.99f, .60f); input.send();
 const auto target = doc.copy_scene().objects().back().id;
 doc.object_visibility(target, false);
 auto newer = doc.copy_scene();
 release();
 check(doc.copy_scene().encode() == newer.encode(), "A stale drag cannot replace a newer scene publication");
 hold(node_document_tiles[0]);
 doc.object_visibility(target, true);
 const auto changed = doc.copy_scene().encode();
 release();
 check(doc.copy_scene().encode() == changed && !doc.frame().state->workspace->document_press,
       "An intervening document edit invalidates a held Undo before release");
 click(node_document_tiles[0]);
 check(doc.copy_scene().encode() == newer.encode(), "A fresh press can undo that intervening edit");
 doc.save_async(directory / "arranged.dsculpt").get();
 check(Scene::load(directory / "arranged.dsculpt").encode() == newer.encode(), "Cold Open restores the layout and operation results");
 const auto package = directory / "arranged.glb";
 NativeAuthoringExport capture{std::make_shared<const Scene>(newer.snapshot())};
 capture.allow_portable_fallback = true;
 export_glb_authoring(capture, package);
 check(Scene::load(package).encode() == newer.encode(), "Editable GLB recovers the full native node layout");
 const auto appended = append_native_scene(Scene(), newer);
 check(appended.scene.object(appended.objects.front()).node_position == newer.object(body.id).node_position &&
       std::ranges::any_of(appended.scene.groups(), [&](const auto &group) {
         return group.name == newer.group(parts.id).name && group.node_position == newer.group(parts.id).node_position;
       }), "Append preserves layouts with remapped object and group IDs");
 auto duplicate = newer;
 const auto duplicate_id = duplicate.duplicate(body.id);
 check(!duplicate.object(duplicate_id).node_position && duplicate.object(body.id).node_position == newer.object(body.id).node_position,
       "A newly duplicated object uses its own default graph location");
 auto malformed = newer.encode();
 malformed["node_layout"].push_back(malformed["node_layout"].front());
 check(rejects([&] { (void)Scene::decode(malformed); }), "The node-layout archive refuses duplicate identities");
 malformed = newer.encode(); malformed["node_layout"][0][2][0] = 2.;
 check(rejects([&] { (void)Scene::decode(malformed); }), "The node-layout archive refuses positions outside the graph");
 doc.replace(Scene{}); input.send(); input.send(); enable(); click(tab(4));
 click(graph_control(AddGroup));
 const auto created = doc.copy_scene();
 check(created.groups().size() == 1, "A blank project can create a native group in the graph");
 const auto new_group = NodeKey{created.groups().front().id, true};
 check(doc.frame().state->workspace->graph.selected == new_group, "The new group becomes the active graph card");
 click(tile_for({created.active().id, false})); click(graph_control(Parent)); click(tile_for(new_group));
 check(doc.copy_scene().active().group == new_group.id, "A new graph group is a real parent socket for scene objects");
 click(tab(3)); click(history_node(0)); click(history_node(0));
 check(doc.copy_scene().groups().empty() && !doc.copy_scene().active().group, "Group creation and linking undo back to the blank project");

 Scene affine_scene;
 const AffineTransform shear(std::array<double, 16>{-1, 0, 0, 0, .23, 1.3, 0, 0, .09, .12, .8, 0, .1, -.2, .15, 1});
 affine_scene.active().affine_edit = std::make_shared<const NativeAffineEdit>(shear);
 affine_scene.active().transform.scale = 100.f;
 doc.replace(affine_scene); input.send(); input.send(); enable(); click(tab(4));
 click(graph_control(ScaleMode)); click(graph_control(ScaleUp));
 check(doc.frame().state->workspace->graph.affine && !doc.frame().state->can_undo &&
       doc.copy_scene().encode() == affine_scene.encode(), "Scale at the native limit adds no history and shows the affine offset context");
 click(graph_control(ScaleDown)); click(graph_control(RotateMode)); click(graph_control(YDown));
 const auto affine_edited = doc.copy_scene();
 CanvasTransform local_delta;
 local_delta.scale = 100.f / 1.1f;
 local_delta.orientation = {0, -.13052619f, 0, .99144486f};
 check(affine_edited.active().affine_edit->matrix().matrix() == shear.matrix() &&
       world_close(affine_edited.world_matrix(affine_edited.active().id), shear * affine_similarity(local_delta), 2e-5),
       "Native affine rotation and scale preserve the reflected shear and apply the editable similarity layer");
 doc.finish_spatial();
}
}
extern "C" void real_erase_layer(Volume *, uint64_t) asm("__real__ZN4dome6Volume11erase_layerEm");
extern "C" void wrap_erase_layer(Volume *, uint64_t) asm("__wrap__ZN4dome6Volume11erase_layerEm");
extern "C" void wrap_erase_layer(Volume *volume, uint64_t id) {
 pause_authoring_worker(AuthoringWork::Delete);
 real_erase_layer(volume, id);
}
extern "C" void real_uv_transfer(Document *, void *) asm("__real__ZN4dome8Document19process_uv_transferERNS0_7FileJobE");
extern "C" void wrap_uv_transfer(Document *, void *) asm("__wrap__ZN4dome8Document19process_uv_transferERNS0_7FileJobE");
extern "C" void wrap_uv_transfer(Document *document, void *job) {
 pause_authoring_worker(AuthoringWork::UvTransfer);
 real_uv_transfer(document, job);
}
extern "C" void real_erase_group(Scene *, uint64_t, bool) asm("__real__ZN4dome5Scene11erase_groupEmb");
extern "C" void wrap_erase_group(Scene *, uint64_t, bool) asm("__wrap__ZN4dome5Scene11erase_groupEmb");
extern "C" void wrap_erase_group(Scene *scene, uint64_t id, bool erase_objects) {
 pause_authoring_worker(AuthoringWork::Ungroup);
 real_erase_group(scene, id, erase_objects);
}
void real_erase_objects(Scene &, std::span<const uint64_t>)
    asm("__real__ZN4dome5Scene13erase_objectsESt4spanIKmLm18446744073709551615EE");
void wrap_erase_objects(Scene &, std::span<const uint64_t>)
    asm("__wrap__ZN4dome5Scene13erase_objectsESt4spanIKmLm18446744073709551615EE");
void wrap_erase_objects(Scene &scene, std::span<const uint64_t> ids) {
 real_erase_objects(scene, ids);
 pause_authoring_worker(AuthoringWork::DeleteObjects);
}
ImportView real_import_scan(const std::filesystem::path &, const std::function<bool()> &)
    asm("__real__ZN4dome21scan_import_directoryERKNSt10filesystem7__cxx114pathERKSt8functionIFbvEE");
ImportView wrap_import_scan(const std::filesystem::path &, const std::function<bool()> &)
    asm("__wrap__ZN4dome21scan_import_directoryERKNSt10filesystem7__cxx114pathERKSt8functionIFbvEE");
ImportView wrap_import_scan(const std::filesystem::path &path, const std::function<bool()> &cancelled) {
 auto result = real_import_scan(path, cancelled);
 pause_authoring_worker(AuthoringWork::ImportScan);
 return result;
}
ImportedAuthoring real_authoring_import(const Scene &, const std::filesystem::path &, ImportAuthoringOptions)
    asm("__real__ZN4dome24prepare_authoring_importERKNS_5SceneERKNSt10filesystem7__cxx114pathENS_22ImportAuthoringOptionsE");
ImportedAuthoring wrap_authoring_import(const Scene &, const std::filesystem::path &, ImportAuthoringOptions)
    asm("__wrap__ZN4dome24prepare_authoring_importERKNS_5SceneERKNSt10filesystem7__cxx114pathENS_22ImportAuthoringOptionsE");
ImportedAuthoring wrap_authoring_import(const Scene &scene, const std::filesystem::path &path, ImportAuthoringOptions options) {
 auto result = real_authoring_import(scene, path, std::move(options));
 pause_authoring_worker(AuthoringWork::ImportModel);
 return result;
}
GltfExportReport real_export_authoring(const NativeAuthoringExport &, const std::filesystem::path &,
                                      const GltfExportOptions &, const SourceUvBakeOptions &)
    asm("__real__ZN4dome20export_glb_authoringERKNS_21NativeAuthoringExportERKNSt10filesystem7__cxx114pathERKNS_17GltfExportOptionsERKNS_19SourceUvBakeOptionsE");
GltfExportReport wrap_export_authoring(const NativeAuthoringExport &, const std::filesystem::path &,
                                      const GltfExportOptions &, const SourceUvBakeOptions &)
    asm("__wrap__ZN4dome20export_glb_authoringERKNS_21NativeAuthoringExportERKNSt10filesystem7__cxx114pathERKNS_17GltfExportOptionsERKNS_19SourceUvBakeOptionsE");
GltfExportReport wrap_export_authoring(const NativeAuthoringExport &owner, const std::filesystem::path &path,
                                      const GltfExportOptions &options, const SourceUvBakeOptions &policy) {
 pause_authoring_worker(AuthoringWork::ExportGlb);
 return real_export_authoring(owner, path, options, policy);
}
uint64_t real_duplicate_object(Scene &, uint64_t) asm("__real__ZN4dome5Scene9duplicateEm");
uint64_t wrap_duplicate_object(Scene &, uint64_t) asm("__wrap__ZN4dome5Scene9duplicateEm");
uint64_t wrap_duplicate_object(Scene &scene, uint64_t id) {
 const auto copy = real_duplicate_object(scene, id);
 pause_authoring_worker(AuthoringWork::DuplicateObjects);
 return copy;
}
bool real_fill_mask(Volume &, float, const std::function<bool()> &)
    asm("__real__ZN4dome6Volume9fill_maskEfRKSt8functionIFbvEE");
bool wrap_fill_mask(Volume &, float, const std::function<bool()> &)
    asm("__wrap__ZN4dome6Volume9fill_maskEfRKSt8functionIFbvEE");
bool wrap_fill_mask(Volume &volume, float value, const std::function<bool()> &cancelled) {
 const bool changed = real_fill_mask(volume, value, cancelled);
 pause_authoring_worker(AuthoringWork::FillMask);
 return changed;
}
ShapeKeyResult real_shape_key(Scene &, uint64_t, const ShapeKeyEdit &, const std::function<bool()> &)
    asm("__real__ZN4dome15author_shapekeyERNS_5SceneEmRKNS_12ShapeKeyEditERKSt8functionIFbvEE");
ShapeKeyResult wrap_shape_key(Scene &, uint64_t, const ShapeKeyEdit &, const std::function<bool()> &)
    asm("__wrap__ZN4dome15author_shapekeyERNS_5SceneEmRKNS_12ShapeKeyEditERKSt8functionIFbvEE");
ShapeKeyResult wrap_shape_key(Scene &scene, uint64_t object, const ShapeKeyEdit &edit, const std::function<bool()> &cancelled) {
 pause_authoring_worker(AuthoringWork::ShapeKey);
 return real_shape_key(scene, object, edit, cancelled);
}
void real_rig_edit(Scene &, uint64_t, const RigEdit &, const std::function<bool()> &)
    asm("__real__ZN4dome8edit_rigERNS_5SceneEmRKNS_7RigEditERKSt8functionIFbvEE");
void wrap_rig_edit(Scene &, uint64_t, const RigEdit &, const std::function<bool()> &)
    asm("__wrap__ZN4dome8edit_rigERNS_5SceneEmRKNS_7RigEditERKSt8functionIFbvEE");
void wrap_rig_edit(Scene &scene, uint64_t object, const RigEdit &edit, const std::function<bool()> &cancelled) {
 if (edit.morph) pause_authoring_worker(AuthoringWork::ShapeWeight);
 if (edit.joint) pause_authoring_worker(AuthoringWork::PoseJoint);
 real_rig_edit(scene, object, edit, cancelled);
}
Scene real_expression_pose(const Scene &, uint64_t, const Vrm1ExpressionWeights &, const std::function<bool()> &)
    asm("__real__ZN4dome25bake_vrm1_expression_poseERKNS_5SceneEmRKNS_21Vrm1ExpressionWeightsERKSt8functionIFbvEE");
Scene wrap_expression_pose(const Scene &, uint64_t, const Vrm1ExpressionWeights &, const std::function<bool()> &)
    asm("__wrap__ZN4dome25bake_vrm1_expression_poseERKNS_5SceneEmRKNS_21Vrm1ExpressionWeightsERKSt8functionIFbvEE");
Scene wrap_expression_pose(const Scene &scene, uint64_t object, const Vrm1ExpressionWeights &weights,
                           const std::function<bool()> &cancelled) {
 pause_authoring_worker(AuthoringWork::Expressions);
 return real_expression_pose(scene, object, weights, cancelled);
}
void real_avatar_view(Scene &, uint64_t, const nlohmann::json &, const std::function<bool()> &)
    asm("__real__ZN4dome6detail16replace_vrm_viewERNS_5SceneEmRKN8nlohmann16json_abi_v3_12_010basic_jsonISt3mapSt6vectorNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEEblmdSaNS4_14adl_serializerES7_IhSaIhEEvEERKSt8functionIFbvEE");
void wrap_avatar_view(Scene &, uint64_t, const nlohmann::json &, const std::function<bool()> &)
    asm("__wrap__ZN4dome6detail16replace_vrm_viewERNS_5SceneEmRKN8nlohmann16json_abi_v3_12_010basic_jsonISt3mapSt6vectorNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEEblmdSaNS4_14adl_serializerES7_IhSaIhEEvEERKSt8functionIFbvEE");
void wrap_avatar_view(Scene &scene, uint64_t object, const nlohmann::json &settings,
                      const std::function<bool()> &cancelled) {
 pause_authoring_worker(AuthoringWork::AvatarView);
 real_avatar_view(scene, object, settings, cancelled);
}
using PaintFieldEdit = std::function<bool(PaintedMesh &, Material &)>;
bool real_edit_texture_set(Scene &, uint64_t, TextureSetId, const PaintFieldEdit &, const TextureSetLimits &)
    asm("__real__ZN4dome16edit_texture_setERNS_5SceneEmjRKSt8functionIFbRNS_11PaintedMeshERNS_8MaterialEEERKNS_16TextureSetLimitsE");
bool wrap_edit_texture_set(Scene &, uint64_t, TextureSetId, const PaintFieldEdit &, const TextureSetLimits &)
    asm("__wrap__ZN4dome16edit_texture_setERNS_5SceneEmjRKSt8functionIFbRNS_11PaintedMeshERNS_8MaterialEEERKNS_16TextureSetLimitsE");
bool wrap_edit_texture_set(Scene &scene, uint64_t object, TextureSetId field, const PaintFieldEdit &edit,
                           const TextureSetLimits &limits) {
 pause_authoring_worker(AuthoringWork::EditTextureSet);
 return real_edit_texture_set(scene, object, field, edit, limits);
}
bool real_assign_material_faces(Scene &, uint64_t, TextureSetId, std::span<const uint64_t>, const TextureSetLimits &)
    asm("__real__ZN4dome24assign_texture_set_facesERNS_5SceneEmjSt4spanIKmLm18446744073709551615EERKNS_16TextureSetLimitsE");
bool wrap_assign_material_faces(Scene &, uint64_t, TextureSetId, std::span<const uint64_t>, const TextureSetLimits &)
    asm("__wrap__ZN4dome24assign_texture_set_facesERNS_5SceneEmjSt4spanIKmLm18446744073709551615EERKNS_16TextureSetLimitsE");
bool wrap_assign_material_faces(Scene &scene, uint64_t object, TextureSetId field, std::span<const uint64_t> faces,
                                const TextureSetLimits &limits) {
 pause_authoring_worker(AuthoringWork::AssignMaterialFaces);
 return real_assign_material_faces(scene, object, field, faces, limits);
}
TextureSetId real_create_texture_set(Scene &, uint64_t, std::span<const uint64_t>, std::string, uint32_t,
                                     const TextureSetLimits &)
    asm("__real__ZN4dome18create_texture_setERNS_5SceneEmSt4spanIKmLm18446744073709551615EENSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEEjRKNS_16TextureSetLimitsE");
TextureSetId wrap_create_texture_set(Scene &, uint64_t, std::span<const uint64_t>, std::string, uint32_t,
                                     const TextureSetLimits &)
    asm("__wrap__ZN4dome18create_texture_setERNS_5SceneEmSt4spanIKmLm18446744073709551615EENSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEEjRKNS_16TextureSetLimitsE");
TextureSetId wrap_create_texture_set(Scene &scene, uint64_t object, std::span<const uint64_t> faces,
                                     std::string name, uint32_t resolution, const TextureSetLimits &limits) {
 pause_authoring_worker(AuthoringWork::CreateTextureSet);
 return real_create_texture_set(scene, object, faces, std::move(name), resolution, limits);
}
TextureSetResolutionReport real_resize_texture_set(Scene &, uint64_t, TextureSetId, const TextureSetResolutionOptions &, const TextureSetLimits &)
    asm("__real__ZN4dome20resample_texture_setERNS_5SceneEmjRKNS_27TextureSetResolutionOptionsERKNS_16TextureSetLimitsE");
TextureSetResolutionReport wrap_resize_texture_set(Scene &, uint64_t, TextureSetId, const TextureSetResolutionOptions &, const TextureSetLimits &)
    asm("__wrap__ZN4dome20resample_texture_setERNS_5SceneEmjRKNS_27TextureSetResolutionOptionsERKNS_16TextureSetLimitsE");
TextureSetResolutionReport wrap_resize_texture_set(Scene &scene, uint64_t object, TextureSetId field,
                                                   const TextureSetResolutionOptions &options, const TextureSetLimits &limits) {
 pause_authoring_worker(AuthoringWork::ResizeTextureSet);
 return real_resize_texture_set(scene, object, field, options, limits);
}
extern "C" void real_layer_properties(Volume *, uint64_t, std::string, bool, bool, float)
    asm("__real__ZN4dome6Volume16layer_propertiesEmNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEEbbf");
extern "C" void wrap_layer_properties(Volume *, uint64_t, std::string, bool, bool, float)
    asm("__wrap__ZN4dome6Volume16layer_propertiesEmNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEEbbf");
extern "C" void wrap_layer_properties(Volume *volume, uint64_t id, std::string name, bool visible, bool locked, float opacity) {
 pause_authoring_worker(AuthoringWork::Properties);
 real_layer_properties(volume, id, std::move(name), visible, locked, opacity);
}
void real_adopt_polygon(Scene &, uint64_t, const PolygonMesh &, std::shared_ptr<const PolygonColorField>,
                        const Scene &, bool, const std::function<bool()> &)
    asm("__real__ZN4dome18adopt_polygon_editERNS_5SceneEmRKNS_11PolygonMeshESt10shared_ptrIKNS_17PolygonColorFieldEERKS0_bRKSt8functionIFbvEE");
void wrap_adopt_polygon(Scene &, uint64_t, const PolygonMesh &, std::shared_ptr<const PolygonColorField>,
                        const Scene &, bool, const std::function<bool()> &)
    asm("__wrap__ZN4dome18adopt_polygon_editERNS_5SceneEmRKNS_11PolygonMeshESt10shared_ptrIKNS_17PolygonColorFieldEERKS0_bRKSt8functionIFbvEE");
void wrap_adopt_polygon(Scene &scene, uint64_t id, const PolygonMesh &mesh, std::shared_ptr<const PolygonColorField> colors,
                        const Scene &source, bool convert, const std::function<bool()> &cancelled) {
 pause_authoring_worker(AuthoringWork::PolygonApply);
 real_adopt_polygon(scene, id, mesh, std::move(colors), source, convert, cancelled);
}
extern "C" uint64_t real_publish_retopology(Scene &, const RetopoMesh &, uint64_t, CanvasTransform, const std::function<bool()> &)
    asm("__real__ZN4dome18publish_retopologyERNS_5SceneERKNS_10RetopoMeshEmN2ob9TransformERKSt8functionIFbvEE");
extern "C" uint64_t wrap_publish_retopology(Scene &, const RetopoMesh &, uint64_t, CanvasTransform, const std::function<bool()> &)
    asm("__wrap__ZN4dome18publish_retopologyERNS_5SceneERKNS_10RetopoMeshEmN2ob9TransformERKSt8functionIFbvEE");
extern "C" uint64_t wrap_publish_retopology(Scene &scene, const RetopoMesh &patch, uint64_t source,
                                            CanvasTransform transform, const std::function<bool()> &cancelled) {
 pause_authoring_worker(AuthoringWork::Retopology);
 return real_publish_retopology(scene, patch, source, transform, cancelled);
}
WeightEditResult real_paint_scene_weights(Scene &, uint64_t, std::span<const WeightBrush>, const WeightToolSettings &,
                                         const std::function<bool()> &)
    asm("__real__ZN4dome19paint_scene_weightsERNS_5SceneEmSt4spanIKNS_11WeightBrushELm18446744073709551615EERKNS_18WeightToolSettingsERKSt8functionIFbvEE");
WeightEditResult wrap_paint_scene_weights(Scene &, uint64_t, std::span<const WeightBrush>, const WeightToolSettings &,
                                         const std::function<bool()> &)
    asm("__wrap__ZN4dome19paint_scene_weightsERNS_5SceneEmSt4spanIKNS_11WeightBrushELm18446744073709551615EERKNS_18WeightToolSettingsERKSt8functionIFbvEE");
WeightEditResult wrap_paint_scene_weights(Scene &scene, uint64_t object, std::span<const WeightBrush> samples,
                                         const WeightToolSettings &settings, const std::function<bool()> &cancelled) {
 pause_authoring_worker(AuthoringWork::PaintWeights);
 return real_paint_scene_weights(scene, object, samples, settings, cancelled);
}
size_t real_clean_skin_weights(Scene &, uint64_t, WeightLimits, std::span<const uint8_t>, const std::function<bool()> &)
    asm("__real__ZN4dome18clean_skin_weightsERNS_5SceneEmNS_12WeightLimitsESt4spanIKhLm18446744073709551615EERKSt8functionIFbvEE");
size_t wrap_clean_skin_weights(Scene &, uint64_t, WeightLimits, std::span<const uint8_t>, const std::function<bool()> &)
    asm("__wrap__ZN4dome18clean_skin_weightsERNS_5SceneEmNS_12WeightLimitsESt4spanIKhLm18446744073709551615EERKSt8functionIFbvEE");
size_t wrap_clean_skin_weights(Scene &scene, uint64_t object, WeightLimits limits, std::span<const uint8_t> locks,
                              const std::function<bool()> &cancelled) {
 pause_authoring_worker(AuthoringWork::CleanSkin);
 return real_clean_skin_weights(scene, object, limits, locks, cancelled);
}
uint64_t real_append_humanoid(Scene &, const HumanoidControls &, std::string, CanvasTransform, uint32_t,
                              const std::function<bool()> &)
    asm("__real__ZN4dome15append_humanoidERNS_5SceneERKNS_16HumanoidControlsENSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEEN2ob9TransformEjRKSt8functionIFbvEE");
uint64_t wrap_append_humanoid(Scene &, const HumanoidControls &, std::string, CanvasTransform, uint32_t,
                              const std::function<bool()> &)
    asm("__wrap__ZN4dome15append_humanoidERNS_5SceneERKNS_16HumanoidControlsENSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEEN2ob9TransformEjRKSt8functionIFbvEE");
uint64_t wrap_append_humanoid(Scene &scene, const HumanoidControls &controls, std::string name,
                              CanvasTransform pose, uint32_t resolution, const std::function<bool()> &cancelled) {
 pause_authoring_worker(AuthoringWork::CreateHumanoid);
 return real_append_humanoid(scene, controls, std::move(name), pose, resolution, cancelled);
}
int main(int argc,char **argv)try{
 if(argc==2&&std::string_view(argv[1])=="--brush-sliders"){spatial_brush_sliders();return 0;}
 if(argc==3&&std::string_view(argv[1])=="--brush-sliders-fixture"){tool_scene(false).save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--selection-drawer"){spatial_selection_drawer(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--selection-drawer-fixture"){selection_drawer_scene().save(argv[2]);return 0;}
 if(argc==2&&std::string_view(argv[1])=="--native-history"){spatial_native_history();return 0;}
 if(argc==3&&std::string_view(argv[1])=="--history-selection"){spatial_history_selection(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--history-selection-fixture"){node_selection_scene(false).save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--node-batch-actions"){spatial_batch_node_actions(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--node-batch-actions-fixture"){node_selection_scene(false).save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--node-selection"){spatial_node_selection(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--node-selection-fixture"){node_selection_scene(false).save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--node-names"){spatial_object_node_names(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--node-names-fixture"){auto scene=material_node_scene();select_texture_set(scene,scene.active().id,7);scene.save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--node-actions"){spatial_node_actions(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--node-actions-fixture"){node_actions_source().save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--node-ungroup"){spatial_node_ungroup(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--node-ungroup-fixture"){node_ungroup_source().save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--creator-tray"){spatial_creator_tray(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--creator-tray-fixture"){uv_tray_source().save(argv[2]);return 0;}
 if(argc==4&&std::string_view(argv[1])=="--avatar-tray"){spatial_avatar_tray(argv[2],argv[3]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--node-navigation"){node_navigation(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--node-values"){node_values(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--node-values-fixture"){node_values_scene().save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--node-navigation-fixture"){node_navigation_scene().save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--node-drags"){node_drags(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--history"){history_tray(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--topology-tools"){topology_trays(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--polygon-tools-fixture"){polygon_test::fixture().save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--retopo-tools-fixture"){retopo_tool_source().save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--uv-tools-fixture"){uv_tray_source().save(argv[2]);return 0;}
 if (argc == 3 && std::string_view(argv[1]) == "--uv-handoff-fixture") {
   auto scene = uv_tray_source();
   const auto standby = scene.add("Standby", Volume{}, {{-.6f, 0, 0}, {}, 1});
   scene.select(standby);
   scene.save(argv[2]);
   return 0;
 }
 if(argc==3&&std::string_view(argv[1])=="--uv-tray-return"){uv_tray_return(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--node-uv-return"){uv_tray_return(argv[2],true);return 0;}
 if(argc==2&&std::string_view(argv[1])=="--tools"){tool_trays();return 0;}
 if(argc==3&&std::string_view(argv[1])=="--mask-tray"){spatial_mask_tray(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--paint-layer-handoff"){spatial_paint_layer_handoff(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--sculpt-tools-fixture"){tool_scene(false).save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--paint-tools-fixture"){tool_scene(true).save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--nodes"){nodes(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--node-fixture"){node_scene().save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--workspace"){workspace(argv[2]);return 0;}
 if(argc==2&&std::string_view(argv[1])=="--tray-location"){tray_location();return 0;}
 if(argc==3&&std::string_view(argv[1])=="--texture-set-tray"){texture_set_tray(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--texture-set-tray-fixture"){texture_tray_scene(false).save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--history-branches-fixture"){texture_tray_scene(false).save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--layer-nodes"){spatial_layer_nodes(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--layer-nodes-fixture"){layer_node_scene().save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--layer-opacity-fixture"){
   auto scene = layer_node_scene();
   auto &material = scene.active().material;
   material.color = {1, .02f, .02f, 1};
   material.unlit = true;
   scene.save(argv[2]);
   return 0;
 }
 if(argc==3&&std::string_view(argv[1])=="--shape-nodes"){spatial_shape_nodes(argv[2]);return 0;}
 if (argc == 2 && std::string_view(argv[1]) == "--shape-weight-load") { spatial_shape_weight_load(); return 0; }
 if(argc==3&&std::string_view(argv[1])=="--shape-nodes-fixture"){shape_node_scene().save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--readonly-nodes-fixture"){readonly_node_scene().save(argv[2]);return 0;}
 if (argc == 3 && std::string_view(argv[1]) == "--shape-weight-fixture") {
   auto scene = shape_node_scene();
   auto &part = scene.active();
   part.transform.position.x -= .12f;
   part.material.color = {1, .02f, .02f, 1};
   part.material.unlit = true;
   auto deformation = *part.deformation;
   deformation.morphs->targets[7].delta[0].z = .125f;
   scene.set_deformation(part.id, std::move(deformation));
   scene.save(argv[2]);
   return 0;
 }
 if(argc==3&&std::string_view(argv[1])=="--joint-nodes"){spatial_joint_nodes(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--joint-nodes-fixture"){joint_node_scene().save(argv[2]);return 0;}
 if (argc == 4 && std::string_view(argv[1]) == "--expression-tray-expected") {
   const auto baseline = Scene::load(argv[2]);
   Vrm1ExpressionWeights weights;
   weights.preset["happy"] = 1;
   bake_vrm1_expression_pose(baseline, baseline.active().id, weights).save(argv[3]);
   return 0;
 }
 if(argc==3&&std::string_view(argv[1])=="--material-nodes"){spatial_material_nodes(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--material-nodes-fixture"){material_node_scene().save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--paint-layer-handoff-fixture"){paint_layer_handoff_source().save(argv[2]);return 0;}
 if(argc==4&&std::string_view(argv[1])=="--paint-layer-handoff-oracle") {
   auto scene = Scene::load(argv[2]);
   const auto object = scene.active().id;
   edit_texture_set(scene, object, 7, [](PaintedMesh &paint, Material &) {
     paint.add_layer("Paint 3");
     paint.select_layer(paint.layers().front().id);
     return true;
   });
   scene.save(argv[3]);
   return 0;
 }
 if (argc == 3 && std::string_view(argv[1]) == "--material-grid-fixture") {
   material_node_scene(true).save(argv[2]);
   return 0;
 }
 if (argc == 3 && std::string_view(argv[1]) == "--material-grid-oracle") {
   auto scene = material_node_scene(true);
   const auto object = scene.active().id;
   if (!select_texture_set(scene, object, 7) || !resample_texture_set(scene, object, 7, TextureSetResolutionOptions{128}).changed)
     throw std::runtime_error("Expected a resized paint field");
   scene.save(argv[2]);
   return 0;
 }
 if(argc==3&&std::string_view(argv[1])=="--material-membership"){spatial_material_membership(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--material-membership-oracle"){material_membership_result().save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--skin-tray"){spatial_skin_tray(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--skin-tray-fixture"){skin_tray_scene().save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--skin-cleanup"){spatial_skin_cleanup(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--skin-cleanup-fixture"){skin_cleanup_scene().save(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--files-tray"){spatial_files_tray(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--files-import-handoff"){spatial_files_import_handoff(argv[2]);return 0;}
 if(argc==3&&std::string_view(argv[1])=="--files-tray-fixture"){files_tray_fixture(argv[2]);return 0;}
 if(argc==3&&std::string(argv[1])=="--fixture"){fixture().save(argv[2]);return 0;}
 if(argc==3&&std::string(argv[1])=="--inspect"){std::cout<<Scene::load(argv[2]).encode().dump()<<'\n';return 0;}
 {Scene deep;uint64_t parent=0;for(int i=0;i<32;++i)parent=deep.add_group("Nested "+std::to_string(i),{},parent);
 deep.active().group=parent;std::vector<uint64_t> ids{deep.active().id};for(int i=1;i<128;++i){auto id=deep.add("Part "+std::to_string(i),Volume{});deep.object(id).group=parent;ids.push_back(id);}
 auto rows=object_hierarchy(deep,ids,{});check(rows.size()==160&&rows.front().selected&&rows.back().depth==32,"Deep hierarchy computes all collection memberships with bounded ancestry traversal");
 uint64_t root=deep.groups().front().id;rows=object_hierarchy(deep,ids,std::span<const uint64_t>(&root,1));check(rows.size()==1&&rows.front().selected,"Collapsed deep hierarchy retains full descendant selection");}
 Document d;d.replace(fixture());check(d.wait_mesh(),"Complete initial immutable scene prepared");
 auto original=d.copy_scene();auto a=original.objects()[0].id,b=original.objects()[1].id,c=original.objects()[2].id,hidden=original.objects()[3].id;
 const auto ordinary_hit=d.raycast({-.16f,0,1},{0,0,-1});
 check(!d.frame().state->selection_mode&&d.frame().surface->picking&&ordinary_hit&&std::abs(ordinary_hit->z)<1e-6f,
       "Ordinary painted editing owns working material-aware ray picking without enabling selection");
 d.configure_selection(true);check(d.wait_mesh()&&d.frame().surface->picking,"First-page selection toggle prepares worker BVH");auto geometry=d.frame().surface;
 allocation_budget=0;auto empty_touch=geometry->picking->nearby({99,99,99},.04f);allocation_budget=-1;
 check(!empty_touch,"Empty-space proximity selection completes without any heap allocation or exception");
 check(d.frame().state->selected_objects==std::vector<uint64_t>{a}&&info(d,a).active&&info(d,b).ghost,"Entering selection clearly marks active object and ghosts every unselected visible object");
 Controller input(d);d.show_object_hierarchy(false);auto canvas=d.frame().state->canvas;
 input.point(0,{-.16f,0,0},true);input.click(0);
 check(d.frame().state->active_object==a&&d.frame().state->selection_hover[0]==a,"Left controller directly touches and selects a surface");
 input.point(1,{.16f,0,0},false);input.click(1,true);
 check(d.frame().state->selected_objects==std::vector<uint64_t>({a,b})&&info(d,b).active&&info(d,a).selected&&!info(d,a).ghost&&!info(d,b).ghost&&info(d,c).ghost,"Grip+trigger selects a ghost by ray, extends membership and makes the last added object active");
 check(d.frame().state->canvas.position.x==canvas.position.x&&d.frame().surface==geometry&&!d.frame().state->dirty,"Selection and grip modifier move no canvas, mesh, material, paint or history");
 input.f.hands[1].tracked.trigger=1;input.f.hands[1].tracked.squeeze=1;input.send();auto held=d.frame().state->selected_objects;input.send();input.send();
 check(d.frame().state->selected_objects==held,"Held trigger toggles once rather than repeatedly changing membership");input.f.hands[1].tracked.trigger=0;input.send();
 input.click(1,true);check(d.frame().state->selected_objects==std::vector<uint64_t>({a,b}),"A new trigger edge can add a previously removed member");
 input.point(1,{.52f,0,0},false);input.click(1);
 check(d.frame().state->active_object==c&&info(d,c).selected&&!info(d,c).editable,"Locked objects remain inspectable and selected without gaining editing permission");
 input.point(1,{2,0,0},false);input.click(1);
 check(d.frame().state->selected_objects.empty()&&info(d,a).ghost&&!d.object_editable(c),"Trigger on empty space clears membership and grants no accidental active-object edits");
 auto exact_objects=original.encode()["objects"];
 check(d.copy_scene().encode()["objects"]==exact_objects&&!d.frame().state->dirty,"All controller selection changes preserve every original object byte");
 d.show_object_hierarchy(true);input.f.hands[1].tracked.trigger=0;input.send();auto rows=d.frame().state->hierarchy;
 check(rows.size()==18&&rows[0].group&&rows[1].group&&rows[1].depth==1,"XR hierarchy retains actual nested group structure and all object rows");
 input.panel(.4f,object_outliner::first+.5f*object_outliner::row_height);input.click(1);
 check(d.frame().state->selected_objects.size()==3&&info(d,a).selected&&info(d,b).selected&&info(d,hidden).selected,"Controller selects an entire collection including collapsed/hidden descendants");
 auto selected=d.frame().state->selected_objects;input.panel(.07f,object_outliner::first+.5f*object_outliner::row_height);input.click(1);
 check(d.frame().state->hierarchy.size()==14&&d.frame().state->selected_objects==selected&&d.frame().surface==geometry,"Disclosure arrow collapses descendants without changing selection or geometry");
 input.panel(.75f,.88f);input.click(1);check(d.frame().state->hierarchy_offset==9,"Controller hierarchy paging reaches rows beyond the first nine");
 input.panel(.25f,.88f);input.click(1);check(d.frame().state->hierarchy_offset==0,"Controller hierarchy paging returns to the first page");
 input.panel(.07f,object_outliner::first+.5f*object_outliner::row_height);input.click(1);
 rows=d.frame().state->hierarchy;auto row=std::find_if(rows.begin(),rows.end(),[&](auto&r){return !r.group&&r.id==b;})-rows.begin();
 input.panel(.94f,object_outliner::first+(float(row)+.5f)*object_outliner::row_height);input.click(1);
 check(!d.copy_scene().object(b).visible&&d.frame().state->can_undo,"Outliner visibility is a real undoable scene edit");check(d.undo()&&d.copy_scene().object(b).visible,"Visibility undo restores the actual object");d.wait_mesh();
 d.show_object_hierarchy(false);input.point(0,{-.16f,0,0},true);input.click(0);
 auto before_focus=d.frame().state->selected_objects;
 input.f.focused=false;input.send();input.f.focused=true;input.f.hands[1].tracked.trigger=1;input.point(1,{.16f,0,0},true);input.send();input.send();
 check(d.frame().state->selected_objects==before_focus,"Regaining focus with a held trigger cannot select until release");input.f.hands[1].tracked.trigger=0;input.send();input.click(1);
 check(d.frame().state->active_object==b,"Released trigger rearms normal direct selection after focus recovery");
 auto source=d.draft_scene().source;uint64_t target=a;d.select_objects(std::span<const uint64_t>(&target,1));
 check(rejects([&]{d.select_objects(std::span<const uint64_t>(&target,1),ObjectSelection::Replace,source);}),"Stale selection authority cannot act through an old hierarchy lease");
 input.f.hands[0].tracked.trigger=1;input.send();d.configure_selection(false);input.send();input.send();
 check(!d.frame().state->stroking&&!d.frame().state->native_pending,"Switching from selection to editing with held trigger cannot start a brush");input.f.hands[0].tracked.trigger=0;input.send();
 check(info(d,b).ghost&&info(d,a).selected,"Leaving selection mode retains visible focused-selection cues");d.focus_selection(false);
 check(!info(d,b).ghost&&d.object_editable(b),"All-solid toggle restores ordinary object editing authority");
 input.send(); // Rearm after the explicit All-solid authority transition.
 // Actual joystick pipeline: the first menu page directly exposes Selection.
 input.f.hands[0].joystick=true;input.send();input.f.hands[0].joystick=false;input.f.hands[0].x=.8660254f;input.f.hands[0].y=-.5f;input.send();input.send();
 check(d.frame().state->menu&&d.frame().state->menu_page==0&&d.frame().state->menu_index==11,"Selection toggle is on the first controller menu page");
 input.f.hands[0].joystick=true;input.send();input.f.hands[0].joystick=false;input.send();
 check(d.frame().state->selection_mode&&!d.frame().state->menu,"First-page joystick confirmation enters selection without submenu navigation");
 d.show_object_hierarchy(false);input.send();
 input.f.hands[0].joystick=true;input.send();input.f.hands[0].joystick=false;input.send();
 check(d.frame().state->menu&&d.frame().state->menu_page==0,"Controller can reopen the first menu page while selection consumes trigger input");
 d.cancel_spatial_menu();input.send();
 d.show_object_hierarchy(true);input.send();input.panel(.2f,.06f);input.click(1);
 check(!d.frame().state->selection_mode,"Direct outliner header toggles selection off without navigating a menu");
 auto paint_before=d.copy_scene().encode()["objects"];
 rows=d.frame().state->hierarchy;row=std::find_if(rows.begin(),rows.end(),[&](auto&r){return !r.group&&r.id==b;})-rows.begin();
 input.panel(.4f,object_outliner::first+(float(row)+.5f)*object_outliner::row_height);
 input.f.hands[1].tracked.trigger=1;input.send();input.point(1,{.16f,0,0},true);input.send();input.send();
 check(!d.frame().state->stroking&&!d.frame().state->native_pending&&d.copy_scene().encode()["objects"]==paint_before,"An outliner trigger remains captured until release even after the controller leaves the panel");
 input.f.hands[1].tracked.trigger=0;input.send();
 input.panel(.2f,.06f);input.click(1);check(d.frame().state->selection_mode,"Direct outliner header toggles selection back on");
 d.show_object_hierarchy(false);input.send();
 d.select_object(a);input.send();
 auto sector=[&](int n){float angle=n*3.14159265358979323846f/6;input.f.hands[0].joystick=false;input.f.hands[0].x=std::cos(angle);input.f.hands[0].y=std::sin(angle);input.send();input.f.hands[0].joystick=true;input.send();input.f.hands[0].joystick=false;input.send();};
 input.f.hands[0].joystick=true;input.send();input.f.hands[0].joystick=false;input.send();sector(8);sector(3);
 check(d.frame().state->active_object==b&&d.frame().state->selected_objects==std::vector<uint64_t>{b}&&info(d,b).editable,"Existing Next-object controller command stays synchronized with focused selection");
 d.configure_selection(false);d.configure_object_grab(true,true);d.hold_object(a);d.show_object_hierarchy(true);input.send();
 rows=d.frame().state->hierarchy;row=std::find_if(rows.begin(),rows.end(),[&](auto&r){return !r.group&&r.id==a;})-rows.begin();
 input.panel(.94f,object_outliner::first+(float(row)+.5f)*object_outliner::row_height);input.click(1);
 check(!d.frame().state->held_object&&!d.copy_scene().object(a).visible,"Hiding a held object through the hierarchy releases its exclusive authority");
 check(d.undo()&&d.copy_scene().object(a).visible,"Held-object visibility still restores through normal undo");d.wait_mesh();d.configure_object_grab(false,false);d.configure_selection(true);d.show_object_hierarchy(false);input.send();
 size_t failed=0;
 size_t successes=0;
 for(int limit=0;limit<2048&&successes<8;++limit){
  auto before=d.frame().state;auto exact=d.copy_scene().encode();uint64_t next=before->active_object==a?b:a;bool threw=false;allocation_budget=limit;
  try{d.select_objects(std::span<const uint64_t>(&next,1));}catch(const std::bad_alloc&){threw=true;}allocation_budget=-1;
  if(!threw)++successes;else successes=0;
  if(threw){++failed;check(d.frame().state==before&&d.copy_scene().encode()==exact,"Allocation denial restores exact selection publication, authority and committed scene");}
 }
 check(failed>10&&successes==8,"Allocation test crosses all single-failure staging/publication prefixes and reaches successful selection");
 std::cout<<"Selection allocation failure prefixes "<<failed<<'\n';
 // A transparent nearer triangle cannot intercept touch selection of the
 // visible surface underneath, even from slightly inside that surface.
 {auto layered=fixture();layered.object(b).transform=layered.object(a).transform;layered.object(b).transform.position.z=.015f;layered.object(b).material.alpha=Material::AlphaMode::Mask;layered.object(b).material.color[3]=0;
 Document touch;touch.replace(layered);touch.configure_selection(true);touch.show_object_hierarchy(false);check(touch.wait_mesh(),"Layered transparency selection BVH prepared");Controller hand(touch);hand.point(0,{-.16f,0,0},true);hand.f.hands[0].tracked.aimValid=false;hand.click(0);
 check(touch.frame().state->selection_hover[0]==a,"Direct touch ignores transparent closer fragments and selects visible underlying geometry");
 hand.f.hands[0].tracked.grip.position.z-=.04f;hand.click(0);check(touch.frame().state->selection_hover[0]==a,"A controller slightly inside a one-sided surface can still select it by touch");}
 d.replace(fixture());check(!d.frame().state->selection_mode&&!d.frame().state->selection_focus&&d.frame().state->selected_objects.empty(),"Replacement clears stale selection identities and presentation overrides");
 std::cout<<"Object selection checks "<<checks<<'\n';return 0;
}catch(const std::exception&e){allocation_budget=-1;std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
