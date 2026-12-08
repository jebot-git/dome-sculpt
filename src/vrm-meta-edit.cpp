// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm-meta-edit.hpp"
#include "dome/import-image.hpp"
#include "dome/material-bindings.hpp"
#include "dome/scene.hpp"
#include "native-read-scope.hpp"
#include "source-rest-graph.hpp"
#include "vrm-meta-fields.hpp"
#include "vrm1-metadata.hpp"
#include "vrm1-spring-edit.hpp"
#include <algorithm>
#include <cerrno>
#include <fcntl.h>
#include <set>
#include <sys/stat.h>
#include <unistd.h>

namespace dome::detail {
namespace {
using J = nlohmann::json;
using Model = std::shared_ptr<const CreatorSourceModel>;
constexpr size_t metadata_limit = 16 * 1024 * 1024;

void stop(const std::function<bool()> &cancelled) {
  if (cancelled && cancelled()) throw std::runtime_error("VRM metadata edit cancelled");
}

std::string_view thumbnail_mime(std::span<const uint8_t> bytes) {
  constexpr std::array<uint8_t, 8> png{137, 80, 78, 71, 13, 10, 26, 10};
  if (bytes.size() >= png.size() && std::ranges::equal(png, bytes.first(png.size()))) return "image/png";
  if (bytes.size() >= 3 && bytes[0] == 0xff && bytes[1] == 0xd8 && bytes[2] == 0xff) return "image/jpeg";
  throw std::invalid_argument("A VRM thumbnail needs a PNG or JPEG image");
}

std::shared_ptr<const ImportedImage> captured_thumbnail(std::vector<uint8_t> bytes) {
  const auto mime = thumbnail_mime(bytes);
  return std::make_shared<const ImportedImage>(ImportedImage{"Avatar thumbnail", std::string(mime), {}, std::move(bytes)});
}

const J &original(const Model &model) {
  if (!model || !model->asset || !model->asset->vrm_meta)
    throw std::invalid_argument("Metadata authoring requires an original VRM instance");
  return *model->asset->vrm_meta;
}

const CreatorAppearance *creator_source(const Scene &scene, uint64_t instance) {
  if (!scene.group(instance).humanoid) return nullptr;
  const CreatorAppearance *source = nullptr;
  for (const auto &part : scene.objects()) {
    if (part.group != instance || !part.appearance) continue;
    const auto &appearance = *part.appearance;
    const auto &bindings = part.material_bindings;
    if (!bindings || !bindings->uv_origin || bindings->uv_origin->creator_kind != "vroid-shape" ||
        !appearance.asset || appearance.asset->avatar_version != ImportedAvatarVersion::Vrm0 ||
        !appearance.asset->vrm_meta || !appearance.original_bytes) return nullptr;
    if (source && (source->asset != appearance.asset || source->original_bytes != appearance.original_bytes)) return nullptr;
    source = &appearance;
  }
  return source;
}

bool matches(const Model &a, const Model &b) {
  return a && b && a->asset == b->asset && a->original_bytes == b->original_bytes;
}

std::shared_ptr<const VrmMetaEdit> prepare(const Model &model, const J &value,
                                          std::shared_ptr<const ImportedImage> imported_thumbnail,
                                          const std::function<bool()> &cancelled,
                                          bool creator_vrm1 = false) {
  const J creator_base = creator_vrm1 ? creator_vrm1_meta_defaults(original(model)) : J();
  const auto &base = creator_vrm1 ? creator_base : original(model);
  stop(cancelled);
  if (!creator_vrm1 && !imported_thumbnail && value == base) return {};
  const auto &asset = *model->asset;
  const bool legacy = !creator_vrm1 && asset.avatar_version == ImportedAvatarVersion::Vrm0;
  const auto editable = vrm_meta_fields(legacy);
  if (legacy) validate_vrm0_meta(value, asset.textures.size(), cancelled);
  else validate_vrm1_meta(value, asset.images.size(), cancelled);
  for (const auto &[before, after] : {std::pair{&base, &value}, std::pair{&value, &base}}) {
    for (const auto &[key, field] : before->items()) {
      stop(cancelled);
      if (std::ranges::find(editable, key, &VrmMetaField::key) != editable.end()) continue;
      if (!after->contains(key) || after->at(key) != field)
        throw std::invalid_argument("Original VRM metadata extensions and unrecognized fields must be retained");
    }
  }
  if (!legacy && value.at("licenseUrl") != base.at("licenseUrl") && value.at("licenseUrl") != vrm1_public_license_url)
    throw std::invalid_argument("The VRM 1.0 license URL must be https://vrm.dev/licenses/1.0/");
  const auto *thumbnail_key = legacy ? "texture" : "thumbnailImage";
  const auto thumbnail = value.find(thumbnail_key);
  const auto bytes = value.dump().size();
  const auto image_bytes = imported_thumbnail ? imported_thumbnail->bytes.size() : 0;
  if (bytes > metadata_limit || image_bytes > metadata_limit - bytes)
    throw std::length_error("VRM metadata and thumbnails exceed the scene budget");
  if (imported_thumbnail) {
    if (thumbnail != value.end())
      throw std::invalid_argument("Imported and original VRM thumbnail selections are mutually exclusive");
    if (thumbnail_mime(imported_thumbnail->bytes) != imported_thumbnail->mime_type)
      throw std::invalid_argument("Imported VRM thumbnail encoding differs from its content");
    const auto dimensions = imported_image_dimensions(*imported_thumbnail, 64 * 1024 * 1024);
    if (!legacy && dimensions[0] != dimensions[1])
      throw std::invalid_argument("A VRM 1.0 thumbnail must be square");
    (void)decode_import_image(*imported_thumbnail, 64 * 1024 * 1024, cancelled);
  } else if (thumbnail != value.end() && *thumbnail != -1 &&
      (creator_vrm1 || !base.contains(thumbnail_key) || *thumbnail != base.at(thumbnail_key))) {
    const auto id = thumbnail->get<size_t>();
    const auto image_id = legacy ? asset.textures.at(id).image : int(id);
    if (image_id < 0 || size_t(image_id) >= asset.images.size())
      throw std::invalid_argument("The selected VRM thumbnail has no embedded source image");
    const auto &image = asset.images.at(size_t(image_id));
    if (image.mime_type != "image/png" && image.mime_type != "image/jpeg")
      throw std::invalid_argument("A VRM thumbnail needs an embedded PNG or JPEG");
    const auto decoded = decode_import_image(image, 64 * 1024 * 1024, cancelled);
    if (!legacy && decoded.width != decoded.height) throw std::invalid_argument("A VRM 1.0 thumbnail must be square");
  }
  stop(cancelled);
  return std::make_shared<const VrmMetaEdit>(VrmMetaEdit{model, value, std::move(imported_thumbnail), bytes + image_bytes});
}

void count(size_t &total, const VrmMetaEdit &edit) {
  if (edit.metadata_bytes > metadata_limit - total) throw std::length_error("VRM metadata exceeds the scene budget");
  total += edit.metadata_bytes;
}

void assign(Scene &scene, uint64_t instance, bool modern, std::shared_ptr<const VrmMetaEdit> edit,
            const std::function<bool()> &cancelled) {
  size_t total = 0;
  if (edit) count(total, *edit);
  for (const auto &group : scene.groups()) {
    if (group.vrm_meta && (group.id != instance || modern)) count(total, *group.vrm_meta);
    if (group.creator_vrm1_meta && (group.id != instance || !modern)) count(total, *group.creator_vrm1_meta);
  }
  stop(cancelled);
  auto &group = scene.group(instance);
  (modern ? group.creator_vrm1_meta : group.vrm_meta) = std::move(edit);
}
}

std::shared_ptr<const ImportedImage> load_vrm_thumbnail(const std::filesystem::path &path,
                                                       const std::function<bool()> &cancelled) {
  stop(cancelled);
  const int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK);
  if (fd < 0) throw std::runtime_error("Cannot open VRM thumbnail");
  struct Close {
    int fd;
    ~Close() { close(fd); }
  } close_file{fd};
  struct stat before{}, after{};
  if (fstat(fd, &before) || !S_ISREG(before.st_mode) || before.st_size <= 0 ||
      uint64_t(before.st_size) > metadata_limit)
    throw std::invalid_argument("Choose a regular PNG or JPEG thumbnail within the 16 MiB scene budget");
  std::vector<uint8_t> bytes(size_t(before.st_size));
  for (size_t read_bytes = 0; read_bytes < bytes.size();) {
    stop(cancelled);
    const auto count = read(fd, bytes.data() + read_bytes, std::min<size_t>(65536, bytes.size() - read_bytes));
    if (count < 0 && errno == EINTR) continue;
    if (count <= 0) throw std::runtime_error("VRM thumbnail changed or could not be read");
    read_bytes += size_t(count);
  }
  if (fstat(fd, &after) || after.st_size != before.st_size ||
      after.st_mtim.tv_sec != before.st_mtim.tv_sec || after.st_mtim.tv_nsec != before.st_mtim.tv_nsec ||
      after.st_ctim.tv_sec != before.st_ctim.tv_sec || after.st_ctim.tv_nsec != before.st_ctim.tv_nsec)
    throw std::runtime_error("VRM thumbnail changed while loading");
  stop(cancelled);
  return captured_thumbnail(std::move(bytes));
}

