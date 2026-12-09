// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "import-controller-driver.hpp"
#include <nlohmann/json.hpp>
#include <png.h>
#include <iostream>
#include <unistd.h>
using namespace dome;
namespace {
size_t checks=0;void check(bool b,const char*m){if(!b)throw std::runtime_error(m);++checks;std::cout<<"PASS "<<m<<'\n';}
Scene fixture(){Mesh m;m.positions={{-.5f,-.5f,0},{.5f,-.5f,0},{.5f,.5f,0},{-.5f,.5f,0}};m.normals.assign(4,{0,0,1});m.uv={{{0,0}},{{1,0}},{{1,1}},{{0,1}}};m.indices={0,1,2,0,2,3};Scene s;s.active().painted=std::make_shared<PaintedMesh>(m,64);s.active().mesh_active=true;return s;}
void settled(Document &d){check(d.wait_native_stroke()&&d.wait_mesh(),"Controller/native workers settle");if(!d.frame().state->error.empty())throw std::runtime_error(d.frame().state->error);}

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
 const auto mount = [&] {
   wrist.tracked.squeeze = 1; driver.send();
   wrist.joystick = true; driver.send();
   wrist.joystick = false; wrist.tracked.squeeze = 0; driver.send();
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

 pointer.tracked.grip = doc.frame().state->canvas;
 driver.send(); driver.send(0, 0, false, 1);
 check(doc.frame().state->native_pending, "A fresh scene trigger starts the actual projection paint worker");
 driver.send();
 const auto destination = root / "tray-paint.dsculpt";
 doc.save_async(destination).get();
 settled(doc);
 const auto painted = doc.copy_scene();
 const auto pixel = painted.active().painted->pixel(1, 32, 32);
 check(pixel.data[0] > 240 && pixel.data[9] > 200 && Scene::load(destination).encode() == painted.encode(),
       "Painting with the tray-selected image saves the expected color and exact project");
 check(doc.undo() && doc.copy_scene().encode() == original, "The projected stroke is one exact Undo");
}
}
int main(int argc, char **argv)try{
 auto root=std::filesystem::temp_directory_path()/("dome-projection-controller-"+std::to_string(getpid()));std::filesystem::create_directories(root);setenv("HOME",root.c_str(),1);setenv("XDG_STATE_HOME",root.c_str(),1);setenv("XDG_CONFIG_HOME",root.c_str(),1);struct Cleanup{std::filesystem::path p;~Cleanup(){std::error_code ec;std::filesystem::remove_all(p,ec);}}cleanup{root};
 const auto image=root/"stencil.png";png_image png{};png.version=PNG_IMAGE_VERSION;png.width=png.height=1;png.format=PNG_FORMAT_RGBA;const uint8_t rgba[]={255,0,0,255};if(!png_image_write_to_file(&png,image.c_str(),0,rgba,0,nullptr))throw std::runtime_error(png.message);
 Document d;d.replace(fixture());settled(d);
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
