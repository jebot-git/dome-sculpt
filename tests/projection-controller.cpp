// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/texture-sets.hpp"
#include "import-controller-driver.hpp"
#include <nlohmann/json.hpp>
#include <png.h>
#include <iostream>
#include <semaphore>
#include <thread>
#include <unistd.h>
using namespace dome;
namespace {
size_t checks=0;void check(bool b,const char*m){if(!b)throw std::runtime_error(m);++checks;std::cout<<"PASS "<<m<<'\n';}
Scene fixture(){Mesh m;m.positions={{-.5f,-.5f,0},{.5f,-.5f,0},{.5f,.5f,0},{-.5f,.5f,0}};m.normals.assign(4,{0,0,1});m.uv={{{0,0}},{{1,0}},{{1,1}},{{0,1}}};m.indices={0,1,2,0,2,3};Scene s;s.active().painted=std::make_shared<PaintedMesh>(m,64);s.active().mesh_active=true;return s;}
void settled(Document &d){check(d.wait_native_stroke()&&d.wait_mesh(),"Controller/native workers settle");if(!d.frame().state->error.empty())throw std::runtime_error(d.frame().state->error);}

std::atomic_bool hold_worker;
std::binary_semaphore worker_entered{0}, worker_released{0};
struct HoldPaintWorker {
 HoldPaintWorker() { hold_worker = true; }
 ~HoldPaintWorker() {
   if (!hold_worker.exchange(false)) worker_released.release();
 }
 void wait_for_worker() {
   if (!worker_entered.try_acquire_for(std::chrono::seconds(10)))
     throw std::runtime_error("Paint worker did not start");
 }
};

void hold_paint_worker() {
 if (!hold_worker.exchange(false)) return;
 worker_entered.release();
 if (!worker_released.try_acquire_for(std::chrono::seconds(20)))
   throw std::runtime_error("Paint worker test gate timed out");
}

void mounted_texture_paint(const std::filesystem::path &root, bool sets) {
 using namespace spatial_workspace;
 const auto project = root / (sets ? "texture-sets.dsculpt" : "texture-paint.dsculpt");
 auto scene = fixture();
 uint64_t sibling = 0;
 if (sets) {
   auto mesh = scene.active().painted->mesh();
   const auto plane = mesh;
   for (auto vertex : plane.positions) {
     vertex.x += 1.25f;
     mesh.positions.push_back(vertex);
   }
   mesh.normals.insert(mesh.normals.end(), plane.normals.begin(), plane.normals.end());
   mesh.uv.insert(mesh.uv.end(), plane.uv.begin(), plane.uv.end());
   for (auto index : plane.indices) mesh.indices.push_back(index + uint32_t(plane.positions.size()));
   scene = Scene{};
   std::array fields{TextureSetInitialField{Material{}, 64}, TextureSetInitialField{Material{}, 64}};
   fields[0].material.name = "Ground";
   fields[1].material.name = "Highlights";
   const std::array<TextureSetId, 4> membership{0, 0, 1, 1};
   initialize_texture_sets(scene, scene.active().id, mesh, fields, membership);
   select_texture_set(scene, scene.active().id, 1);
 }
 const auto object = scene.active().id;
 if (sets) {
   sibling = scene.add("Clay reference", Volume{}, CanvasTransform{{3, 0, 0}, {}, 1});
   scene.select(object);
 }
 Document doc;
 doc.replace(std::move(scene));
 if (sets) doc.select_objects(std::array{sibling, object}, ObjectSelection::Replace);
 settled(doc);
 ImportDriver driver(doc);
 auto &wrist = driver.frame.hands[0];
 auto &pointer = driver.frame.hands[1].tracked;
 wrist.tracked.valid = true;
 wrist.tracked.grip.position = {-.40f, 1.4f, -.44f};
 const auto mount = [&] {
   wrist.tracked.squeeze = 1; driver.send();
   wrist.joystick = true; driver.send();
   wrist.joystick = false; wrist.tracked.squeeze = 0; driver.send();
 };
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 const auto armed = [&] {
   const auto state = doc.frame().state;
   return state->workspace &&
       state->workspace->paint_target == PaintBrushTarget{object, sets ? 1u : 0u, state->active_layer};
 };
 const auto aim = [&](Tile box) {
   const auto panel = view().panel;
   pointer.aimValid = true;
   pointer.aim = {ob::transform(panel, {(box.x + box.width/2 - .5f) * .6f,
       (.5f - box.y - box.height/2) * .6f, .32f}), panel.orientation, 1};
 };
 const auto mesh = [&] {
   const auto state = doc.frame().state;
   pointer.grip = ob::compose(state->canvas, CanvasTransform{{state->active_texture_set ? 1.25f : 0, 0, .012f}, {}, 1});
   pointer.aimValid = true;
   pointer.aim = pointer.grip;
 };
 const auto press = [&](float pressure = 1) { driver.send(0, 0, false, pressure); };
 const auto click = [&](Tile box) { aim(box); press(); driver.send(); };
 const auto finish_asset = [&](const char *message) {
   check(doc.wait_asset(), message);
   settled(doc);
   // A scene rebind can retire the preceding release with the old input epoch.
   // Observe a neutral sample on the accepted scene before the next gesture.
   driver.send();
 };
 mount();
 mesh(); press(); driver.send();
 check(view().paint_available && !doc.frame().state->native_pending, "An off-tray press respects the disabled paint mode");
 click(tab(size_t(Page::Nodes)));
 if (sets) {
   doc.select_objects(std::array{object, sibling}, ObjectSelection::Replace);
   settled(doc);
   check(doc.frame().state->active_object == sibling,
         "The focused paint card stays in view while the selected clay object becomes active");
 }
 check(view().graph.selected == NodeKey{object, false} && view().graph.can_paint,
       "Nodes offers a mounted brush for the focused painted card");
 click(node_paint_tile);
 settled(doc);
 check(view().page == Page::Tools && armed() &&
       doc.frame().state->active_object == object && !doc.frame().state->native_pending,
       "Paint opens Tools on the exact object without starting a stroke");
 if (sets) {
   const auto state = doc.frame().state;
   check(state->active_texture_set == 1 && state->selected_objects.size() == 2 &&
         std::ranges::find(state->selected_objects, sibling) != state->selected_objects.end(),
         "Nodes keeps the active texture field and the other selection member");
 }
 click(tool_slot(6));
 finish_asset("The authored paint layer finishes");
 check(armed() && doc.frame().state->paint_layers.size() == 2,
       "Adding a layer keeps Tools mounted and the texture brush ready");
 const auto field_id = doc.frame().state->active_texture_set;
 const auto added = doc.frame().state->active_layer;
 click(tool_slot(7)); finish_asset("Next paint layer completes");
 check(armed() && doc.frame().state->active_layer != added, "Next paint layer explicitly retargets the armed brush");
 click(tool_slot(7)); finish_asset("The overlay selection completes");
 check(armed() && doc.frame().state->active_layer == added, "Cycling the overlay back renews its exact brush target");
 click(layer_brush_tile);
 check(view().page == Page::Layers && view().object_nodes.object == object && view().object_nodes.field == field_id &&
       view().object_nodes.active == added && view().object_nodes.can_brush_layer,
       "Tools opens the named layers of the exact current texture field");
 click(object_node_tile(0));
 finish_asset("The named base selection finishes");
 check(view().object_nodes.field == field_id && view().object_nodes.active != added && !view().paint_target,
       "Choosing the underlying layer in the graph retires the previous mounted brush");
 const auto base_scene = doc.copy_scene().encode();
 click(tab(size_t(Page::Tools)));
 mesh(); press(); driver.send();
 check(!view().paint_target && !doc.frame().state->native_pending && doc.copy_scene().encode() == base_scene,
       "Returning directly to Tools from a different layer leaves the base protected from off-tray input");
 click(layer_brush_tile);
 click(object_node_tile(1));
 finish_asset("The named overlay selection finishes");
 check(view().object_nodes.field == field_id && view().object_nodes.active == added,
       "The named overlay can be selected explicitly without switching texture fields");
 click(layer_brush_tile);
 check(view().page == Page::Tools && armed() &&
       doc.frame().state->active_texture_set == field_id && doc.frame().state->active_layer == added,
       "Paint layer opens the mounted brush on the chosen overlay");
 click(tab(size_t(Page::Nodes)));
 if (sets) {
   doc.select_objects(std::array{object, sibling}, ObjectSelection::Replace);
   doc.select_objects(std::array{sibling, object}, ObjectSelection::Replace);
   settled(doc);
   check(!view().paint_target, "Changing the active object in Nodes disarms the previous brush");
 }
 click(materials_tab);
 check(view().page == Page::Materials && view().object_nodes.can_brush_layer &&
       view().object_nodes.active == field_id && view().object_nodes.field == field_id,
       "Materials offers Paint field for its committed texture set");
 click(layer_brush_tile);
 check(view().page == Page::Tools && armed(),
       "Paint field opens Tools with the committed field armed");
 click(tools_materials_tab);
 check(view().page == Page::Materials && view().object_nodes.object == object &&
       view().object_nodes.active == field_id && armed(),
       "Materials opens directly from Tools on the armed brush's field");
 if (sets) {
   click(object_node_tile(0));
   finish_asset("The other material field selection finishes");
   check(view().object_nodes.can_brush_layer && view().object_nodes.active == 0 &&
         view().object_nodes.field == 0 && doc.frame().state->active_layer != added && !view().paint_target,
         "Switching the committed field disarms paint on the same object");
   const auto other_field = doc.copy_scene().encode();
   click(tab(size_t(Page::Tools)));
   mesh(); press(); driver.send();
   check(view().page == Page::Tools && !doc.frame().state->native_pending && doc.copy_scene().encode() == other_field,
         "A new off-tray press cannot paint on the unarmed field");
   click(tools_materials_tab);
   click(object_node_tile(1));
   finish_asset("The overlay material field selection finishes");
   check(!view().paint_target, "Returning to the previous field still requires arming the brush");
 }
 click(layer_brush_tile);
 check(view().page == Page::Tools && armed() &&
       doc.frame().state->active_texture_set == field_id && doc.frame().state->active_layer == added &&
       !doc.frame().state->native_pending,
       "Paint field reopens the exact overlay and waits for a new brush press");
 click(tool_slot(2));
 check(view().page == Page::Tools && doc.frame().state->paint.channel == PaintChannel::Roughness,
       "Changing the paint channel preserves the mounted Tools mode");
 doc.save_async(project).get();
 const auto original = doc.copy_scene();
 const auto before = original.encode();
 const auto layer = active_texture_set(original.active()).painted->active_layer();
 const Tile panel_gap{.45f, .55f, .06f, .01f};
 aim(panel_gap); press(); mesh(); press(); driver.send();
 check(!doc.frame().state->native_pending && doc.copy_scene().encode() == before,
       "A press begun on the panel cannot become a texture stroke");
 press(.3f);
 check(view().contact_paint_pointer == 1 && doc.frame().state->native_accepting,
       "Light pressure past the tray starts a detached contact stroke");
 aim(panel_gap); press(); mesh(); press(); driver.send();
 settled(doc);
 check(armed() && doc.copy_scene().encode() == before,
       "Crossing the tray rolls back paint without changing the layer or selecting a tile");
 mesh(); press();
 pointer.aimValid = false; press();
 pointer.aimValid = true; press(); driver.send();
 settled(doc);
 check(armed() && doc.copy_scene().encode() == before,
       "Losing the pointing ray rolls back paint and cannot restart the held trigger");
 {
   HoldPaintWorker worker;
   mesh(); press(.65f); worker.wait_for_worker(); driver.send();
   check(view().contact_paint_finishing && doc.frame().state->native_pending,
         "Tools stays mounted while a released texture stroke finishes");
   click(tools_materials_tab);
   check(view().page == Page::Tools && view().contact_paint_finishing,
         "Materials waits until the accepted stroke has finished");
   doc.cancel_spatial_menu();
   check(!doc.frame().state->workspace, "Escape parks the accepted texture stroke");
   driver.mount_tray(1);
   check(view().page == Page::Tools && view().owner == 1 && view().contact_paint_finishing && armed(),
         "The other hand reopens the same texture field and stroke in Tools");
   driver.click_tray(paint_tray_save_tile, 0);
   check(Scene::load(project).encode() == before, "Save waits for the accepted texture stroke");
   driver.click_tray(close_tab, 0);
 }
 settled(doc);
 check(!doc.frame().state->workspace, "The accepted texture stroke finishes while Tools is closed");
 driver.mount_tray(0);
 for (size_t i = 0; i < 1000 && doc.frame().state->dirty; ++i)
   std::this_thread::sleep_for(std::chrono::milliseconds(2));
 const auto painted = doc.copy_scene();
 const auto stroke = active_texture_set(painted.active()).painted;
 const auto base = active_texture_set(original.active()).painted;
 check(armed() && !view().contact_paint_pointer && view().previous_edit == Edit::Paint &&
       stroke->pixel(layer, 32, 32).data != base->pixel(layer, 32, 32).data,
       "The stroke changes the active layer and appears once in History");
 check(!doc.frame().state->dirty && Scene::load(project).encode() == painted.encode(),
       "Mounted Save writes the exact released texture stroke");
 if (sets) {
   const auto untouched = texture_set_view(painted.active(), 0).painted;
   const auto prior = texture_set_view(original.active(), 0).painted;
   check(stroke->active_layer() == layer && untouched->layers().size() == 1 &&
         untouched->layers().front().tiles == prior->layers().front().tiles,
         "The other texture field retains every tile of its original layer");
 }
 const auto history_target = [&](int steps) {
   auto timeline = view().history;
   auto cards = std::span(timeline.cards).first(timeline.count);
   auto card = std::ranges::find(cards, steps, &HistoryCard::steps);
   if (card == cards.end()) {
     click(history_page_tile(steps > 0));
     timeline = view().history;
     cards = std::span(timeline.cards).first(timeline.count);
     card = std::ranges::find(cards, steps, &HistoryCard::steps);
   }
   if (card == cards.end()) throw std::runtime_error("Expected the adjacent paint history card");
   return card->target;
 };
 click(tab(size_t(Page::History)));
 const auto undo_target = history_target(-1);
 const auto layer_name = std::ranges::find(stroke->layers(), layer, &PaintLayer::id)->name;
 check(undo_target.object == painted.active().name && undo_target.layer == layer_name &&
       undo_target.field == (sets ? "Highlights" : ""),
       "The earlier paint state names its exact object, field and layer");
 check(doc.undo() && doc.copy_scene().encode() == before,
       "Undo preserves the exact earlier paint-layer and texture-field contents");
 const auto redo_target = history_target(1);
 check(redo_target.object == undo_target.object && redo_target.field == undo_target.field &&
       redo_target.layer == undo_target.layer && doc.redo() && doc.copy_scene().encode() == painted.encode(),
       "Undo and Redo preserve exact paint-layer and texture-field contents");
 click(tab(size_t(Page::Tools)));
 check(armed(), "History keeps the brush armed when the same layer remains active");
 click(tool_slot(6));
 finish_asset("The additional paint layer finishes");
 const auto extra_layer = doc.frame().state->active_layer;
 const auto with_extra_layer = doc.copy_scene().encode();
 check(extra_layer != layer && armed() && with_extra_layer != painted.encode(),
       "Adding a layer directly in Tools keeps the brush armed");
 click(tab(size_t(Page::History)));
 click(history_node(0));
 click(tab(size_t(Page::Tools)));
 mesh(); press(); driver.send();
 check(!view().paint_target && !doc.frame().state->native_pending && doc.copy_scene().encode() == painted.encode(),
       "Undo disarms the brush before an off-tray press can paint the older layer");
 click(paint_with_tray_tile);
 click(tab(size_t(Page::History)));
 click(history_node(2));
 check(!view().paint_target && doc.copy_scene().encode() == with_extra_layer,
       "Redo also disarms the brush when it restores a different layer");
 click(history_node(0));
 click(tab(size_t(Page::Tools)));
 if (!sets) {
   click(paint_with_tray_tile);
   click(tool_slot(6));
   settled(doc);
   check(armed() && doc.frame().state->active_layer == extra_layer,
         "A new branch can reuse the same paint layer ID");
   mesh(); press(.65f); driver.send();
   settled(doc);
   driver.send();
   const auto divergent = doc.copy_scene().encode();
   check(divergent != with_extra_layer, "The reused paint layer has distinct content on its new branch");
   click(tab(size_t(Page::History)));
   click(history_branches_tab);
   click(history_branch_tile(0));
   check(!view().paint_target && doc.frame().state->active_layer == extra_layer &&
         doc.copy_scene().encode() == with_extra_layer,
         "Restoring the archived branch disarms a brush on a reused layer ID");
   click(tab(size_t(Page::Tools)));
   click(paint_with_tray_tile);
   check(doc.undo() && !view().paint_target && doc.copy_scene().encode() == divergent,
         "Undo across a branch restore disarms the brush with the same numeric layer ID");
 }
 click(paint_with_tray_tile);
 click(paint_with_tray_tile);
 check(!view().paint_target && view().page == Page::Tools, "Turning Paint with tray off keeps Tools open");
 doc.finish_spatial();
}

void mounted_paint(Document &doc, const std::filesystem::path &root, const std::filesystem::path &image) {
 using namespace spatial_workspace;
 const auto project = root / "mounted-paint.dsculpt";
 const auto original = doc.copy_scene().encode();
 doc.save_async(project).get();
 ProjectionCamera camera;
 camera.pose.position = {0, 0, 1.5f};
 camera.width = camera.height = 2;
 doc.load_projection_image(image, camera);
 check(doc.wait_projection_image() && doc.projection_settings().enabled, "The selected PNG is ready for projected paint");
 ImportDriver driver(doc);
 auto &wrist = driver.frame.hands[0];
 auto &pointer = driver.frame.hands[1];
 wrist.tracked.valid = true;
 wrist.tracked.grip.position = {-.22f, 1.4f, -.44f};
 const auto mount = [&] {
   wrist.tracked.squeeze = 1; driver.send();
   wrist.joystick = true; driver.send();
   wrist.joystick = false; wrist.tracked.squeeze = 0; driver.send();
 };
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 const auto aim = [&](Tile box) {
   const auto panel = view().panel;
   pointer.tracked.aimValid = true;
   pointer.tracked.aim = {ob::transform(panel, {(box.x + box.width/2 - .5f) * .6f,
       (.5f - box.y - box.height/2) * .6f, .32f}), panel.orientation, 1};
 };
 const auto mesh = [&] {
   pointer.tracked.grip = doc.frame().state->canvas;
   pointer.tracked.aimValid = true;
   pointer.tracked.aim = pointer.tracked.grip;
 };
 const auto hold = [&] { driver.send(0, 0, false, 1); };
 const auto click = [&](Tile box) { aim(box); hold(); driver.send(); };
 mount(); click(projection_tab); mesh(); hold(); driver.send();
 check(view().projection.can_paint && !doc.frame().state->native_pending && doc.copy_scene().encode() == original,
       "The mounted settings capture triggers until Paint on mesh is enabled");
 click(projection_paint_tile);
 check(view().projection.paint.has_value() && view().document_enabled[2],
       "Paint on mesh arms the selected object, field and layer");
 aim({.45f, .55f, .06f, .06f}); hold(); mesh(); hold(); driver.send();
 check(!doc.frame().state->native_pending && doc.copy_scene().encode() == original,
       "A press beginning on an empty part of the panel cannot become a stroke");
 mesh(); hold();
 check(view().contact_paint_pointer == 1 && doc.frame().state->native_accepting,
       "A fresh off-panel trigger owns a real detached contact stroke with the tray mounted");
 driver.send(0, 0, false, .15f);
 check(doc.frame().state->native_accepting, "Light analog pressure keeps the contact stroke open");
 aim({.45f,.55f,.06f,.06f}); hold(); mesh(); hold(); driver.send(); settled(doc);
 check(view().projection.paint && doc.copy_scene().encode() == original,
       "Crossing the tray cancels the exact stroke and requires a fresh press");
 mesh(); hold(); pointer.tracked.valid = false; hold();
 pointer.tracked.valid = true; hold(); driver.send(); settled(doc);
 check(view().projection.paint && doc.copy_scene().encode() == original,
       "Pointing-hand tracking loss consumes the held trigger and preserves the paint");
 mesh(); hold(); wrist.tracked.valid = false; hold();
 check(!doc.frame().state->workspace, "Losing the tray wrist closes the controls and cancels the draft");
 wrist.tracked.valid = true; driver.send(); settled(doc);
 check(doc.copy_scene().encode() == original, "Wrist loss leaves the original paint exactly intact");
 mount();
 check(view().page == Page::Projection && !view().projection.paint,
       "Reopening after wrist loss returns to Projection with the brush disarmed");
 click(projection_paint_tile);

 const auto cancelled_path = root / "cancelled-projection.dsculpt";
 std::future<void> rejected_save;
 {
   HoldPaintWorker worker;
   mesh(); hold(); worker.wait_for_worker(); driver.send();
   check(view().contact_paint_finishing && view().projection.paint,
         "Release accepts the Projection stroke before the holder loses tracking");
   wrist.tracked.valid = wrist.tracked.aimValid = false;
   wrist.tracked.trigger = 1; driver.send();
   check(!doc.frame().state->workspace, "Grip loss parks a released Projection stroke");
   driver.mount_tray(1);
   check(view().page == Page::Projection && view().owner == 1, "The other hand remounts Projection");
   check(view().contact_paint_finishing, "The remounted Projection tray tracks the accepted worker");
   check(view().projection.paint && view().projection.paint->projection == doc.frame().state->projection,
         "The remounted Projection brush keeps the exact projector");
   driver.aim_tray(contact_paint_cancel_tile(Page::Projection), 0);
   wrist.tracked.valid = true; driver.send();
   wrist.tracked.trigger = 0; driver.send();
   check(view().contact_paint_finishing, "The returning hand must release before cancelling the recovered stroke");
   driver.click_tray(node_document_tile(Page::Projection, 2), 0);
   rejected_save = doc.save_async(cancelled_path);
   driver.click_tray(contact_paint_cancel_tile(Page::Projection), 0);
 }
 settled(doc);
 bool rejected = false;
 try { rejected_save.get(); } catch (const std::exception &) { rejected = true; }
 check(rejected && !std::filesystem::exists(cancelled_path) && view().projection.paint &&
       Scene::load(project).encode() == original && doc.copy_scene().encode() == original,
       "Cancelling the remounted Projection stroke rejects its saves and restores the exact paint");
 driver.mount_tray(0);

 {
   HoldPaintWorker worker;
   mesh(); hold(); worker.wait_for_worker(); driver.send();
   check(view().contact_paint_finishing && doc.frame().state->native_pending,
         "Release away keeps the mounted tray open while the detached stroke finishes");
   click(node_document_tile(Page::Projection, 2));
   check(Scene::load(project).encode() == original,
         "Save when ready defers writing until the accepted stroke publishes");
   click(close_tab);
 }
 settled(doc);
 check(!doc.frame().state->workspace, "Projection can finish with the tray closed");
 driver.mount_tray(0);
 for (size_t i = 0; i < 1000 && doc.frame().state->dirty; ++i)
   std::this_thread::sleep_for(std::chrono::milliseconds(2));
 const auto painted = doc.copy_scene();
 const auto pixel = painted.active().painted->pixel(1, 32, 32);
 check(view().projection.paint && !view().contact_paint_pointer && view().previous_edit == Edit::Paint &&
       pixel.data[0] > 240 && pixel.data[9] > 200 && painted.encode() != original,
       "The accepted image stroke restores the same tray with real editable paint and one History entry");
 check(!doc.frame().state->dirty && Scene::load(project).encode() == painted.encode(),
       "Save when ready writes the exact accepted project without closing the tray");
 click(node_document_tile(Page::Projection, 0)); settled(doc);
 check(view().projection.paint && doc.copy_scene().encode() == original, "Mounted Undo removes exactly the projected stroke");
 click(node_document_tile(Page::Projection, 1)); settled(doc);
 check(view().projection.paint && doc.copy_scene().encode() == painted.encode(), "Mounted Redo restores exactly the projected stroke");
 auto settings = doc.projection_settings();
 settings.preview = !settings.preview;
 click(close_tab);
 doc.configure_projection(settings);
 driver.mount_tray(0);
 mesh(); hold(); driver.send();
 check(!view().projection.paint && doc.copy_scene().encode() == painted.encode(),
       "A changed projector invalidates the armed paint mode");
 click(projection_paint_tile); click(projection_paint_tile);
 check(!view().projection.paint && view().page == Page::Projection,
       "Done painting returns to the image and placement controls");
 click(projection_paint_tile);
 const auto other = painted.objects().back().id;
 doc.select_objects(std::span<const uint64_t>(&other, 1), ObjectSelection::Replace);
 pointer.tracked.grip = ob::compose(doc.frame().state->canvas, CanvasTransform{{.7f, 0, 0}, {}, 1});
 pointer.tracked.aim = pointer.tracked.grip;
 hold(); driver.send(); settled(doc);
 const auto state = doc.frame().state;
 check(doc.copy_scene().active().id == other && (!state->workspace || !state->workspace->projection.paint) &&
       doc.copy_scene().object(other).painted->encode() == painted.object(other).painted->encode(),
       "Selecting another painted mesh retires the armed mode without painting the new target");
}

void tray_workflow(Document &doc, const std::filesystem::path &root, const std::filesystem::path &image) {
 using namespace spatial_workspace;
 const auto library = root / "Brushes";
 std::filesystem::create_directories(library);
 for (size_t i = 0; i < 7; ++i)
   std::filesystem::copy_file(image, library / ("Brush " + std::to_string(i) + ".png"));
 std::filesystem::copy_file(image, library / "Stencil red.png");
 const auto original = doc.copy_scene().encode();
 ImportDriver driver(doc);
 auto &wrist = driver.frame.hands[0];
 auto &pointer = driver.frame.hands[1];
 wrist.tracked.valid = true;
 wrist.tracked.grip.position = {-.22f, 1.4f, -.44f};
 const auto mount = [&](size_t owner = 0) {
   auto &holder = driver.frame.hands[owner];
   driver.send();
   holder.tracked.squeeze = 1; driver.send();
   holder.joystick = true; driver.send(0, 0, owner == 1);
   holder.joystick = false; holder.tracked.squeeze = 0; driver.send();
 };
 const auto aim = [&](Tile box) {
   const auto state = doc.frame().state;
   const auto &panel = state->workspace->panel;
   pointer.tracked.aimValid = true;
   pointer.tracked.aim = {ob::transform(panel, {(box.x + box.width/2 - .5f) * .6f,
       (.5f - box.y - box.height/2) * .6f, .32f}), panel.orientation, 1};
 };
 const auto click = [&](Tile box) { aim(box); driver.send(0, 0, false, 1); driver.send(); };
 const auto control = [&](size_t i) { click(projection_control_tile(doc.frame().state->workspace->projection, i)); };
 const auto ready = [&] {
   check(doc.wait_projection_image() && doc.frame().state->projection->error.empty(),
         "The native projection file worker completes");
 };
 mount(); click(projection_tab);
 check(doc.frame().state->workspace->page == Page::Projection, "The painted mesh opens the mounted projection tools directly");
 control(0); ready();
 check(doc.frame().state->projection->entries.front().name == "Brushes" &&
       doc.frame().state->workspace->projection.browser, "The mounted browser lists folders before PNGs");

 aim(projection_entry_tile(0)); driver.send(0, 0, false, 1);
 const auto target = doc.copy_scene().active();
 doc.object_properties(target.id, "Changed during file selection", target.visible, target.locked, target.transform, target.material);
 driver.send();
 check(doc.frame().state->projection->directory == root && !doc.frame().state->projection->browsing,
       "A stale press cannot open a folder after the paint target changes");
 check(doc.undo() && doc.copy_scene().encode() == original, "The external scene edit remains separately undoable");
 click(projection_entry_tile(0)); ready();
 check(doc.frame().state->projection->directory == library && doc.frame().state->workspace->projection.pages == 2,
       "A direct folder row opens its own paged file list");
 click(projection_page_tile(true));
 aim(projection_entry_tile(1)); driver.send(0, 0, false, 1);
 wrist.joystick = true; driver.send(0, 0, false, 1);
 wrist.joystick = false; driver.send();
 check(!doc.frame().state->workspace && !doc.frame().state->projection->loading,
       "Closing the browser clears an unfinished PNG press");
 mount(1);
 check(doc.frame().state->workspace->owner == 1 && doc.frame().state->workspace->page == Page::Projection &&
       doc.frame().state->workspace->projection.page == 1 && !doc.frame().state->workspace->projection.press &&
       doc.frame().state->projection->directory == library, "The other controller opens the same folder and page");
 click(projection_entry_tile(1)); ready();
 check(doc.frame().state->projection->image->name == "Stencil red.png" && !doc.frame().state->workspace->projection.browser,
       "Selecting a visible second-page file loads that exact PNG into the paint tools");

 control(2);
 check(doc.projection_settings().image.usage == ProjectionUsage::Stencil, "The tray switches to stencil coverage");
 control(2);
 control(4);
 check(!doc.projection_settings().preview, "The tray toggles the native image guide");
 control(4);
 const auto width = doc.projection_settings().camera.width;
 control(5); control(7); control(7); control(9);
 check(doc.projection_settings().camera.width > width, "The mounted parameters adjust the shared projection width");
 control(5);

 mount(0);
 control(3);
 check(!doc.frame().state->workspace && doc.frame().state->projection->placing &&
       doc.frame().state->projection->placement_owner == 2, "The pointing controller owns placement independently of the tray wrist");
 pointer.tracked.grip = ob::compose(doc.frame().state->canvas, CanvasTransform{{0, 0, 1.5f}, {}, 1});
 driver.send();
 driver.send(0, 0, false, 1); driver.send(); driver.send();
 const auto placed = doc.projection_settings().camera.pose;
 check(doc.frame().state->workspace && doc.frame().state->workspace->page == Page::Projection &&
       doc.frame().state->workspace->owner == 0 && std::abs(placed.position.z - 1.5f) < 1e-6,
       "Placement returns to the mounted controls and accepts the tracked pose");
 check(doc.copy_scene().encode() == original, "Projection tool setup preserves the accepted project");

 control(0); ready();
 control(0); ready();
 check(doc.frame().state->projection->directory == root, "Up folder uses the native directory browser");
 control(1);
 check(!doc.frame().state->workspace->projection.browser && doc.frame().state->projection->image->name == "Stencil red.png",
       "Back returns from browsing with the selected image ready");
 control(1);
 check(!doc.projection_settings().enabled, "The image tool can be disabled from the tray");
 control(1);
 check(doc.projection_settings().enabled, "The selected image can be re-enabled from the tray");

 for (size_t lost : {size_t(0), size_t(1)}) {
   control(3); driver.send();
   pointer.tracked.grip.position.x += .2f;
   driver.send(0, 0, false, 1);
   check(doc.frame().state->projection->placement_pressed &&
         std::abs(doc.projection_settings().camera.pose.position.x - placed.position.x) > .1f,
         "A held placement shows the staged pose");
   driver.frame.hands[lost].tracked.valid = false;
   driver.send(0, 0, false, 1);
   check(!doc.frame().state->workspace && !doc.frame().state->projection->placing &&
         doc.projection_settings().camera.pose.position.x == placed.position.x,
         "Tracking loss on either side rolls placement back to the accepted pose");
   driver.send();
   mount(1 - lost);
   check(doc.frame().state->workspace && doc.frame().state->workspace->owner == 1 - lost &&
         doc.frame().state->workspace->page == Page::Projection &&
         doc.frame().state->projection->image->name == "Stencil red.png",
         "Projection controls and the selected image reopen on the remaining controller");
   driver.frame.hands[lost].tracked.valid = true;
   if (lost == 1) {
     aim(projection_control_tile(doc.frame().state->workspace->projection, 1));
     driver.send(0, 0, false, 1); driver.send();
     check(doc.projection_settings().enabled, "A recovered held trigger cannot toggle the remounted image");
   } else driver.send();
   if (lost == 0) mount(0);
 }

 control(3); driver.send();
 pointer.tracked.grip.position.x += .2f;
 driver.send(0, 0, false, 1);
 doc.cancel_spatial_menu(); driver.send();
 check(!doc.frame().state->workspace && !doc.frame().state->projection->placing &&
       doc.projection_settings().camera.pose.position.x == placed.position.x,
       "Closing the modal control restores the accepted pose");
 mount(); click(projection_tab);

 control(3); driver.send();
 pointer.tracked.grip.position.x += .2f;
 driver.send(0, 0, false, 1);
 doc.rebase_space(CanvasTransform{}); driver.send();
 check(!doc.frame().state->projection->placing && doc.projection_settings().camera.pose.position.x == placed.position.x,
       "Reference-space changes cancel the unaccepted projector motion exactly");

 const auto destination = root / "tray-paint.dsculpt";
 doc.save_async(destination).get();
 pointer.tracked.grip = doc.frame().state->canvas;
 driver.send();
 {
   HoldPaintWorker worker;
   driver.send(0, 0, false, 1);
   check(doc.frame().state->native_pending, "A fresh scene trigger starts the actual projection paint worker");
   worker.wait_for_worker();
   driver.send();
   mount();
   const auto state=doc.frame().state;
   check(state->workspace && state->workspace->page==Page::Functions && state->workspace->functions_work,
         "Functions can mount while the released projection stroke is finishing");
   click(slot(2));
   check(Scene::load(destination).encode()==original,"Functions queues Save behind the accepted projection stroke");
 }
 settled(doc);
 for(size_t i=0;i<1000&&doc.frame().state->dirty;++i)
   std::this_thread::sleep_for(std::chrono::milliseconds(2));
 const auto painted = doc.copy_scene();
 const auto pixel = painted.active().painted->pixel(1, 32, 32);
 check(pixel.data[0] > 240 && pixel.data[9] > 200 && Scene::load(destination).encode() == painted.encode(),
       "Painting with the tray-selected image saves the expected color and exact project");
 check(doc.undo() && doc.copy_scene().encode() == original, "The projected stroke is one exact Undo");
}
}
PaintProjection real_shared_projector(std::shared_ptr<const Image>, ProjectionCamera, const Mesh &, ProjectionOptions)
    asm("__real__ZN4dome15PaintProjection17from_shared_imageESt10shared_ptrIKNS_5ImageEENS_16ProjectionCameraERKNS_4MeshENS_17ProjectionOptionsE");
