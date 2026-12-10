// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "navigation.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <vector>
#include <memory>
namespace dome {
struct ObjectBakeRecipe;
enum class VrParameter {
  None,
  BrushRadius,
  Flow,
  Metallic,
  Roughness,
  Opacity,
  LayerOpacity,
  InkColor,
  InkEmission,
  InkMetallic,
  InkRoughness,
  Mask,
  LayerOrder,
  BaseColor,
  UvEdit,
  SculptOpacity,
  VoxelSize,
  RigRotation,
  MorphWeight,
  BakeSource, BakeDistances, BakeQuality,
  WeightStrength,
  WeightValue,
  SkinSource, SkinMode, SkinDistances, SkinFalloff, SkinInfluences, SkinPrune,
  RetopoDistance,
  CutOffset, CutDirection, CutCapColor,
  SculptMaskMode, SculptMaskStrength, SculptPlanes, SculptResolution,
  ProceduralPattern, ProceduralFace, ProceduralGrid, ProceduralCoverage, ProceduralDepth, ProceduralSeed, BakeProjection, ImportUnitScale, BakeColors, PolygonDistance, PolygonCuts, PolygonConversion, ShapeRestore,
  InkEmissionUnits, MaterialEmission, EmissionSource,
  ShapeMirror=2048, // Explicit additive IDs; existing identifiers stay stable.
  TriangleEdge=2049, TextureResolution=2050
};
inline bool procedural_parameter(VrParameter p) {
  return p>=VrParameter::ProceduralPattern && p<=VrParameter::ProceduralSeed;
}
inline bool skin_parameter(VrParameter parameter) {
  return parameter>=VrParameter::SkinSource && parameter<=VrParameter::SkinPrune;
}
inline bool sculpt_parameter(VrParameter p) {
  return p >= VrParameter::SculptMaskMode && p <= VrParameter::SculptPlanes;
}
enum class VrControlButton { None, Cancel, Apply };

struct VrControlState {
  VrParameter parameter = VrParameter::None;
  VrControlButton pressed_button = VrControlButton::None;
  std::string title;
  std::array<float, 4> value{};
  float minimum = 0, maximum = 1;
  int components = 1, selected = 0;
  bool logarithmic = false;
  std::shared_ptr<const ObjectBakeRecipe> bake_preset{};
  float scalar_at(float fraction) const {
    fraction = std::clamp(fraction, 0.f, 1.f);
    if (fraction == 0) return minimum;
    if (fraction == 1) return maximum;
    return logarithmic ? std::exp(std::log(minimum) + fraction * std::log(maximum / minimum))
                       : minimum + fraction * (maximum - minimum);
  }
  float scalar_fraction(float scalar) const {
    if (maximum <= minimum) return 0;
    scalar = std::clamp(scalar, minimum, maximum);
    return logarithmic ? std::log(scalar / minimum) / std::log(maximum / minimum)
                       : (scalar - minimum) / (maximum - minimum);
  }
};
enum class VrControlEventType {
  Begin,
  Delta,
  Absolute,
  Select,
  Confirm,
  Cancel,
  UvPick,
  UvMove,
  UvCommand,
  RecallBakeRecipe,
  ConvertCanonicalNormals
};
struct VrControlEvent {
  VrControlEventType type;
  VrParameter parameter;
  int component = 0;
  float value = 0, second = 0;
};
struct PanelRayHit {
  ob::Vec3 point;
  float u, v;
};
inline std::optional<PanelRayHit> panel_ray(CanvasTransform panel,
                                            CanvasTransform aim) {
  if (!ob::finite(panel) || !ob::finite(aim) || panel.scale <= 0)
    return {};
  auto inverse = ob::inverse(panel);
  auto origin = ob::transform(inverse, aim.position);
  auto direction =
      ob::rotate(inverse.orientation, ob::rotate(aim.orientation, {0, 0, -1})) *
      inverse.scale;
  if (std::abs(direction.z) < 1e-5f)
    return {};
  float t = -origin.z / direction.z;
  if (t <= 0)
    return {};
  auto p = origin + direction * t;
  float u = p.x / .6f + .5f, v = .5f - p.y / .6f;
  if (u < 0 || u > 1 || v < 0 || v > 1)
    return {};
  return PanelRayHit{ob::transform(panel, p), u, v};
}
std::optional<VrParameter> spatial_parameter(int page, int sector);
} // namespace dome
