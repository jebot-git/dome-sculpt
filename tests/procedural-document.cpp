// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include <nlohmann/json.hpp>
#include <condition_variable>
#include <iostream>
#include <unistd.h>
using namespace dome;
namespace {
size_t checks=0;
void check(bool ok,const char *message){if(!ok)throw std::runtime_error(message);++checks;std::cout<<"PASS "<<message<<'\n';}
template<class F> bool refuses(F f){try{f();return false;}catch(const std::exception&){return true;}}
nlohmann::json archive(const Volume &v){auto j=v.encode();std::sort(j["samples"].begin(),j["samples"].end());for(auto &l:j["sculpt_layers"])std::sort(l["delta"].begin(),l["delta"].end());if(j.contains("sculpt_mask"))std::sort(j["sculpt_mask"]["values"].begin(),j["sculpt_mask"]["values"].end());return j;}
Volume sphere(){Volume v(.04f);v.begin_stroke();Brush b;b.radius=.237f;b.from=b.to={.013f,.017f,-.011f};b.blend=0;v.stamp(b);v.end_stroke();return v.geometry_snapshot();}
AssetSource lease(const Document &d){auto s=d.frame().state;return {s->generation,s->revision,s->active_object};}
void ready(Document &d){check(d.wait_asset()&&d.wait_mesh(),"Background operation and current immutable surface complete");}
std::atomic_bool gate{false};std::mutex mutex;std::condition_variable changed;bool entered=false,released=false;
void arm(){std::lock_guard lock(mutex);entered=released=false;gate=true;}
void await(){std::unique_lock lock(mutex);if(!changed.wait_for(lock,std::chrono::seconds(10),[]{return entered;}))throw std::runtime_error("Save gate timed out");}
void release(){std::lock_guard lock(mutex);released=true;changed.notify_all();}
struct Driver {
  Document &doc;SpatialFrame frame;
  size_t pointer = 1;
  explicit Driver(Document &d):doc(d){frame.sequence=1;frame.time=1;frame.focused=frame.head_valid=true;frame.head.position={0,1.6f,0};frame.hands[1].tracked.valid=true;frame.hands[1].tracked.grip.position={0,1.48f,-.5f};send();}
  void submit(){++frame.sequence;frame.time+=.05;doc.submit(frame);if(!doc.wait_input())throw std::runtime_error("Input worker timed out");}
  void send(float x=0,float y=0,bool click=false,float pressure=0){auto &h=frame.hands[pointer];h.x=x;h.y=y;h.joystick=click;h.tracked.trigger=pressure;submit();}
  void open(){send();send(0,0,true);send();}
  void sector(int i){float a=i*3.14159265358979323846f/6;send(std::cos(a),std::sin(a));send(std::cos(a),std::sin(a),true);send();}
  void point(float x,float y,float pressure=.8f){auto s=doc.frame().state;auto &h=frame.hands[pointer];h.tracked.aimValid=true;h.tracked.aim.position=ob::transform(s->panel,{(x/640-.5f)*.6f,(.5f-y/640)*.6f,.25f});h.tracked.aim.orientation=s->panel.orientation;send(0,0,false,pressure);send();}
  void confirm(bool accept){point(accept?470:170,609);}
  void mount(size_t owner = 0) {
    auto &holder = frame.hands[owner];
    holder.tracked.valid = true;
    holder.tracked.grip.position = {owner == 0 ? -.55f : .45f, 1.4f, -.40f};
    submit();
    holder.tracked.squeeze = 1; submit();
    holder.joystick = true; submit();
    holder.tracked.squeeze = 0; holder.joystick = false; submit();
    pointer = 1 - owner;
  }
  void aim(spatial_workspace::Tile tile) {
    const auto panel = doc.frame().state->workspace.value().panel;
    auto &hand = frame.hands[pointer].tracked;
    hand.aimValid = true;
    const float u = tile.x + tile.width / 2, v = tile.y + tile.height / 2;
    hand.aim = {ob::transform(panel, {(u-.5f)*.6f, (.5f-v)*.6f, .32f}), panel.orientation, 1};
  }
  void click(spatial_workspace::Tile tile) {
    aim(tile); send(0, 0, false, 1); send();
  }
};

void mounted(const std::filesystem::path &directory) {
  using namespace spatial_workspace;
  std::filesystem::create_directories(directory);
  Scene source;
  auto sculpt = sphere();
  sculpt.fill_mask(.25f);
  auto base = archive(sculpt);
  source.active().volume = std::make_shared<Volume>(std::move(sculpt));
  source.add("Empty comparison", Volume(.04f));
  source.select(source.objects().front().id);
  const auto project = directory / "mounted-detail.dsculpt";
  source.save(project);
  Document doc;
  doc.open(project);
  ready(doc);
  Driver hand(doc);
  const auto state = [&] { return doc.frame().state; };
  const auto tray = [&] { return state()->workspace.value().procedural; };
  const auto open = [&] { hand.click(function_procedural_tile); };
  hand.mount(); hand.click(tab(size_t(Page::Functions)));
  open();
  check(state()->workspace->page == Page::Procedural && tray().object == source.active().id && tray().can_apply,
        "Functions opens detail for the active sculpt object");
  hand.click(tool_slot(0));
  check(state()->controls.parameter == VrParameter::ProceduralPattern, "The pattern uses the shared native control");
  hand.point(520, 300); hand.confirm(false); hand.send();
  check(tray().options.pattern == ProceduralSculptOptions::Pattern::Panels,
        "Cancel returns to the mounted tray with its original pattern");
  hand.click(tool_slot(2)); hand.point(100, 240); hand.point(100, 320); hand.confirm(true); hand.send();
  hand.click(tool_slot(6));
  check(tray().options.rows == 1 && tray().options.columns == 1 && tray().options.seed == 2 &&
        state()->procedural_options.rows == 4 && state()->procedural_options.seed == 1 &&
        !state()->can_undo && archive(doc.copy_volume()) == base,
        "Grid and seed stage only for this source and leave scene and radial settings intact");
  hand.click(close_tab); hand.mount(1);
  check(state()->workspace->owner == 1 && state()->workspace->page == Page::Procedural &&
        tray().back == Page::Functions && tray().options.rows == 1 && tray().options.seed == 2,
        "Closing and mounting on the other hand restores the staged Functions pass");
  hand.aim(procedural_apply_tile); hand.send(0, 0, false, 1);
  hand.aim(tool_slot(0)); hand.send();
  check(!state()->asset_busy && archive(doc.copy_volume()) == base,
        "Release away from Apply does not queue an operation");
  {
    struct Release { ~Release() { release(); } } guard;
    arm(); auto blocker = doc.save_async(project); await();
    hand.click(procedural_apply_tile);
    check(tray().busy && state()->can_cancel_asset && state()->can_save_after_asset,
          "The mounted operation offers Cancel and ordered Save while queued");
    auto &lost = hand.frame.hands[1].tracked;
    lost.valid = lost.aimValid = false;
    lost.trigger = 1;
    hand.send(); hand.send();
    check(!state()->workspace && state()->asset_busy, "Focused grip loss closes the tray while its exact worker stays queued");
    hand.mount(0);
    check(state()->workspace->owner == 0 && tray().busy && tray().options.seed == 2,
          "The tracked controller mounts the same staged job and progress controls");
    hand.aim(asset_tray_cancel_tile); lost.valid = true; hand.submit();
    check(!doc.asset_status().cancelling, "The returning controller's held trigger cannot cancel the job");
    hand.send();
    hand.click(asset_tray_cancel_tile);
    check(doc.asset_status().cancelling, "Cancel reaches the exact mounted detail job");
    release(); blocker.get();
  }
  ready(doc);
  check(!tray().busy && tray().options.seed == 2 && archive(doc.copy_volume()) == base && !state()->can_undo,
        "Cancelled work returns to the staged tray and retains the source");
  {
    struct Release { ~Release() { release(); } } guard;
    arm(); auto blocker = doc.save_async(project); await();
    hand.click(procedural_apply_tile);
    hand.click(asset_tray_save_tile);
    hand.click(close_tab);
    check(!state()->workspace && state()->asset_busy, "The Functions retry can finish with the tray closed");
    release(); blocker.get();
  }
  ready(doc); hand.mount(1);
  check(state()->error.empty() && tray().source[1] == state()->revision && tray().options.seed == 2,
        "Only the accepted detail worker rebases the staged tray onto the result");
  const auto result = archive(doc.copy_volume());
  const auto layer = doc.copy_volume().layers().back();
  check(layer.name == "Panels seed 2" && result["sculpt_layers"].size() == 2 &&
        result["sculpt_layers"][0] == base["sculpt_layers"][0] && result["sculpt_mask"] == base["sculpt_mask"],
        "Apply adds the chosen procedural layer and preserves the original layer and mask");
  hand.click(procedural_layers_tile);
  check(state()->workspace->page == Page::Layers && state()->workspace->object_nodes.active == layer.id,
        "Sculpt layer nodes open on the generated layer");
  hand.click(layer_procedural_tile);
  check(state()->workspace->page == Page::Procedural && tray().back == Page::Layers &&
        tray().options.rows == 1 && tray().options.seed == 2,
        "Editable sculpt nodes reopen detail with the current source settings");
  hand.click(tool_slot(2));
  hand.point(520, 240);
  hand.frame.hands[1].tracked.valid = false; hand.send();
  hand.frame.hands[1].tracked.valid = true; hand.send();
  check(!state()->workspace && !state()->workspace_resume && state()->controls.parameter == VrParameter::None,
        "Losing the tray hand cancels the scoped parameter editor");
  hand.mount(0);
  check(state()->workspace->page == Page::Procedural && tray().options.rows == 1 && tray().options.columns == 1 &&
        tray().options.seed == 2 && archive(doc.copy_volume()) == result,
        "Remount preserves the prior staged settings and discards the unfinished grid change");
  hand.click(asset_tray_back_tile); hand.click(tab(size_t(Page::History)));
  check(state()->workspace->previous_edit == Edit::ProceduralDetail, "History names the applied detail");
  check(doc.undo() && archive(doc.copy_volume()) == base &&
        doc.redo() && archive(doc.copy_volume()) == result, "History restores exact endpoints");
  doc.save_async(directory / "ordered-drained.dsculpt").get();
  check(archive(*Scene::load(project).active().volume) == result, "The mounted Save writes the accepted detail layer");
  hand.click(tab(size_t(Page::Functions))); open();
  hand.aim(procedural_apply_tile); hand.send(0, 0, false, 1);
  doc.select_object(source.objects().back().id);
  hand.send();
  check(!state()->asset_busy && doc.copy_volume().voxels().empty() &&
        archive(*doc.copy_scene().object(source.active().id).volume) == result,
        "Changing the source while Apply is held never edits either sculpt");
}

void mounted_layer_return(const std::filesystem::path &directory) {
  using namespace spatial_workspace;
  std::filesystem::create_directories(directory);
  Scene source;
  auto sculpt = sphere();
  const auto base_layer = sculpt.active_layer();
  for (size_t i = 1; i < object_node_page_size; ++i)
    sculpt.add_layer("Guide " + std::to_string(i));
  sculpt.select_layer(base_layer);
  sculpt.fill_mask(.25f);
  const auto base = archive(sculpt);
  const auto object = source.active().id;
  source.active().volume = std::make_shared<Volume>(std::move(sculpt));
  const auto other = source.add("Empty comparison", Volume(.04f));
  source.select(object);
  const auto project = directory / "layer-detail.dsculpt";
  source.save(project);
  Document doc;
  doc.open(project);
  ready(doc);
  Driver hand(doc);
  const auto state = [&] { return doc.frame().state; };
  const auto view = [&] { return state()->workspace.value(); };
  const auto focused = [&](uint64_t layer, size_t page) {
    const auto tray = view();
    return tray.page == Page::Layers && tray.object_nodes.object == object &&
        tray.object_nodes.page == page && tray.object_nodes.active == layer;
  };
  const auto stage = [&] {
    hand.click(layer_procedural_tile);
    hand.click(tool_slot(2)); hand.point(100, 240); hand.point(100, 320); hand.confirm(true); hand.send();
    hand.click(tool_slot(6));
  };
  const auto staged = [&] {
    const auto tray = view().procedural;
    return tray.back == Page::Layers && tray.options.rows == 1 && tray.options.columns == 1 && tray.options.seed == 2;
  };
  hand.mount(); hand.click(tab(size_t(Page::Nodes))); hand.click(layers_tab);
  check(focused(base_layer, 0), "The sculpt layer graph starts on the original card");
  stage();
  check(view().page == Page::Procedural && view().procedural.can_apply && staged(),
        "Detail prepares a scoped pass from the original layer graph");
  hand.click(asset_tray_back_tile);
  check(focused(base_layer, 0) && archive(doc.copy_volume()) == base,
        "Back restores the source page without changing the sculpt");
  hand.click(layer_procedural_tile);
  check(staged(), "Returning to Detail on the same source remembers the staged pass");

  const auto cancelled_path = directory / "cancelled.dsculpt";
  std::future<void> cancelled_save;
  {
    struct Release { ~Release() { release(); } } guard;
    arm(); auto blocker = doc.save_async(project); await();
    hand.click(procedural_apply_tile);
    hand.click(close_tab); hand.mount(1);
    check(view().owner == 1 && view().page == Page::Procedural && view().procedural.busy && staged(),
          "The other controller recovers the pending Layers pass without losing its staged settings");
    hand.click(asset_tray_save_tile);
    cancelled_save = doc.save_async(cancelled_path);
    hand.click(asset_tray_cancel_tile);
    check(doc.asset_status().cancelling, "Cancel reaches the exact staged layer worker");
    release(); blocker.get();
  }
  ready(doc);
  check(refuses([&] { cancelled_save.get(); }) && !std::filesystem::exists(cancelled_path) &&
        archive(*Scene::load(project).active().volume) == base && archive(doc.copy_volume()) == base &&
        view().page == Page::Procedural && staged(),
        "Cancel keeps the staged pass, leaves the original project exact and rejects its dependent Save");

  std::future<void> ordered;
  {
    struct Release { ~Release() { release(); } } guard;
    arm(); auto blocker = doc.save_async(project); await();
    hand.click(procedural_apply_tile);
    hand.click(asset_tray_save_tile);
    ordered = doc.save_async(directory / "ordered.dsculpt");
    release(); blocker.get();
  }
  ordered.get(); ready(doc);
  const auto result = archive(doc.copy_volume());
  const auto layer = doc.copy_volume().layers().back();
  check(layer.name == "Panels seed 2" && result["sculpt_layers"].size() == object_node_page_size + 1 &&
        archive(*Scene::load(project).active().volume) == result && result["sculpt_mask"] == base["sculpt_mask"],
        "The ordered Save stores the generated layer and preserves the mask");
  for (size_t i = 0; i < object_node_page_size; ++i)
    check(result["sculpt_layers"][i] == base["sculpt_layers"][i], "The pass preserves an original layer exactly");
  check(focused(layer.id, 1), "Apply returns directly to the new layer on its actual second page");
  hand.click(layer_procedural_tile);
  check(focused(layer.id, 1), "The returned graph waits for a neutral controller sample");
  hand.click(layer_procedural_tile);
  check(view().page == Page::Procedural && staged() && view().procedural.source[1] == state()->revision,
        "A second pass starts with the accepted settings for this result");
  hand.click(asset_tray_back_tile);
  check(focused(layer.id, 1) && view().document_enabled[0], "Back restores the generated layer and enables Undo");
  hand.click(node_document_tile(Page::Layers, 0));
  check(archive(doc.copy_volume()) == base, "Undo from Layers restores the exact source field");
  check(focused(base_layer, 0), "Undo from Layers restores the exact source card");
  hand.click(node_document_tile(Page::Layers, 1));
  check(focused(layer.id, 1) && archive(doc.copy_volume()) == result, "Redo restores the generated layer and its page");
  hand.click(node_document_tile(Page::Layers, 0));
  stage();
  {
    struct Release { ~Release() { release(); } } guard;
    arm(); auto blocker = doc.save_async(project); await();
    hand.click(procedural_apply_tile);
    hand.click(close_tab);
    check(!state()->workspace && state()->asset_busy, "The tray can close during accepted detail work");
    release(); blocker.get();
  }
  ready(doc); hand.mount(0);
  check(focused(layer.id, 1) && archive(doc.copy_volume()) == result,
        "Reopening after Apply lands on the generated layer in the same graph");
  hand.click(layer_procedural_tile);
  check(staged(), "The returned layer graph reopens Detail with the accepted parameters");
  hand.aim(procedural_apply_tile); hand.send(0, 0, false, 1);
  doc.select_object(other); hand.send();
  check(view().page == Page::Layers && view().object_nodes.object == object && !view().object_nodes.editable &&
        state()->active_object == other && !state()->asset_busy && archive(*doc.copy_scene().object(object).volume) == result,
        "An intervening mesh choice rejects Apply and returns to the original layers as an inspector");
}
}
extern "C" int __real_fsync(int);
extern "C" int __wrap_fsync(int fd){if(gate.exchange(false)){std::unique_lock lock(mutex);entered=true;changed.notify_all();if(!changed.wait_for(lock,std::chrono::seconds(20),[]{return released;}))return -1;}return __real_fsync(fd);}
int main(int argc,char **argv)try {
  if (argc == 3 && (std::string_view(argv[2]) == "--mounted" || std::string_view(argv[2]) == "--mounted-layer")) {
    if (std::string_view(argv[2]) == "--mounted") mounted(argv[1]);
    else mounted_layer_return(argv[1]);
    std::cout << checks << " mounted detail checks passed\n";
    return 0;
  }
  if(argc==3&&std::string(argv[1])=="--ui-fixture"){Scene s;s.active().volume=std::make_shared<Volume>(sphere());s.save(argv[2]);return 0;}
  if(argc==3&&std::string(argv[1])=="--inspect"){std::cout<<Scene::load(argv[2]).encode().dump()<<'\n';return 0;}
  if (argc == 3 && std::string_view(argv[1]) == "--detail-oracle") {
    auto scene = Scene::load(argv[2]);
    ProceduralSculptOptions options;
    options.rows = options.columns = 1;
    options.seed = 2;
    check(procedural_sculpt_object(scene, scene.active().id, options), "The fixed detail oracle produces geometry");
    // The test runner parses the scene on the last line.
    std::cout << archive(*scene.active().volume).dump() << '\n';
    return 0;
  }
  Document d;d.replace(sphere());ready(d);auto before=archive(d.copy_volume());auto revision=d.frame().state->revision;
  ProceduralSculptOptions options;options.rows=options.columns=3;options.density=1;options.depth=.12f;
  d.apply_procedural_sculpt(options,lease(d));ready(d);check(d.frame().state->error.empty()&&d.copy_volume().layers().size()==2,"Native Document publishes background-generated detail in a separate layer");
  auto result=archive(d.copy_volume());check(result!=before&&d.frame().state->can_undo,"Accepted procedural geometry is visible and undoable");
  check(d.undo()&&!d.frame().state->can_undo&&archive(d.copy_volume())==before,"One Undo restores the exact original source");ready(d);
  check(d.redo()&&archive(d.copy_volume())==result,"One Redo restores exact detail and layer metadata");ready(d);
  auto path=std::filesystem::temp_directory_path()/("dome-procedural-"+std::to_string(getpid())+".dsculpt");d.save(path);
  Document restored;restored.open(path);ready(restored);check(archive(restored.copy_volume())==result&&!restored.frame().state->can_undo,"Save/restart retains generated sculpt geometry and editable layers");
  auto stale=lease(d);d.undo();ready(d);check(refuses([&]{d.apply_procedural_sculpt(options,stale);}),"Stale editor source cannot edit a newer document");
  auto low=options;low.maximum_work=4;d.apply_procedural_sculpt(low);ready(d);
  check(!d.frame().state->error.empty()&&archive(d.copy_volume())==before&&!d.frame().state->can_undo,"Budget failure reports normal status without geometry or history publication");
  options.density=0;d.apply_procedural_sculpt(options);ready(d);check(archive(d.copy_volume())==before&&!d.frame().state->can_undo,"No-op detail creates no history command");options.density=1;
  Document pending;pending.replace(sphere());ready(pending);struct Release{~Release(){release();}} release_guard;
  arm();auto saved=pending.save_async(path);await();pending.apply_procedural_sculpt(options,lease(pending));pending.cancel_asset_work();release();saved.get();ready(pending);
  check(archive(pending.copy_volume())==before&&!pending.frame().state->can_undo,"Cancelled queued procedural operation retains exact source and history");
  arm();saved=pending.save_async(path);await();pending.apply_procedural_sculpt(options,lease(pending));pending.replace(Volume(.07f));release();saved.get();ready(pending);
  check(pending.copy_volume().voxel_size()==.07f&&pending.copy_volume().voxels().empty()&&!pending.frame().state->can_undo,"Stale procedural worker cannot overwrite replacement document");
  Document xr;xr.replace(sphere());ready(xr);Driver hand(xr);hand.open();hand.sector(8);hand.sector(11);hand.sector(9);
  check(xr.frame().state->menu_page==18&&xr.frame().state->menu_enabled[6],"Joystick Objects / Sculpt layers / Procedural reaches enabled detail controls");
  hand.sector(0);check(xr.frame().state->controls.parameter==VrParameter::ProceduralPattern,"Joystick opens large procedural pattern panel");hand.point(520,300);hand.confirm(false);
  check(xr.frame().state->procedural_options.pattern==ProceduralSculptOptions::Pattern::Panels&&archive(xr.copy_volume())==before&&!xr.frame().state->can_undo,"XR Cancel discards staged procedural settings and leaves model/history exact");
  hand.sector(2);check(xr.frame().state->controls.components==2,"Grid panel exposes independent rows and columns");hand.point(100,240);hand.point(100,320);hand.confirm(true);
  check(xr.frame().state->procedural_options.rows==1&&xr.frame().state->procedural_options.columns==1&&!xr.frame().state->can_undo,"Confirmed XR settings update tool configuration without model history");
  auto seed=xr.frame().state->procedural_options.seed;hand.sector(7);check(xr.frame().state->procedural_options.seed==seed+1,"Next seed is usable directly from controller page");
  hand.sector(6);std::cout<<"XR navigation page="<<xr.frame().state->menu_page<<" index="<<xr.frame().state->menu_index<<" busy="<<xr.frame().state->asset_busy<<" enabled="<<xr.frame().state->menu_enabled[6]<<"\n";ready(xr);std::cout<<"XR apply status: error="<<xr.frame().state->error<<" message="<<xr.frame().state->message<<" layers="<<xr.copy_volume().layers().size()<<" seed="<<xr.frame().state->procedural_options.seed<<" density="<<xr.frame().state->procedural_options.density<<"\n";check(xr.frame().state->error.empty()&&xr.copy_volume().layers().size()==2,"Controller Apply performs actual procedural field operation");
  check(xr.undo()&&archive(xr.copy_volume())==before&&!xr.frame().state->can_undo,"Controller detail is exactly one global Undo");ready(xr);hand.open();hand.sector(8);hand.sector(11);hand.sector(9);
  hand.sector(3);hand.point(100,240);hand.frame.focused=false;hand.send();
  check(xr.frame().state->controls.parameter==VrParameter::None&&archive(xr.copy_volume())==before,"Focus loss discards unconfirmed procedural parameter changes");
  check(spatial_action(0,4)==SpatialCommand::Undo&&spatial_action(0,5)==SpatialCommand::Redo&&spatial_parameter(7,7)==VrParameter::SculptResolution,"Root Undo/Redo and resolution navigation remain intact");
  check(d.frame().state->revision>revision,"Only actual accepted edits advance document authority");
  std::filesystem::remove(path);std::cout<<checks<<" procedural native/controller checks passed\n";return 0;
}catch(const std::exception &e){release();std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