PaintProjection wrap_shared_projector(std::shared_ptr<const Image>, ProjectionCamera, const Mesh &, ProjectionOptions)
    asm("__wrap__ZN4dome15PaintProjection17from_shared_imageESt10shared_ptrIKNS_5ImageEENS_16ProjectionCameraERKNS_4MeshENS_17ProjectionOptionsE");
PaintProjection wrap_shared_projector(std::shared_ptr<const Image> pixels, ProjectionCamera camera, const Mesh &mesh,
                                      ProjectionOptions options) {
 hold_paint_worker();
 return real_shared_projector(std::move(pixels), camera, mesh, std::move(options));
}
void real_stamp_evaluated(PaintedMesh *, const Brush &, const PaintSettings &, const PaintedMesh::Evaluation &,
                          const std::function<bool()> &)
    asm("__real__ZN4dome11PaintedMesh15stamp_evaluatedERKNS_5BrushERKNS_13PaintSettingsERKNS0_10EvaluationERKSt8functionIFbvEE");
void wrap_stamp_evaluated(PaintedMesh *, const Brush &, const PaintSettings &, const PaintedMesh::Evaluation &,
                          const std::function<bool()> &)
    asm("__wrap__ZN4dome11PaintedMesh15stamp_evaluatedERKNS_5BrushERKNS_13PaintSettingsERKNS0_10EvaluationERKSt8functionIFbvEE");
