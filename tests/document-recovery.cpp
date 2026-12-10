// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/source-placement.hpp"
#include "../src/spatial-text-grid.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <semaphore>
#include <unistd.h>
using namespace dome;
using namespace std::chrono_literals;
namespace {
std::atomic_bool hold_recovery_load = false;
std::binary_semaphore recovery_load_entered{0}, recovery_load_released{0};
struct HoldFileLoad {
  HoldFileLoad() { hold_recovery_load = true; }
  ~HoldFileLoad() {
    hold_recovery_load = false;
    recovery_load_released.release();
  }
  void wait_until_loading() {
    if (!recovery_load_entered.try_acquire_for(10s))
      throw std::runtime_error("File worker did not reach project verification");
  }
};
void wait_for_load_gate() {
  if (hold_recovery_load.exchange(false)) {
    recovery_load_entered.release();
    if (!recovery_load_released.try_acquire_for(20s)) throw std::runtime_error("Project load test gate timed out");
  }
}

void check(bool ok, const char *message) {
  if (!ok) throw std::runtime_error(message);
  std::cout << "PASS " << message << '\n';
}
template<class F> void wait(F condition) {
  auto deadline = std::chrono::steady_clock::now() + 10s;
  while (!condition()) {
    if (std::chrono::steady_clock::now() >= deadline)
      throw std::runtime_error("Recovery operation timed out");
    std::this_thread::sleep_for(10ms);
  }
}
struct Driver {
  Document &doc;
  SpatialFrame frame;
  size_t pointer = 1;
  Driver(Document &d) : doc(d) {
    frame.focused = frame.head_valid = true;
    frame.head.position = {0, 1.6f, 0};
    frame.hands[1].tracked.valid = true;
    frame.hands[1].tracked.grip.position = {0, 1.48f, -.5f};
    send();
  }
  void send(float x = 0, float y = 0, bool click = false) {
    ++frame.sequence; frame.time += .05;
    frame.hands[pointer].x = x; frame.hands[pointer].y = y;
    frame.hands[pointer].joystick = click;
    doc.submit(frame);
    if (!doc.wait_input()) throw std::runtime_error("Input worker timed out");
  }
  void sector(int i) {
    float a = i * 3.14159265358979323846f / 6;
    send(std::cos(a), std::sin(a));
    send(std::cos(a), std::sin(a), true); send();
  }
  void recovery() {
    send(); send(0, 0, true); send();
    sector(8); sector(11); sector(10);
    check(doc.frame().state->menu_page == 8, "Joystick reaches native recovery page");
  }
  void mount(size_t owner = 0) {
    pointer = 1 - owner;
    auto &holder = frame.hands[owner];
    holder.tracked.valid = true;
    holder.tracked.grip.position = {owner == 0 ? -.55f : .55f, 1.4f, -.40f};
    send();
    holder.tracked.squeeze = 1; send();
    holder.joystick = true; send();
    holder.tracked.squeeze = 0; holder.joystick = false; send();
  }
  void aim(spatial_workspace::Tile tile) {
    const auto panel = doc.frame().state->workspace.value().panel;
    auto &tracked = frame.hands[pointer].tracked;
    tracked.aimValid = true;
    const float u = tile.x + tile.width / 2, v = tile.y + tile.height / 2;
    tracked.aim = {ob::transform(panel, {(u-.5f)*.6f, (.5f-v)*.6f, .32f}), panel.orientation, 1};
  }
  void trigger(float value) { frame.hands[pointer].tracked.trigger = value; send(); }
  void click(spatial_workspace::Tile tile) { aim(tile); trigger(1); trigger(0); }
};

Scene recovery_fixture(std::string name, float radius) {
  Scene scene;
  Volume volume(.05f);
  Brush brush;
  brush.radius = radius;
  brush.blend = 0;
  volume.begin_stroke();
  volume.stamp(brush);
  volume.end_stroke();
  volume.fill_mask(.25f);
  scene.active().name = std::move(name);
  scene.active().volume = std::make_shared<Volume>(volume.geometry_snapshot());
  return scene;
}

void recovery_tray_fixtures(const std::filesystem::path &root) {
  RecoveryService service(root);
  for (unsigned i = 0; i < 8; ++i) {
    const auto name = "Checkpoint " + std::to_string(i);
    auto scene = recovery_fixture(name, .16f + .02f*i);
    RecoverySource source{new_recovery_id(), 1, std::filesystem::path("Sculpt studies") / (name + ".dsculpt")};
    if (!service.set_source(source) || service.enqueue({source, i+1, 1, scene.snapshot()}) != RecoveryEnqueue::Accepted ||
        !service.flush() || !service.status().error.empty())
      throw std::runtime_error("Unable to create recovery checkpoints");
  }
}

void mounted_recovery(const std::filesystem::path &directory) {
  using namespace spatial_workspace;
  const auto root = directory / new_recovery_id();
  std::filesystem::create_directories(root);
  struct Cleanup {
    std::filesystem::path root;
    ~Cleanup() {
      std::error_code error;
      std::filesystem::remove_all(root, error);
    }
  } cleanup{root};
  const auto state_root = root / "state";
  if (setenv("XDG_STATE_HOME", state_root.c_str(), 1)) throw std::runtime_error("Unable to isolate recovery test state");
  const auto checkpoints = default_recovery_directory();
  recovery_tray_fixtures(checkpoints);
  const auto project = root / "current.dsculpt";
  recovery_fixture("Current workspace", .42f).save(project);
  Document doc;
  doc.open(project);
  doc.enable_recovery();
  doc.edit_scene("Rename current workspace", [](Scene &scene, const auto &) { scene.active().name = "Unsaved workspace"; });
  check(doc.wait_asset() && doc.wait_mesh(), "The current project has a real unsaved authoring edit");
  const auto unsaved_scene = doc.copy_scene().encode();
  Driver hand(doc);
  const auto state = [&] { return doc.frame().state; };
  const auto tray = [&] { return state()->workspace.value().recovery; };
  const auto open = [&](bool mount) {
    if (mount) { hand.mount(); hand.click(tab(size_t(Page::Functions))); }
    hand.click(function_files_tile); hand.click(files_recovery_tile);
    wait([&] { return !state()->recovery_busy; });
  };
  const auto select = [&](std::string prefix) {
    while (true) {
      auto current = tray();
      for (size_t i = 0; i < current.count; ++i)
        if (current.rows[i].name.starts_with(prefix)) {
          hand.click(asset_source_tile(i));
          check(tray().selection.starts_with(prefix), "Press and release selects the named checkpoint");
          return;
        }
      if (current.page + 1 == current.pages) throw std::runtime_error("Named checkpoint is missing");
      hand.click(projection_page_tile(true));
    }
  };
  open(true);
  check(state()->workspace->page == Page::Recovery && tray().pages > 1 && !tray().selected,
        "Files opens a paged recovery catalog without arming a checkpoint");
  const auto browsing = state()->workspace->files.request;
  hand.click(asset_tray_back_tile);
  check(state()->workspace->page == Page::Files && state()->workspace->files.request == browsing,
        "Back returns to the preceding Files browser request");
  {
    HoldFileLoad gate;
    hand.click(files_recovery_tile);
    gate.wait_until_loading();
    hand.frame.hands[0].tracked.valid = false;
    hand.send();
    check(!state()->workspace && state()->recovery_busy, "A catalog scan continues when its holder loses tracking");
    hand.mount(1);
    check(state()->workspace->owner == 1 && state()->workspace->page == Page::Recovery && tray().busy &&
          state()->workspace->files.request == browsing, "The other controller recovers the pending catalog scan and Files request");
  }
  wait([&] { return !state()->recovery_busy; });
  check(tray().pages > 1 && !tray().selected, "The parked scan publishes its catalog to the remounted tray");
  hand.mount(0);
  hand.aim(asset_source_tile(0)); hand.trigger(1);
  hand.aim(asset_source_tile(1)); hand.trigger(0);
  check(!tray().selected, "Releasing over a different card clears the pending selection");
  select("Checkpoint 1.dsculpt");
  check(tray().can_save && tray().save_path == project.string() && !tray().can_restore,
        "A dirty project must be saved before the restore can be reviewed");
  hand.click(recovery_restore_tile);
  check(!tray().confirmation && doc.copy_scene().encode() == unsaved_scene,
        "A disabled restore leaves the unsaved current project exact");
  hand.click(recovery_save_tile);
  wait([&] { return !state()->dirty; });
  check(Scene::load(project).encode() == unsaved_scene && tray().can_restore,
        "Save current project writes the named file and enables restore review");
  hand.click(recovery_restore_tile);
  check(tray().confirmation && doc.copy_scene().encode() == unsaved_scene,
        "Review presents a confirmation without replacing the current project");
  hand.click(asset_tray_cancel_tile);
  check(!tray().confirmation && doc.copy_scene().encode() == unsaved_scene,
        "Cancel returns to the selected checkpoint without a restore");
  hand.click(recovery_restore_tile);
  hand.aim(recovery_confirm_tile); hand.trigger(1);
  const auto pending_review = tray();
  hand.frame.hands[0].tracked.valid = false;
  hand.send();
  check(!state()->workspace && !state()->recovery_busy, "Tracking loss clears a held restore before it can load");
  hand.trigger(0);
  hand.mount(1);
  check(state()->workspace->owner == 1 && state()->workspace->page == Page::Recovery &&
        tray().page == pending_review.page && tray().selected == pending_review.selected &&
        !tray().press && !tray().confirmation && doc.copy_scene().encode() == unsaved_scene,
        "Remount preserves the recovery page and checkpoint and requires a fresh review");
  hand.mount(0);
  hand.click(asset_tray_back_tile);
  check(state()->workspace->page == Page::Files && state()->workspace->files.request == browsing,
        "Back after remount restores the same Files browser");
  hand.click(files_recovery_tile);
  wait([&] { return !state()->recovery_busy; });
  select("Checkpoint 1.dsculpt");
  hand.click(recovery_restore_tile);
  hand.aim(recovery_confirm_tile); hand.trigger(1);
  hand.frame.hands[0].joystick = true; hand.send();
  hand.frame.hands[0].joystick = false; hand.trigger(0);
  doc.refresh_recovery();
  wait([&] { return !state()->recovery_busy; });
  hand.mount(0);
  check(state()->workspace->page == Page::Recovery && !tray().confirmation && !tray().selected &&
        tray().page == 0 && doc.copy_scene().encode() == unsaved_scene,
        "A catalog refresh while closed invalidates the prior row and resets its page");
  select("Checkpoint 1.dsculpt");
  hand.click(recovery_restore_tile);
  {
    HoldFileLoad gate;
    hand.click(recovery_confirm_tile);
    gate.wait_until_loading();
    check(tray().restoring && state()->can_cancel_asset && doc.copy_scene().encode() == unsaved_scene,
          "Reading the checkpoint stays mounted with cancellation and preserves current authority");
    const auto accepted = tray().work.lock();
    hand.frame.hands[0].tracked.valid = false;
    hand.send();
    check(!state()->workspace && state()->recovery_busy, "Tracking loss leaves the confirmed restore running");
    hand.mount(1);
    check(state()->workspace->page == Page::Recovery && state()->workspace->owner == 1 &&
          tray().restoring && tray().work.lock() == accepted && state()->can_cancel_asset,
          "The other hand remounts the exact recovery worker and its Cancel control");
    hand.frame.hands[0].tracked.valid = true; hand.send();
    hand.click(asset_tray_cancel_tile);
    check(doc.asset_status().cancelling, "Cancel reaches the exact recovery worker");
  }
  check(doc.wait_asset() && !tray().restoring && doc.copy_scene().encode() == unsaved_scene,
        "Worker cancellation returns to the selected checkpoint without a partial restore");
  hand.mount(0);
  const auto named_candidate = RecoveryService::discover(checkpoints);
  const auto entry = std::ranges::find_if(named_candidate.candidates, [](const auto &candidate) {
    return candidate.source.source_path.filename() == "Checkpoint 1.dsculpt";
  });
  check(entry != named_candidate.candidates.end(), "The selected checkpoint has a durable payload");
  auto payload = checkpoints / entry->metadata;
  payload.replace_extension(".dsculpt");
  auto parked = payload; parked += ".parked";
  std::filesystem::rename(payload, parked);
  hand.click(recovery_restore_tile); hand.click(recovery_confirm_tile);
  check(doc.wait_asset() && !tray().error.empty() && doc.copy_scene().encode() == unsaved_scene,
        "An unavailable payload fails verification and leaves the current project mounted and exact");
  std::filesystem::rename(parked, payload);
  hand.click(recovery_refresh_tile);
  wait([&] { return !state()->recovery_busy; });
  check(tray().error.empty() && !tray().selected, "Refresh clears a retryable load error and requires a fresh selection");
  select("Checkpoint 1.dsculpt");
  hand.click(recovery_restore_tile);
  {
    HoldFileLoad gate;
    hand.click(recovery_confirm_tile);
    gate.wait_until_loading();
    hand.click(close_tab);
    check(!state()->workspace && state()->recovery_busy, "Close parks an accepted recovery restore");
  }
  check(doc.wait_asset() && doc.wait_mesh() && state()->dirty &&
        state()->project_path.empty() && !state()->can_undo && doc.copy_scene().active().name == "Checkpoint 1",
        "A verified restore replaces authority with an editable unsaved copy");
  check(!state()->workspace, "A restore that finishes while parked leaves the tray closed");
  hand.mount(0);
  const auto save_copy = [&] {
    const auto snapshot = state();
    const auto &view = snapshot->workspace.value();
    check(view.page == Page::Nodes && view.owner == 0 && !view.recovery.selected &&
          view.graph.selected == NodeKey{snapshot->active_object, false},
          "A restored checkpoint opens fresh Nodes on the same controller");
    hand.send();
    const auto restored = doc.copy_scene().encode();
    hand.click(graph_control(XUp));
    check(state()->can_undo && doc.copy_scene().encode() != restored,
          "The recovered object can be moved directly from Nodes");
    hand.click(tab(size_t(Page::History))); hand.click(slot(2));
    check(state()->dirty && doc.copy_scene().encode() == restored,
          "History restores the exact recovered object while keeping its copy unsaved");
    hand.click(tab(size_t(Page::Functions))); hand.click(slot(2));
    wait([&] { return !state()->dirty; });
  };
  save_copy();
  open(false); select("Checkpoint 2.dsculpt");
  hand.click(recovery_restore_tile); hand.click(recovery_confirm_tile);
  check(doc.wait_asset() && doc.wait_mesh() && doc.copy_scene().active().name == "Checkpoint 2",
        "The same mounted workflow can restore a second checkpoint");
  save_copy();
  std::vector<std::string> saved;
  for (const auto &file : std::filesystem::directory_iterator(state_root / "dome-sculpt"))
    if (file.path().filename().string().starts_with("Recovery-") && file.path().extension() == ".dsculpt")
      saved.push_back(Scene::load(file.path()).active().name);
  std::ranges::sort(saved);
  check(saved == std::vector<std::string>{"Checkpoint 1", "Checkpoint 2"} &&
        Scene::load(project).encode() == unsaved_scene,
        "Quick Save keeps both restored copies and the previously named project intact");
}

Scene painted_project(std::string name) {
  auto scene = recovery_fixture(std::move(name), .29f);
  Mesh mesh;
  mesh.positions = {{0, 0, .34f}, {.3f, 0, .34f}, {0, .35f, .34f}};
  mesh.indices = {0, 1, 2};
  mesh.normals.assign(3, {0, 0, 1});
  mesh.uv = {{.1f, .1f}, {.85f, .1f}, {.1f, .85f}};
  const auto id = scene.add("Painted insert", Volume(.05f));
  auto &object = scene.object(id);
  object.painted = std::make_shared<PaintedMesh>(std::move(mesh), 64);
  object.painted->add_layer("Review coat");
  Brush brush;
  brush.from = brush.to = {.09f, .09f, .34f};
  brush.radius = .075f;
  PaintSettings ink;
  ink.color = {.12f, .66f, .85f, 1};
  ink.front_only = false;
  object.painted->begin_stroke();
  object.painted->stamp(brush, ink);
  if (!object.painted->end_stroke()) throw std::runtime_error("Unable to paint the project fixture");
  object.mesh_active = true;
  scene.select(id);
  return scene;
}

void project_tray_fixtures(const std::filesystem::path &source) {
  const auto folder = source.parent_path() / "Projects";
  std::filesystem::create_directories(folder);
  recovery_fixture("Current workspace", .42f).save(source);
  for (size_t i = 0; i < 6; ++i)
    recovery_fixture("Study " + std::to_string(i), .16f).save(folder / ("Study " + std::to_string(i) + ".dsculpt"));
  painted_project("Target study").save(folder / "Target study.DSCULPT");
  std::ofstream model(folder / "Example model.obj");
  model << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
  if (!model) throw std::runtime_error("Unable to write the non-project browser fixture");
}

void mounted_projects(const std::filesystem::path &directory) {
  using namespace spatial_workspace;
  const auto root = std::filesystem::absolute(directory) / new_recovery_id();
  std::filesystem::create_directories(root);
  struct Cleanup {
    std::filesystem::path root;
    ~Cleanup() { std::error_code error; std::filesystem::remove_all(root, error); }
  } cleanup{root};
  const auto source = root / "current.dsculpt";
  const auto project = root / "Projects" / "Target study.DSCULPT";
  project_tray_fixtures(source);
  struct RestoreDirectory {
    std::filesystem::path original = std::filesystem::current_path();
    ~RestoreDirectory() { std::error_code error; std::filesystem::current_path(original, error); }
  } working_directory;
  std::filesystem::current_path(root);
  Document doc;
  doc.open(source.filename());
  doc.object_properties(doc.copy_scene().active().id, "Alternate edit", true, false, {}, {});
  check(doc.undo(), "Return to the fork before creating the current edit");
  doc.object_properties(doc.copy_scene().active().id, "Current edit", true, false, {}, {});
  const auto original = doc.copy_scene().encode();
  Driver hand(doc);
  const auto state = [&] { return doc.frame().state; };
  const auto files = [&] { return state()->workspace.value().files; };
  const auto scanned = [&] { wait([&] { return !files().scanning; }); };
  const auto select = [&] {
    hand.click(projection_page_tile(true));
    hand.click(asset_source_tile(0));
    check(files().selection == project.filename().string(), "The second-page project is selected by name");
  };
  hand.mount(); hand.click(tab(size_t(Page::Nodes))); hand.click(layers_tab);
  hand.click(tab(size_t(Page::History))); hand.click(history_branches_tab); hand.click(history_browse_tile(0));
  const auto initial_history = state()->workspace->history;
  const auto branch = initial_history.open_branch;
  check(branch && initial_history.return_graph && initial_history.return_graph->page == Page::Layers,
        "The alternate history branch retains its return to Layers");
  const auto check_history = [&] {
    const auto snapshot = state();
    const auto &view = snapshot->workspace.value();
    check(view.page == Page::History && view.history.open_branch == branch && view.history.return_graph &&
          view.history.return_graph->page == Page::Layers && !snapshot->importing && doc.copy_scene().encode() == original,
          "Leaving Projects restores the same branch and layer graph return without changing the scene");
  };
  const auto browse_projects = [&] {
    hand.click(history_projects_tile); scanned();
    check(state()->workspace->page == Page::Files && files().mode == FileMode::Projects &&
          files().back == Page::History && files().folder == root.string() && files().rows[0].name == "Projects/",
          "History Projects directly opens the native project list for the current project folder");
  };
  browse_projects(); hand.click(files_back_tile); check_history();
  {
    HoldFileLoad gate;
    hand.click(history_projects_tile);
    gate.wait_until_loading();
    check(files().scanning, "The project folder scan can remain pending while the tray closes");
    hand.click(close_tab);
    check(!state()->workspace, "Close leaves the pending project scan parked");
  }
  hand.mount(1); scanned();
  check(state()->workspace->owner == 1 && files().mode == FileMode::Projects &&
        files().folder == root.string() && files().rows[0].name == "Projects/",
        "The other hand reopens the project folder after the scan finishes");
  hand.click(files_back_tile); check_history();
  hand.mount(0);
  browse_projects();
  hand.click(fit_apply_tile); scanned();
  check(files().pages == 2 && state()->importing->entries.size() == 7 &&
        state()->importing->entries.back().project.has_value(),
        "The project folder omits import-only media and includes a case-insensitive native suffix");
  select();
  check(files().can_save_before_open && !files().can_apply && files().save_path == source.filename().string(),
        "A dirty project must be saved before opening a selected native file");
  hand.click(fit_apply_tile);
  check(!files().open_review && doc.copy_scene().encode() == original, "A disabled open preserves unsaved scene authority");
  hand.click(asset_tray_control_tile(2));
  wait([&] { return !state()->dirty; });
  check(files().can_apply && Scene::load(source).encode() == original, "Save current project writes the original path");
  hand.click(fit_apply_tile);
  check(files().open_review && files().destination == project.string(), "Review names the exact project without loading it");
  hand.click(close_tab); hand.mount(1);
  check(state()->workspace->owner == 1 && files().page == 1 && files().selection == project.filename().string() &&
        !files().open_review && !state()->asset_busy,
        "Remount preserves the selected later-page file and clears its unfinished review");
  hand.mount(0); hand.click(fit_apply_tile);
  hand.click(asset_tray_cancel_tile);
  check(!files().open_review && !state()->asset_busy, "Cancel returns to the selected file");
  hand.click(fit_apply_tile);
  hand.aim(asset_tray_save_tile); hand.trigger(1);
  hand.aim(asset_tray_cancel_tile); hand.trigger(0);
  check(files().open_review && !state()->asset_busy, "Releasing over another tile never opens the file");
  hand.aim(asset_tray_save_tile); hand.trigger(1);
  doc.object_visibility(doc.copy_scene().active().id, false);
  hand.trigger(0);
  check(!state()->asset_busy && !files().open_review && !files().can_apply,
        "A newer scene invalidates the displayed confirmation and its held trigger");
  check(doc.undo() && !state()->dirty, "Undo returns to the exact saved scene");
  hand.click(asset_tray_control_tile(1)); scanned();
  select();
  hand.click(fit_apply_tile);
  {
    HoldFileLoad gate;
    hand.click(asset_tray_save_tile);
    gate.wait_until_loading();
    check(files().importing && state()->can_cancel_asset && doc.copy_scene().encode() == original,
          "Native loading leaves current scene authority intact and offers Cancel");
    auto &holder = hand.frame.hands[0].tracked;
    holder.valid = holder.aimValid = false;
    holder.trigger = 1;
    hand.send();
    check(!state()->workspace && state()->asset_busy, "Losing the tray holder parks the confirmed Open");
    hand.mount(1);
    check(files().importing && files().selection == project.filename().string() && state()->can_cancel_asset,
          "The other hand recovers Cancel for the same project open");
    holder.valid = true; hand.aim(asset_tray_cancel_tile); hand.send(); hand.trigger(0);
    check(!doc.asset_status().cancelling, "The returning hand must release before cancelling Open");
    hand.click(asset_tray_cancel_tile);
    check(doc.asset_status().cancelling, "The mounted Cancel reaches the exact open request");
  }
  check(doc.wait_asset() && files().can_apply && doc.copy_scene().encode() == original,
        "A canceled project open returns to the same file with the old scene intact");
  hand.mount(0);
  hand.click(fit_apply_tile);
  const auto replacement = painted_project("Updated study");
  replacement.save(project);
  hand.click(asset_tray_save_tile);
  check(doc.wait_asset() && files().error.find("Refresh") != std::string::npos && doc.copy_scene().encode() == original,
        "Replacing the confirmed file on disk requires refreshing the listing");
  hand.click(asset_tray_control_tile(1)); scanned();
  check(files().error.empty(), "Refreshing a changed-file error leaves the new listing ready");
  select();
  hand.click(fit_apply_tile); hand.click(asset_tray_save_tile);
  check(doc.wait_asset() && doc.wait_mesh() && !state()->dirty &&
        state()->project_path == project && !state()->can_undo && doc.copy_scene().encode() == replacement.encode(),
        "Opening adopts the verified native project with exact editable scene data and fresh history");
  const auto opened = state();
  const auto &view = opened->workspace.value();
  check(view.page == Page::Nodes && view.owner == 0 && !view.files.request && !opened->importing &&
        view.graph.selected == NodeKey{replacement.active().id, false},
        "Open hands off directly to the loaded object in fresh Nodes on the same controller");
  hand.send();
  hand.click(tab(size_t(Page::Selection))); hand.click(selection_row_tile(1, false));
  hand.click(tab(size_t(Page::Nodes)));
  const auto before_move = doc.copy_scene().encode();
  check(state()->workspace->page == Page::Nodes && state()->workspace->graph.selected == view.graph.selected &&
        state()->selected_objects == std::vector<uint64_t>{replacement.active().id},
        "Selection hands the chosen painted object to Nodes");
  hand.click(graph_control(XUp));
  const auto moved = doc.copy_scene();
  check(state()->can_undo && std::abs(moved.active().transform.position.x - replacement.active().transform.position.x - .05f) < 1e-6f,
        "Nodes moves the loaded project's active painted object");
  hand.click(tab(size_t(Page::History)));
  check(state()->workspace->page == Page::History && state()->can_undo, "History opens with Undo available");
  hand.click(history_node(0));
  check(state()->can_redo && doc.copy_scene().encode() == before_move && !state()->dirty,
        "History restores the exact saved scene including its paint");
  hand.click(history_node(2));
  hand.click(history_save_tile);
  wait([&] { return !state()->dirty; });
  check(Scene::load(project).encode() == moved.encode() && Scene::load(source).encode() == original,
        "History Save writes the redone node edit and paint to the adopted path, preserving the previous project");
  hand.click(history_projects_tile); scanned();
  check(files().folder == project.parent_path().string(), "Projects opens in the adopted project's directory");
  select();
  hand.click(fit_apply_tile);
  {
    HoldFileLoad gate;
    hand.click(asset_tray_save_tile);
    gate.wait_until_loading();
    hand.click(close_tab);
  }
  check(doc.wait_asset() && doc.wait_mesh() && !state()->workspace && !state()->can_undo &&
        state()->project_path == project && doc.copy_scene().encode() == moved.encode(),
        "Open can finish with the tray closed and adopts the exact reviewed project");
  hand.mount(1);
  check(state()->workspace->page == Page::Nodes && state()->workspace->owner == 1 && !state()->can_undo &&
        state()->project_path == project && doc.copy_scene().encode() == moved.encode(),
        "Remount after a closed Open starts in fresh Nodes on the loaded scene");
  doc.open(source);
  check(doc.wait_mesh() && !state()->workspace && state()->project_path == source &&
        doc.copy_scene().encode() == original,
        "Opening outside the mounted browser retires the prior tray without a return to Nodes");
  doc.object_properties(doc.copy_scene().active().id, "Saved while Projects was closed", true, false, {}, {});
  const auto saved = doc.copy_scene().encode();
  hand.mount(0); hand.click(tab(size_t(Page::History))); browse_projects();
  hand.click(asset_source_tile(1));
  check(files().selection == source.filename().string(), "The listing selects the open project for Save current");
  {
    HoldFileLoad gate;
    hand.click(asset_tray_control_tile(2));
    gate.wait_until_loading();
    hand.click(close_tab);
  }
  wait([&] { return !state()->dirty; });
  check(!state()->workspace && Scene::load(source).encode() == saved, "Save current finishes with Projects closed");
  hand.mount(1);
  const auto listing = state()->importing;
  check(files().can_review_open && listing->entries[listing->selected].project == scene_file_identity(source),
        "Remount uses the identity of the newly saved project for a fresh Open review");
  const auto removed_folder = root / "Removed scan";
  std::filesystem::create_directory(removed_folder);
  hand.click(asset_tray_control_tile(1)); scanned();
  hand.click(asset_source_tile(1));
  check(files().selection == removed_folder.filename().string(), "The listing can select a temporary folder");
  {
    HoldFileLoad gate;
    hand.click(fit_apply_tile);
    gate.wait_until_loading();
    hand.click(close_tab);
    std::filesystem::remove(removed_folder);
  }
  hand.mount(0); scanned();
  check(files().mode == FileMode::Projects && !files().error.empty() && !files().can_review_open,
        "A failed folder scan ends with its error after the browser remounts");
}

void mounted_save_as(const std::filesystem::path &directory) {
  using namespace spatial_workspace;
  const auto root = std::filesystem::absolute(directory) / new_recovery_id();
  std::filesystem::create_directories(root);
  struct Cleanup {
    std::filesystem::path root;
    ~Cleanup() { std::error_code error; std::filesystem::remove_all(root, error); }
  } cleanup{root};
  const auto source = root / "source.dsculpt";
  project_tray_fixtures(source);
  const auto folder = root / "Projects";
  const auto destination = folder / "é.dsculpt";
  const auto original = Scene::load(source).encode();
  Document doc;
  doc.open(source);
  doc.object_properties(doc.copy_scene().active().id, "Unpublished study", true, false, {}, {});
  const auto pending = doc.copy_scene().encode();
  Driver hand(doc);
  const auto state = [&] { return doc.frame().state; };
  const auto files = [&] { return state()->workspace.value().files; };
  const auto scanned = [&] { wait([&] { return !files().scanning; }); };
  const auto key = [&](int index) {
    using namespace detail;
    hand.click({spatial_text_left + index % spatial_text_columns * spatial_text_cell_w,
                spatial_text_top + index / spatial_text_columns * spatial_text_cell_h,
                spatial_text_cell_w - spatial_text_gap, spatial_text_cell_h - spatial_text_gap});
  };
  const auto begin = [&] { hand.click(asset_tray_control_tile(FilesTray::save_as_slot)); };
  hand.mount(); hand.click(tab(size_t(Page::Functions))); hand.click(function_files_tile); scanned();
  hand.click(files_projects_tile); scanned();
  hand.click(fit_apply_tile); scanned();
  check(state()->dirty && files().folder == folder.string() && files().controls[FilesTray::save_as_slot].enabled,
        "Projects offers a named save in the selected folder");
  begin();
  key(37); key(49);
  check(files().save_as && files().save_as->destination.empty() && !files().save_as->error.empty(),
        "The spatial keyboard rejects a filename with a path separator");
  key(46); key(47); key(14); key(8); key(49); key(49);
  check(files().save_as && files().save_as->destination == destination.string() && !std::filesystem::exists(destination),
        "The Unicode filename and selected folder appear in review before any write");
  hand.aim(asset_tray_save_tile); hand.trigger(1);
  hand.aim(asset_tray_cancel_tile); hand.trigger(0);
  check(!std::filesystem::exists(destination) && files().save_as,
        "Releasing over another tile leaves the named save unconfirmed");
  hand.aim(asset_tray_save_tile); hand.trigger(1);
  hand.frame.hands[1].tracked.valid = false; hand.trigger(0);
  check(!std::filesystem::exists(destination) && !files().save_as, "Tracking loss clears the pending save");
  hand.frame.hands[1].tracked.valid = true; hand.send();
  begin(); key(47); key(14); key(8); key(49); key(49);
  std::filesystem::create_symlink("missing.dsculpt", destination);
  hand.click(asset_tray_save_tile);
  check(doc.wait_asset() && files().error.find("already exists") != std::string::npos &&
        files().save_as && state()->project_path == source &&
        std::filesystem::read_symlink(destination) == "missing.dsculpt",
        "A destination created during review survives and the source path stays active");
  std::filesystem::remove(destination);
  hand.click(asset_tray_save_tile);
  check(doc.wait_asset() && state()->project_path == destination && !state()->dirty &&
        state()->can_undo && !files().save_as && Scene::load(destination).encode() == pending,
        "A successful retry writes the unsaved scene, adopts the path and retains undo");
  doc.object_properties(doc.copy_scene().active().id, "Named study edit", true, false, {}, {});
  hand.click(asset_tray_control_tile(2));
  wait([&] { return !state()->dirty; });
  check(Scene::load(destination).encode() == doc.copy_scene().encode() && Scene::load(source).encode() == original,
        "Save current writes subsequent edits to the new path and preserves the source");
  hand.click(asset_tray_control_tile(1)); scanned();
  begin(); key(0); key(49);
  const auto relocated = root / "Relocated";
  std::filesystem::rename(folder, relocated);
  std::filesystem::create_directory(folder);
  hand.click(asset_tray_save_tile);
  check(doc.wait_asset() && files().error.find("Refresh") != std::string::npos &&
        std::filesystem::is_empty(folder) && !std::filesystem::exists(relocated / "1.dsculpt") &&
        std::none_of(std::filesystem::directory_iterator(relocated), std::filesystem::directory_iterator{},
                     [](const auto &entry) { return entry.path().filename().string().starts_with(".dome-sculpt-"); }),
        "Replacing the reviewed directory writes to neither folder and leaves no staging file");
}

void mounted_new_project(const std::filesystem::path &directory) {
  using namespace spatial_workspace;
  const auto root = std::filesystem::absolute(directory) / new_recovery_id();
  std::filesystem::create_directories(root);
  struct Cleanup {
    std::filesystem::path root;
    ~Cleanup() { std::error_code error; std::filesystem::remove_all(root, error); }
  } cleanup{root};
  if (setenv("XDG_STATE_HOME", (root / "state").c_str(), 1))
    throw std::runtime_error("Unable to isolate project test state");
  const auto source = root / "Study.dsculpt";
  painted_project("Current study").save(source);
  Document doc;
  doc.open(source);
  doc.enable_recovery();
  auto state = [&] { return doc.frame().state; };
  Driver hand(doc);
  const auto files = [&] { return state()->workspace.value().files; };
  const auto open_projects = [&] {
    hand.mount();
    hand.click(tab(size_t(Page::Functions)));
    hand.click(function_files_tile);
    wait([&] { return !files().scanning; });
    hand.click(files_projects_tile);
    wait([&] { return !files().scanning; });
  };
  const auto new_project = asset_tray_control_tile(FilesTray::new_project_slot);
  open_projects();
  doc.object_visibility(doc.copy_scene().active().id, false);
  hand.click(new_project);
  check(state()->dirty && !files().new_review, "New project requires saving pending edits to the current document");
  hand.click(asset_tray_control_tile(2));
  wait([&] { return !state()->dirty; });
  const auto original = Scene::load(source).encode();
  const auto source_time = std::filesystem::last_write_time(source);
  const auto generation = state()->generation;
  hand.click(new_project);
  check(files().new_review && state()->generation == generation, "New project opens the starter choices without replacing the scene");
  hand.click(asset_tray_cancel_tile);
  check(!files().new_review && !state()->asset_busy, "Cancel returns to Projects");
  hand.click(new_project);
  hand.aim(files_new_sphere_tile); hand.trigger(1);
  hand.aim(files_new_empty_tile); hand.trigger(0);
  check(files().new_review && !state()->asset_busy, "Release over the other starter never replaces the scene");
  hand.aim(files_new_sphere_tile); hand.trigger(1);
  hand.frame.hands[1].tracked.valid = false;
  hand.send();
  hand.frame.hands[1].tracked.valid = true;
  hand.trigger(0);
  check(files().new_review && !state()->asset_busy, "Pointer tracking loss cancels a held starter");
  hand.aim(files_new_empty_tile); hand.trigger(1);
  doc.object_visibility(doc.copy_scene().active().id, true);
  hand.trigger(0);
  check(!files().new_review && state()->dirty && state()->generation == generation,
        "A document edit invalidates the pressed starter");
  check(doc.undo() && !state()->dirty, "Undo returns to the saved scene");
  hand.click(new_project);
  {
    HoldFileLoad gate;
    hand.click(files_new_sphere_tile);
    gate.wait_until_loading();
    check(files().importing && files().creating_project && state()->can_cancel_asset &&
          doc.copy_scene().encode() == original, "Sphere creation leaves current project authority intact while on the worker");
    hand.click(asset_tray_cancel_tile);
    check(doc.asset_status().cancelling, "Cancel creation reaches the pending sphere job");
  }
  check(doc.wait_asset() && state()->generation == generation && doc.copy_scene().encode() == original,
        "A canceled starter preserves the previous scene");
  const auto new_copy = [&] {
    auto view = state()->workspace.value();
    check(view.page == Page::Nodes && view.owner == 0 && !view.files.request &&
          view.graph.nodes.size() == 2 && view.graph.nodes.back().key == view.graph.selected &&
          view.graph.selected == NodeKey{doc.copy_scene().active().id, false},
          "Creation opens fresh Nodes on the original controller and selects the starter");
    hand.send();
    hand.click(tab(size_t(Page::Functions)));
    hand.click(slot(2));
    constexpr std::string_view saved_prefix = "Saved ";
    wait([&] { return state()->message.starts_with(saved_prefix); });
    const std::filesystem::path saved = state()->message.substr(saved_prefix.size());
    check(saved != source && Scene::load(saved).encode() == doc.copy_scene().encode(),
          "Mounted Save gives the untitled project its own exact native copy");
    return saved;
  };
  hand.click(new_project);
  hand.click(files_new_empty_tile);
  check(doc.wait_asset() && doc.wait_mesh() && !state()->dirty &&
        state()->project_path.empty() && state()->generation == generation + 1 && !state()->can_undo &&
        doc.copy_scene().encode() == Scene{}.encode(),
        "Empty sculpt opens a clean untitled native scene with fresh node and history state");
  const auto empty_path = new_copy();
  hand.click(function_files_tile);
  hand.click(files_projects_tile);
  wait([&] { return !files().scanning; });
  hand.click(new_project);
  {
    HoldFileLoad gate;
    hand.click(files_new_sphere_tile);
    gate.wait_until_loading();
    hand.aim(graph_control(AddGroup));
    hand.trigger(1);
  }
  Document reference;
  reference.seed();
  check(doc.wait_asset() && doc.wait_mesh() && !state()->dirty &&
        state()->project_path.empty() && state()->generation == generation + 2 && !state()->can_undo &&
        doc.copy_scene().encode() == reference.copy_scene().encode(),
        "Clay sphere matches the standard starter exactly with a fresh project identity");
  const auto prior_panel = state()->workspace.value().panel.position;
  hand.frame.hands[0].tracked.grip.position.x += .09f;
  hand.send();
  check(std::abs(state()->workspace.value().panel.position.x - prior_panel.x - .09f) < 1e-6f,
        "Nodes follows the mounting hand even while it waits for both hands to release");
  hand.aim(graph_control(AddGroup));
  hand.send();
  hand.trigger(0);
  check(doc.copy_scene().encode() == reference.copy_scene().encode() && !state()->can_undo,
        "A trigger already held when the project changes cannot edit the new scene");
  const auto sphere_path = new_copy();
  check(sphere_path != empty_path && Scene::load(empty_path).encode() == Scene{}.encode() &&
        std::filesystem::last_write_time(source) == source_time && Scene::load(source).encode() == original,
        "Independent untitled Saves preserve each other and the previous painted project");

  for (size_t i = 0; i < asset_source_page_size; ++i)
    Scene{}.save(sphere_path.parent_path() / ("Earlier " + std::to_string(i) + ".dsculpt"));
  hand.click(tab(size_t(Page::History)));
  check(state()->project_path.empty() && state()->recovery_save_path == sphere_path,
        "The untitled scene records its own completed recovery Save");
  auto parked = sphere_path;
  parked += ".parked";
  std::filesystem::rename(sphere_path, parked);
  hand.click(history_projects_tile);
  wait([&] { return state()->workspace->page == Page::Files && !files().scanning; });
  check(!files().can_review_open && files().selection == "Select a project" &&
        files().error.find("Saved recovery file was not found") != std::string::npos,
        "A missing recovery copy leaves other projects visible without selecting one for Open");
  hand.click(files_back_tile);
  std::filesystem::rename(parked, sphere_path);
  hand.click(history_projects_tile);
  wait([&] { return state()->workspace->page == Page::Files && !files().scanning; });
  check(files().folder == sphere_path.parent_path().string() && files().page > 0 && files().can_review_open &&
        files().selection == sphere_path.filename().string(),
        "History Projects selects this untitled scene's exact recovery copy on its page");
  hand.click(fit_apply_tile);
  check(files().open_review && files().destination == sphere_path.string(),
        "Opening the recovery copy goes through the native project review");
  hand.click(asset_tray_cancel_tile);
  check(state()->project_path.empty() && state()->recovery_save_path == sphere_path,
        "Cancelling Open leaves the current project untitled and its recovery copy selected");
  hand.click(files_back_tile);
  doc.object_properties(doc.copy_scene().active().id, "Updated sphere", true, false, {}, {});
  const auto updated = doc.copy_scene().encode();
  hand.click(history_projects_tile);
  wait([&] { return state()->workspace->page == Page::Files && !files().scanning; });
  check(files().selection == sphere_path.filename().string() && files().can_save_before_open && !files().can_review_open,
        "A dirty edit keeps the recovery row selected and requires Save before Open");
  hand.click(asset_tray_control_tile(2));
  wait([&] { return !state()->dirty; });
  const auto listing = state()->importing;
  check(files().can_review_open && files().selection == sphere_path.filename().string() &&
        listing->entries.at(listing->selected).project == scene_file_identity(sphere_path) &&
        Scene::load(sphere_path).encode() == updated,
        "Save current keeps the selected recovery row and verifies the new file without a rescan");
  hand.click(fit_apply_tile);
  std::filesystem::rename(sphere_path, parked);
  Scene{}.save(sphere_path);
  hand.click(asset_tray_save_tile);
  check(doc.wait_asset() && files().error.find("Refresh") != std::string::npos &&
        state()->project_path.empty() && doc.copy_scene().encode() == updated,
        "Replacing the newly saved file after review leaves the untitled scene intact");
  hand.click(files_back_tile);
  std::filesystem::rename(parked, sphere_path);
  hand.click(history_projects_tile);
  wait([&] { return state()->workspace->page == Page::Files && !files().scanning; });
  hand.click(fit_apply_tile); hand.click(asset_tray_save_tile);
  check(doc.wait_asset() && doc.wait_mesh() && state()->workspace->page == Page::Nodes &&
        state()->project_path == sphere_path && state()->recovery_save_path.empty() &&
        doc.copy_scene().encode() == updated,
        "Confirmed Open reads the newly saved edit directly into fresh Nodes");

  hand.send();
  hand.click(tab(size_t(Page::Functions)));
  hand.click(function_files_tile);
  hand.click(files_projects_tile);
  wait([&] { return !files().scanning; });
  hand.click(new_project);
  {
    HoldFileLoad gate;
    hand.click(files_new_sphere_tile);
    gate.wait_until_loading();
    hand.frame.hands[0].tracked.valid = false;
    hand.send();
  }
  check(doc.wait_asset() && doc.wait_mesh() && !state()->workspace && state()->generation == generation + 4 &&
        state()->project_path.empty() && state()->recovery_save_path.empty() &&
        doc.copy_scene().encode() == reference.copy_scene().encode(),
        "Losing the tray controller during creation keeps the tray closed after the starter is ready");
}

void mounted_add_sculpt(const std::filesystem::path &directory) {
  using namespace spatial_workspace;
  const auto root = std::filesystem::absolute(directory) / new_recovery_id();
  std::filesystem::create_directories(root);
  struct Cleanup {
    std::filesystem::path root;
    ~Cleanup() { std::error_code error; std::filesystem::remove_all(root, error); }
  } cleanup{root};
  const auto project = root / "Studies.dsculpt";
  auto initial = painted_project("Clay study");
  const auto active = initial.active().id;
  const auto first = initial.objects().front().id;
  const auto group = initial.add_group("Studies", {{.2f, .1f, 0}, {}, 1.5f});
  initial.object(first).group = initial.object(active).group = group;
  for (int i = 0; i < 4; ++i) {
    const auto id = initial.add("Reserve " + std::to_string(i + 1), Volume(.05f));
    initial.object(id).group = group;
  }
  initial.select(active);
  initial.save(project);
  const auto original = initial.encode();
  Document doc;
  doc.open(project);
  const std::vector<uint64_t> previous_selection{first, active};
  doc.select_objects(previous_selection, ObjectSelection::Replace);
  Driver hand(doc);
  const auto state = [&] { return doc.frame().state; };
  const auto view = [&] { return state()->workspace.value(); };
  const auto enter = [&] { hand.click(graph_control(AddSculpt)); };
  hand.mount();
  hand.click(tab(size_t(Page::Nodes)));
  hand.click(graph_control(ShowParent));
  hand.click(graph_control(ShowChildren));
  check(view().graph.children_of == group && view().graph.can_add_sculpt,
        "Nodes offers Add sculpt inside the current group");
  enter();
  check(view().page == Page::AddSculpt && view().sculpt_creation.destination == "Studies" && !state()->asset_busy,
        "The starter prompt names the destination before it queues work");
  hand.click(asset_tray_cancel_tile);
  check(view().page == Page::Nodes && view().graph.children_of == group && doc.copy_scene().encode() == original,
        "Cancel returns to the same group without editing the scene");
  enter();
  hand.aim(sculpt_sphere_tile); hand.trigger(1);
  hand.frame.hands[0].tracked.valid = false;
  hand.send();
  hand.trigger(0);
  check(!state()->workspace && !state()->asset_busy, "Losing the holder parks an unconfirmed starter");
  hand.mount(1);
  hand.frame.hands[0].tracked.valid = true;
  hand.send();
  check(view().owner == 1 && view().page == Page::AddSculpt && view().sculpt_creation.parent == group &&
        !view().sculpt_creation.press, "The other controller recovers the destination without the unfinished press");
  hand.aim(sculpt_sphere_tile); hand.trigger(1);
  hand.aim(sculpt_empty_tile); hand.trigger(0);
  check(view().page == Page::AddSculpt && !state()->asset_busy, "A release over another starter leaves the prompt open");
  hand.aim(sculpt_sphere_tile); hand.trigger(1);
  hand.frame.hands[hand.pointer].tracked.valid = false;
  hand.send();
  hand.frame.hands[hand.pointer].tracked.valid = true;
  hand.trigger(0);
  check(!view().sculpt_creation.press && !state()->asset_busy, "Losing pointer tracking disarms the starter");
  hand.aim(sculpt_empty_tile); hand.trigger(1);
  doc.object_visibility(first, false);
  hand.trigger(0);
  check(view().page == Page::Nodes && !state()->asset_busy && doc.copy_scene().objects().size() == initial.objects().size(),
        "A changed document disarms the starter and returns to Nodes");
  check(doc.undo() && doc.copy_scene().encode() == original, "Undo restores the original scoped source");
  enter();
  hand.click(close_tab);
  doc.object_visibility(first, false);
  hand.mount(0);
  check(view().page == Page::Nodes && !state()->asset_busy, "A parked starter cannot reopen after its source changes");
  check(doc.undo() && doc.copy_scene().encode() == original, "Undo restores the source after the parked prompt expires");
  enter();
  const auto dependent = root / "cancelled.dsculpt";
  std::future<void> cancelled_save;
  {
    HoldFileLoad gate;
    hand.click(sculpt_sphere_tile);
    gate.wait_until_loading();
    check(view().sculpt_creation.busy && state()->can_cancel_asset && state()->can_save_after_asset &&
          doc.copy_scene().encode() == original, "The pending GPU sculpt can be canceled or saved when ready");
    const auto work = view().sculpt_creation.work.lock();
    hand.click(asset_tray_save_tile);
    cancelled_save = doc.save_async(dependent);
    hand.frame.hands[0].tracked.trigger = 1;
    hand.frame.hands[0].tracked.valid = false;
    hand.send();
    check(!state()->workspace && state()->asset_busy, "Losing the holder leaves the same accepted work running");
    hand.mount(1);
    check(view().owner == 1 && view().page == Page::AddSculpt && view().sculpt_creation.busy &&
          view().sculpt_creation.work.lock() == work && state()->can_save_after_asset,
          "The tracked controller mounts the same worker and its pending controls");
    hand.aim(asset_tray_cancel_tile);
    hand.frame.hands[0].tracked.valid = true;
    hand.send();
    check(!doc.asset_status().cancelling, "A returning held trigger cannot cancel the worker");
    hand.trigger(0);
    hand.click(asset_tray_cancel_tile);
    check(doc.asset_status().cancelling, "The mounted Cancel reaches the sphere worker");
  }
  bool save_rejected = false;
  try { cancelled_save.get(); } catch (const std::exception &) { save_rejected = true; }
  check(doc.wait_asset() && view().page == Page::AddSculpt && doc.copy_scene().encode() == original &&
        state()->selected_objects == previous_selection && !state()->dirty && save_rejected &&
        !std::filesystem::exists(dependent) && Scene::load(project).encode() == original,
        "Cancellation preserves source paint and selection and rejects dependent saves");
  {
    HoldFileLoad gate;
    hand.click(sculpt_sphere_tile);
    gate.wait_until_loading();
    const auto work = view().sculpt_creation.work.lock();
    hand.click(close_tab);
    hand.mount(0);
    check(view().owner == 0 && view().sculpt_creation.busy && view().sculpt_creation.work.lock() == work,
          "An explicit Close also keeps the same worker available on the other hand");
    hand.click(asset_tray_save_tile);
    check(Scene::load(project).encode() == original, "Save when ready leaves the file intact until creation is accepted");
    hand.click(close_tab);
  }
  check(doc.wait_asset() && doc.wait_mesh() && !state()->workspace, "The sphere worker and its preview finish with the tray closed");
  wait([&] { return state()->message.starts_with("Saved "); });
  const auto added = doc.copy_scene();
  const auto sphere = added.active().id;
  const auto world = added.world_transform(sphere);
  const auto prior = initial.world_transform(active);
  check(added.objects().size() == initial.objects().size() + 1 && added.active().name == "Clay sphere" &&
        added.active().group == group && added.active().volume->voxel_size() == initial.active().volume->voxel_size() &&
        !added.active().volume->encode()["samples"].empty() &&
        std::abs(world.position.x - prior.position.x - .6f) < 1e-5f &&
        std::abs(world.scale - prior.scale) < 1e-5f, "The sphere inherits resolution and world placement under the scoped parent");
  hand.mount(1);
  check(view().page == Page::Nodes && view().graph.children_of == group && view().graph.page == 1 &&
        view().graph.selected == NodeKey{sphere, false} && state()->selected_objects == std::vector<uint64_t>{sphere} &&
        view().previous_edit == Edit::AddSculpt, "The accepted object opens on its Nodes page with one named edit");
  check(Scene::load(project).encode() == added.encode() &&
        added.object(active).painted->encode() == initial.object(active).painted->encode(),
        "Ordered Save writes the exact accepted scene and retains the original paint");
  hand.click(tab(size_t(Page::History)));
  hand.click(history_node(0));
  check(doc.copy_scene().encode() == original && state()->selected_objects == previous_selection &&
        view().next_edit == Edit::AddSculpt, "Mounted Previous restores the exact source scene and selection");
  hand.click(history_node(2));
  check(doc.copy_scene().encode() == added.encode() && state()->selected_objects == std::vector<uint64_t>{sphere},
        "Mounted Next restores the sculpt and its selection exactly");
  doc.edit_scene("Affine sculpt placement", [sphere](Scene &draft, const auto &) {
    auto matrix = AffineTransform{}.matrix();
    matrix[4] = .15;
    draft.object(sphere).affine_edit = std::make_shared<const NativeAffineEdit>(AffineTransform(matrix));
  });
  check(doc.wait_asset() && doc.copy_scene().has_affine_placement(sphere),
        "An exact affine active object remains available as a placement anchor");
  const auto affine_anchor = doc.copy_scene().world_matrix(sphere).point({});
  hand.click(tab(size_t(Page::Nodes)));
  hand.click(graph_control(ShowChildren));
  enter();
  check(view().page == Page::AddSculpt && view().sculpt_creation.parent == 0, "Add sculpt also stages creation at the scene root");
  hand.click(sculpt_empty_tile);
  check(doc.wait_asset() && doc.copy_scene().active().name == "Empty sculpt" && !doc.copy_scene().active().group &&
        doc.copy_scene().active().volume->encode()["samples"].empty() && view().previous_edit == Edit::AddSculpt,
        "The empty starter appends an editable root object");
  const auto empty = doc.copy_scene().active().transform;
  check(std::abs(empty.position.x - affine_anchor[0] - .6) < 1e-5 && empty.scale == 1.f,
        "An affine anchor supplies position without skewing the new sculpt");
}
}
extern "C" dome::Scene __real__ZN4dome15RecoveryService4loadERKNS_17RecoveryCandidateENS_15RecoveryOptionsE(
    const dome::RecoveryCandidate &, dome::RecoveryOptions);
