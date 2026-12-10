// SPDX-License-Identifier: GPL-3.0-or-later
#include "bake-save-gate.hpp"
#include "dome/bake-recipe.hpp"
#include "dome/texture-sets.hpp"
#include "../src/texture-set-paint-access.hpp"
#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using namespace dome;
using namespace spatial_workspace;

void check(bool condition, const char *description) {
  if (!condition) throw std::runtime_error(description);
  std::cout << "PASS " << description << '\n';
}

Scene fixture() {
  Scene scene;
  Mesh mesh;
  mesh.positions = {{-.1f,-.1f,0}, {.1f,-.1f,0}, {.1f,.1f,0}, {-.1f,.1f,0}};
  mesh.indices = {0,1,2,0,2,3};
  mesh.normals.assign(4, {0,0,1});
  mesh.uv = {{{.125f,.125f}},{{.875f,.125f}},{{.875f,.875f}},{{.125f,.875f}}};
  const auto target = scene.active().id;
  scene.active().name = "Painted target";
  scene.active().mesh_active = true;
  scene.active().painted = std::make_shared<PaintedMesh>(mesh, 128);
  auto &paint = *scene.active().painted;
  paint.add_layer("Editable ink");
  PaintSettings ink;
  ink.color = {.75f,.07f,.05f,1};
  ink.front_only = false;
  Brush brush;
  brush.from = brush.to = {.03f,.03f,0};
  brush.radius = .025f;
  paint.begin_stroke();
  paint.stamp(brush, ink);
  check(paint.end_stroke(), "The fixture starts with a real editable paint stroke");
  const auto add = [&](std::string name, float height, std::array<float, 4> color) {
    const auto id = scene.add(std::move(name), Volume{});
    auto &source = scene.object(id);
    auto raised = mesh;
    for (auto &vertex : raised.positions) vertex.z = height;
    source.mesh_active = true;
    source.visible = false;
    source.locked = true;
    source.painted = std::make_shared<PaintedMesh>(std::move(raised), 64);
    source.material.color = color;
  };
  add("Blue source", .02f, {.05f,.1f,.8f,1});
  for (int i = 1; i <= 5; ++i) add("Other source " + std::to_string(i), .16f, {.4f,.3f,.2f,1});
  add("Green source", .01f, {.08f,.75f,.16f,1});
  add("Raised cage", .035f, {.8f,.8f,.8f,1});
  scene.select(target);
  return scene;
}

struct Controller {
  Document &document;
  SpatialFrame frame;
  size_t pointer = 1;
  explicit Controller(Document &doc) : document(doc) {
    frame.focused = frame.head_valid = true;
    frame.head.position = {0,1.6f,0};
    for (auto &hand : frame.hands) {
      hand.tracked.valid = hand.tracked.aimValid = true;
      hand.tracked.grip.position = {-.8f,1.4f,-.4f};
      hand.tracked.aim = hand.tracked.grip;
    }
    send();
  }
  void send() {
    ++frame.sequence;
    frame.time += .04;
    document.submit(frame);
    if (!document.wait_input()) throw std::runtime_error("Bake tray input timed out");
    const auto state = document.frame().state;
    if (!state->error.empty()) throw std::runtime_error(state->error);
  }
  void mount(size_t hand = 0) {
    auto &owner = frame.hands[hand];
    owner.tracked.squeeze = 1; send();
    owner.joystick = true; send();
    owner.tracked.squeeze = 0; owner.joystick = false; send();
  }
  void aim(CanvasTransform panel, float u, float v) {
    frame.hands[pointer].tracked.aim = {
        ob::transform(panel, {(u-.5f)*.6f,(.5f-v)*.6f,.32f}), panel.orientation, 1};
    send();
  }
  void aim(Tile tile) {
    const auto state = document.frame().state;
    if (!state->workspace) throw std::runtime_error("Expected the mounted Bake tray");
    pointer = 1 - state->workspace->owner;
    aim(state->workspace->panel, tile.x + tile.width/2, tile.y + tile.height/2);
  }
  void trigger(float value) { frame.hands[pointer].tracked.trigger = value; send(); }
  void click(Tile tile) { aim(tile); trigger(1); trigger(0); }
  void slider(float x, float y) {
    aim(document.frame().state->panel, x/640.f, y/640.f);
    trigger(1); trigger(0); send();
  }
};

