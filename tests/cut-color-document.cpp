// SPDX-License-Identifier: GPL-3.0-or-later
#include "cut-color-fixture.hpp"
#include "dome/document.hpp"
#include <iostream>
#include <sys/stat.h>
using namespace dome;
namespace dome { struct DocumentNativeTestAccess {
 static std::condition_variable *files(Document &d){return &d.file_changed_;}
}; }
namespace {
std::condition_variable *shutdown_condition=nullptr;
thread_local bool destroying=false;
std::mutex shutdown_mutex;std::condition_variable shutdown_changed;bool shutdown_entered=false;

size_t checks=0;
void check(bool yes,const char *why){if(!yes)throw std::runtime_error(why);++checks;std::cout<<"PASS "<<why<<std::endl;}
struct Gate {
  std::mutex mutex;std::condition_variable changed;bool armed=false;size_t entered=0,released=0;
  void arm(){std::lock_guard lock(mutex);armed=true;entered=released=0;}
  void stop(){std::unique_lock lock(mutex);if(!armed)return;auto ticket=++entered;changed.notify_all();changed.wait(lock,[&]{return !armed||released>=ticket;});}
  void wait(size_t ticket=1){std::unique_lock lock(mutex);if(!changed.wait_for(lock,std::chrono::seconds(10),[&]{return entered>=ticket;}))throw std::runtime_error("Save barrier not entered");}
  void advance(){std::lock_guard lock(mutex);++released;changed.notify_all();}
  void release(){std::lock_guard lock(mutex);armed=false;changed.notify_all();}
} gate, cut_gate;
struct Release{Gate &target = gate; ~Release(){target.release();}};
struct Controller{
 Document &d;SpatialFrame frame;
 Controller(Document &doc):d(doc){frame.focused=frame.head_valid=true;frame.head.position={0,1.6f,0};frame.hands[1].tracked.valid=true;send();}
 void send(float x=0,float y=0,bool press=false){++frame.sequence;frame.time+=.02;auto &h=frame.hands[1];h.x=x;h.y=y;h.joystick=press;d.submit(frame);if(!d.wait_input())throw std::runtime_error("Controller input stalled");}
 void open(){send(0,0,true);send();}
 void sector(int index){float angle=index*6.283185307f/12;send(std::cos(angle),std::sin(angle));send(std::cos(angle),std::sin(angle),true);send();}
};
void ready(Document &d){check(d.wait_cut()&&d.wait_mesh()&&d.frame().state->error.empty()&&d.frame().state->cut&&d.frame().state->cut->preview,"Native current-color source/preview prepares on real workers");}
void outputs(Document &d,const Scene &source){
 auto scene=d.copy_scene();check(scene.objects().size()==3&&scene.active().polygon&&scene.active().polygon->colors,"Native accepted cut creates current-field shell and independent cap");
 auto shell=scene.active().id;auto cap=scene.objects().back().id;
 check(scene.active().polygon->colors->source_owner()==source.active().polygon->colors->source_owner()&&scene.active().polygon->origin->shape_source==source.active().shape_source,"Native worker retains exact shared field basis and complete original shape capsule");
 check(d.frame().state->selected_objects==std::vector<uint64_t>{shell}&&d.object_editable(shell)&&!d.object_editable(cap),"Accepted shell is selected/editable while the unselected cap remains a read-only ghost");
 std::array<uint64_t,1> choose{cap};d.select_objects(choose);
 check(d.object_editable(cap)&&!d.object_editable(shell),"Explicit selection transfers edit authority to the new cap without changing stored visibility");
 choose[0]=shell;d.select_objects(choose);
}

struct TrayInput {
  Document &document;
  SpatialFrame frame;
  size_t pointer = 1;
  explicit TrayInput(Document &doc) : document(doc) {
    frame.focused = frame.head_valid = true;
    frame.head.position = {0, 1.6f, 0};
    for (auto &hand : frame.hands) {
      hand.tracked.valid = hand.tracked.aimValid = true;
      hand.tracked.grip.position = {-.8f, 1.4f, -.4f};
      hand.tracked.aim = hand.tracked.grip;
    }
    send();
  }
  void send() {
    ++frame.sequence;
    frame.time += .04;
    document.submit(frame);
    if (!document.wait_input()) throw std::runtime_error("Cut tray input timed out");
  }
  void mount(size_t hand = 0) {
    send();
    auto &owner = frame.hands[hand];
    owner.tracked.squeeze = 1; send();
    owner.joystick = true; send();
    owner.tracked.squeeze = 0; owner.joystick = false; send();
  }
  void aim(spatial_workspace::Tile tile) {
    const auto state = document.frame().state;
    const auto &view = state->workspace.value();
    pointer = 1 - view.owner;
    aim(view.panel, tile.x + tile.width / 2, tile.y + tile.height / 2);
  }
  void aim(CanvasTransform panel, float u, float v) {
    frame.hands[pointer].tracked.aim = {ob::transform(panel, {(u-.5f)*.6f, (.5f-v)*.6f, .32f}), panel.orientation, 1};
    send();
  }
  void trigger(float value) { frame.hands[pointer].tracked.trigger = value; send(); }
  void click(spatial_workspace::Tile tile) { aim(tile); trigger(1); trigger(0); }
};

void mounted_cut(const std::filesystem::path &directory, bool from_nodes) {
  using namespace spatial_workspace;
  auto source = cut_color_fixture::scene();
  const auto original = source.active().id;
  const auto source_group = from_nodes ? source.add_group("Painted parts") : 0;
  source.active().group = source_group;
  const auto baseline = source.encode();
  const auto project = directory / "mounted-cut.dsculpt";
  source.save(project);
  Document doc;
  doc.open(project);
  if (!doc.wait_mesh()) throw std::runtime_error("Cut tray failed to load its source");
  TrayInput input(doc);
  const auto state = [&] { return doc.frame().state; };
  const auto view = [&] { return state()->workspace.value(); };
  const auto focused = [&](uint64_t object, uint64_t group) {
    const auto tray = view();
    return tray.page == Page::Nodes && tray.draft.kind == Draft::None && !tray.cut_committing &&
        tray.graph.selected == NodeKey{object, false} && tray.graph.children_of == group &&
        tray.graph.transform_mode == TransformMode::Rotate;
  };
  const auto begin = [&] {
    if (!state()->workspace) input.mount();
    if (from_nodes) {
      input.click(tab(size_t(Page::Nodes)));
      if (view().graph.children_of != source_group) {
        input.click(graph_control(ShowParent));
        check(!view().graph.can_cut, "A group card cannot start a cut on its active child");
        input.click(graph_control(ShowChildren));
        const auto graph = view().graph;
        const auto part = std::ranges::find(graph.nodes, NodeKey{original, false}, &Node::key);
        if (part == graph.nodes.end()) throw std::runtime_error("Expected a cut source card in its group");
        input.click(node_tile(graph, *part));
        input.click(graph_control(RotateMode));
      }
      check(focused(original, source_group) && view().graph.can_cut, "The active editable Nodes card offers Plane cut");
      input.click(node_cut_tile);
    } else {
      input.click(tab(size_t(Page::Functions)));
      input.click(function_cut_tile);
    }
    ready(doc);
  };
  const auto apply = tool_slot(8);
  const auto discard = tool_slot(9);
  const auto ordinary_functions = [&] {
    return view().page == Page::Functions && view().draft.kind == Draft::None && !view().cut_committing;
  };
  begin();
  check(view().page == Page::Functions && view().draft.kind == Draft::Cut &&
        view().topology_return_to_nodes == from_nodes && !tab_enabled(view(), Page::Nodes),
        "The native cut draft remembers its starting tray and suspends scene graph edits");
  input.click(tool_slot(2));
  check(state()->workspace->cut_placing == 1, "The pointer hand owns direct placement");
  const auto canvas = state()->canvas;
  input.frame.hands[1].tracked.grip = {ob::transform(canvas, {0, 0, .048f}), canvas.orientation, 1};
  input.click({1.15f, .4f, .02f, .02f});
  ready(doc);
  const auto placement = state()->cut->settings;
  check(std::abs(placement.offset_mm - 48) < .01f && std::abs(placement.yaw - 90) < .01f,
        "A deliberately off-panel press sets position and normal from the authorized grip");
  input.click(tool_slot(2));
  input.frame.hands[1].tracked.aimValid = false;
  input.send();
  input.frame.hands[1].tracked.aimValid = true;
  input.send();
  check(!state()->workspace->cut_placing && state()->cut->settings.offset_mm == placement.offset_mm,
        "Tracking loss clears placement without changing the last accepted preview");
  const auto draft = state()->workspace->draft;
  const auto original_history = state()->cut->history;
  input.click(tool_slot(5));
  check(!state()->workspace && state()->controls.parameter == VrParameter::CutOffset,
        "Offset opens the shared tracked parameter editor");
  input.aim(state()->panel, .27f, .951f); input.trigger(1); input.trigger(0); input.send();
  check(state()->workspace && state()->workspace->draft == draft && view().topology_return_to_nodes == from_nodes &&
        state()->cut->settings.offset_mm == placement.offset_mm && state()->cut->history == original_history,
        "Parameter Cancel returns to the same mounted cut draft and history");
  input.click(tool_slot(4)); ready(doc);
  check(!state()->cut->settings.cap, "The mounted cap control updates the native preview");
  input.click(tab(size_t(Page::History)));
  input.click(history_node(0)); ready(doc);
  check(state()->cut->settings.cap, "Mounted History undoes the cut draft's own edits");
  input.click(history_node(2)); ready(doc);
  check(!state()->cut->settings.cap, "Mounted History redoes the cut draft's own edits");
  check(state()->cut->history->states == std::vector<std::string_view>{"Initial plane", "Place with hand", "Disable cap"} &&
        state()->cut->history->current == 2,
        "Draft cards name the initial plane, tracked placement and cap edit");
  const auto latest = state()->cut->settings;
  for (int i = 1; i <= 5; ++i) {
    auto settings = latest;
    settings.offset_mm -= i;
    doc.edit_cut(settings);
  }
  doc.edit_cut(latest); ready(doc);
  check(view().history.pages == 2 && view().history.page == 1 && state()->cut->history->current == 8,
        "History follows the current plane to its second page after successive edits");
  input.click(history_page_tile(false));
  const auto checkpoint_request = state()->cut->request;
  input.aim(history_card_tile(0)); input.trigger(1);
  input.aim(history_card_tile(1)); input.trigger(0);
  check(state()->cut->request == checkpoint_request && state()->cut->history->current == 8,
        "Releasing over a different card keeps the current plane and preview request");
  input.aim(history_card_tile(0)); input.trigger(1);
  input.frame.hands[1].tracked.aimValid = false; input.send();
  input.frame.hands[1].tracked.aimValid = true; input.trigger(0);
  check(state()->cut->request == checkpoint_request && state()->cut->history->current == 8,
        "Losing aim before release clears the checkpoint gesture");
  input.aim(history_card_tile(0)); input.trigger(1);
  auto newer = latest;
  newer.offset_mm += 2;
  doc.edit_cut(newer); ready(doc);
  input.trigger(0);
  check(state()->cut->history->current == 9 && state()->cut->request == checkpoint_request + 1 &&
        state()->cut->preview->settings.offset_mm == newer.offset_mm,
        "An edit made during a card press invalidates the captured checkpoint");
  input.click(close_tab);
  input.mount(1);
  check(view().page == Page::History && view().history.page == 0 && view().owner == 1 &&
        view().topology_return_to_nodes == from_nodes && view().draft == draft,
        "The other hand reopens the older History page on the same cut draft");
  const auto before_jump = state()->cut->request;
  input.click(history_card_tile(0)); ready(doc);
  check(state()->cut->history->current == 0 && state()->cut->request == before_jump + 1 &&
        state()->cut->preview_request == state()->cut->request && state()->cut->preview->settings.cap &&
        state()->cut->preview->settings.yaw == 0 && doc.copy_scene().encode() == baseline,
        "A direct jump restores the initial plane in one preview request and preserves the accepted scene");
  input.click(history_page_tile(true));
  input.click(history_card_tile(2)); ready(doc);
  check(state()->cut->history->current == 8 && state()->cut->request == before_jump + 2 &&
        !state()->cut->preview->settings.cap && state()->cut->preview->settings.offset_mm == latest.offset_mm,
        "Jumping forward across pages restores the authored cap and physical placement");
  input.click(history_page_tile(false)); input.click(history_card_tile(2));
  const bool visited_earlier_plane = state()->cut->history->current == 2;
  input.click(history_page_tile(true)); input.click(history_card_tile(2));
  check(visited_earlier_plane && state()->cut->history->current == 8 && state()->cut->request == before_jump + 2,
        "Identical planes at different checkpoints move the cursor without restarting the preview");
  auto branch = latest;
  branch.offset_mm -= 2;
  doc.edit_cut(branch);
  doc.edit_cut(latest); ready(doc);
  check(state()->cut->history->current == 10 && state()->cut->history->states.size() == 11 && !state()->cut->can_redo,
        "Editing from an older plane replaces its discarded redo path");
  input.click(close_tab); input.mount();
  input.click(tab(size_t(Page::Functions)));
  input.aim(apply); input.trigger(1);
  input.aim(tool_slot(7)); input.trigger(0);
  check(state()->cut && !state()->asset_busy && doc.copy_scene().encode() == baseline,
        "Releasing Apply away from its button never admits a cut or changes the source");
  input.aim(apply); input.trigger(1);
  input.frame.hands[1].tracked.aimValid = false;
  input.send();
  input.frame.hands[1].tracked.aimValid = true;
  input.trigger(0);
  check(state()->cut && !state()->asset_busy && doc.copy_scene().encode() == baseline,
        "Releasing Apply after losing aim tracking leaves the original scene intact");
  input.click(discard);
  check(!state()->cut && (from_nodes ? focused(original, source_group) : ordinary_functions()) &&
        !state()->can_undo && doc.copy_scene().encode() == baseline,
        "Discard restores the exact source without adding document history");
  const auto cancelled_path = directory / "cancelled.dsculpt";
  std::future<void> cancelled_save;
  CutSettings staged;
  {
    gate.arm();
    Release guard;
    auto blocker = doc.save_async(project);
    gate.wait();
    begin();
    staged = state()->cut->settings;
    const auto accepted_draft = view().draft;
    input.click(apply);
    check(state()->workspace->cut_committing && state()->can_cancel_asset && state()->can_save_after_asset,
          "The tracked tray stays mounted with Cancel and ordered Save during background Apply");
    auto &old = input.frame.hands[0].tracked;
    old.valid = old.aimValid = false; old.trigger = 1; input.send();
    check(!state()->workspace && state()->asset_busy, "Losing the tray holder leaves the accepted cut running");
    input.mount(1);
    check(view().owner == 1 && view().page == Page::Functions && view().draft == accepted_draft &&
          view().topology_return_to_nodes == from_nodes && view().cut_committing &&
          state()->can_cancel_asset && state()->can_save_after_asset,
          "The other hand reopens progress and ordered Save for the same cut draft");
    old.valid = old.aimValid = true;
    input.aim(asset_tray_cancel_tile);
    check(view().owner == 1 && view().cut_committing && !doc.asset_status().cancelling,
          "A trigger still held when the original hand returns cannot cancel the recovered job");
    input.trigger(0);
    input.click(asset_tray_save_tile);
    cancelled_save = doc.save_async(cancelled_path);
    input.click(asset_tray_cancel_tile);
    check(doc.asset_status().cancelling, "Cancel reaches the admitted cut job");
    gate.release();
    blocker.get();
  }
  check(doc.wait_asset() && state()->cut && !state()->workspace->cut_committing && doc.copy_scene().encode() == baseline,
        "Cancel work returns to the editable draft and its exact original scene");
  bool save_rejected = false;
  try { cancelled_save.get(); } catch (const std::exception &) { save_rejected = true; }
  const auto settings = state()->cut->settings;
  check(save_rejected && !std::filesystem::exists(cancelled_path) && Scene::load(project).encode() == baseline &&
        settings.offset_mm == staged.offset_mm && settings.cap == staged.cap && view().topology_return_to_nodes == from_nodes,
        "Cancel rejects dependent Save and preserves the original project and staged plane for retry");
  if (!state()->cut->settings.cap) { input.click(tool_slot(4)); ready(doc); }
  {
    cut_gate.arm();
    Release guard{cut_gate};
    input.click(apply);
    cut_gate.wait();
    input.click(close_tab); input.mount();
    check(view().owner == 0 && view().cut_committing && state()->can_save_after_asset,
          "The first hand can remount the retry accepted on the second hand");
    input.click(asset_tray_save_tile);
  }
  check(doc.wait_asset() && doc.wait_mesh() && !state()->cut && state()->workspace &&
        (from_nodes ? view().page == Page::Nodes : ordinary_functions()),
        "Accepted worker publication exits the draft and restores the originating workflow");
  const auto accepted = doc.copy_scene();
  check(accepted.objects().size() == 3 && !accepted.objects().front().visible &&
        state()->selected_objects == std::vector<uint64_t>{accepted.active().id},
        "The cut retains the source behind a selected shell and separate cap");
  if (!from_nodes) {
    input.send();
    input.click(tab(size_t(Page::Nodes)));
  }
  check(from_nodes ? focused(accepted.active().id, accepted.active().group) :
        view().graph.selected == NodeKey{accepted.active().id, false},
        "Nodes opens on the accepted shell");
  input.click(tab(size_t(Page::History)));
  check(state()->workspace->previous_edit == Edit::PlaneCut, "Document History names the published edit");
  check(doc.undo() && doc.copy_scene().encode() == baseline && state()->selected_objects.empty() &&
        doc.redo() && doc.copy_scene().encode() == accepted.encode() &&
        state()->selected_objects == std::vector<uint64_t>{accepted.active().id},
        "Document Undo and Redo restore the exact scene and selection");
  doc.save_async(directory / "cut-save-drained.dsculpt").get();
  check(Scene::load(project).encode() == accepted.encode(), "The mounted ordered Save stored the accepted cut");
  if (from_nodes) {
    input.click(tab(size_t(Page::Nodes)));
    input.click(node_document_tiles[0]);
    check(focused(original, source_group) && doc.copy_scene().encode() == baseline,
          "Undo from Nodes follows the restored source card into its original group");
    input.click(node_document_tiles[1]);
    check(focused(accepted.active().id, accepted.active().group) && doc.copy_scene().encode() == accepted.encode(),
          "Redo from Nodes follows the restored shell into the cut group");
  }
  check(doc.undo(), "The painted guide is available for a second cut");
  {
    gate.arm();
    Release guard;
    auto blocker = doc.save_async(project);
    gate.wait();
    begin();
    input.click(apply);
    input.click(close_tab);
    check(!state()->workspace && state()->asset_busy, "The tray can close during accepted cut work");
    gate.release();
    blocker.get();
  }
  check(doc.wait_asset() && doc.copy_scene().encode() == accepted.encode(),
        "With the tray closed, the cut publishes the same retained source, shell and cap");
  input.mount(1);
  check(view().owner == 1 && (from_nodes ? focused(accepted.active().id, accepted.active().group) :
        ordinary_functions() && view().graph.selected == NodeKey{accepted.active().id, false} &&
        view().graph.children_of == accepted.active().group),
        "Reopening after Apply restores the origin and focuses the shell inside the cut group");
}
}
using CutPublisher = CutPublishReport(Scene &, const CutPreview &, const BakeSource &, uint32_t,
                                      const std::function<bool()> &, const std::function<void(float)> &);
