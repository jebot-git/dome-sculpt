// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-meta-edit.hpp"
#include "dome/import-image.hpp"
#include "dome/scene.hpp"
#include "native-read-scope.hpp"
#include "vrm1-metadata.hpp"
#include "vrm1-spring-edit.hpp"
#include <algorithm>
#include <set>

namespace dome::detail {
namespace {
using J = nlohmann::json;
using Model = std::shared_ptr<const CreatorSourceModel>;
constexpr size_t metadata_limit = 16 * 1024 * 1024;
constexpr std::string_view editable[] = {"name", "version", "authors", "copyrightInformation",
    "contactInformation", "references", "thirdPartyLicenses", "thumbnailImage", "licenseUrl",
    "otherLicenseUrl", "avatarPermission", "allowExcessivelyViolentUsage", "allowExcessivelySexualUsage",
    "commercialUsage", "allowPoliticalOrReligiousUsage", "allowAntisocialOrHateUsage", "creditNotation",
    "allowRedistribution", "modification"};

void stop(const std::function<bool()> &cancelled) {
  if (cancelled && cancelled()) throw std::runtime_error("VRM metadata edit cancelled");
}

const J &original(const Model &model) {
  if (!model || !model->asset || !model->asset->vrm1_meta)
    throw std::invalid_argument("Metadata authoring requires an original VRM 1.0 instance");
  return *model->asset->vrm1_meta;
}

std::shared_ptr<const Vrm1MetaEdit> prepare(const Model &model, const J &value,
                                          const std::function<bool()> &cancelled) {
  const auto &base = original(model);
  stop(cancelled);
  if (value == base) return {};
  validate_vrm1_meta(value, model->asset->images.size(), cancelled);
  for (const auto &[before, after] : {std::pair{&base, &value}, std::pair{&value, &base}}) {
    for (const auto &[key, field] : before->items()) {
      stop(cancelled);
      if (std::ranges::find(editable, std::string_view(key)) != std::end(editable)) continue;
      if (!after->contains(key) || after->at(key) != field)
        throw std::invalid_argument("Original VRM metadata extensions and unrecognized fields must be retained");
    }
  }
  if (value.at("licenseUrl") != base.at("licenseUrl") && value.at("licenseUrl") != vrm1_public_license_url)
    throw std::invalid_argument("The VRM 1.0 license URL must be https://vrm.dev/licenses/1.0/");
  const auto thumbnail = value.find("thumbnailImage");
  if (thumbnail != value.end() && (!base.contains("thumbnailImage") || *thumbnail != base.at("thumbnailImage"))) {
    const auto &image = model->asset->images.at(thumbnail->get<size_t>());
    if (image.mime_type != "image/png" && image.mime_type != "image/jpeg")
      throw std::invalid_argument("A VRM 1.0 thumbnail needs an embedded PNG or JPEG");
    const auto decoded = decode_import_image(image, 64 * 1024 * 1024, cancelled);
    if (decoded.width != decoded.height) throw std::invalid_argument("A VRM 1.0 thumbnail must be square");
  }
  const auto bytes = value.dump().size();
  if (bytes > metadata_limit) throw std::length_error("VRM metadata exceeds the scene budget");
  stop(cancelled);
  return std::make_shared<const Vrm1MetaEdit>(Vrm1MetaEdit{model, value, bytes});
}

void count(size_t &total, const Vrm1MetaEdit &edit) {
  if (edit.metadata_bytes > metadata_limit - total) throw std::length_error("VRM metadata exceeds the scene budget");
  total += edit.metadata_bytes;
}
}

const J &effective_vrm1_meta(const SceneGroup &group, const Model &model) {
  if (!group.vrm1_meta) return original(model);
  if (group.vrm1_meta->model != model) throw std::invalid_argument("VRM metadata belongs to a different source instance");
  return group.vrm1_meta->metadata;
}

void replace_vrm1_meta(Scene &scene, uint64_t object, const J &value,
                       const std::function<bool()> &cancelled) {
  const auto instance = vrm1_spring_edit_instance(scene, scene.object(object));
  auto edit = prepare(instance ? vrm_source_instance_model(scene, instance) : nullptr, value, cancelled);
  size_t total = 0;
  if (edit) count(total, *edit);
  for (const auto &group : scene.groups())
    if (group.id != instance && group.vrm1_meta) count(total, *group.vrm1_meta);
  stop(cancelled);
  scene.group(instance).vrm1_meta = std::move(edit);
}

void validate_vrm1_meta_edits(const Scene &scene) {
  size_t bytes = 0;
  for (const auto &group : scene.groups()) if (const auto &edit = group.vrm1_meta) {
    if (!edit->model || edit->model != vrm_source_instance_model(scene, group.id) || !edit->model->asset->vrm1_meta)
      throw std::invalid_argument("VRM metadata edit lost its original instance authority");
    count(bytes, *edit);
  }
}

void prune_vrm1_meta_edits(Scene &scene) {
  for (const auto &group : scene.groups())
    if (group.vrm1_meta && group.vrm1_meta->model != vrm_source_instance_model(scene, group.id))
      scene.group(group.id).vrm1_meta.reset();
}

J encode_vrm1_meta_edits(const Scene &scene, J payload) {
  J edits = J::array();
  for (const auto &group : scene.groups()) if (group.vrm1_meta)
    edits.push_back({{"group", group.id}, {"metadata", group.vrm1_meta->metadata}});
  if (edits.empty()) return payload;
  return {{"format", "dome-sculpt"}, {"version", vrm1_meta_scene_version},
          {"meta_edits", std::move(edits)}, {"payload", std::move(payload)}};
}

void decode_vrm1_meta_edits(Scene &scene, const J &records) {
  if (!records.is_array() || records.empty() || records.size() > scene.groups().size())
    throw std::invalid_argument("VRM metadata edits need one record per imported instance");
  std::set<uint64_t> seen;
  size_t bytes = 0;
  const auto cancelled = [] { NativeReadScope::check(); return false; };
  for (const auto &record : records) {
    NativeReadScope::check();
    if (!record.is_object() || record.size() != 2 || !record.at("group").is_number_unsigned())
      throw std::invalid_argument("Invalid native VRM metadata edit");
    const auto id = record.at("group").get<uint64_t>();
    if (!seen.insert(id).second) throw std::invalid_argument("Duplicate native VRM metadata edit");
    auto edit = prepare(vrm_source_instance_model(scene, id), record.at("metadata"), cancelled);
    if (!edit) throw std::invalid_argument("Native VRM metadata edit duplicates the source");
    count(bytes, *edit);
    scene.group(id).vrm1_meta = std::move(edit);
  }
}
}
