#include "dome/bake-distance.hpp"
#include "bake-source-choice.hpp"
// SPDX-License-Identifier: GPL-3.0-or-later
// Adapted from OpenBrush Native's BDF palette and texture renderer
// (Apache-2.0).

#include "sculpt-ui-values.hpp"
#include "skin-methods.hpp"
#include "shapekey-mirror-controls.hpp"
#include "dome/palette.hpp"
#include <cstdio>
#include <bit>
#include <numbers>
#include "palette-text.hpp"
#include "emission-control-scale.hpp"
#include "source-rigid-pose.hpp"
#include "vrm1-spring-settings.hpp"
#include "vrm1-spring-structure-xr.hpp"
#include "vrm1-constraint-xr.hpp"
#include "vrm1-view-xr.hpp"
#include "vrm-meta-xr.hpp"
#include "spatial-text-grid.hpp"
namespace dome {
namespace {
std::array<float, 3> orientation_degrees(ob::Quat orientation) {
  const auto x = ob::rotate(orientation, {1, 0, 0});
  const auto y = ob::rotate(orientation, {0, 1, 0});
  const auto z = ob::rotate(orientation, {0, 0, 1});
  const float horizontal = std::hypot(x.x, x.y);
  constexpr float degrees = 180.f / std::numbers::pi_v<float>;
  if (horizontal < 1e-5f)
    return {degrees * std::atan2(-z.y, y.y), degrees * std::atan2(-x.z, horizontal), 0};
  return {degrees * std::atan2(y.z, z.z), degrees * std::atan2(-x.z, horizontal),
          degrees * std::atan2(x.y, x.x)};
}

GLuint shader(GLenum kind, const char *text) {
  GLuint s = glCreateShader(kind);
  glShaderSource(s, 1, &text, nullptr);
  glCompileShader(s);
  GLint ok;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    glDeleteShader(s);
    throw std::runtime_error("Spatial menu shader failed");
  }
  return s;
}
} // namespace
SpatialPalette::SpatialPalette() {
  const char *vertex = R"(#version 330 core
layout(location=0)in vec2 position;layout(location=1)in vec2 uv;uniform mat4 matrix;out vec2 texcoord;void main(){texcoord=uv;gl_Position=matrix*vec4(position,0,1);})";
  const char *fragment = R"(#version 330 core
in vec2 texcoord;uniform sampler2D image;uniform bool linearOutput;out vec4 color;
vec3 encodeSrgb(vec3 c){return mix(12.92*c,1.055*pow(max(c,vec3(0)),vec3(1./2.4))-.055,step(vec3(.0031308),c));}
void main(){color=texture(image,texcoord);if(!linearOutput)color.rgb=encodeSrgb(color.rgb);})";
  auto v = shader(GL_VERTEX_SHADER, vertex),
       f = shader(GL_FRAGMENT_SHADER, fragment);
  program_ = glCreateProgram();
  glAttachShader(program_, v);
  glAttachShader(program_, f);
  glLinkProgram(program_);
  glDeleteShader(v);
  glDeleteShader(f);
  GLint good = 0;
  glGetProgramiv(program_, GL_LINK_STATUS, &good);
  if (!good)
    throw std::runtime_error("Spatial menu program failed");
  const float vertices[] = {-.3f, -.3f, 0, 1, .3f, -.3f, 1, 1, -.3f, .3f, 0, 0,
                            -.3f, .3f,  0, 0, .3f, -.3f, 1, 1, .3f,  .3f, 1, 0};
  glGenVertexArrays(1, &vao_);
  glGenBuffers(1, &vbo_);
  glBindVertexArray(vao_);
  glBindBuffer(GL_ARRAY_BUFFER, vbo_);
  glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                        reinterpret_cast<void *>(2 * sizeof(float)));
  glEnableVertexAttribArray(0);
  glEnableVertexAttribArray(1);
  glBindVertexArray(0);
  glGenTextures(1, &texture_);
}
SpatialPalette::~SpatialPalette() {
  glDeleteTextures(1, &texture_);
  glDeleteBuffers(1, &vbo_);
  glDeleteVertexArrays(1, &vao_);
  glDeleteProgram(program_);
}
void SpatialPalette::font(const EditorState &s) {
  if (s.font_file == font_ && s.font_pixels == pixels_ && text_font_)
    return;
  auto selected = std::make_unique<palette_text::Font>(s.font_file, s.font_pixels);
  text_font_ = std::move(selected);
  font_ = s.font_file;
  pixels_ = std::clamp(s.font_pixels, 4, 128);
  unit_ = std::max(1, (pixels_ + 15) / 16);
  width_ = height_ = 640 * unit_;
}

