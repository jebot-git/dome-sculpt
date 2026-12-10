// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "deformation.hpp"
#include "import.hpp"
#include "paint.hpp"
namespace dome {
struct PaintSourceMaps;
struct HumanoidControls {
  std::string baseline = "vroid-beta-female";
  float height = 1.5978173f, anime = 0;
  // Signed proportions are bounded to [-1,1]; neutral means the authored base.
  float build = 0, shoulder_width = 0, waist_width = 0;
  float leg_length = 0, arm_length = 0, head_width = 0, head_height = 0;
  float eye_size = 0, eye_spacing = 0, nose_size = 0;
  float mouth_width = 0, jaw_width = 0;
  float hair_length = 0, hair_volume = 0, fringe = 0;
  std::array<float, 4> skin_color{1, 1, 1, 1};
  std::array<float, 4> iris_color{1, 1, 1, 1};
  std::array<float, 4> hair_color{1, 1, 1, 1};
  bool operator==(const HumanoidControls &) const = default;
  void validate() const;
  nlohmann::json encode() const;
  static HumanoidControls decode(const nlohmann::json &);
};
enum class HumanoidPreset { Neutral, Toon, Anime };
inline constexpr std::array vroid_baselines{"vroid-beta-female", "vroid-beta-male"};
inline constexpr std::array humanoid_preset_labels{"Neutral", "Toon", "Anime"};
struct HumanoidField {
  const char *label;
  float minimum = 0, maximum = 1;
  float HumanoidControls::*scalar = nullptr;
  std::array<float, 4> HumanoidControls::*color = nullptr;
  size_t channel = 0;
  static constexpr float step = .01f;

  template<class Controls> constexpr auto &value(Controls &controls) const {
    return scalar ? controls.*scalar : (controls.*color)[channel];
  }
};
inline constexpr std::array humanoid_fields{
    HumanoidField{"Height (m)", 1.2f, 2.2f, &HumanoidControls::height},
    HumanoidField{"Anime proportions", 0, 1, &HumanoidControls::anime},
    HumanoidField{"Build", -1, 1, &HumanoidControls::build},
    HumanoidField{"Shoulder width", -1, 1, &HumanoidControls::shoulder_width},
    HumanoidField{"Waist width", -1, 1, &HumanoidControls::waist_width},
    HumanoidField{"Leg length", -1, 1, &HumanoidControls::leg_length},
    HumanoidField{"Arm length", -1, 1, &HumanoidControls::arm_length},
    HumanoidField{"Head width", -1, 1, &HumanoidControls::head_width},
    HumanoidField{"Head height", -1, 1, &HumanoidControls::head_height},
    HumanoidField{"Eye size", 0, 1, &HumanoidControls::eye_size},
    HumanoidField{"Eye spacing", -1, 1, &HumanoidControls::eye_spacing},
    HumanoidField{"Nose size", -1, 1, &HumanoidControls::nose_size},
    HumanoidField{"Mouth width", -1, 1, &HumanoidControls::mouth_width},
    HumanoidField{"Jaw width", -1, 1, &HumanoidControls::jaw_width},
    HumanoidField{"Hair length", 0, 1, &HumanoidControls::hair_length},
    HumanoidField{"Hair volume", 0, 1, &HumanoidControls::hair_volume},
    HumanoidField{"Fringe", 0, 1, &HumanoidControls::fringe},
    HumanoidField{"Skin red", 0, 1, nullptr, &HumanoidControls::skin_color, 0},
    HumanoidField{"Skin green", 0, 1, nullptr, &HumanoidControls::skin_color, 1},
    HumanoidField{"Skin blue", 0, 1, nullptr, &HumanoidControls::skin_color, 2},
    HumanoidField{"Iris red", 0, 1, nullptr, &HumanoidControls::iris_color, 0},
    HumanoidField{"Iris green", 0, 1, nullptr, &HumanoidControls::iris_color, 1},
    HumanoidField{"Iris blue", 0, 1, nullptr, &HumanoidControls::iris_color, 2},
    HumanoidField{"Hair red", 0, 1, nullptr, &HumanoidControls::hair_color, 0},
    HumanoidField{"Hair green", 0, 1, nullptr, &HumanoidControls::hair_color, 1},
    HumanoidField{"Hair blue", 0, 1, nullptr, &HumanoidControls::hair_color, 2},
};
HumanoidControls humanoid_baseline_defaults(std::string_view baseline);
HumanoidControls
humanoid_preset(HumanoidPreset,
                std::string_view baseline = "vroid-beta-female");
struct ImportSourceReceipt;
struct CreatorAppearance {
  // Canonical GLB authority for primitive/material/accessor identities. For
  // converted formats, raw original bytes live in the separate source receipt.
  std::shared_ptr<const std::vector<uint8_t>> original_bytes;
  std::shared_ptr<const ImportSourceReceipt> source_receipt;
  std::shared_ptr<const ImportedAsset> asset;
  std::shared_ptr<const std::vector<std::shared_ptr<const Image>>>
      decoded_images;
  int material = -1, source_mesh = -1, source_node = -1, source_primitive = -1,
      source_material = -1;
  // Compacted native vertex -> exact authored primitive accessor vertex.
  std::vector<uint32_t> source_vertices;
  std::string material_json, mtoon_json;
  std::shared_ptr<const std::string> vrm_json;
  // Native Skeleton joint index -> exact original glTF node, never name
  // inferred.
  std::vector<uint32_t> source_joint_nodes;
  // Native morph slot -> exact authored target index. Reorder/delete/add must
  // update or explicitly invalidate this identity; count/name are not proof.
  std::vector<uint32_t> source_morph_targets;
  // Explicit original-to-native orientation; absent legacy provenance cannot
  // authorize coordinate-sensitive VRM metadata export.
  std::optional<Quat> source_basis_quaternion;
};
struct NormalFrameSet;
struct HumanoidPart {
  std::string name;
  Mesh mesh;
  DeformationState deformation;
  std::array<float, 4> color{1, 1, 1, 1};
  bool toon = true;
  float roughness = .8f;
  std::shared_ptr<const CreatorAppearance> appearance;
  std::shared_ptr<const PaintSourceMaps> source_maps;
  bool unlit = false;
  std::shared_ptr<const NormalFrameSet> normal_frames; // Private prototype.
};
struct CreatedHumanoid {
  HumanoidControls controls;
  // Body, sclera, iris, pupil and hair have stable independent UV/topology.
  // All share the same metric rest skeleton and semantic joint indices.
  std::vector<HumanoidPart> parts;
  std::vector<std::string> notes;
  size_t primary_part = 0;
  void validate() const;
};
// Native creation uses the verified CC0 VRoid female/male source models.
// Legacy MakeHuman controls remain decodable for existing saved projects; no
// MakeHuman base geometry is bundled or generated.
CreatedHumanoid
create_humanoid(const HumanoidControls & = {},
                const std::function<bool()> &cancelled = {},
                const std::filesystem::path &asset_directory = {});
} // namespace dome