extern "C" dome::Scene __wrap__ZN4dome15RecoveryService4loadERKNS_17RecoveryCandidateENS_15RecoveryOptionsE(
    const dome::RecoveryCandidate &candidate, dome::RecoveryOptions options) {
  wait_for_load_gate();
  return __real__ZN4dome15RecoveryService4loadERKNS_17RecoveryCandidateENS_15RecoveryOptionsE(candidate, std::move(options));
}
RecoveryDiscovery real_discover_recovery(const std::filesystem::path &, RecoveryOptions)
    asm("__real__ZN4dome15RecoveryService8discoverERKNSt10filesystem7__cxx114pathENS_15RecoveryOptionsE");
RecoveryDiscovery wrap_discover_recovery(const std::filesystem::path &, RecoveryOptions)
    asm("__wrap__ZN4dome15RecoveryService8discoverERKNSt10filesystem7__cxx114pathENS_15RecoveryOptionsE");
RecoveryDiscovery wrap_discover_recovery(const std::filesystem::path &root, RecoveryOptions options) {
  wait_for_load_gate();
  return real_discover_recovery(root, std::move(options));
}
extern "C" dome::LoadedSceneFile __real__ZN4dome15load_scene_fileERKNSt10filesystem7__cxx114pathERKNS_17SceneFileIdentityERKSt8functionIFbvEE(
    const std::filesystem::path &, const dome::SceneFileIdentity &, const std::function<bool()> &);