void validate_vrm_meta(const J &meta, const ImportedAsset &asset, bool creator_vrm1) {
  if (!creator_vrm1 && asset.avatar_version == ImportedAvatarVersion::Vrm0) validate_vrm0_meta(meta, asset.textures.size());
  else validate_vrm1_meta(meta, asset.images.size());
}

const CreatorAppearance *vrm_creator_source(const Scene &scene, uint64_t instance) {
  return std::ranges::find(scene.groups(), instance, &SceneGroup::id) == scene.groups().end()
      ? nullptr : creator_source(scene, instance);
}

bool can_edit_creator_vrm1_meta(const Scene &scene, const SculptObject &object) {
  return object.visible && !object.locked && object.mesh_active && object.group &&
         creator_source(scene, object.group);
}

uint64_t vrm_meta_edit_instance(const Scene &scene, const SculptObject &object) {
  if (!object.visible || object.locked || !object.mesh_active) return 0;
  const auto id = vrm_spring_edit_instance(scene, object);
  if (id) {
    const auto source = source_rest_identity(scene, object);
    return source && source->model->asset->vrm_meta ? id : 0;
  }
  const auto &bindings = object.material_bindings;
  if (!object.group || !bindings || !bindings->uv_origin || bindings->uv_origin->creator_kind.empty()) return 0;
  return creator_source(scene, object.group) ? object.group : 0;
}

