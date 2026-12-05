// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm-meta-edit.hpp"
#include "dome/import-image.hpp"
#include "dome/material-bindings.hpp"
#include "dome/scene.hpp"
#include "native-read-scope.hpp"
#include "source-rest-graph.hpp"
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
constexpr std::string_view legacy_editable[] = {"title", "version", "author", "contactInformation", "reference", "texture",
    "allowedUserName", "violentUssageName", "sexualUssageName", "commercialUssageName", "otherPermissionUrl",
    "licenseName", "otherLicenseUrl"};
constexpr std::string_view modern_editable[] = {"name", "version", "authors", "copyrightInformation",
    "contactInformation", "references", "thirdPartyLicenses", "thumbnailImage", "licenseUrl",
    "otherLicenseUrl", "avatarPermission", "allowExcessivelyViolentUsage", "allowExcessivelySexualUsage",
    "commercialUsage", "allowPoliticalOrReligiousUsage", "allowAntisocialOrHateUsage", "creditNotation",
    "allowRedistribution", "modification"};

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
                                          const std::function<bool()> &cancelled) {
  const auto &base = original(model);
  stop(cancelled);
  if (!imported_thumbnail && value == base) return {};
  const auto &asset = *model->asset;
  const bool legacy = asset.avatar_version == ImportedAvatarVersion::Vrm0;
  const auto editable = legacy ? std::span<const std::string_view>(legacy_editable)
                               : std::span<const std::string_view>(modern_editable);
  if (legacy) validate_vrm0_meta(value, asset.textures.size(), cancelled);
  else validate_vrm1_meta(value, asset.images.size(), cancelled);
  for (const auto &[before, after] : {std::pair{&base, &value}, std::pair{&value, &base}}) {
    for (const auto &[key, field] : before->items()) {
      stop(cancelled);
      if (std::ranges::find(editable, std::string_view(key)) != std::end(editable)) continue;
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
      (!base.contains(thumbnail_key) || *thumbnail != base.at(thumbnail_key))) {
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

void validate_vrm_meta(const J &meta, const ImportedAsset &asset) {
  if (asset.avatar_version == ImportedAvatarVersion::Vrm0) validate_vrm0_meta(meta, asset.textures.size());
  else validate_vrm1_meta(meta, asset.images.size());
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
  return std::make_shared<const CreatorSourceModel>(*appearance);
}

const J &effective_vrm_meta(const SceneGroup &group, const Model &model) {
  if (!group.vrm_meta) return original(model);
  if (!matches(group.vrm_meta->model, model)) throw std::invalid_argument("VRM metadata belongs to a different source instance");
  return group.vrm_meta->metadata;
}

void replace_vrm_meta(Scene &scene, uint64_t object, const J &value,
                       const std::function<bool()> &cancelled,
                       std::shared_ptr<const ImportedImage> thumbnail) {
  const auto instance = vrm_meta_edit_instance(scene, scene.object(object));
  auto edit = prepare(instance ? vrm_meta_source_model(scene, instance) : nullptr, value, std::move(thumbnail), cancelled);
  size_t total = 0;
  if (edit) count(total, *edit);
  for (const auto &group : scene.groups())
    if (group.id != instance && group.vrm_meta) count(total, *group.vrm_meta);
  stop(cancelled);
  scene.group(instance).vrm_meta = std::move(edit);
}

void validate_vrm_meta_edits(const Scene &scene) {
  size_t bytes = 0;
  for (const auto &group : scene.groups()) if (const auto &edit = group.vrm_meta) {
    if (!matches(edit->model, vrm_meta_source_model(scene, group.id)) || !edit->model->asset->vrm_meta)
      throw std::invalid_argument("VRM metadata edit lost its original instance authority");
    count(bytes, *edit);
  }
}

void prune_vrm_meta_edits(Scene &scene) {
  for (const auto &group : scene.groups())
    if (group.vrm_meta && !matches(group.vrm_meta->model, vrm_meta_source_model(scene, group.id)))
      scene.group(group.id).vrm_meta.reset();
}

J encode_vrm_meta_edits(const Scene &scene, J payload) {
  J edits = J::array();
  bool legacy = false, imported_thumbnail = false;
  for (const auto &group : scene.groups()) if (group.vrm_meta) {
    legacy |= group.vrm_meta->model->asset->avatar_version == ImportedAvatarVersion::Vrm0;
    edits.push_back({{"group", group.id}, {"metadata", group.vrm_meta->metadata}});
    if (const auto &thumbnail = group.vrm_meta->thumbnail) {
      imported_thumbnail = true;
      edits.back()["thumbnail"] = J::binary(thumbnail->bytes);
    }
  }
  if (edits.empty()) return payload;
  const auto version = imported_thumbnail ? vrm_thumbnail_scene_version :
                       legacy ? vrm_meta_scene_version : vrm1_meta_scene_version;
  return {{"format", "dome-sculpt"}, {"version", version},
          {"meta_edits", std::move(edits)}, {"payload", std::move(payload)}};
}

void decode_vrm_meta_edits(Scene &scene, const J &records, unsigned version) {
  if (!records.is_array() || records.empty() || records.size() > scene.groups().size())
    throw std::invalid_argument("VRM metadata edits need one record per imported instance");
  std::set<uint64_t> seen;
  size_t bytes = 0;
  bool legacy = false, imported_thumbnail = false;
  const auto cancelled = [] { NativeReadScope::check(); return false; };
  for (const auto &record : records) {
    NativeReadScope::check();
    const bool has_thumbnail = record.contains("thumbnail");
    if (!record.is_object() || record.size() != 2u + has_thumbnail ||
        !record.contains("group") || !record.at("group").is_number_unsigned() || !record.contains("metadata"))
      throw std::invalid_argument("Invalid native VRM metadata edit");
    const auto id = record.at("group").get<uint64_t>();
    if (!seen.insert(id).second) throw std::invalid_argument("Duplicate native VRM metadata edit");
    const auto model = vrm_meta_source_model(scene, id);
    legacy |= model && model->asset->avatar_version == ImportedAvatarVersion::Vrm0;
    if (legacy && version == vrm1_meta_scene_version)
      throw std::invalid_argument("Legacy metadata requires the current VRM metadata archive");
    std::shared_ptr<const ImportedImage> thumbnail;
    if (has_thumbnail) {
      const auto &encoded = record.at("thumbnail");
      if (version != vrm_thumbnail_scene_version || !encoded.is_binary() ||
          encoded.get_binary().has_subtype() || encoded.get_binary().size() > metadata_limit - bytes)
        throw std::invalid_argument("Invalid native VRM thumbnail");
      thumbnail = captured_thumbnail(encoded.get_binary());
      imported_thumbnail = true;
    }
    auto edit = prepare(model, record.at("metadata"), std::move(thumbnail), cancelled);
    if (!edit) throw std::invalid_argument("Native VRM metadata edit duplicates the source");
    count(bytes, *edit);
    scene.group(id).vrm_meta = std::move(edit);
  }
  if (!legacy && version == vrm_meta_scene_version)
    throw std::invalid_argument("Current VRM metadata archive requires a legacy edit");
  if (!imported_thumbnail && version == vrm_thumbnail_scene_version)
    throw std::invalid_argument("VRM thumbnail archive requires an imported thumbnail");
}
}