void SpatialPalette::raster(const EditorState &s) {
  font(s);
  rgba_.assign(size_t(width_) * height_ * 4, 0);
  using Color = std::array<uint8_t, 4>;
  Color bg = s.light ? Color{229, 233, 239, uint8_t(s.opacity)}
                     : Color{31, 37, 45, uint8_t(s.opacity)},
        fg = s.light ? Color{30, 37, 46, 255} : Color{231, 235, 241, 255};
  Color accent{uint8_t(s.accent >> 16), uint8_t(s.accent >> 8),
               uint8_t(s.accent), uint8_t(s.opacity)};
  const Color button_background = s.light ? Color{200,209,220,uint8_t(s.opacity)} : Color{55,65,80,uint8_t(s.opacity)};
  auto rect = [&](int x, int y, int w, int h, Color c) {
    for (int row = std::max(0, y); row < std::min(height_, y + h); ++row)
      for (int col = std::max(0, x); col < std::min(width_, x + w); ++col)
        for (int k = 0; k < 4; ++k)
          rgba_[(size_t(row) * width_ + col) * 4 + k] = c[k];
  };
  const auto control_button_outline = [&] {
    const auto pressed = s.controls.pressed_button;
    if (pressed == VrControlButton::None) return;
    const int left = pressed == VrControlButton::Cancel ? 60 : 360;
    rect(left * unit_, 588 * unit_, 220 * unit_, 2 * unit_, fg);
    rect(left * unit_, 628 * unit_, 220 * unit_, 2 * unit_, fg);
    rect(left * unit_, 588 * unit_, 2 * unit_, 42 * unit_, fg);
    rect((left + 218) * unit_, 588 * unit_, 2 * unit_, 42 * unit_, fg);
  };
  auto text = [&](int anchor, int baseline, const std::string &label,
                  Color color, int maximum = 0, bool align_left = false) {
    // Keep all labels inside their existing palette cell. User names/errors
    // are clipped by measured advance at complete grapheme boundaries.
    int room = maximum > 0 ? maximum : std::max(0, 2 * std::min(anchor - 8 * unit_, width_ - anchor - 8 * unit_));
    auto line = text_font_->layout(label, room);
    const int left = align_left ? anchor : anchor - room / 2;
    const int x = align_left ? anchor : anchor - line.advance / 2;
    for (auto &placed : line.glyphs) {
      auto &g = *placed.bitmap;
      for (int y = 0; y < g.height; ++y)
        for (int col = 0; col < g.width; ++col)
          if (g.alpha[size_t(y) * g.width + col] &&
              x + placed.x + g.left + col >= left &&
              x + placed.x + g.left + col < left + room)
            rect(x + placed.x + g.left + col,
                 baseline - placed.y - g.top + y, 1, 1, color);
    }
  };
  rect(0, 0, width_, height_, bg);
  auto button=[&](float left,float top,float width,float height,const std::string &label,bool selected=false,bool disabled=false){
    rect(int(left*width_),int(top*height_),int(width*width_),int(height*height_),selected?accent:button_background);
    text(int((left+width*.5f)*width_),int((top+height*.5f)*height_)+pixels_/3,label,disabled?Color{140,140,140,255}:fg,int(width*width_)-12*unit_);
  };
  auto tile = [&](spatial_workspace::Tile box, const std::string &label, bool selected = false, bool disabled = false) {
    button(box.x, box.y, box.width, box.height, label, selected, disabled);
  };
  const auto tile_outline = [&](spatial_workspace::Tile box) {
    const int x = int(box.x * width_), y = int(box.y * height_);
    const int width = int(box.width * width_), height = int(box.height * height_), stroke = 2 * unit_;
    rect(x, y, width, stroke, fg);
    rect(x, y + height - stroke, width, stroke, fg);
    rect(x, y, stroke, height, fg);
    rect(x + width - stroke, y, stroke, height, fg);
  };
  const auto keyboard = [&](const detail::SpatialText &entry, const std::string &title,
                            const std::string &error, bool multiline, const auto &selected) {
    using namespace detail;
    text(320 * unit_, 29 * unit_, title, fg);
    text(320 * unit_, 66 * unit_, entry.display(), accent);
    if (!error.empty()) text(320 * unit_, 106 * unit_, error, fg);
    else if (entry.entering_scalar) text(320 * unit_, 106 * unit_, "Hexadecimal Unicode code point", fg);
    for (int key = 0; key < spatial_text_key_count; ++key) {
      const auto label = entry.label(key);
      if (label.empty()) continue;
      button(spatial_text_left + (key % spatial_text_columns) * spatial_text_cell_w,
             spatial_text_top + (key / spatial_text_columns) * spatial_text_cell_h,
             spatial_text_cell_w - spatial_text_gap, spatial_text_cell_h - spatial_text_gap,
             label, selected(key), !entry.enabled(key, multiline));
    }
  };
  if (s.workspace) {
    using namespace spatial_workspace;
    const auto &view = *s.workspace;
    const auto hovered = [&](int index) { return view.hover[0] == index || view.hover[1] == index; };
    const auto scalar_slider = [&](Tile box, float inset, float fraction, const std::string &caption,
                                   bool enabled, bool active, bool signed_range = false) {
      tile(box, "", active, !enabled);
      const Color ink = enabled ? fg : Color{140, 140, 140, 255};
      text(int((box.x + box.width / 2) * width_), int((box.y + .025f) * height_), caption,
           ink, int(box.width * width_) - 10 * unit_);
      const int left = int((box.x + inset) * width_);
      const int width = int((box.width - 2 * inset) * width_);
      const int track = int((box.y + .048f) * height_);
      rect(left, track, width, 2 * unit_, ink);
      if (signed_range) rect(left + width / 2, track - 3 * unit_, 2 * unit_, 8 * unit_, ink);
      rect(left + int(fraction * width) - 3 * unit_, track - 4 * unit_, 6 * unit_, 10 * unit_, ink);
    };
    if (view.page == Page::Nodes && view.graph.values) {
      const auto &draft = *view.graph.values;
      const bool batch = !draft.selection.empty(), scale = draft.mode == TransformMode::Scale;
      const auto title = draft.mode == TransformMode::Move ? (batch ? "World offset (m)" : "Local position (m)") :
          draft.mode == TransformMode::Rotate ? (batch ? "Rotate in world axes (°)" : "Rotate local offsets (°)") :
          batch ? "Scale selection by factor" : "Uniform scale";
      text(320*unit_, 50*unit_, title, fg, 390*unit_);
      text(320*unit_, 85*unit_, batch ? std::to_string(draft.selection.size()) + " selected" : view.graph.name,
           fg, 574*unit_);
      for (size_t axis = 0; axis < (scale ? 1u : draft.values.size()); ++axis) {
        std::string label = scale ? "" : std::string(1, "XYZ"[axis]) + " ";
        label += draft.values[axis].empty() ? "…" : draft.values[axis];
        tile(transform_value_axis_tile(axis, scale), label,
             axis == draft.component || hovered(transform_value_axis_first + int(axis)));
      }
      for (size_t key = 0; key < transform_value_keys.size(); ++key)
        tile(transform_value_key_tile(key), std::string(transform_value_keys[key]),
             hovered(transform_value_key_first + int(key)));
      if (!draft.error.empty()) text(320*unit_, 411*unit_, draft.error, fg, 574*unit_);
      tile(transform_value_cancel_tile, "Cancel", true);
      tile(transform_value_apply_tile, draft.apply_pointer ? "Release to apply" : "Apply",
           hovered(transform_value_apply) || draft.apply_pointer.has_value());
      tile(close_tab, "Close", hovered(close_hit));
      return;
    }
    if (const auto *entry = workspace_keyboard(view)) {
      const auto title = view.page == Page::NodeActions ? (view.node_actions.target.group ? "Rename group" : "Rename object") :
          view.page == Page::Files ? (view.files.mode == FileMode::Export ? "Export filename" : "Save new project") :
          view.page == Page::Materials ? "Rename material field" : view.page == Page::Shapes ? "Rename shape key" :
          view.object_nodes.paint ? "Rename paint layer" : "Rename sculpt layer";
      const auto &error = view.page == Page::NodeActions ? view.node_actions.error :
          view.page == Page::Files ? view.files.save_as->error : view.object_nodes.edit_error;
      keyboard(*entry, title, error, false, [&](int key) { return hovered(workspace_key_first + key); });
      tile(close_tab, "Close", hovered(close_hit));
      return;
    }
    if (view.page == Page::Layers && view.object_nodes.delete_review) {
      const auto &nodes = view.object_nodes;
      text(320*unit_, 61*unit_, "Delete layer", fg);
      text(320*unit_, 205*unit_, nodes.name, fg, 574*unit_);
      if (!nodes.material.empty()) text(320*unit_, 238*unit_, nodes.material, fg, 574*unit_);
      text(320*unit_, 306*unit_, nodes.delete_review->name, fg, 574*unit_);
      tile(close_tab, "Close", hovered(close_hit));
      tile(asset_tray_cancel_tile, "Cancel", true);
      tile(asset_tray_save_tile, "Delete layer", hovered(layer_delete_confirm) ||
           (nodes.press && nodes.press->hit == layer_delete_confirm), !nodes.can_delete);
      return;
    }
    const bool projection_switch = view.projection.available && !view.projection.paint &&
        !view.contact_paint_pointer && (view.page == Page::Tools || view.page == Page::Projection);
    const bool sculpt_switch = view.page == Page::Tools && view.sculpt_available;
    const bool history_switch = view.page == Page::History && view.draft.kind == Draft::None && view.history.branch_count;
    const bool layer_switch = !view.functions_work && show_layers_tab(view);
    const bool tools_layers = view.page == Page::Tools && view.tools_layers;
    const bool paint_field = view.page == Page::Materials && view.object_nodes.can_brush_layer;
    const bool layer_brush = (view.page == Page::Layers && view.object_nodes.can_brush_layer) || paint_field;
    const bool node_paint = view.page == Page::Nodes && view.graph.can_paint;
    const bool shape_switch = layer_switch && show_shapes_tab(view);
    const bool weight_tools = view.page == Page::Tools && view.weight_paint.available;
    const bool shape_tools = view.page == Page::Tools && view.shape_brush.available;
    const bool joint_switch = (layer_switch && show_joints_tab(view)) || weight_tools;
    const bool material_switch = layer_switch && show_materials_tab(view);
    const bool remesh_switch = view.page == Page::Functions && view.draft.kind == Draft::None;
    const auto connection = [&](Tile a, Tile b, Color color, bool vertical = false) {
      const auto ax = (a.x + a.width / 2) * width_, ay = (a.y + a.height * (vertical ? 1 : .5f)) * height_;
      const auto bx = (b.x + b.width / 2) * width_, by = (b.y + b.height * (vertical ? 0 : .5f)) * height_;
      const auto steps = std::max(1, int(std::ceil(std::max(std::abs(bx - ax), std::abs(by - ay)))));
      for (int step = 0; step <= steps; ++step) {
        const auto t = float(step) / float(steps);
        rect(int(std::lerp(ax, bx, t)), int(std::lerp(ay, by, t)), 2 * unit_, 2 * unit_, color);
      }
    };
    const auto asset_progress = [&](int cancel_hit, int save_hit) {
      text(320*unit_, 287*unit_, s.message, fg, 574*unit_);
      rect(95*unit_, 328*unit_, 450*unit_, 10*unit_, button_background);
      const auto progress = std::clamp(s.asset_progress, 0.f, 1.f);
      rect(95*unit_, 328*unit_, int(450*unit_*progress), 10*unit_, accent);
      text(320*unit_, 375*unit_, std::to_string(int(std::lround(100*progress))) + "%", fg);
      tile(asset_tray_cancel_tile, "Cancel work", hovered(cancel_hit), !s.can_cancel_asset);
      tile(asset_tray_save_tile, "Save when ready", hovered(save_hit), !s.can_save_after_asset);
    };
    const auto asset_source_pages = [&](const auto &tray, int previous, int next) {
      if (tray.pages <= 1) return;
      tile(projection_page_tile(false), "Previous", hovered(previous), !tray.page);
      tile(projection_page_tile(true), "Next", hovered(next), tray.page + 1 == tray.pages);
      text(320*unit_, 599*unit_, std::to_string(tray.page + 1) + " / " + std::to_string(tray.pages), fg);
    };
    const auto asset_sources = [&](const auto &tray, int first_row, int previous, int next) {
      for (size_t i = 0; i < tray.count; ++i) {
        const auto &row = tray.rows[i];
        tile(asset_source_tile(i), row.name, row.selected || hovered(first_row + int(i)) ||
             (tray.press && tray.press->row == i), !row.enabled);
      }
      asset_source_pages(tray, previous, next);
    };
    const auto asset_notice = [&](const std::weak_ptr<const AssetWork> &work) {
      const std::weak_ptr<const AssetWork> empty_job;
      const bool ran_job = work.owner_before(empty_job) || empty_job.owner_before(work);
      if (!s.error.empty() || (ran_job && !s.message.empty()))
        text(320*unit_, 437*unit_, s.error.empty() ? s.message : s.error, fg, 574*unit_);
    };
    const auto node_document_controls = [&] {
      const std::array labels{"Undo", "Redo", s.project_path.empty() ? "Save recovery" : "Save"};
      for (size_t i = 0; i < labels.size(); ++i)
        tile(node_document_tile(view.page, i), labels[i], hovered(node_document_first + int(i)) ||
             (view.document_press && view.document_press->control == i), !view.document_enabled[i]);
      const auto &graph = view.graph;
      const bool node_notice = view.page == Page::Nodes && graph.can_cut && graph.can_activate && !graph.notice.empty();
      const auto status = !s.error.empty() ? s.error : node_notice ? graph.notice :
          s.dirty ? "Unsaved" : s.project_path.empty() ? "" : "Saved";
      text((node_paint ? 429 : 381) * unit_, int((node_document_tile(view.page, 0).y + .032f) * height_),
           status, fg, (node_paint ? 75 : 164) * unit_);
    };
    const bool node_sculpt = view.page == Page::Nodes && view.graph.can_sculpt;
    const bool history_status = view.page == Page::History && view.draft.kind == Draft::None;
    if (!history_status && !joint_switch && !shape_tools && !tools_layers && !node_sculpt && (view.page != Page::Files ||
        (!view.files.open_review && !view.files.new_review && !view.files.save_as &&
         (!view.files.can_recover || view.files.importing))))
      text(((view.page == Page::Skin || view.page == Page::Joints || view.page == Page::RigFit ||
         view.page == Page::Files) ? 100 : layer_brush ? 320 : shape_switch ? 82 :
         (projection_switch || sculpt_switch || layer_switch || remesh_switch || view.page == Page::Remesh ||
         view.page == Page::Bake || view.page == Page::Creator || view.page == Page::NodeActions ||
         view.page == Page::Procedural || view.page == Page::Recovery || view.page == Page::AddSculpt ||
         view.page == Page::Selection || view.page == Page::Expressions ? 160 : 270))*unit_, 61*unit_,
         view.page == Page::Projection ? "Image projection" :
         view.page == Page::TextureSets ? "Texture sets" : view.page == Page::Shapes ? "Shape keys" :
         view.page == Page::Joints ? "Rig joints" :
         view.page == Page::Materials ? "Materials" :
         view.page == Page::Bake ? "Bake surface" :
         view.page == Page::Skin ? "Skin binding" :
         view.page == Page::RigFit ? "Rig fitting" :
         view.page == Page::Remesh ? "Remesh" :
         view.page == Page::Procedural ? "Sculpt detail" :
         view.page == Page::Files ? "Files" :
         view.page == Page::Recovery ? "Recovery" :
         view.page == Page::Functions && view.draft.kind == Draft::Cut ? "Plane cut" :
         view.page == Page::Avatar ? "Avatar" :
         view.page == Page::Expressions ? (view.expressions.inspecting_bindings ? "Shape bindings" : "Expressions") :
         view.page == Page::Creator ? "Create avatar" :
         view.page == Page::AddSculpt ? "Add sculpt" :
         view.page == Page::NodeActions ? (!view.node_actions.selection.empty() ? "Selection actions" :
             view.node_actions.target.group ? "Group actions" : "Object actions") :
         view.page == Page::Layers ? (view.object_nodes.paint ? "Paint layers" : "Sculpt layers") :
         shape_switch ? "Scene nodes" : "Controller trays", fg);
    if (projection_switch)
      tile(projection_tab, view.page == Page::Projection ? "Paint tools" : "Image projection", hovered(projection_tab_hit));
    if (sculpt_switch)
      tile(sculpt_with_tray_tile, "Sculpt with tray", view.sculpt_target || hovered(sculpt_with_tray_hit),
           view.sculpt_stroke.has_value());
    if (node_sculpt) tile(node_sculpt_tile, "Sculpt", hovered(node_sculpt_hit));
    if (layer_switch)
      tile(layers_tab, object_nodes_page(view.page) ? "Scene nodes" : "Layers", hovered(layers_tab_hit),
           object_nodes_page(view.page) && view.object_nodes.busy);
    if (tools_layers)
      tile(layer_brush_tile, "Layers", hovered(tools_layers_hit), view.sculpt_stroke || view.contact_paint_pointer);
    if (view.page == Page::Tools && view.tools_materials)
      tile(tools_materials_tab, "Materials", hovered(tools_materials_hit), view.contact_paint_pointer.has_value());
    if (layer_brush)
      tile(layer_brush_tile, paint_field ? "Paint field" : view.object_nodes.paint ? "Paint layer" :
           s.sculpt_settings.mask_edit ? "Edit mask" : "Sculpt layer",
           hovered(layer_brush_hit));
    if (shape_switch) tile(shapes_tab, "Shape keys", hovered(shapes_tab_hit));
    if (joint_switch)
      tile(joints_tab, "Joints", hovered(joints_tab_hit),
           weight_tools && (view.weight_paint.pointer || view.weight_paint.finishing));
    if (shape_tools) tile(joints_tab, "Shape keys", hovered(shape_brush_graph_hit), view.shape_brush.pointer.has_value());
    if (material_switch) tile(materials_tab, "Materials", hovered(materials_tab_hit));
    if (remesh_switch) tile(remesh_entry_tile, "Remesh", hovered(remesh_entry_hit), !view.remesh.available);
    tile(close_tab, "Close", hovered(close_hit));
    if (view.page != Page::Expressions) {
      const bool show_active = (view.page == Page::Nodes && view.graph.can_show_active) ||
          (view.page == Page::Selection && view.selection_tray.can_show_active);
      for (size_t i = 0; i < tabs.size(); ++i)
        tile(tab(i), show_active && i == size_t(view.page)
             ? "Show active" : tabs[i], int(view.page) == int(i) || hovered(int(i)) ||
             (view.page == Page::Projection && i == size_t(Page::Tools)) ||
             (view.page == Page::TextureSets && i == size_t(view.texture_sets.return_to_materials ? Page::Nodes : Page::Tools)) ||
             (view.page == Page::Remesh && i == size_t(view.remesh.back)) ||
             (view.page == Page::Procedural && i == size_t(view.procedural.back == Page::Layers ? Page::Nodes : Page::Functions)) ||
             ((object_nodes_page(view.page) || view.page == Page::AddSculpt) && i == size_t(Page::Nodes)),
             view.graph.drag.has_value() || (shape_tools && view.shape_brush.pointer) || !tab_enabled(view, Page(i)));
    }
    if (view.functions_work) {
      const bool applying_uvs = s.uv && s.uv->committing;
      const bool finishing_paint = s.native_pending && !s.asset_busy;
      const auto status = finishing_paint ? "Finishing paint stroke" : !s.message.empty() ? s.message :
          view.draft.kind == Draft::Retopology ? "Applying retopology" :
          view.draft.kind == Draft::Polygon ? "Applying polygons" :
          applying_uvs ? "Transferring UV paint" : "Painting skin weights";
      text(320*unit_, 211*unit_, status, fg, 574*unit_);
      if (!applying_uvs && !finishing_paint) {
        rect(95*unit_, 236*unit_, 450*unit_, 10*unit_, button_background);
        rect(95*unit_, 236*unit_, int(450*unit_*std::clamp(s.asset_progress, 0.f, 1.f)), 10*unit_, accent);
      }
      tile(slot(2), "Save when ready", hovered(functions_save_work_hit), !s.can_save_after_asset && !finishing_paint);
      if (!finishing_paint)
        tile(slot(3), "Cancel work", hovered(functions_cancel_work_hit), !s.can_cancel_asset);
      return;
    }
    switch (view.page) {
    case Page::AddSculpt: {
      const auto &creation = view.sculpt_creation;
      text(320*unit_, 196*unit_, creation.destination, fg, 580*unit_);
      if (creation.busy) {
        asset_progress(node_actions_cancel_work_hit, node_actions_save_hit);
        return;
      }
      tile(sculpt_sphere_tile, "Clay sphere", hovered(sculpt_sphere_hit));
      tile(sculpt_empty_tile, "Empty sculpt", hovered(sculpt_empty_hit));
      if (creation.press && view.hover[creation.press->pointer] == creation.press->hit)
        tile_outline(creation.press->hit == sculpt_sphere_hit ? sculpt_sphere_tile : sculpt_empty_tile);
      tile(asset_tray_cancel_tile, "Cancel", true);
      if (!s.error.empty()) text(320*unit_, 557*unit_, s.error, fg, 574*unit_);
      return;
    }
    case Page::NodeActions: {
      const auto &actions = view.node_actions;
      const bool batch = !actions.selection.empty();
      text(320 * unit_, 196 * unit_, actions.name, fg, 580 * unit_);
      if (actions.busy) {
        asset_progress(node_actions_cancel_work_hit, node_actions_save_hit);
        return;
      }
      tile(node_actions_back_tile, actions.review ? "Cancel" : "Scene nodes",
           hovered(node_actions_back_hit));
      if (actions.review) {
        const bool ungroup = *actions.review == NodeAction::Ungroup;
        text(320 * unit_, 308 * unit_, ungroup ? "Move contents to " + actions.destination + "?" :
             batch ? "Delete the selected objects from the scene?" : "Delete this object from the scene?", fg);
        tile(asset_tray_cancel_tile, "Cancel", true);
        tile(node_actions_confirm_tile, ungroup ? "Ungroup" : batch ? "Delete selected" : "Delete object",
             hovered(node_actions_confirm_hit) || actions.confirm_pointer.has_value(),
             !actions.enabled[size_t(*actions.review)]);
      } else if (actions.target.group) {
        tile(node_actions_tile(0), "Rename", hovered(first_slot + int(NodeAction::Rename)),
             !actions.enabled[size_t(NodeAction::Rename)]);
        tile(node_actions_tile(1), "Ungroup", hovered(first_slot + int(NodeAction::Ungroup)),
             !actions.enabled[size_t(NodeAction::Ungroup)]);
      } else if (batch) {
        constexpr std::array labels{"Hide", "Show", "Lock", "Unlock", "Duplicate", "Delete"};
        for (size_t i = 0; i < batch_node_actions.size(); ++i) {
          const auto kind = size_t(batch_node_actions[i]);
          tile(node_actions_tile(i), labels[i], hovered(first_slot + int(kind)), !actions.enabled[kind]);
        }
      } else {
        const std::array labels{"Rename", actions.visible ? "Hide object" : "Show object",
            actions.locked ? "Unlock object" : "Lock object", "Duplicate", "Delete"};
        for (size_t i = 0; i < labels.size(); ++i)
          tile(node_actions_tile(i), labels[i], hovered(first_slot + int(i)), !actions.enabled[i]);
      }
      const auto &error = actions.error.empty() ? s.error : actions.error;
      if (!error.empty()) text(320 * unit_, 557 * unit_, error, fg, 574 * unit_);
      return;
    }
    case Page::Tools:
      if (view.tools_busy) {
        text(320*unit_, 197*unit_, view.tool_context, fg, 600*unit_);
        asset_progress(tools_cancel_work_hit, tools_save_work_hit);
        return;
      }
      for (size_t i = 0; i < view.tool_count; ++i) {
        const auto &control = view.tool_controls[i];
        tile(tool_slot(i), control.label, control.active || hovered(first_slot + int(i)), !control.enabled);
      }
      text(320*unit_, 197*unit_, view.tool_context, fg, 600*unit_);
      for (size_t i = 0; i < view.brush_slider_count; ++i) {
        const auto &slider = view.brush_sliders[i];
        const auto &control = slider.control;
        const auto box = brush_slider_tile(i);
        const bool dragging = view.brush_slider_press && view.brush_slider_press->index == i;
        const auto fraction = dragging ? view.brush_slider_press->fraction : control.scalar_fraction(control.value[0]);
        const auto value = dragging ? control.scalar_at(fraction) : control.value[0];
        const bool radius = control.parameter == VrParameter::BrushRadius;
        const auto caption = control.title + " " + std::to_string(int(std::lround((radius ? 1000 : 100) * value))) +
            (radius ? " mm" : "%");
        scalar_slider(box, brush_slider_inset, fraction, caption, slider.enabled, hovered(brush_slider_first + int(i)) || dragging);
      }
      if (view.paint_available || view.paint_target) {
        tile(paint_with_tray_tile, "Paint with tray", view.paint_target.has_value() || hovered(paint_with_tray_hit),
             view.contact_paint_pointer.has_value());
        if (view.paint_target && (!view.contact_paint_pointer || view.contact_paint_finishing))
          tile(paint_tray_save_tile, view.contact_paint_finishing || s.asset_busy ? "Save when ready" : "Save",
               hovered(contact_paint_save_hit), !view.paint_save_available && !view.contact_paint_finishing);
        if (view.contact_paint_finishing)
          tile(contact_paint_cancel_tile(Page::Tools), "Cancel work", hovered(contact_paint_cancel_hit));
      }
      if (view.sculpt_target && !view.sculpt_stroke)
        tile(paint_tray_save_tile, "Save", hovered(sculpt_tray_save_hit), !view.sculpt_save_available);
      if (weight_tools) {
        const auto &weights = view.weight_paint;
        tile(paint_with_tray_tile, "Weights with tray", weights.object.has_value() || hovered(weights_with_tray_hit),
             weights.pointer || weights.finishing);
        if (weights.finishing)
          tile(weight_tray_cancel_tile, "Cancel work", hovered(weight_tray_cancel_hit), !weights.can_cancel);
        if (weights.object && !weights.pointer)
          tile(paint_tray_save_tile, weights.finishing ? "Save when ready" : "Save",
               hovered(weight_tray_save_hit), !weights.can_save);
      }
      if (shape_tools) {
        const auto &shape = view.shape_brush;
        tile(paint_with_tray_tile, "Sculpt with tray", shape.object.has_value() || hovered(shape_brush_toggle_hit),
             shape.pointer.has_value());
        if (shape.finishing)
          tile(weight_tray_cancel_tile, "Cancel work", hovered(shape_brush_cancel_hit));
        if (shape.object && (!shape.pointer || shape.finishing))
          tile(paint_tray_save_tile, shape.finishing ? "Save when ready" : "Save",
               hovered(shape_brush_save_hit), !shape.can_save);
      }
      if (view.texture_sets.available && !view.contact_paint_finishing) {
        tile(texture_sets_tab, "Texture sets", hovered(texture_sets_tab_hit), view.contact_paint_pointer.has_value());
        return;
      }
      if (view.draft.kind == Draft::Polygon && s.polygon && s.polygon->surface) {
        text(320*unit_, 609*unit_, s.polygon_controls.move_mode ?
            "Aim past the tray and hold to move" : "Aim past the tray and press to select", fg);
        return;
      }
      if (view.draft.kind == Draft::Retopology && s.retopology && s.retopology->source) {
        text(320*unit_, 609*unit_, "Aim past the tray and work near the guide", fg);
        return;
      }
      break;
    case Page::Functions:
      if (view.cut_committing) {
        asset_progress(cut_cancel_work_hit, cut_save_hit);
        return;
      }
      for (size_t i = 0; i < view.function_count; ++i) {
        const auto &control = view.function_controls[i];
        const auto id = first_slot + int(i);
        tile(function_slot(view, i), control.label,
             hovered(id) || (view.cut_press && view.cut_press->hit == id), !control.enabled);
      }
      if (view.draft.kind == Draft::None) {
        if (view.procedural.available)
          tile(function_procedural_tile, "Sculpt detail", hovered(procedural_entry_hit));
        else text(320*unit_, 198*unit_, "Brush " + std::to_string(int(std::lround(s.radius * 1000))) + " mm", fg);
      }
      else text(320*unit_, 554*unit_, view.draft_status, fg);
      if (view.bake.available) tile(slot(6), "Bake surface", hovered(bake_entry_hit));
      if (view.fit.available) tile(function_fit_tile, "Fit rig", hovered(fit_entry_hit));
      if (view.skin.available) tile(function_skin_tile, "Bind / transfer skin", hovered(skin_entry_hit));
      if (view.files.available) tile(function_files_tile, "Files", hovered(files_entry_hit));
      if (view.creator.available) tile(function_creator_tile, "Create avatar", hovered(creator_entry_hit));
      if (view.cut_available) tile(function_cut_tile, "Plane cut", hovered(cut_entry_hit));
      if (view.fit.available || view.skin.available || view.files.available || view.creator.available) return;
      break;
    case Page::Procedural: {
      const auto &tray = view.procedural;
      const auto source = std::ranges::find(s.objects, tray.object, &ObjectInfo::id);
      if (source != s.objects.end()) text(320*unit_, 201*unit_, source->name, fg, 574*unit_);
      if (tray.busy) {
        asset_progress(procedural_cancel_work_hit, procedural_save_hit);
        return;
      }
      tile(asset_tray_back_tile, tray.back == Page::Layers ? "Sculpt layers" : "Functions",
           hovered(procedural_back_hit));
      const auto &options = tray.options;
      constexpr std::array patterns{"Panels", "Recesses", "Mixed"};
      constexpr std::array faces{"+X", "−X", "+Y", "−Y", "+Z", "−Z"};
      char depth[64];
      std::snprintf(depth, sizeof(depth), "Depth %.4g mm", tray.depth_mm);
      const std::array<std::string, procedural_controls.size()> labels{
          patterns[size_t(options.pattern)], std::string("Face ") + faces[options.axis * 2 + options.reverse],
          std::to_string(options.rows) + " × " + std::to_string(options.columns) + " grid",
          "Coverage " + std::to_string(int(std::lround(options.density * 100))) + "%",
          depth, "Seed " + std::to_string(options.seed)};
      for (size_t i = 0; i < labels.size(); ++i)
        tile(tool_slot(i), labels[i], hovered(first_slot + int(i)), !tray.available);
      tile(tool_slot(labels.size()), "Next seed", hovered(procedural_next_seed_hit), !tray.available);
      tile(procedural_apply_tile, "Apply detail", hovered(procedural_apply_hit), !tray.can_apply);
      if (tray.applying && view.hover[tray.applying->pointer] == procedural_apply_hit) tile_outline(procedural_apply_tile);
      if (tray.back != Page::Layers)
        tile(procedural_layers_tile, "Sculpt layers", hovered(procedural_layers_hit));
      tile(procedural_save_tile, "Save project", hovered(procedural_save_hit));
      asset_notice(tray.work);
      return;
    }
    case Page::Remesh: {
      const auto &tray = view.remesh;
      text(320*unit_, 197*unit_, tray.object, fg, 574*unit_);
      if (tray.busy) {
        asset_progress(remesh_cancel_work_hit, remesh_save_hit);
        return;
      }
      tile(remesh_back_tile, tray.back == Page::Nodes ? "Scene nodes" : "Functions", hovered(remesh_back_hit));
      if (tray.result) {
        tile(remesh_result_nodes_tile, "Scene nodes", hovered(remesh_result_nodes_hit));
        tile(remesh_result_again_tile, "Use as source", hovered(remesh_result_again_hit), !tray.available);
        tile(remesh_result_save_tile, "Save project", hovered(remesh_save_hit));
        if (!s.message.empty()) text(320*unit_, 437*unit_, s.message, fg, 574*unit_);
        if (!s.error.empty()) text(320*unit_, 572*unit_, s.error, fg, 574*unit_);
        return;
      }
      for (size_t i = 0; i < remesh_modes.size(); ++i) {
        const auto id = remesh_first_mode + int(i);
        tile(remesh_mode_tile(i), remesh_modes[i].label, (tray.available && i == tray.mode) || hovered(id), !tray.enabled[i]);
      }
      if (tray.available) {
        constexpr std::array effects{"Resamples this sculpt object in place", "Creates a sculpt from a closed surface and hides the source",
                                     "Creates a triangle mesh and hides its source"};
        text(320*unit_, 320*unit_, effects[tray.mode], fg);
        const auto &dimension = tray.dimension;
        const bool sliding = tray.press && tray.press->hit == remesh_slider_hit;
        const auto value = sliding ? tray.press->value : dimension.value[0];
        const auto fraction = dimension.scalar_fraction(value);
        char caption[80];
        std::snprintf(caption, sizeof(caption), "%s   %.4g mm",
                      dimension.parameter == VrParameter::TriangleEdge ? "Edge length" : "Voxel size", double(value));
        text(320*unit_, 371*unit_, caption, fg);
        tile(remesh_decrease_tile, "-", hovered(remesh_decrease_hit), value <= dimension.minimum);
        tile(remesh_increase_tile, "+", hovered(remesh_increase_hit), value >= dimension.maximum);
        tile(remesh_slider_tile, "", hovered(remesh_slider_hit) || sliding);
        const int left = int((remesh_slider_tile.x + remesh_slider_inset) * width_);
        const int length = int((remesh_slider_tile.width - 2 * remesh_slider_inset) * width_);
        rect(left, 411*unit_, length, 2*unit_, fg);
        rect(left + int(fraction * length) - 3*unit_, 403*unit_, 6*unit_, 18*unit_, fg);
        tile(remesh_apply_tile, "Apply", hovered(remesh_apply_hit) || (tray.press && tray.press->hit == remesh_apply_hit),
             !tray.can_apply);
      }
      const auto &error = tray.error.empty() ? s.error : tray.error;
      if (!error.empty()) text(320*unit_, 585*unit_, error, fg, 574*unit_);
      return;
    }
    case Page::Bake: {
      const auto &bake = view.bake;
      text(300*unit_, 100*unit_, bake.recipient, fg, 560*unit_);
      if (bake.busy) {
        asset_progress(bake_cancel_hit, bake_save_hit);
        return;
      }
      tile(asset_tray_back_tile, "Back", hovered(bake_back_hit));
      tile(bake_sources_tile, "Sources", !bake.cages || hovered(bake_sources_hit));
      tile(bake_cages_tile, "Cage", bake.cages || hovered(bake_cages_hit));
      if (!bake.cages)
        tile(bake_additive_tile, bake.additive ? "Add or remove" : "Replace source",
             bake.additive || hovered(bake_additive_hit));
      const auto summary = bake.cages ? "Cage / " + bake.cage : "Source / " + bake.sources;
      text(320*unit_, 269*unit_, summary, fg, 580*unit_);
      asset_sources(bake, bake_first_row, bake_back_page, bake_next_page);
      for (size_t i = 0; i < bake.controls.size(); ++i) {
        const auto &control = bake.controls[i];
        tile(asset_tray_control_tile(i), control.label, hovered(first_slot + int(i)), !control.enabled);
      }
      if (bake.command_press && view.hover[bake.command_press->pointer] == first_slot + int(bake.command_press->slot))
        tile_outline(asset_tray_control_tile(bake.command_press->slot));
      asset_notice(bake.work);
      return;
    }
    case Page::Skin: {
      const auto &skin = view.skin;
      text(300*unit_, 100*unit_, skin.recipient, fg, 560*unit_);
      if (skin.busy) {
        asset_progress(skin_cancel_hit, skin_save_hit);
        return;
      }
      tile(skin_back_tile, "Back", hovered(skin_back_hit));
      if (skin.can_open_joints) tile(skin_joints_tile, "Rig joints", hovered(skin_joints_hit));
      const auto outline = [&] {
        if (skin.command_press && view.hover[skin.command_press->pointer] == first_slot + int(skin_run_slot))
          tile_outline(asset_tray_control_tile(skin_run_slot));
      };
      if (skin.cleanup) {
        text(320*unit_, 211*unit_, "Clean skin weights", fg);
        const auto &limits = s.skin_options.limits;
        text(320*unit_, 256*unit_, std::to_string(limits.max_influences) + " influences / prune " +
             std::to_string(limits.prune), fg, 560*unit_);
        const auto locked = std::ranges::count_if(s.weights.locks, [](uint8_t value) { return value != 0; });
        text(320*unit_, 294*unit_, std::to_string(locked) + " joint locks kept", fg, 560*unit_);
        for (size_t i : {size_t(2), size_t(3), skin_run_slot, size_t(7)}) {
          const auto &control = skin.controls[i];
          tile(asset_tray_control_tile(i), control.label, hovered(first_slot + int(i)), !control.enabled);
        }
        outline();
        asset_notice(skin.work);
        return;
      }
      if (skin.can_clean) tile(skin_cleanup_tile, "Clean weights", hovered(skin_cleanup_hit));
      for (size_t i = 0; i < skin_methods.size(); ++i)
        tile(skin_method_tile(i), skin_methods[i], int(i) == skin.method || hovered(skin_first_method + int(i)));
      text(320*unit_, 269*unit_, "Source / " + skin.reference_name, fg, 580*unit_);
      asset_sources(skin, skin_first_row, skin_back_page, skin_next_page);
      for (size_t i = 0; i < skin.controls.size(); ++i) {
        const auto &control = skin.controls[i];
        tile(asset_tray_control_tile(i), control.label, control.active || hovered(first_slot + int(i)), !control.enabled);
      }
      outline();
      asset_notice(skin.work);
      return;
    }
    case Page::RigFit: {
      const auto &fit = view.fit;
      text(300*unit_, 100*unit_, fit.name, fg, 560*unit_);
      if (fit.busy) {
        asset_progress(fit_cancel_work_hit, fit_save_hit);
        return;
      }
      if (fit.placing) {
        text(320*unit_, 257*unit_, fit.summary, fg, 580*unit_);
        text(320*unit_, 313*unit_, "Place with grip position and trigger", fg);
        text(320*unit_, 365*unit_, "Stick click cancels placement", fg);
        return;
      }
      tile(fit_back_tile, fit.finished ? "Back" : "Cancel fitting", hovered(fit_back_hit));
      if (fit.finished) {
        text(320*unit_, 287*unit_, s.message, fg, 574*unit_);
        tile(asset_tray_save_tile, "Save", hovered(fit_save_hit), !fit.can_save);
        tile(fit_apply_tile, "Rig joints", hovered(fit_apply_hit));
        return;
      }
      tile(fit_mode_tile, fit.settings ? "Markers" : "Fitting options", hovered(fit_mode_hit));
      text(320*unit_, 223*unit_, fit.summary, fg, 580*unit_);
      text(320*unit_, 267*unit_, fit.progress, fg, 580*unit_);
      asset_sources(fit, fit_first_row, fit_previous_hit, fit_next_hit);
      for (size_t i = 0; i < fit.controls.size(); ++i) {
        const auto &control = fit.controls[i];
        if (control.label) tile(asset_tray_control_tile(i), control.label, hovered(first_slot + int(i)), !control.enabled);
      }
      tile(fit_apply_tile, fit.apply, hovered(fit_apply_hit), !fit.can_apply);
      if (fit.apply_press && view.hover[fit.apply_press->pointer] == fit_apply_hit) tile_outline(fit_apply_tile);
      if (!s.error.empty()) text(320*unit_, 437*unit_, s.error, fg, 574*unit_);
      return;
    }
    case Page::Files: {
      const auto &files = view.files;
      const bool projects = files.mode == FileMode::Projects;
      if (files.importing) {
        if (files.saving_project) {
          text(320*unit_, 287*unit_, s.message, fg, 574*unit_);
          return;
        }
        if (!files.creating_project) text(320*unit_, 100*unit_, files.selection, fg, 570*unit_);
        if (projects) {
          text(320*unit_, 287*unit_, s.message, fg, 574*unit_);
          tile(asset_tray_cancel_tile, files.creating_project ? "Cancel creation" : "Cancel open",
               hovered(files_cancel_work_hit), !s.can_cancel_asset);
        } else asset_progress(files_cancel_work_hit, files_save_hit);
        return;
      }
      if (files.save_as) {
        const bool exporting = files.mode == FileMode::Export;
        text(320*unit_, 61*unit_, exporting ? files.selection : "Save new project", fg);
        const auto &destination = files.save_as->destination;
        text(320*unit_, 250*unit_, destination.substr(destination.find_last_of('/') + 1), fg, 574*unit_);
        text(320*unit_, 303*unit_, files.folder, fg, 574*unit_);
        if (!files.error.empty()) text(320*unit_, 437*unit_, files.error, fg, 574*unit_);
        tile(asset_tray_cancel_tile, "Edit name", true);
        tile(asset_tray_save_tile, exporting ? "Export new file" : "Save project", hovered(files_confirm_save_hit) ||
             (files.press && files.press->hit == files_confirm_save_hit));
        return;
      }
      if (files.open_review) {
        text(320*unit_, 61*unit_, "Open project", fg);
        text(320*unit_, 230*unit_, "Open this project in the workspace?", fg, 574*unit_);
        text(320*unit_, 292*unit_, files.selection, fg, 574*unit_);
        text(320*unit_, 335*unit_, files.destination, fg, 574*unit_);
        tile(asset_tray_cancel_tile, "Cancel", true);
        tile(asset_tray_save_tile, "Open project", hovered(files_confirm_open_hit) ||
             (files.press && files.press->hit == files_confirm_open_hit));
        return;
      }
      if (files.new_review) {
        text(320*unit_, 61*unit_, "New project", fg);
        const auto pressed = [&](int hit) { return hovered(hit) || (files.press && files.press->hit == hit); };
        tile(files_new_sphere_tile, "Clay sphere", pressed(files_new_sphere_hit));
        tile(files_new_empty_tile, "Empty sculpt", pressed(files_new_empty_hit));
        tile(asset_tray_cancel_tile, "Cancel", true);
        return;
      }
      const bool exporting = files.mode == FileMode::Export;
      if (files.can_recover) tile(files_recovery_tile, "Recovery", hovered(recovery_entry_hit));
      tile(files_projects_tile, "Projects", projects || hovered(files_projects_hit));
      tile(files_import_tile, "Import", (!exporting && !projects) || hovered(files_import_hit));
      tile(files_export_tile, "Export", exporting || hovered(files_export_hit));
      tile(files_back_tile, "Back", hovered(files_back_hit));
      text(320*unit_, 215*unit_, exporting ? files.destination : files.folder, fg, 590*unit_);
      text(320*unit_, 255*unit_, files.mode == FileMode::Options ? "Import options" :
           files.scanning && !exporting ? "Scanning folder…" : files.selection, fg, 590*unit_);
      asset_sources(files, files_first_row, files_previous_hit, files_next_hit);
      for (size_t i = 0; i < files.controls.size(); ++i) {
        const auto &control = files.controls[i];
        if (!control.label.empty())
          tile(asset_tray_control_tile(i), control.label, hovered(first_slot + int(i)), !control.enabled);
      }
      const bool holding_import = files.press && files.press->import;
      tile(fit_apply_tile, files.apply, hovered(files_apply_hit) ||
           (!holding_import && files.press && files.press->hit == files_apply_hit),
           !files.can_apply);
      if (holding_import && view.hover[files.press->pointer] == files_apply_hit) tile_outline(fit_apply_tile);
      if (!files.error.empty()) text(320*unit_, 437*unit_, files.error, fg, 574*unit_);
      else if (projects && files.can_save_before_open)
        text(320*unit_, 437*unit_, "Save first to " + files.save_path, fg, 574*unit_);
      else if (exporting) {
        const std::weak_ptr<ExportWork> empty_job;
        if (files.export_work.owner_before(empty_job) || empty_job.owner_before(files.export_work))
          text(320*unit_, 437*unit_, files.status, fg, 574*unit_);
      } else asset_notice(files.work);
      return;
    }
    case Page::Recovery: {
      const auto &tray = view.recovery;
      if (tray.busy) {
        text(320*unit_, 284*unit_, tray.restoring ? s.message : "Scanning recovery checkpoints…", fg, 574*unit_);
        if (tray.restoring)
          tile(asset_tray_cancel_tile, "Cancel restore", hovered(recovery_cancel_hit), !s.can_cancel_asset);
        return;
      }
      tile(asset_tray_back_tile, "Files", hovered(recovery_back_hit), tray.confirmation.has_value());
      if (tray.confirmation) {
        text(320*unit_, 227*unit_, "Restore this checkpoint as an untitled project?", fg, 574*unit_);
        text(320*unit_, 298*unit_, tray.selection, fg, 574*unit_);
        if (!tray.source_path.empty()) text(320*unit_, 341*unit_, tray.source_path, fg, 574*unit_);
        tile(asset_tray_cancel_tile, "Cancel", true);
        tile(recovery_confirm_tile, "Restore copy",
             hovered(recovery_confirm_hit) || (tray.press && tray.press->hit == recovery_confirm_hit));
        return;
      }
      text(320*unit_, 213*unit_, tray.selected && !tray.source_path.empty() ? tray.source_path :
           tray.selected ? tray.selection : tray.count ? "Choose a checkpoint" : "No recovery checkpoints found", fg, 574*unit_);
      if (tray.can_save)
        text(320*unit_, 254*unit_, "Save first to " + tray.save_path, fg, 574*unit_);
      asset_sources(tray, recovery_first_row, recovery_previous_hit, recovery_next_hit);
      if (!tray.error.empty()) text(320*unit_, 437*unit_, tray.error, fg, 574*unit_);
      tile(recovery_refresh_tile, "Refresh", hovered(recovery_refresh_hit), !tray.can_refresh);
      tile(recovery_save_tile, "Save current project", hovered(recovery_save_hit), !tray.can_save);
      tile(recovery_restore_tile, "Review restore",
           hovered(recovery_restore_hit) || (tray.press && tray.press->hit == recovery_restore_hit), !tray.can_restore);
      return;
    }
    case Page::Avatar: {
      const auto &avatar = view.avatar;
      if (avatar.busy) {
        text(320*unit_, 204*unit_, avatar.part, fg, 580*unit_);
        asset_progress(avatar_cancel_work_hit, avatar_save_work_hit);
        return;
      }
      tile(asset_tray_back_tile, "Scene nodes", hovered(avatar_back_hit));
      if (avatar.can_copy_style) tile(avatar_copy_tile, "Copy style", hovered(avatar_copy_hit));
      text(320*unit_, 204*unit_, avatar.name, fg, 580*unit_);
      text(320*unit_, 265*unit_, avatar.part, fg, 580*unit_);
      asset_sources(avatar, avatar_first_row, avatar_previous_hit, avatar_next_hit);
      for (size_t i = 0; i < avatar.controls.size(); ++i) {
        const auto &control = avatar.controls[i];
        tile(asset_tray_control_tile(i), control.label, hovered(first_slot + int(i)), !control.enabled);
      }
      if (!s.error.empty()) text(320*unit_, 437*unit_, s.error, fg, 574*unit_);
      return;
    }
    case Page::Expressions: {
      const auto &tray = view.expressions;
      if (tray.busy) {
        asset_progress(expression_cancel_work_hit, expression_save_hit);
        return;
      }
      tile(asset_tray_back_tile, "Cancel", hovered(expression_back_hit));
      if (!tray.name.empty())
        text((tray.can_show_bindings ? 225 : 320)*unit_, 220*unit_, tray.name, fg, (tray.can_show_bindings ? 398 : 574)*unit_);
      if (!tray.error.empty() || !tray.ready)
        text(320*unit_, 254*unit_, tray.error.empty() ? "Preparing expression preview…" : tray.error, fg, 574*unit_);
      if (tray.can_show_bindings)
        tile(expression_bindings_tile, tray.inspecting_bindings ? "Expressions" : "Shape bindings", hovered(expression_bindings_hit));
      if (tray.inspecting_bindings) {
        for (size_t i = 0; i < tray.count; ++i) {
          const auto &row = tray.rows[i];
          const auto box = expression_binding_tile(i);
          tile(box, "", hovered(expression_first_row + int(i)) || (tray.press && tray.press->row == i), !row.enabled);
          const int center = int((box.x + box.width / 2) * width_), room = int(box.width * width_) - 10 * unit_;
          text(center, int((box.y + .021f) * height_), row.name, fg, room);
          text(center, int((box.y + .049f) * height_), tray.binding_details[i], fg, room);
        }
        asset_source_pages(tray, expression_previous_hit, expression_next_hit);
        return;
      }
      asset_sources(tray, expression_first_row, expression_previous_hit, expression_next_hit);
      if (tray.count) {
        const bool moving = tray.press && tray.press->hit == expression_weight_hit;
        const float weight = moving ? tray.press->weight : tray.weight;
        const auto label = tray.binary ? (weight > 0 ? "On" : "Off") :
            "Weight " + std::to_string(int(std::lround(weight * 100))) + "%";
        tile(expression_weight_tile, label, moving || hovered(expression_weight_hit));
        if (!tray.binary) {
          const auto box = expression_weight_tile;
          const auto width = int(box.width * 624 * unit_);
          const auto x = int((box.x * 640 + 5) * unit_), y = int((box.y + box.height) * 640 * unit_);
          rect(x, y, width, 3 * unit_, button_background);
          rect(x, y, int(width * weight), 3 * unit_, accent);
        }
        tile(expression_reset_tile, "Reset", hovered(expression_reset_hit), !tray.has_weights);
        tile(expression_apply_tile, "Apply pose", hovered(expression_apply_hit) ||
             (tray.press && tray.press->hit == expression_apply_hit), !tray.ready || !tray.has_weights);
      }
      return;
    }
    case Page::Creator: {
      const auto &tray = view.creator;
      text(320*unit_, 100*unit_, tray.name, fg, 570*unit_);
      if (tray.busy) {
        asset_progress(creator_cancel_work_hit, creator_save_hit);
        return;
      }
      tile(asset_tray_back_tile, tray.instance ? "Back" : "Cancel", hovered(creator_back_hit));
      if (tray.instance) {
        text(320*unit_, 284*unit_, "Avatar created", fg);
        if (!s.error.empty()) text(320*unit_, 376*unit_, s.error, fg, 574*unit_);
        tile(asset_tray_save_tile, "Save project", hovered(creator_save_hit), !tray.can_save);
        tile(fit_apply_tile, "Open Avatar", hovered(creator_apply_hit));
        return;
      }
      for (size_t i = 0; i < vroid_baselines.size(); ++i)
        tile(creator_baseline_tile(i), creator_baseline_labels[i],
             tray.controls.baseline == vroid_baselines[i] || hovered(creator_first_base + int(i)));
      for (size_t i = 0; i < humanoid_preset_labels.size(); ++i)
        tile(creator_preset_tile(i), humanoid_preset_labels[i],
             tray.preset == HumanoidPreset(i) || hovered(creator_first_preset + int(i)));
      const auto first = tray.page * asset_source_page_size;
      for (size_t i = 0; i < creator_field_count(tray.page); ++i) {
        const auto action = creator_first_field + int(i);
        tile(asset_source_tile(i), humanoid_fields[first + i].label,
             first + i == tray.field || hovered(action) || (tray.press && tray.press->hit == action));
      }
      const auto &field = humanoid_fields[tray.field];
      const auto value = field.value(tray.controls);
      char caption[80];
      std::snprintf(caption, sizeof(caption), "%s   %.2f", field.label, double(value));
      text(320*unit_, 442*unit_, caption, fg, 574*unit_);
      tile(creator_decrease_tile, "−", hovered(creator_decrease_hit));
      tile(creator_increase_tile, "+", hovered(creator_increase_hit));
      tile(creator_slider_tile, "", hovered(creator_slider_hit) || (tray.press && tray.press->hit == creator_slider_hit));
      const auto t = (value - field.minimum) / (field.maximum - field.minimum);
      rect(137*unit_, 492*unit_, 366*unit_, 5*unit_, fg);
      rect((137 + int(366*t) - 4)*unit_, 482*unit_, 8*unit_, 25*unit_, accent);
      tile(projection_page_tile(false), "Previous", hovered(creator_previous_hit), !tray.page);
      tile(projection_page_tile(true), "Next", hovered(creator_next_hit), tray.page + 1 == creator_pages);
      tile(fit_apply_tile, "Create", hovered(creator_apply_hit), !tray.available);
      if (tray.applying && view.hover[tray.applying->pointer] == creator_apply_hit) tile_outline(fit_apply_tile);
      const auto &error = tray.error.empty() ? s.error : tray.error;
      const std::weak_ptr<const AssetWork> empty_job;
      const bool ran_job = tray.work.owner_before(empty_job) || empty_job.owner_before(tray.work);
      text(320*unit_, 546*unit_, !error.empty() ? error : ran_job ? s.message : "Page " +
           std::to_string(tray.page + 1) + " / " + std::to_string(creator_pages), fg, 574*unit_);
      return;
    }
    case Page::Projection: {
      const auto &tray = view.projection;
      const auto *projection = s.projection.get();
      if (view.contact_paint_pointer) {
        text(320*unit_, 195*unit_, tray.paint_label, fg, 574*unit_);
        text(320*unit_, 320*unit_, view.contact_paint_finishing ? "Finishing stroke…" : "Release away from the tray to keep the stroke", fg);
        if (view.contact_paint_finishing) {
          tile(contact_paint_cancel_tile(Page::Projection), "Cancel work", hovered(contact_paint_cancel_hit));
          tile(node_document_tile(Page::Projection, 2), "Save when ready", hovered(contact_paint_save_hit));
        }
        return;
      }
      if (tray.paint) {
        text(320*unit_, 195*unit_, tray.paint_label, fg, 574*unit_);
        node_document_controls();
        text(320*unit_, 365*unit_, "Point past the tray and touch the mesh to paint", fg);
        tile(projection_paint_tile, "Done painting", hovered(projection_paint_toggle));
        return;
      }
      if (tray.can_paint || (projection && projection->image && projection->panel == ProjectionPanel::Tools &&
                            !projection->loading && !projection->browsing))
        tile(projection_paint_tile, "Paint on mesh", hovered(projection_paint_toggle), !tray.can_paint);
      for (size_t i = 0; i < tray.control_count; ++i) {
        const auto &control = tray.controls[i];
        tile(projection_control_tile(tray, i), control.label, control.active || hovered(first_slot + int(i)),
             !control.enabled);
      }
      if (tray.browser && projection) {
        const auto caption = projection->browsing ? "Reading folder…" :
            projection->error.empty() ? projection->directory.string() : projection->error;
        text(320*unit_, 195*unit_, caption, fg);
        for (size_t i = 0; i < tray.entry_count; ++i) {
          const auto index = tray.page * projection_page_size + i;
          const auto &entry = projection->entries[index];
          tile(projection_entry_tile(i), entry.directory ? entry.name + "/" : entry.name,
               hovered(projection_entry_first + int(i)) || (tray.press && tray.press->index == index));
        }
        if (tray.pages > 1) {
          tile(projection_page_tile(false), "Previous", hovered(projection_previous), !tray.page);
          tile(projection_page_tile(true), "Next", hovered(projection_next), tray.page + 1 == tray.pages);
          text(320*unit_, 599*unit_, std::to_string(tray.page + 1) + " / " + std::to_string(tray.pages), fg);
        } else if (!tray.entry_count && !projection->browsing && !projection->loading && projection->error.empty())
          text(320*unit_, 340*unit_, "No PNG images or folders", fg);
      } else if (projection) {
        if (projection->loading) text(320*unit_, 195*unit_, "Loading image…", fg);
        else if (projection->image) text(320*unit_, 195*unit_, projection->image->name, fg);
        if (!projection->error.empty()) text(320*unit_, 548*unit_, projection->error, fg);
        else if (projection->panel == ProjectionPanel::Parameters)
          text(320*unit_, 548*unit_, projection_parameter_text(projection->settings, projection->parameter), fg);
      }
      return;
    }
    case Page::TextureSets: {
      const auto &tray = view.texture_sets;
      if (tray.membership_busy) {
        asset_progress(texture_set_cancel_work, texture_set_save_work);
        return;
      }
      const auto first = tray.page * texture_set_page_size;
      const auto active = std::ranges::find(s.texture_sets, tray.active, &TextureSetInfo::id);
      const auto caption = !s.error.empty() ? s.error : tray.busy ? s.message : tray.picking ? "Point at the mesh and press trigger" :
          active == s.texture_sets.end() ? std::string{} : "Painting " + active->name;
      text(320*unit_, 195*unit_, caption, fg, 574*unit_);
      for (size_t i = 0; i < tray.count; ++i) {
        const auto &entry = s.texture_sets[first + i];
        const auto label = entry.name + " / " + std::to_string(entry.resolution) + " px";
        const auto index = texture_set_first + int(i);
        tile(texture_set_tile(i), label, entry.id == tray.active || hovered(index) ||
             (tray.press && tray.press->hit == index), !tray.can_select && entry.id != tray.active);
      }
      for (size_t i = 0; i < tray.control_count; ++i) {
        const auto &control = tray.controls[i];
        const auto hit = first_slot + int(i);
        tile(texture_set_control_tile(i), control.label, control.active || hovered(hit) ||
             (tray.press && tray.press->hit == hit), !control.enabled);
      }
      text(320*unit_, 421*unit_, "Picked faces / " + std::to_string(s.texture_faces.size()), fg);
      if (tray.pages > 1) {
        tile(projection_page_tile(false), "Previous", hovered(texture_set_previous), tray.busy || !tray.page);
        tile(projection_page_tile(true), "Next", hovered(texture_set_next), tray.busy || tray.page + 1 == tray.pages);
        text(320*unit_, 599*unit_, std::to_string(tray.page + 1) + " / " + std::to_string(tray.pages), fg);
      }
      return;
    }
    case Page::Selection: {
      const auto &tray = view.selection_tray;
      tile(selection_control(SelectIsolate), tray.isolated ? "End isolation" : "Isolate active",
           tray.isolated || hovered(first_slot + SelectIsolate) ||
           (tray.press && tray.press->hit == first_slot + SelectIsolate), !tray.can_toggle_isolation);
      tile(selection_control(SelectDirect), s.selection_mode ? "Direct select on" : "Direct select off",
           s.selection_mode || hovered(first_slot + SelectDirect));
      tile(selection_control(SelectGhost), "Ghost unselected", s.selection_focus || hovered(first_slot + SelectGhost));
      tile(selection_control(SelectFloating), "Floating hierarchy", hovered(first_slot + SelectFloating));
      tile(selection_control(SelectMulti), "Multi-select", tray.multi || hovered(first_slot + SelectMulti));
      tile(selection_control(SelectVisible), "Select visible", hovered(first_slot + SelectVisible), !tray.can_select_visible);
      tile(selection_control(SelectClear), "Clear selection", hovered(first_slot + SelectClear), !tray.can_clear);
      const auto pointed = [&](int id) { return hovered(id) || (tray.press && tray.press->hit == id); };
      for (size_t i = 0; i < tray.count; ++i) {
        const auto &row = tray.rows[i];
        if (row.group)
          tile(selection_disclosure_tile(i), row.expanded ? "-" : "+", pointed(selection_first_disclosure + int(i)));
        const auto box = selection_row_tile(i, row.group);
        const bool highlighted = row.selected || pointed(selection_first_row + int(i));
        tile(box, "", highlighted);
        tile(selection_inspect_tile(i), "Inspect", pointed(selection_first_inspect + int(i)));
        const bool revealed = tray.revealed_node && tray.revealed_node->key == NodeKey{row.id, row.group};
        if (revealed)
          rect(int((box.x + .006f) * width_), int((box.y + .006f) * height_), 5*unit_,
               int((box.height - .012f) * height_), highlighted ? fg : accent);
        const int baseline = int((box.y + box.height * .5f) * height_) + pixels_ / 3;
        const int left = int(.17f * width_) + int(std::min(row.depth, 12u)) * 14 * unit_;
        const int room = int(.575f * width_) - left;
        const auto name = row.active && (!row.visible || row.locked) ? "* " + row.name : row.name;
        text(left, baseline, name, fg, room, true);
        std::string status;
        if (row.group) status = row.partial ? "Some selected" : "";
        else if (!row.visible && row.locked) status = "Hidden / Locked";
        else if (!row.visible) status = "Hidden";
        else if (row.locked) status = "Locked";
        else if (row.id == tray.isolated) status = "Isolated";
        else if (row.id == s.active_object) status = "Active";
        if (revealed && status.empty()) status = "Node focus";
        text(int(.687f * width_), baseline, status, fg, int(.208f * width_));
      }
      auto summary = std::to_string(s.selected_objects.size()) + " selected";
      if (tray.pages > 1) {
        tile(selection_page_tile(false), "Previous", hovered(selection_previous), !tray.page);
        tile(selection_page_tile(true), "Next", hovered(selection_next), tray.page + 1 == tray.pages);
        summary += " / " + std::to_string(tray.page + 1) + " of " + std::to_string(tray.pages);
      }
      text(320 * unit_, 606 * unit_, summary, fg, 270 * unit_);
      return;
    }
    case Page::History: {
      const auto draft = view.draft.kind != Draft::None;
      const auto &history = view.history;
      const bool ready = (!s.retopology || !s.retopology->busy) &&
          (!history.draft_history || history.draft_ready);
      const bool choosing_state = history.press && history.press->hit != history_return_hit;
      const auto focused_card = [&]() -> const HistoryCard * {
        if (choosing_state) return &history.press->card;
        if (history.fork && hovered(history_restore_fork_hit)) return &*history.fork;
        for (size_t i = 0; i < history.count; ++i)
          if (hovered(first_slot + int(history_first_card + i))) return &history.cards[i];
        return nullptr;
      };
      const auto describe_target = [](const HistoryTarget &target, size_t selected) {
        std::string detail;
        if (target.shape_key)
          detail = (target.shape_key->empty() ? "No shape key" : "Shape key " + *target.shape_key) + " / ";
        if (!target.joint.empty()) detail += "Edited joint " + target.joint + " / ";
        detail += target.object;
        if (!target.shape_key && target.joint.empty()) {
          if (!target.field.empty()) detail += " / " + target.field;
          if (!target.layer.empty()) detail += " / " + target.layer;
        }
        if (selected != 1) detail += " / " + std::to_string(selected) + " selected";
        return detail;
      };
      const auto heading = [&](std::string fallback) {
        const auto *card = focused_card();
        return card && !card->target.object.empty() ? describe_target(card->target, card->selected_count) : fallback;
      };
      const auto draw_state = [&](const HistoryCard &card, Tile box, const std::string &label, bool marked) {
        tile(box, "", marked);
        const int center = int((box.x + box.width / 2) * width_);
        const int room = int(box.width * width_) - 12 * unit_;
        const int title_baseline = int((box.y + .036f) * height_);
        if (card.saved) {
          const int badge = 53 * unit_;
          text(center - badge / 2, title_baseline, label, fg, room - badge - 4 * unit_);
          text(center + (room - badge) / 2, title_baseline, "Saved", fg, badge);
        } else text(center, title_baseline, label, fg, room);
        const int baseline = int((box.y + .078f) * height_);
        if (card.selected_count == 1) text(center, baseline, card.target.object, fg, room);
        else {
          const int status_room = 83 * unit_;
          text(center - room / 2, baseline, card.target.object, fg, room - status_room - 4 * unit_, true);
          text(center + (room - status_room) / 2, baseline, std::to_string(card.selected_count) + " selected", fg, status_room);
        }
      };
      if (!draft) {
        tile(history_save_tile, s.project_path.empty() ? "Save recovery" : "Save current",
             hovered(node_document_first + 2) || (view.document_press && view.document_press->control == 2),
             !view.document_enabled[2]);
        if (view.files.available) tile(history_projects_tile, "Projects", hovered(files_entry_hit));
        const auto status = s.dirty ? "Current unsaved" : !s.project_path.empty() ? "Current saved" :
            s.recovery_save_path.empty() ? "" : "Recovery saved";
        text(86*unit_, 102*unit_, status, fg, 144*unit_);
      }
      if (history_switch)
        tile(history_branches_tab, history.show_branches && !history.open_branch ? "Timeline" : "Branches",
             hovered(history_branches_hit));
      if (const auto &target = history.return_graph) {
        const auto label = target->page == Page::Nodes ? "Back to Nodes" :
            target->page == Page::Selection ? "Back to Selection" :
            target->page == Page::Layers ? "Back to layers" :
            target->page == Page::Materials ? "Back to materials" :
            target->page == Page::Shapes ? "Back to shape keys" : "Back to rig joints";
        tile(history_return_tile, label, hovered(history_return_hit) ||
             (history.press && history.press->hit == history_return_hit));
      }
      if (!draft && history.open_branch) {
        text(320*unit_, 236*unit_, heading("Branch ending at state " + std::to_string(history.open_branch)), fg);
        text(320*unit_, 282*unit_, choosing_state ? "Release on the state to restore" :
             "Restore a state as a new edit", fg);
        const auto marked = [&](int index) {
          return hovered(index) || (history.press && history.press->hit == index);
        };
        if (history.fork) draw_state(*history.fork, history_fork_tile, "Fork", marked(history_restore_fork_hit));
        for (size_t i = 0; i < history.count; ++i) {
          const auto &card = history.cards[i];
          draw_state(card, history_card_tile(i), card.content == history.open_branch ? "Tip" : edit_label(card.edit),
                     marked(first_slot + int(history_first_card + i)));
        }
        if (history.pages > 1) {
          tile(history_page_tile(false), "Older", hovered(first_slot + int(history_older)), !history.branch_page);
          tile(history_page_tile(true), "Newer", hovered(first_slot + int(history_newer)),
               history.branch_page + 1 == history.pages);
          text(320*unit_, 605*unit_, std::to_string(history.branch_page + 1) + " / " + std::to_string(history.pages), fg);
        }
        return;
      }
      if (!draft && history.show_branches) {
        auto detail = choosing_state ? heading("Release on the branch to restore") : std::string("Restore a branch as a new edit");
        if (!choosing_state) {
          for (size_t i = 0; i < history.branch_count; ++i) {
            if (!hovered(history_branch_first + int(i)) && !hovered(history_browse_first + int(i))) continue;
            const auto &branch = history.branches[i];
            detail = describe_target(branch.target, branch.selected_count);
            break;
          }
        }
        if (history.return_graph) text(395*unit_, 101*unit_, detail, fg, 455*unit_);
        else text(320*unit_, 201*unit_, detail, fg);
        for (size_t i = 0; i < history.branch_count; ++i) {
          const auto &branch = history.branches[i];
          auto box = history_branch_tile(i);
          const auto index = history_branch_first + int(i);
          box.width = .71f;
          tile(history_browse_tile(i), "Browse", hovered(history_browse_first + int(i)));
          tile(box, branch.target.object + " / " + edit_label(branch.edit),
               hovered(index) || (history.press && history.press->hit == index));
          auto caption = "State " + std::to_string(branch.tip) + " from " + std::to_string(branch.fork);
          if (branch.selected_count != 1) caption += " / " + std::to_string(branch.selected_count) + " selected";
          text(int((box.x + box.width/2)*width_), int((box.y + .078f)*height_),
               caption + (branch.saved ? " / Saved" : ""), fg, int((box.width - .03f)*width_));
        }
        return;
      }
      text(320*unit_, 233*unit_, !draft ? heading("Document history") :
           view.draft.kind == Draft::Polygon ? "Polygon draft history" :
           view.draft.kind == Draft::Cut ? "Plane cut draft history" : "Retopology draft history", fg);
      rect(170*unit_, 335*unit_, 300*unit_, 3*unit_, accent);
      tile(history_node(0), "Previous", hovered(first_slot), !ready || !s.can_undo);
      const bool current_page = history.draft_history ? history.page == history.draft_history->current / history_page_size
          : draft || history.page == view.undo / history_page_size;
      tile(history_node(1), current_page ? "Current" : "Show current", current_page || hovered(first_slot + 1));
      tile(history_node(2), "Next", hovered(first_slot + 2), !ready || !s.can_redo);
      if (!draft) {
        text(115*unit_, 407*unit_, edit_label(view.previous_edit), fg, 185*unit_);
        text(525*unit_, 407*unit_, edit_label(view.next_edit), fg, 185*unit_);
      }
      if (!draft || history.draft_history) {
        if (choosing_state) text(320*unit_, 407*unit_, "Release on card", fg, 185*unit_);
        if (history.count > 1 || history.pages > 1) {
          for (size_t i = 0; i < history.count; ++i) {
            const auto &card = history.cards[i];
            const auto box = history_card_tile(i);
            const auto index = first_slot + int(history_first_card + i);
            const bool marked = !card.steps || hovered(index) || (history.press && history.press->hit == index);
            if (draft) {
              if (card.steps) tile(box, std::string(card.draft_edit), marked, !ready);
              else {
                tile(box, "", true);
                const int center = int((box.x + box.width / 2) * width_);
                const int room = int(box.width * width_) - 12 * unit_;
                text(center, int((box.y + .036f) * height_), "Current", fg, room);
                text(center, int((box.y + .078f) * height_), std::string(card.draft_edit), fg, room);
              }
            } else {
              const auto label = !card.steps ? std::string("Current")
                  : (card.steps < 0 ? "Before " : "After ") + std::string(edit_label(card.edit));
              draw_state(card, box, label, marked);
            }
          }
          if (history.pages > 1) {
            tile(history_page_tile(false), "Older", hovered(first_slot + int(history_older)), !history.page);
            tile(history_page_tile(true), "Newer", hovered(first_slot + int(history_newer)), history.page + 1 == history.pages);
            text(320*unit_, 605*unit_, std::to_string(history.page + 1) + " / " + std::to_string(history.pages), fg);
          }
        } else {
          text(320*unit_, 449*unit_, history.cards[0].saved ? "Saved" : "No recorded edits", fg);
        }
      }
      break;
    }
    case Page::Nodes: {
      const auto &graph = view.graph;
      if (!graph.link) {
        tile(graph_control(graph, SelectObjects), graph.can_remesh ? "Select" : "Select objects",
             graph.selecting || hovered(first_slot + SelectObjects),
             graph.drag.has_value());
        if (graph.can_remesh)
          tile(node_remesh_tile, "Remesh", hovered(remesh_entry_hit));
        if (graph.selecting && graph.selection_count)
          tile(graph_control(ClearObjects), "Clear selection", hovered(first_slot + ClearObjects), graph.drag.has_value());
        if (graph.can_add_sculpt)
          tile(graph_control(graph, AddSculpt), "Add sculpt", hovered(first_slot + AddSculpt));
        if (graph.can_edit_polygons)
          tile(graph_control(EditPolygons), "Polygons", hovered(first_slot + EditPolygons));
        if (graph.can_retopologize)
          tile(graph_control(Retopologize), "Retopo", hovered(first_slot + Retopologize));
      }
      if (view.node_actions.available) {
        const auto label = graph.selecting ? "Manage selected" : graph.can_retopologize ? "Manage" : "Manage node";
        tile(graph_node_actions_tile(graph), label, hovered(node_actions_entry_hit));
      }
      const auto marked = [&](const Node &node) {
        return graph.selecting && !graph.link ? node.membership == NodeMembership::Selected : graph.selected == node.key;
      };
      // Draw the same parent edges as the model, behind the movable cards.
      for (const auto &node : graph.nodes) {
        if (!node.key.id) continue;
        const auto parent = std::ranges::find(graph.nodes, NodeKey{node.parent, true}, &Node::key);
        if (parent == graph.nodes.end()) continue;
        connection(node_tile(graph, *parent), node_tile(graph, node), marked(node) ? accent : fg);
      }
      for (size_t i = 0; i < graph.nodes.size(); ++i) {
        const auto &node = graph.nodes[i];
        const bool current = marked(node);
        const bool active = !node.key.group && node.key.id && node.key.id == s.active_object;
        const auto box = node_tile(graph, node);
        auto name = node.key.id && node.key.group ? "+ " + node.name : node.name;
        if (graph.selecting && !graph.link) {
          if (!node.key.id) name = current ? "Deselect visible" : "Select visible";
          else if (node.membership == NodeMembership::Partial) name = "Some · " + node.name;
        }
        const bool highlighted = current || hovered(first_slot + graph_first_node + int(i));
        if (active || node.parent_page) {
          tile(box, "", highlighted);
          const auto center = int((box.x + box.width / 2) * width_);
          const auto room = int(box.width * width_) - 10 * unit_;
          text(center, int((box.y + .036f) * height_), name, fg, room);
          auto detail = active ? std::string("Active") : std::string{};
          if (node.parent_page) detail += (active ? " / Parent page " : "Parent page ") + std::to_string(*node.parent_page + 1);
          text(center, int((box.y + .077f) * height_), detail, fg, room);
        } else tile(box, name, highlighted, graph.link && !node.parent_candidate);
        if (node_scene_selection(view) && !node.key.group &&
            std::ranges::find(s.selection_hover, node.key.id) != s.selection_hover.end()) tile_outline(box);
      }
      node_document_controls();
      if (node_paint) tile(node_paint_tile, "Paint", hovered(node_paint_hit));
      const auto count = std::to_string(graph.selection_count) + (graph.selection_count == 1 ? " object" : " objects");
      const auto pending_parent = graph.card_press && graph.card_press->linking &&
          view.hover[graph.card_press->pointer] == first_slot + graph.card_press->action
          ? std::ranges::find(graph.nodes, graph.card_press->key, &Node::key) : graph.nodes.end();
      auto label = pending_parent != graph.nodes.end() ? "Release to connect to " + pending_parent->name :
          !graph.notice.empty() ? graph.notice : graph.selecting ?
          (graph.link ? "Choose a parent for " + count : count + " selected" +
           (graph.selection_count && !graph.editable ? " / Read only" : "")) :
          graph.link ? "Choose a parent for " + graph.name :
           graph.name + (graph.parent.empty() ? "" : " / Parent: " + graph.parent) +
           (!view.node_actions.visible ? " / Hidden" : view.node_actions.locked ? " / Locked" :
            !graph.editable ? " / Read only" : graph.affine ? " / Affine local offsets" : "");
      if (graph.selecting && graph.selection_count && graph.pages > 1)
        label += " / " + std::to_string(graph.page + 1) + " of " + std::to_string(graph.pages);
      const bool children = graph.has_children && graph.selected && graph.children_of != graph.selected->id;
      const bool show_children = show_node_navigation(graph, ShowChildren);
      const bool show_parent = show_node_navigation(graph, ShowParent);
      if (graph.can_cut) tile(node_cut_button(graph), "Plane cut", hovered(cut_entry_hit));
      if (graph.can_activate)
        tile(graph_control(MakeActive), "Make active", hovered(first_slot + MakeActive) ||
             (graph.card_press && graph.card_press->action == MakeActive));
      if (!(graph.can_cut && graph.can_activate)) {
        const bool beside_action = graph.can_cut || graph.can_activate;
        text((beside_action ? 380 : 320) * unit_, 463 * unit_, label, fg,
             (beside_action ? 178 : show_children || show_parent ? 294 : 612) * unit_);
      }
      if (graph.editor_press && view.hover[graph.editor_press->pointer] == graph.editor_press->hit)
        if (const auto box = node_editor_tile(graph, graph.editor_press->hit)) tile_outline(*box);
      if (show_children)
        tile(graph_control(ShowChildren), children ? "Children" : "All nodes", hovered(first_slot + ShowChildren));
      if (show_parent)
        tile(graph_control(ShowParent), "Go to parent", hovered(first_slot + ShowParent));
      const auto disabled = !graph.editable || graph.link.has_value();
      if (graph.drag) {
        constexpr std::array instructions{"Move the controller", "Turn the controller", "Move hands apart or together"};
        text(320 * unit_, 512 * unit_, instructions[size_t(graph.drag->mode)], fg);
      } else if (graph.transform_mode == TransformMode::Scale) {
        char scale[32];
        if (graph.selecting) std::snprintf(scale, sizeof scale, "Scale +");
        else std::snprintf(scale, sizeof scale, "+ %.3g×", double(graph.transform.scale));
        tile(graph_control(ScaleDown), "Scale -", hovered(first_slot + ScaleDown), disabled);
        tile(graph_control(ScaleUp), scale, hovered(first_slot + ScaleUp), disabled);
      } else {
        const auto rotating = graph.transform_mode == TransformMode::Rotate;
        const auto &p = graph.transform.position;
        const auto values = rotating ? orientation_degrees(graph.transform.orientation) : std::array{p.x, p.y, p.z};
        for (int axis = 0; axis < 3; ++axis) {
          char down[36], up[36];
          std::snprintf(down, sizeof down, "%c-", "XYZ"[axis]);
          if (graph.selecting) std::snprintf(up, sizeof up, "%c+ %s", "XYZ"[axis], rotating ? "15°" : "5 cm");
          else if (rotating) std::snprintf(up, sizeof up, "%c+ %ld°", "XYZ"[axis], std::lround(values[axis]));
          else std::snprintf(up, sizeof up, "%c+ %.2f", "XYZ"[axis], double(values[axis]));
          const int action = XDown + axis * 2;
          tile(graph_control(action), down, hovered(first_slot + action), disabled);
          tile(graph_control(action + 1), up, hovered(first_slot + action + 1), disabled);
        }
      }
      for (int mode = MoveMode; mode <= ScaleMode; ++mode) {
        const std::array labels{"Move", "Rotate", "Scale"};
        tile(graph_control(mode), labels[mode - MoveMode],
             graph.transform_mode == TransformMode(mode - MoveMode) || hovered(first_slot + mode),
             graph.link.has_value() || graph.drag.has_value());
      }
      tile(graph_control(Parent), graph.link ? "Cancel link" : "Connect parent", hovered(first_slot + Parent),
           !graph.editable || graph.drag.has_value());
      tile(graph_control(AddGroup), graph.selecting ? "Group selected" : "New group", hovered(first_slot + AddGroup),
           !graph.can_add_group || graph.link.has_value() || graph.drag.has_value());
      if (graph.can_edit_uv)
        tile(graph_control(EditUvs), "Edit UVs", hovered(first_slot + EditUvs));
      tile(graph_control(PageBack), "Previous", hovered(first_slot + PageBack), graph.page == 0 || graph.drag.has_value());
      tile(graph_control(PageForward), "Next", hovered(first_slot + PageForward),
           graph.page + 1 == graph.pages || graph.drag.has_value());
      constexpr std::array drag_labels{"Hold to move", "Hold to rotate", "Hold to scale"};
      if (view.avatar.available)
        tile(graph_control(DragTransform), "Avatar", hovered(avatar_entry_hit));
      else tile(graph_control(DragTransform), graph.drag ? "Release to apply" :
                drag_labels[size_t(graph.transform_mode)],
                graph.drag.has_value() || hovered(first_slot + DragTransform), disabled);
      if (!disabled && !graph.drag)
        tile(graph_control(SetTransformValues), "Set values", hovered(first_slot + SetTransformValues));
      if (graph.pages > 1 && (!graph.selecting || !graph.selection_count))
        text(320 * unit_, 99 * unit_, std::to_string(graph.page + 1) + " / " + std::to_string(graph.pages), fg);
      return;
    }
    case Page::Layers:
    case Page::Shapes:
    case Page::Joints:
    case Page::Materials: {
      const auto &nodes = view.object_nodes;
      const bool shapes = view.page == Page::Shapes;
      const bool joints = view.page == Page::Joints;
      const bool materials = view.page == Page::Materials;
      if (nodes.edit_busy) {
        text(320*unit_, 100*unit_, nodes.name, fg, 570*unit_);
        if (joints && s.deformation && s.deformation->skeleton && nodes.active < s.deformation->skeleton->bones.size())
          text(320*unit_, 155*unit_, s.deformation->skeleton->bones[nodes.active].name, fg, 570*unit_);
        if (materials)
          text(320*unit_, 155*unit_, nodes.material, fg, 570*unit_);
        asset_progress(object_node_cancel_edit_work, object_node_save_edit);
        return;
      }
      if (!nodes.rename_name.empty())
        tile(object_node_rename_tile, materials ? "Rename field" : shapes ? "Rename key" : "Rename layer",
             hovered(object_node_rename));
      if (view.page == Page::Layers && nodes.can_delete)
        tile(layer_delete_tile, "Delete layer", hovered(layer_delete_hit));
      for (size_t i = 0; i < nodes.count; ++i) {
        const auto &node = nodes.nodes[i];
        const auto color = node.id == nodes.active ? accent : fg;
        if (!joints || nodes.joints.scope || node.parent < 0)
          connection(object_node_parent_tile, object_node_tile(i), color, true);
        else {
          const auto end = nodes.nodes.begin() + nodes.count;
          const auto parent = std::find_if(nodes.nodes.begin(), end, [&](const auto &card) { return card.id == uint64_t(node.parent); });
          if (parent != end) connection(object_node_tile(size_t(parent - nodes.nodes.begin())), object_node_tile(i), color);
        }
      }
      tile(object_node_parent_tile, nodes.material.empty() ? nodes.name : "");
      if (!nodes.material.empty()) {
        const int room = int(object_node_parent_tile.width * width_) - 10 * unit_;
        text(320*unit_, 215*unit_, nodes.name, fg, room);
        text(320*unit_, 236*unit_, nodes.material, fg, room);
      }
      node_document_controls();
      if (shapes && !nodes.count) text(320*unit_, 348*unit_, "No shape keys", fg);
      if (shapes && nodes.can_open_expressions)
        tile(shape_expressions_tile, "Expressions", hovered(shape_expressions_hit));
      if (materials || (view.page == Page::Layers && nodes.paint))
        tile(material_layers_tile, materials ? "Paint layers" : "Materials", hovered(material_layers), nodes.busy);
      if (view.page == Page::Layers && view.procedural.available)
        tile(layer_procedural_tile, "Detail", hovered(procedural_entry_hit));
      if (materials && nodes.can_edit_faces)
        tile(material_faces_tile, "Edit faces", hovered(material_faces), nodes.busy);
      const bool material_bake = materials && nodes.editable && view.bake.available;
      if (material_bake) tile(material_bake_tile, "Bake surface", hovered(bake_entry_hit));
      if (joints) {
        if (nodes.editable && view.fit.available)
          tile(joint_fit_tile, "Fit rest", hovered(fit_entry_hit));
        if (nodes.editable && view.skin.available)
          tile(joint_skin_tile, "Bind / transfer", hovered(skin_entry_hit));
        if (nodes.joints.parent >= 0)
          tile(joint_parent_tile, "Parent", hovered(joint_parent), nodes.busy);
        if (nodes.joints.has_children && nodes.joints.scope != nodes.active)
          tile(joint_children_tile, "Children", hovered(joint_children), nodes.busy);
      }
      for (size_t i = 0; i < nodes.count; ++i) {
        const auto &node = nodes.nodes[i];
        const auto box = object_node_tile(i);
        const auto id = object_node_first + int(i);
        const bool current = node.id == nodes.active;
        tile(box, "", current || hovered(id) || (nodes.press && nodes.press->hit == id));
        const int center = int((box.x + box.width / 2) * width_), room = int(box.width * width_) - 10 * unit_;
        text(center, int((box.y + .045f)*height_), node.name, fg, room);
        const auto value = current && nodes.weight_drag ? nodes.weight_drag->value : node.value;
        auto detail = materials ? node.detail : joints ? (node.parent < 0 ? "Root" : "Parent " + node.parent_name)
                             : (shapes ? "Weight " : "") + std::to_string(int(std::lround(100 * value))) + "%";
        if (!node.visible) detail += " / Hidden";
        if (node.locked) detail += " / Locked";
        text(center, int((box.y + .084f)*height_), detail, fg, room);
      }
      if (nodes.busy) text(320*unit_, 511*unit_, s.message, fg);
      else if (nodes.can_activate) {
        tile(object_node_activate_tile, "Make active", hovered(object_node_activate));
        if (!nodes.inspected_name.empty()) text(320*unit_, 560*unit_, "Inspecting " + nodes.inspected_name, fg, 570*unit_);
      } else if (!nodes.editable) {
        const auto label = nodes.inspected_name.empty() ? "Read only" : "Read only · " + nodes.inspected_name;
        text(320*unit_, 511*unit_, label, fg, 570*unit_);
      }
      else for (size_t i = 0; i < nodes.control_count; ++i) {
        const auto &control = nodes.controls[i];
        const auto box = object_node_control_tile(view.page, i);
        if (shapes && i == 0) {
          const auto weight = nodes.weight_drag ? nodes.weight_drag->value : nodes.shape_weight;
          const auto caption = "Weight " + std::to_string(int(std::lround(100 * weight))) + "%";
          scalar_slider(box, shape_weight_inset, (weight + 1) / 2, caption, control.enabled,
                        hovered(first_slot) || nodes.weight_drag.has_value(), true);
        } else tile(box, control.label, control.active || hovered(first_slot + int(i)), !control.enabled);
      }
      if (nodes.pages > 1) {
        tile(projection_page_tile(false), "Previous", hovered(object_node_previous), !nodes.page || nodes.busy);
        tile(projection_page_tile(true), "Next", hovered(object_node_next), nodes.page + 1 == nodes.pages || nodes.busy);
        if (!joints || !nodes.joints.scope)
          text(320*unit_, (material_bake ? 100 : 599)*unit_,
               std::to_string(nodes.page + 1) + " / " + std::to_string(nodes.pages), fg);
      }
      if (joints && nodes.joints.scope) tile(joint_all_tile, "All joints", hovered(joint_all), nodes.busy);
      if (!nodes.edit_error.empty() || !s.error.empty())
        text(320*unit_, 451*unit_, nodes.edit_error.empty() ? s.error : nodes.edit_error, fg, 580*unit_);
      return;
    }
    }
    text(320*unit_, 609*unit_, "Grip + stick click opens trays", fg);
    return;
  }
  if (s.menu && s.menu_page == vrm_meta_keyboard_page && s.vrm_metadata) {
    const auto &meta = *s.vrm_metadata;
    const auto title = meta.entering_path ? "PNG or JPEG path" : meta.selected_field().label;
    keyboard(meta.text, title, meta.error, !meta.entering_path && meta.selected_field().rows > 1,
             [&](int key) { return key == s.menu_index; });
    return;
  }
  if(!s.menu&&s.hierarchy_open){
    button(.02f,.02f,.30f,.08f,s.selection_mode?"Selection ON":"Selection OFF",s.selection_mode,!s.can_select_objects);
    button(.34f,.02f,.48f,.08f,s.selection_focus?"Unselected: ghosts":"All objects solid",s.selection_focus,!s.can_select_objects);
    button(.85f,.02f,.13f,.08f,"Close");
    button(.02f,.12f,.47f,.08f,"Select visible");button(.51f,.12f,.47f,.08f,"Deselect all");
    text(320*unit_,145*unit_,"Scene hierarchy / "+std::to_string(s.selected_objects.size())+" selected",fg);
    for(size_t slot=0;slot<object_outliner::page_rows;++slot){
      size_t index=s.hierarchy_offset+slot;if(index>=s.hierarchy.size())break;
      const auto &row=s.hierarchy[index];float top=object_outliner::first+slot*object_outliner::row_height;
      bool hover=s.hierarchy_hover[0]==int(index)||s.hierarchy_hover[1]==int(index);
      Color fill=row.selected?accent:row.partial?Color{75,94,116,uint8_t(s.opacity)}:bg;
      if(hover&&!row.selected)fill=s.light?Color{185,198,215,uint8_t(s.opacity)}:Color{66,79,96,uint8_t(s.opacity)};
      rect(12*unit_,int(top*height_),616*unit_,int(object_outliner::row_height*height_)-2*unit_,fill);
      int baseline=int((top+object_outliner::row_height*.5f)*height_)+pixels_/3;
      if(row.group)text(42*unit_,baseline,row.expanded?"v":">",fg,32*unit_);
      const int left=(row.group?65:42)*unit_+std::min(row.depth,12u)*18*unit_;
      int room=std::max(20*unit_,520*unit_-left);
      std::string name=(row.active&&row.selected?"* ":row.group?"[+] ":" ")+row.name;
      text(left+room/2,baseline,name,fg,room);
      if(!row.group){
        if(row.locked)text(541*unit_,baseline,"L",fg,20*unit_);
        text(600*unit_,baseline,row.visible?"[o]":"[-]",fg,48*unit_);
      }
    }
    button(.02f,.84f,.47f,.08f,"Previous");button(.51f,.84f,.47f,.08f,"Next");
    text(320*unit_,615*unit_,"Trigger selects / grip + trigger toggles",fg);
    return;
  }
  if(s.menu_page==0&&s.controls.parameter==VrParameter::None){
    tile(spatial_workspace::root_selection,s.selection_mode?"Selection ON":"Selection OFF",s.selection_mode,!s.can_select_objects);
    tile(spatial_workspace::root_view,"View");
    tile(spatial_workspace::root_tab,"Trays");
    tile(spatial_workspace::root_hierarchy,"Hierarchy",s.hierarchy_open);
  }
  if (s.controls.parameter == VrParameter::UvEdit && s.uv) {
    auto &v = *s.uv;
    auto &m = *v.mesh;
    text(320 * unit_, 50 * unit_,
         v.solving ? "Processing UV charts..."
         : v.valid ? (v.tool == 1   ? "UV scale: slide / vertical fine wheel"
                    : v.tool == 2 ? "UV turn: slide / vertical fine wheel"
                    : v.vertices  ? "UV vertices: drag / stick to move"
                                  : "UV islands: drag / stick to move")
                 : v.error,
         v.valid || v.validating || v.committing ? fg : Color{255, 150, 100, 255});
    auto button = [&](int column, int y, const char *name,
                      bool selected = false, bool disabled = false) {
      disabled = disabled || v.committing || v.solving || !v.topology;
      rect((40 + 94 * column) * unit_, y * unit_, 88 * unit_,
           (y == 68 ? 34 : 42) * unit_,
           selected ? accent
                    : (s.light ? Color{200, 209, 220, uint8_t(s.opacity)}
                               : Color{55, 65, 80, uint8_t(s.opacity)}));
      text((84 + 94 * column) * unit_, (y + (y == 68 ? 25 : 29)) * unit_, name,
           disabled ? Color{uint8_t((int(fg[0]) + bg[0]) / 2),
                            uint8_t((int(fg[1]) + bg[1]) / 2),
                            uint8_t((int(fg[2]) + bg[2]) / 2), 255}
                    : fg);
    };
    const char *top[] = {"Move", "Scale", "Turn", "Turn 90", "Undo", "Redo"};
    const char *bottom[] = {v.vertices ? "Vertices" : "Islands",
                            "Pin",
                            "Relax",
                            "Pack",
                            "Seam",
                            "Next"};
    for (int i = 0; i < 6; ++i) {
      button(i, 68, top[i], i == v.tool,
             (i == 4 && !v.can_undo) || (i == 5 && !v.can_redo));
      button(i, 538, bottom[i], i == 0 && v.vertices);
    }
    for (int i = 0; i < 2; ++i) {
      int y = 145 + i * 52;
      rect(8 * unit_, y * unit_, 94 * unit_, 42 * unit_,
           s.light ? Color{200, 209, 220, uint8_t(s.opacity)} : Color{55, 65, 80, uint8_t(s.opacity)});
      text(55 * unit_, (y + 29) * unit_, i ? "Stitch" : "Unwrap",
           v.solving || v.committing || !v.topology ? Color{140, 140, 140, 255} : fg);
    }
    rect(8*unit_,249*unit_,94*unit_,42*unit_,v.retain_normal_sampling?accent:(s.light?Color{200,209,220,uint8_t(s.opacity)}:Color{55,65,80,uint8_t(s.opacity)}));
    text(55*unit_,278*unit_,v.paint_sampling_available&&v.normal_sampling_available?"Keep both":"Keep detail",v.retain_paint_sampling||!v.normal_sampling_available||v.normal_sampling_required||v.solving||v.committing||v.validating||!v.topology?Color{140,140,140,255}:fg);
    rect(8*unit_,301*unit_,94*unit_,42*unit_,v.retain_paint_sampling?accent:(s.light?Color{200,209,220,uint8_t(s.opacity)}:Color{55,65,80,uint8_t(s.opacity)}));
    text(55*unit_,330*unit_,"Keep paint",!v.paint_sampling_available||v.paint_sampling_required||v.solving||v.committing||v.validating||!v.topology?Color{140,140,140,255}:fg);
    rect(8*unit_,353*unit_,94*unit_,42*unit_,s.light?Color{200,209,220,uint8_t(s.opacity)}:Color{55,65,80,uint8_t(s.opacity)});
    text(55*unit_,382*unit_,"Restore",!v.can_restore_paint_source||v.solving||v.committing||v.validating||!v.topology?Color{140,140,140,255}:fg);
    rect(110 * unit_, 110 * unit_, 420 * unit_, 420 * unit_,
         s.light ? Color{208, 208, 208, uint8_t(s.opacity)}
                 : Color{48, 48, 48, uint8_t(s.opacity)});
    auto line = [&](std::array<float, 2> a, std::array<float, 2> b,
                    Color color) {
      for (int k = 0; k < 2; ++k) {
        a[k] = std::clamp(a[k], 0.f, 1.f);
        b[k] = std::clamp(b[k], 0.f, 1.f);
      }
      int x0 = int((110 + 420 * a[0]) * unit_),
          y0 = int((110 + 420 * a[1]) * unit_),
          x1 = int((110 + 420 * b[0]) * unit_),
          y1 = int((110 + 420 * b[1]) * unit_);
      int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0),
          sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
      for (;;) {
        rect(x0, y0, unit_, unit_, color);
        if (x0 == x1 && y0 == y1)
          break;
        int e = 2 * err;
        if (e >= dy) {
          err += dy;
          x0 += sx;
        }
        if (e <= dx) {
          err += dx;
          y0 += sy;
        }
      }
    };
    Color grid = s.light ? Color{170, 170, 170, uint8_t(s.opacity)}
                         : Color{70, 70, 70, uint8_t(s.opacity)};
    for (int i = 0; i <= 8; ++i) {
      float p = i / 8.f;
      line({p, 0}, {p, 1}, grid);
      line({0, p}, {1, p}, grid);
    }
    if (v.topology) for (auto &e : v.topology->edges) {
      bool selected = false;
      for (auto c : e.corners)
        selected |=
            v.topology->face_island[c / 3] == v.topology->face_island[v.face];
      Color color = selected
                        ? Color{uint8_t(s.accent >> 16), uint8_t(s.accent >> 8),
                                uint8_t(s.accent), 255}
                        : fg;
      if (std::any_of(e.corners.begin(), e.corners.end(),
                      [&](auto c) { return m.uv_seams[c]; }))
        color = {255, 170, 80, 255};
      for (auto c : e.corners)
        line(m.uv[m.indices[c]], m.uv[m.indices[c / 3 * 3 + (c + 1) % 3]],
             color);
    }
    if (v.edge < m.indices.size()) {
      auto a = v.edge, b = a / 3 * 3 + (a + 1) % 3;
      line(m.uv[m.indices[a]], m.uv[m.indices[b]], accent);
    }
    if (v.vertices)
      for (uint32_t i = 0; i < m.uv.size(); ++i) {
        auto p = m.uv[i];
        if (p[0] < 0 || p[0] > 1 || p[1] < 0 || p[1] > 1)
          continue;
        int size = i == v.vertex ? 9 : 5;
        Color color = m.uv_pins[i] ? Color{255, 170, 80, 255} : fg;
        rect(int((110 + 420 * p[0] - size / 2.f) * unit_),
             int((110 + 420 * p[1] - size / 2.f) * unit_), size * unit_,
             size * unit_, color);
      }
    rect(60 * unit_, 588 * unit_, 220 * unit_, 42 * unit_, grid);
    rect(360 * unit_, 588 * unit_, 220 * unit_, 42 * unit_,
         !v.committing && !v.solving && (v.valid || v.validating) ? accent : grid);
    control_button_outline();
    text(170 * unit_, 616 * unit_, "Cancel", fg);
    text(470 * unit_, 616 * unit_,
         v.committing ? "Applying..." : v.solving ? "Working..." : v.validating ? "Check & Apply" : "Apply", fg);
    return;
  }
  if (s.controls.parameter != VrParameter::None) {
    auto &c = s.controls;
    text(320 * unit_, 80 * unit_, c.title, fg);
    if(c.parameter==VrParameter::EmissionSource){
      if(c.title=="Retained original emission"){
        char values[128];std::snprintf(values,sizeof(values),"Original RGB factor: %.6g  %.6g  %.6g",double(c.value[0]),double(c.value[1]),double(c.value[2]));text(320*unit_,240*unit_,values,fg);
        std::snprintf(values,sizeof(values),"Original emissive strength: %.6g",double(c.value[3]));text(320*unit_,300*unit_,values,fg);
        text(320*unit_,370*unit_,"Factor x strength defines native source radiance",fg);
      }else text(320*unit_,280*unit_,"This current material has no associated raw source",fg);
      text(320*unit_,430*unit_,"Read only: original values are never rewritten here",fg);
    }
    auto normalized = [&](float v) {
      return std::clamp(
          detail::emission_control_scale(c)?detail::emission_control_fraction(v,c.maximum):c.logarithmic
              ? (c.parameter==VrParameter::BakeDistances ? float(bake_distance_to_unit(v)) : std::log(v / c.minimum) / std::log(c.maximum / c.minimum))
              : (v - c.minimum) / std::max(1e-8f, c.maximum - c.minimum),
          0.f, 1.f);
    };
    for (int row = 0; row < c.components; ++row) {
      int y = c.components == 1   ? 300
              : c.components == 4 ? 210 + row * 70
                                  : 240 + row * 80;
      float value = c.value[row], t = normalized(value);
      Color track = s.light ? Color{180, 190, 205, uint8_t(s.opacity)}
                            : Color{60, 70, 85, uint8_t(s.opacity)};
      rect(100 * unit_, (y - 8) * unit_, 420 * unit_, 16 * unit_, track);
      rect(100 * unit_, (y - 8) * unit_, int(420 * t) * unit_, 16 * unit_,
           accent);
      rect(int(100 + 420 * t - 12) * unit_, (y - 28) * unit_, 24 * unit_,
           56 * unit_, row == c.selected ? accent : fg);
      std::string label;
      const bool volume_cell=row==2&&s.skin_options.mode==SkinAuthoringMode::VolumeGeodesic;
      if(c.parameter==VrParameter::SkinDistances)label=std::string(row==0?"Seed ":row==1?"Seed margin ":volume_cell?"Cell ":"Transfer ");
      else if(c.parameter==VrParameter::BakeDistances)label=std::string(row==0?"Front ":row==1?"Back ":row==2?"AO radius ":"MToon time ");
      else if(c.parameter==VrParameter::BakeQuality)label=row==0?"AO samples ":"Padding ";
      else if(c.parameter==VrParameter::CutDirection)label=row==0?"Yaw ":"Pitch ";
      else if (c.components > 1)
        label = std::string(1, (c.parameter == VrParameter::RigRotation ? "XYZ" : "RGBA")[row]) + " ";
      if(c.parameter==VrParameter::InkEmissionUnits)label=value<.5f?"Relative: normalize RGB above 1":"Physical: absolute linear radiance";
      else if(c.parameter==VrParameter::InkEmission||c.parameter==VrParameter::MaterialEmission){char text[80];std::snprintf(text,sizeof(text),"%c %.7g%s","RGB"[row],double(value),c.maximum>1?" linear":" relative");label=text;}
      else if(c.parameter==VrParameter::ProceduralPattern)label=value<.5f?"Raised panels":value<1.5f?"Recessed cuts":"Mixed detail";
      else if(c.parameter==VrParameter::ProceduralFace){const char *faces[]={"+X","-X","+Y","-Y","+Z","-Z"};label=std::string("Local face ")+faces[std::clamp(int(std::lround(value)),0,5)];}
      else if(c.parameter==VrParameter::ProceduralGrid)label=std::string(row==0?"Rows ":"Columns ")+std::to_string(int(std::lround(value)));
      else if(c.parameter==VrParameter::ProceduralCoverage)label=std::string(row==0?"Density ":row==1?"Gap ":"Rounding ")+std::to_string(int(std::lround(value*(row==1?90:100))))+"%";
      else if(c.parameter==VrParameter::ProceduralSeed)label="Seed "+std::to_string(int(std::lround(value)));
      else if(c.parameter==VrParameter::ProceduralDepth){char text[64];snprintf(text,sizeof(text),"Depth %.4g world mm",double(value));label=text;}
      else if(c.parameter==VrParameter::SculptMaskMode) label=value<.5f?"Add protection":value<1.5f?"Remove protection":"Smooth protection";
      else if(c.parameter==VrParameter::ShapeMirror){
        if(row==0){const char *methods[]={"Vertex positions","Exact authored reflection","Refined surface","Relative artist-frame conversion"};label=methods[detail::mirror_method_index(value)];}
        else {char shown[96];snprintf(shown,sizeof(shown),row==1?"Plane X: %.7g local m":"Match tolerance: %.5g local m",row==1?detail::mirror_plane_metres(value):double(detail::mirror_tolerance_metres(value)));label=shown;}
      }
      else if(c.parameter==VrParameter::TextureResolution)label=std::to_string(64u<<std::clamp(int(std::lround(value)),0,5))+" x "+std::to_string(64u<<std::clamp(int(std::lround(value)),0,5))+" pixels";
      else if(c.parameter==VrParameter::ShapeRestore)label=value>=.5f?"Restore complete original state":"Cancel (default)";
      else if(c.parameter==VrParameter::PolygonConversion)label=value>=1.5f?"Restore retained original source":value>=.5f?(s.polygon_requires_conversion?"Convert visible shape / retain source":"Edit current native polygons"):"Cancel (default)";
      else if(c.parameter==VrParameter::PolygonDistance){char size[64];snprintf(size,sizeof(size),"Distance %.6g world mm",double(value));label=size;}
      else if(c.parameter==VrParameter::PolygonCuts)label="Cuts "+std::to_string(int(std::lround(value)));
      else if(c.parameter==VrParameter::ImportUnitScale){char unit[80];snprintf(unit,sizeof(unit),"%.7g metres per input unit",double(value));label=unit;}
      else if(c.parameter==VrParameter::SculptResolution) {
        char spacing[80];snprintf(spacing,sizeof(spacing),"Spacing %.6g world mm",double(value));label=spacing;
      }
      else if(c.parameter==VrParameter::SculptPlanes) {
        if(row==3) label=std::string("Protection view ")+(value>=.5f?"On":"Off");
        else {char size[64];snprintf(size,sizeof(size),"%c %.2f mm", "XYZ"[row],double(sculpt_plane_metres(value))*1000);label=size;}
      }
      else if(c.parameter==VrParameter::SkinSource){
        auto index=size_t(std::clamp(std::lround(value),0l,long(s.skin_sources.empty()?0:s.skin_sources.size()-1)));
        auto id=s.skin_sources.empty()?0:s.skin_sources[index];
        auto found=std::find_if(s.objects.begin(),s.objects.end(),[&](const auto &o){return o.id==id;});
        label=found==s.objects.end()?"No reference":"#"+std::to_string(found->id)+" "+found->name+(found->visible?"":" [hidden]");
      }
      else if(c.parameter==VrParameter::SkinMode)label=detail::skin_method_label(detail::skin_method_mode(int(std::lround(value))));
      else if(c.parameter==VrParameter::SkinDistances){char size[48];snprintf(size,sizeof(size),"%.2f mm",double(volume_cell?detail::volume_skin_cell_metres(value):skin_distance_metres(value))*1000);label+=size;}
      else if(c.parameter==VrParameter::SkinFalloff){char size[48];snprintf(size,sizeof(size),"Falloff %.2f",double(value));label=size;}
      else if(c.parameter==VrParameter::SkinInfluences)label="Max influences "+std::to_string(int(std::lround(value)));
      else if(c.parameter==VrParameter::BakeSource){
        const auto count=row==0?detail::bake_source_choice_count(s):s.bake_cages.size();
        const auto last=long(count?count-1:0);
        const auto index=size_t(std::clamp(std::lround(value*float(last)),0l,last));
        if(row==0)label="Source: "+detail::bake_source_choice_label(s,index);
        else {
          const auto id=count?s.bake_cages[index]:0;
          const auto found=std::ranges::find(s.objects,id,&ObjectInfo::id);
          label=std::string("Cage: ")+(!id?"Normal offset":found==s.objects.end()?"Unavailable mesh":found->name+(found->visible?"":" [hidden]"));
        }
      }
      else if(c.parameter==VrParameter::BakeColors){if(row==0||row==2)label=std::string(row==0?"Prepare source colors: ":"Author portable normals: ")+(value>=.5f?"Yes":"No");else{char text[96];if(row==1)snprintf(text,sizeof(text),"Maximum color error %.3f",double(value));else snprintf(text,sizeof(text),"Rest normal error %.2f deg",double(value)*.25*57.29577951308232);label=text;}}
      else if(c.parameter==VrParameter::BakeProjection){
        if(row==2)label=value>=.5f?"Matching source triangles":"Ray projection";
        else label=std::string(row==0?"Partial projection: ":"Backfaces: ")+(value>=.5f?"Allow":"Refuse");
      }
      else if(c.parameter==VrParameter::BakeQuality){
        if(row==2)label=value>=.5f?"Sampling: 4 per texel":"Sampling: 1 per texel";
        else if(row==3){
          const auto count=s.bake_mask_layers.empty()?0:s.bake_mask_layers.size()-1;
          const auto index=size_t(std::clamp(std::lround(value*float(count)),0l,long(count)));
          label=index==0?"Mask: whole field":index<=s.paint_layers.size()?
              "Mask: "+s.paint_layers[index-1]:"Mask layer unavailable";
        }
        else label+=std::to_string(int(std::lround(value*(row==0?256:64))))+(row==1?" px":"");
      }
      else if(c.parameter==VrParameter::BakeDistances){
        char size[48];
        if(row==3)snprintf(size,sizeof(size),"%.3f s",double(value)/bake_distance_max_mm*bake_mtoon_max_seconds);
        else snprintf(size,sizeof(size),value>0&&value<.01f?"%.3g mm":"%.2f mm",double(value));
        label+=size;
      }
      else if(c.parameter==VrParameter::CutOffset){char size[48];snprintf(size,sizeof(size),"%.2f mm",double(value));label+=size;}
      else if (c.parameter == VrParameter::RigRotation || c.parameter==VrParameter::CutDirection)
        label += std::to_string(int(std::lround(value))) + " deg";
      else if (c.parameter == VrParameter::BrushRadius)
        label += std::to_string(int(std::lround(value * 1000))) + " mm";
      else if (c.parameter == VrParameter::VoxelSize || c.parameter == VrParameter::TriangleEdge || c.parameter == VrParameter::RetopoDistance) {
        char size[48];
        snprintf(size, sizeof(size), "%.2f mm", double(value));
        label += size;
      }
      else if (c.parameter == VrParameter::LayerOrder)
        label += "Layer " + std::to_string(int(std::lround(value)) + 1);
      else
        label += std::to_string(int(std::lround(value * 100))) + "%";
      text(320 * unit_, (c.components == 1 ? 220 : y - 38) * unit_, label, fg);
    }
    if (c.components == 1) {
      rect(558 * unit_, 232 * unit_, 40 * unit_, 136 * unit_,
           s.light ? Color{200, 209, 220, uint8_t(s.opacity)}
                   : Color{55, 65, 80, uint8_t(s.opacity)});
      int offset = int(normalized(c.value[0]) * 1000) % 16;
      for (int y = 240 + offset; y < 360; y += 16)
        rect(563 * unit_, y * unit_, 30 * unit_, 3 * unit_, fg);
      rect(556 * unit_, 296 * unit_, 44 * unit_, 8 * unit_, accent);
    } else if (c.parameter!=VrParameter::EmissionSource && c.parameter != VrParameter::RigRotation && c.parameter!=VrParameter::BakeSource && c.parameter!=VrParameter::CutDirection && c.parameter!=VrParameter::CutOffset && c.parameter!=VrParameter::BakeDistances && c.parameter!=VrParameter::BakeQuality && c.parameter!=VrParameter::BakeProjection && c.parameter!=VrParameter::BakeColors && !skin_parameter(c.parameter) && !sculpt_parameter(c.parameter) && !procedural_parameter(c.parameter) && c.parameter!=VrParameter::SculptResolution && c.parameter!=VrParameter::ImportUnitScale && c.parameter!=VrParameter::ShapeMirror) {
      const float peak=detail::emission_control_scale(c)?std::max({1.f,c.value[0],c.value[1],c.value[2]}):1.f;
      Color swatch{
          uint8_t(std::clamp(linear_to_srgb(c.value[0]/peak), 0.f, 1.f) * 255),
          uint8_t(std::clamp(linear_to_srgb(c.value[1]/peak), 0.f, 1.f) * 255),
          uint8_t(std::clamp(linear_to_srgb(c.value[2]/peak), 0.f, 1.f) * 255), 255};
      rect(280 * unit_, 470 * unit_, 80 * unit_, 40 * unit_, swatch);
    }
    text(320 * unit_, 530 * unit_,c.parameter==VrParameter::EmissionSource?"Done or Cancel returns without changes":detail::emission_control_scale(c)?"Radiance slider; swatch shows normalized color":"Aim + trigger: drag slider", fg);
    if(c.parameter==VrParameter::BakeSource){
      const auto disabled=s.light?Color{200,209,220,uint8_t(s.opacity)}:Color{55,65,80,uint8_t(s.opacity)};
      rect(160*unit_,410*unit_,320*unit_,44*unit_,s.bake_recipe?accent:disabled);
      text(320*unit_,440*unit_,s.bake_recipe?(c.bake_preset?"Recipe loaded":"Recall last bake"):"No saved bake yet",fg);
      rect(160*unit_,470*unit_,320*unit_,44*unit_,s.can_convert_bake?accent:disabled);
      text(320*unit_,500*unit_,s.can_convert_bake?"Portable normals":"Portable normals / unavailable",fg);
      if(s.can_convert_bake)text(320*unit_,380*unit_,"New shading model / source retained",fg);
    }
    text(320 * unit_, 560 * unit_,
         c.parameter==VrParameter::EmissionSource?"Source factor and strength stay exact":c.components == 1 ? "Stick: slide / Vertical: fine wheel"
                           : "Up/down: row / Left/right: value",
         fg);
    rect(60 * unit_, 588 * unit_, 220 * unit_, 42 * unit_,
         s.light ? Color{200, 209, 220, uint8_t(s.opacity)}
                 : Color{55, 65, 80, uint8_t(s.opacity)});
    rect(360 * unit_, 588 * unit_, 220 * unit_, 42 * unit_, accent);
    control_button_outline();
    text(170 * unit_, 616 * unit_, "Cancel", fg);
    text(470 * unit_, 616 * unit_,
         c.parameter == VrParameter::TextureResolution ? "Apply resize" : c.parameter == VrParameter::ShapeMirror ? "Mirror" :
         c.parameter == VrParameter::VoxelSize || c.parameter == VrParameter::TriangleEdge ? "Remesh" :
         c.parameter == VrParameter::EmissionSource ? "Done" : "Apply", fg);
    if (c.parameter == VrParameter::VoxelSize || c.parameter == VrParameter::TriangleEdge) {
      text(320 * unit_,470 * unit_,c.parameter==VrParameter::TriangleEdge?"New unpainted polygon surface":"New sculpt from the displayed shape",fg);
      text(320 * unit_, 505 * unit_, "Source retained and hidden", fg);
    }
    return;
  }
  auto current = std::find_if(s.objects.begin(), s.objects.end(),
                              [&](auto &o) { return o.id == s.active_object; });
  auto marked = [&](int sector) -> std::optional<bool> {
    if(s.menu_page==23&&s.importing&&sector==5)return s.importing->settings.choices.materials;
    if(s.menu_page==17&&s.cut){if(sector==0)return true;if(sector==5)return s.cut->settings.flipped;if(sector==6)return s.cut->settings.cap;}
    if (s.menu_page == 16 && s.retopology) {
      auto &r = *s.retopology;
      if (sector == 0) return true;
      if (sector == 1) return r.moving || r.extruding;
      if (sector == 6 && r.topology && !r.selected.empty())
        return std::all_of(r.selected.begin(), r.selected.end(), [&](auto id) { return r.topology->vertices().at(id).pinned; });
    }
    if(s.menu_page==20){if(sector==0)return s.object_grab_mode;if(sector==3)return s.isolate_held;if(sector==4&&current!=s.objects.end())return current->visible;}
    if(s.menu_page==15) {
      if(sector==0) return s.sculpt_settings.mask_edit;
      if(sector==6) return (s.sculpt_settings.symmetry_axes&1)!=0;
      if(sector==7) return (s.sculpt_settings.symmetry_axes&2)!=0;
      if(sector==9) return (s.sculpt_settings.symmetry_axes&4)!=0;
    }
    if (s.menu_page == 13) {
      if (sector == 0) return s.weights.enabled;
      if (sector == 6) return s.weights.symmetry;
      if (sector == 7) return !s.weights.locks.empty() && s.weights.locks.at(s.rig_joint);
      if (sector == 9) return s.weights.linked;
    }
    if(s.menu_page==0&&sector==11)return s.selection_mode;
    if(s.menu_page==vrm_additional_view_page){
      if(sector==0)return bool(s.vrm_gaze);
      if(sector==1)return s.toon;
    }
    if(s.menu_page==26){if(sector==0)return !s.pbr_view&&!s.toon;if(sector==1)return s.pbr_view;if(sector==5)return bool(s.spring_preview_instance);
      if(sector==4)return s.vrm_visibility==VrmVisibilityMode::HeadCamera;
      if(sector==10)return s.vrm_visibility==VrmVisibilityMode::FirstPerson;
      if(sector==11)return s.vrm_visibility==VrmVisibilityMode::ThirdPerson;
    }
    if (s.menu_page == vrm_spring_settings_page && sector == 6 && s.vrm_spring_settings)
      return s.vrm_spring_settings->fine;
    if (s.menu_page == vrm_spring_endpoint_page && sector == 6 && s.vrm_spring_structure)
      return s.vrm_spring_structure->endpoint_fine;
    if (s.vrm_view_settings && s.menu_page == s.vrm_view_settings->page)
      if (const auto command = spatial_action(s.menu_page, sector)) return s.vrm_view_settings->marked(*command);
    if (s.vrm_spring_structure) {
      if (s.menu_page == vrm_spring_structure_page && sector >= 2 && sector <= 4)
        return int(s.vrm_spring_structure->kind) == sector - 2;
      if (s.menu_page == vrm_spring_members_page && sector == 4 && s.vrm_spring_structure->option_count())
        return s.vrm_spring_structure->member_selected();
    }
    if (s.vrm_constraints) {
      if (s.menu_page == vrm_constraint_page && sector >= 4 && sector <= 6)
        if (const auto *entry = s.vrm_constraints->current()) return int(entry->kind) == sector - 4;
      if (s.menu_page == vrm_constraint_settings_page && sector == 6) return s.vrm_constraints->fine;
    }
    if (s.menu_page == 0 && sector < 4)
      return int(s.tool) == sector;
    if (s.menu_page == 1 && current != s.objects.end()) {
      if (sector == 5)
        return current->visible;
      if (sector == 6)
        return current->locked;
    }
    if (s.menu_page == 2 && current != s.objects.end()) {
      if (sector == 9)
        return current->material.toon;
      if (sector == 10)
        return !current->material.toon;
    }
    if(s.menu_page==31 && sector==2)return s.texture_face_select;
    if(s.menu_page==30 && sector==4)return s.paint.emission_units==PaintEmissionUnits::MaterialRelative;
    if(s.menu_page==30 && sector==5)return s.paint.emission_units==PaintEmissionUnits::Physical;
    if(s.menu_page==30 && sector==7)return s.paint.channel==PaintChannel::Emission;
    if (s.menu_page == 3) {
      if (sector == 1)
        return !s.mesh_active;
      if (sector >= 2 && sector <= 6)
        return s.mesh_active && int(s.paint.channel) == sector - 2;
      if (sector == 10)
        return s.paint.erase;
    }
    if(s.menu_page==19){
      if(sector==4)return s.polygon_controls.move_mode;
      if(sector==5)return s.polygon_controls.additive;
      if(sector>=1&&sector<=3)return s.polygon&&s.polygon->selection&&int(s.polygon->selection->mode)==sector-1;
    }
    if (s.menu_page == 7 && sector == 3)
      return s.sculpt_layer_visible;
    if (s.menu_page == 7 && sector == 4)
      return s.sculpt_layer_locked;
    if (s.menu_page == 4 && sector == 9)
      return s.layer_visible;
    return {};
  };
  const auto &labels = spatial_labels(s.menu_page);
  constexpr float pi = 3.14159265358979323846f;
  for (int i = 0; i < 12; ++i) {
    if ((s.menu_page == avatar_attachment_page || vrm_authoring_page(s.menu_page)) && !*labels[i]) continue;
    if (s.menu_page == vrm_spring_settings_page && i == 7 && s.vrm_spring_settings &&
        s.vrm_spring_settings->selection().legacy) continue;
    if (s.menu_page == vrm_spring_structure_page && i == 3 && s.vrm_spring_structure &&
        s.vrm_spring_structure->legacy()) continue;
    if (s.menu_page == vrm_spring_joints_page && i == 6 && s.vrm_spring_structure &&
        s.vrm_spring_structure->kind != detail::VrmSpringRecord::Chain) continue;
    if (s.menu_page == vrm_view_numbers_page && (i == 2 || i == 3) &&
        (!s.vrm_view_settings || !s.vrm_view_settings->supports_curve())) continue;
    float a = i * pi / 6;
    int x = int(320 + 220 * std::cos(a)) * unit_,
        y = int(320 - 220 * std::sin(a)) * unit_;
    rect(x - 55 * unit_, y - 20 * unit_, 110 * unit_, 40 * unit_,
         i == s.menu_index && s.menu_enabled[i] ? accent
         : s.light ? Color{200, 209, 220, uint8_t(s.opacity)}
                   : Color{55, 65, 80, uint8_t(s.opacity)});
    auto label_color = fg;
    if (!s.menu_enabled[i])
      for (int c = 0; c < 3; ++c)
        label_color[c] = uint8_t((int(fg[c]) + bg[c]) / 2);
    std::string label = s.menu_page==11 && i==0 && s.can_attach_avatar_accessory ? "Attach to bone" : s.menu_page==14&&i==7&&detail::skin_binds_selection(s.skin_options.mode)&&s.selected_objects.size()>1 ? "Bind selected" : s.menu_page==27?rig_fit_tool_label(s.rig_fit.get(),i):s.menu_page==25?projection_tool_label(s.projection.get(),i):s.menu_page==19&&i==0 ? (s.polygon?"Resume editing":s.polygon_has_source?"Edit / original":s.polygon_requires_conversion?"Convert / source":"Start editing") : s.menu_page == 15 && i == 0 && s.sculpt_settings.mask_edit ? "Resume mask" : labels[i];
    if (s.menu_page == vrm_meta_page && i == 9 && s.vrm_metadata && s.vrm_metadata->creator_vrm1)
      label = "Use legacy defaults";
    if (s.menu_page == vrm_spring_settings_page && i == 7 && s.vrm_spring_settings && s.vrm_spring_settings->selection().shape_editable())
      label = s.vrm_spring_settings->capsule() ? "Use sphere" : "Use capsule";
    if (s.menu_page == vrm_view_settings_page && s.vrm_view_settings && s.vrm_view_settings->legacy()) {
      if (i == 1) label = "Camera offset";
      if (i == 7) label = "Camera bone";
    }
    if (s.menu_page == vrm_spring_structure_page && s.vrm_spring_structure) {
      const auto kind = s.vrm_spring_structure->kind;
      const bool legacy = s.vrm_spring_structure->legacy();
      const bool chain = kind == detail::VrmSpringRecord::Chain;
      if (legacy && i == 2) label = "Bone groups";
      if (legacy && i == 4) label = "Collider groups";
      if (i == 5) label = chain ? (legacy ? "Add bone group" : "Add chain")
          : kind == detail::VrmSpringRecord::Collider ? "Add collider" : "Add group";
      if (i == 6) label = chain ? (legacy ? "Edit roots" : "Edit joints")
          : kind == detail::VrmSpringRecord::Collider ? "Set attachment" : legacy ? "Edit spheres" : "Group members";
      if (i == 7 && !chain) continue;
      if (i == 10 && !chain) {
        if (!legacy) continue;
        label = "Set attachment";
      }
    }
    if (s.menu_page == vrm_spring_joints_page && s.vrm_spring_structure &&
        s.vrm_spring_structure->legacy()) {
      const bool roots = s.vrm_spring_structure->kind == detail::VrmSpringRecord::Chain;
      if (i == 0) label = roots ? "Previous root" : "Previous sphere";
      if (i == 1) label = roots ? "Next root" : "Next sphere";
      if (i == 4) label = roots ? "Add root" : "Add sphere";
      if (i == 5) label = roots ? "Remove root" : "Remove sphere";
    }
    if (s.menu_page == vrm_spring_joints_page && i == 6 && s.vrm_spring_structure)
      label = s.vrm_spring_structure->legacy() ? "Endpoints" :
          s.vrm_spring_structure->has_endpoint() ? "Edit endpoint" : "Add endpoint";
    if (i == 4 && s.menu_page == vrm_spring_members_page && s.vrm_spring_structure && s.vrm_spring_structure->option_count())
      label = s.vrm_spring_structure->member_selected() ? "Unlink" : "Link";
    if (s.menu_page == 16 && s.retopology) {
      const auto &patch = *s.retopology;
      if (i == 0) label = "Resume patch";
      if (i == 1) label = patch.extruding ? "Extrude edge" : patch.moving ? "Move points" : "Place points";
      if (i == 3 && patch.selected.size() == 4) label = "Bridge edges";
      if (i == 3 && patch.selected_edge_id) label = "Subdivide edge";
    }
    int cell = 102 * unit_;
    auto fitted = text_font_->layout(label, cell);
    size_t split = std::string::npos;
    int balance = cell + 1;
    if (fitted.text != label)
      for (size_t at = label.find(' '); at != std::string::npos; at = label.find(' ', at + 1)) {
        auto left = text_font_->layout(label.substr(0, at), cell);
        auto right = text_font_->layout(label.substr(at + 1), cell);
        if (left.text == label.substr(0, at) && right.text == label.substr(at + 1) &&
            std::max(left.advance, right.advance) < balance) {
          split = at;
          balance = std::max(left.advance, right.advance);
        }
      }
    if (split == std::string::npos)
      text(x, y + pixels_ / 3, label, label_color, cell);
    else {
      int spacing = pixels_ + 2 * unit_;
      text(x, y + pixels_ / 3 - spacing / 2, label.substr(0, split), label_color, cell);
      text(x, y + pixels_ / 3 + spacing / 2, label.substr(split + 1), label_color, cell);
    }
    if (auto value = marked(i)) {
      int mx = x - 51 * unit_, my = y - 4 * unit_;
      rect(mx, my, 8 * unit_, unit_, label_color);
      rect(mx, my + 7 * unit_, 8 * unit_, unit_, label_color);
      rect(mx, my, unit_, 8 * unit_, label_color);
      rect(mx + 7 * unit_, my, unit_, 8 * unit_, label_color);
      if (*value)
        rect(mx + 2 * unit_, my + 2 * unit_, 4 * unit_, 4 * unit_, label_color);
    }
  }
  if (!vrm_authoring_page(s.menu_page) && s.menu_page != avatar_attachment_page && s.menu_page != 29 && s.menu_page != 28 && s.menu_page != 24 && s.menu_page != 11 && s.menu_page != 12 && s.menu_page != 13 && s.menu_page != 14 && s.menu_page != 15 && s.menu_page != 16 && s.menu_page != 17 && s.menu_page!=19 && s.menu_page!=22 && s.menu_page != 21 && s.menu_page != 23) {
    text(320 * unit_, 295 * unit_, "Stick to choose", fg);
    text(320 * unit_, 320 * unit_, "Press to confirm", fg);
  }
  if(s.menu_page==27&&s.rig_fit){
    const auto &view=*s.rig_fit;
    text(320*unit_,295*unit_,view.settings?rig_fit_parameter_text(view):rig_fit_selection_label(view),fg);
    text(320*unit_,320*unit_,view.rest_source?std::to_string(view.bone_heads.size())+" original bones":rig_fit_selection_point(view)?std::to_string(view.landmarks.points.size())+" landmarks placed":"Not placed",fg);
  }
  if (s.menu_page == avatar_attachment_page && s.avatar_attachment) {
    const auto &view = *s.avatar_attachment;
    const auto &rig = view.rigs->at(view.avatar);
    const auto &bones = rig.deformation->skeleton->bones;
    text(320 * unit_, 286 * unit_, rig.name, fg, 310 * unit_);
    text(320 * unit_, 315 * unit_, bones.at(view.bone).name, accent, 310 * unit_);
    const auto count = std::to_string(view.bone + 1) + " / " + std::to_string(bones.size());
    text(320 * unit_, 343 * unit_, view.rigs->size() == 1 ? count :
         "Avatar " + std::to_string(view.avatar + 1) + " / " + std::to_string(view.rigs->size()) + "    Bone " + count,
         fg, 310 * unit_);
  }
  const char *page = s.menu_page==vrm_spring_settings_page ? "VRM spring settings" : s.menu_page==avatar_attachment_page ? "Attach accessory to avatar bone" : s.menu_page==32 ? "Paint filters / controls" : s.menu_page==31 ? "Material texture sets" : s.menu_page==30 ? "Emission / HDR" : s.menu_page==29 ? "VRM1 expression preview" : s.menu_page==28 ? "Export / editable project" : s.menu_page==27 ? "Humanoid rig fitting" : s.menu_page==25 ? "Image projection" : s.menu_page==24 ? "Shapekey tools" : s.menu_page==22 ? "Polygon topology" : s.menu_page==19 ? "Polygon edit" : s.menu_page == 23 ? "Import options" : s.menu_page == 21 ? "Import model" : s.menu_page == 20 ? "Holding / isolation" : s.menu_page == 18 ? "Procedural sculpt" : s.menu_page == 17 ? "Plane cut" : s.menu_page == 16 ? "Retopology" : s.menu_page == 15 ? "Masks / symmetry" : s.menu_page == 14 ? "Bind / transfer skin"
                     : s.menu_page == 13 ? "Skin weights"
                     : s.menu_page == 12 ? "Mesh baking"
                     : s.menu_page == 11 ? "Rig and shapekeys"
                     : s.menu_page == 10 ? "Mesh tools"
                     : s.menu_page == 9 ? "Avatars"
                     : s.menu_page == 8 ? "Recovery"
                     : s.menu_page == 7   ? "Sculpt layers"
                     : s.menu_page == 6 ? "Brush controls"
                     : s.menu_page == 1 ? "Objects"
                     : s.menu_page == 2 ? "Material"
                     : s.menu_page == 3 ? "Painting"
                     : s.menu_page == 4 ? "Brush"
                                        : "Dome Sculpt";
  if (s.menu_page == vrm_additional_view_page) page = "View options";
  if (s.menu_page == vrm_meta_page)
    page = s.vrm_metadata && s.vrm_metadata->creator_vrm1 ? "Creator VRM 1.0 metadata" : "VRM metadata";
  if (vrm_view_page(s.menu_page)) page = "VRM view settings";
  if (s.menu_page == vrm_view_curve_page) page = "Gaze curve keys";
  if (s.menu_page >= vrm_spring_structure_page && s.menu_page <= vrm_spring_members_page)
    page = "VRM spring structure";
  if (s.menu_page >= vrm_constraint_page && s.menu_page <= vrm_constraint_settings_page)
    page = "VRM node constraints";
  text(320 * unit_, 345 * unit_, page, fg);
  if (s.menu_page == vrm_spring_settings_page && s.vrm_spring_settings) {
    const auto &view = *s.vrm_spring_settings;
    char value[40];
    std::snprintf(value, sizeof(value), "%.7g", view.value(view.field));
    text(320 * unit_, 264 * unit_, view.selection().label, fg, 340 * unit_);
    text(320 * unit_, 294 * unit_, std::string(view.fields()[view.field].label) + "  " + value, accent, 340 * unit_);
    text(320 * unit_, 320 * unit_, std::to_string(view.target + 1) + " / " + std::to_string(view.catalog->size()) +
        (view.changes.empty() ? "" : "  ·  Draft edited"), fg);
  }
  const auto draw_draft = [&](const std::array<std::string, 3> &lines) {
    text(320 * unit_, 264 * unit_, lines[0], fg, 340 * unit_);
    text(320 * unit_, 294 * unit_, lines[1], accent, 340 * unit_);
    text(320 * unit_, 320 * unit_, lines[2], fg, 340 * unit_);
  };
  if (s.vrm_spring_structure && s.menu_page == s.vrm_spring_structure->page)
    draw_draft(s.vrm_spring_structure->display());
  if (s.vrm_constraints && s.menu_page == s.vrm_constraints->page)
    draw_draft(s.vrm_constraints->display());
  if (s.vrm_view_settings && s.menu_page == s.vrm_view_settings->page)
    draw_draft(s.vrm_view_settings->display());
  if (s.vrm_metadata && s.menu_page == vrm_meta_page) {
    const auto &meta = *s.vrm_metadata;
    draw_draft({meta.selected_field().label, meta.value_label(), meta.error});
  }
  auto active = std::find_if(s.objects.begin(), s.objects.end(),
                             [&](auto &o) { return o.id == s.active_object; });
  if(s.menu_page==31){const auto set=std::find_if(s.texture_sets.begin(),s.texture_sets.end(),[&](const auto&v){return v.id==s.active_texture_set;});text(320*unit_,280*unit_,"Set "+std::to_string(s.active_texture_set)+": "+(set==s.texture_sets.end()?std::string{}:set->name),fg);text(320*unit_,312*unit_,std::to_string(s.texture_faces.size())+" faces / "+(set==s.texture_sets.end()?std::string{}:std::to_string(set->resolution)+" px / ")+(s.texture_face_select?"Picking faces":"Paint selected set"),fg);}
  if(s.menu_page==29&&s.expressions){
    const auto &v=*s.expressions;std::string status;
    if(!v.entries.empty()){const auto &entry=v.entries.at(v.selected);status=(entry.custom?"Custom: ":"Preset: ")+entry.name+" | "+std::to_string(int(std::lround(entry.weight*100)))+"%"+(entry.binary?" (binary)":"");}
    else status="Reading original expression definitions";
    text(320*unit_,280*unit_,status,fg,592*unit_);
    text(320*unit_,312*unit_,!v.error.empty()?"Refused: "+v.error:v.ready?"Preview only; Apply static pose or Cancel":"Updating preview",fg,592*unit_);
  }
  if(s.menu_page==28){
    text(320*unit_,252*unit_,"GLB: all objects; V1: selected avatar",fg);
    text(320*unit_,280*unit_,"Other viewers: approximate textures",fg);
    text(320*unit_,308*unit_,"Open in Dome Sculpt restores edits",fg);
    text(320*unit_,376*unit_,"Finite textures can miss fine patterns",fg);
  }
  if(s.menu_page==24){
    const auto *keys=s.deformation&&s.deformation->morphs?&*s.deformation->morphs:nullptr;
    text(320*unit_,280*unit_,keys&&!keys->targets.empty()?keys->targets.at(std::min(s.morph_target,keys->targets.size()-1)).name:"Create a shape target",fg);
    text(320*unit_,312*unit_,s.asset_busy?"Authoring / Cancel work":s.shape_sculpt?"Sculpt target; pose and other keys retained":std::to_string(keys?keys->targets.size():0)+" targets; original retained",fg);
  }
  if(s.menu_page==19||s.menu_page==22){
    auto p=s.polygon;
    text(320*unit_,280*unit_,!p?(s.polygon_requires_conversion?"Explicit conversion; original retained":"Start native N-gon editing"):p->committing?"Applying topology + captured pose...":p->busy?"Updating components...":std::to_string(p->selection?p->selection->ids.size():0)+" selected / "+std::to_string(p->topology?p->topology->faces().size():0)+" faces",fg);
    text(320*unit_,312*unit_,!p?"Cancel is the conversion default":s.polygon_controls.move_mode?"Aim + trigger moves selected components":"Aim + trigger selects visible components",fg);
  }
  if(s.menu_page==18) {
    const auto &o=s.procedural_options;
    const char *patterns[]={"Raised panels","Recessed cuts","Mixed detail"};
    text(320*unit_,285*unit_,std::string(patterns[unsigned(o.pattern)])+" / seed "+std::to_string(o.seed),fg);
    text(320*unit_,318*unit_,s.asset_busy?"Generating / Cancel work":"Apply creates a new sculpt layer",fg);
  }
  if(s.menu_page==25){
    const auto v=s.projection;
    text(320*unit_,300*unit_,v&&v->image?v->image->name:"Load a PNG image",fg,220*unit_);
    if(v){
      std::string detail=v->loading?"Loading image...":v->browsing?"Reading folder...":!v->error.empty()?v->error:v->placing?"Release, then hold trigger to place":v->panel==ProjectionPanel::Browser?(v->entries.empty()?"No PNG images":v->entries.at(v->selected).name):projection_parameter_text(v->settings,v->parameter);
      text(320*unit_,335*unit_,detail,fg,225*unit_);
    }
  }
  if(s.menu_page==21||s.menu_page==23){
    auto v=s.importing;
    if(s.menu_page==23&&v){
      const auto &o=v->settings.choices;char custom[80]{};if(o.units==ImportUnits::Custom)snprintf(custom,sizeof(custom)," %.7g",o.custom_metres_per_unit);
      text(320*unit_,270*unit_,std::string(import_format_label(o.format))+(o.materials?" / Materials on":" / Materials off"),fg);
      text(320*unit_,295*unit_,std::string(import_units_label(o.units))+custom+" / "+import_axes_label(o.axes),fg);
      text(320*unit_,320*unit_,std::string(import_normals_label(o.normals))+" / Paint "+std::to_string(v->settings.paint_resolution)+(v->settings.prepare_texture_atlas?" / Atlas on":" / Atlas off"),fg);
    }else{
      text(320*unit_,270*unit_,!v?"Browse for GLB, glTF, OBJ or FBX":v->busy?"Reading folder...":v->entries.empty()?(v->error.empty()?"No models or folders":v->error):
        std::to_string(v->selected+1)+"/"+std::to_string(v->entries.size())+(v->entries[v->selected].directory?" Folder: ":" Model: ")+v->entries[v->selected].name,fg);
      if(v){text(320*unit_,295*unit_,(!v->error.empty()&&!v->entries.empty()?v->error+" / ":std::string{})+v->directory.string(),fg);
        text(320*unit_,320*unit_,std::string(import_units_label(v->settings.choices.units))+" / "+import_axes_label(v->settings.choices.axes)+" / "+std::to_string(v->settings.paint_resolution),fg);}
    }
  }
  if(s.menu_page==17){auto c=s.cut;
    text(320*unit_,278*unit_,!c?"Start an editable cutting plane":c->committing?"Applying cut...":c->busy?"Updating preview...":"Apply retains the source",fg);
    text(320*unit_,310*unit_,!c?"Shell and cap are editable":c->settings.cap?"Closed cap":"Open trim",fg);
  }
  if(s.menu_page==15) {
    const char *modes[]={"Add protection","Remove protection","Smooth protection"};
    text(320*unit_,285*unit_,s.sculpt_settings.mask_edit?modes[int(s.sculpt_settings.mask_tool)]:"Geometry brush / mask protected",fg);
    std::string axes;
    for(int k=0;k<3;++k) if(s.sculpt_settings.symmetry_axes&(1u<<k)) axes+="XYZ"[k];
    text(320*unit_,318*unit_,axes.empty()?"No mirrored axes":"Mirror "+axes,fg);
  }
  if(s.menu_page==14) {
    auto source=std::find_if(s.objects.begin(),s.objects.end(),[&](const auto &o){return o.id==s.skin_options.reference;});
    text(320*unit_,285*unit_,source==s.objects.end()?"Choose reference rig":source->name,fg);
    size_t locks=s.skin_use_locks?size_t(std::count(s.weights.locks.begin(),s.weights.locks.end(),uint8_t(1))):0;
    text(320*unit_,318*unit_,std::string(detail::skin_method_label(s.skin_options.mode))+(detail::skin_binds_selection(s.skin_options.mode)&&s.selected_objects.size()>1?" / "+std::to_string(s.selected_objects.size())+" selected":"")+" / "+std::to_string(locks)+" locked",fg);
  }
  if (s.menu_page == 16) {
    auto r = s.retopology;
    text(320 * unit_, 278 * unit_, !r ? "Start a source-constrained patch" : r->extruding ? "Touch selected edge, then drag" : r->moving ? "Move existing points" : "Place / select ordered corners", fg);
    text(320 * unit_, 310 * unit_, !r ? "Source retained on Apply" : r->committing ? "Applying patch..." : r->busy ? "Updating patch..."
         : std::to_string(r->selected.size()) + " selected / " + std::to_string(r->topology ? r->topology->faces().size() : 0) + " faces", fg);
  } else if(s.menu_page==12){
    const auto source=detail::bake_source_choice_index(s,detail::current_bake_donors(s));
    text(320*unit_,285*unit_,detail::bake_source_choice_label(s,source),fg);
    auto cage=std::find_if(s.objects.begin(),s.objects.end(),[&](const auto &o){return o.id==s.bake_settings.cage_object;});
    const auto cage_label=!s.bake_settings.cage_object?std::string("Normal-offset projection"):"Cage: "+(cage==s.objects.end()?std::string("Unavailable - reselect"):cage->name);
    text(320*unit_,318*unit_,s.asset_busy?"Working "+std::to_string(std::min(99,int(s.asset_progress*100)))+"% / Cancel work":cage_label,fg);
  } else if (s.menu_page == 13 && s.deformation && s.deformation->skeleton) {
    const char *modes[] = {"Add", "Subtract", "Replace", "Smooth"};
    text(320 * unit_, 290 * unit_, s.deformation->skeleton->bones.at(s.rig_joint).name, fg);
    text(320 * unit_, 320 * unit_, modes[int(s.weights.mode)], fg);
  }
  if (s.menu_page == 11 && s.deformation) {
    auto &d = *s.deformation;
    if (d.skeleton && !d.skeleton->bones.empty())
      text(320 * unit_, 292 * unit_, d.skeleton->bones.at(s.rig_joint).name, fg);
    if (d.morphs && !d.morphs->targets.empty())
      text(320 * unit_, 326 * unit_, d.morphs->targets.at(s.morph_target).name, fg);
  }
  if (s.menu_page == 8) {
    auto name = s.recovery_selected < s.recovery_candidates.size()
        ? s.recovery_candidates[s.recovery_selected] : "Refresh to find projects";
    text(320 * unit_, 580 * unit_, name, fg);
  } else if (s.menu_page == 7) {
    auto name = s.sculpt_layer_name;
    text(320 * unit_, 580 * unit_, name, fg);
  } else if (active != s.objects.end())
    text(320 * unit_, 580 * unit_, active->name, fg);
  if (!s.error.empty())
    text(320 * unit_, 610 * unit_, s.error, fg);
  else if (!s.recovery_error.empty())
    text(320 * unit_, 610 * unit_, s.recovery_error, fg);
  else if (!s.message.empty())
    text(320 * unit_, 610 * unit_, s.message, fg);
}
void SpatialPalette::draw(const EditorState &s, const Mat4 &vp) {
  if (!s.menu&&!s.hierarchy_open&&!s.workspace)
    return;
  std::string signature =
      s.font_file + std::to_string(s.font_pixels) +
      std::to_string(s.menu_index) + std::to_string(s.menu_page) +
      std::to_string(s.bake_source)+":"+detail::bake_source_choice_label(s,detail::bake_source_choice_index(s,detail::current_bake_donors(s)))+":"+
      std::to_string(s.bake_settings.cage_object)+":"+std::to_string(s.asset_busy)+":"+std::to_string(int(s.asset_progress*100))+":"+
      std::to_string(s.skin_options.reference)+":"+std::to_string(int(s.skin_options.mode))+":"+std::to_string(s.skin_use_locks)+":"+
      std::to_string(s.rig_joint) + ":" + std::to_string(s.morph_target) + ":" +
      std::to_string(s.active_object) + std::to_string(s.revision) + s.message + std::to_string(s.recovery_selected) +
      std::to_string(s.recovery_candidates.size()) + s.recovery_error +
      s.error + std::to_string(s.light) + std::to_string(s.accent) +
      std::to_string(s.opacity) + s.sculpt_layer_name +
      std::to_string(s.active_sculpt_layer) +
      std::to_string(s.sculpt_layer_visible) +
      std::to_string(s.sculpt_layer_locked) + std::to_string(s.layer_visible) +
      std::to_string(int(s.paint.channel)) + std::to_string(s.paint.erase);
  signature+=":emission-units:"+std::to_string(int(s.paint.emission_units));
  if (s.vrm_view_settings) {
    for (const auto &line : s.vrm_view_settings->display())
      signature += ":vrm-view:" + std::to_string(line.size()) + ":" + line;
    signature += s.vrm_view_settings->fine ? ":fine" : ":coarse";
  }
  if (s.vrm_metadata) {
    const auto &meta = *s.vrm_metadata;
    signature += ":vrm-meta:" + std::to_string(meta.creator_vrm1) + ":" + std::to_string(meta.field) + ":" + meta.error;
    if (meta.page == vrm_meta_keyboard_page)
      signature += ":" + std::to_string(meta.entering_path) + std::to_string(meta.text.entering_scalar) +
          std::to_string(meta.text.keyboard_layout) + ":" + meta.text.display() +
          ":" + std::to_string(meta.text.cursor) + ":" + std::to_string(meta.text.buffer.size());
    else signature += ":" + meta.value_label();
  }
  signature+=":control-domain:"+std::to_string(s.controls.minimum)+":"+std::to_string(s.controls.maximum)+":"+std::to_string(s.controls.components)+":"+std::to_string(s.controls.logarithmic);
  signature+=":selection:"+std::to_string(s.can_select_objects)+":"+std::to_string(s.selection_mode)+":"+std::to_string(s.selection_focus)+":"+std::to_string(s.menu)+":"+std::to_string(s.hierarchy_open)+":"+std::to_string(s.hierarchy_offset)+":"+std::to_string(s.hierarchy_hover[0])+":"+std::to_string(s.hierarchy_hover[1]);
  if (s.workspace) {
    const auto &view = *s.workspace;
    signature += ":workspace:" + std::to_string(int(view.page)) + ":" + std::to_string(view.hover[0]) + ":" +
        std::to_string(view.hover[1]) + ":" + std::to_string(view.undo) + ":" + std::to_string(view.redo) + ":" +
        std::to_string(int(view.previous_edit)) + ":" + std::to_string(int(view.next_edit)) + ":" +
        std::to_string(s.can_undo) + ":" + std::to_string(s.can_redo) + ":" + std::to_string(int(s.tool)) + ":" +
        std::to_string(s.radius) + ":" + std::to_string(s.selected_objects.size()) + ":" +
        std::to_string(int(view.draft.kind)) + ":" + std::to_string(view.projection.available) + ":" +
        std::to_string(view.texture_sets.available);
    if (spatial_workspace::workspace_document_controls(view)) {
      signature += ":node-document:" + std::to_string(s.dirty) + std::to_string(s.project_path.empty()) +
          ":" + std::to_string(view.document_press ? int(view.document_press->control) : -1);
      for (const bool enabled : view.document_enabled) signature += enabled ? '1' : '0';
    }
    if (const auto *entry = spatial_workspace::workspace_keyboard(view)) {
      signature += ":keyboard:" + std::to_string(entry->entering_scalar) + ":" +
          std::to_string(entry->keyboard_layout) + ":" + std::to_string(entry->cursor) + ":" +
          std::to_string(entry->buffer.size()) + ":" + entry->buffer + ":" + entry->scalar;
    }
    if (view.page == spatial_workspace::Page::Projection) {
      const auto &tray = view.projection;
      signature += ":projection-tray:" + std::to_string(tray.page) + ":" + std::to_string(tray.pages) + ":" +
          std::to_string(tray.entry_count) + ":" + std::to_string(bool(tray.press)) + ":" +
          std::to_string(tray.can_paint) + std::to_string(bool(tray.paint)) + std::to_string(bool(view.contact_paint_pointer)) +
          std::to_string(view.contact_paint_finishing) + ":" + tray.paint_label;
      for (size_t i = 0; i < tray.control_count; ++i)
        signature += ":" + std::to_string(tray.controls[i].enabled) + tray.controls[i].label;
    }
    if (view.page == spatial_workspace::Page::TextureSets) {
      const auto &tray = view.texture_sets;
      signature += ":texture-sets-tray:" + std::to_string(tray.page) + ":" + std::to_string(tray.pages) + ":" +
          std::to_string(tray.active) + ":" + std::to_string(tray.picking) + ":" + std::to_string(tray.can_select) + ":" +
          std::to_string(s.texture_faces.size()) + ":" + std::to_string(tray.press ? tray.press->hit : -1) + ":" +
          std::to_string(tray.return_to_materials) + std::to_string(tray.membership_busy) +
          std::to_string(s.can_cancel_asset) + std::to_string(s.can_save_after_asset);
      for (size_t i = 0; i < tray.control_count; ++i)
        signature += ":" + std::to_string(tray.controls[i].enabled) + tray.controls[i].label;
    }
    if (view.page == spatial_workspace::Page::Tools) {
      signature += ":tools:" + std::to_string(view.tool_context.size()) + ":" + view.tool_context;
      signature += ":sculpt-tray:" + std::to_string(view.sculpt_available) +
          std::to_string(view.sculpt_target.has_value()) + std::to_string(view.sculpt_stroke.has_value()) +
          std::to_string(view.sculpt_save_available) + std::to_string(view.tools_layers);
      if (view.tools_busy)
        signature += ":tools-work:" + std::to_string(s.asset_progress) + ":" +
            std::to_string(s.can_cancel_asset) + ":" + std::to_string(s.can_save_after_asset) + ":" + s.message;
      signature += ":paint-tray:" + std::to_string(view.paint_available) + std::to_string(view.paint_target.has_value()) +
          std::to_string(view.paint_save_available) + std::to_string(view.contact_paint_pointer.has_value()) +
          std::to_string(view.contact_paint_finishing) + std::to_string(view.tools_materials);
      const auto &weights = view.weight_paint;
      signature += ":weight-tray:" + std::to_string(weights.available) + std::to_string(weights.object.has_value()) +
          std::to_string(weights.pointer.has_value()) + std::to_string(weights.finishing) +
          std::to_string(weights.can_save) + std::to_string(weights.can_cancel);
      const auto &shape = view.shape_brush;
      signature += ":shape-brush:" + std::to_string(shape.available) + std::to_string(shape.object.has_value()) +
          std::to_string(shape.pointer.has_value()) + std::to_string(shape.finishing) + std::to_string(shape.can_save);
      for (size_t i = 0; i < view.tool_count; ++i) {
        const auto &control = view.tool_controls[i];
        signature += ":" + std::to_string(control.enabled) + std::to_string(control.active) + control.label;
      }
      for (size_t i = 0; i < view.brush_slider_count; ++i) {
        const auto &slider = view.brush_sliders[i];
        signature += ":brush:" + std::to_string(int(slider.control.parameter)) + ":" +
            std::to_string(slider.control.value[0]) + ":" + std::to_string(slider.enabled);
      }
      if (view.brush_slider_press)
        signature += ":brush-drag:" + std::to_string(view.brush_slider_press->index) + ":" +
            std::to_string(view.brush_slider_press->fraction);
    }
    if (view.page == spatial_workspace::Page::Functions) {
      signature += ":functions:" + std::to_string(view.draft_status.size()) + ":" + view.draft_status;
      signature += ":" + std::to_string(view.cut_available) + std::to_string(view.cut_committing) +
          std::to_string(view.cut_press ? view.cut_press->hit : -1) +
          std::to_string(s.can_cancel_asset) + std::to_string(s.can_save_after_asset);
      for (size_t i = 0; i < view.function_count; ++i) {
        const auto &control = view.function_controls[i];
        signature += ":" + std::to_string(control.enabled) + control.label;
      }
    }
    if (view.functions_work)
      signature += ":authoring:" + std::to_string(s.can_cancel_asset) + std::to_string(s.can_save_after_asset);
    if (view.page == spatial_workspace::Page::Functions || view.page == spatial_workspace::Page::Layers)
      signature += view.procedural.available ? ":detail-available" : ":detail-unavailable";
    if (view.page == spatial_workspace::Page::Procedural) {
      const auto &tray = view.procedural;
      const auto &options = tray.options;
      signature += ":detail:" + std::to_string(tray.object) + ":" + std::to_string(int(tray.back)) + ":" +
          std::to_string(int(options.pattern)) + ":" + std::to_string(options.axis) + std::to_string(options.reverse) + ":" +
          std::to_string(options.rows) + ":" + std::to_string(options.columns) + ":" + std::to_string(options.density) + ":" +
          std::to_string(tray.depth_mm) + ":" + std::to_string(options.seed) + ":" +
          std::to_string(tray.available) + std::to_string(tray.busy) + std::to_string(tray.can_apply) +
          std::to_string(tray.applying.has_value()) + std::to_string(s.can_cancel_asset) + std::to_string(s.can_save_after_asset);
    }
    if (view.page == spatial_workspace::Page::Selection) {
      const auto &tray = view.selection_tray;
      signature += ":selection-tray:" + std::to_string(tray.page) + ":" + std::to_string(tray.pages) + ":" +
          std::to_string(tray.multi) + std::to_string(tray.can_select_visible) + std::to_string(tray.can_clear) + ":" +
          std::to_string(tray.isolated) + ":" + std::to_string(tray.can_toggle_isolation) + ":" +
          std::to_string(tray.can_show_active) + ":" + std::to_string(tray.press ? tray.press->hit.value_or(-1) : -1);
      if (tray.revealed_node)
        signature += ":revealed:" + std::to_string(tray.revealed_node->key.id) + ":" +
            std::to_string(tray.revealed_node->key.group);
      for (size_t i = 0; i < tray.count; ++i) {
        const auto &row = tray.rows[i];
        signature += ":" + std::to_string(row.id) + ":" + std::to_string(row.depth) + ":" +
            std::to_string(row.name.size()) + ":" + row.name +
            ":" + std::to_string(row.group) + std::to_string(row.expanded) + std::to_string(row.selected) +
            std::to_string(row.partial) + std::to_string(row.active) + std::to_string(row.visible) + std::to_string(row.locked);
      }
    }
    if (view.page == spatial_workspace::Page::Functions || view.page == spatial_workspace::Page::Materials)
      signature += view.bake.available ? ":bake-available" : ":bake-unavailable";
    if (view.page == spatial_workspace::Page::Functions || view.page == spatial_workspace::Page::Joints)
      signature += view.skin.available ? ":skin-available" : ":skin-unavailable";
    if (view.page == spatial_workspace::Page::Functions || view.page == spatial_workspace::Page::Joints)
      signature += view.fit.available ? ":fit-available" : ":fit-unavailable";
    if (view.page == spatial_workspace::Page::Functions) {
      signature += view.files.available ? ":files-available" : ":files-unavailable";
      signature += view.creator.available ? ":creator-available" : ":creator-unavailable";
      signature += view.remesh.available ? ":remesh-available" : ":remesh-unavailable";
    }
    if (view.page == spatial_workspace::Page::Remesh) {
      const auto &tray = view.remesh;
      signature += ":remesh:" + tray.object + ":" + tray.error + ":" + s.error + ":" + s.message + ":" +
          std::to_string(tray.mode) + ":" + std::to_string(tray.result) + ":" +
          std::to_string(tray.dimension.value[0]) + ":" + std::to_string(tray.can_apply) +
          std::to_string(tray.busy) + std::to_string(s.can_cancel_asset) + std::to_string(s.can_save_after_asset);
      for (bool enabled : tray.enabled) signature += enabled ? '1' : '0';
      if (tray.press) signature += ":" + std::to_string(tray.press->hit) + ":" + std::to_string(tray.press->value);
    }
    if (view.page == spatial_workspace::Page::Bake) {
      const auto &bake = view.bake;
      signature += ":bake:" + bake.recipient + ":" + bake.sources + ":" + bake.cage + ":" +
          std::to_string(bake.cages) + std::to_string(bake.additive) + std::to_string(bake.busy) + ":" +
          std::to_string(int(bake.back)) + ":" + std::to_string(bake.page) + ":" + std::to_string(bake.pages) + ":" +
          std::to_string(bake.press ? int(bake.press->row) : -1) + ":" +
          std::to_string(bake.command_press ? int(bake.command_press->slot) : -1) + ":" +
          std::to_string(s.asset_progress) + ":" + std::to_string(s.can_cancel_asset) +
          std::to_string(s.can_save_after_asset) + ":" + s.message + ":" + s.error;
      for (size_t i = 0; i < bake.count; ++i) {
        const auto &row = bake.rows[i];
        signature += ":" + row.name + ":" + std::to_string(row.selected) + std::to_string(row.enabled);
      }
      for (const auto &control : bake.controls) signature += control.enabled ? '1' : '0';
    }
    if (view.page == spatial_workspace::Page::Skin) {
      const auto &skin = view.skin;
      signature += ":skin:" + skin.recipient + ":" + skin.reference_name + ":" + std::to_string(skin.method) + ":" +
          std::to_string(skin.busy) + std::to_string(skin.can_open_joints) + ":" +
          std::to_string(skin.cleanup) + std::to_string(skin.can_clean) + std::to_string(skin.command_press.has_value()) + ":" +
          std::to_string(skin.page) + ":" + std::to_string(skin.pages) + ":" +
          std::to_string(skin.press ? int(skin.press->row) : -1) + ":" +
          std::to_string(s.asset_progress) + ":" + std::to_string(s.can_cancel_asset) +
          std::to_string(s.can_save_after_asset) + ":" + s.message + ":" + s.error;
      for (size_t i = 0; i < skin.count; ++i) {
        const auto &row = skin.rows[i];
        signature += ":" + row.name + ":" + std::to_string(row.selected) + std::to_string(row.enabled);
      }
      for (const auto &control : skin.controls)
        if (control.label) signature += ":" + std::to_string(control.enabled) + std::to_string(control.active) + control.label;
      if (skin.cleanup)
        signature += ":" + std::to_string(s.skin_options.limits.max_influences) + ":" +
            std::to_string(s.skin_options.limits.prune) + ":" +
            std::to_string(std::ranges::count_if(s.weights.locks, [](uint8_t value) { return value != 0; }));
    }
    if (view.page == spatial_workspace::Page::RigFit) {
      const auto &fit = view.fit;
      signature += ":fit:" + fit.name + ":" + fit.summary + ":" + fit.progress + ":" + fit.apply + ":" +
          std::to_string(fit.settings) + std::to_string(fit.placing) + std::to_string(fit.busy) +
          std::to_string(fit.finished) + std::to_string(fit.can_apply) + std::to_string(fit.can_save) + ":" +
          std::to_string(fit.page) + ":" + std::to_string(fit.pages) + ":" +
          std::to_string(fit.press ? int(fit.press->row) : -1) + ":" + std::to_string(bool(fit.apply_press)) + ":" +
          std::to_string(s.asset_progress) + ":" + std::to_string(s.can_cancel_asset) +
          std::to_string(s.can_save_after_asset) + ":" + s.message + ":" + s.error;
      for (size_t i = 0; i < fit.count; ++i) {
        const auto &row = fit.rows[i];
        signature += ":" + row.name + ":" + std::to_string(row.selected);
      }
      for (const auto &control : fit.controls)
        if (control.label) signature += ":" + std::to_string(control.enabled) + control.label;
    }
    if (view.page == spatial_workspace::Page::Files) {
      const auto &files = view.files;
      signature += ":files:" + files.folder + ":" + files.selection + ":" + files.destination + ":" +
          files.error + ":" + files.status + ":" + files.apply + ":" + files.save_path + ":" +
          std::to_string(int(files.mode)) + std::to_string(files.scanning) + std::to_string(files.importing) +
          std::to_string(files.can_recover) + std::to_string(files.open_review.has_value()) +
          std::to_string(files.new_review.has_value()) + std::to_string(files.creating_project) +
          std::to_string(files.can_apply) + ":" + std::to_string(files.page) + ":" + std::to_string(files.pages) +
          ":" + std::to_string(files.press ? files.press->hit : -1) + ":" +
          std::to_string(s.asset_progress) + ":" + std::to_string(s.can_cancel_asset) +
          std::to_string(s.can_save_after_asset);
      for (size_t i = 0; i < files.count; ++i) {
        const auto &row = files.rows[i];
        signature += ":" + row.name + ":" + std::to_string(row.selected) + std::to_string(row.enabled);
      }
      for (const auto &control : files.controls) signature += ":" + control.label + std::to_string(control.enabled);
      if (files.save_as)
        signature += ":save-as:" + files.save_as->destination + ":" + files.save_as->error;
    }
    if (view.page == spatial_workspace::Page::Recovery) {
      const auto &tray = view.recovery;
      signature += ":recovery:" + std::to_string(tray.catalog) + ":" + std::to_string(tray.page) + ":" +
          std::to_string(tray.press ? tray.press->hit : -1) + ":" + tray.selection + ":" + tray.source_path + ":" +
          tray.save_path + ":" + tray.error + ":" + std::to_string(tray.busy) + std::to_string(tray.restoring) +
          std::to_string(tray.can_refresh) + std::to_string(tray.can_restore) + std::to_string(tray.can_save) +
          std::to_string(tray.confirmation.has_value()) + std::to_string(s.can_cancel_asset);
      for (size_t i = 0; i < tray.count; ++i)
        signature += ":" + tray.rows[i].name + ":" + std::to_string(tray.rows[i].selected);
    }
    if (view.page == spatial_workspace::Page::Nodes)
      signature += view.avatar.available ? ":avatar-available" : ":avatar-unavailable";
    if (view.page == spatial_workspace::Page::Avatar) {
      const auto &avatar = view.avatar;
      signature += ":avatar:" + avatar.name + ":" + avatar.part + ":" + std::to_string(avatar.page) + ":" +
          std::to_string(avatar.pages) + ":" + std::to_string(avatar.press ? int(avatar.press->row) : -1) + ":" +
          std::to_string(avatar.can_copy_style) + ":" + std::to_string(avatar.busy) + ":" + s.error;
      for (size_t i = 0; i < avatar.count; ++i) {
        const auto &row = avatar.rows[i];
        signature += ":" + row.name + ":" + std::to_string(row.selected) + std::to_string(row.enabled);
      }
      for (const auto &control : avatar.controls) signature += control.enabled ? '1' : '0';
    }
    if (view.page == spatial_workspace::Page::Expressions) {
      const auto &tray = view.expressions;
      signature += ":expressions:" + tray.name + ":" + tray.error + ":" + std::to_string(tray.page) + ":" +
          std::to_string(tray.pages) + ":" + std::to_string(tray.selected) + ":" + std::to_string(tray.weight) + ":" +
          std::to_string(tray.ready) + std::to_string(tray.busy) + std::to_string(tray.has_weights) +
          std::to_string(tray.binary) + std::to_string(tray.can_show_bindings) + std::to_string(tray.inspecting_bindings);
      if (tray.press) signature += ":" + std::to_string(tray.press->hit) + ":" + std::to_string(tray.press->weight);
      for (size_t i = 0; i < tray.count; ++i) {
        signature += ":" + tray.rows[i].name + std::to_string(tray.rows[i].enabled);
        if (tray.inspecting_bindings) signature += ":" + tray.binding_details[i];
      }
    }
    if (view.page == spatial_workspace::Page::Creator) {
      const auto &tray = view.creator;
      signature += ":creator:" + tray.name + ":" + tray.controls.baseline + ":" +
          std::to_string(tray.preset ? int(*tray.preset) : -1) + ":" + std::to_string(tray.field) + ":" +
          std::to_string(tray.page) + ":" + std::to_string(humanoid_fields[tray.field].value(tray.controls)) + ":" +
          std::to_string(tray.press ? tray.press->hit : -1) + ":" + std::to_string(bool(tray.applying)) + ":" +
          std::to_string(tray.instance) + ":" +
          std::to_string(tray.available) + std::to_string(tray.busy) + std::to_string(tray.can_save) + ":" +
          std::to_string(s.asset_progress) + ":" + std::to_string(s.can_cancel_asset) +
          std::to_string(s.can_save_after_asset) + ":" + tray.error + ":" + s.error + ":" + s.message;
    }
    if (view.page == spatial_workspace::Page::History) {
      const auto &history = view.history;
      signature += ":history:" + std::to_string(history.page) + ":" + std::to_string(history.pages) +
          ":" + std::to_string(history.press ? history.press->hit : -1) + ":" +
          std::to_string(history.branch_count) + ":" + std::to_string(history.show_branches) + ":" +
          std::to_string(history.open_branch) + ":" + std::to_string(history.branch_page) + ":" +
          std::to_string(history.return_graph ? int(history.return_graph->page) : -1) + ":" +
          std::to_string(view.files.available) + ":" + std::to_string(s.recovery_save_path.empty()) + ":" +
          std::to_string(history.draft_ready);
      const auto add_target = [&](const spatial_workspace::HistoryTarget &target) {
        for (const auto *name : {&target.object, &target.field, &target.layer, &target.joint})
          signature += ":" + std::to_string(name->size()) + ":" + *name;
        signature += ":" + std::to_string(bool(target.shape_key));
        if (target.shape_key) signature += ":" + std::to_string(target.shape_key->size()) + ":" + *target.shape_key;
      };
      const auto add_card = [&](const spatial_workspace::HistoryCard &card) {
        signature += ":" + std::to_string(card.content) + ":" + std::to_string(card.steps) + ":" +
            std::to_string(int(card.edit)) + ":" + std::to_string(card.saved) + ":" +
            std::to_string(card.selected_count) + ":";
        signature.append(card.draft_edit);
        add_target(card.target);
      };
      for (size_t i = 0; i < history.count; ++i) add_card(history.cards[i]);
      if (history.fork)
        add_card(*history.fork);
      if (history.show_branches) for (size_t i = 0; i < history.branch_count; ++i) {
        const auto &branch = history.branches[i];
        signature += ":" + std::to_string(branch.tip) + ":" + std::to_string(branch.fork) + ":" +
            std::to_string(branch.saved) + ":" + std::to_string(branch.states) + ":" +
            std::to_string(branch.selected_count);
        add_target(branch.target);
      }
    }
    if (view.page == spatial_workspace::Page::Nodes) {
      const auto &graph = view.graph;
      signature += ":nodes:" + std::to_string(graph.page) + ":" + std::to_string(graph.pages) + ":" + graph.notice +
          ":" + graph.name + ":" + graph.parent + ":" + std::to_string(graph.editable) + ":" +
          std::to_string(graph.can_add_group) + ":" + std::to_string(graph.can_add_sculpt) + ":" +
          std::to_string(bool(graph.link)) +
          ":" + std::to_string(int(graph.transform_mode)) + ":" + std::to_string(bool(graph.drag)) +
          ":" + std::to_string(graph.children_of.value_or(0)) + ":" + std::to_string(graph.has_children) +
          ":" + std::to_string(graph.has_shape_nodes) + ":" + std::to_string(graph.has_joint_nodes) +
          ":" + std::to_string(graph.has_material_nodes) + ":" + std::to_string(graph.selecting) +
          ":" + std::to_string(graph.selection_count) + ":" + std::to_string(graph.can_edit_uv) +
          ":" + std::to_string(graph.can_edit_polygons) + ":" + std::to_string(graph.can_retopologize) +
          ":" + std::to_string(graph.can_remesh) + ":" + std::to_string(graph.can_cut) +
          ":" + std::to_string(graph.can_sculpt) + ":" + std::to_string(graph.can_paint) +
          ":" + std::to_string(graph.can_activate) + ":" + std::to_string(graph.can_show_active);
      signature += std::to_string(view.node_actions.available) + std::to_string(view.node_actions.visible) +
          std::to_string(view.node_actions.locked);
      signature += ":node-card:" + std::to_string(graph.card_press ? graph.card_press->action : -1) +
          ":" + std::to_string(s.revision) + ":" + std::to_string(s.active_object) +
          ":" + std::to_string(s.selection_hover[0]) + ":" + std::to_string(s.selection_hover[1]);
      if (graph.editor_press)
        signature += ":editor-press:" + std::to_string(graph.editor_press->hit) + ":" +
            std::to_string(graph.editor_press->pointer);
      if (graph.values) {
        const auto &draft = *graph.values;
        signature += ":transform-values:" + std::to_string(draft.component) + ":" + draft.error + ":" +
            std::to_string(draft.apply_pointer.has_value());
        for (const auto &value : draft.values) signature += ":" + value;
      }
      if (graph.selected) signature += ":" + std::to_string(graph.selected->id) + ":" + std::to_string(graph.selected->group);
      for (const auto &node : graph.nodes) {
        const auto box = spatial_workspace::node_tile(graph, node);
        signature += ":" + std::to_string(node.key.id) + ":" + std::to_string(node.key.group) + ":" +
            std::to_string(node.parent) + ":" + node.name + ":" + std::to_string(box.x) + ":" + std::to_string(box.y) +
            ":" + std::to_string(node.parent_page ? *node.parent_page + 1 : 0) +
            ":" + std::to_string(node.parent_candidate) + ":" + std::to_string(node.anchor) +
            ":" + std::to_string(int(node.membership));
      }
    }
    if (view.page == spatial_workspace::Page::AddSculpt) {
      const auto &creation = view.sculpt_creation;
      signature += ":add-sculpt:" + creation.destination + ":" + std::to_string(creation.busy) + ":" +
          std::to_string(creation.press ? creation.press->hit : -1) + ":" + s.error;
      if (creation.busy)
        signature += ":" + s.message + ":" + std::to_string(s.asset_progress) + ":" +
            std::to_string(s.can_cancel_asset) + ":" + std::to_string(s.can_save_after_asset);
    }
    if (view.page == spatial_workspace::Page::NodeActions) {
      const auto &actions = view.node_actions;
      signature += ":node-actions:" + actions.name + ":" + actions.destination + ":" + actions.error + ":" +
          std::to_string(actions.review ? int(*actions.review) : -1) + ":" +
          std::to_string(actions.busy) + std::to_string(actions.confirm_pointer.has_value()) +
          std::to_string(actions.visible) + std::to_string(actions.locked) +
          std::to_string(s.can_cancel_asset) + std::to_string(s.can_save_after_asset);
      for (bool enabled : actions.enabled) signature += enabled ? '1' : '0';
    }
    if (spatial_workspace::object_nodes_page(view.page)) {
      const auto &nodes = view.object_nodes;
      signature += ":object-nodes:" + std::to_string(nodes.object) + ":" + std::to_string(nodes.field) + ":" +
          std::to_string(nodes.active) + ":" + std::to_string(nodes.page) + ":" + std::to_string(nodes.pages) + ":" +
          std::to_string(nodes.paint) + std::to_string(nodes.busy) + std::to_string(nodes.editable) +
          std::to_string(nodes.can_activate) + std::to_string(nodes.can_edit_faces) + std::to_string(nodes.can_open_expressions) + ":" +
          std::to_string(nodes.press ? nodes.press->hit : -1) +
          ":" + std::to_string(nodes.name.size()) + ":" + nodes.name + ":" + nodes.material;
      signature += ":name:" + nodes.rename_name + ":" + nodes.edit_error + ":" +
          std::to_string(nodes.can_delete) + ":" + std::to_string(nodes.edit_busy) + ":" +
          std::to_string(nodes.can_brush_layer) + ":" + std::to_string(s.can_cancel_asset) +
          std::to_string(s.can_save_after_asset);
      signature += ":inspected-node:" + nodes.inspected_name;
      if (nodes.delete_review) signature += ":delete-layer:" + nodes.delete_review->name;
      if (nodes.weight_drag) signature += ":shape-weight-drag:" + std::to_string(nodes.weight_drag->value);
      if (view.page == spatial_workspace::Page::Joints)
        signature += ":" + std::to_string(nodes.joints.scope.has_value()) + ":" +
            std::to_string(nodes.joints.scope.value_or(0)) + ":" + std::to_string(nodes.joints.parent) +
            ":" + std::to_string(nodes.joints.has_children);
      for (size_t i = 0; i < nodes.count; ++i) {
        const auto &node = nodes.nodes[i];
        signature += ":" + std::to_string(node.id) + ":" + std::to_string(node.visible) + std::to_string(node.locked) +
            ":" + std::to_string(node.value) + ":" + std::to_string(node.name.size()) + ":" + node.name +
            ":" + std::to_string(node.parent) + ":" + node.parent_name + ":" + node.detail;
      }
      for (size_t i = 0; i < nodes.control_count; ++i) {
        const auto &control = nodes.controls[i];
        signature += ":" + std::to_string(control.enabled) + std::to_string(control.active) + control.label;
      }
    }
  }
  for(const auto &row:s.hierarchy)signature+=":"+std::to_string(row.id)+":"+std::to_string(row.group)+":"+std::to_string(row.depth)+":"+std::to_string(row.expanded)+":"+std::to_string(row.selected)+":"+std::to_string(row.partial)+":"+std::to_string(row.active)+":"+std::to_string(row.visible)+":"+std::to_string(row.locked)+":"+std::to_string(row.name.size())+":"+row.name;
  signature+=":polygon:"+std::to_string(s.polygon_requires_conversion)+":"+std::to_string(s.polygon_has_source)+":"+std::to_string(s.polygon_controls.move_mode)+":"+std::to_string(s.polygon_controls.additive)+":"+std::to_string(s.polygon_controls.distance_mm)+":"+std::to_string(s.polygon_controls.cuts);
  if(s.polygon)signature+=":"+std::to_string(s.polygon->revision)+":"+std::to_string(s.polygon->busy)+":"+std::to_string(s.polygon->committing)+s.polygon->error;
  signature += ":procedural:"+std::to_string(s.procedural_options.seed)+":"+std::to_string(unsigned(s.procedural_options.pattern));
  if(s.projection){signature+=":projection:"+std::to_string(s.projection->request)+":"+std::to_string(s.projection->selected)+":"+std::to_string(s.projection->parameter)+":"+std::to_string(int(s.projection->panel))+std::to_string(s.projection->settings.enabled)+std::to_string(s.projection->settings.preview)+std::to_string(int(s.projection->settings.image.usage))+std::to_string(s.projection->loading)+std::to_string(s.projection->browsing)+s.projection->error+projection_parameter_text(s.projection->settings,s.projection->parameter);if(s.projection->image)signature+=s.projection->image->name;}
  if(s.expressions){
    const auto &view=*s.expressions;
    signature+=":expressions:"+std::to_string(view.session)+":"+std::to_string(view.request)+":"+
        std::to_string(view.selected)+":"+std::to_string(view.ready)+":"+std::to_string(view.error.size())+":"+view.error;
    if(view.selected<view.entries.size()){
      const auto &entry=view.entries[view.selected];
      signature+=":"+std::to_string(entry.name.size())+":"+entry.name+":"+
          std::to_string(entry.custom)+":"+std::to_string(entry.binary)+":"+
          std::to_string(std::bit_cast<uint32_t>(entry.weight));
    }
  }
  if(s.importing)signature+=":import:"+std::to_string(s.importing->request)+":"+std::to_string(s.importing->selected)+":"+std::to_string(s.importing->busy)+s.importing->directory.string()+s.importing->error+
    std::to_string(int(s.importing->settings.choices.format))+std::to_string(s.importing->settings.choices.materials)+std::to_string(std::bit_cast<uint64_t>(s.importing->settings.choices.custom_metres_per_unit))+std::to_string(int(s.importing->settings.choices.units))+std::to_string(int(s.importing->settings.choices.axes))+std::to_string(int(s.importing->settings.choices.normals))+std::to_string(s.importing->settings.paint_resolution);
  signature += ":sculpt:" + std::to_string(s.sculpt_settings.symmetry_axes) + ":" +
      std::to_string(s.sculpt_settings.mask_edit) + ":" + std::to_string(s.sculpt_settings.mask_visible) + ":" +
      std::to_string(int(s.sculpt_settings.mask_tool));
  signature += std::to_string(s.weights.enabled) + std::to_string(s.weights.symmetry) +
      std::to_string(s.weights.linked) + std::to_string(int(s.weights.mode));
  for (auto lock : s.weights.locks) signature += lock ? "1" : "0";
  auto label_signature = [&](const std::string &label) {
    signature += ":" + std::to_string(label.size()) + ":" + label;
  };
  for (auto &object : s.objects) {
    signature += ":" + std::to_string(object.id) + (object.visible ? "1" : "0");
    label_signature(object.name);
  }
  for (auto &candidate : s.recovery_candidates) label_signature(candidate);
  if (s.deformation) {
    if (s.deformation->skeleton && s.rig_joint < s.deformation->skeleton->bones.size())
      label_signature(s.deformation->skeleton->bones[s.rig_joint].name);
    if (s.deformation->morphs && s.morph_target < s.deformation->morphs->targets.size())
      label_signature(s.deformation->morphs->targets[s.morph_target].name);
  }
  label_signature(s.controls.title);
  signature += std::to_string(int(s.controls.parameter)) +
               std::to_string(s.controls.selected) + ":" +
               std::to_string(int(s.controls.pressed_button));
  if (s.uv)
    signature += std::to_string(s.uv->revision);
  if (s.retopology) {
    const auto &r = *s.retopology;
    signature += ":retopo:" + std::to_string(r.revision) + ":" +
        std::to_string(reinterpret_cast<uintptr_t>(r.topology.get())) + ":" +
        std::to_string(r.moving) + ":" + std::to_string(r.extruding) + ":" + std::to_string(r.busy) + ":" + std::to_string(r.committing);
  }
  if(s.cut)signature+=":cut:"+std::to_string(s.cut->request)+":"+std::to_string(s.cut->preview_request)+":"+
      std::to_string(s.cut->busy)+":"+std::to_string(s.cut->committing);
  for (float value : s.controls.value)
    signature += std::to_string(value) + ",";
  for (bool enabled : s.menu_enabled)
    signature += enabled ? "1" : "0";
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, texture_);
  if (signature != signature_) {
    raster(s);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, width_, height_, 0, GL_RGBA,
                 GL_UNSIGNED_BYTE, rgba_.data());
    signature_ = signature;
  }
  // Tray controls keep the tray's pose when they replace its contents.
  // Filter their minification too, so both panels retain fine bitmap strokes.
  const bool tray_panel = s.workspace || s.workspace_resume;
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, tray_panel ? GL_LINEAR : GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glDisable(GL_DEPTH_TEST);
  glEnable(GL_BLEND);
  glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE,
                      GL_ONE_MINUS_SRC_ALPHA);
  glUseProgram(program_);
  glUniform1i(glGetUniformLocation(program_, "linearOutput"), linear_output_);
  auto m = multiply(vp, model_matrix(s.workspace ? s.workspace->panel : !s.menu&&s.hierarchy_open ? s.hierarchy_panel : s.panel));
  glUniformMatrix4fv(glGetUniformLocation(program_, "matrix"), 1, GL_FALSE,
                     m.data());
  glUniform1i(glGetUniformLocation(program_, "image"), 0);
  glBindVertexArray(vao_);
  glDrawArrays(GL_TRIANGLES, 0, 6);
  glBindVertexArray(0);
  glUseProgram(0);
  glDisable(GL_BLEND);
  if (glGetError() != GL_NO_ERROR)
    throw std::runtime_error("Spatial palette GPU rendering failed");
}
} // namespace dome
