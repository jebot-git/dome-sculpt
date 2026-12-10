// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/scene-file.hpp"
#include "dome/emission-native.hpp"
#include "dome/native-authoring.hpp"
#include "io.hpp"
#include "named-output-directory.hpp"
#include "native-read-scope.hpp"
#include "native-scene-write.hpp"
#include <algorithm>
#include <array>
#include <cerrno>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <streambuf>
#include <sys/stat.h>
#include <utility>
namespace dome {
namespace {
SceneFileIdentity identity(const struct stat &metadata) {
  if (!S_ISREG(metadata.st_mode) || metadata.st_size < 0)
    throw std::runtime_error("Choose a regular project file");
  return {uint64_t(metadata.st_dev), uint64_t(metadata.st_ino), uint64_t(metadata.st_size),
          metadata.st_mtim.tv_sec, metadata.st_mtim.tv_nsec, metadata.st_ctim.tv_sec, metadata.st_ctim.tv_nsec};
}

SceneFileIdentity identity(int fd) {
  struct stat metadata{};
  if (::fstat(fd, &metadata)) throw std::runtime_error("Cannot inspect project file");
  return identity(metadata);
}

template<class Write>
class SceneOutputBuffer final : public std::streambuf {
  const Write &write_;
  size_t limit_;
  bool checksum_;
  std::array<char,65536> storage_;
  detail::NativeSceneWriteResult result_;

  size_t buffered() const { return size_t(pptr()-pbase()); }
  void reset() {
    setp(storage_.data(),storage_.data()+std::min(storage_.size(),limit_-result_.bytes));
  }
  void emit(const char *data,size_t count) {
    const std::span bytes(reinterpret_cast<const uint8_t *>(data),count);
    write_(bytes);
    result_.bytes+=count;
    if(checksum_)result_.checksum=detail::extend_scene_checksum(result_.checksum,bytes);
  }
  void flush_pending() {
    if(const auto count=buffered())emit(pbase(),count);
    reset();
  }

