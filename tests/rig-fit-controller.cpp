// SPDX-License-Identifier: GPL-3.0-or-later
#define main rig_fit_authoring_fixture_main
#include "rig-fit-authoring.cpp"
#undef main
#include "import-controller-driver.hpp"
#include <semaphore>
#include <unistd.h>

namespace {
std::atomic_bool hold_fit_worker{false};
std::binary_semaphore fit_worker_entered{0}, fit_worker_released{0};
struct HoldFitWorker {
 explicit HoldFitWorker() { hold_fit_worker = true; }
 ~HoldFitWorker() {
   if (!hold_fit_worker.exchange(false)) fit_worker_released.release();
 }
 void wait() const {
   if (!fit_worker_entered.try_acquire_for(std::chrono::seconds(10)))
     throw std::runtime_error("The real fitting worker did not start");
 }
};
}

RigFitResult real_fit(Scene &, uint64_t, const HumanLandmarks &, const RigFitOptions &, const std::function<bool()> &)
    asm("__real__ZN4dome19author_humanoid_fitERNS_5SceneEmRKNS_14HumanLandmarksERKNS_13RigFitOptionsERKSt8functionIFbvEE");
RigFitResult wrapped_fit(Scene &, uint64_t, const HumanLandmarks &, const RigFitOptions &, const std::function<bool()> &)
    asm("__wrap__ZN4dome19author_humanoid_fitERNS_5SceneEmRKNS_14HumanLandmarksERKNS_13RigFitOptionsERKSt8functionIFbvEE");
RigFitResult wrapped_fit(Scene &scene, uint64_t target, const HumanLandmarks &marks, const RigFitOptions &options,
                         const std::function<bool()> &cancelled) {
 if (hold_fit_worker.exchange(false)) {
   fit_worker_entered.release();
   if (!fit_worker_released.try_acquire_for(std::chrono::seconds(20)))
     throw std::runtime_error("The fitting test gate timed out");
 }
 return real_fit(scene, target, marks, options, cancelled);
}

