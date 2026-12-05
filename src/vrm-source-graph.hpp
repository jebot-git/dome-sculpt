// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dome/source-placement.hpp"
#include "gltf-document.hpp"
#include "vrm-rest-metadata.hpp"
#include <map>
namespace dome::detail {
struct VrmSourceGraph {
  std::shared_ptr<const CreatorSourceModel> model;
  uint64_t instance = 0;
  std::vector<SceneGroup> prefix;
  std::vector<ImportedMatrix> current_local;
  // Current original-node REST/parent authority. Raw nodes remain immutable
  // provenance; edited native slots must never overwrite them in place.
  std::vector<int> parents;
  std::vector<ImportedMatrix> rest_local,rest_world;
  std::map<size_t, JointTransform> physics_rest_trs;
  bool fitted_rest=false;
  std::optional<VrmRestMetadata> rest_metadata;
  std::vector<nlohmann::json> original_nodes;
  std::vector<std::optional<std::string>> names;
  nlohmann::json humanoid;
};
// A texture-set accessory is a separate native mesh, with no claim on an
// original avatar node or expression target.
bool native_vrm_texture_set_accessory(const ObjectSurface &) noexcept;
// Explicitly authenticated original-space route; conventional creator exports
// keep their existing transport. No source graph is inferred from names.
VrmSourceGraph vrm_source_graph(const std::vector<ObjectSurface> &,
                                const nlohmann::json &,
                                const std::function<bool()> &,size_t max_snapshot_bytes=256ull*1024*1024);
// Install one actual original-node/current-pose graph and keep each emitted
// skin's distinct IBM accessor. Returns exact original-node→emitted-node IDs.
std::vector<int> emit_vrm_source_graph(GltfDocument &,
                                       const std::vector<ObjectSurface> &,
                                       const VrmSourceGraph &,
                                       const std::function<bool()> &,std::vector<int> *metadata_nodes=nullptr,
                                       double model_units_scale=1);
} // namespace dome::detail
