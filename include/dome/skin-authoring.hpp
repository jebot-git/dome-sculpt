// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scene.hpp"
namespace dome {
// Values2/3 remain reserved for earlier unadmitted source/handle experiments.
enum class SkinAuthoringMode { Automatic=0, Transfer=1, Anatomical=4, SurfaceHeat=5, VolumeGeodesic=6 };
inline constexpr float minimum_skin_cell_size = .00001f;
inline constexpr float maximum_skin_cell_size = 10.f;
struct AnatomicalSkinOptions {
  size_t maximum_work=500'000'000;
  size_t maximum_workspace=256u*1024u*1024u;
  // Owning request data plus workspace, not whole application/load/Save RSS.
  size_t maximum_total=512u*1024u*1024u;
  bool operator==(const AnatomicalSkinOptions &) const = default;
  void validate() const;
};
struct SkinAuthoringOptions {
  uint64_t reference = 0;
  SkinAuthoringMode mode = SkinAuthoringMode::Automatic;
  WeightLimits limits{};
  // Distances are world metres, independent of object/group scale.
  float seed_distance = .3f, seed_margin = .01f, falloff = 2;
  float transfer_distance = .1f;
  // Legacy Automatic/Transfer bound. Anatomical and the screened or volume
  // bind methods use the owning
  // anatomical resource block (same500M/256MiB/512MiB ceilings).
  size_t maximum_work = 50'000'000;
  // Locks refer to the target's existing joint slots, including transfers
  // from another rig with a verified correspondence.
  std::vector<uint8_t> locks;
  AnatomicalSkinOptions anatomical;
  float volume_cell_size = .01f; // World metres.
  bool operator==(const SkinAuthoringOptions &) const = default;
  void validate() const;
};
// Zero-capable logarithmic slider over0..10000 world metres (displayed as mm).
float skin_distance_metres(float normalized);
float skin_distance_slider(float metres);
// Automatic binding accepts fitted skeletons without weights. Transfer requires
// an already skinned reference. Source and destination placements are converted
// explicitly; paint, original appearance, morphs and native source identities
// stay intact. Transfer between different rigs maps the donor's weights to
// the receiver's existing joints and requires every sampled influence to map.
bool author_skin(Scene &, uint64_t target, const SkinAuthoringOptions &,
                 const std::function<bool()> &cancelled = {});
// Positive screened surface heat with exact nearest/visibility seeds and
// prospective component handle support. It does not solve a volume PDE.
// Complete authenticated humanoid sources also use geometric head/ocular
// boundaries; generic native targets keep their own topology and source owners.
bool author_surface_heat_skin(Scene &,std::span<const uint64_t>,
    const SkinAuthoringOptions &,const std::function<bool()> &cancelled={});
// Interior geodesic weights for closed manifold rest meshes with internal
// deforming bone support. Each selected mesh has its own material domain.
bool author_volume_skin(Scene &,std::span<const uint64_t>,
    const SkinAuthoringOptions &,const std::function<bool()> &cancelled={});
// Source-informed anatomical surface/contact energy on a complete authenticated
// current unskinned source instance and an authored native humanoid reference.
// Fixed4 influences/prune1e-5; artist influence values are never solver inputs.
// Requested outputs alone change; other support parts remain read-only.
bool author_anatomical_skin(Scene &,std::span<const uint64_t>,
    const SkinAuthoringOptions &,const std::function<bool()> &cancelled={});
} // namespace dome
