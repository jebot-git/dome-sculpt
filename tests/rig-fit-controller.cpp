// SPDX-License-Identifier: GPL-3.0-or-later
#define main rig_fit_authoring_fixture_main
#include "rig-fit-authoring.cpp"
#undef main
#include "import-controller-driver.hpp"
#include <unistd.h>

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
 auto &owner = driver.frame.hands[0];
 auto &pointer = driver.frame.hands[1];
 owner.tracked.valid = true;
 owner.tracked.grip.position = {-.3f,1.4f,-.5f};
 pointer.tracked.aimValid = true;
 const auto view = [&] { return doc.frame().state->workspace.value(); };
 const auto aim = [&](Tile tile) {
   const auto panel = view().panel;
   const float u = tile.x + tile.width/2, v = tile.y + tile.height/2;
   pointer.tracked.aim = {ob::transform(panel, {(u-.5f)*.6f,(.5f-v)*.6f,.32f}), panel.orientation, 1};
 };
 const auto click = [&](Tile tile) { aim(tile); driver.send(0,0,false,.8f); driver.send(); };
 const auto mount = [&] {
   driver.send();
   owner.tracked.squeeze = 1; driver.send();
   owner.joystick = true; driver.send();
   owner.joystick = false; owner.tracked.squeeze = 0; driver.send();
   click(tab(1)); click(function_fit_tile);
 };
 mount();
 check(view().page == Page::RigFit && view().fit.target == original.active().id && !doc.frame().state->menu &&
       view().fit.progress == "15 / 15 required landmarks", "Functions mounts named landmark fitting for the active mesh");
 click(projection_page_tile(true));
 check(view().fit.rows[0].name == "leftEye" && view().fit.page == 1, "The marker tray pages through the real humanoid roles");
 aim(asset_source_tile(0)); driver.send(0,0,false,.8f);
 aim(asset_source_tile(1)); driver.send();
 check(doc.frame().state->rig_fit->role == 0, "Off-card release retains the current landmark");
 click(asset_source_tile(3));
 check(rig_fit_selection_label(*doc.frame().state->rig_fit) == "leftUpperLeg (required)",
       "A named marker on a later page drives the native fitting draft");
 click(fit_mode_tile);
 const auto step = doc.frame().state->rig_fit->step;
 click(asset_tray_control_tile(1));
 check(view().fit.settings && doc.frame().state->rig_fit->step > step, "Mounted settings adjust the world-space step");
 click(fit_mode_tile);
 check(view().fit.page == 1 && doc.frame().state->rig_fit->role == 9, "Returning from settings retains the selected landmark page");
 click(projection_page_tile(false));
 click(asset_source_tile(0)); click(asset_tray_control_tile(7));
 check(!view().fit.can_apply && view().fit.progress == "14 / 15 required landmarks",
       "Removing a required landmark guards Apply");
 click(asset_tray_control_tile(6));
 check(view().fit.placing && doc.frame().state->rig_fit->owner == 2, "The pointing controller owns tracked placement");
 const auto world = original.world_matrix(original.active().id);
 const auto desired = marks().points.at("hips") + Vec3{.008f,0,0};
 const auto placed = p(world, desired);
 pointer.tracked.grip.position = ob::transform(doc.frame().state->canvas, {placed.x,placed.y,placed.z});
 driver.send(0,0,false,.8f); driver.send(); driver.send();
 check(!view().fit.placing && view().fit.can_apply &&
       length(doc.frame().state->rig_fit->landmarks.points.at("hips")-desired) < 1e-5f,
       "Physical placement uses the reflected and sheared recipient's inverse transform");
 click(asset_tray_control_tile(6));
 pointer.tracked.grip.position.x += .05f;
 driver.send(0,0,false,.8f); driver.send(0,0,true,.8f); driver.send(); driver.send();
 check(!view().fit.placing &&
       length(doc.frame().state->rig_fit->landmarks.points.at("hips")-desired) < 1e-5f &&
       doc.copy_scene().encode() == original.encode(), "Stick click cancels the gesture and restores the previous marker exactly");
 click(fit_apply_tile);
 check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(), "The mounted Apply fits and binds through the native worker");
 driver.send();
 const auto fitted = doc.copy_scene();
 check(view().fit.finished && fitted.active().deformation->skin && !doc.frame().state->rig_fit,
       "The mounted result belongs to the accepted skinned mesh");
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
 click(joint_fit_tile);
 check(doc.frame().state->rig_fit->rest_source && view().fit.rows[0].name == "hips",
       "The joint graph opens source-preserving rest fitting on original bone IDs");
 click(asset_tray_control_tile(1));
 click(fit_back_tile);
 check(view().page == Page::Joints && !doc.frame().state->rig_fit && doc.copy_scene().encode() == fitted.encode(),
       "Cancel rest fitting returns to the joint graph and retains the exact accepted rig");
 click(joint_fit_tile);
 click(asset_tray_control_tile(1)); click(fit_apply_tile);
 check(doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(), "Rest Apply executes on the existing fitted rig");
 const auto edited = doc.copy_scene();
 check(view().fit.finished && edited.active().rig_source && edited.encode() != fitted.encode() &&
       edited.active().painted->encode() == fitted.active().painted->encode(),
       "Rest fitting keeps the first rig source and the exact texture paint");
 check(doc.undo() && doc.copy_scene().encode() == fitted.encode() && !doc.frame().state->workspace && doc.undo() &&
       doc.copy_scene().encode() == original.encode(), "New and rest fitting are separate exact document history edits");
 driver.send();
 mount();
 click(asset_tray_control_tile(6));
 driver.send(0,0,false,.8f);
 owner.tracked.valid = false; driver.send(0,0,false,.8f);
 check(!doc.frame().state->workspace && !doc.frame().state->rig_fit && doc.copy_scene().encode() == original.encode(),
       "Losing the tray controller closes its draft and keeps the accepted scene exact");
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
