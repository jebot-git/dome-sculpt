// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "volume.hpp"
#include "vr-controls.hpp"
#include <functional>
#include <optional>
namespace dome {
// Shared page registry:18 procedural,19/22 polygon,20 holding,21/23 import.
inline constexpr int avatar_attachment_page = 33;
inline constexpr int vrm_spring_settings_page = 34;
inline constexpr int vrm_spring_structure_page = 35;
inline constexpr int vrm_spring_picker_page = 36;
inline constexpr int vrm_spring_joints_page = 37;
inline constexpr int vrm_spring_members_page = 38;
inline constexpr int vrm_constraint_page = 39;
inline constexpr int vrm_constraint_picker_page = 40;
inline constexpr int vrm_constraint_settings_page = 41;
inline constexpr int vrm_additional_view_page = 42;
inline constexpr int vrm_view_settings_page = 43;
inline constexpr int vrm_view_mesh_page = 44;
inline constexpr int vrm_view_numbers_page = 45;
inline constexpr int vrm_view_curve_page = 46;
inline constexpr int vrm_spring_endpoint_page = 47;
inline constexpr int vrm_meta_page = 48;
inline constexpr int vrm_meta_keyboard_page = 49;
inline constexpr int spatial_page_count = vrm_meta_keyboard_page + 1;
inline bool vrm_view_page(int page) {
  return page >= vrm_view_settings_page && page <= vrm_view_curve_page;
}
inline bool vrm_authoring_page(int page) {
  return (page >= vrm_spring_settings_page && page <= vrm_constraint_settings_page) || vrm_view_page(page) ||
      page == vrm_spring_endpoint_page || page == vrm_meta_page || page == vrm_meta_keyboard_page;
}
inline constexpr int spatial_max_page=spatial_page_count-1;
enum class DeviceKind { Controller, SpatialStylus };
enum class VrmVisibilityMode { Authored, FirstPerson, ThirdPerson, HeadCamera };
enum class SpatialCommand {
  Undo,
  Redo,
  Save,
  Export,
  Larger,
  Smaller,
  NewSphere,
  NewEmpty,
  Duplicate,
  Next,
  Previous,
  Visibility,
  Lock,
  Delete,
  Left,
  Right,
  Center,
  Warm,
  Blue,
  White,
  Dark,
  MetalUp,
  MetalDown,
  RoughUp,
  RoughDown,
  Toon,
  Pbr,
  Opacity,
  MakeMesh,
  EditSource,
  PaintColor,
  PaintMetal,
  PaintRough,
  PaintGlow,
  PaintMask,
  AddLayer,
  NextLayer,
  ErasePaint,
  PaintRed,
  PaintGreen,
  PaintBlue,
  PaintWhite,
  PaintBlack,
  PaintWarm,
  FlowUp,
  FlowDown,
  LayerVisible,
  DeleteLayer,
  LayerOpacity,
  SculptAdd,
  SculptNext,
  SculptPrevious,
  SculptVisible,
  SculptLock,
  SculptDelete,
  SculptOpacity,
  RecoveryRefresh, RecoveryNext, RecoveryPrevious, RecoveryRestore,
  CreateFemale, CreateMale, CreateMakeHuman, DeleteGroup, Ungroup, // CreateMakeHuman is reserved/disabled for compatibility.
  RigNextJoint, RigPreviousJoint, RigNextMorph, RigPreviousMorph, RigResetPose,
  BakeSurface, ClearBake, CancelWork,
  ExportAvatar,
  WeightToggle, WeightMode, WeightSymmetry, WeightLock, WeightLinked,
  BindSkin, SkinUseLocks,
  RetopoBegin, RetopoMode, RetopoFace, RetopoWire, RetopoDelete, RetopoRelax,
  RetopoPin, RetopoSeam, RetopoApply, RetopoCancel,
  CutBegin, CutHand, CutFlip, CutCap, CutApply, CutCancel,
  ProceduralApply, ProceduralNextSeed,
  SculptMaskToggle, SculptMaskFill, SculptMaskClear, SculptMaskInvert,
  SculptMirrorX, SculptMirrorY, SculptMirrorZ, SculptMaskResume, SculptMaskVisible,
  ObjectGrabMode, HoldObject, ReleaseObject, GhostOthers, CancelObjectGrab,
  ImportBrowse, ImportPrevious, ImportNext, ImportOpen, ImportParent,
  ImportUnits, ImportAxes, ImportNormals, ImportFormat, ImportMaterials, ImportDefaults,
  ImportResolution, ImportApply, ImportCancel,
  PolygonBegin, PolygonVertices, PolygonEdges, PolygonFaces, PolygonMoveMode,
  PolygonAdditive, PolygonSelectAll, PolygonClear, PolygonExtrude, PolygonInset,
  PolygonBridge, PolygonDissolve, PolygonWeld, PolygonCutEdges, PolygonConnect,
  PolygonDelete, PolygonFlip, PolygonApply, PolygonCancel,
  ShapeNew, ShapeCapture, ShapeDuplicate, ShapeMirror, ShapeSculpt,
  SelectionMode, ObjectHierarchy, SelectionFocus, ImportTextureAtlas,
  ProjectionBrowse, ProjectionPrevious, ProjectionNext, ProjectionOpen, ProjectionParent,
  ProjectionToggle, ProjectionUsage, ProjectionPlace, ProjectionDecrease, ProjectionIncrease,
  PreviewAuthored=1024, PreviewPbr, PreviewToon, PreviewVrmSprings,
  RigFitBegin=2048, RigFitPrevious, RigFitNext, RigFitPlace, RigFitRemove,
  RigFitXDown, RigFitXUp, RigFitYDown, RigFitYUp, RigFitZDown, RigFitZUp,
  RigFitApply, RigFitCancel, RigFitOptions,
  ExportEditable256=4096, ExportEditable512, ExportEditable1024,
  ExportEditableAvatar256=4100, ExportEditableAvatar512, ExportEditableAvatar1024,
  ExpressionBegin=6144, ExpressionPrevious, ExpressionNext, ExpressionDecrease,
  ExpressionIncrease, ExpressionReset, ExpressionApply, ExpressionCancel,
  EmissionRelative=16384, EmissionPhysical, EmissionBlack,
  TexturePrevious=32768, TextureNext, TexturePickFaces, TextureClearFaces, TextureCreate, TextureAssign, TextureMToon,
  BlurColorLayer=65536,
  AttachBoneBegin, AttachPreviousAvatar, AttachNextAvatar, AttachPreviousBone,
  AttachNextBone, AttachBoneCancel, AttachBoneApply,
  SpringSettingsBegin, SpringPreviousTarget, SpringNextTarget, SpringPreviousField, SpringNextField,
  SpringDecrease, SpringIncrease, SpringFine, SpringShape, SpringRevertTarget, SpringSettingsCancel, SpringSettingsApply,
  SpringStructureBegin, SpringStructurePrevious, SpringStructureNext, SpringStructureChains,
  SpringStructureColliders, SpringStructureGroups, SpringStructureAdd, SpringStructureEdit,
  SpringStructureLinks, SpringStructureCancel, SpringStructureRemove, SpringStructureCenter, SpringStructureApply,
  SpringStructureBack, SpringStructurePickPrevious, SpringStructurePickNext, SpringStructurePickEarlier,
  SpringStructurePickLater, SpringStructurePickSelect, SpringStructureJointInsert, SpringStructureJointRemove,
  SpringStructureMemberToggle, SpringEndpointOpen, SpringEndpointPrevious, SpringEndpointNext,
  SpringEndpointDecrease, SpringEndpointIncrease, SpringEndpointFine, SpringEndpointRemove, SpringEndpointSet,
  ConstraintBegin, ConstraintPrevious, ConstraintNext, ConstraintAdd, ConstraintSource,
  ConstraintRoll, ConstraintAim, ConstraintRotation, ConstraintSettings, ConstraintCancel,
  ConstraintRemove, ConstraintRestore, ConstraintApply, ConstraintBack,
  ConstraintPickPrevious, ConstraintPickNext, ConstraintPickEarlier, ConstraintPickLater,
  ConstraintPickSelect, ConstraintPreviousAxis, ConstraintNextAxis,
  ConstraintDecrease, ConstraintIncrease, ConstraintFine,
  PreviewVrmFirstPerson, PreviewVrmThirdPerson, PreviewVrmHeadCamera, PreviewVrmGaze,
  VrmViewBegin, VrmViewMesh, VrmViewOffset, VrmViewInner, VrmViewOuter, VrmViewUp, VrmViewDown,
  VrmViewType, VrmViewToggle, VrmViewCancel, VrmViewRestore, VrmViewSave, VrmViewApply,
  VrmViewPreviousMesh, VrmViewNextMesh, VrmViewEarlierMesh, VrmViewLaterMesh,
  VrmViewInherit, VrmViewAuto, VrmViewBoth, VrmViewThird, VrmViewFirst,
  VrmViewPreviousField, VrmViewNextField, VrmViewDecrease, VrmViewIncrease,
  VrmViewFine, VrmViewDefaultField, VrmViewBack,
  VrmViewCurve, VrmViewCurveLinear, VrmViewPreviousKey, VrmViewNextKey, VrmViewInsertKey, VrmViewDeleteKey,
  VrmMetaBegin, VrmMetaPrevious, VrmMetaNext, VrmMetaEdit, VrmMetaPreviousValue, VrmMetaNextValue,
  VrmMetaBrowse, VrmMetaClear, VrmMetaCancel, VrmMetaRestore, VrmMetaSave, VrmMetaApply,
  VrmMetaKeyFirst, VrmMetaKeyLast = VrmMetaKeyFirst + 49,
  ExportCreatorVrm1, ExportEditableCreatorVrm1, CreatorVrmMetaBegin,
  SculptMaskAddBrush, SculptMaskSubtractBrush, SculptMaskSmoothBrush,
  WeightAddBrush, WeightSubtractBrush, WeightReplaceBrush, WeightSmoothBrush,
  RetopoPlace, RetopoMove, RetopoExtrude, RetopoClearSelection, ProjectionBack
};
inline bool vrm_meta_command(SpatialCommand command) {
  return command == SpatialCommand::CreatorVrmMetaBegin ||
      (command >= SpatialCommand::VrmMetaBegin && command <= SpatialCommand::VrmMetaKeyLast);
}
inline bool vrm_view_command(SpatialCommand command) {
  return command >= SpatialCommand::VrmViewBegin && command <= SpatialCommand::VrmViewDeleteKey;
}
inline bool vrm_spring_settings_command(SpatialCommand command) {
  return command >= SpatialCommand::SpringSettingsBegin && command <= SpatialCommand::SpringSettingsApply;
}
inline bool vrm_spring_structure_command(SpatialCommand command) {
  return command >= SpatialCommand::SpringStructureBegin && command <= SpatialCommand::SpringEndpointSet;
}
inline bool vrm_constraint_command(SpatialCommand command) {
  return command >= SpatialCommand::ConstraintBegin && command <= SpatialCommand::ConstraintFine;
}
inline bool vrm_visibility_command(SpatialCommand command) {
  return command == SpatialCommand::PreviewVrmFirstPerson || command == SpatialCommand::PreviewVrmThirdPerson ||
      command == SpatialCommand::PreviewVrmHeadCamera;
}
inline bool avatar_attachment_command(SpatialCommand c) {
  return c >= SpatialCommand::AttachBoneBegin && c <= SpatialCommand::AttachBoneApply;
}
inline bool texture_set_command(SpatialCommand c){return c>=SpatialCommand::TexturePrevious&&c<=SpatialCommand::TextureMToon;}
inline bool editable_export_command(SpatialCommand c){return c>=SpatialCommand::ExportEditable256&&c<=SpatialCommand::ExportEditable1024;}
inline bool expression_command(SpatialCommand c){return c>=SpatialCommand::ExpressionBegin&&c<=SpatialCommand::ExpressionCancel;}
inline bool editable_avatar_export_command(SpatialCommand c){return c>=SpatialCommand::ExportEditableAvatar256&&c<=SpatialCommand::ExportEditableAvatar1024;}
inline bool rig_fit_command(SpatialCommand c){return c>=SpatialCommand::RigFitBegin&&c<=SpatialCommand::RigFitOptions;}
inline bool projection_command(SpatialCommand c) {
  return (c >= SpatialCommand::ProjectionBrowse && c <= SpatialCommand::ProjectionIncrease) ||
      c == SpatialCommand::ProjectionBack;
}
inline bool preview_command(SpatialCommand c){return c>=SpatialCommand::PreviewAuthored&&c<=SpatialCommand::PreviewToon;}
inline bool shape_command(SpatialCommand c){return c>=SpatialCommand::ShapeNew&&c<=SpatialCommand::ShapeSculpt;}
inline bool polygon_command(SpatialCommand c){return c>=SpatialCommand::PolygonBegin&&c<=SpatialCommand::PolygonCancel;}
inline bool import_command(SpatialCommand c) {return (c>=SpatialCommand::ImportBrowse && c<=SpatialCommand::ImportCancel)||c==SpatialCommand::ImportTextureAtlas;}
inline bool sculpt_mask_brush_command(SpatialCommand c) {
  return c >= SpatialCommand::SculptMaskAddBrush && c <= SpatialCommand::SculptMaskSmoothBrush;
}
inline bool sculpt_mask_command(SpatialCommand c) {
  return (c >= SpatialCommand::SculptMaskToggle && c <= SpatialCommand::SculptMaskVisible) ||
      sculpt_mask_brush_command(c);
}
inline bool weight_brush_command(SpatialCommand c) {
  return c >= SpatialCommand::WeightAddBrush && c <= SpatialCommand::WeightSmoothBrush;
}
inline bool weight_tool_command(SpatialCommand c) {
  return (c >= SpatialCommand::WeightToggle && c <= SpatialCommand::WeightLinked) || weight_brush_command(c);
}
inline bool retopo_tool_command(SpatialCommand c) {
  return (c >= SpatialCommand::RetopoMode && c <= SpatialCommand::RetopoCancel) ||
      (c >= SpatialCommand::RetopoPlace && c <= SpatialCommand::RetopoClearSelection);
}
const std::array<const char *, 12> &spatial_labels(int page);
std::optional<SpatialCommand> spatial_action(int page, int index);
struct SpatialSample {
  uint32_t id = 0;
  uint64_t sequence = 0;
  double time = 0;
  Vec3 tip{}, normal{0, 1, 0};
  float pressure = 0, stick_x = 0, stick_y = 0;
  bool panel_hit = false;
  float panel_u = 0, panel_v = 0;
  bool trigger = false, joystick_press = false, tracked = false,
       focused = false;
  DeviceKind kind = DeviceKind::Controller;
};
// Device-independent edit state. Platform adapters must pass original pose/time
// for each button transition, including transitions between rendering frames.
class SpatialInput {
public:
  explicit SpatialInput(Volume &v) : volume_(&v) {}
  void bind(Volume &v, bool preserve_menu = false) {
    if (!preserve_menu || !menu_ || parameter_ != VrParameter::None || stroke_active())
      cancel();
    volume_ = &v;
  }
  void update(const SpatialSample &);
  void refresh_volume(Volume &v) { volume_ = &v; }
  void cancel();
  bool menu_open() const { return menu_; }
  uint32_t menu_device() const { return device_; }
  bool owns_control(VrParameter parameter) const { return menu_&&parameter!=VrParameter::None&&parameter_==parameter; }
  Vec3 menu_anchor() const { return menu_anchor_; }
  Tool tool() const { return tool_; }
  Tool menu_selection() const { return Tool(std::min(selected_, 3)); }
  int menu_index() const { return selected_; }
  int menu_page() const { return page_; }
  void retain_page(int page,uint32_t owner,int selected){menu_=true;page_=page;device_=owner;selected_=selected;parameter_=VrParameter::None;}
  void select_tool(Tool tool) {
    tool_ = tool;
    selected_ = int(tool);
  }
  std::optional<SpatialCommand> take_command() {
    auto c = command_;
    command_.reset();
    return c;
  }
  uint32_t command_device() const { return command_device_; }
  void resume_control(VrParameter parameter, uint32_t owner = 0, bool mounted = false, int uv_tool = 0) {
    // A worker retry without an owner keeps the originating panel's policy.
    if (owner) {
      parameter_owner_ = owner;
      parent_page_ = parent_sector_ = 0;
      mounted_control_ = mounted;
      if (parameter == VrParameter::UvEdit) uv_mode_ = uv_tool;
    }
    parameter_ = parameter;
    page_ = 5;
    menu_ = true;
    device_ = parameter_owner_;
    control_armed_ = false;
    control_press_ = {};
    uv_dragging_ = false;
    uv_stick_active_ = uv_gesture_open_ = false;
    uv_pointer_ = 0;
  }
  void complete_control() {
    parameter_ = VrParameter::None;
    page_ = parent_page_;
    selected_ = parent_sector_;
    control_armed_ = false;
    control_press_ = {};
    uv_dragging_ = uv_stick_active_ = uv_gesture_open_ = false;
    uv_pointer_ = 0;
  }
  VrControlButton pressed_control_button() const { return control_press_.button; }
  float radius = .1f, strength = 1;
  bool edit_allowed = true;
  std::function<void()> committed;
  std::function<bool(SpatialCommand)> allowed;
  struct StrokeBackend {
    std::function<bool()> active;
    std::function<void()> begin, cancel;
    std::function<void(const Brush &)> stamp;
    std::function<bool()> end;
  } backend;
  bool painting = false;
  bool retopology = false;
  bool cutting = false;
  bool polygon_editing = false;
  bool sculpt_mask_edit = false;
  std::function<bool(VrParameter)> parameter_allowed;
  std::function<bool()> control_accept;
  std::vector<VrControlEvent> take_controls() {
    auto result = std::move(controls_);
    controls_.clear();
    return result;
  }

private:
  Volume *volume_;
  void end_stroke() {
    if ((backend.end ? backend.end() : volume_->end_stroke()) && committed)
      committed();
  }
  void ray_controls(const SpatialSample &, bool pressed);
  void activate_control_button(VrControlButton);
  void uv_gesture_begin();
  void uv_gesture_end(bool force = false);
  bool stroke_active() const {
    return backend.active ? backend.active() : volume_->in_stroke();
  }
  uint32_t device_ = 0, parameter_owner_ = 0, command_device_ = 0;
  struct DeviceState {
    uint64_t sequence = 0;
    double time = -1;
    bool armed = false, pressed = false, joystick = false;
  };
  std::unordered_map<uint32_t, DeviceState> devices_;
  bool menu_ = false;
  Tool tool_ = Tool::Clay;
  int selected_ = 0, page_ = 0, parent_page_ = 0, parent_sector_ = 0,
      component_ = 0, y_latch_ = 0;
  VrParameter parameter_ = VrParameter::None;
  bool control_armed_ = false, mounted_control_ = false;
  struct ControlPress {
    uint32_t pointer = 0;
    VrControlButton button = VrControlButton::None;
    bool joystick = false;
  } control_press_;
  std::vector<VrControlEvent> controls_;
  std::optional<SpatialCommand> command_;
  Vec3 previous_{}, menu_anchor_{};
  bool uv_dragging_ = false, uv_stick_active_ = false, uv_gesture_open_ = false;
  uint32_t uv_pointer_ = 0;
  int uv_mode_ = 0;
  float uv_x_ = 0, uv_y_ = 0;
};
} // namespace dome
