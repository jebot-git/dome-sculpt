// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/affine.hpp"
#include "dome/mesh-processing.hpp"
#include "dome/texture-sets.hpp"
#include "retopo-surface.hpp"

namespace dome { struct PolygonRender; }

namespace dome::detail {

class RetopoTransferBudget {
public:
  explicit RetopoTransferBudget(const std::function<bool()> &cancelled,size_t work=500'000'000,
                                size_t bytes=256*1024*1024)
      : cancelled_(cancelled),work_left_(work),bytes_left_(bytes) {}
  void work(size_t amount = 1);
  void reserve(size_t count, size_t stride);
  class Scratch {
  public:
    explicit Scratch(RetopoTransferBudget &budget) : budget_(budget) {}
    Scratch(const Scratch &)=delete;
    Scratch &operator=(const Scratch &)=delete;
    ~Scratch(){budget_.bytes_left_+=held_;}
    void reserve(size_t bytes){
      budget_.reserve(1,bytes);
      held_+=bytes;
    }
  private:
    RetopoTransferBudget &budget_;
    size_t held_=0;
  };
  const auto &cancelled() const { return cancelled_; }
  size_t remaining_work() const { return work_left_; }
  size_t remaining_bytes() const { return bytes_left_; }

private:
  const std::function<bool()> &cancelled_;
  size_t work_left_, bytes_left_;
};

struct RetopoCorrespondence {
  uint32_t triangle = UINT32_MAX;
  std::array<std::array<float,3>,3> corners{};
  bool witnessed = false;
};
struct RetopoPatchPoint {
  Vec3 position,normal;
  uint32_t face;
  std::array<float,3> barycentric;
};

struct RemeshPaintCharts {
  std::span<const uint32_t> source, target;
  float maximum_distance;
};

class RetopoTransfer {
public:
  RetopoTransfer(const Mesh &, const AffineTransform &previous,
                 const AffineTransform &replacement,
                 RetopoTransferBudget &, std::span<const RetopoCorrespondence>, bool first_patch,
                 const DeformationState *source_pose = nullptr,
                 std::span<const Vec3> posed_positions = {});
  // UV Apply has already authenticated the ordered source corners.
  RetopoTransfer(const Mesh &, const AffineTransform &placement, RetopoTransferBudget &,
                 bool preserve_normal_basis, bool uniform_uv_charts = false);
  RetopoTransfer(const Mesh &posed, const Mesh &world, const AffineTransform &placement,
                 RetopoTransferBudget &, const RemeshPaintCharts &, bool posed_source);
  ~RetopoTransfer();
  RetopoTransfer(const RetopoTransfer &) = delete;
  RetopoTransfer &operator=(const RetopoTransfer &) = delete;
  void reserve_query_staging(const TextureSetFaceDomain *domain=nullptr);
  void match(std::span<const RetopoMatchPoint>,std::span<RetopoMatch>);
  void visit_source_bounds(const std::array<double,3> &low, const std::array<double,3> &high,
                           const std::function<void(uint32_t)> &visit);
  void match_patch(std::span<const RetopoPatchPoint>,std::span<RetopoMatch>,
                   const TextureSetFaceDomain *source_domain=nullptr);
  RetopoMatch match_retained(Vec3 normal,uint32_t face,
      std::array<float,3> weights, const TextureSetFaceDomain *source_domain = nullptr);
  bool has_retained(uint32_t face) const noexcept;
  bool first_patch() const noexcept { return first_patch_; }
  bool projects_remesh_charts() const noexcept { return bool(remesh_); }
  bool posed_source() const noexcept { return posed_source_; }
  const Mesh &source_geometry() const;
  bool ordered_uv() const noexcept { return ordered_uv_ != nullptr; }
  bool preserves_normal_basis() const noexcept { return preserve_normal_basis_; }
  bool uniform_uv_charts() const noexcept { return uniform_uv_charts_; }
  void work(size_t amount = 1) { budget_.work(amount); }
  void reserve(size_t count, size_t stride) { budget_.reserve(count, stride); }
  RetopoTransferBudget::Scratch scratch() {return RetopoTransferBudget::Scratch(budget_);}
  const auto &cancelled() const { return budget_.cancelled(); }
  const auto &placement_change() const { return placement_change_; }
  const auto &previous_metric() const { return previous_metric_; }
  const auto &replacement_metric() const { return replacement_metric_; }
  size_t remaining_bytes() const { return budget_.remaining_bytes(); }
  size_t remaining_work() const { return budget_.remaining_work(); }

private:
  RetopoTransferBudget &budget_;
  std::span<const RetopoCorrespondence> retained_;
  bool first_patch_, posed_source_, membership_reserved_=false;
  AffineTransform previous_metric_, replacement_metric_, placement_change_;
  const Mesh *ordered_uv_ = nullptr;
  bool preserve_normal_basis_ = false;
  bool uniform_uv_charts_ = false;
  std::unique_ptr<SurfaceQuery> old_surface_;
  std::vector<Vec3> world_normals_;
  std::unique_ptr<RetopoSurface> projection_;
  std::vector<RetopoMatchPoint> queries_;
  struct RemeshProjection;
  std::unique_ptr<RemeshProjection> remesh_;
  void submit(std::span<RetopoMatch>,const TextureSetFaceDomain *);
};

struct RetopoTextureSets {
  std::shared_ptr<PaintedMesh> primary;
  std::shared_ptr<const TextureSetCollection> membership;
  std::shared_ptr<const SourceMaterialBindings> primary_binding;
  std::optional<std::array<float,3>> primary_emission;
};
struct RetopoTextureField {
  std::shared_ptr<PaintedMesh> paint;
  std::shared_ptr<const SourceMaterialBindings> binding;
  std::optional<std::array<float,3>> emission;
};
class RetopoToonBackFrameError : public std::invalid_argument {
public:
  using std::invalid_argument::invalid_argument;
};
bool mtoon_bake_backfaces(const SourceMaterialBindings *, const Material &);
bool native_paired_bake_uv(const SculptObject &) noexcept;
RetopoTextureField reparameterize_paired_bake(const SculptObject &,const Mesh &,
    std::span<const uint32_t> source_vertices,const AffineTransform &,
    const std::function<bool()> &cancelled);
using RetopoFieldProjector = std::function<RetopoTextureField(const TextureSetView &,
    const std::shared_ptr<const TextureSetFaceDomain> &)>;
RetopoTextureField reproject_retopology_field(const TextureSetView &,
    const std::shared_ptr<const TextureSetFaceDomain> &, RetopoTransfer &);
RetopoTextureSets project_retopology_texture_sets(const std::shared_ptr<const PaintedMesh> &primary,
    const Material &primary_material, const std::shared_ptr<const ObjectBakeRecipe> &primary_recipe,
    const std::shared_ptr<const SourceMaterialBindings> &primary_binding,
    const TextureSetCollection &, std::shared_ptr<const Mesh> replacement,
    std::span<const TextureSetId> assignments, RetopoTransferBudget &, const RetopoFieldProjector &,
    const PolygonRender *polygon = nullptr,std::vector<std::array<float,2>> tangent_uv = {},
    std::vector<std::array<float,2>> mtoon_uv = {});

} // namespace dome::detail