void verify(const std::filesystem::path &directory) {
  std::filesystem::create_directories(directory);
  const auto project = directory / "bake-tray.dsculpt";
  const auto scene = fixture();
  const auto target = scene.active().id, blue = scene.objects()[1].id;
  const auto green = scene.objects()[7].id, cage = scene.objects()[8].id;
  scene.save(project);
  Document document;
  document.open(project);
  check(document.wait_mesh(), "The target is ready through native Open");
  const auto original = document.copy_scene().encode();
  Controller input(document);
  const auto tray = [&] { return document.frame().state->workspace.value().bake; };
  input.mount(); input.click(tab(4)); input.click(materials_tab); input.click(material_bake_tile);
  check(document.frame().state->workspace->page == Page::Bake && tray().target == target && tray().pages == 2,
       "The material node opens a paged Bake tray for the actual target");
  input.click(projection_page_tile(true));
  check(tray().rows[0].object == green && tray().rows[0].name == "Green source [hidden]",
       "A hidden source keeps its name and stable identity on the second page");
  input.aim(asset_source_tile(0)); input.trigger(1);
  input.aim(asset_source_tile(1)); input.trigger(0);
  check(document.frame().state->bake_source == blue, "Off-card release preserves the existing source");
  input.aim(asset_source_tile(0)); input.trigger(1);
  document.object_visibility(scene.objects()[2].id, true);
  input.trigger(0);
  check(document.frame().state->bake_source == blue, "A changed scene cancels the pressed source");
  document.object_visibility(scene.objects()[2].id, false);
  input.click(bake_additive_tile); input.click(asset_source_tile(0));
  check(document.frame().state->bake_donors == std::vector<uint64_t>{blue, green},
       "Add or remove builds an ordered multi-source selection");
  input.click(asset_source_tile(0)); input.click(bake_additive_tile); input.click(asset_source_tile(0));
  check(document.frame().state->bake_source == green && document.frame().state->bake_donors.empty(),
       "Replace source leaves the selected hidden donor as the sole source");
  input.click(bake_cages_tile); input.click(projection_page_tile(true)); input.click(asset_source_tile(2));
  check(tray().rows[2].selected && document.frame().state->bake_settings.cage_object == cage,
       "The cage card stages the real ordered-topology mesh");
  input.click(asset_tray_control_tile(1));
  check(document.frame().state->controls.parameter == VrParameter::BakeQuality,
       "Quality uses the existing bake sliders");
  input.slider(100, 210); input.slider(160, 609);
  check(document.frame().state->workspace && tray().cages && tray().page == 1 &&
       document.frame().state->bake_settings.ao_samples == 16 && document.copy_scene().encode() == original,
       "Cancel returns to the same cage page with exact accepted settings and scene");
  input.click(asset_tray_control_tile(1));
  input.slider(113.125f, 210); input.slider(470, 609);
  check(document.frame().state->workspace && tray().cages && document.frame().state->bake_settings.ao_samples == 8,
       "Apply sets AO quality and returns to the mounted bake");

  const auto bake = asset_tray_control_tile(bake_apply_slot);
  input.aim(bake); input.trigger(1);
  check(tray().command_press && !tray().busy, "Holding Bake stages the recipient, cage and settings");
  input.aim(asset_tray_back_tile); input.trigger(0);
  check(!tray().command_press && !tray().busy && document.copy_scene().encode() == original,
        "Releasing Bake over Back preserves the tray and exact scene");
  input.aim(bake); input.trigger(1);
  auto &pointing = input.frame.hands[1].tracked;
  pointing.aimValid = false; input.send();
  pointing.aimValid = true; input.trigger(0);
  check(!tray().command_press && !tray().busy, "Losing aim cancels a held Bake even when aim returns on the button");

  const auto cancelled_path = directory / "cancelled.dsculpt";
  std::future<void> cancelled_save;
  {
    struct Release { ~Release() { bake_save_gate::entry.release(); } } release;
    bake_save_gate::entry.arm();
    input.click(bake);
    bake_save_gate::entry.wait();
    check(tray().busy && document.frame().state->can_cancel_asset &&
         document.copy_scene().encode() == original, "The mounted worker leaves accepted paint and geometry intact");
    auto &old = input.frame.hands[0].tracked;
    old.valid = old.aimValid = false; old.trigger = 1; input.send(); input.send();
    check(!document.frame().state->workspace && document.frame().state->asset_busy,
          "Losing the tray holder leaves the accepted Bake running");
    input.mount(1);
    check(document.frame().state->workspace->owner == 1 && tray().busy && tray().back == Page::Materials &&
          tray().cages && tray().page == 1 && tray().rows[2].selected && document.frame().state->can_save_after_asset,
          "The other hand reopens the running Bake on the selected cage page");
    old.valid = old.aimValid = true; input.aim(asset_tray_cancel_tile);
    check(!document.asset_status().cancelling, "A recovered held trigger cannot cancel the Bake");
    input.trigger(0);
    input.click(asset_tray_save_tile);
    cancelled_save = document.save_async(cancelled_path);
    input.click(asset_tray_cancel_tile);
    check(document.asset_status().cancelling, "The mounted Cancel reaches the exact running worker");
  }
  bool save_cancelled = false;
  try { cancelled_save.get(); } catch (const std::exception &) { save_cancelled = true; }
  check(document.wait_asset() && document.copy_scene().encode() == original && !tray().busy && tray().page == 1 &&
        save_cancelled && !std::filesystem::exists(cancelled_path) && Scene::load(project).encode() == original,
        "Cancelling after remount restores the same tray and leaves the original project exact");
  std::future<void> save;
  {
    struct Release { ~Release() { bake_save_gate::entry.release(); } } release;
    bake_save_gate::entry.arm();
    input.click(bake);
    bake_save_gate::entry.wait();
    input.click(close_tab); input.mount();
    check(document.frame().state->workspace->owner == 0 && tray().busy && tray().back == Page::Materials,
          "Closing a running Bake allows the first hand to reopen its controls");
    input.click(asset_tray_save_tile);
    save = document.save_async(directory / "ordered.dsculpt");
  }
  save.get();
  check(document.wait_asset() && document.wait_mesh(), "The accepted bake publishes through the native worker");
  const auto baked = document.copy_scene();
  const auto &recipe = baked.active().bake_recipe;
  check(recipe && recipe->source.object == green && recipe->settings.cage_object == cage &&
       recipe->settings.ao_samples == 8 && baked.active().painted->baked(),
       "Bake records the real selected source, cage, AO settings and maps");
  const auto output = baked.encode();
  auto initial_sources = scene, baked_sources = baked;
  initial_sources.erase(target);
  baked_sources.erase(target);
  check(output.at("objects")[0]["painted"]["layers"] == original.at("objects")[0]["painted"]["layers"] &&
       initial_sources.encode() == baked_sources.encode(),
       "Baking preserves the target's editable layers and all hidden source objects");
  check(Scene::load(project).encode() == output, "Save while the job was pending writes the exact accepted bake");
  check(document.frame().state->workspace->previous_edit == Edit::BakeSurface &&
       document.undo() && document.copy_scene().encode() == original && document.redo() &&
       document.copy_scene().encode() == output, "Baking is one exact Undo and Redo step");
  const auto clear = asset_tray_control_tile(bake_clear_slot);
  input.aim(clear); input.trigger(1);
  input.aim(bake); input.trigger(0);
  check(!tray().busy && document.copy_scene().encode() == output, "Releasing Clear baked over Bake preserves the maps");
  input.click(clear);
  check(document.wait_asset() && !document.copy_scene().active().painted->baked() &&
       document.frame().state->workspace->previous_edit == Edit::ClearBake &&
       document.undo() && document.copy_scene().encode() == output,
       "Mounted Clear is undoable and restores the accepted maps and recipe");
  input.click(bake_sources_tile); input.click(bake_additive_tile); input.click(asset_source_tile(0));
  input.click(bake);
  check(document.wait_asset() && document.frame().state->error.empty(), "The ordered multi-source bake completes");
  const auto group = document.copy_scene().active().bake_recipe;
  check(group && group->source.object == green && group->additional_sources.size() == 1 &&
       group->additional_sources.front().object == blue && group->settings.cage_object == cage,
       "The accepted recipe preserves both donors in the controller's order and the chosen cage");
  input.click(asset_tray_back_tile);
  check(document.frame().state->workspace->page == Page::Materials,
       "Back returns to the material from which the user opened the tray");
  document.finish_spatial();
}

