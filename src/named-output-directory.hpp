// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/scene-file.hpp"

namespace dome::detail {
// Worker-owned directory handle for publishing a new filename in a scanned folder.
class NamedOutputDirectory {
public:
  NamedOutputDirectory(const std::filesystem::path &, SceneDirectoryIdentity);
  ~NamedOutputDirectory();
  NamedOutputDirectory(const NamedOutputDirectory &) = delete;
  NamedOutputDirectory &operator=(const NamedOutputDirectory &) = delete;
  int fd() const { return fd_; }
  void verify() const;

private:
  std::filesystem::path path_;
  SceneDirectoryIdentity identity_;
  int fd_;
};
} // namespace dome::detail