CutPublisher real_cut
    asm("__real__ZN4dome11publish_cutERNS_5SceneERKNS_10CutPreviewERKNS_10BakeSourceEjRKSt8functionIFbvEERKS8_IFvfEE");
CutPublisher wrapped_cut
    asm("__wrap__ZN4dome11publish_cutERNS_5SceneERKNS_10CutPreviewERKNS_10BakeSourceEjRKSt8functionIFbvEERKS8_IFvfEE");
CutPublishReport wrapped_cut(Scene &scene, const CutPreview &preview, const BakeSource &source, uint32_t resolution,
                           const std::function<bool()> &cancelled, const std::function<void(float)> &progress) {
  cut_gate.stop();
  return real_cut(scene, preview, source, resolution, cancelled, progress);
}
extern "C" int __real_fsync(int);
extern "C" int __wrap_fsync(int fd){struct stat status{};if(!fstat(fd,&status)&&S_ISREG(status.st_mode))gate.stop();return __real_fsync(fd);}
extern "C" void __real__ZNSt18condition_variable4waitERSt11unique_lockISt5mutexE(std::condition_variable *,std::unique_lock<std::mutex> &);
extern "C" void __wrap__ZNSt18condition_variable4waitERSt11unique_lockISt5mutexE(std::condition_variable *condition,std::unique_lock<std::mutex> &lock) {
 if(destroying&&condition==shutdown_condition){std::lock_guard ready(shutdown_mutex);shutdown_entered=true;shutdown_changed.notify_all();}
 __real__ZNSt18condition_variable4waitERSt11unique_lockISt5mutexE(condition,lock);
}
int main(int argc,char **argv)try{
 std::filesystem::path directory=argc>1?argv[1]:std::filesystem::temp_directory_path()/"dome-colored-cut-doc";std::filesystem::create_directories(directory);
 const std::string_view mode = argc > 2 ? argv[2] : "";
 if (mode == "--mounted" || mode == "--mounted-nodes") {
   mounted_cut(directory, mode == "--mounted-nodes");
   return 0;
 }
 for(bool affine:{false,true})for(bool pose:{false,true}){
  auto original=cut_color_fixture::scene(true,affine);if(pose)cut_color_fixture::pose(original);auto baseline=original.encode();
  Document d;d.replace(original.snapshot());d.configure_selection(true);std::array<uint64_t,1> choose{original.active().id};d.select_objects(choose);d.configure_selection(false);
  check(d.wait_mesh()&&d.frame().state->can_cut,"Real native readiness enables the supported current-field plane cut");
  d.begin_cut();ready(d);auto immutable=d.frame().surface;auto settings=d.frame().state->cut->settings;settings.offset_mm=31;d.edit_cut(settings);ready(d);
  check(d.copy_scene().encode()==baseline&&!immutable->source_colors.empty(),"Immutable clipping previews retain RGBA and never change source authority");
  d.end_cut(false);check(d.copy_scene().encode()==baseline&&!d.frame().state->can_undo&&!d.frame().surface->clipped_object,"Cancel restores exact source and leaves no history");
  d.begin_cut();ready(d);settings=d.frame().state->cut->settings;settings.offset_mm=31;d.edit_cut(settings);ready(d);d.end_cut(true);
  auto file=directory/("accepted-"+std::to_string(affine)+"-"+std::to_string(pose)+".dsculpt");auto saving=d.save_async(file);saving.get();
  check(d.wait_asset()&&d.wait_mesh()&&!d.frame().state->cut&&d.frame().state->error.empty(),"Immediate ordered Save drains accepted colored-cut work");outputs(d,original);
  auto accepted=d.copy_scene().encode();check(Scene::load(file).encode()==accepted,"Disk restart equals the actual accepted scene rather than its pre-Apply snapshot");
  check(d.undo()&&d.copy_scene().encode()==baseline&&!d.frame().state->can_undo,"Exactly one global Undo restores all original field, pose, paint, placement and visibility");
  check(d.redo()&&d.copy_scene().encode()==accepted,"Redo restores exact accepted color/cap/source authority");
  d.restore_polygon_source();check(d.wait_asset()&&d.copy_scene().active().painted->encode()==original.active().painted->encode(),"Actual Restore source command recovers retained editable paint and original UVs");
 }
 // A real preceding fsync holds accepted work; Cancel/retry exercise its own
 // asset lease instead of relying on a slow machine or arbitrary delay.
 for(bool controller:{false,true}){
  auto original=cut_color_fixture::scene(true,true);auto encoded=original.encode();Document d;Release release;d.replace(original.snapshot());
  auto previous=directory/(controller?"previous-controller.dsculpt":"previous-native.dsculpt");gate.arm();auto saving=d.save_async(previous);gate.wait();
  d.begin_cut();ready(d);auto preview=d.frame().state->cut->preview;d.end_cut(true);
  check(d.frame().state->asset_busy&&d.frame().state->cut->committing&&d.asset_status().cancellable,"Accepted colored cut owns its guarded cancellable worker lease behind an earlier Save");
  if(controller){Controller hand(d);hand.open();check(d.frame().state->menu_page==17&&d.frame().state->menu_enabled[11],"Controller opens real page17 with accepted-work Cancel enabled");hand.sector(11);}else d.end_cut(false);
  check(d.asset_status().cancelling,"Native/controller Cancel targets the accepted cut lease");gate.release();saving.get();check(d.wait_asset(),"Cancellation drains the accepted worker");
  check(d.copy_scene().encode()==encoded&&d.frame().state->cut&&d.frame().state->cut->preview==preview&&!d.frame().state->cut->committing,"Cancellation retains the exact editable draft, original RGBA and source graph");
  d.end_cut(true);d.finish_spatial();auto file=directory/(controller?"retry-controller.dsculpt":"retry-native.dsculpt");d.save_async(file).get();
  check(d.wait_asset()&&!d.frame().state->cut&&Scene::load(file).encode()==d.copy_scene().encode()&&d.undo()&&d.copy_scene().encode()==encoded,"Retry, spatial shutdown and ordered Save commit one exact source-retaining transaction");
 }
 {
  auto original=cut_color_fixture::scene();auto encoded=original.encode();Document d;d.replace(original);Controller hand(d);hand.open();hand.sector(8);hand.sector(9);hand.sector(4);hand.sector(0);ready(d);
  hand.open();hand.sector(7);d.finish_spatial();check(d.wait_asset()&&!d.frame().state->cut&&d.copy_scene().objects().size()==3&&d.undo()&&d.copy_scene().encode()==encoded,"Joystick-only page17 Apply survives shutdown and preserves exact one-Undo original");
 }
 {
  auto original=cut_color_fixture::scene();auto encoded=original.encode();Document d;d.replace(original);d.begin_cut();ready(d);auto settings=d.frame().state->cut->settings;settings.offset_mm=-1000;d.edit_cut(settings);ready(d);d.end_cut(true);
  check(!d.frame().state->cut&&d.copy_scene().encode()==encoded&&!d.frame().state->can_undo,"Exact no-op colored cut closes without output IDs or history");
  d.begin_cut();d.replace(original);check(d.wait_cut()&&!d.frame().state->cut&&d.copy_scene().encode()==encoded,"A newer document generation rejects stale source/preview publication");
 }
 // Save owns the accepted cut endpoint even when a later Undo happens before
 // its disk fsync completes. Both regular-file barriers are observed, not timed.
 {
  auto original=cut_color_fixture::scene(true);auto encoded=original.encode();Document d;Release release;d.replace(original);
  gate.arm();auto earlier=d.save_async(directory/"endpoint-before.dsculpt");gate.wait();d.begin_cut();ready(d);d.end_cut(true);auto path=directory/"endpoint-after.dsculpt";auto saving=d.save_async(path);
  gate.advance();earlier.get();gate.wait(2);auto accepted=d.copy_scene().encode();check(d.undo()&&d.copy_scene().encode()==encoded,"Undo after accepted publication restores original while its captured Save is writing");
  gate.release();saving.get();check(Scene::load(path).encode()==accepted&&d.copy_scene().encode()==encoded&&d.frame().state->dirty,"Pending Save writes its exact accepted cut endpoint without marking a later Undo clean");
 }
 for(bool replace:{false,true}){
  auto original=cut_color_fixture::scene(true);auto encoded=original.encode();Document d;Release release;d.replace(original);auto path=directory/(replace?"stale-cut-save.dsculpt":"cancelled-cut-save.dsculpt");original.save(path);
  gate.arm();auto earlier=d.save_async(directory/"failure-before.dsculpt");gate.wait();d.begin_cut();ready(d);d.end_cut(true);auto saving=d.save_async(path);
  if(replace)d.replace(original);else d.end_cut(false);
  gate.release();earlier.get();bool failed=false;try{saving.get();}catch(const std::exception&){failed=true;}
  check(failed&&Scene::load(path).encode()==encoded&&d.copy_scene().encode()==encoded,"Cancelled or newer-generation cut fails dependent Save without writing any stale scene or changing original authority");
  if(d.frame().state->cut)d.end_cut(false);
 }
 {
  auto original=cut_color_fixture::scene(true);std::future<void> saving;
  auto d=std::make_unique<Document>();Release release;d->replace(original);gate.arm();auto earlier=d->save_async(directory/"teardown-before.dsculpt");gate.wait();d->begin_cut();ready(*d);d->end_cut(true);auto path=directory/"teardown-accepted.dsculpt";saving=d->save_async(path);
  shutdown_condition=DocumentNativeTestAccess::files(*d);shutdown_entered=false;
  std::thread teardown([&]{destroying=true;d.reset();destroying=false;});
  bool entered=false;{std::unique_lock lock(shutdown_mutex);entered=shutdown_changed.wait_for(lock,std::chrono::seconds(10),[]{return shutdown_entered;});}
  gate.release();teardown.join();earlier.get();saving.get();check(entered&&Scene::load(path).objects().size()==3,"Destruction observes the actual pending-cut predicate wait and drains accepted cut plus ordered Save before stopping workers");
 }
 {
  auto original=cut_color_fixture::scene();cut_color_fixture::pose(original);Document d;d.replace(original);check(d.wait_mesh(),"Saved pose prepares before selected-key mode test");auto encoded=d.copy_scene().encode();
  d.configure_shape_sculpt(true);check(d.wait_mesh()&&d.frame().state->shape_sculpt&&!d.frame().state->can_cut,"Selected-key editing disables cut readiness instead of advertising a saved-weight fallback");
  bool refused=false;try{d.begin_cut();}catch(const std::logic_error&){refused=true;}
  check(refused&&d.copy_scene().encode()==encoded&&!d.frame().state->cut&&d.frame().state->shape_sculpt,"Direct Cut API refuses selected-key mode without modifying source, pose, history or mode");
  d.configure_shape_sculpt(false);check(d.wait_mesh()&&d.frame().state->can_cut&&d.copy_scene().encode()==encoded,"Finishing key mode restores cut readiness and exact saved pose");
  d.edit_scene("Explicit authoritative shape weight one",[](Scene &scene,const auto &){auto pose=*scene.active().deformation;pose.morph_weights={1};scene.set_deformation(scene.active().id,std::move(pose));});
  check(d.wait_asset()&&d.wait_mesh()&&d.frame().state->can_cut,"Explicit authoritative weight one is a supported actual cut pose");auto weighted=d.copy_scene().encode();
  d.begin_cut();ready(d);d.end_cut(true);check(d.wait_asset()&&!d.frame().state->cut&&d.frame().state->error.empty()&&d.copy_scene().active().polygon->origin->deformation->morph_weights==std::vector<float>{1}&&d.undo()&&d.copy_scene().encode()==weighted,"Cut uses explicit saved weight one and retains its exact source in one undoable transaction");
 }
 // A private cut permit, not generic scene editing, owns structural handoff.
 for(bool controller:{false,true})for(bool cap:{false,true}){
  auto original=cut_color_fixture::scene(true,true);auto source=original.active().id;
  auto group=original.add_group("Protected group");auto other=original.add("Read-only neighbor",Volume{});
  original.object(other).group=group;original.object(other).locked=true;original.select(source);auto encoded=original.encode();
  Document d;Release release;d.replace(original);d.configure_object_grab(true,true);d.hold_object(source);
  check(d.wait_mesh()&&d.frame().state->can_cut&&d.object_editable(source)&&!d.object_editable(other),"Held isolated source advertises the real supported cut path");
  d.edit_scene("Untrusted structural edit",[](Scene &scene,const auto &){scene.add("Unauthorized child",Volume{});});
  check(d.wait_asset()&&!d.frame().state->error.empty()&&d.copy_scene().encode()==encoded&&d.frame().state->held_object==source,"Generic isolated edit_scene still refuses structural additions without a typed cut permit");
  d.begin_cut();ready(d);auto settings=d.frame().state->cut->settings;settings.offset_mm=31;settings.cap=cap;d.edit_cut(settings);ready(d);d.end_cut(false);
  check(d.copy_scene().encode()==encoded&&d.frame().state->held_object==source&&!d.frame().state->can_undo,"Cancelling held cut preserves exact source, IDs, hold and history");
  d.begin_cut();ready(d);settings=d.frame().state->cut->settings;settings.offset_mm=31;settings.cap=cap;d.edit_cut(settings);ready(d);
  if(controller){Controller hand(d);hand.open();check(d.frame().state->menu_page==17&&d.frame().state->menu_enabled[7],"Held controller workspace exposes enabled guarded Apply");hand.sector(7);}else d.end_cut(true);
  auto path=directory/("held-"+std::to_string(controller)+"-"+std::to_string(cap)+".dsculpt");d.save_async(path).get();
  check(d.wait_asset()&&d.wait_mesh()&&d.frame().state->error.empty()&&!d.frame().state->cut,"Held structural cut and immediate Save publish through accepted worker ordering");
  auto after=d.copy_scene();auto shell=after.active().id;auto accepted=after.encode();auto state=d.frame().state;
  check(state->held_object==shell&&state->selected_objects==std::vector<uint64_t>{shell}&&d.object_editable(shell)&&state->isolate_held,"Validated shell becomes the sole held, selected editable output");
  bool ghosts=true;for(const auto &o:state->objects)if(o.id!=shell){ghosts&=!o.editable;if(o.visible)ghosts&=o.ghost;}
  check(ghosts&&after.object(other).locked&&after.object(other).group==group&&Scene::load(path).encode()==accepted,"Authenticated caps and all existing neighbors remain read-only ghosts, with exact restartable scene");
  check(d.undo()&&d.copy_scene().encode()==encoded&&d.frame().state->held_object==source&&d.object_editable(source)&&!d.frame().state->can_undo,"One Undo restores exact source IDs, placement, capsules and corresponding held endpoint");
  check(d.redo()&&d.copy_scene().encode()==accepted&&d.frame().state->held_object==shell&&d.object_editable(shell),"Redo restores exact cut and transfers only the matching held endpoint");
  d.release_held_object();check(d.undo()&&!d.frame().state->held_object&&d.copy_scene().encode()==encoded,"Explicit unhold remains unheld through cut history rather than reviving an old permission");
 }
 for(bool unhold:{false,true}){
  auto original=cut_color_fixture::scene(true,true);auto encoded=original.encode();Document d;Release release;d.replace(original);d.configure_object_grab(true,true);d.hold_object(original.active().id);
  gate.arm();auto before=d.save_async(directory/"held-cancel-before.dsculpt");gate.wait();d.begin_cut();ready(d);d.end_cut(true);auto dependent=d.save_async(directory/"held-cancel-after.dsculpt");
  if(unhold)d.release_held_object();else d.end_cut(false);gate.release();before.get();bool failed=false;try{dependent.get();}catch(const std::exception&){failed=true;}
  check(d.wait_asset()&&failed&&d.copy_scene().encode()==encoded&&!d.frame().state->can_undo&&d.frame().state->held_object==(unhold?0:original.active().id),"Accepted held-cut cancellation or explicit-unhold race preserves original scene/history and fails dependent Save");
 }

 std::cout<<checks<<" native/controller colored cut checks\n";return 0;
}catch(const std::exception &e){gate.release();std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
