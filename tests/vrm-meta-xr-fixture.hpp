// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/document.hpp"
#include "spatial-text-grid.hpp"
#include "vrm-meta-edit.hpp"
#include "vrm-meta-xr.hpp"
#include <fstream>
#include <numbers>

namespace vrm_meta_fixture {
using namespace dome;

inline void exercise(Document &doc, const std::filesystem::path &project, bool legacy,
                     void (*check)(bool, const char *)) {
  const auto baseline = Scene::load(project);
  const auto archive = baseline.encode();
  const auto id = detail::vrm_meta_edit_instance(baseline, baseline.active());
  const auto model = detail::vrm_meta_source_model(baseline, id);
  const auto original = *model->asset->vrm_meta;
  doc.open(project);
  const auto ready = [&] { return doc.wait_asset() && doc.wait_mesh() && doc.frame().state->error.empty(); };
  check(ready(), "Open the accepted native scene for controller metadata");
  SpatialFrame frame;
  frame.focused = frame.head_valid = true;
  frame.head.position = {0, 1.6f, 0};
  auto &hand = frame.hands[1];
  hand.tracked.valid = true;
  hand.tracked.grip.position = {0, 1.48f, -.5f};
  const auto view = [&] { return doc.frame().state->vrm_metadata; };
  const auto send = [&](float x = 0, float y = 0, bool clicked = false) {
    ++frame.sequence;
    frame.time += .02;
    hand.x = x;
    hand.y = y;
    hand.joystick = clicked;
    doc.submit(frame);
    if (!doc.wait_input()) throw std::runtime_error("Metadata controller timed out");
  };
  const auto sector = [&](int slot) {
    const auto angle = slot * std::numbers::pi_v<float> / 6;
    send(std::cos(angle), std::sin(angle));
    send(std::cos(angle), std::sin(angle), true);
    send();
  };
  const auto begin = [&] {
    send(); send(0, 0, true); send();
    sector(9); sector(9); sector(2); sector(3);
    check(view() && view()->legacy() == legacy && view()->page == vrm_meta_page &&
          doc.frame().state->menu_index == 8 && !doc.frame().state->menu_enabled[11],
          "The shared radial menu opens the correct metadata draft with Cancel selected");
  };
  const auto key = [&](int index) {
    using namespace detail;
    const auto panel = doc.frame().state->panel;
    const auto u = spatial_text_left + (index % spatial_text_columns + .5f) * spatial_text_cell_w;
    const auto v = spatial_text_top + (index / spatial_text_columns + .5f) * spatial_text_cell_h;
    hand.tracked.aim = panel;
    hand.tracked.aim.position = ob::transform(panel, {(u - .5f) * .6f, (.5f - v) * .6f, .25f});
    hand.tracked.aimValid = true;
    send();
    hand.tracked.trigger = 1;
    send(); send();
    hand.tracked.trigger = 0;
    send();
    hand.tracked.aimValid = false;
  };
  const auto enter_name = [&] {
    sector(2);
    check(view() && view()->page == vrm_meta_keyboard_page, "Edit text opens the ray and joystick keyboard");
    key(46);  // Clear original text.
    send(0, 0, true); send();  // Joystick confirms the current keyboard key.
    key(31); key(13); key(41);  // xr and a space.
    key(47); key(5); key(6); key(9); key(7); key(49);  // U+6708.
    key(44); key(45);  // Move over the Unicode scalar in both directions.
    check(view()->keyboard_text() == "xr 月|", "Ray presses, joystick confirmation and Unicode cursor moves preserve text");
    key(49);
  };

  begin();
  enter_name();
  const auto staged = view();
  check(staged->draft->at(legacy ? "title" : "name") == "xr 月" && doc.copy_scene().encode() == archive,
        "Controller text changes only the detached metadata draft");
  sector(10);
  doc.save_async(project.parent_path() / "xr-meta-during.dsculpt").get();
  check(Scene::load(project.parent_path() / "xr-meta-during.dsculpt").encode() == archive && view() == staged,
        "Save project persists accepted metadata while text edits remain staged");
  frame.focused = false; send(); frame.focused = true; send();
  check(!view() && doc.copy_scene().encode() == archive, "Focus loss discards the metadata draft");
  begin();
  sector(2);
  hand.tracked.valid = false; send(); hand.tracked.valid = true; send();
  check(!view() && doc.copy_scene().encode() == archive, "Tracking loss closes the keyboard without publishing");

  begin();
  sector(2); key(49);
  check(view() && !view()->modified(), "Confirming an untouched field preserves the exact original metadata");
  sector(2); key(31); key(48);
  check(view() && !view()->modified(), "Back discards only the keyboard text and returns to the editor");
  const auto other = std::ranges::find_if(baseline.objects(), [&](const auto &part) { return part.id != baseline.active().id; });
  check(other != baseline.objects().end(), "The XR fixture has another selection target");
  doc.select_object(other->id);
  check(!view(), "Changing the selected object discards the original metadata lease");
  doc.select_object(baseline.active().id);
  check(doc.copy_scene().encode() == archive, "Selection changes preserve the original metadata payload");

  begin();
  enter_name();
  sector(1); sector(1);  // Author or authors.
  sector(2); key(46); key(20);
  if (!legacy) { key(43); key(34); }
  key(49);
  while (view()->selected_field().kind != detail::VrmMetaKind::Thumbnail) sector(1);
  sector(4);  // Stage an existing image first.
  check(view()->value_label() != "None", "The controller can select an original embedded thumbnail");
  sector(5);
  key(31); key(13); key(29); key(19); key(35); key(24); key(49);
  check(view()->thumbnail_file == "xr.png", "Image file records a project-relative path in the draft");
  const auto path = project.parent_path() / "xr.png";
  const auto png = Image{12, legacy ? 7u : 12u, std::vector<uint8_t>(12 * (legacy ? 7 : 12) * 4, 201)}.png();
  {
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
  }
  sector(1); sector(4);  // First avatar usage setting.
  sector(11);
  const auto accepted_path = project.parent_path() / "xr-meta-accepted.dsculpt";
  doc.save_async(accepted_path).get();
  check(ready() && !view(), "Apply publishes the accepted controller draft before ordered native Save");
  std::filesystem::remove(path);
  const auto accepted = Scene::load(accepted_path);
  const auto &edit = accepted.group(id).vrm_meta;
  const auto *permission = legacy ? "allowedUserName" : "avatarPermission";
  check(edit && edit->metadata.at(legacy ? "title" : "name") == "xr 月" &&
        edit->metadata.at(legacy ? "author" : "authors") ==
            (legacy ? nlohmann::json("a") : nlohmann::json::array({"a", "b"})) &&
        edit->metadata.value(permission, "") != original.value(permission, "") &&
        edit->thumbnail && edit->thumbnail->bytes == png && *edit->model->asset->vrm_meta == original,
        "Cold Open preserves Unicode, attribution, permissions and exact image bytes separate from original metadata");
  check(doc.undo() && ready() && doc.copy_scene().encode() == archive &&
        doc.redo() && ready() && doc.copy_scene().encode() == accepted.encode(),
        "The complete controller metadata edit is one exact Undo and Redo step");
  doc.export_asset(project.parent_path() / "xr-meta-editable.vrm", AssetExportFormat::EditableAvatar256).get();
  begin();
  sector(9); sector(11);
  check(ready() && doc.copy_scene().encode() == archive,
        "Controller Restore Source returns the original metadata and thumbnail");
}
}
