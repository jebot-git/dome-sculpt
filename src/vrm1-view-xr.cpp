// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-view-xr.hpp"
#include "dome/import.hpp"
#include "vrm0-curve.hpp"
#include "vrm0-view.hpp"
#include "vrm1-metadata.hpp"
#include "vrm1-view-edit.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace dome::detail {
namespace {
using J = nlohmann::json;
using C = SpatialCommand;
using Type = VrmLookAtSettings::Type;
constexpr std::array visibility_labels{"Inherit (Auto)", "Auto", "Both", "Third person only", "First person only"};
constexpr std::array type_labels{"Default (bone)", "Bone", "Expression"};
constexpr std::array offset_labels{"X (m)", "Y (m)", "Z (m)"};
constexpr std::array range_labels{"Horizontal inner", "Horizontal outer", "Vertical up", "Vertical down"};
constexpr std::array curve_labels{"Time", "Value", "Incoming tangent", "Outgoing tangent"};

bool look_changed(const VrmLookAtSettings &from, const VrmLookAtSettings &to) {
  return from.present != to.present || (to.present && from != to);
}

bool curves_changed(const VrmViewSettingsView &view) {
  return std::ranges::any_of(view.curve_edits,[](const auto &edit) { return bool(edit); });
}

std::optional<Vrm1FirstPerson> policy(C command) {
  if (command < C::VrmViewInherit || command > C::VrmViewFirst) return {};
  return Vrm1FirstPerson(int(command) - int(C::VrmViewInherit));
}

std::optional<double> range_field(const VrmViewSettingsView &view) {
  const auto &range = view.look.ranges.at(size_t(view.range));
  return view.field == 0 ? range.input : range.output;
}

double field_value(const VrmViewSettingsView &view) {
  if (view.range < 0) {
    if (view.field == 3) return view.look.camera_node.value_or(-1);
    return view.look.offset.value_or(view.legacy() ? std::array<double,3>{} : vrm1_default_head_offset).at(view.field);
  }
  return range_field(view).value_or(view.field == 0 ? 90.0 : !view.legacy() && view.look.type == Type::Expression ? 1.0 : 10.0);
}

double step(const VrmViewSettingsView &view) {
  if (view.range < 0) return view.fine ? .001 : .01;
  if (view.field == 0) return view.fine ? 1.0 : 5.0;
  if (view.look.type == Type::Expression) return view.fine ? .01 : .1;
  return view.fine ? .1 : 1.0;
}

double adjusted(const VrmViewSettingsView &view, bool increase) {
  if (view.range < 0 && view.field == 3) {
    const auto stride = view.fine ? 1 : 10;
    if (view.camera_nodes) {
      const auto &nodes = *view.camera_nodes;
      const auto node = view.look.camera_node;
      const auto at = node && *node >= 0 ? std::ranges::find(nodes, uint32_t(*node)) : nodes.end();
      const auto index = at == nodes.end() ? -1 : int(at - nodes.begin());
      const auto next = std::clamp(index + (increase ? stride : -stride), -1, int(nodes.size()) - 1);
      return next < 0 ? -1.0 : nodes.at(size_t(next));
    }
    return std::clamp(int(field_value(view)) + (increase ? stride : -stride), -1, int(view.asset->nodes.size()) - 1);
  }
  const bool angle = view.range >= 0 && view.field == 0;
  const auto value = field_value(view);
  const auto change = step(view);
  return std::clamp(value + (increase ? change : -change), angle ? 0.0 : -1e20, angle ? 180.0 : 1e20);
}

void set_optional(J &object, const char *key, std::optional<double> value) {
  if (value) object[key] = *value;
  else object.erase(key);
}

const J *curve_source(const VrmViewSettingsView &view, size_t range) {
  const auto &first = view.base().at("firstPerson");
  const auto map = first.find(vrm0_look_at_ranges[range]);
  if (map == first.end()) return nullptr;
  const auto curve = map->find("curve");
  return curve == map->end() ? nullptr : &*curve;
}

size_t curve_size(const VrmViewSettingsView &view) {
  const auto index = size_t(view.range);
  const auto &edit = view.curve_edits[index];
  return edit ? edit->size() : vrm0_curve_key_count(curve_source(view,index));
}

double curve_field_value(const VrmViewSettingsView &view) {
  const auto range = size_t(view.range);
  const auto *source = curve_source(view,range);
  const auto &edit = view.curve_edits[range];
  const auto key = edit ? edit->key(source,view.curve_key) : vrm0_curve_key(source,view.curve_key);
  return key[view.curve_field];
}

double curve_adjusted(const VrmViewSettingsView &view, bool increase) {
  const auto value = curve_field_value(view);
  const auto absolute = view.curve_field < 2 ? .05 : .10;
  const auto factor = view.fine ? .1 : 1.;
  const auto step = std::max(absolute,std::abs(value) * .01) * factor;
  return std::clamp(value + (increase ? step : -step),-vrm0_curve_limit,vrm0_curve_limit);
}

size_t cycle(size_t cursor, size_t count, bool forward, size_t amount = 1) {
  amount = std::min(amount, count - 1);
  return (cursor + (forward ? amount : count - amount)) % count;
}
}

