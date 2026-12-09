// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "input.hpp"

namespace dome::spatial_workspace {
enum class Page { Tools, Functions, Selection, History };
enum class Edit { None, Sculpt, Paint, Scene };

struct View {
  CanvasTransform panel;
  Page page = Page::Tools;
  size_t owner = 0;
  std::array<int, 2> hover{-1, -1};
  std::array<bool, 2> ready{};
  size_t undo = 0, redo = 0;
  Edit previous_edit = Edit::None, next_edit = Edit::None;
};

struct Tile {
  float x, y, width, height;
  bool contains(float u, float v) const {
    return x <= u && u < x + width && y <= v && v < y + height;
  }
};

inline constexpr Tile root_selection{.02f, .02f, .30f, .08f};
inline constexpr Tile root_view{.34f, .02f, .20f, .08f};
inline constexpr Tile root_tab{.56f, .02f, .17f, .08f};
inline constexpr Tile root_hierarchy{.75f, .02f, .23f, .08f};
inline constexpr Tile close_tab{.82f, .03f, .15f, .09f};
inline constexpr std::array<const char *, 4> tabs{"Tools", "Functions", "Selection", "History"};
inline constexpr std::array<const char *, 4> tools{"Clay", "Carve", "Smooth", "Flatten"};
inline constexpr std::array functions{SpatialCommand::Undo, SpatialCommand::Redo, SpatialCommand::Save,
                                      SpatialCommand::Smaller, SpatialCommand::Larger};
inline constexpr std::array<const char *, functions.size()> function_labels{
    "Undo", "Redo", "Save project", "Smaller brush", "Larger brush"};
inline constexpr std::array selection{SpatialCommand::SelectionMode, SpatialCommand::SelectionFocus,
                                      SpatialCommand::ObjectHierarchy};
inline constexpr Tile tab(size_t i) { return {.03f + float(i) * .235f, .17f, .22f, .1f}; }
inline constexpr Tile slot(size_t i) { return {.03f+float(i%2)*.48f, .34f+float(i/2)*.15f, .46f, .12f}; }
inline constexpr Tile history_node(size_t i) { return {.03f+float(i)*.32f, .44f, .30f, .17f}; }
inline constexpr int close_hit = 4, first_slot = 5;

inline const char *edit_label(Edit edit) {
  switch (edit) {
  case Edit::Sculpt: return "Sculpt stroke";
  case Edit::Paint: return "Paint stroke";
  case Edit::Scene: return "Scene edit";
  case Edit::None: return "";
  }
  return "";
}

inline size_t action_count(Page page) {
  switch (page) {
  case Page::Tools: return tools.size();
  case Page::Functions: return functions.size();
  case Page::Selection: return selection.size();
  case Page::History: return 3;
  }
  return 0;
}

inline int hit(Page page, float u, float v) {
  if (close_tab.contains(u, v)) return close_hit;
  for (size_t i = 0; i < tabs.size(); ++i)
    if (tab(i).contains(u, v)) return int(i);
  for (size_t i = 0; i < action_count(page); ++i)
    if ((page == Page::History ? history_node(i) : slot(i)).contains(u, v)) return first_slot + int(i);
  return -1;
}
}
