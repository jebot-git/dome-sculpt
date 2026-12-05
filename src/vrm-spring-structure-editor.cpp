// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm-spring-editor.hpp"
#include "appearance.h"
#include "dome/import.hpp"
#include "ui-conventions.hpp"
#include "vrm1-spring-structure.hpp"
#include <FL/Fl_Box.H>
#include <FL/Fl_Check_Browser.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Hold_Browser.H>
#include <FL/Fl_Input.H>
#include <algorithm>
#include <nlohmann/json.hpp>
#include <string_view>
#include <utility>

namespace dome::detail {
namespace {
using Json = nlohmann::json;
using Kind = VrmSpringRecord;

std::string plain_label(std::string text) {
  for (auto &character : text)
    if (character == '\n' || character == '\r' || character == '\t') character = ' ';
  return text;
}
std::string node_label(const ImportedAsset &asset, size_t index) {
  const auto &name = asset.nodes.at(index).name;
  return name.empty() ? "Node " + std::to_string(index) : plain_label(name) + " [" + std::to_string(index) + "]";
}
std::string name_of(const Json &record) {
  const auto name = record.find("name");
  return name != record.end() && name->is_string() ? name->get<std::string>() : std::string{};
}
std::string searchable(std::string name) {
  for (auto &character : name)
    if (character >= 'A' && character <= 'Z') character = char(character - 'A' + 'a');
  return name;
}

struct Option {
  size_t id;
  std::string label;
};

// A scrollable picker keeps large original node graphs usable with the same
// native keyboard and cancel behavior as the parent editor.
class Picker : public DomeDialog {
public:
  Picker(const char *title, int width, int row, std::vector<Option> options)
      : DomeDialog(width, row * 9 + 12, title), choices_(std::move(options)),
        query_(16, row, width - 32, row - 8, "Find by name or node number"),
        list_(16, row * 2, width - 32, row * 6 - 8),
        cancel_(width / 2 - 154, row * 8 + 4, 144, row - 4, "Cancel"),
        select_(width / 2 + 10, row * 8 + 4, 144, row - 4, "&Select") {
    query_.align(FL_ALIGN_TOP_LEFT);
    query_.shortcut(FL_CTRL | 'f');
    query_.when(FL_WHEN_CHANGED);
    query_.callback([](Fl_Widget *, void *data) { static_cast<Picker *>(data)->filter(); }, this);
    list_.format_char(0);
    list_.when(FL_WHEN_RELEASE);
    list_.callback([](Fl_Widget *, void *data) {
      auto &self = *static_cast<Picker *>(data);
      if (Fl::event_clicks()) self.choose();
    }, this);
    cancel_.callback([](Fl_Widget *, void *data) { static_cast<Picker *>(data)->hide(); }, this);
    select_.callback([](Fl_Widget *, void *data) { static_cast<Picker *>(data)->choose(); }, this);
    end();
    set_modal();
    filter();
  }
  std::optional<size_t> run() {
    dx::style(this);
    show();
    cancel_.take_focus();
    while (shown()) Fl::wait();
    return selected_;
  }

private:
  void choose() {
    if (list_.value() <= 0) return;
    selected_ = displayed_.at(size_t(list_.value() - 1));
    hide();
  }
  void filter() {
    const auto query = searchable(query_.value());
    list_.clear();
    displayed_.clear();
    for (const auto &option : choices_)
      if (query.empty() || searchable(option.label).find(query) != std::string::npos) {
        displayed_.push_back(option.id);
        list_.add(option.label.c_str());
      }
    if (displayed_.empty()) select_.deactivate();
    else {
      list_.value(1);
      select_.activate();
    }
  }
  std::vector<Option> choices_;
  std::vector<size_t> displayed_;
  Fl_Input query_;
  Fl_Hold_Browser list_;
  Fl_Button cancel_, select_;
  std::optional<size_t> selected_;
};

class StructureDialog : public DomeDialog {
public:
  StructureDialog(int width, int row, const Json &original, const ImportedAsset &asset)
      : DomeDialog(width, row * 12 + 12, "VRM spring structure"), draft_(original), asset_(asset), row_(row),
        split_(width / 3), detail_x_(split_ + 26), detail_w_(width - detail_x_ - 16),
        type_(16, row, split_ - 16, std::max(16, row - dx::size - 5), "&Record type"),
        records_(16, row * 2, split_ - 16, row * 7 - 8),
        add_(16, row * 9, (split_ - 24) / 2, row - 6, "&Add..."),
        remove_(24 + (split_ - 24) / 2, row * 9, (split_ - 24) / 2, row - 6, "Re&move"),
        name_(detail_x_, row, detail_w_, type_.h(), "Name"),
        joints_(detail_x_, row * 2, detail_w_ / 2 - 8, row * 5 - 8, "Joints"),
        add_joint_(detail_x_, row * 7, detail_w_ / 4 - 9, row - 6, "&Insert..."),
        remove_joint_(detail_x_ + detail_w_ / 4, row * 7, detail_w_ / 4 - 8, row - 6, "Remove"),
        links_(detail_x_ + detail_w_ / 2 + 4, row * 2, detail_w_ / 2 - 4, row * 6 - 8, "Collider groups"),
        bind_(detail_x_, row * 8, detail_w_, row - 6),
        info_(detail_x_, row * 2, detail_w_, row * 3),
        error_(16, row * 10, width - 32, row),
        cancel_(width - 318, row * 11 + 4, 144, row - 4, "Cancel"),
        apply_(width - 160, row * 11 + 4, 144, row - 4, "Apply") {
    type_.align(FL_ALIGN_TOP_LEFT);
    type_.add("Chains");
    type_.add("Colliders");
    type_.add("Collider groups");
    type_.value(0);
    name_.align(FL_ALIGN_TOP_LEFT);
    name_.when(FL_WHEN_CHANGED);
    records_.format_char(0);
    joints_.format_char(0);
    joints_.align(FL_ALIGN_TOP_LEFT);
    links_.align(FL_ALIGN_TOP_LEFT);
    links_.when(FL_WHEN_RELEASE_ALWAYS);
    bind_.align(FL_ALIGN_INSIDE | FL_ALIGN_CLIP);
    info_.align(FL_ALIGN_TOP_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
    error_.align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
    bind_callback<&StructureDialog::choose_type>(type_);
    bind_callback<&StructureDialog::show_record>(records_);
    bind_callback<&StructureDialog::add_record>(add_);
    bind_callback<&StructureDialog::remove_record>(remove_);
    bind_callback<&StructureDialog::rename>(name_);
    bind_callback<&StructureDialog::insert_joint>(add_joint_);
    bind_callback<&StructureDialog::remove_joint>(remove_joint_);
    bind_callback<&StructureDialog::sync_joint_button>(joints_);
    bind_callback<&StructureDialog::change_links>(links_);
    bind_callback<&StructureDialog::change_binding>(bind_);
    bind_callback<&StructureDialog::cancel>(cancel_);
    bind_callback<&StructureDialog::apply>(apply_);
    end();
    set_modal();
    refresh_records();
  }

  std::optional<Json> run() {
    dx::style(this);
    show();
    cancel_.take_focus();
    while (shown()) Fl::wait();
    if (!accepted_) return {};
    return std::move(draft_);
  }

private:
  template <void (StructureDialog::*method)()> void bind_callback(Fl_Widget &widget) {
    widget.callback([](Fl_Widget *, void *data) {
      auto &self = *static_cast<StructureDialog *>(data);
      try { (self.*method)(); }
      catch (const std::exception &error) { self.message(error.what()); }
    }, this);
  }
  const Json &records(Kind kind) const { return vrm_spring_records(draft_, kind); }
  size_t selected() const { return size_t(records_.value() - 1); }
  Json &record() { return draft_.at(vrm_spring_table(kind_)).at(selected()); }
  void message(const char *text) { error_.copy_label(text); redraw(); }
  void cancel() { hide(); }
  void apply() { accepted_ = true; hide(); }
  void choose_type() {
    kind_ = static_cast<Kind>(type_.value());
    refresh_records();
  }

  std::string label(Kind kind, size_t index) const {
    const auto &entry = records(kind).at(index);
    if (kind == Kind::Collider)
      return "Collider " + std::to_string(index + 1) + " · " + node_label(asset_, entry.at("node").get<size_t>());
    const auto name = plain_label(name_of(entry));
    if (name.empty()) return std::string(kind == Kind::Chain ? "Chain " : "Group ") + std::to_string(index + 1);
    return name + " [" + std::to_string(index + 1) + "]";
  }
  void refresh_records(size_t select = 0) {
    records_.clear();
    const auto count = records(kind_).size();
    for (size_t i = 0; i < count; ++i) records_.add(label(kind_, i).c_str());
    if (count) records_.value(int(std::min(count - 1, select) + 1));
    add_.activate();
    if (kind_ == Kind::Group && records(Kind::Collider).empty()) add_.deactivate();
    show_record();
  }
  void show_record() {
    for (Fl_Widget *widget : std::initializer_list<Fl_Widget *>{&name_, &joints_, &add_joint_, &remove_joint_, &links_, &bind_, &info_})
      widget->hide();
    message("");
    if (records_.value() <= 0) {
      remove_.deactivate();
      if (kind_ == Kind::Group && records(Kind::Collider).empty()) {
        info_.label("Add a collider before creating a collider group.");
        info_.show();
      }
      return;
    }
    remove_.activate();
    auto &entry = record();
    if (kind_ == Kind::Collider) {
      bind_.copy_label(("A&ttachment · " + node_label(asset_, entry.at("node").get<size_t>())).c_str());
      bind_.show();
      info_.label("Edit the collider shape and dimensions in Scene → VRM spring settings.");
      info_.show();
      remove_.tooltip("Remove the collider and any groups that then have no members");
      return;
    }
    remove_.tooltip(nullptr);
    name_.value(name_of(entry).c_str());
    name_.show();
    if (kind_ == Kind::Chain) {
      joints_.clear();
      for (const auto &joint : entry.at("joints")) joints_.add(node_label(asset_, joint.at("node").get<size_t>()).c_str());
      joints_.value(1);
      joints_.show();
      add_joint_.show();
      remove_joint_.show();
      sync_joint_button();
      bind_.copy_label((entry.contains("center") ? "C&enter · " + node_label(asset_, entry.at("center").get<size_t>())
                                                  : std::string("C&enter · World space")).c_str());
      bind_.show();
    }
    show_links();
  }
  void show_links() {
    const bool chain = kind_ == Kind::Chain;
    links_.resize(chain ? detail_x_ + detail_w_ / 2 + 4 : detail_x_, row_ * 2,
                  chain ? detail_w_ / 2 - 4 : detail_w_, row_ * 6 - 8);
    links_.label(chain ? "Collider groups" : "Colliders");
    const auto &entry = record();
    const auto members = entry.find(chain ? "colliderGroups" : "colliders");
    const auto item_kind = chain ? Kind::Group : Kind::Collider;
    links_.clear();
    for (size_t i = 0; i < records(item_kind).size(); ++i)
      links_.add(label(item_kind, i).c_str(), members != entry.end() && std::ranges::find(*members, Json(i)) != members->end());
    links_.show();
    redraw();
  }

  std::optional<size_t> pick(const char *title, std::vector<Option> options) {
    if (options.empty()) {
      message("There are no eligible choices.");
      return {};
    }
    // Parent construction has ended. Keep this picker a separate modal window.
    Picker window(title, std::min(w() - 24, 680), row_, std::move(options));
    return window.run();
  }
  std::optional<size_t> pick_node(const char *title, const auto &eligible, bool world = false) {
    std::vector<Option> options;
    if (world) options.push_back({asset_.nodes.size(), "World space"});
    for (size_t i = 0; i < asset_.nodes.size(); ++i)
      if (eligible(i)) options.push_back({i, node_label(asset_, i)});
    return pick(title, std::move(options));
  }
  std::vector<bool> used_nodes(std::optional<size_t> omit = {}, bool reserve_centers = false) const {
    std::vector<bool> used(asset_.nodes.size());
    const auto &chains = records(Kind::Chain);
    for (size_t c = 0; c < chains.size(); ++c) {
      if (omit == c) continue;
      const auto &joints = chains.at(c).at("joints");
      const auto head = joints.front().at("node").get<size_t>();
      for (size_t node = joints.back().at("node").get<size_t>();; node = size_t(asset_.nodes.at(node).parent)) {
        used.at(node) = true;
        if (node == head) break;
      }
      if (reserve_centers && chains.at(c).contains("center")) {
        for (auto node = chains.at(c).at("center").get<int>(); node >= 0; node = asset_.nodes.at(node).parent)
          used.at(node) = true;
      }
    }
    return used;
  }
  bool free_path(const std::vector<bool> &used, size_t head, size_t tail) const {
    if (!vrm_spring_ancestor(asset_.nodes, head, tail)) return false;
    for (size_t node = tail;; node = size_t(asset_.nodes[node].parent)) {
      if (used[node]) return false;
      if (node == head) return true;
    }
  }

  void add_record() {
    Json entry;
    if (kind_ == Kind::Chain) {
      const auto used = used_nodes({}, true);
      const auto head = pick_node("Choose spring head", [&](size_t i) {
        return !used[i] && std::ranges::any_of(asset_.nodes[i].children, [&](auto child) { return !used[child]; });
      });
      if (!head) return;
      const auto tail = pick_node("Choose spring tail", [&](size_t i) { return i != *head && free_path(used, *head, i); });
      if (!tail) return;
      entry = {{"joints", vrm_spring_joint_path(asset_.nodes, *head, *tail)}};
    } else if (kind_ == Kind::Collider) {
      const auto node = pick_node("Choose collider attachment", [](size_t) { return true; });
      if (!node) return;
      entry = {{"node", *node}, {"shape", {{"sphere", {{"offset", {0, 0, 0}}, {"radius", .025}}}}}};
    } else {
      std::vector<Option> colliders;
      for (size_t i = 0; i < records(Kind::Collider).size(); ++i) colliders.push_back({i, label(Kind::Collider, i)});
      const auto index = pick("Choose the first collider", std::move(colliders));
      if (!index) return;
      entry = {{"colliders", {*index}}};
    }
    const auto index = records(kind_).size();
    draft_[vrm_spring_table(kind_)].push_back(std::move(entry));
    refresh_records(index);
  }
  void remove_record() {
    const auto index = selected();
    erase_vrm_spring_record(draft_, kind_, index);
    refresh_records(index);
  }
  void rename() {
    auto &entry = record();
    const std::string_view value(name_.value(), name_.size());
    if (value.empty()) entry.erase("name");
    else entry["name"] = value;
    records_.text(records_.value(), label(kind_, selected()).c_str());
  }
  void sync_joint_button() {
    if (joints_.value() > 0 && record().at("joints").size() > 2) remove_joint_.activate();
    else remove_joint_.deactivate();
  }
  void insert_joint() {
    auto &entry = record();
    auto &joints = entry.at("joints");
    const auto head = joints.front().at("node").get<size_t>();
    const auto tail = joints.back().at("node").get<size_t>();
    const auto used = used_nodes(selected(), true);
    const auto node = pick_node("Insert a spring joint", [&](size_t i) {
      const auto slot = vrm_spring_joint_slot(asset_.nodes, entry, i);
      if (!slot) return false;
      const auto new_head = *slot == 0 ? i : head;
      const auto new_tail = *slot == joints.size() ? i : tail;
      return free_path(used, new_head, new_tail);
    });
    if (!node) return;
    const auto slot = *vrm_spring_joint_slot(asset_.nodes, entry, *node);
    joints.insert(joints.begin() + std::ptrdiff_t(slot), Json{{"node", *node}});
    show_record();
    joints_.value(int(slot + 1));
    sync_joint_button();
  }
  void remove_joint() {
    auto &joints = record().at("joints");
    if (joints_.value() > 0 && joints.size() > 2) {
      const int previous = joints_.value();
      joints.erase(joints.begin() + (previous - 1));
      show_record();
      joints_.value(std::min(previous, int(joints.size())));
      sync_joint_button();
    }
  }
  void change_binding() {
    auto &entry = record();
    if (kind_ == Kind::Chain) {
      const auto head = entry.at("joints").front().at("node").get<size_t>();
      const auto used = used_nodes(selected());
      const auto node = pick_node("Choose the spring center", [&](size_t i) {
        if (!vrm_spring_ancestor(asset_.nodes, i, head)) return false;
        for (auto node = int(i); node >= 0; node = asset_.nodes[node].parent)
          if (used[node]) return false;
        return true;
      }, true);
      if (!node) return;
      if (*node == asset_.nodes.size()) entry.erase("center");
      else entry["center"] = *node;
    } else {
      const auto node = pick_node("Choose collider attachment", [](size_t) { return true; });
      if (!node) return;
      entry["node"] = *node;
    }
    refresh_records(selected());
  }
  void change_links() {
    auto &entry = record();
    const bool chain = kind_ == Kind::Chain;
    const auto key = chain ? "colliderGroups" : "colliders";
    auto result = Json::array();
    if (entry.contains(key))
      for (auto i : entry.at(key))
        if (links_.checked(i.get<int>() + 1)) result.push_back(std::move(i));
    for (int line = 1; line <= links_.nitems(); ++line) {
      const auto id = Json(line - 1);
      if (links_.checked(line) && std::ranges::find(result, id) == result.end()) result.push_back(id);
    }
    if (result.empty() && !chain) {
      show_links();
      message("A collider group must contain at least one collider.");
      return;
    }
    if (result.empty()) entry.erase(key);
    else entry[key] = std::move(result);
    message("");
  }

  Json draft_;
  const ImportedAsset &asset_;
  int row_, split_, detail_x_, detail_w_;
  Kind kind_ = Kind::Chain;
  bool accepted_ = false;
  Fl_Choice type_;
  Fl_Hold_Browser records_;
  Fl_Button add_, remove_;
  Fl_Input name_;
  Fl_Hold_Browser joints_;
  Fl_Button add_joint_, remove_joint_;
  Fl_Check_Browser links_;
  Fl_Button bind_;
  Fl_Box info_, error_;
  Fl_Button cancel_, apply_;
};
}

std::optional<Json> vrm_spring_structure_dialog(const Json &original, const ImportedAsset &asset) {
  int x, y, width, height;
  Fl::screen_work_area(x, y, width, height);
  const int row = std::min(std::max(34, dx::size + 16), std::max(26, (height - 72) / 14));
  StructureDialog dialog(std::min(std::max(780, dx::size * 42), width - 24), row, original, asset);
  return dialog.run();
}
}