  int_type overflow(int_type next) override {
    flush_pending();
    if(!traits_type::eq_int_type(next,traits_type::eof())) {
      if(pptr()==epptr())throw std::length_error("Scene exceeds file size limit");
      *pptr()=traits_type::to_char_type(next);
      pbump(1);
    }
    return traits_type::not_eof(next);
  }
  std::streamsize xsputn(const char *data,std::streamsize length) override {
    if(length<=0)return 0;
    const auto count=size_t(length);
    if(count>limit_-result_.bytes-buffered())
      throw std::length_error("Scene exceeds file size limit");
    if(count>size_t(epptr()-pptr()))flush_pending();
    if(count>=storage_.size()) {
      emit(data,count);
      reset();
    } else {
      std::copy_n(data,count,pptr());
      pbump(int(count));
    }
    return length;
  }
  int sync() override {
    flush_pending();
    return 0;
  }

public:
  SceneOutputBuffer(const Write &write,size_t limit,bool checksum)
      :write_(write),limit_(limit),checksum_(checksum) { reset(); }
  detail::NativeSceneWriteResult result() const { return result_; }
};
} // namespace

namespace {
detail::NativeSceneWriteResult write_scene(
    const Scene &scene, const std::filesystem::path &path, size_t limit, bool checksum,
    const AtomicWriteOptions &options) {
  const auto encoded=scene.encode();
  detail::NativeSceneWriteResult result;
  detail::atomic_write_generated(path,options,[&](const auto &write) {
    SceneOutputBuffer buffer(write,limit,checksum);
    std::ostream output(&buffer);
    output.exceptions(std::ios::badbit|std::ios::failbit);
    nlohmann::json::to_cbor(encoded,output);
    output.flush();
    result=buffer.result();
  });
  return result;
}
SceneDirectoryIdentity directory_identity(const struct stat &metadata) {
  if (!S_ISDIR(metadata.st_mode)) throw std::runtime_error("Choose a project folder");
  return {uint64_t(metadata.st_dev), uint64_t(metadata.st_ino)};
}
} // namespace

detail::NativeSceneWriteResult detail::write_native_scene(
    const Scene &scene,const std::filesystem::path &path,size_t limit,bool checksum) {
  return write_scene(scene, path, limit, checksum, {});
}

SceneDirectoryIdentity scene_directory_identity(const std::filesystem::path &path) {
  struct stat metadata{};
  if (::lstat(path.c_str(), &metadata)) throw std::runtime_error("Cannot inspect the project folder");
  return directory_identity(metadata);
}

detail::NamedOutputDirectory::NamedOutputDirectory(const std::filesystem::path &path, SceneDirectoryIdentity expected)
    : path_(path), identity_(expected), fd_(open(path_.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)) {
  struct stat metadata{};
  if (fd_ >= 0 && !fstat(fd_, &metadata) && directory_identity(metadata) == expected) return;
  if (fd_ >= 0) close(fd_);
  throw std::runtime_error("Output folder changed. Refresh the folder and try again.");
}

detail::NamedOutputDirectory::~NamedOutputDirectory() { close(fd_); }

void detail::NamedOutputDirectory::verify() const {
  struct stat metadata{};
  if (lstat(path_.c_str(), &metadata) || !S_ISDIR(metadata.st_mode) || directory_identity(metadata) != identity_)
    throw std::runtime_error("Output folder changed. Refresh the folder and try again.");
}

void save_new_scene_file(const Scene &scene, const std::filesystem::path &path, SceneDirectoryIdentity expected) {
  const detail::NamedOutputDirectory folder(path.parent_path(), expected);
  (void)write_scene(scene, path, detail::maximum_native_scene_bytes, false,
                    {.before_commit = [&] { folder.verify(); }, .create_in_directory = folder.fd()});
  folder.verify();
}

void Scene::save(const std::filesystem::path &path) const {
  (void)detail::write_native_scene(*this,path,detail::maximum_native_scene_bytes,false);
}

std::optional<SceneFileIdentity> save_scene_file_with_identity(const Scene &scene, const std::filesystem::path &path) {
  std::optional<struct stat> metadata;
  AtomicWriteOptions options;
  options.committed_file = &metadata;
  (void)write_scene(scene, path, detail::maximum_native_scene_bytes, false, options);
  if (!metadata) return std::nullopt;
  return identity(*metadata);
}

SceneFileIdentity scene_file_identity(const std::filesystem::path &path) {
  struct stat metadata{};
  if (::stat(path.c_str(), &metadata)) throw std::runtime_error("Cannot inspect project file");
  return identity(metadata);
}

namespace {
LoadedSceneFile read_scene_file(const std::filesystem::path &path, const SceneFileIdentity *expected,
                                const std::function<bool()> &cancelled) {
  detail::NativeReadScope native_read(cancelled);
  constexpr size_t limit=detail::maximum_native_scene_bytes;
  auto check = [&] {
    if (cancelled && cancelled())
      throw std::runtime_error("Project loading cancelled");
  };
  check();
  struct OpenProject {
    int fd;
    ~OpenProject() { if (fd >= 0) ::close(fd); }
  } input{::open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK)};
  if (input.fd < 0) throw std::runtime_error("Cannot open project file");
  const auto captured = identity(input.fd);
  if (expected && captured != *expected)
    throw std::runtime_error("Project file changed. Refresh the folder before opening it.");
  if (captured.bytes > limit)
    throw std::length_error("Scene exceeds file size limit");
  std::vector<uint8_t> bytes;
  bytes.reserve(size_t(captured.bytes));
  std::array<uint8_t, 65536> chunk;
  for (;;) {
    check();
    const auto count = ::read(input.fd, chunk.data(), chunk.size());
    if (count < 0 && errno == EINTR) continue;
    if (count < 0) throw std::runtime_error("Cannot read project file");
    if (!count) break;
    if (uint64_t(count) > captured.bytes - bytes.size())
      throw std::runtime_error("Project file changed while reading");
    bytes.insert(bytes.end(), chunk.data(), chunk.data() + count);
  }
  if (bytes.size() != captured.bytes || identity(input.fd) != captured)
    throw std::runtime_error("Project file changed while reading");
  check();
  if (bytes.size() >= 4 && bytes[0] == 'g' && bytes[1] == 'l' &&
      bytes[2] == 'T' && bytes[3] == 'F') {
    if (expected) throw std::invalid_argument("Choose a native Dome Sculpt project (.dsculpt)");
    NativeEmissionReadLimits limits;
    limits.cancelled = cancelled;
    auto native = extract_native_emission(bytes, limits);
    check();
    if (!native) {
      NativeAuthoringReadLimits authoring;
      authoring.cancelled = cancelled;
      native = extract_native_authoring(bytes, authoring);
      check();
    }
    if (!native)
      throw std::invalid_argument(
          "This model has no editable Dome Sculpt project; use Import mesh");
    return {std::move(*native), SceneFileKind::AuthoringPackage};
  }
  auto json = nlohmann::json::from_cbor(bytes);
  check();
  auto scene = Scene::decode(json);
  check();
  if (expected && scene_file_identity(path) != *expected)
    throw std::runtime_error("Project file changed. Refresh the folder before opening it.");
  return {std::move(scene), SceneFileKind::Project};
}
} // namespace

LoadedSceneFile load_scene_file(const std::filesystem::path &path, const std::function<bool()> &cancelled) {
  return read_scene_file(path, nullptr, cancelled);
}

LoadedSceneFile load_scene_file(const std::filesystem::path &path, const SceneFileIdentity &expected,
                               const std::function<bool()> &cancelled) {
  return read_scene_file(path, &expected, cancelled);
}
} // namespace dome