VrmLookAtSettings read_vrm_look_at(const J &view, bool legacy) {
  VrmLookAtSettings result;
  const auto found = view.find(legacy ? "firstPerson" : "lookAt");
  if (found == view.end()) return result;
  result.present = true;
  const auto &look = *found;
  const auto type = look.value(legacy ? "lookAtTypeName" : "type", "");
  result.type = type == (legacy ? "Bone" : "bone") ? Type::Bone :
                type == (legacy ? "BlendShape" : "expression") ? Type::Expression : Type::Default;
  if (legacy) {
    if (const auto offset = look.find("firstPersonBoneOffset"); offset != look.end())
      result.offset = std::array{offset->value("x",0.0), offset->value("y",0.0), offset->value("z",0.0)};
    if (look.contains("firstPersonBone")) result.camera_node = look.at("firstPersonBone").get<int>();
  } else if (look.contains("offsetFromHeadBone")) result.offset = look.at("offsetFromHeadBone").get<std::array<double, 3>>();
  for (size_t i = 0; i < result.ranges.size(); ++i) {
    const auto range = look.find(legacy ? vrm0_look_at_ranges[i] : vrm1_look_at_ranges[i]);
    if (range == look.end()) continue;
    const auto *input = legacy ? "xRange" : "inputMaxValue";
    const auto *output = legacy ? "yRange" : "outputScale";
    if (range->contains(input)) result.ranges[i].input = range->at(input).get<double>();
    if (range->contains(output)) result.ranges[i].output = range->at(output).get<double>();
  }
  return result;
}

const J &VrmViewSettingsView::base() const { return restored ? *asset->vrm_view : *initial; }
bool VrmViewSettingsView::legacy() const { return asset->avatar_version == ImportedAvatarVersion::Vrm0; }
bool VrmViewSettingsView::supports_curve() const { return legacy() && range >= 0; }

Vrm1FirstPerson VrmViewSettingsView::visibility() const {
  const auto node = meshes->at(mesh);
  const auto change = visibility_edits.find(node);
  return change == visibility_edits.end() ? base_visibility : change->second;
}

void VrmViewSettingsView::update_base_visibility() {
  if (!meshes->empty()) base_visibility = vrm_view_visibility(base(), *asset, meshes->at(mesh));
}

bool VrmViewSettingsView::modified() const {
  return (restored && initial != asset->vrm_view) ||
      !visibility_edits.empty() || look_changed(original_look, look) || curves_changed(*this);
}