namespace {
Scene tray_fixture() {
 auto scene = fixture();
 scene.active().name = "Painted fitting mesh";
 auto rig = *scene.active().deformation;
 rig.landmarks = marks();
 scene.set_deformation(scene.active().id, std::move(rig));
 auto &paint = *scene.active().painted;
 paint.add_layer("Fitting test ink");
 Brush brush;
 brush.from = brush.to = marks().points.at("hips");
 brush.radius = .025f;
 PaintSettings ink;
 ink.color = {.05f, .14f, .95f, 1};
 ink.front_only = false;
 paint.begin_stroke();
 paint.stamp(brush, ink);
 if (!paint.end_stroke()) throw std::runtime_error("Expected real fitting fixture paint");
 return scene;
}

void mounted_fit(const std::filesystem::path &root) {
 using namespace spatial_workspace;
 auto original = tray_fixture();
 std::array<double, 16> affine{-1.3,0,0,0,.35,.8,0,0,.1,.15,1.2,0,.15,.1,-.2,1};
 original.active().affine_edit = std::make_shared<const NativeAffineEdit>(AffineTransform(affine));
 const auto project = root / "tray.dsculpt";
 original.save(project);
 Document doc;
 doc.open(project);
 check(doc.wait_mesh(), "A painted fitting source opens with its original morph");
 ImportDriver driver(doc);
 auto &frame = driver.frame;
 for (auto &hand : frame.hands) hand.tracked.valid = hand.tracked.aimValid = true;
 frame.hands[0].tracked.grip.position = {-.3f,1.4f,-.5f};
 size_t pointer = 1;
 const auto send = [&] {
   ++frame.sequence;
   frame.time += .05;
   doc.submit(frame);
   if (!doc.wait_input()) throw std::runtime_error("Rig Fit controller input timed out");
 };
 const auto pressure = [&](float value, bool stick = false) {
   frame.hands[pointer].tracked.trigger = value;
   frame.hands[pointer].joystick = stick;
   send();
 };
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 const auto aim = [&](Tile tile) {
   const auto panel = view().panel;
   const float u = tile.x + tile.width/2, v = tile.y + tile.height/2;
   frame.hands[pointer].tracked.aim = {ob::transform(panel, {(u-.5f)*.6f,(.5f-v)*.6f,.32f}), panel.orientation, 1};
 };
 const auto click = [&](Tile tile) { aim(tile); pressure(.8f); pressure(0); };
 const auto mount = [&](size_t controller) {
   auto &holder = frame.hands[controller];
   send();
   holder.tracked.squeeze = 1; send();
   holder.joystick = true; send();
   holder.joystick = false; holder.tracked.squeeze = 0; send();
   pointer = 1 - controller;
 };
 const auto open_fit = [&] { click(tab(1)); click(function_fit_tile); };
 mount(0); open_fit();
 check(view().page == Page::RigFit && view().fit.target == original.active().id && !doc.frame().state->menu &&
       view().fit.progress == "15 / 15 required landmarks", "Functions mounts named landmark fitting for the active mesh");
 click(projection_page_tile(true));
 check(view().fit.rows[0].name == "leftEye" && view().fit.page == 1, "The marker tray pages through the real humanoid roles");
 aim(asset_source_tile(0)); pressure(.8f);
 aim(asset_source_tile(1)); pressure(0);
 check(doc.frame().state->rig_fit->role == 0, "Off-card release retains the current landmark");
 click(asset_source_tile(3));
 check(rig_fit_selection_label(*doc.frame().state->rig_fit) == "leftUpperLeg (required)",
       "A named marker on a later page drives the native fitting draft");
 click(fit_mode_tile);
 const auto step = doc.frame().state->rig_fit->step;
 click(asset_tray_control_tile(1));
 check(view().fit.settings && doc.frame().state->rig_fit->step > step, "Mounted settings adjust the world-space step");
 const auto staged_options = doc.frame().state->rig_fit;
 click(close_tab);
 check(!doc.frame().state->workspace && !doc.frame().state->rig_fit && doc.copy_scene().encode() == original.encode(),
       "Closing the tray parks the draft and removes its live markers");
 mount(1);
 check(view().owner == 1 && view().fit.settings && doc.frame().state->rig_fit == staged_options,
       "The other controller reopens the exact staged draft and options page");
 click(fit_mode_tile);
 check(view().fit.page == 1 && doc.frame().state->rig_fit->role == 9, "Returning from settings retains the selected landmark page");
 click(projection_page_tile(false));
 click(asset_source_tile(0)); click(asset_tray_control_tile(7));
 check(!view().fit.can_apply && view().fit.progress == "14 / 15 required landmarks",
       "Removing a required landmark guards Apply");
 click(asset_tray_control_tile(6));
 check(view().fit.placing && doc.frame().state->rig_fit->owner == 1, "The current pointing controller owns tracked placement");
 const auto world = original.world_matrix(original.active().id);
 const auto desired = marks().points.at("hips") + Vec3{.008f,0,0};
 const auto placed = p(world, desired);
 frame.hands[pointer].tracked.grip.position = ob::transform(doc.frame().state->canvas, {placed.x,placed.y,placed.z});
 pressure(.8f); pressure(0); send();
 check(!view().fit.placing && view().fit.can_apply &&
       length(doc.frame().state->rig_fit->landmarks.points.at("hips")-desired) < 1e-5f,
       "Physical placement uses the reflected and sheared recipient's inverse transform");
 click(asset_tray_control_tile(6));
 frame.hands[pointer].tracked.grip.position.x += .05f;
 pressure(.8f); pressure(.8f, true); pressure(0); send();
 check(!view().fit.placing &&
       length(doc.frame().state->rig_fit->landmarks.points.at("hips")-desired) < 1e-5f &&
       doc.copy_scene().encode() == original.encode(), "Stick click cancels the gesture and restores the previous marker exactly");
 click(asset_tray_control_tile(6)); pressure(.8f);
 auto &lost_holder = frame.hands[1].tracked;
 lost_holder.valid = lost_holder.aimValid = false;
 send(); pressure(0); send();
 check(!doc.frame().state->workspace && !doc.frame().state->rig_fit,
       "Losing the tray holder parks the fitting draft during placement");
 mount(0);
 const auto ready = doc.frame().state->rig_fit;
 check(view().owner == 0 && !ready->placing && ready->owner == 0 &&
       length(ready->landmarks.points.at("hips")-desired) < 1e-5f && doc.copy_scene().encode() == original.encode(),
       "Remount rolls back the unfinished placement and keeps the accepted landmark");
 lost_holder.valid = lost_holder.aimValid = true; send();
 aim(fit_apply_tile); pressure(.8f);
 check(view().fit.apply_press && !doc.frame().state->asset_busy, "Fit stages the exact draft until trigger release");
 aim(fit_mode_tile); pressure(0);
 check(!view().fit.apply_press && doc.frame().state->rig_fit == ready, "Off-target release leaves the original fitting draft intact");
 aim(fit_apply_tile); pressure(.8f);
 auto changed_options = *ready;
 changed_options.step *= 1.1f;
 doc.configure_rig_fit(changed_options); pressure(0);
 check(!view().fit.apply_press && !doc.frame().state->asset_busy, "Changing the draft during confirmation disarms Apply");
 const auto retry_draft = doc.frame().state->rig_fit;
 const auto aborted_path = root / "cancelled.dsculpt";
 std::future<void> aborted;
 {
   HoldFitWorker gate;
   click(fit_apply_tile); gate.wait();
   click(close_tab);
   check(!doc.frame().state->workspace && doc.frame().state->asset_busy, "The accepted fit runs while the tray is closed");
   mount(1);
   check(view().owner == 1 && view().fit.busy && doc.frame().state->rig_fit == retry_draft &&
         doc.frame().state->can_save_after_asset, "The other hand reopens the running fit and its ordered Save");
   click(asset_tray_save_tile);
   aborted = doc.save_async(aborted_path);
   click(asset_tray_cancel_tile);
 }
 bool rejected = false;
 try { aborted.get(); } catch (const std::exception &) { rejected = true; }
 check(doc.wait_asset() && view().fit.can_apply && doc.frame().state->rig_fit == retry_draft &&
       rejected && !std::filesystem::exists(aborted_path) && Scene::load(project).encode() == original.encode(),
       "Cancel preserves the exact fitting draft and retires its dependent saves");
 {
   HoldFitWorker gate;
   click(fit_apply_tile); gate.wait(); click(asset_tray_save_tile); click(close_tab);
 }
 check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(), "The retry fits and binds while the tray is closed");
 mount(0);
 const auto fitted = doc.copy_scene();
 check(view().fit.finished && view().previous_edit == Edit::FitHumanoidRig &&
       fitted.active().deformation->skin && !doc.frame().state->rig_fit,
       "Remounting reveals the saved skinned mesh and names the fit in History");
 auto remainder = fitted;
 remainder.active().deformation = original.active().deformation;
 check(remainder.encode() == original.encode() &&
       fitted.active().deformation->morphs->encode() == original.active().deformation->morphs->encode(),
       "Fitting retains the exact painting geometry, layers and artist morph");
 click(asset_tray_save_tile);
 doc.save_async(root / "ordered.dsculpt").get();
 check(Scene::load(project).encode() == fitted.encode(), "Saving from the mounted result writes the accepted rig");
 click(fit_apply_tile);
 check(view().page == Page::Joints && view().object_nodes.object == fitted.active().id, "The result opens its joint graph directly");
 click(joint_children_tile);
 check(view().object_nodes.joints.scope == 0, "Rest fitting starts from the hips child branch");
 click(joint_fit_tile);
 check(doc.frame().state->rig_fit->rest_source && view().fit.rows[0].name == "hips",
       "The joint graph opens source-preserving rest fitting on original bone IDs");
 click(asset_tray_control_tile(1));
 click(fit_back_tile);
 check(view().page == Page::Joints && view().object_nodes.joints.scope == 0 &&
       !doc.frame().state->rig_fit && doc.copy_scene().encode() == fitted.encode(),
       "Cancel rest fitting returns to the joint graph and retains the exact accepted rig");
 click(joint_fit_tile);
 click(asset_tray_control_tile(1)); click(fit_apply_tile);
 check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(), "Rest Apply executes on the existing fitted rig");
 const auto edited = doc.copy_scene();
 check(view().fit.finished && view().previous_edit == Edit::FitExistingRig &&
       edited.active().rig_source && edited.encode() != fitted.encode() &&
       edited.active().painted->encode() == fitted.active().painted->encode(),
       "Rest fitting keeps the first rig source and the exact texture paint");
 click(close_tab); mount(1);
 check(view().fit.finished && view().fit.back == Page::Joints, "A completed rest fit can also move to the other hand");
 click(fit_apply_tile);
 check(view().page == Page::Joints && view().object_nodes.joints.scope == 0,
       "The rest-fit result returns to its originating joint branch");
 click(close_tab);
 check(doc.undo() && doc.copy_scene().encode() == fitted.encode() && !doc.frame().state->workspace && doc.undo() &&
       doc.copy_scene().encode() == original.encode(), "New and rest fitting are separate exact document history edits");
 mount(0); open_fit(); click(projection_page_tile(true)); click(close_tab);
 frame.focused = false; send();
 frame.focused = true; send();
 mount(1);
 check(view().page != Page::RigFit && !doc.frame().state->rig_fit && doc.copy_scene().encode() == original.encode(),
       "Focus loss clears a parked fit and keeps the accepted scene exact");
 doc.finish_spatial();
}
}