Model vrm_meta_source_model(const Scene &scene, uint64_t instance) {
  if (auto model = vrm_source_instance_model(scene, instance)) return model;
  const auto found = std::ranges::find(scene.groups(), instance, &SceneGroup::id);
  if (found == scene.groups().end()) return {};
  const auto *appearance = creator_source(scene, instance);
  if (!appearance) return {};
  if (const auto &edit = found->vrm_meta; edit && edit->model && edit->model->asset == appearance->asset &&
      edit->model->original_bytes == appearance->original_bytes) return edit->model;
  if (const auto &edit = found->creator_vrm1_meta; edit && edit->model && edit->model->asset == appearance->asset &&
      edit->model->original_bytes == appearance->original_bytes) return edit->model;
  return std::make_shared<const CreatorSourceModel>(*appearance);
}

const J &effective_vrm_meta(const SceneGroup &group, const Model &model) {
  if (!group.vrm_meta) return original(model);
  if (!matches(group.vrm_meta->model, model)) throw std::invalid_argument("VRM metadata belongs to a different source instance");
  return group.vrm_meta->metadata;
}

J creator_vrm1_meta_defaults(const J &source) {
  const bool cc0 = source.at("licenseName") == "CC0";
  J meta{{"name", source.at("title")}, {"authors", J::array({source.at("author")})},
         {"licenseUrl", vrm1_public_license_url}, {"creditNotation", cc0 ? "unnecessary" : "required"},
         {"allowRedistribution", cc0}, {"modification", cc0 ? "allowModificationRedistribution" : "prohibited"}};
  if (cc0) meta["otherLicenseUrl"] = "https://creativecommons.org/publicdomain/zero/1.0/";
  else if (source.contains("otherLicenseUrl") && source.at("otherLicenseUrl") != "")
    meta["otherLicenseUrl"] = source.at("otherLicenseUrl");
  for (const auto *key : {"version", "contactInformation"})
    if (source.contains(key) && source.at(key) != "") meta[key] = source.at(key);
  if (source.contains("reference") && source.at("reference") != "")
    meta["references"] = J::array({source.at("reference")});
  const auto user = source.value("allowedUserName", "OnlyAuthor");
  meta["avatarPermission"] = user == "Everyone" ? "everyone" :
      user == "ExplicitlyLicensedPerson" ? "onlySeparatelyLicensedPerson" : "onlyAuthor";
  meta["commercialUsage"] = source.value("commercialUssageName", "Disallow") == "Allow" ? "corporation" : "personalNonProfit";
  if (source.contains("violentUssageName"))
    meta["allowExcessivelyViolentUsage"] = source.at("violentUssageName") == "Allow";
  if (source.contains("sexualUssageName"))
    meta["allowExcessivelySexualUsage"] = source.at("sexualUssageName") == "Allow";
  return meta;
}