bool VrmViewSettingsView::enabled(C command) const {
  if (command == C::VrmViewSave) return true;
  if (command == C::VrmViewApply) return modified();
  if (command == C::VrmViewCancel) return true;
  if (page == vrm_view_settings_page) {
    if (command == C::VrmViewMesh) return !meshes->empty();
    if (command == C::VrmViewToggle) return !legacy() || !asset->nodes.empty();
    if (command == C::VrmViewRestore)
      return (!restored && initial != asset->vrm_view) ||
          !visibility_edits.empty() || look_changed(original_look, look) || curves_changed(*this);
    return look.present && command >= C::VrmViewOffset && command <= C::VrmViewType;
  }
  if (command == C::VrmViewBack) return true;
  if (page == vrm_view_mesh_page) {
    if (const auto desired = policy(command)) return *desired != visibility();
    return meshes->size() > 1 && command >= C::VrmViewPreviousMesh && command <= C::VrmViewLaterMesh;
  }
  if (page == vrm_view_curve_page) {
    const auto count = curve_size(*this);
    if (command == C::VrmViewPreviousKey || command == C::VrmViewNextKey) return count > 1;
    if (command == C::VrmViewInsertKey) return true;
    if (command == C::VrmViewDeleteKey || command == C::VrmViewPreviousField || command == C::VrmViewNextField) return count != 0;
    if (command == C::VrmViewDecrease || command == C::VrmViewIncrease)
      return count && curve_adjusted(*this,command == C::VrmViewIncrease) != curve_field_value(*this);
    return command == C::VrmViewFine && count;
  }
  if (command == C::VrmViewCurve) return supports_curve();
  if (command == C::VrmViewCurveLinear) {
    if (!supports_curve()) return false;
    const auto &edit = curve_edits[size_t(range)];
    return edit ? !edit->linear() : curve_source(*this,size_t(range)) != nullptr;
  }
  if (command == C::VrmViewDefaultField)
    return range < 0 ? (field == 3 ? look.camera_node.has_value() : look.offset.has_value()) : bool(range_field(*this));
  if (command == C::VrmViewDecrease || command == C::VrmViewIncrease)
    return adjusted(*this, command == C::VrmViewIncrease) != field_value(*this);
  return command == C::VrmViewFine || command == C::VrmViewPreviousField || command == C::VrmViewNextField;
}

void VrmViewSettingsView::act(C command) {
  if (page == vrm_view_curve_page) {
    curve_action(command);
    return;
  }
  if (const auto desired = policy(command)) {
    const auto node = meshes->at(mesh);
    if (*desired == base_visibility) visibility_edits.erase(node);
    else visibility_edits[node] = *desired;
    return;
  }
  if (command >= C::VrmViewOffset && command <= C::VrmViewDown) {
    range = int(command) - int(C::VrmViewInner);
    field = 0;
    page = vrm_view_numbers_page;
    return;
  }
  switch (command) {
  case C::VrmViewMesh: page = vrm_view_mesh_page; break;
  case C::VrmViewBack: page = vrm_view_settings_page; break;
  case C::VrmViewPreviousMesh: case C::VrmViewNextMesh: case C::VrmViewEarlierMesh: case C::VrmViewLaterMesh:
    mesh = cycle(mesh, meshes->size(), command == C::VrmViewNextMesh || command == C::VrmViewLaterMesh,
                 command >= C::VrmViewEarlierMesh ? 10 : 1);
    update_base_visibility();
    break;
  case C::VrmViewPreviousField: case C::VrmViewNextField:
    field = cycle(field, range < 0 ? (legacy() ? 4 : 3) : 2, command == C::VrmViewNextField);
    break;
  case C::VrmViewIncrease: case C::VrmViewDecrease: {
    const auto value = adjusted(*this, command == C::VrmViewIncrease);
    if (range < 0 && field == 3) {
      if (value < 0) look.camera_node.reset();
      else look.camera_node = int(value);
    } else if (range < 0) {
      auto point = look.offset.value_or(legacy() ? std::array<double,3>{} : vrm1_default_head_offset);
      point.at(field) = value;
      look.offset = point;
    } else {
      auto &map = look.ranges.at(size_t(range));
      (field == 0 ? map.input : map.output) = value;
    }
    break;
  }
  case C::VrmViewDefaultField:
    if (range < 0) {
      if (field == 3) look.camera_node.reset();
      else look.offset.reset();
    }
    else {
      auto &map = look.ranges.at(size_t(range));
      (field == 0 ? map.input : map.output).reset();
    }
    break;
  case C::VrmViewFine: fine = !fine; break;
  case C::VrmViewCurve:
    curve_key = curve_field = 0;
    page = vrm_view_curve_page;
    break;
  case C::VrmViewCurveLinear: {
    const auto index = size_t(range);
    const auto *source = curve_source(*this,index);
    curve_edits[index].reset();
    if (source) {
      auto edit = std::make_shared<Vrm0CurveEdit>(source);
      edit->use_linear();
      curve_edits[index] = std::move(edit);
    }
    break;
  }
  case C::VrmViewToggle:
    if (legacy()) {
      range = -1;
      field = 3;
      page = vrm_view_numbers_page;
    } else look.present = !look.present;
    break;
  case C::VrmViewType: look.type = Type((int(look.type) + 1) % type_labels.size()); break;
  case C::VrmViewRestore:
    restored = true;
    visibility_edits.clear();
    curve_edits = {};
    original_look = look = read_vrm_look_at(base(), legacy());
    update_base_visibility();
    break;
  default: break;
  }
}