int main(int argc, char **argv)try{
 if (argc == 3 && std::string_view(argv[1]) == "--rig-fit-tray-fixture") { tray_fixture().save(argv[2]); return 0; }
 if (argc == 3 && std::string_view(argv[1]) == "--inspect") return rig_fit_authoring_fixture_main(argc, argv);
 const auto root=std::filesystem::temp_directory_path()/("dome-rig-fit-controller-"+std::to_string(getpid()));std::filesystem::create_directories(root);setenv("HOME",root.c_str(),1);setenv("XDG_STATE_HOME",root.c_str(),1);setenv("XDG_CONFIG_HOME",root.c_str(),1);
 struct Cleanup{std::filesystem::path p;~Cleanup(){std::error_code ec;std::filesystem::remove_all(p,ec);}}cleanup{root};
 if (argc == 2 && std::string_view(argv[1]) == "--tray") { mounted_fit(root); return 0; }
 auto original=fixture();std::array<double,16> a{-1.3,0,0,0,.35,.8,0,0,.1,.15,1.2,0,.15,.1,-.2,1};original.active().affine_edit=std::make_shared<const NativeAffineEdit>(AffineTransform(a));
 Document doc;doc.replace(original);check(doc.wait_mesh(),"Rig fitting controller gets exact immutable original preview");ImportDriver driver(doc);driver.open();for(int sector:{8,10,5,7}){driver.sector(sector);auto s=doc.frame().state;std::cout<<"DIAG sector "<<sector<<" page "<<s->menu_page<<" menu "<<s->menu<<" fit "<<bool(s->rig_fit)<<" error "<<s->error<<'\n';}
 check(doc.frame().state->menu_page==27&&doc.frame().state->rig_fit,"Actual joystick opens Objects / Humanoids / Rig / Humanoid fitting");
 auto view=*doc.frame().state->rig_fit;view.landmarks=marks();view.role=0;doc.configure_rig_fit(view);const auto before=doc.copy_scene().encode();
 driver.sector(3);check(doc.frame().state->rig_fit->settings,"Actual joystick opens shared fitting options");auto step=doc.frame().state->rig_fit->step;driver.sector(5);check(doc.frame().state->rig_fit->step>step,"Actual joystick changes world-metric landmark adjustment step");driver.sector(3);view=*doc.frame().state->rig_fit;
 const auto role=human_roles()[0].name;const auto initial=doc.frame().state->rig_fit->landmarks.points.at(role);driver.sector(2);
 check(doc.frame().state->rig_fit->placing&&!doc.frame().state->menu,"Landmark placement owns fresh trigger separately from painting");
 const auto world=original.world_matrix(1);const auto desired=initial+Vec3{.01f,0,0};const auto placed=p(world,desired);driver.frame.hands[1].tracked.grip=ob::compose(doc.frame().state->canvas,CanvasTransform{{placed.x,placed.y,placed.z},{},1});driver.send(0,0,false,.8f);driver.send();
 check(doc.frame().state->rig_fit&&!doc.frame().state->rig_fit->placing&&length(doc.frame().state->rig_fit->landmarks.points.at(role)-desired)<1e-5f,"Actual trigger maps world controller location through inverse reflected/sheared object matrix");
 check(doc.copy_scene().encode()==before&&!doc.frame().state->can_undo,"Landmark guide placement changes no painting source or global history");
 const auto point_before=doc.frame().state->rig_fit->landmarks.points.at(role);driver.sector(5);const auto after=doc.frame().state->rig_fit->landmarks.points.at(role);const auto delta=p(world,after)-p(world,point_before);
 check(length(delta-Vec3{view.step,0,0})<1e-5f,"Shared axis buttons move by exact world metric under reflection and shear");
 driver.sector(2);driver.send(0,0,false,.8f);driver.frame.focused=false;driver.send(0,0,false,.8f);
 check(doc.frame().state->rig_fit&&!doc.frame().state->rig_fit->placing&&length(doc.frame().state->rig_fit->landmarks.points.at(role)-after)<1e-5f,"Actual focus loss cancels and restores prior landmark exactly");
 driver.frame.focused=true;driver.send();view=*doc.frame().state->rig_fit;view.landmarks=marks();doc.configure_rig_fit(view);driver.open();driver.sector(8);driver.sector(10);driver.sector(5);driver.sector(7);driver.sector(10);
 const auto file=root/"fitted.dsculpt";auto saved=doc.save_async(file);saved.get();check(doc.wait_asset()&&doc.frame().state->error.empty(),"Controller Apply executes fitting on the existing ordered worker");
 const auto accepted=doc.copy_scene().encode();check(doc.copy_scene().active().deformation->skin&&Scene::load(file).encode()==accepted,"Controller acceptance plus immediate Save/restart retains actual weights and landmarks");check(doc.undo()&&doc.copy_scene().encode()==before,"Actual controller fit is one exact global Undo");check(doc.redo()&&doc.copy_scene().encode()==accepted,"Actual controller fit Redo retains complete source and fitted data");
 doc.begin_rig_fit();auto stale_view=*doc.frame().state->rig_fit;doc.cancel_rig_fit();doc.replace(original);doc.begin_rig_fit();auto current_view=doc.frame().state->rig_fit;bool refused=false;try{doc.configure_rig_fit(stale_view);}catch(...){refused=true;}check(refused&&doc.frame().state->rig_fit==current_view,"Stale dialog cannot overwrite a newly opened fitting source");doc.cancel_rig_fit({stale_view.generation,stale_view.revision,stale_view.object,stale_view.edit_authority});check(doc.frame().state->rig_fit==current_view,"Stale dialog cancellation cannot close another source tool");doc.cancel_rig_fit();check(doc.copy_scene().encode()==before,"Cancelling shared fitting tools retains exact original Scene");
 std::cout<<checks<<" humanoid fitting controller checks passed\n";return 0;
}catch(const std::exception&e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