VrmMetaSource vrm_meta_editor_source(const Scene &scene, const SculptObject &object, bool creator_vrm1) {
  const auto instance = creator_vrm1 ? (can_edit_creator_vrm1_meta(scene, object) ? object.group : 0)
                                     : vrm_meta_edit_instance(scene, object);
  const auto model = instance ? vrm_meta_source_model(scene, instance) : nullptr;
  if (!model) throw std::invalid_argument("Select an editable avatar with the requested metadata format");
  const auto &group = scene.group(instance);
  const auto &source = effective_vrm_meta(group, model);
  const auto base = model->asset->vrm_meta;
  const auto legacy_thumbnail = group.vrm_meta ? group.vrm_meta->thumbnail : nullptr;
  if (!creator_vrm1) {
    const auto value = group.vrm_meta ? std::shared_ptr<const J>(group.vrm_meta, &source) : base;
    return {model, value, base, legacy_thumbnail, {}, model->asset->avatar_version == ImportedAvatarVersion::Vrm0};
  }
  auto defaults = creator_vrm1_meta_defaults(source);
  if (const auto texture = source.value("texture", -1); texture >= 0) {
    const auto image = model->asset->textures.at(size_t(texture)).image;
    if (image >= 0) defaults["thumbnailImage"] = image;
  }
  auto restore = std::make_shared<const J>(std::move(defaults));
  if (const auto &modern = group.creator_vrm1_meta) {
    if (!matches(modern->model, model)) throw std::invalid_argument("Creator VRM 1.0 metadata belongs to a different source");
    return {model, std::shared_ptr<const J>(modern, &modern->metadata), restore, modern->thumbnail, legacy_thumbnail, false};
  }
  return {model, restore, restore, legacy_thumbnail, legacy_thumbnail, false};
}

void replace_vrm_meta(Scene &scene, uint64_t object, const J &value,
                       const std::function<bool()> &cancelled,
                       std::shared_ptr<const ImportedImage> thumbnail) {
  const auto instance = vrm_meta_edit_instance(scene, scene.object(object));
  auto edit = prepare(instance ? vrm_meta_source_model(scene, instance) : nullptr, value, std::move(thumbnail), cancelled);
  assign(scene, instance, false, std::move(edit), cancelled);
}

void replace_creator_vrm1_meta(Scene &scene, uint64_t object, const J *value,
                               const std::function<bool()> &cancelled,
                               std::shared_ptr<const ImportedImage> thumbnail) {
  const auto &active = scene.object(object);
  if (!can_edit_creator_vrm1_meta(scene, active))
    throw std::invalid_argument("Creator VRM 1.0 metadata requires a native VRoid avatar");
  const auto instance = active.group;
  auto edit = value ? prepare(vrm_meta_source_model(scene, instance), *value, std::move(thumbnail), cancelled, true)
                    : nullptr;
  assign(scene, instance, true, std::move(edit), cancelled);
}

void validate_vrm_meta_edits(const Scene &scene) {
  size_t bytes = 0;
  for (const auto &group : scene.groups()) {
    if (!group.vrm_meta && !group.creator_vrm1_meta) continue;
    const auto model = vrm_meta_source_model(scene, group.id);
    if (group.creator_vrm1_meta && !creator_source(scene, group.id))
      throw std::invalid_argument("Creator VRM 1.0 metadata lost its native avatar authority");
    for (const auto *edit : {group.vrm_meta.get(), group.creator_vrm1_meta.get()}) if (edit) {
      if (!matches(edit->model, model) || !edit->model->asset->vrm_meta)
        throw std::invalid_argument("VRM metadata edit lost its original instance authority");
      count(bytes, *edit);
    }
  }
}

void prune_vrm_meta_edits(Scene &scene) {
  for (const auto &group : scene.groups()) {
    if (!group.vrm_meta && !group.creator_vrm1_meta) continue;
    const auto model = vrm_meta_source_model(scene, group.id);
    if (group.vrm_meta && !matches(group.vrm_meta->model, model))
      scene.group(group.id).vrm_meta.reset();
    if (group.creator_vrm1_meta && (!creator_source(scene, group.id) || !matches(group.creator_vrm1_meta->model, model)))
      scene.group(group.id).creator_vrm1_meta.reset();
  }
}

