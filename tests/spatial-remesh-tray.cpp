// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include <iostream>
#include <nlohmann/json.hpp>
#include <semaphore>

namespace {
using namespace dome;
using namespace spatial_workspace;

std::atomic_bool hold_triangle{};
std::binary_semaphore triangle_entered{0}, triangle_release{0};

struct HoldTriangle {
  HoldTriangle() { hold_triangle.store(true); }
  ~HoldTriangle() { hold_triangle.store(false); triangle_release.release(); }
  void wait() const {
    if (!triangle_entered.try_acquire_for(std::chrono::seconds(30)))
      throw std::runtime_error("The remesh worker never reached triangle preparation");
  }
};

void check(bool condition, const char *description) {
  if (!condition) throw std::runtime_error(description);
  std::cout << "PASS " << description << '\n';
}

Scene fixture() {
  Scene scene;
  Mesh mesh;
  mesh.positions = {{-.10f, -.10f, 0}, {.10f, -.10f, 0}, {.10f, .10f, 0}, {-.10f, .10f, 0}};
  mesh.indices = {0, 1, 2, 0, 2, 3};
  mesh.normals.assign(4, {0, 0, 1});
  mesh.uv = {{{.125f, .125f}}, {{.875f, .125f}}, {{.875f, .875f}}, {{.125f, .875f}}};
  auto &object = scene.active();
  const auto painted = object.id;
  object.name = "Painted reference";
  object.mesh_active = true;
  object.painted = std::make_shared<PaintedMesh>(std::move(mesh), 64);
  auto &paint = *object.painted;
  paint.add_layer("Editable ink");
  PaintSettings ink;
  ink.color = {.75f, .07f, .05f, 1};
  ink.front_only = false;
  Brush brush;
  brush.from = brush.to = {.03f, .03f, 0};
  brush.radius = .025f;
  paint.begin_stroke();
  paint.stamp(brush, ink);
  if (!paint.end_stroke()) throw std::runtime_error("The fixture could not write editable paint");

  Volume volume(.035f);
  brush = {};
  brush.radius = .175f;
  brush.blend = 0;
  volume.begin_stroke();
  volume.stamp(brush);
  volume.end_stroke();
  volume.fill_mask(.3f);
  const auto sculpt = scene.add("Masked sculpt", std::move(volume), {{.30f, 0, 0}, {}, 1});
  scene.object(sculpt).group = scene.add_group("Scaled study", {{.08f, .02f, 0}, {}, 1.5f});
  scene.select(painted);
  return scene;
}

struct Controller {
  Document &document;
  SpatialFrame frame;
  size_t pointer = 1;
  explicit Controller(Document &doc) : document(doc) {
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
    if (!document.wait_input()) throw std::runtime_error("Remesh tray input timed out");
  }
  void mount(size_t hand = 0) {
    auto &owner = frame.hands[hand];
    owner.tracked.squeeze = 1; send();
    owner.joystick = true; send();
    owner.tracked.squeeze = 0; owner.joystick = false; send();
  }
  void aim(float u, float v) {
    const auto state = document.frame().state;
    const auto &view = state->workspace.value();
    pointer = 1 - view.owner;
    const auto &panel = view.panel;
    frame.hands[pointer].tracked.aim = {ob::transform(panel, {(u-.5f)*.6f, (.5f-v)*.6f, .32f}), panel.orientation, 1};
    send();
  }
  void aim(Tile tile) { aim(tile.x + tile.width/2, tile.y + tile.height/2); }
  void trigger(float value) { frame.hands[pointer].tracked.trigger = value; send(); }
  void click(Tile tile) { aim(tile); trigger(1); trigger(0); }
  void dimension(float mm) {
    const auto state = document.frame().state;
    const auto &control = state->workspace.value().remesh.dimension;
    const auto fraction = control.scalar_fraction(mm);
    aim(remesh_slider_tile.x + remesh_slider_inset + fraction * (remesh_slider_tile.width - 2*remesh_slider_inset),
        remesh_slider_tile.y + remesh_slider_tile.height/2);
    trigger(1); trigger(0);
  }
};

void verify(const std::filesystem::path &directory) {
  std::filesystem::create_directories(directory);
  auto original = fixture();
  const auto painted = original.active().id, sculpt = original.objects()[1].id;
  const auto guides = original.add_group("Painted guides");
  original.object(painted).group = guides;
  for (size_t i = 1; i < graph_page_size; ++i) original.add_group("Guide parts " + std::to_string(i), {}, guides);
  const auto sculpt_group = original.object(sculpt).group;
  const auto project = directory / "remesh.dsculpt";
  original.save(project);
  Document document;
  document.open(project);
  check(document.wait_mesh(), "The remesh fixture opens with a painted mesh and a scaled sculpt object");
  const auto view = [&] { return document.frame().state->workspace.value(); };
  const auto tray = [&] { return view().remesh; };
  const auto selected = [&] { return document.frame().state->selected_objects; };
  const std::vector<uint64_t> pair{sculpt, painted};
  document.select_objects(pair, ObjectSelection::Replace);
  Controller input(document);
  const auto enter = [&] {
    input.click(view().page == Page::Remesh ? remesh_back_tile : tab(size_t(Page::Functions)));
    input.click(remesh_entry_tile);
  };
  const auto focus = [&](NodeKey key) {
    const auto graph = view().graph;
    const auto card = std::ranges::find(graph.nodes, key, &Node::key);
    if (card == graph.nodes.end()) throw std::runtime_error("Expected a visible mesh card");
    input.click(node_tile(graph, *card));
  };
  const auto focus_grouped_mesh = [&](uint64_t object) {
    input.click(graph_control(ShowParent));
    check(!view().graph.can_remesh, "A group card cannot remesh its active mesh through Nodes");
    input.click(graph_control(ShowChildren));
    focus({object, false});
    input.click(graph_control(RotateMode));
  };
  const auto on_node = [&](uint64_t object, uint64_t group, size_t page) {
    const auto current = view();
    return current.page == Page::Nodes && current.graph.selected == NodeKey{object, false} &&
        current.graph.children_of == group && current.graph.page == page && current.graph.transform_mode == TransformMode::Rotate;
  };
  input.mount(); input.click(tab(size_t(Page::Nodes))); focus_grouped_mesh(painted);
  check(on_node(painted, guides, 0) && view().graph.can_remesh, "Nodes offers Remesh on the active painted guide card");
  input.click(node_remesh_tile);
  check(view().page == Page::Remesh && tray().back == Page::Nodes && !tray().enabled[0] && tray().enabled[1] && tray().enabled[2],
        "Nodes opens the same two eligible derived remesh modes for the painted mesh");
  input.click(remesh_back_tile);
  check(on_node(painted, guides, 0), "The settings tray returns to the original graph card and transform mode");
  input.click(node_remesh_tile);
  input.click(close_tab); input.mount();
  check(on_node(painted, guides, 0), "Closing the settings tray restores its originating Nodes page on the next mount");
  input.click(node_remesh_tile);
  input.click(remesh_mode_tile(2));
  input.dimension(45);
  check(std::abs(tray().dimension.value[0] - 45) < .001f && document.copy_scene().encode() == original.encode(),
        "Isotropic edge length stages in world millimetres before Apply");
  input.aim(remesh_apply_tile); input.trigger(1);
  input.aim(remesh_slider_tile); input.trigger(0);
  check(!document.asset_status().cancellable && document.copy_scene().encode() == original.encode(),
        "Releasing Apply away from its button never queues remeshing");
  const auto cancelled_path = directory / "cancelled.dsculpt";
  std::future<void> cancelled_save;
  {
    HoldTriangle gated;
    input.click(remesh_apply_tile);
    gated.wait();
    check(tray().busy && document.frame().state->can_cancel_asset && document.copy_scene().encode() == original.encode(),
          "The real worker keeps the accepted scene intact while the tray exposes Cancel");
    auto &old = input.frame.hands[0].tracked;
    old.valid = old.aimValid = false; old.trigger = 1; input.send(); input.send();
    check(!document.frame().state->workspace && document.frame().state->asset_busy,
          "Losing the Remesh tray holder leaves the exact job running");
    input.mount(1);
    check(view().owner == 1 && view().page == Page::Remesh && tray().busy && tray().back == Page::Nodes &&
          document.frame().state->can_save_after_asset && tray().object == "Painted reference",
          "The other hand reopens Remesh with the active job and ordered Save");
    old.valid = old.aimValid = true;
    input.aim(asset_tray_cancel_tile);
    check(view().owner == 1 && tray().busy && !document.asset_status().cancelling,
          "A trigger still held when the original hand returns cannot cancel the recovered Remesh job");
    input.trigger(0);
    input.click(asset_tray_save_tile);
    cancelled_save = document.save_async(cancelled_path);
    input.click(asset_tray_cancel_tile);
    check(document.asset_status().cancelling, "Cancel reaches the exact mounted remesh job");
  }
  check(document.wait_asset() && !tray().busy && document.copy_scene().encode() == original.encode(),
        "Cancellation returns to the staged settings without publishing an edit");
  bool save_cancelled = false;
  try { cancelled_save.get(); } catch (const std::exception &) { save_cancelled = true; }
  check(save_cancelled && !std::filesystem::exists(cancelled_path) && Scene::load(project).encode() == original.encode() &&
        tray().back == Page::Nodes && std::abs(tray().dimension.value[0] - 45) < .001f,
        "Cancel retires the ordered Save and keeps the originating card and staged settings for retry");
  std::future<void> save;
  {
    HoldTriangle gated;
    input.click(remesh_apply_tile);
    gated.wait();
    input.click(close_tab); input.mount();
    check(view().owner == 0 && tray().busy, "The first hand can also remount a job accepted by the second hand");
    input.click(asset_tray_save_tile);
    save = document.save_async(directory / "ordered.dsculpt");
  }
  save.get();
  check(document.wait_asset() && document.wait_mesh() && document.frame().state->error.empty(),
        "An accepted triangle result and its ordered Save complete");
  const auto triangle = document.copy_scene();
  const auto result = triangle.active().id;
  check(result != painted && triangle.active().mesh_active && triangle.active().group == guides &&
        !triangle.object(painted).visible && triangle.object(painted).painted->encode() == original.object(painted).painted->encode() &&
        triangle.active().painted->layers().back().name == "Editable ink" && Scene::load(project).encode() == triangle.encode(),
        "The remesh returns a painted result, preserves the hidden source and saves the accepted scene");
  check(on_node(result, guides, 1), "Apply focuses the derived mesh on its actual second page in the guide group");
  check(document.undo() && document.copy_scene().encode() == original.encode() && selected() == pair &&
        document.redo() && document.copy_scene().encode() == triangle.encode() && selected() == std::vector<uint64_t>{result},
        "Triangle remesh is one named edit and Undo and Redo restore its selections");

  check(document.undo(), "The guide returns for a second remesh");
  focus_grouped_mesh(painted);
  input.click(node_remesh_tile);
  input.click(remesh_mode_tile(2)); input.dimension(45);
  {
    HoldTriangle gated;
    input.click(remesh_apply_tile);
    gated.wait();
    input.click(close_tab);
    check(!document.frame().state->workspace, "The controller can close the tray during the accepted remesh job");
  }
  check(document.wait_asset() && document.copy_scene().encode() == triangle.encode(),
        "The remesh completes with the tray closed and publishes the same accepted patch");
  input.mount();
  check(on_node(result, guides, 1), "Reopening after Apply focuses the accepted patch in the original group");

  input.click(close_tab);
  document.select_objects(std::array{sculpt}, ObjectSelection::Replace);
  input.mount(); focus_grouped_mesh(sculpt);
  input.click(node_remesh_tile);
  const auto original_sculpt = document.copy_scene();
  check(tray().dimension.parameter == VrParameter::SculptResolution && std::abs(tray().dimension.value[0]-52.5f) < .001f &&
        !tray().can_apply, "The scaled sculpt shows its world resolution and disables unchanged Apply");
  input.dimension(45);
  input.aim(remesh_apply_tile); input.trigger(1);
  document.object_visibility(painted, true);
  input.trigger(0);
  check(tray().dimension.parameter == VrParameter::SculptResolution && !tray().can_apply &&
        document.copy_scene().active().volume->voxel_size() == original_sculpt.active().volume->voxel_size(),
        "A newer scene revision disarms a pressed Apply and refreshes the source settings");
  input.dimension(45);
  const auto prior = document.copy_scene();
  input.click(remesh_apply_tile);
  check(document.wait_asset() && document.wait_mesh() && document.frame().state->error.empty(),
        "Sculpt resolution completes through the selected GPU worker");
  const auto finer = document.copy_scene();
  check(finer.active().id == sculpt && finer.objects().size() == prior.objects().size() &&
        std::abs(finer.active().volume->voxel_size() - .03f) < 1e-6f &&
        finer.active().volume->mask_sample({}) > .29f && on_node(sculpt, sculpt_group, 0),
        "The sculpt retains its identity, placement and scoped node card while resampling the protected field");
  check(document.undo() && document.copy_scene().encode() == prior.encode() &&
        document.redo() && document.copy_scene().encode() == finer.encode(),
        "Resolution Undo and Redo preserve the full sculpt and its paint references");
  enter();
  input.click(remesh_mode_tile(1));
  input.dimension(60);
  input.click(remesh_apply_tile);
  check(document.wait_asset() && document.wait_mesh() && document.frame().state->error.empty(),
        "Voxel remesh completes through the native signed-distance worker");
  const auto voxel = document.copy_scene();
  check(tray().result == voxel.active().id && !voxel.active().mesh_active && !voxel.active().volume->voxels().empty() &&
        !voxel.object(sculpt).visible && voxel.object(sculpt).volume->encode() == finer.object(sculpt).volume->encode(),
        "The Functions voxel result retains the original sculpt and protection archive intact");
  input.click(remesh_result_again_tile);
  check(view().page == Page::Remesh && !tray().result && tray().available && tray().object == voxel.active().name,
        "Use as source starts a fresh draft on the accepted voxel result");
  input.click(remesh_back_tile);
  document.select_objects(std::array{painted}, ObjectSelection::Replace);
  input.click(remesh_entry_tile); input.click(remesh_mode_tile(2)); input.dimension(45);
  {
    HoldTriangle gated;
    input.click(remesh_apply_tile);
    gated.wait();
    input.click(close_tab);
  }
  check(document.wait_asset() && document.wait_mesh() && !document.frame().state->workspace,
        "A Functions remesh also completes while the tray is closed");
  input.mount(1);
  check(view().owner == 1 && view().page == Page::Remesh && tray().back == Page::Functions && !tray().busy &&
        tray().result != painted && tray().result == document.frame().state->active_object,
        "Remounting on either hand shows the accepted Functions result and its next actions");
  document.finish_spatial();
}
} // namespace