extern "C" dome::LoadedSceneFile __wrap__ZN4dome15load_scene_fileERKNSt10filesystem7__cxx114pathERKNS_17SceneFileIdentityERKSt8functionIFbvEE(
    const std::filesystem::path &path, const dome::SceneFileIdentity &identity, const std::function<bool()> &cancelled) {
  wait_for_load_gate();
  return __real__ZN4dome15load_scene_fileERKNSt10filesystem7__cxx114pathERKNS_17SceneFileIdentityERKSt8functionIFbvEE(path, identity, cancelled);
}
ImportView real_scan_projects(const std::filesystem::path &, const std::function<bool()> &)
    asm("__real__ZN4dome22scan_project_directoryERKNSt10filesystem7__cxx114pathERKSt8functionIFbvEE");
ImportView wrap_scan_projects(const std::filesystem::path &, const std::function<bool()> &)
    asm("__wrap__ZN4dome22scan_project_directoryERKNSt10filesystem7__cxx114pathERKSt8functionIFbvEE");
ImportView wrap_scan_projects(const std::filesystem::path &path, const std::function<bool()> &cancelled) {
  wait_for_load_gate();
  return real_scan_projects(path, cancelled);
}
std::optional<SceneFileIdentity> real_save_project(const Scene &, const std::filesystem::path &)
    asm("__real__ZN4dome29save_scene_file_with_identityERKNS_5SceneERKNSt10filesystem7__cxx114pathE");