J encode_vrm_meta_edits(const Scene &scene, J payload) {
  J edits = J::array();
  bool legacy = false, imported_thumbnail = false, modern_creator = false;
  for (const auto &group : scene.groups()) {
    for (const bool modern : {false, true}) {
      const auto &edit = modern ? group.creator_vrm1_meta : group.vrm_meta;
      if (!edit) continue;
      modern_creator |= modern;
      legacy |= !modern && edit->model->asset->avatar_version == ImportedAvatarVersion::Vrm0;
      edits.push_back({{"group", group.id}, {"metadata", edit->metadata}});
      if (modern) edits.back()["creator_vrm1"] = true;
      if (const auto &thumbnail = edit->thumbnail) {
        imported_thumbnail = true;
        edits.back()["thumbnail"] = J::binary(thumbnail->bytes);
      }
    }
  }
  if (edits.empty()) return payload;
  const auto version = modern_creator ? creator_vrm1_meta_scene_version :
                       imported_thumbnail ? vrm_thumbnail_scene_version :
                       legacy ? vrm_meta_scene_version : vrm1_meta_scene_version;
  return {{"format", "dome-sculpt"}, {"version", version},
          {"meta_edits", std::move(edits)}, {"payload", std::move(payload)}};
}

void decode_vrm_meta_edits(Scene &scene, const J &records, unsigned version) {
  const bool supports_creator = version == creator_vrm1_meta_scene_version;
  if (!records.is_array() || records.empty() ||
      records.size() > scene.groups().size() * (supports_creator ? 2 : 1))
    throw std::invalid_argument("VRM metadata edits need one record per instance and format");
  std::set<std::pair<uint64_t, bool>> seen;
  size_t bytes = 0;
  bool legacy = false, imported_thumbnail = false, modern_creator = false;
  const auto cancelled = [] { NativeReadScope::check(); return false; };
  for (const auto &record : records) {
    NativeReadScope::check();
    const bool has_thumbnail = record.contains("thumbnail");
    const bool modern = record.contains("creator_vrm1");
    if (!record.is_object() || record.size() != 2u + has_thumbnail + modern ||
        !record.contains("group") || !record.at("group").is_number_unsigned() || !record.contains("metadata"))
      throw std::invalid_argument("Invalid native VRM metadata edit");
    const auto id = record.at("group").get<uint64_t>();
    if (!seen.emplace(id, modern).second) throw std::invalid_argument("Duplicate native VRM metadata edit");
    const auto model = vrm_meta_source_model(scene, id);
    if (modern && (!supports_creator || record.at("creator_vrm1") != true || !model || !creator_source(scene, id)))
      throw std::invalid_argument("Invalid native creator VRM 1.0 metadata owner");
    modern_creator |= modern;
    legacy |= !modern && model && model->asset->avatar_version == ImportedAvatarVersion::Vrm0;
    if (legacy && version == vrm1_meta_scene_version)
      throw std::invalid_argument("Legacy metadata requires the current VRM metadata archive");
    std::shared_ptr<const ImportedImage> thumbnail;
    if (has_thumbnail) {
      const auto &encoded = record.at("thumbnail");
      if ((version != vrm_thumbnail_scene_version && !supports_creator) || !encoded.is_binary() ||
          encoded.get_binary().has_subtype() || encoded.get_binary().size() > metadata_limit - bytes)
        throw std::invalid_argument("Invalid native VRM thumbnail");
      thumbnail = captured_thumbnail(encoded.get_binary());
      imported_thumbnail = true;
    }
    auto edit = prepare(model, record.at("metadata"), std::move(thumbnail), cancelled, modern);
    if (!edit) throw std::invalid_argument("Native VRM metadata edit duplicates the source");
    count(bytes, *edit);
    auto &group = scene.group(id);
    (modern ? group.creator_vrm1_meta : group.vrm_meta) = std::move(edit);
  }
  if (!legacy && version == vrm_meta_scene_version)
    throw std::invalid_argument("Current VRM metadata archive requires a legacy edit");
  if (!imported_thumbnail && version == vrm_thumbnail_scene_version)
    throw std::invalid_argument("VRM thumbnail archive requires an imported thumbnail");
  if (supports_creator && !modern_creator)
    throw std::invalid_argument("Creator VRM 1.0 archive requires a creator metadata edit");
}
}
