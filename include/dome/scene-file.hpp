// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scene.hpp"
#include <optional>
namespace dome {
enum class SceneFileKind { Project, AuthoringPackage };
struct LoadedSceneFile {
  Scene scene;
  SceneFileKind kind = SceneFileKind::Project;
};
struct SceneFileIdentity {
  uint64_t device, inode, bytes;
  int64_t modified_seconds, modified_nanoseconds, changed_seconds, changed_nanoseconds;
  bool operator==(const SceneFileIdentity &) const = default;
};
struct SceneDirectoryIdentity {
  uint64_t device, inode;
  bool operator==(const SceneDirectoryIdentity &) const = default;
};
// Metadata probed on the file worker, without reading the scene.
SceneFileIdentity scene_file_identity(const std::filesystem::path &);
SceneDirectoryIdentity scene_directory_identity(const std::filesystem::path &);
std::optional<SceneFileIdentity> save_scene_file_with_identity(const Scene &, const std::filesystem::path &);
void save_new_scene_file(const Scene &, const std::filesystem::path &, SceneDirectoryIdentity);
// Worker-only bounded project loading. Authenticated interchange containers
// restore their exact native Scene, rather than becoming another raw source.
// A package is an unsaved project: its input path must not become the target
// of ordinary native CBOR Save.
LoadedSceneFile load_scene_file(const std::filesystem::path &,
                               const std::function<bool()> &cancelled = {});
// Open a previously chosen native project through the same file descriptor
// used to authenticate its identity.
LoadedSceneFile load_scene_file(const std::filesystem::path &, const SceneFileIdentity &,
                               const std::function<bool()> &cancelled);
} // namespace dome