void verify_material_field() {
  auto scene = fixture();
  const auto original = scene.active().id;
  const auto mesh = scene.active().painted->mesh();
  const auto target = scene.add("Two-field target", Volume{});
  scene.erase(original);
  std::array<TextureSetInitialField, 2> fields;
  fields[0].material.name = "Base field";
  fields[1].material.name = "Detail field";
  fields[0].resolution = fields[1].resolution = 64;
  const std::array<TextureSetId, 2> face_fields{0, 1};
  initialize_texture_sets(scene, target, mesh, fields, face_fields);
  scene.select(target);
  select_texture_set(scene, target, 1);
  const auto base = texture_set_view(scene.active(), 0).painted;
  Document document;
  document.replace(scene.snapshot());
  check(document.wait_mesh(), "The Bake fixture has two independent texture fields");
  Controller input(document);
  const auto state = [&] { return document.frame().state; };
  const auto bake = asset_tray_control_tile(bake_apply_slot);
  input.mount(); input.click(tab(size_t(Page::Nodes))); input.click(materials_tab); input.click(material_bake_tile);
  input.aim(bake); input.trigger(1);
  document.edit_texture_set({.action = TextureSetAction::Select, .set = 0});
  check(document.wait_asset(), "A different field becomes active while Bake is held");
  input.trigger(0);
  check(!state()->asset_busy && !texture_set_view(document.copy_scene().active(), 0).bake_recipe,
        "A held Bake cannot publish to the newly selected field");
  document.edit_texture_set({.action = TextureSetAction::Select, .set = 1});
  check(document.wait_asset() && document.wait_mesh(), "The original field is selected again");
  {
    struct Release { ~Release() { bake_save_gate::entry.release(); } } release;
    bake_save_gate::entry.arm();
    input.click(bake);
    bake_save_gate::entry.wait();
    input.click(close_tab);
    check(!state()->workspace && state()->asset_busy, "The material field Bake continues with the tray closed");
  }
  check(document.wait_asset() && document.wait_mesh(), "The field worker publishes while the tray is closed");
  const auto result = document.copy_scene();
  check(texture_set_view(result.active(), 1).bake_recipe &&
        detail::TextureSetPaintAccess::same_current(*texture_set_view(result.active(), 0).painted, *base),
        "Bake writes the chosen independent field and preserves the primary maps");
  input.mount(1);
  check(state()->workspace && state()->workspace->owner == 1 && state()->workspace->page == Page::Bake &&
        state()->workspace->bake.field == 1 && state()->workspace->bake.back == Page::Materials &&
        state()->workspace->bake.recipient == "Two-field target / Detail field" && !state()->workspace->bake.busy,
        "Remounting after completion restores the baked field and its originating Materials tray");
  input.click(asset_tray_back_tile);
  check(state()->workspace->page == Page::Materials && state()->workspace->object_nodes.field == 1,
        "Back reveals the baked material field");
  input.click(tab(size_t(Page::History)));
  const auto history_view = state()->workspace;
  const auto &timeline = history_view->history;
  const auto cards = std::span(timeline.cards).first(timeline.count);
  const auto current = std::ranges::find(cards, 0, &HistoryCard::steps);
  const auto previous = std::ranges::find(cards, -1, &HistoryCard::steps);
  check(history_view->page == Page::History && history_view->previous_edit == Edit::BakeSurface &&
        previous != cards.end() && previous->edit == Edit::BakeSurface &&
        current != cards.end() && current->target.field == "Detail field",
        "History names the bake and its actual material field");
  document.finish_spatial();
}
} // namespace

int main(int argc, char **argv) try {
  if (argc == 3 && std::string_view(argv[1]) == "--bake-tray-fixture") fixture().save(argv[2]);
  else if (argc == 3 && std::string_view(argv[1]) == "--inspect") std::cout << Scene::load(argv[2]).encode().dump() << '\n';
  else if (argc == 2) { verify(argv[1]); verify_material_field(); }
  else throw std::invalid_argument("Expected the Bake tray test directory");
  return 0;
} catch (const std::exception &error) {
  std::cerr << "FAIL " << error.what() << '\n';
  return 1;
}