void VrmViewSettingsView::curve_action(C command) {
  switch (command) {
  case C::VrmViewBack: page = vrm_view_numbers_page; return;
  case C::VrmViewFine: fine = !fine; return;
  case C::VrmViewPreviousKey: case C::VrmViewNextKey:
    curve_key = cycle(curve_key,curve_size(*this),command == C::VrmViewNextKey);
    return;
  case C::VrmViewPreviousField: case C::VrmViewNextField:
    curve_field = cycle(curve_field,curve_labels.size(),command == C::VrmViewNextField);
    return;
  default: break;
  }
  const auto index = size_t(range);
  const auto *source = curve_source(*this,index);
  auto &previous = curve_edits[index];
  auto edit = previous ? std::make_shared<Vrm0CurveEdit>(*previous) : std::make_shared<Vrm0CurveEdit>(source);
  switch (command) {
  case C::VrmViewInsertKey: curve_key = edit->insert(source,curve_key); break;
  case C::VrmViewDeleteKey:
    edit->erase(curve_key);
    curve_key = edit->size() ? std::min(curve_key,edit->size()-1) : 0;
    break;
  case C::VrmViewDecrease: case C::VrmViewIncrease:
    edit->change(source,curve_key,curve_field,curve_adjusted(*this, command == C::VrmViewIncrease));
    break;
  default: return;
  }
  if (edit->matches_source(source)) previous.reset();
  else previous = std::move(edit);
}

std::optional<bool> VrmViewSettingsView::marked(C command) const {
  if (command == C::VrmViewFine) return fine;
  if (command == C::VrmViewToggle && !legacy()) return look.present;
  if (const auto desired = policy(command)) return *desired == visibility();
  return {};
}

std::array<std::string, 3> VrmViewSettingsView::display() const {
  const std::string draft = modified() ? "Draft edited" : "No pending edits";
  if (page == vrm_view_settings_page) {
    return {"First-person and look-at", legacy() && look.type == Type::Expression ? "Blend shape" :
            look.present ? type_labels.at(size_t(look.type)) : "Look-at disabled", draft};
  }
  if (page == vrm_view_mesh_page) {
    const auto node = meshes->at(mesh);
    const auto &name = asset->nodes.at(node).name;
    return {(name.empty() ? std::string(legacy() ? "Source mesh" : "Source node") : name) +
            " [" + std::to_string(vrm_view_mesh_key(*asset,node)) + "]",
            visibility_labels.at(size_t(visibility())),
            std::to_string(mesh + 1) + " / " + std::to_string(meshes->size()) + "  ·  " + draft};
  }
  if (page == vrm_view_curve_page) {
    const auto index = size_t(range);
    const auto *source = curve_source(*this,index);
    const auto &edit = curve_edits[index];
    const auto count = curve_size(*this);
    if (!count) {
      const auto label = !edit && source && !source->empty() ? "Invalid source curve" : "No keys (zero output)";
      return {range_labels[index],label,"Insert key to edit"};
    }
    char value[48];
    std::snprintf(value,sizeof(value),"%.9g",curve_field_value(*this));
    const auto linear = edit ? edit->linear() : source == nullptr;
    return {range_labels[index],std::string(curve_labels[curve_field]) + "  " + value,
        "Key " + std::to_string(curve_key + 1) + " / " + std::to_string(count) + "  ·  " +
        (linear ? "Linear default" : draft)};
  }
  if (range < 0 && field == 3) {
    const auto node = look.camera_node.value_or(-1);
    return {"Head camera", node < 0 ? "Humanoid head" :
        asset->nodes.at(size_t(node)).name + " [" + std::to_string(node) + "]", draft};
  }
  char value[48];
  std::snprintf(value, sizeof(value), "%.9g", field_value(*this));
  const bool has_value = range < 0 ? bool(look.offset) : bool(range_field(*this));
  const auto label = range < 0 ? offset_labels.at(field) : field == 0 ? "Input limit (degrees)" : "Output scale";
  return {range < 0 ? (legacy() ? "VRM 0.0 camera offset" : "Head offset") : range_labels.at(size_t(range)),
          std::string(label) + "  " + value + (has_value ? "" : " (default)"), draft};
}