void wrap_stamp_evaluated(PaintedMesh *mesh, const Brush &brush, const PaintSettings &settings,
                         const PaintedMesh::Evaluation &evaluation, const std::function<bool()> &cancelled) {
 hold_paint_worker();
 real_stamp_evaluated(mesh, brush, settings, evaluation, cancelled);
}
int main(int argc, char **argv)try{
 auto root=std::filesystem::temp_directory_path()/("dome-projection-controller-"+std::to_string(getpid()));std::filesystem::create_directories(root);setenv("HOME",root.c_str(),1);setenv("XDG_STATE_HOME",root.c_str(),1);setenv("XDG_CONFIG_HOME",root.c_str(),1);struct Cleanup{std::filesystem::path p;~Cleanup(){std::error_code ec;std::filesystem::remove_all(p,ec);}}cleanup{root};
 const auto image=root/"stencil.png";png_image png{};png.version=PNG_IMAGE_VERSION;png.width=png.height=1;png.format=PNG_FORMAT_RGBA;const uint8_t rgba[]={255,0,0,255};if(!png_image_write_to_file(&png,image.c_str(),0,rgba,0,nullptr))throw std::runtime_error(png.message);
 Document d;
 if (argc == 2 && std::string_view(argv[1]) == "--texture-tray") {
   mounted_texture_paint(root, false);
   mounted_texture_paint(root, true);
   std::cout << checks << " mounted texture paint checks passed\n";
   return 0;
 }
 if (argc == 2 && std::string_view(argv[1]) == "--mounted-paint") {
   auto scene = fixture();
   const auto object = scene.active().id;
   const auto other = scene.add("Other surface", Volume{}, {{.7f, 0, 0}, {}, 1});
   scene.object(other).mesh_active = true;
   scene.object(other).painted = scene.object(object).painted;
   scene.select(object);
   d.replace(std::move(scene)); settled(d);
   mounted_paint(d, root, image);
   std::cout << checks << " mounted projection paint checks passed\n";
   return 0;
 }
 d.replace(fixture());settled(d);
 if (argc == 2 && std::string_view(argv[1]) == "--tray") {
   tray_workflow(d, root, image);
   std::cout << checks << " projection tray controller checks passed\n";
   return 0;
 }
 d.load_projection_image(image);check(d.wait_projection_image(),"Actual detached image worker ready");const auto before=d.copy_scene().encode();
 ImportDriver driver(d);driver.open();driver.sector(9);driver.sector(3);driver.sector(11);driver.sector(9);
 check(d.frame().state->menu_page==25&&d.frame().state->menu,"Actual controller navigates Materials / Paint / Controls / Image projection");
 driver.sector(9);check(d.frame().state->menu_page==4,"Existing color presets remain accessible through projection page");driver.sector(8);driver.sector(9);
 driver.sector(3);check(d.frame().state->projection->panel==ProjectionPanel::Parameters,"Controller enters shared parameter panel");auto old=d.projection_settings().camera.width;driver.sector(2);driver.sector(2);driver.sector(11);check(d.projection_settings().camera.width>old,"Actual joystick changes selected world-width parameter");
 driver.sector(6);check(d.projection_settings().image.usage==ProjectionUsage::Stencil,"Actual joystick selects image stencil mode");driver.sector(6);
 const auto original=d.projection_settings().camera.pose;
 driver.sector(7);check(d.frame().state->projection->placing&&!d.frame().state->menu,"Place projector owns input separately from painting");
 driver.frame.hands[1].tracked.grip=ob::compose(d.frame().state->canvas,CanvasTransform{{.1f,.2f,1.5f},{},1});driver.send(0,0,false,.8f);driver.send();
 check(!d.frame().state->projection->placing&&d.frame().state->menu_page==25&&std::abs(d.projection_settings().camera.pose.position.x-.1f)<1e-5,"Fresh trigger press/release places projector in scene frame");
 check(d.copy_scene().encode()==before&&!d.frame().state->can_undo,"Image and projector placement are ephemeral, with no scene/history mutation");
 driver.sector(7);driver.frame.hands[1].tracked.grip.position.x+=.3f;driver.send(0,0,false,.8f);driver.frame.focused=false;driver.send(0,0,false,.8f);
 check(!d.frame().state->projection->placing&&std::abs(d.projection_settings().camera.pose.position.x-.1f)<1e-5,"Focus loss restores exact prior projector placement");
 driver.frame.focused=true;driver.send();auto settings=d.projection_settings();settings.camera.pose=original;settings.camera.width=settings.camera.height=2;d.configure_projection(settings);
 // Restart input with neutral tracked hands; the projection tool also routes an
 // ordinary undeformed mesh through the existing world-space native worker.
 driver.frame.hands[1].tracked.grip=ob::compose(d.frame().state->canvas,CanvasTransform{});driver.send();driver.send(0,0,false,1);check(d.frame().state->native_pending,"Image tool admits ordinary controller contact on native worker");driver.send();
 const auto file=root/"contact.dsculpt";auto saved=d.save_async(file);saved.get();settled(d);auto result=d.copy_scene();check(result.active().painted->pixel(1,32,32).data[0]>240&&result.active().painted->pixel(1,32,32).data[9]>200,"Actual controller contact writes projected image pixels");check(Scene::load(file).encode()==result.encode(),"Controller release plus immediate Save captures exact image endpoint");check(d.undo()&&d.copy_scene().encode()==before,"Actual image stroke is one exact Undo");
 std::cout<<checks<<" projection controller checks passed\n";return 0;
}catch(const std::exception&e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