extern "C" uint64_t real_triangle(dome::Scene &, float, const std::function<bool()> &)
    asm("__real__ZN4dome22create_triangle_remeshERNS_5SceneEfRKSt8functionIFbvEE");
extern "C" uint64_t wrapped_triangle(dome::Scene &scene, float mm, const std::function<bool()> &cancelled)
    asm("__wrap__ZN4dome22create_triangle_remeshERNS_5SceneEfRKSt8functionIFbvEE");
extern "C" uint64_t wrapped_triangle(dome::Scene &scene, float mm, const std::function<bool()> &cancelled) {
  if (hold_triangle.exchange(false)) {
    triangle_entered.release();
    triangle_release.acquire();
  }
  return real_triangle(scene, mm, cancelled);
}

int main(int argc, char **argv) try {
  if (argc == 3 && std::string_view(argv[1]) == "--remesh-tray-fixture") fixture().save(argv[2]);
  else if (argc == 3 && std::string_view(argv[1]) == "--inspect") std::cout << Scene::load(argv[2]).encode().dump() << '\n';
  else if (argc == 2) verify(argv[1]);
  else throw std::invalid_argument("Expected the remesh tray test directory");
  return 0;
} catch (const std::exception &error) {
  std::cerr << "FAIL " << error.what() << '\n';
  return 1;
}