J VrmViewSettingsView::applied(const std::function<bool()> &cancelled) const {
  auto result = base();
  for (const auto &[node, value] : visibility_edits) {
    if (cancelled && cancelled()) throw std::runtime_error("VRM view authoring cancelled");
    set_vrm_view_visibility(result, *asset, node, value);
  }
  if (!look_changed(original_look, look) && !curves_changed(*this)) return result;
  if (legacy()) {
    auto &first = result.at("firstPerson");
    if (look.type != original_look.type) {
      if (look.type == Type::Default) first.erase("lookAtTypeName");
      else first["lookAtTypeName"] = look.type == Type::Bone ? "Bone" : "BlendShape";
    }
    if (look.camera_node != original_look.camera_node) {
      if (look.camera_node) first["firstPersonBone"] = *look.camera_node;
      else first.erase("firstPersonBone");
    }
    if (look.offset != original_look.offset) {
      if (look.offset) {
        auto &point = first["firstPersonBoneOffset"];
        constexpr const char *axes[]{"x","y","z"};
        for (size_t axis = 0; axis < 3; ++axis)
          if (!original_look.offset || (*look.offset)[axis] != (*original_look.offset)[axis])
            point[axes[axis]] = (*look.offset)[axis];
      } else first.erase("firstPersonBoneOffset");
    }
    for (size_t i = 0; i < look.ranges.size(); ++i) {
      const auto &range = look.ranges[i], &before = original_look.ranges[i];
      if (range == before && !curve_edits[i]) continue;
      const auto *key = vrm0_look_at_ranges[i];
      auto attributes = first.value(key, J::object());
      if (range.input != before.input) set_optional(attributes, "xRange", range.input);
      if (range.output != before.output) set_optional(attributes, "yRange", range.output);
      if (curve_edits[i]) {
        auto curve = curve_edits[i]->encode(curve_source(*this,i),cancelled);
        if (curve.is_null()) attributes.erase("curve");
        else attributes["curve"] = std::move(curve);
      }
      if (attributes.empty()) first.erase(key);
      else first[key] = std::move(attributes);
    }
    return result;
  }
  if (!look.present) {
    result.erase("lookAt");
    return result;
  }
  if (!result.contains("lookAt")) result["lookAt"] = J::object();
  auto &gaze = result["lookAt"];
  if (look.type != original_look.type) {
    if (look.type == Type::Default) gaze.erase("type");
    else gaze["type"] = look.type == Type::Bone ? "bone" : "expression";
  }
  if (look.offset != original_look.offset) {
    if (look.offset) gaze["offsetFromHeadBone"] = *look.offset;
    else gaze.erase("offsetFromHeadBone");
  }
  for (size_t i = 0; i < look.ranges.size(); ++i) {
    const auto &range = look.ranges[i], &before = original_look.ranges[i];
    if (range == before) continue;
    const auto key = vrm1_look_at_ranges[i];
    auto attributes = gaze.value(key, J::object());
    if (range.input != before.input) set_optional(attributes, "inputMaxValue", range.input);
    if (range.output != before.output) set_optional(attributes, "outputScale", range.output);
    if (attributes.empty()) gaze.erase(key);
    else gaze[key] = std::move(attributes);
  }
  return result;
}
}