std::optional<SceneFileIdentity> wrap_save_project(const Scene &, const std::filesystem::path &)
    asm("__wrap__ZN4dome29save_scene_file_with_identityERKNS_5SceneERKNSt10filesystem7__cxx114pathE");
std::optional<SceneFileIdentity> wrap_save_project(const Scene &scene, const std::filesystem::path &path) {
  wait_for_load_gate();
  return real_save_project(scene, path);
}
extern "C" void __real__ZN4dome6Volume5stampENS_5BrushEmRKSt8functionIFbvEE(
    Volume *, Brush, size_t, const std::function<bool()> &);
extern "C" void __wrap__ZN4dome6Volume5stampENS_5BrushEmRKSt8functionIFbvEE(
    Volume *volume, Brush brush, size_t budget, const std::function<bool()> &cancelled) {
  wait_for_load_gate();
  __real__ZN4dome6Volume5stampENS_5BrushEmRKSt8functionIFbvEE(volume, brush, budget, cancelled);
}
int main(int argc, char **argv) try {
  if (argc == 3 && std::string_view(argv[2]) == "--save-as") {
    mounted_save_as(argv[1]);
    return 0;
  }
  if (argc == 3 && std::string_view(argv[2]) == "--add-sculpt") {
    mounted_add_sculpt(argv[1]);
    return 0;
  }
  if (argc == 3 && std::string_view(argv[2]) == "--new-project") {
    mounted_new_project(argv[1]);
    return 0;
  }
  if (argc == 3 && std::string_view(argv[2]) == "--projects") {
    mounted_projects(argv[1]);
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--project-fixtures") {
    project_tray_fixtures(argv[2]);
    return 0;
  }
  if (argc == 3 && std::string_view(argv[2]) == "--mounted") {
    mounted_recovery(argv[1]);
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--tray-fixtures") {
    recovery_tray_fixtures(argv[2]);
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--tray-source") {
    recovery_fixture("Current workspace", .42f).save(argv[2]);
    return 0;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--inspect") {
    std::cout << Scene::load(argv[2]).encode().dump() << '\n';
    return 0;
  }
  if (argc == 3 && std::string(argv[1]) == "--ui-fixtures") {
    RecoveryService service(argv[2]);
    for (const char *name : {"Project", "Project / two"}) {
      Scene scene;
      RecoverySource source{new_recovery_id(), 1, name};
      service.set_source(source);
      service.enqueue({source, 1, 1, scene.snapshot()});
      if (!service.flush() || !service.status().error.empty())
        throw std::runtime_error(service.status().error);
    }
    return 0;
  }
  if (argc != 1) throw std::invalid_argument("Unexpected test arguments");
  auto root = std::filesystem::temp_directory_path() /
              ("dome-document-recovery-" + std::to_string(getpid()));
  std::filesystem::remove_all(root);
  struct Cleanup { std::filesystem::path path; ~Cleanup() {
    std::error_code ec; std::filesystem::remove_all(path, ec);
  }} cleanup{root};
  Document doc;
  doc.seed();
  doc.enable_recovery(root);
  check(!std::filesystem::exists(root), "Clean documents do not create checkpoints");
  check(doc.begin_desktop(), "Acquire sculpt transaction");
  Brush brush; brush.tool = Tool::Carve; brush.from = brush.to = {0,0,.35f}; brush.radius = .1f;
  doc.stamp_desktop(brush);
  check(doc.recovery_status().accepted == 0, "Incomplete stroke is never checkpointed");
  doc.end_desktop();
  wait([&] { return doc.recovery_status().committed == 1; });
  auto found = RecoveryService::discover(root);
  check(found.candidates.size() == 1 && found.errors.empty(), "Completed edit becomes discoverable");
  auto edited = doc.copy_volume().voxels().size();
  bool rejected = false;
  try { doc.restore_recovery(); } catch (...) { rejected = true; }
  check(rejected, "Recovery cannot replace unsaved edits");
  rejected = false;
  try { doc.save(root / "missing" / "failed.dsculpt"); } catch (...) { rejected = true; }
  check(rejected && RecoveryService::discover(root).candidates.size() == 1,
        "Failed save retains recovery");
  doc.seed();
  Driver driver(doc);
  driver.recovery();
  driver.sector(0);
  wait([&] { return !doc.frame().state->recovery_busy; });
  check(doc.frame().state->recovery_candidates.size() == 1,
        "Replacement retains previous document checkpoint");
  driver.recovery();
  driver.sector(3);
  wait([&] { return !doc.frame().state->recovery_busy; });
  check(doc.frame().state->dirty && !doc.frame().state->asset_busy &&
        doc.copy_volume().voxels().size() == edited,
        "Restore produces editable unsaved project");
  wait([&] { return doc.recovery_status().committed >= 2; });
  doc.save(root / "recovered.dsculpt");
  wait([&] { auto s = doc.recovery_status(); return !s.busy && !s.pending; });
  check(!doc.frame().state->dirty && std::filesystem::exists(root / "recovered.dsculpt"),
        "Durable save marks restored project clean");
  found = RecoveryService::discover(root);
  check(found.candidates.size() == 1,
        "Save removes only current source checkpoints, retaining original recovery");
  {
    Mesh mesh;
    mesh.positions = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}};
    mesh.normals.assign(4, {0, 0, 1});
    mesh.indices = {0, 1, 2, 0, 2, 3};
    mesh.uv = {{.1f, .1f}, {.6f, .1f}, {.6f, .6f}, {.1f, .6f}};
    Scene painted;
    painted.active().painted = std::make_shared<PaintedMesh>(mesh, 64);
    painted.active().mesh_active = true;
    Document uvdoc;
    uvdoc.replace(painted);
    uvdoc.enable_recovery(root / "uv");
    uvdoc.begin_uv();
    check(uvdoc.wait_uv(), "UV initialization finishes before recovery draft edits");
    uvdoc.edit_uv(UvAction::Move, .02f, 0);
    check(uvdoc.wait_uv() && uvdoc.recovery_status().accepted == 0,
          "Background-validated UV drafts do not create durable checkpoints");
    uvdoc.end_uv(false);
    check(!uvdoc.frame().state->dirty && uvdoc.recovery_status().accepted == 0,
          "Cancelling the UV draft leaves recovery and saved state unchanged");
    uvdoc.begin_uv();
    check(uvdoc.wait_uv(), "UV initialization finishes before recovery draft edits");
    uvdoc.edit_uv(UvAction::Move, .04f, 0);
    uvdoc.end_uv(true);
    check(uvdoc.wait_asset(), "Accepted UV transfer finishes before recovery inspection");
    wait([&] { return uvdoc.recovery_status().committed == 1; });
    auto uv_found = RecoveryService::discover(root / "uv");
    check(uv_found.candidates.size() == 1 && uv_found.errors.empty(),
          "A completed UV Apply produces exactly one discoverable checkpoint");
    auto restored = RecoveryService::load(uv_found.candidates.front());
    check(restored.active().painted->encode() ==
              uvdoc.copy_scene().active().painted->encode(),
          "Recovery retains the exact accepted UV mesh and editable paint");
    uvdoc.begin_uv();
    check(uvdoc.wait_uv(), "UV initialization finishes before recovery draft edits");
    uvdoc.edit_uv(UvAction::Move, .01f, 0);
    uvdoc.replace(painted);
    check(uvdoc.wait_uv() && !uvdoc.frame().state->uv &&
              !uvdoc.frame().state->dirty &&
              RecoveryService::discover(root / "uv").candidates.size() == 1,
          "Replacement rejects stale UV checks while retaining durable old-source recovery");
  }
  return 0;
} catch (const std::exception &e) { std::cerr << e.what() << '\n'; return 1; }
