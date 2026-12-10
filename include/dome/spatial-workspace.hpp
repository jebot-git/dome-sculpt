// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "affine.hpp"
#include "bake-settings.hpp"
#include "humanoid-creator.hpp"
#include "input.hpp"
#include "object-selection.hpp"
#include "procedural-sculpt.hpp"
#include "rig.hpp"
#include "skin-authoring.hpp"
#include "spatial-text.hpp"
#include "topology-history.hpp"
#include "vrm-expression.hpp"
#include <bitset>
#include <limits>
#include <memory>
#include <string_view>
#include <variant>

namespace dome { struct AssetWork; struct ExportWork; struct ImportView; struct ProjectionView; struct RigFitView; }

namespace dome::spatial_workspace {
enum class Page { Tools, Functions, Selection, History, Nodes, Projection, TextureSets, Layers, Shapes, Joints, Materials, Bake, Skin, RigFit, Files, Avatar, Creator, NodeActions, Remesh, Procedural, Recovery, AddSculpt, Expressions };
enum class Edit { None, Sculpt, Paint, Scene, Group, Parent, Move, Rotate, Scale, Arrange, RestoreBranch, SelectLayer,
                  RenameNode, ObjectVisibility, ObjectLock, DuplicateObject, DeleteObject, RenameLayer,
                  RenameMaterial, RenameShape, GroupSelection, SculptResolution, VoxelRemesh, IsotropicRemesh, PlaneCut,
                  ProceduralDetail, AddSculpt, DeleteLayer, SculptLayerVisibility, SculptLayerStrength,
                  Retopology, PaintWeights, EditUvs, Ungroup, CreateShape, CaptureShapeMix, DuplicateShape,
                  MirrorShape, SculptShape, RestoreShape, ShapeWeight, ApplyExpressions, PolygonApply,
                  CreateTextureSet, AssignMaterialFaces, FillSculptMask, ClearSculptMask, InvertSculptMask, PoseJoint,
                  CleanSkinWeights, MaterialProperties, PaintResolution, PaintLayerOpacity, PaintLayerOrder, MToonMaterial,
                  BakeSurface, ClearBake, BindSkin, TransferSkin, FitHumanoidRig, FitExistingRig, RestoreOriginalRig,
                  CreateHumanoid, ImportMesh, AddPaintLayer, PaintLayerVisibility };
enum class TransformMode { Move, Rotate, Scale };
enum class Draft { None, Polygon, Retopology, Cut };

struct DraftContext {
  Draft kind = Draft::None;
  uint64_t session = 0;
  bool operator==(const DraftContext &) const = default;
};

struct NodeKey {
  uint64_t id = 0;
  bool group = true;
  bool operator==(const NodeKey &) const = default;
};

enum class NodeMembership { None, Partial, Selected };

struct Node {
  NodeKey key;
  uint64_t parent = 0;
  std::string name;
  std::array<float, 2> position{};
  std::optional<size_t> parent_page{};
  bool anchor = false, parent_candidate = true;
  NodeMembership membership = NodeMembership::None;
};

struct NodeGesture {
  std::array<uint64_t, 4> source{};
  NodeKey key;
  size_t pointer = 0;
  std::array<float, 2> start{}, offset{}, preview{};
};

struct NodeCardPress {
  std::array<uint64_t, 4> source;
  NodeKey key;
  size_t pointer;
  int action;
  bool linking;
  uint64_t activation_epoch = 0;
};

inline constexpr std::array node_document_commands{SpatialCommand::Undo, SpatialCommand::Redo, SpatialCommand::Save};
struct NodeDocumentPress {
  std::array<uint64_t, 4> source;
  size_t pointer, control;
  Page page;
};

struct NodeTransformDrag {
  std::array<uint64_t, 4> source;
  NodeKey key;
  size_t pointer;
  TransformMode mode;
  CanvasTransform grip, start, preview, delta;
  AffineTransform parent, local_from_model;
  std::optional<ob::Quat> parent_rotation;
  ob::Vec3 pivot;
  float separation = 0;
  std::bitset<256> objects; // Indices in the captured, ordered scene.
  std::vector<uint64_t> selection;
  bool moved = false;
};

struct NodeLink {
  std::array<uint64_t, 4> source;
  NodeKey node;
  std::vector<uint64_t> selection;
  size_t page;
  std::optional<uint64_t> children_of;
};

struct NodeLinkLocation {
  NodeLink link;
  size_t destination_page;
};

struct NodePlacementPreview {
  size_t object; // Index in the authenticated scene order.
  std::variant<CanvasTransform, AffineTransform> world;
};

struct NodeTransformValues {
  std::array<uint64_t, 4> source;
  NodeKey node;
  TransformMode mode;
  size_t component = 0;
  std::vector<uint64_t> selection;
  std::array<std::string, 3> values;
  std::optional<size_t> apply_pointer;
  std::shared_ptr<const std::vector<NodePlacementPreview>> preview;
  std::string error;
};

struct NodeGraph {
  std::vector<Node> nodes;
  size_t page = 0, pages = 1;
  std::optional<NodeKey> selected;
  std::optional<NodeGesture> move;
  std::optional<NodeCardPress> card_press;
  struct EditorPress {
    std::array<uint64_t, 4> source;
    NodeKey key;
    size_t pointer;
    int hit;
  };
  std::optional<EditorPress> editor_press;
  std::optional<NodeTransformDrag> drag;
  std::optional<NodeTransformValues> values;
  std::optional<NodeLink> link;
  std::optional<uint64_t> children_of;
  std::string name, parent, notice;
  CanvasTransform transform;
  TransformMode transform_mode = TransformMode::Move;
  size_t selection_count = 0;
  bool selecting = false;
  bool affine = false;
  bool editable = false, can_add_group = false, can_add_sculpt = false, has_children = false;
  bool has_shape_nodes = false, has_joint_nodes = false, has_material_nodes = false;
  bool can_edit_uv = false, can_edit_polygons = false, can_retopologize = false, can_remesh = false;
  bool can_cut = false, can_sculpt = false, can_paint = false, can_activate = false;
  bool can_show_active = false;
};

struct ToolControl {
  const char *label = nullptr;
  std::variant<Tool, SpatialCommand, VrParameter> action;
  bool enabled = false, active = false, resume_editing = false;
};

inline constexpr size_t object_node_page_size = 6;
inline constexpr int object_node_control_count = 6;
struct ObjectNode {
  uint64_t id = 0;
  std::string name;
  float value = 0;
  bool visible = true, locked = false;
  int parent = -1;
  std::string parent_name;
  std::string detail;
};
struct ObjectNodePress {
  std::array<uint64_t, 4> source;
  uint64_t object, node;
  uint32_t field;
  bool paint;
  size_t pointer;
  int hit;
  Page page;
  bool editable = true;
};
struct JointNavigation {
  uint32_t inspected = 0;
  std::optional<uint32_t> scope;
  int parent = -1;
  bool has_children = false;
};
struct ObjectNodeRename {
  std::array<uint64_t, 4> source;
  Page page;
  uint64_t object, node;
  uint32_t field;
  bool paint;
  detail::SpatialText text;
};
struct LayerDeleteReview {
  ObjectNodePress target;
  std::string name;
};
struct ShapeWeightDrag {
  std::array<uint64_t, 4> source;
  uint64_t session;
  size_t pointer;
  uint32_t target;
  float before, value;
};
struct ObjectNodeInspection {
  uint64_t content, node;
  Page page;
  uint32_t field;
  bool paint;
};
struct ObjectNodeWork {
  std::array<uint64_t, 4> source{};
  std::weak_ptr<const AssetWork> work;
};
struct ObjectNodeGraph {
  uint64_t object = 0, active = 0;
  uint32_t field = 0;
  bool paint = false, busy = false, editable = false, can_activate = false;
  bool can_edit_faces = false;
  bool can_open_expressions = false;
  bool can_brush_layer = false;
  std::optional<uint32_t> inspected_material;
  std::optional<ObjectNodeInspection> inspection;
  std::string inspected_name;
  std::string name, material, rename_name, edit_error;
  std::optional<ObjectNodeRename> rename;
  std::optional<LayerDeleteReview> delete_review;
  bool can_delete = false;
  ObjectNodeWork edit;
  bool edit_busy = false;
  size_t page = 0, pages = 1, count = 0;
  std::array<ObjectNode, object_node_page_size> nodes{};
  std::optional<ObjectNodePress> press;
  std::optional<ShapeWeightDrag> weight_drag;
  float shape_weight = 0;
  std::array<ToolControl, object_node_control_count> controls{};
  size_t control_count = 0;
  JointNavigation joints;
};

inline constexpr size_t history_page_size = 6;
inline constexpr size_t history_branch_limit = 6;
inline constexpr size_t history_follow_current = std::numeric_limits<size_t>::max();
struct HistoryTarget {
  std::string object, field, layer;
  std::optional<std::string> shape_key;
  std::string joint;
};
struct HistoryCard {
  uint64_t content = 0;
  int steps = 0; // Negative jumps undo and positive jumps redo.
  Edit edit = Edit::None;
  bool saved = false;
  size_t selected_count = 1;
  HistoryTarget target;
  std::string_view draft_edit{};
};
struct HistoryPress {
  std::array<uint64_t, 4> source;
  HistoryCard card;
  size_t pointer;
  int hit;
  uint64_t branch_tip = 0;
  std::shared_ptr<const TopologyHistory> draft_history{};
};
struct HistoryBranchCard {
  uint64_t tip = 0, fork = 0;
  Edit edit = Edit::None;
  HistoryTarget target;
  bool saved = false;
  size_t states = 0;
  size_t selected_count = 1;
};
struct HistoryGraphReturn {
  Page page;
  uint64_t active_object;
  std::array<uint64_t, 4> source;
};
struct HistoryTimeline {
  std::array<HistoryCard, history_page_size> cards{};
  size_t count = 0;
  size_t page = history_follow_current, pages = 1;
  std::optional<HistoryPress> press;
  std::array<HistoryBranchCard, history_branch_limit> branches{};
  size_t branch_count = 0;
  bool show_branches = false;
  uint64_t open_branch = 0;
  size_t branch_page = 0;
  std::optional<HistoryCard> fork;
  std::optional<HistoryGraphReturn> return_graph;
  DraftContext draft;
  std::shared_ptr<const TopologyHistory> draft_history;
  bool draft_ready = false, draft_follow_current = true;
};

inline constexpr size_t projection_page_size = 6;
inline constexpr int projection_control_count = 10;
struct ProjectionEntryPress {
  std::array<uint64_t, 4> source;
  uint64_t request;
  size_t pointer, index;
};
struct ProjectionPaintTarget {
  std::shared_ptr<const ProjectionView> projection;
  uint64_t generation, object, authority, layer;
  uint32_t field;
};
struct PaintBrushTarget {
  uint64_t object;
  uint32_t field;
  uint64_t layer;
  bool operator==(const PaintBrushTarget &) const = default;
};
struct SculptBrushTarget {
  uint64_t object;
  std::optional<uint64_t> layer; // Empty while editing the object's mask.
  bool operator==(const SculptBrushTarget &) const = default;
};
struct ToolsWork {
  std::array<uint64_t, 4> source;
  std::weak_ptr<const AssetWork> work;
};
struct ShapeBrushLocation {
  size_t key;
  std::optional<uint64_t> stroke_epoch;
};
struct ToolsLocation {
  uint64_t authority;
  std::optional<SculptBrushTarget> sculpt;
  std::optional<PaintBrushTarget> paint;
  std::optional<uint32_t> weight_joint;
  std::optional<ShapeBrushLocation> shape;
  std::optional<ToolsWork> work;
};
struct ProjectionTray {
  bool available = false, browser = false;
  uint64_t request = 0, directory_request = 0;
  size_t page = 0, pages = 1, entry_count = 0;
  std::optional<ProjectionEntryPress> press;
  std::optional<ProjectionPaintTarget> paint;
  bool can_paint = false;
  std::string paint_label;
  std::array<ToolControl, projection_control_count> controls{};
  size_t control_count = 0;
};
struct ProjectionLocation {
  std::array<uint64_t, 4> source;
  uint64_t request, directory_request;
  size_t page;
  std::optional<ProjectionPaintTarget> paint;
};

inline constexpr size_t texture_set_page_size = 6;
inline constexpr int texture_set_control_count = 6;
struct TextureSetPress {
  std::array<uint64_t, 4> source;
  uint64_t object;
  uint32_t set;
  size_t pointer;
  int hit;
  std::shared_ptr<const std::vector<uint64_t>> faces;
};
struct TextureSetTray {
  uint64_t object = 0;
  uint32_t active = 0;
  size_t page = 0, pages = 1, count = 0;
  bool available = false, picking = false, owns_face_pick = false, busy = false, can_select = false;
  bool return_to_materials = false;
  std::optional<TextureSetPress> press;
  std::array<uint64_t, 4> work_source{};
  std::weak_ptr<const AssetWork> work;
  bool membership_busy = false;
  std::array<ToolControl, texture_set_control_count> controls{};
  size_t control_count = 0;
};

struct TextureSetLocation {
  std::array<uint64_t, 4> source;
  uint32_t field;
  size_t page;
  bool return_to_materials;
  std::shared_ptr<const std::vector<uint64_t>> owned_faces;
  std::weak_ptr<const AssetWork> work;
};

inline constexpr size_t asset_source_page_size = 6;
struct AssetSourceRow {
  uint64_t object = 0;
  std::string name;
  bool selected = false, enabled = false;
};
struct BakePress {
  std::array<uint64_t, 4> source;
  uint64_t target, object;
  uint32_t field;
  size_t pointer, row;
  bool cages;
};
struct BakeCommandPress {
  std::array<uint64_t, 4> source;
  uint64_t target;
  uint32_t field;
  size_t pointer, slot;
  std::vector<uint64_t> donors;
  ObjectBakeSettings settings;
};
struct BakeTray {
  uint64_t target = 0;
  uint32_t field = 0;
  Page back = Page::Functions;
  size_t page = 0, pages = 1, count = 0;
  bool available = false, busy = false, cages = false, additive = false;
  std::string recipient, sources, cage;
  std::array<AssetSourceRow, asset_source_page_size> rows{};
  std::optional<BakePress> press;
  std::optional<BakeCommandPress> command_press;
  std::array<ToolControl, 8> controls{};
  std::weak_ptr<const AssetWork> work;
  std::array<uint64_t, 4> work_source{};
};

struct BakeLocation {
  std::array<uint64_t, 4> source;
  uint32_t field;
  Page back;
  size_t page;
  bool cages, additive;
  std::weak_ptr<const AssetWork> work;
};

struct SkinSourcePress {
  std::array<uint64_t, 4> source;
  uint64_t target, reference;
  size_t pointer, row;
  int method;
};
struct SkinCommandPress {
  std::array<uint64_t, 4> source;
  uint64_t target;
  SkinAuthoringOptions options;
  std::vector<uint64_t> targets;
  size_t pointer;
  bool cleanup, batch;
};
struct SkinTray {
  uint64_t target = 0, reference = 0;
  int method = 0;
  Page back = Page::Functions;
  size_t page = 0, pages = 1, count = 0, selected_count = 0;
  bool available = false, busy = false, batch = false, allow_batch = false, can_open_joints = false;
  bool cleanup = false, can_clean = false;
  std::string recipient, reference_name;
  std::array<AssetSourceRow, asset_source_page_size> rows{};
  std::optional<SkinSourcePress> press;
  std::optional<SkinCommandPress> command_press;
  std::array<ToolControl, 8> controls{};
  std::weak_ptr<const AssetWork> work;
  std::array<uint64_t, 4> work_source{};
};
struct SkinLocation {
  std::array<uint64_t, 4> source;
  uint64_t reference;
  int method;
  Page back;
  size_t page;
  bool batch, cleanup;
  std::weak_ptr<const AssetWork> work;
};

struct RigFitPress {
  std::array<uint64_t, 4> source;
  size_t pointer, row, entry;
  bool settings;
};
struct RigFitTray {
  uint64_t target = 0, generation = 0;
  Page back = Page::Functions;
  size_t page = 0, pages = 1, count = 0;
  bool available = false, settings = false, placing = false, busy = false, finished = false;
  bool can_apply = false, can_save = false;
  std::string name, summary, progress, apply;
  std::array<AssetSourceRow, asset_source_page_size> rows{};
  std::array<ToolControl, 8> controls{};
  std::optional<RigFitPress> press;
  struct ApplyPress {
    std::array<uint64_t, 4> source;
    std::shared_ptr<const RigFitView> draft;
    size_t pointer;
  };
  std::optional<ApplyPress> apply_press;
  std::optional<std::array<uint64_t, 4>> result_source;
  std::weak_ptr<const AssetWork> work;
  std::array<uint64_t, 4> work_source{};
};
struct RigFitLocation {
  std::array<uint64_t, 4> source;
  Page back;
  size_t page;
  bool finished;
  std::shared_ptr<const RigFitView> draft;
  std::weak_ptr<const AssetWork> work;
};

struct RemeshMode {
  VrParameter parameter;
  Edit edit;
  const char *label;
};
inline constexpr std::array remesh_modes{
    RemeshMode{VrParameter::SculptResolution, Edit::SculptResolution, "Sculpt resolution"},
    RemeshMode{VrParameter::VoxelSize, Edit::VoxelRemesh, "Voxel remesh"},
    RemeshMode{VrParameter::TriangleEdge, Edit::IsotropicRemesh, "Isotropic remesh"}};
struct RemeshPress {
  std::array<uint64_t, 4> source{};
  size_t pointer;
  int hit;
  float value;
};
struct RemeshTray {
  std::array<uint64_t, 4> source{};
  std::array<bool, remesh_modes.size()> enabled{};
  Page back = Page::Functions;
  std::string object, error;
  VrControlState dimension;
  size_t mode = 0;
  uint64_t result = 0;
  bool available = false, busy = false, can_apply = false;
  std::weak_ptr<const AssetWork> work;
  std::optional<RemeshPress> press;
};

inline constexpr std::array procedural_controls{
    VrParameter::ProceduralPattern, VrParameter::ProceduralFace, VrParameter::ProceduralGrid,
    VrParameter::ProceduralCoverage, VrParameter::ProceduralDepth, VrParameter::ProceduralSeed};
struct ProceduralTray {
  std::array<uint64_t, 4> source{};
  uint64_t object = 0;
  Page back = Page::Functions;
  ProceduralSculptOptions options;
  double depth_mm = 0;
  bool available = false, busy = false, can_apply = false, rebase = false;
  std::weak_ptr<const AssetWork> work;
  struct ApplyPress {
    std::array<uint64_t, 4> source;
    uint64_t object;
    size_t pointer;
    ProceduralSculptOptions options;
  };
  std::optional<ApplyPress> applying;
};
struct ProceduralLocation {
  std::array<uint64_t, 4> source;
  Page back;
  ProceduralSculptOptions options;
  std::weak_ptr<const AssetWork> work;
  std::optional<Page> result;
};

enum class FileMode { Import, Options, Export, Projects };
struct FilePress {
  std::array<uint64_t, 4> source;
  uint64_t request;
  size_t pointer, row, entry;
  FileMode mode;
  int hit;
  std::shared_ptr<const ImportView> import{};
};
struct FileControl {
  std::string label;
  bool enabled = false;
};
struct FileNameDraft {
  std::array<uint64_t, 4> source;
  uint64_t request;
  size_t pointer;
  detail::SpatialText name;
  std::string destination, error;
};
struct FilesTray {
  static constexpr size_t new_project_slot = 3;
  static constexpr size_t show_import_slot = 3;
  static constexpr size_t save_as_slot = 4;
  FileMode mode = FileMode::Import;
  Page back = Page::Functions;
  uint64_t request = 0;
  uint64_t imported_object = 0;
  size_t page = 0, pages = 1, count = 0, format = 0;
  bool available = false, scanning = false, importing = false, rebase = false, can_recover = false;
  bool exporting = false, can_cancel_export = false, can_apply = false;
  bool can_review_open = false, can_save_before_open = false, creating_project = false;
  bool saving_project = false;
  std::string folder, selection, destination, status, error, apply, save_path;
  std::array<AssetSourceRow, asset_source_page_size> rows{};
  std::array<FileControl, 8> controls{};
  std::optional<FilePress> press;
  std::optional<FilePress> open_review;
  std::optional<FilePress> new_review;
  std::optional<FileNameDraft> save_as;
  std::weak_ptr<const AssetWork> work;
  std::weak_ptr<ExportWork> export_work;
};

struct FilesLocation {
  std::array<uint64_t, 4> source;
  std::shared_ptr<const ImportView> browser;
  std::weak_ptr<const AssetWork> work;
  std::weak_ptr<ExportWork> export_work;
  uint64_t imported_object;
  size_t page, format;
  Page back;
  FileMode mode;
  bool creating_project, saving_project;
};

struct RecoveryTray {
  struct Press {
    std::array<uint64_t, 4> source;
    size_t pointer, row;
    int hit;
  };
  uint64_t catalog = 0;
  size_t page = 0, pages = 1, count = 0;
  std::array<AssetSourceRow, asset_source_page_size> rows{};
  std::optional<size_t> selected;
  std::optional<Press> press;
  std::optional<std::array<uint64_t, 4>> confirmation;
  std::string selection, source_path, save_path, error;
  bool busy = false, restoring = false, can_refresh = false, can_restore = false, can_save = false;
  std::weak_ptr<const AssetWork> work;
};

struct RecoveryLocation {
  std::array<uint64_t, 4> source;
  uint64_t catalog;
  size_t page;
  std::optional<size_t> selected;
  std::weak_ptr<const AssetWork> work;
};

struct AvatarPress {
  std::array<uint64_t, 4> source;
  uint64_t instance, object;
  size_t pointer, row;
};
struct AvatarApplyWork {
  std::array<uint64_t, 4> source;
  std::weak_ptr<const AssetWork> work;
};

struct AvatarTray {
  uint64_t instance = 0, target = 0;
  size_t page = 0, pages = 1, count = 0;
  bool available = false, can_copy_style = false, busy = false;
  std::string name, part;
  std::array<AssetSourceRow, asset_source_page_size> rows{};
  std::array<ToolControl, 8> controls{};
  std::optional<AvatarPress> press;
  std::optional<AvatarApplyWork> apply;
};

struct ExpressionTray {
  struct Press {
    size_t pointer, row, selected;
    int hit;
    float weight;
    Vrm1ExpressionShapeTarget binding;
  };
  uint64_t session = 0;
  Page back = Page::Avatar;
  size_t page = 0, pages = 1, count = 0, selected = 0, catalog_page = 0;
  std::array<AssetSourceRow, asset_source_page_size> rows{};
  std::array<Vrm1ExpressionShapeTarget, asset_source_page_size> binding_targets{};
  std::array<std::string, asset_source_page_size> binding_details;
  std::string name, error;
  float weight = 0;
  bool binary = false, ready = false, has_weights = false, busy = false;
  bool can_show_bindings = false, inspecting_bindings = false;
  std::optional<Press> press;
  std::array<uint64_t, 4> work_source{};
  std::weak_ptr<const AssetWork> work;
};

struct ExpressionApplyLocation {
  std::array<uint64_t, 4> source;
  Page back;
  std::weak_ptr<const AssetWork> work;
};

struct CreatorPress {
  size_t pointer, field;
  int hit;
  float before;
};
struct CreatorTray {
  Page back = Page::Functions;
  HumanoidControls controls;
  std::optional<HumanoidPreset> preset = HumanoidPreset::Neutral;
  std::string name = "Humanoid", error;
  std::array<uint64_t, 4> source{};
  size_t field = 0, page = 0;
  uint64_t instance = 0;
  bool available = false, busy = false, can_save = false;
  std::optional<CreatorPress> press;
  struct ApplyPress {
    std::array<uint64_t, 4> source;
    uint64_t object;
    size_t pointer;
    HumanoidControls controls;
    std::string name;
  };
  std::optional<ApplyPress> applying;
  std::optional<std::array<uint64_t, 4>> result_source;
  std::weak_ptr<const AssetWork> work;
};

struct AvatarLocation {
  uint64_t instance, target;
  size_t page;
  std::optional<AvatarApplyWork> apply;
};

enum class NodeAction { Rename, Visibility, Lock, Duplicate, Delete, Show, Unlock, Ungroup, Count };
inline constexpr std::array batch_node_actions{NodeAction::Visibility, NodeAction::Show,
    NodeAction::Lock, NodeAction::Unlock, NodeAction::Duplicate, NodeAction::Delete};
inline constexpr std::array group_node_actions{NodeAction::Rename, NodeAction::Ungroup};
struct NodeActions {
  NodeKey target;
  std::vector<uint64_t> selection;
  std::array<uint64_t, 4> source{};
  std::string name, destination, error;
  std::array<bool, size_t(NodeAction::Count)> enabled{};
  std::optional<detail::SpatialText> rename;
  std::optional<NodeAction> review;
  std::optional<size_t> confirm_pointer;
  std::weak_ptr<const AssetWork> work;
  size_t pointer = 0;
  bool busy = false;
  bool available = false, visible = true, locked = false;
};

struct NodeActionsLocation {
  NodeKey target;
  std::vector<uint64_t> selection;
  std::array<uint64_t, 4> source;
  std::weak_ptr<const AssetWork> work;
  std::optional<detail::SpatialText> rename;
  std::string rename_error;
};

struct SculptCreation {
  struct Press { size_t pointer; int hit; };
  std::array<uint64_t, 4> source{};
  uint64_t parent = 0;
  std::string destination;
  std::optional<Press> press;
  std::weak_ptr<const AssetWork> work;
  bool busy = false;
};

inline constexpr size_t selection_page_size = 6;
struct SelectionPress {
  std::array<uint64_t, 4> source{};
  NodeKey target;
  size_t pointer;
  std::optional<int> hit; // A scene pick has no tray control.
  bool toggle;
  Page page = Page::Selection;
};
struct SelectionTray {
  struct NodeTarget {
    std::array<uint64_t, 4> source;
    NodeKey key;
  };
  std::array<ObjectHierarchyRow, selection_page_size> rows;
  std::optional<SelectionPress> press;
  std::optional<NodeTarget> node_target, revealed_node;
  std::optional<NodeKey> reveal_pending;
  size_t count = 0, page = 0, pages = 1;
  uint64_t isolated = 0;
  bool multi = false, can_select_visible = false, can_clear = false, can_toggle_isolation = false, can_show_active = false;
};

struct SelectionLocation {
  size_t page;
  bool multi;
  std::optional<SelectionTray::NodeTarget> node_target, revealed_node;
};

struct BrushSlider {
  VrControlState control;
  bool enabled = false;
};
struct BrushSliderPress {
  std::array<uint64_t, 4> source{};
  VrParameter parameter;
  size_t pointer, index;
  float before, fraction;
};

struct View {
  CanvasTransform panel;
  Page page = Page::Tools;
  size_t owner = 0;
  bool topology_return_to_nodes = false;
  std::array<int, 2> hover{-1, -1};
  std::array<bool, 2> ready{};
  size_t undo = 0, redo = 0;
  Edit previous_edit = Edit::None, next_edit = Edit::None;
  HistoryTimeline history;
  SelectionTray selection_tray;
  NodeGraph graph;
  ObjectNodeGraph object_nodes;
  std::optional<NodeDocumentPress> document_press;
  std::array<bool, node_document_commands.size()> document_enabled{};
  ProjectionTray projection;
  TextureSetTray texture_sets;
  BakeTray bake;
  SkinTray skin;
  RigFitTray fit;
  RemeshTray remesh;
  ProceduralTray procedural;
  FilesTray files;
  RecoveryTray recovery;
  AvatarTray avatar;
  ExpressionTray expressions;
  CreatorTray creator;
  NodeActions node_actions;
  std::optional<size_t> name_use_pointer;
  SculptCreation sculpt_creation;
  std::array<ToolControl, 12> tool_controls;
  size_t tool_count = 0;
  std::string tool_context;
  std::array<BrushSlider, 3> brush_sliders;
  size_t brush_slider_count = 0;
  std::optional<BrushSliderPress> brush_slider_press;
  bool sculpt_available = false, sculpt_save_available = false;
  std::optional<SculptBrushTarget> sculpt_target;
  std::optional<ToolsWork> tools_work;
  bool tools_busy = false;
  bool tools_layers = false, tools_materials = false;
  struct SculptStroke {
    size_t pointer;
    uint64_t generation, object, edit_authority;
  };
  std::optional<SculptStroke> sculpt_stroke;
  std::optional<PaintBrushTarget> paint_target;
  std::optional<size_t> contact_paint_pointer;
  bool paint_available = false, paint_save_available = false, contact_paint_finishing = false;
  struct ShapeBrush {
    std::optional<uint64_t> object;
    std::optional<size_t> pointer;
    bool available = false, finishing = false, can_save = false;
  } shape_brush;
  struct WeightPaint {
    std::optional<uint64_t> object;
    std::optional<size_t> pointer;
    bool available = false, can_start = false, can_save = false, finishing = false, can_cancel = false;
  } weight_paint;
  DraftContext draft;
  std::optional<size_t> retopology_pointer;
  std::optional<size_t> cut_placing;
  struct CutPress {
    uint64_t request;
    size_t pointer;
    int hit;
  };
  std::optional<CutPress> cut_press;
  bool cut_available = false, cut_committing = false, functions_work = false;
  std::array<ToolControl, 12> function_controls;
  size_t function_count = 0;
  std::string draft_status;
};

// Persist the tray's browsing context and authenticated draft or job. A
// reopened tray rebuilds its controls and receives fresh controller input.
struct TrayLocation {
  Page page;
  DraftContext draft;
  uint64_t generation, active_object, content;
  std::optional<NodeKey> node;
  std::optional<NodeTransformValues> node_values;
  std::optional<NodeLinkLocation> node_link;
  std::optional<uint64_t> children_of;
  struct ObjectGraph {
    uint64_t object, active;
    size_t page;
    uint32_t field, inspected_joint;
    std::optional<uint32_t> inspected_material, joint_scope;
    bool paint;
    std::optional<ObjectNodeInspection> inspection;
    std::optional<ObjectNodeRename> rename;
    std::string rename_error;
  } object_graph;
  std::optional<ObjectNodeWork> object_work;
  std::optional<TextureSetLocation> texture_sets;
  std::optional<ProjectionLocation> projection;
  std::optional<ToolsLocation> tools;
  std::optional<uint64_t> contact_paint_epoch;
  size_t graph_page;
  SelectionLocation selection;
  size_t history_page, branch_page;
  uint64_t branch;
  std::optional<HistoryGraphReturn> history_return_graph;
  TransformMode transform_mode;
  bool graph_selecting, show_branches, topology_return_to_nodes;
  bool history_follow_draft;
  std::optional<RemeshTray> remesh;
  std::optional<BakeLocation> bake;
  std::optional<SkinLocation> skin;
  std::optional<RigFitLocation> fit;
  std::optional<ProceduralLocation> procedural;
  std::optional<CreatorTray> creator;
  std::optional<AvatarLocation> avatar;
  std::optional<ExpressionApplyLocation> expression_apply;
  std::optional<SculptCreation> sculpt_creation;
  std::optional<NodeActionsLocation> node_actions;
  std::optional<FilesLocation> files;
  std::optional<RecoveryLocation> recovery;
};

struct Resume {
  std::shared_ptr<const View> view;
  std::array<uint64_t, 4> source;
  uint64_t object;
  uint32_t field;
  size_t owner;
  size_t pointer;
  VrParameter parameter;
  std::weak_ptr<const AssetWork> work;
  bool avatar_editor = false;
  bool avatar_apply = false;
  bool uv_parked = false;
};

struct Tile {
  float x, y, width, height;
  bool contains(float u, float v) const {
    return x <= u && u < x + width && y <= v && v < y + height;
  }
};

inline constexpr Tile root_selection{.02f, .02f, .30f, .08f};
inline constexpr Tile root_view{.34f, .02f, .20f, .08f};
inline constexpr Tile root_tab{.56f, .02f, .17f, .08f};
inline constexpr Tile root_hierarchy{.75f, .02f, .23f, .08f};
inline constexpr Tile close_tab{.82f, .03f, .15f, .09f};
inline constexpr Tile projection_tab{.49f, .03f, .31f, .09f};
inline constexpr Tile sculpt_with_tray_tile = projection_tab;
inline constexpr Tile history_branches_tab{.49f, .03f, .31f, .09f};
inline constexpr Tile layers_tab{.615f, .03f, .185f, .09f};
inline constexpr Tile shapes_tab{.248f, .03f, .207f, .09f};
inline constexpr Tile joints_tab{.025f, .03f, .20f, .09f};
inline constexpr Tile layer_brush_tile = joints_tab;
inline constexpr Tile node_sculpt_tile = joints_tab;
inline constexpr Tile tools_materials_tab = shapes_tab;
inline constexpr Tile materials_tab{.461f, .03f, .147f, .09f};
inline constexpr Tile texture_sets_tab{.35f, .887f, .30f, .079f};
inline constexpr Tile paint_with_tray_tile{.03f, .887f, .30f, .079f};
inline constexpr Tile paint_tray_save_tile{.67f, .887f, .30f, .079f};
inline constexpr Tile weight_tray_cancel_tile{.35f, .887f, .30f, .079f};
inline constexpr std::array<const char *, 5> tabs{"Tools", "Functions", "Selection", "History", "Nodes"};
inline constexpr std::array<const char *, 4> tools{"Clay", "Carve", "Smooth", "Flatten"};
enum SelectionControl { SelectDirect, SelectGhost, SelectFloating, SelectMulti, SelectVisible, SelectClear, SelectIsolate,
                        selection_control_count };
inline constexpr Tile selection_control(size_t i) {
  if (i == SelectIsolate) return {.49f, .03f, .31f, .09f};
  return {.03f + float(i % 3) * .32f, .298f + float(i / 3) * .079f, .30f, .068f};
}
inline constexpr Tile selection_disclosure_tile(size_t i) {
  return {.03f, .457f + float(i) * .071f, .11f, .063f};
}
inline constexpr Tile selection_row_tile(size_t i, bool group) {
  const auto top = selection_disclosure_tile(i).y;
  return group ? Tile{.15f, top, .65f, .063f} : Tile{.03f, top, .77f, .063f};
}
inline constexpr Tile selection_inspect_tile(size_t i) {
  return {.81f, selection_disclosure_tile(i).y, .16f, .063f};
}
inline constexpr Tile selection_page_tile(bool next) {
  return {next ? .72f : .03f, .897f, .25f, .073f};
}
inline constexpr Tile tab(size_t i) { return {.025f + float(i) * .193f, .17f, .18f, .1f}; }
inline constexpr Tile slot(size_t i) { return {.03f+float(i%2)*.48f, .34f+float(i/2)*.15f, .46f, .12f}; }
inline constexpr Tile tool_slot(size_t i) { return {.03f+float(i%3)*.32f, .325f+float(i/3)*.123f, .30f, .10f}; }
inline constexpr Tile brush_slider_tile(size_t i) { return {.03f + float(i) * .32f, .809f, .30f, .067f}; }
inline constexpr float brush_slider_inset = .02f;
inline float brush_slider_fraction(size_t i, float u) {
  const auto box = brush_slider_tile(i);
  return std::clamp((u - box.x - brush_slider_inset) / (box.width - 2 * brush_slider_inset), 0.f, 1.f);
}
inline constexpr Tile function_slot(const View &view, size_t i) {
  return view.draft.kind == Draft::None ? slot(i) : tool_slot(i);
}
inline bool object_nodes_page(Page page) {
  return page == Page::Layers || page == Page::Shapes || page == Page::Joints || page == Page::Materials;
}
inline bool node_document_page(Page page) { return page == Page::Nodes || object_nodes_page(page); }
inline bool node_scene_selection(const View &view) {
  const auto &graph = view.graph;
  return view.page == Page::Nodes && view.draft.kind == Draft::None && graph.selecting &&
      !graph.link && !graph.drag && !graph.move && !graph.values && !graph.card_press && !graph.editor_press;
}
inline bool workspace_document_controls(const View &view) {
  return node_document_page(view.page) || (view.page == Page::Projection && view.projection.paint) ||
      (view.page == Page::History && view.draft.kind == Draft::None);
}
inline const detail::SpatialText *workspace_name_keyboard(const View &view) {
  if (view.page == Page::NodeActions && view.node_actions.rename) return &*view.node_actions.rename;
  if (object_nodes_page(view.page) && view.object_nodes.rename) return &view.object_nodes.rename->text;
  return nullptr;
}
inline const detail::SpatialText *workspace_keyboard(const View &view) {
  if (view.page == Page::Files && !view.files.importing && view.files.save_as &&
      view.files.save_as->destination.empty())
    return &view.files.save_as->name;
  return workspace_name_keyboard(view);
}
inline bool tab_enabled(const View &view, Page page) {
  if (view.contact_paint_pointer || view.tools_busy || view.weight_paint.pointer || view.weight_paint.finishing)
    return false;
  if (view.cut_committing || view.functions_work) return false;
  if (view.page == Page::Projection && view.projection.paint) return false;
  if (view.page == Page::TextureSets && (view.texture_sets.picking || view.texture_sets.busy)) return false;
  if (view.page == Page::Bake && view.bake.busy) return false;
  if (view.page == Page::Skin && view.skin.busy) return false;
  if (view.page == Page::Avatar && view.avatar.busy) return false;
  if (view.page == Page::RigFit || view.page == Page::Remesh || view.page == Page::Procedural) return false;
  if (view.page == Page::Files || view.page == Page::Recovery || view.page == Page::Creator ||
      view.page == Page::NodeActions || view.page == Page::AddSculpt || view.page == Page::Expressions) return false;
  if (object_nodes_page(view.page) && (view.object_nodes.busy || view.object_nodes.delete_review)) return false;
  return view.draft.kind == Draft::None || (page != Page::Selection && page != Page::Nodes);
}
inline constexpr Tile history_node(size_t i) { return {.03f+float(i)*.32f, .44f, .30f, .17f}; }
inline constexpr Tile history_save_tile{.025f, .03f, .22f, .09f};
inline constexpr Tile history_projects_tile{.26f, .03f, .20f, .09f};
inline constexpr Tile history_return_tile{.31f, .277f, .38f, .056f};
inline constexpr int close_hit = int(tabs.size()), projection_tab_hit = close_hit + 1,
                     texture_sets_tab_hit = projection_tab_hit + 1, layers_tab_hit = texture_sets_tab_hit + 1,
                     shapes_tab_hit = layers_tab_hit + 1, joints_tab_hit = shapes_tab_hit + 1,
                     materials_tab_hit = joints_tab_hit + 1, bake_entry_hit = materials_tab_hit + 1,
                     skin_entry_hit = bake_entry_hit + 1, fit_entry_hit = skin_entry_hit + 1,
                     files_entry_hit = fit_entry_hit + 1, avatar_entry_hit = files_entry_hit + 1,
                     creator_entry_hit = avatar_entry_hit + 1, node_actions_entry_hit = creator_entry_hit + 1,
                     remesh_entry_hit = node_actions_entry_hit + 1, cut_entry_hit = remesh_entry_hit + 1,
                     procedural_entry_hit = cut_entry_hit + 1, recovery_entry_hit = procedural_entry_hit + 1,
                     sculpt_with_tray_hit = recovery_entry_hit + 1,
                     paint_with_tray_hit = sculpt_with_tray_hit + 1,
                     weights_with_tray_hit = paint_with_tray_hit + 1,
                     weight_tray_save_hit = weights_with_tray_hit + 1,
                     weight_tray_cancel_hit = weight_tray_save_hit + 1,
                     shape_brush_toggle_hit = weight_tray_cancel_hit + 1,
                     shape_brush_graph_hit = shape_brush_toggle_hit + 1,
                     shape_brush_save_hit = shape_brush_graph_hit + 1,
                     shape_brush_cancel_hit = shape_brush_save_hit + 1,
                     tools_layers_hit = shape_brush_cancel_hit + 1,
                     layer_brush_hit = tools_layers_hit + 1,
                     sculpt_tray_save_hit = layer_brush_hit + 1,
                     tools_cancel_work_hit = sculpt_tray_save_hit + 1,
                     tools_save_work_hit = tools_cancel_work_hit + 1,
                     node_sculpt_hit = tools_save_work_hit + 1,
                     node_paint_hit = node_sculpt_hit + 1,
                     tools_materials_hit = node_paint_hit + 1,
                     first_slot = tools_materials_hit + 1;
inline constexpr int brush_slider_first = first_slot + 12;
inline constexpr int selection_first_row = first_slot + selection_control_count,
                     selection_first_disclosure = selection_first_row + int(selection_page_size),
                     selection_first_inspect = selection_first_disclosure + int(selection_page_size),
                     selection_previous = selection_first_inspect + int(selection_page_size),
                     selection_next = selection_previous + 1;
inline constexpr size_t selection_hit_row(int hit) {
  const auto base = hit >= selection_first_inspect ? selection_first_inspect :
      hit >= selection_first_disclosure ? selection_first_disclosure : selection_first_row;
  return size_t(hit - base);
}
inline constexpr int projection_entry_first = first_slot + projection_control_count;
inline constexpr int projection_previous = projection_entry_first + int(projection_page_size),
                     projection_next = projection_previous + 1,
                     projection_paint_toggle = projection_next + 1,
                     contact_paint_save_hit = projection_paint_toggle + 1,
                     contact_paint_cancel_hit = contact_paint_save_hit + 1;
inline constexpr Tile projection_paint_tile{.03f, .89f, .30f, .079f};
inline constexpr Tile projection_entry_tile(size_t i) {
  return {.03f, .327f + float(i) * .075f, .94f, .066f};
}
inline constexpr Tile projection_control_tile(const ProjectionTray &tray, size_t i) {
  return tray.browser ? Tile{.03f + float(i) * .32f, .79f, .30f, .079f} : tool_slot(i);
}
inline constexpr Tile projection_page_tile(bool next) {
  return {next ? .67f : .03f, .89f, .30f, .079f};
}
inline constexpr int texture_set_first = first_slot + texture_set_control_count;
inline constexpr int texture_set_previous = texture_set_first + int(texture_set_page_size),
                     texture_set_next = texture_set_previous + 1,
                     texture_set_cancel_work = texture_set_next + 1,
                     texture_set_save_work = texture_set_cancel_work + 1;
inline constexpr Tile texture_set_tile(size_t i) {
  return {.03f + float(i % 2) * .48f, .335f + float(i / 2) * .101f, .46f, .084f};
}
inline constexpr Tile texture_set_control_tile(size_t i) {
  return {.03f + float(i % 3) * .32f, .684f + float(i / 3) * .092f, .30f, .079f};
}
inline constexpr size_t history_first_card = 3, history_older = history_first_card + history_page_size,
                        history_newer = history_older + 1;
inline constexpr int history_branches_hit = first_slot + int(history_newer) + 1;
inline constexpr int history_branch_first = history_branches_hit + 1;
inline constexpr int history_browse_first = history_branch_first + int(history_branch_limit);
inline constexpr int history_restore_fork_hit = history_browse_first + int(history_branch_limit);
inline constexpr int history_return_hit = history_restore_fork_hit + 1;
inline constexpr Tile history_fork_tile{.34f, .488f, .32f, .092f};
inline constexpr Tile history_branch_tile(size_t i) {
  return {.03f, .344f + float(i) * .100f, .94f, .087f};
}
inline constexpr Tile history_browse_tile(size_t i) {
  const auto row = history_branch_tile(i);
  return {.76f, row.y, .21f, row.height};
}
inline constexpr Tile history_card_tile(size_t i) {
  return {.03f + float(i % 3) * .32f, .648f + float(i / 3) * .105f, .30f, .092f};
}
inline constexpr Tile history_page_tile(bool newer) {
  return {newer ? .67f : .03f, .89f, .30f, .079f};
}
inline constexpr size_t graph_page_size = 6;
enum GraphAction { PageBack, PageForward, Parent, XDown, XUp, YDown, YUp, ZDown, ZUp, AddGroup,
                   MoveMode, RotateMode, ScaleMode, ScaleDown, ScaleUp, DragTransform,
                   ShowChildren, ShowParent, SelectObjects, ClearObjects, AddSculpt, SetTransformValues, EditUvs, EditPolygons,
                   Retopologize, MakeActive };
inline constexpr int graph_first_node = MakeActive + 1;
inline constexpr int node_document_first = first_slot + graph_first_node + int(graph_page_size) + 1;

inline bool show_layers_tab(const View &view) {
  return object_nodes_page(view.page) || (view.page == Page::Nodes && view.graph.selected &&
      !view.graph.selecting && !view.graph.selected->group && !view.graph.link && !view.graph.drag);
}
inline bool show_shapes_tab(const View &view) {
  return view.page == Page::Nodes && view.graph.has_shape_nodes && show_layers_tab(view);
}
inline bool show_joints_tab(const View &view) {
  return view.page == Page::Nodes && view.graph.has_joint_nodes && show_layers_tab(view);
}
inline bool show_materials_tab(const View &view) {
  return view.page == Page::Nodes && view.graph.has_material_nodes && show_layers_tab(view);
}
inline constexpr int object_node_first = first_slot + object_node_control_count;
inline constexpr int object_node_previous = object_node_first + int(object_node_page_size), object_node_next = object_node_previous + 1,
                     object_node_activate = object_node_next + 1, joint_parent = object_node_activate + 1,
                     joint_children = joint_parent + 1, joint_all = joint_children + 1,
                     material_layers = joint_all + 1, material_faces = material_layers + 1,
                     object_node_rename = material_faces + 1, object_node_cancel_edit_work = object_node_rename + 1,
                     object_node_save_edit = object_node_cancel_edit_work + 1,
                     layer_delete_hit = object_node_save_edit + 1, layer_delete_cancel = layer_delete_hit + 1,
                     layer_delete_confirm = layer_delete_cancel + 1, shape_expressions_hit = layer_delete_confirm + 1;
inline constexpr Tile object_node_rename_tile{.67f, .123f, .30f, .044f};
inline constexpr Tile layer_delete_tile{.35f, .123f, .30f, .044f};
inline constexpr Tile object_node_parent_tile{.24f, .295f, .52f, .09f};
inline constexpr Tile joint_parent_tile{.03f, .30f, .18f, .079f};
inline constexpr Tile joint_children_tile{.79f, .30f, .18f, .079f};
inline constexpr Tile joint_all_tile{.35f, .89f, .30f, .079f};
inline constexpr Tile material_layers_tile{.03f, .30f, .18f, .079f};
inline constexpr Tile material_faces_tile{.79f, .30f, .18f, .079f};
inline constexpr Tile material_bake_tile{.35f, .89f, .30f, .079f};
inline constexpr Tile shape_expressions_tile{.77f, .30f, .20f, .079f};
inline constexpr Tile function_skin_tile{.35f, .919f, .30f, .065f};
inline constexpr Tile function_cut_tile{.03f, .28f, .30f, .055f};
inline constexpr Tile node_cut_tile{.265f, .695f, .173f, .045f};
inline constexpr Tile node_cut_button(const NodeGraph &graph) {
  return graph.can_activate ? Tile{.46f, .695f, .173f, .045f} : node_cut_tile;
}
inline constexpr Tile node_paint_tile{.47f, .64f, .13f, .048f};
inline constexpr std::array<Tile, node_document_commands.size()> node_document_tiles{{
    {.03f, .64f, .20f, .048f}, {.25f, .64f, .20f, .048f}, {.74f, .64f, .23f, .048f}}};
inline constexpr Tile node_document_tile(Page page, size_t i) {
  auto tile = node_document_tiles[i];
  if (page != Page::Nodes) tile.y = .392f;
  return tile;
}
inline constexpr Tile contact_paint_cancel_tile(Page page) {
  return page == Page::Projection ? node_document_tile(page, 0) : weight_tray_cancel_tile;
}
inline constexpr Tile function_procedural_tile{.35f, .28f, .30f, .055f};
inline constexpr Tile layer_procedural_tile{.03f, .30f, .18f, .079f};
inline constexpr Tile joint_skin_tile{.40f, .03f, .20f, .09f};
inline constexpr Tile skin_joints_tile{.49f, .03f, .31f, .09f};
inline constexpr Tile skin_back_tile{.31f, .03f, .17f, .09f};
inline constexpr Tile skin_cleanup_tile{.03f, .03f, .26f, .09f};
inline constexpr Tile skin_method_tile(size_t i) { return {.025f + float(i) * .193f, .295f, .18f, .08f}; }
inline constexpr std::array<const char *, 5> skin_methods{"Legacy auto", "Transfer", "Anatomical", "Surface heat", "Volume"};
inline constexpr Tile asset_tray_back_tile{.49f, .03f, .31f, .09f};
inline constexpr Tile bake_sources_tile{.03f, .295f, .29f, .08f};
inline constexpr Tile bake_cages_tile{.35f, .295f, .30f, .08f};
inline constexpr Tile bake_additive_tile{.68f, .295f, .29f, .08f};
inline constexpr Tile asset_tray_cancel_tile{.03f, .73f, .46f, .10f};
inline constexpr Tile asset_tray_save_tile{.51f, .73f, .46f, .10f};
inline constexpr int cut_cancel_work_hit = first_slot, cut_save_hit = first_slot + 1;
inline constexpr int functions_save_work_hit = first_slot + 2, functions_cancel_work_hit = first_slot + 3;
inline constexpr Tile procedural_apply_tile{.35f, .75f, .30f, .093f};
inline constexpr Tile procedural_layers_tile{.03f, .887f, .30f, .079f};
inline constexpr Tile procedural_save_tile{.67f, .887f, .30f, .079f};
inline constexpr int procedural_next_seed_hit = first_slot + int(procedural_controls.size()),
                     procedural_back_hit = procedural_next_seed_hit + 1, procedural_apply_hit = procedural_back_hit + 1,
                     procedural_layers_hit = procedural_apply_hit + 1, procedural_save_hit = procedural_layers_hit + 1,
                     procedural_cancel_work_hit = procedural_save_hit + 1;
inline constexpr Tile asset_source_tile(size_t i) {
  return {.03f + float(i % 3) * .32f, .451f + float(i / 3) * .107f, .30f, .09f};
}
inline constexpr Tile asset_tray_control_tile(size_t i) {
  return {.03f + float(i % 4) * .241f, .698f + float(i / 4) * .086f, .222f, .071f};
}
inline constexpr size_t bake_clear_slot = 5, bake_apply_slot = 6;
inline constexpr int bake_sources_hit = first_slot + 8, bake_cages_hit = bake_sources_hit + 1,
                     bake_additive_hit = bake_cages_hit + 1, bake_back_hit = bake_additive_hit + 1,
                     bake_back_page = bake_back_hit + 1, bake_next_page = bake_back_page + 1,
                     bake_cancel_hit = bake_next_page + 1, bake_save_hit = bake_cancel_hit + 1,
                     bake_first_row = bake_save_hit + 1;
inline constexpr size_t skin_scope_slot = 5, skin_run_slot = 6;
inline constexpr int skin_first_method = first_slot + 8, skin_back_hit = skin_first_method + int(skin_methods.size()),
                     skin_joints_hit = skin_back_hit + 1, skin_back_page = skin_joints_hit + 1,
                     skin_next_page = skin_back_page + 1, skin_cancel_hit = skin_next_page + 1,
                     skin_save_hit = skin_cancel_hit + 1, skin_cleanup_hit = skin_save_hit + 1,
                     skin_first_row = skin_cleanup_hit + 1;
inline constexpr Tile function_fit_tile{.03f, .919f, .30f, .065f};
inline constexpr Tile joint_fit_tile{.23f, .03f, .16f, .09f};
inline constexpr Tile fit_mode_tile{.32f, .03f, .23f, .09f};
inline constexpr Tile fit_back_tile{.57f, .03f, .23f, .09f};
inline constexpr Tile fit_apply_tile{.35f, .887f, .30f, .079f};
inline constexpr int fit_mode_hit = first_slot + 8, fit_back_hit = fit_mode_hit + 1,
                     fit_apply_hit = fit_back_hit + 1, fit_previous_hit = fit_apply_hit + 1,
                     fit_next_hit = fit_previous_hit + 1, fit_cancel_work_hit = fit_next_hit + 1,
                     fit_save_hit = fit_cancel_work_hit + 1, fit_first_row = fit_save_hit + 1;
inline constexpr Tile remesh_entry_tile{.49f, .03f, .31f, .09f};
inline constexpr Tile node_remesh_tile{.204f, .123f, .126f, .044f};
inline constexpr Tile remesh_back_tile = remesh_entry_tile;
inline constexpr Tile remesh_mode_tile(size_t i) { return {.03f + float(i) * .32f, .355f, .30f, .09f}; }
inline constexpr Tile remesh_decrease_tile{.03f, .60f, .145f, .091f}, remesh_increase_tile{.825f, .60f, .145f, .091f};
inline constexpr Tile remesh_slider_tile{.195f, .60f, .61f, .091f};
inline constexpr float remesh_slider_inset = .02f;
inline float remesh_slider_fraction(float u) {
  return (u - remesh_slider_tile.x - remesh_slider_inset) / (remesh_slider_tile.width - 2 * remesh_slider_inset);
}
inline constexpr Tile remesh_apply_tile{.35f, .775f, .30f, .09f};
inline constexpr Tile remesh_result_nodes_tile = slot(0);
inline constexpr Tile remesh_result_again_tile = slot(1);
inline constexpr Tile remesh_result_save_tile = slot(2);
inline constexpr int remesh_back_hit = first_slot, remesh_decrease_hit = remesh_back_hit + 1,
                     remesh_increase_hit = remesh_decrease_hit + 1, remesh_slider_hit = remesh_increase_hit + 1,
                     remesh_apply_hit = remesh_slider_hit + 1, remesh_cancel_work_hit = remesh_apply_hit + 1,
                     remesh_save_hit = remesh_cancel_work_hit + 1, remesh_result_nodes_hit = remesh_save_hit + 1,
                     remesh_result_again_hit = remesh_result_nodes_hit + 1,
                     remesh_first_mode = remesh_result_again_hit + 1;
inline constexpr Tile function_files_tile{.67f, .919f, .30f, .065f};
inline constexpr Tile files_recovery_tile{.03f, .03f, .159f, .09f};
inline constexpr Tile files_projects_tile{.202f, .03f, .125f, .09f};
inline constexpr Tile files_import_tile{.34f, .03f, .125f, .09f};
inline constexpr Tile files_export_tile{.478f, .03f, .149f, .09f};
inline constexpr Tile files_back_tile{.64f, .03f, .16f, .09f};
inline constexpr int files_import_hit = first_slot + 8, files_export_hit = files_import_hit + 1,
                     files_back_hit = files_export_hit + 1, files_apply_hit = files_back_hit + 1,
                     files_previous_hit = files_apply_hit + 1, files_next_hit = files_previous_hit + 1,
                     files_cancel_work_hit = files_next_hit + 1, files_save_hit = files_cancel_work_hit + 1,
                     files_projects_hit = files_save_hit + 1, files_confirm_open_hit = files_projects_hit + 1,
                     files_new_sphere_hit = files_confirm_open_hit + 1, files_new_empty_hit = files_new_sphere_hit + 1,
                     files_confirm_save_hit = files_new_empty_hit + 1, files_first_row = files_confirm_save_hit + 1;
inline constexpr Tile files_new_sphere_tile{.03f, .47f, .46f, .1f};
inline constexpr Tile files_new_empty_tile{.51f, .47f, .46f, .1f};
inline constexpr Tile recovery_refresh_tile{.03f, .737f, .29f, .093f};
inline constexpr Tile recovery_save_tile{.35f, .737f, .30f, .093f};
inline constexpr Tile recovery_restore_tile{.68f, .737f, .29f, .093f};
inline constexpr Tile recovery_confirm_tile = asset_tray_save_tile;
inline constexpr int recovery_back_hit = first_slot, recovery_refresh_hit = recovery_back_hit + 1,
                     recovery_save_hit = recovery_refresh_hit + 1, recovery_restore_hit = recovery_save_hit + 1,
                     recovery_cancel_hit = recovery_restore_hit + 1, recovery_confirm_hit = recovery_cancel_hit + 1,
                     recovery_previous_hit = recovery_confirm_hit + 1, recovery_next_hit = recovery_previous_hit + 1,
                     recovery_first_row = recovery_next_hit + 1;
inline constexpr int avatar_back_hit = first_slot + 8, avatar_previous_hit = avatar_back_hit + 1,
                     avatar_next_hit = avatar_previous_hit + 1, avatar_copy_hit = avatar_next_hit + 1,
                     avatar_first_row = avatar_copy_hit + 1;
inline constexpr int avatar_cancel_work_hit = avatar_back_hit, avatar_save_work_hit = avatar_previous_hit;
inline constexpr int expression_back_hit = first_slot, expression_weight_hit = first_slot + 1,
                     expression_reset_hit = first_slot + 2, expression_apply_hit = first_slot + 3,
                     expression_cancel_work_hit = first_slot + 4, expression_save_hit = first_slot + 5,
                     expression_previous_hit = first_slot + 6, expression_next_hit = first_slot + 7,
                     expression_bindings_hit = first_slot + 8, expression_first_row = first_slot + 9;
inline constexpr Tile expression_weight_tile{.03f, .714f, .44f, .074f};
inline constexpr Tile expression_reset_tile{.51f, .714f, .20f, .074f};
inline constexpr Tile expression_apply_tile{.74f, .714f, .23f, .074f};
inline constexpr Tile expression_bindings_tile{.70f, .31f, .27f, .074f};
inline constexpr Tile expression_binding_tile(size_t i) {
  return {.03f, .411f + float(i) * .077f, .94f, .069f};
}
inline constexpr Tile avatar_copy_tile{.03f, .03f, .24f, .09f};
inline constexpr Tile function_creator_tile{.67f, .28f, .30f, .055f};
inline constexpr std::array creator_baseline_labels{"VRoid female", "VRoid male"};
inline constexpr Tile creator_baseline_tile(size_t i) { return {.19f + float(i) * .32f, .29f, .30f, .065f}; }
inline constexpr Tile creator_preset_tile(size_t i) { return {.03f + float(i) * .32f, .369f, .30f, .065f}; }
inline constexpr Tile creator_decrease_tile{.03f, .731f, .145f, .082f}, creator_increase_tile{.825f, .731f, .145f, .082f};
inline constexpr Tile creator_slider_tile{.195f, .731f, .61f, .082f};
inline constexpr size_t creator_pages = (humanoid_fields.size() + asset_source_page_size - 1) / asset_source_page_size;
inline constexpr size_t creator_field_count(size_t page) {
  return std::min(asset_source_page_size, humanoid_fields.size() - page * asset_source_page_size);
}
inline constexpr int creator_back_hit = first_slot, creator_apply_hit = creator_back_hit + 1,
                     creator_cancel_work_hit = creator_apply_hit + 1, creator_save_hit = creator_cancel_work_hit + 1,
                     creator_previous_hit = creator_save_hit + 1, creator_next_hit = creator_previous_hit + 1,
                     creator_decrease_hit = creator_next_hit + 1, creator_increase_hit = creator_decrease_hit + 1,
                     creator_slider_hit = creator_increase_hit + 1, creator_first_base = creator_slider_hit + 1,
                     creator_first_preset = creator_first_base + int(vroid_baselines.size()),
                     creator_first_field = creator_first_preset + int(humanoid_preset_labels.size());
inline constexpr Tile node_actions_entry_tile{.67f, .123f, .30f, .044f};
inline constexpr Tile graph_node_actions_tile(const NodeGraph &graph) {
  return graph.can_retopologize ? Tile{.807f, .123f, .163f, .044f} : node_actions_entry_tile;
}
inline constexpr Tile node_actions_back_tile{.49f, .03f, .31f, .09f};
inline constexpr Tile node_actions_confirm_tile{.51f, .73f, .46f, .10f};
inline constexpr Tile node_actions_tile(size_t i) { return slot(i); }
inline constexpr int node_actions_back_hit = first_slot + int(NodeAction::Count),
                     node_actions_confirm_hit = node_actions_back_hit + 1,
                     node_actions_cancel_work_hit = node_actions_confirm_hit + 1,
                     node_actions_save_hit = node_actions_cancel_work_hit + 1,
                     workspace_key_first = shape_expressions_hit + 1;
inline constexpr int sculpt_sphere_hit = first_slot, sculpt_empty_hit = first_slot + 1,
                     sculpt_back_hit = first_slot + 2;
inline constexpr Tile sculpt_sphere_tile{.03f, .47f, .46f, .10f};
inline constexpr Tile sculpt_empty_tile{.51f, .47f, .46f, .10f};
inline constexpr Tile object_node_tile(size_t i) {
  return {.03f + float(i % 3) * .32f, .445f + float(i / 3) * .143f, .30f, .107f};
}
inline constexpr Tile object_node_control_tile(Page page, size_t i) {
  if (page != Page::Layers)
    return {.03f + float(i % 3) * .32f, .719f + float(i / 3) * .083f, .30f, .069f};
  return {.03f + float(i) * .241f, .743f, .225f, .10f};
}
inline constexpr float shape_weight_inset = .02f;
inline float shape_weight_at(float u) {
  const auto box = object_node_control_tile(Page::Shapes, 0);
  const auto fraction = std::clamp((u - box.x - shape_weight_inset) / (box.width - 2 * shape_weight_inset), 0.f, 1.f);
  const auto weight = 2 * fraction - 1;
  return std::abs(weight) < .015f ? 0.f : weight;
}
inline constexpr Tile object_node_activate_tile{.35f, .743f, .30f, .10f};

inline bool show_node_navigation(const NodeGraph &graph, int action) {
  if (graph.link || graph.drag) return false;
  return action == ShowParent ? (graph.selected && graph.selected->id) :
                                (graph.has_children || graph.children_of.has_value());
}

inline constexpr Tile graph_control(int action) {
  if (action == PageBack) return {.03f, .91f, .18f, .07f};
  if (action == PageForward) return {.79f, .91f, .18f, .07f};
  if (action == DragTransform) return {.25f, .91f, .30f, .07f};
  if (action == SetTransformValues) return {.57f, .91f, .20f, .07f};
  if (action == ShowChildren) return {.03f, .695f, .23f, .045f};
  if (action == ShowParent) return {.74f, .695f, .23f, .045f};
  if (action == SelectObjects) return {.03f, .123f, .30f, .044f};
  if (action == ClearObjects || action == AddSculpt) return {.35f, .123f, .30f, .044f};
  if (action == Parent) return {.67f, .285f, .30f, .064f};
  if (action == AddGroup) return {.03f, .285f, .30f, .064f};
  if (action == EditUvs) return {.506f, .285f, .144f, .064f};
  if (action == EditPolygons) return {.524f, .123f, .126f, .044f};
  if (action == Retopologize) return {.662f, .123f, .132f, .044f};
  if (action == MakeActive) return {.265f, .695f, .185f, .045f};
  if (action >= MoveMode && action <= ScaleMode)
    return {.03f + float(action - MoveMode) * .32f, .824f, .30f, .071f};
  if (action == ScaleDown) return {.25f, .747f, .22f, .063f};
  if (action == ScaleUp) return {.53f, .747f, .22f, .063f};
  return {.027f + float(action - XDown) * .159f, .747f, .151f, .063f};
}

inline constexpr Tile graph_control(const NodeGraph &graph, int action) {
  if (action == SelectObjects && graph.can_remesh) return {.03f, .123f, .165f, .044f};
  if (action == AddSculpt && graph.can_edit_polygons) return {.35f, .123f, .162f, .044f};
  return graph_control(action);
}

inline constexpr std::optional<Tile> node_editor_tile(const NodeGraph &graph, int hit) {
  switch (hit) {
  case node_sculpt_hit: return node_sculpt_tile;
  case node_paint_hit: return node_paint_tile;
  case remesh_entry_hit: return node_remesh_tile;
  case cut_entry_hit: return node_cut_button(graph);
  case first_slot + EditUvs: return graph_control(EditUvs);
  case first_slot + EditPolygons: return graph_control(EditPolygons);
  case first_slot + Retopologize: return graph_control(Retopologize);
  default: return std::nullopt;
  }
}

inline constexpr int transform_value_axis_first = first_slot;
inline constexpr int transform_value_key_first = transform_value_axis_first + 3;
inline constexpr std::array<std::string_view, 14> transform_value_keys{
    "7", "8", "9", "Clear", "4", "5", "6", "Erase", "1", "2", "3", "±", "0", "."};
inline constexpr int transform_value_cancel = transform_value_key_first + int(transform_value_keys.size());
inline constexpr int transform_value_apply = transform_value_cancel + 1;
inline constexpr Tile transform_value_axis_tile(size_t axis, bool scale) {
  return scale ? Tile{.35f, .211f, .30f, .101f} : Tile{.03f + float(axis) * .32f, .211f, .30f, .101f};
}
inline constexpr Tile transform_value_key_tile(size_t key) {
  return {.03f + float(key % 4) * .24f, .35f + float(key / 4) * .113f, .22f, .098f};
}
inline constexpr Tile transform_value_cancel_tile{.03f, .888f, .46f, .08f};
inline constexpr Tile transform_value_apply_tile{.51f, .888f, .46f, .08f};

inline constexpr float node_card_vertical_travel = .17f;
inline constexpr Tile node_tile(const NodeGraph &graph, const Node &node) {
  if (node.anchor) return graph.can_edit_uv ? Tile{.35f, .285f, .144f, .064f} : Tile{.36f, .285f, .28f, .064f};
  const auto pos = graph.move && graph.move->key == node.key ? graph.move->preview : node.position;
  return {.025f + pos[0] * .69f, .365f + pos[1] * node_card_vertical_travel, .26f, .097f};
}

inline const char *edit_label(Edit edit) {
  switch (edit) {
  case Edit::Sculpt: return "Sculpt stroke";
  case Edit::Paint: return "Paint stroke";
  case Edit::Scene: return "Scene edit";
  case Edit::Group: return "New group";
  case Edit::GroupSelection: return "Group selection";
  case Edit::SculptResolution: return "Sculpt resolution";
  case Edit::VoxelRemesh: return "Voxel remesh";
  case Edit::IsotropicRemesh: return "Isotropic remesh";
  case Edit::PlaneCut: return "Plane cut";
  case Edit::Retopology: return "Apply retopology";
  case Edit::PolygonApply: return "Apply polygons";
  case Edit::PaintWeights: return "Paint skin weights";
  case Edit::CleanSkinWeights: return "Clean skin weights";
  case Edit::PoseJoint: return "Pose joint";
  case Edit::EditUvs: return "Edit UVs";
  case Edit::Ungroup: return "Ungroup";
  case Edit::CreateShape: return "New shape key";
  case Edit::CaptureShapeMix: return "Capture shape mix";
  case Edit::DuplicateShape: return "Duplicate shape key";
  case Edit::MirrorShape: return "Mirror shape key";
  case Edit::SculptShape: return "Sculpt shape key";
  case Edit::RestoreShape: return "Restore shape source";
  case Edit::ShapeWeight: return "Shape key weight";
  case Edit::ProceduralDetail: return "Sculpt detail";
  case Edit::AddSculpt: return "Add sculpt";
  case Edit::DeleteLayer: return "Delete layer";
  case Edit::SculptLayerVisibility: return "Sculpt layer visibility";
  case Edit::SculptLayerStrength: return "Sculpt layer strength";
  case Edit::RenameNode: return "Rename node";
  case Edit::ObjectVisibility: return "Object visibility";
  case Edit::ObjectLock: return "Object lock";
  case Edit::DuplicateObject: return "Duplicate object";
  case Edit::DeleteObject: return "Delete object";
  case Edit::RenameLayer: return "Rename layer";
  case Edit::RenameMaterial: return "Rename material field";
  case Edit::MaterialProperties: return "Edit material properties";
  case Edit::PaintResolution: return "Resize paint";
  case Edit::PaintLayerOpacity: return "Paint layer opacity";
  case Edit::AddPaintLayer: return "Add paint layer";
  case Edit::PaintLayerVisibility: return "Paint layer visibility";
  case Edit::PaintLayerOrder: return "Reorder paint layers";
  case Edit::MToonMaterial: return "Use MToon";
  case Edit::BakeSurface: return "Bake surface";
  case Edit::ClearBake: return "Clear baked surface";
  case Edit::BindSkin: return "Bind skin";
  case Edit::TransferSkin: return "Transfer skin weights";
  case Edit::FitHumanoidRig: return "Fit humanoid rig";
  case Edit::FitExistingRig: return "Fit existing rig";
  case Edit::RestoreOriginalRig: return "Restore original rig";
  case Edit::CreateHumanoid: return "Create humanoid";
  case Edit::ImportMesh: return "Import mesh";
  case Edit::RenameShape: return "Rename shape key";
  case Edit::ApplyExpressions: return "Apply expressions";
  case Edit::CreateTextureSet: return "Create texture set";
  case Edit::AssignMaterialFaces: return "Assign material faces";
  case Edit::FillSculptMask: return "Fill sculpt mask";
  case Edit::ClearSculptMask: return "Clear sculpt mask";
  case Edit::InvertSculptMask: return "Invert sculpt mask";
  case Edit::Parent: return "Connect parent";
  case Edit::Move: return "Move node";
  case Edit::Rotate: return "Rotate node";
  case Edit::Scale: return "Scale node";
  case Edit::Arrange: return "Arrange card";
  case Edit::RestoreBranch: return "Restore branch";
  case Edit::SelectLayer: return "Select layer";
  case Edit::None: return "";
  }
  return "";
}

inline size_t action_count(const View &view) {
  switch (view.page) {
  case Page::Tools: return view.tool_count;
  case Page::Functions: return view.function_count;
  case Page::Selection: return 0;
  case Page::History: return 3;
  case Page::Nodes: return 0;
  case Page::Projection: return view.projection.control_count;
  case Page::TextureSets: return view.texture_sets.control_count;
  case Page::Layers: return view.object_nodes.control_count;
  case Page::Shapes: return view.object_nodes.control_count;
  case Page::Joints: return view.object_nodes.control_count;
  case Page::Materials: return view.object_nodes.control_count;
  case Page::Bake: return 0;
  case Page::Skin: return 0;
  case Page::RigFit: return 0;
  case Page::Files: return 0;
  case Page::Avatar: return 0;
  case Page::Expressions: return 0;
  case Page::Creator: return 0;
  case Page::NodeActions: return 0;
  case Page::AddSculpt: return 0;
  case Page::Remesh: return 0;
  case Page::Procedural: return 0;
  case Page::Recovery: return 0;
  }
  return 0;
}

inline int hit(const View &view, float u, float v) {
  const auto page = view.page;
  if (close_tab.contains(u, v)) return close_hit;
  if (page == Page::Tools) {
    if (view.tools_busy) {
      if (asset_tray_cancel_tile.contains(u, v)) return tools_cancel_work_hit;
      if (asset_tray_save_tile.contains(u, v)) return tools_save_work_hit;
      return -1;
    }
    const auto &shape = view.shape_brush;
    if (shape.can_save && paint_tray_save_tile.contains(u, v)) return shape_brush_save_hit;
    if (shape.finishing && weight_tray_cancel_tile.contains(u, v)) return shape_brush_cancel_hit;
    if (shape.pointer) return -1;
    if (shape.available && paint_with_tray_tile.contains(u, v)) return shape_brush_toggle_hit;
    if (shape.available && joints_tab.contains(u, v)) return shape_brush_graph_hit;
    const auto &weights = view.weight_paint;
    if (weights.can_save && paint_tray_save_tile.contains(u, v)) return weight_tray_save_hit;
    if (weights.can_cancel && weight_tray_cancel_tile.contains(u, v)) return weight_tray_cancel_hit;
    if (weights.pointer || weights.finishing) return -1;
    if (weights.available && paint_with_tray_tile.contains(u, v)) return weights_with_tray_hit;
    if (weights.available && joints_tab.contains(u, v)) return joints_tab_hit;
  }
  if (view.contact_paint_pointer) {
    if (!view.contact_paint_finishing) return -1;
    const auto save = page == Page::Projection ? node_document_tile(page, 2) : paint_tray_save_tile;
    if (save.contains(u, v)) return contact_paint_save_hit;
    if (contact_paint_cancel_tile(page).contains(u, v)) return contact_paint_cancel_hit;
    return -1;
  }
  if (page == Page::Nodes && view.graph.values) {
    const bool scale = view.graph.values->mode == TransformMode::Scale;
    for (size_t axis = 0; axis < (scale ? 1u : 3u); ++axis)
      if (transform_value_axis_tile(axis, scale).contains(u, v)) return transform_value_axis_first + int(axis);
    for (size_t key = 0; key < transform_value_keys.size(); ++key)
      if (transform_value_key_tile(key).contains(u, v)) return transform_value_key_first + int(key);
    if (transform_value_cancel_tile.contains(u, v)) return transform_value_cancel;
    if (transform_value_apply_tile.contains(u, v)) return transform_value_apply;
    return -1;
  }
  if (workspace_keyboard(view)) return -1;
  if (view.cut_committing) {
    if (asset_tray_cancel_tile.contains(u, v)) return cut_cancel_work_hit;
    if (asset_tray_save_tile.contains(u, v)) return cut_save_hit;
    return -1;
  }
  if (view.functions_work) {
    if (slot(2).contains(u, v)) return functions_save_work_hit;
    if (slot(3).contains(u, v)) return functions_cancel_work_hit;
    return -1;
  }
  if (page == Page::Avatar && view.avatar.busy) {
    if (asset_tray_cancel_tile.contains(u, v)) return avatar_cancel_work_hit;
    if (asset_tray_save_tile.contains(u, v)) return avatar_save_work_hit;
    return -1;
  }
  if (page == Page::TextureSets && view.texture_sets.membership_busy) {
    if (asset_tray_cancel_tile.contains(u, v)) return texture_set_cancel_work;
    if (asset_tray_save_tile.contains(u, v)) return texture_set_save_work;
    return -1;
  }
  if (object_nodes_page(page) && view.object_nodes.edit_busy) {
    if (asset_tray_cancel_tile.contains(u, v)) return object_node_cancel_edit_work;
    if (asset_tray_save_tile.contains(u, v)) return object_node_save_edit;
    return -1;
  }
  if (page == Page::Layers && view.object_nodes.delete_review) {
    if (asset_tray_cancel_tile.contains(u, v)) return layer_delete_cancel;
    if (view.object_nodes.can_delete && asset_tray_save_tile.contains(u, v)) return layer_delete_confirm;
    return -1;
  }
  if (page == Page::Projection) {
    const auto &projection = view.projection;
    if ((projection.can_paint || projection.paint) && projection_paint_tile.contains(u, v))
      return projection_paint_toggle;
    if (projection.paint) {
      for (size_t i = 0; i < node_document_tiles.size(); ++i)
        if (view.document_enabled[i] && node_document_tile(page, i).contains(u, v)) return node_document_first + int(i);
      return -1;
    }
  }
  if (view.projection.available && (page == Page::Tools || page == Page::Projection) &&
      projection_tab.contains(u, v)) return projection_tab_hit;
  if (page == Page::Tools && view.sculpt_available && sculpt_with_tray_tile.contains(u, v)) return sculpt_with_tray_hit;
  if (page == Page::Tools) {
    if ((view.paint_available || view.paint_target) && paint_with_tray_tile.contains(u, v)) return paint_with_tray_hit;
    if (view.paint_save_available && paint_tray_save_tile.contains(u, v)) return contact_paint_save_hit;
    if (view.tools_layers && !view.sculpt_stroke && layer_brush_tile.contains(u, v)) return tools_layers_hit;
    if (view.tools_materials && tools_materials_tab.contains(u, v)) return tools_materials_hit;
    if (view.sculpt_save_available && paint_tray_save_tile.contains(u, v)) return sculpt_tray_save_hit;
  }
  if ((page == Page::Layers || page == Page::Materials) &&
      view.object_nodes.can_brush_layer && layer_brush_tile.contains(u, v)) return layer_brush_hit;
  if (page == Page::Nodes && view.graph.can_sculpt && node_sculpt_tile.contains(u, v)) return node_sculpt_hit;
  if (page == Page::Nodes && view.graph.can_paint && node_paint_tile.contains(u, v)) return node_paint_hit;
  if (view.texture_sets.available && page == Page::Tools && texture_sets_tab.contains(u, v))
    return texture_sets_tab_hit;
  if (show_layers_tab(view) && layers_tab.contains(u, v)) return layers_tab_hit;
  if (show_shapes_tab(view) && shapes_tab.contains(u, v)) return shapes_tab_hit;
  if (show_joints_tab(view) && joints_tab.contains(u, v)) return joints_tab_hit;
  if (show_materials_tab(view) && materials_tab.contains(u, v)) return materials_tab_hit;
  if (view.bake.available && ((page == Page::Functions && slot(6).contains(u, v)) ||
      (page == Page::Materials && view.object_nodes.editable && material_bake_tile.contains(u, v)))) return bake_entry_hit;
  if (view.skin.available && ((page == Page::Functions && function_skin_tile.contains(u, v)) ||
      (page == Page::Joints && view.object_nodes.editable && joint_skin_tile.contains(u, v)))) return skin_entry_hit;
  if (view.fit.available && ((page == Page::Functions && function_fit_tile.contains(u, v)) ||
      (page == Page::Joints && view.object_nodes.editable && joint_fit_tile.contains(u, v)))) return fit_entry_hit;
  if (view.files.available && ((page == Page::Functions && function_files_tile.contains(u, v)) ||
      (page == Page::History && history_projects_tile.contains(u, v)))) return files_entry_hit;
  if (view.creator.available && page == Page::Functions && function_creator_tile.contains(u, v)) return creator_entry_hit;
  if ((page == Page::Functions && view.remesh.available && remesh_entry_tile.contains(u, v)) ||
      (page == Page::Nodes && view.graph.can_remesh && node_remesh_tile.contains(u, v))) return remesh_entry_hit;
  if ((page == Page::Functions && view.cut_available && function_cut_tile.contains(u, v)) ||
      (page == Page::Nodes && view.graph.can_cut && node_cut_button(view.graph).contains(u, v))) return cut_entry_hit;
  if (view.procedural.available && ((page == Page::Functions && function_procedural_tile.contains(u, v)) ||
      (page == Page::Layers && view.object_nodes.editable && layer_procedural_tile.contains(u, v))))
    return procedural_entry_hit;
  if (page == Page::Nodes && view.avatar.available && graph_control(DragTransform).contains(u, v)) return avatar_entry_hit;
  if (page == Page::Nodes && view.node_actions.available && graph_node_actions_tile(view.graph).contains(u, v))
    return node_actions_entry_hit;
  for (size_t i = 0; i < tabs.size(); ++i)
    if (tab_enabled(view, Page(i)) && tab(i).contains(u, v)) return int(i);
  if (page == Page::Procedural) {
    const auto &tray = view.procedural;
    if (tray.busy) {
      if (asset_tray_cancel_tile.contains(u, v)) return procedural_cancel_work_hit;
      if (asset_tray_save_tile.contains(u, v)) return procedural_save_hit;
      return -1;
    }
    if (asset_tray_back_tile.contains(u, v)) return procedural_back_hit;
    if (tray.back != Page::Layers && procedural_layers_tile.contains(u, v)) return procedural_layers_hit;
    if (procedural_save_tile.contains(u, v)) return procedural_save_hit;
    if (tray.can_apply && procedural_apply_tile.contains(u, v)) return procedural_apply_hit;
    if (!tray.available) return -1;
    for (size_t i = 0; i <= procedural_controls.size(); ++i)
      if (tool_slot(i).contains(u, v)) return first_slot + int(i);
    return -1;
  }
  if (page == Page::Remesh) {
    const auto &tray = view.remesh;
    if (tray.busy) {
      if (asset_tray_cancel_tile.contains(u, v)) return remesh_cancel_work_hit;
      if (asset_tray_save_tile.contains(u, v)) return remesh_save_hit;
      return -1;
    }
    if (remesh_back_tile.contains(u, v)) return remesh_back_hit;
    if (tray.result) {
      if (remesh_result_nodes_tile.contains(u, v)) return remesh_result_nodes_hit;
      if (tray.available && remesh_result_again_tile.contains(u, v)) return remesh_result_again_hit;
      if (remesh_result_save_tile.contains(u, v)) return remesh_save_hit;
      return -1;
    }
    for (size_t i = 0; i < remesh_modes.size(); ++i)
      if (tray.enabled[i] && remesh_mode_tile(i).contains(u, v)) return remesh_first_mode + int(i);
    if (!tray.available) return -1;
    if (remesh_decrease_tile.contains(u, v)) return remesh_decrease_hit;
    if (remesh_increase_tile.contains(u, v)) return remesh_increase_hit;
    if (remesh_slider_tile.contains(u, v)) return remesh_slider_hit;
    return tray.can_apply && remesh_apply_tile.contains(u, v) ? remesh_apply_hit : -1;
  }
  if (page == Page::Bake) {
    const auto &bake = view.bake;
    if (bake.busy) {
      if (asset_tray_cancel_tile.contains(u, v)) return bake_cancel_hit;
      if (asset_tray_save_tile.contains(u, v)) return bake_save_hit;
      return -1;
    }
    if (asset_tray_back_tile.contains(u, v)) return bake_back_hit;
    if (bake_sources_tile.contains(u, v)) return bake_sources_hit;
    if (bake_cages_tile.contains(u, v)) return bake_cages_hit;
    if (!bake.cages && bake_additive_tile.contains(u, v)) return bake_additive_hit;
    for (size_t i = 0; i < bake.count; ++i)
      if (bake.rows[i].enabled && asset_source_tile(i).contains(u, v)) return bake_first_row + int(i);
    for (size_t i = 0; i < bake.controls.size(); ++i)
      if (bake.controls[i].enabled && asset_tray_control_tile(i).contains(u, v)) return first_slot + int(i);
    if (bake.page && projection_page_tile(false).contains(u, v)) return bake_back_page;
    if (bake.page + 1 < bake.pages && projection_page_tile(true).contains(u, v)) return bake_next_page;
    return -1;
  }
  if (page == Page::Skin) {
    const auto &skin = view.skin;
    if (skin.busy) {
      if (asset_tray_cancel_tile.contains(u, v)) return skin_cancel_hit;
      if (asset_tray_save_tile.contains(u, v)) return skin_save_hit;
      return -1;
    }
    if (skin_back_tile.contains(u, v)) return skin_back_hit;
    if (skin.can_open_joints && skin_joints_tile.contains(u, v)) return skin_joints_hit;
    if (!skin.cleanup && skin.can_clean && skin_cleanup_tile.contains(u, v)) return skin_cleanup_hit;
    if (skin.cleanup) {
      for (size_t i : {size_t(2), size_t(3), skin_run_slot, size_t(7)})
        if (skin.controls[i].enabled && asset_tray_control_tile(i).contains(u, v)) return first_slot + int(i);
      return -1;
    }
    for (size_t i = 0; i < skin_methods.size(); ++i)
      if (skin_method_tile(i).contains(u, v)) return skin_first_method + int(i);
    for (size_t i = 0; i < skin.count; ++i)
      if (skin.rows[i].enabled && asset_source_tile(i).contains(u, v)) return skin_first_row + int(i);
    for (size_t i = 0; i < skin.controls.size(); ++i)
      if (skin.controls[i].enabled && asset_tray_control_tile(i).contains(u, v)) return first_slot + int(i);
    if (skin.page && projection_page_tile(false).contains(u, v)) return skin_back_page;
    if (skin.page + 1 < skin.pages && projection_page_tile(true).contains(u, v)) return skin_next_page;
    return -1;
  }
  if (page == Page::RigFit) {
    const auto &fit = view.fit;
    if (fit.placing) return -1;
    if (fit.busy) {
      if (asset_tray_cancel_tile.contains(u, v)) return fit_cancel_work_hit;
      if (asset_tray_save_tile.contains(u, v)) return fit_save_hit;
      return -1;
    }
    if (fit_back_tile.contains(u, v)) return fit_back_hit;
    if (fit_apply_tile.contains(u, v) && (fit.can_apply || fit.finished)) return fit_apply_hit;
    if (fit.finished) return fit.can_save && asset_tray_save_tile.contains(u, v) ? fit_save_hit : -1;
    if (fit_mode_tile.contains(u, v)) return fit_mode_hit;
    for (size_t i = 0; i < fit.count; ++i)
      if (asset_source_tile(i).contains(u, v)) return fit_first_row + int(i);
    for (size_t i = 0; i < fit.controls.size(); ++i)
      if (fit.controls[i].enabled && asset_tray_control_tile(i).contains(u, v)) return first_slot + int(i);
    if (fit.page && projection_page_tile(false).contains(u, v)) return fit_previous_hit;
    if (fit.page + 1 < fit.pages && projection_page_tile(true).contains(u, v)) return fit_next_hit;
    return -1;
  }
  if (page == Page::Files) {
    const auto &files = view.files;
    if (files.importing) {
      if (files.saving_project) return -1;
      if (asset_tray_cancel_tile.contains(u, v)) return files_cancel_work_hit;
      if (files.mode != FileMode::Projects && asset_tray_save_tile.contains(u, v)) return files_save_hit;
      return -1;
    }
    if (files.save_as) {
      if (asset_tray_cancel_tile.contains(u, v)) return files_cancel_work_hit;
      if (asset_tray_save_tile.contains(u, v)) return files_confirm_save_hit;
      return -1;
    }
    if (files.open_review) {
      if (asset_tray_cancel_tile.contains(u, v)) return files_cancel_work_hit;
      if (files.can_review_open && asset_tray_save_tile.contains(u, v)) return files_confirm_open_hit;
      return -1;
    }
    if (files.new_review) {
      if (asset_tray_cancel_tile.contains(u, v)) return files_cancel_work_hit;
      if (files_new_sphere_tile.contains(u, v)) return files_new_sphere_hit;
      if (files_new_empty_tile.contains(u, v)) return files_new_empty_hit;
      return -1;
    }
    if (files.can_recover && files_recovery_tile.contains(u, v)) return recovery_entry_hit;
    if (files_back_tile.contains(u, v)) return files_back_hit;
    if (files_import_tile.contains(u, v)) return files_import_hit;
    if (files_export_tile.contains(u, v)) return files_export_hit;
    if (files_projects_tile.contains(u, v)) return files_projects_hit;
    if (files.can_apply && fit_apply_tile.contains(u, v)) return files_apply_hit;
    for (size_t i = 0; i < files.count; ++i)
      if (files.rows[i].enabled && asset_source_tile(i).contains(u, v)) return files_first_row + int(i);
    for (size_t i = 0; i < files.controls.size(); ++i)
      if (files.controls[i].enabled && asset_tray_control_tile(i).contains(u, v)) return first_slot + int(i);
    if (files.page && projection_page_tile(false).contains(u, v)) return files_previous_hit;
    if (files.page + 1 < files.pages && projection_page_tile(true).contains(u, v)) return files_next_hit;
    return -1;
  }
  if (page == Page::Recovery) {
    const auto &tray = view.recovery;
    if (tray.busy)
      return tray.restoring && asset_tray_cancel_tile.contains(u, v) ? recovery_cancel_hit : -1;
    if (tray.confirmation) {
      if (asset_tray_cancel_tile.contains(u, v)) return recovery_cancel_hit;
      if (tray.can_restore && recovery_confirm_tile.contains(u, v)) return recovery_confirm_hit;
      return -1;
    }
    if (asset_tray_back_tile.contains(u, v)) return recovery_back_hit;
    if (tray.can_refresh && recovery_refresh_tile.contains(u, v)) return recovery_refresh_hit;
    if (tray.can_save && recovery_save_tile.contains(u, v)) return recovery_save_hit;
    if (tray.can_restore && recovery_restore_tile.contains(u, v)) return recovery_restore_hit;
    for (size_t i = 0; i < tray.count; ++i)
      if (asset_source_tile(i).contains(u, v)) return recovery_first_row + int(i);
    if (tray.page && projection_page_tile(false).contains(u, v)) return recovery_previous_hit;
    if (tray.page + 1 < tray.pages && projection_page_tile(true).contains(u, v)) return recovery_next_hit;
    return -1;
  }
  if (page == Page::Expressions) {
    const auto &tray = view.expressions;
    if (tray.busy) {
      if (asset_tray_cancel_tile.contains(u, v)) return expression_cancel_work_hit;
      if (asset_tray_save_tile.contains(u, v)) return expression_save_hit;
      return -1;
    }
    if (asset_tray_back_tile.contains(u, v)) return expression_back_hit;
    if (tray.can_show_bindings && expression_bindings_tile.contains(u, v)) return expression_bindings_hit;
    for (size_t i = 0; i < tray.count; ++i)
      if (tray.rows[i].enabled && (tray.inspecting_bindings ? expression_binding_tile(i) : asset_source_tile(i)).contains(u, v))
        return expression_first_row + int(i);
    if (!tray.inspecting_bindings) {
      if (tray.count && expression_weight_tile.contains(u, v)) return expression_weight_hit;
      if (tray.has_weights && expression_reset_tile.contains(u, v)) return expression_reset_hit;
      if (tray.ready && tray.has_weights && expression_apply_tile.contains(u, v)) return expression_apply_hit;
    }
    if (tray.page && projection_page_tile(false).contains(u, v)) return expression_previous_hit;
    if (tray.page + 1 < tray.pages && projection_page_tile(true).contains(u, v)) return expression_next_hit;
    return -1;
  }
  if (page == Page::Avatar) {
    const auto &avatar = view.avatar;
    if (asset_tray_back_tile.contains(u, v)) return avatar_back_hit;
    if (avatar.can_copy_style && avatar_copy_tile.contains(u, v)) return avatar_copy_hit;
    for (size_t i = 0; i < avatar.count; ++i)
      if (avatar.rows[i].enabled && asset_source_tile(i).contains(u, v)) return avatar_first_row + int(i);
    for (size_t i = 0; i < avatar.controls.size(); ++i)
      if (avatar.controls[i].enabled && asset_tray_control_tile(i).contains(u, v)) return first_slot + int(i);
    if (avatar.page && projection_page_tile(false).contains(u, v)) return avatar_previous_hit;
    if (avatar.page + 1 < avatar.pages && projection_page_tile(true).contains(u, v)) return avatar_next_hit;
    return -1;
  }
  if (page == Page::Creator) {
    const auto &creator = view.creator;
    if (creator.busy) {
      if (asset_tray_cancel_tile.contains(u, v)) return creator_cancel_work_hit;
      if (asset_tray_save_tile.contains(u, v)) return creator_save_hit;
      return -1;
    }
    if (asset_tray_back_tile.contains(u, v)) return creator_back_hit;
    if ((creator.available || creator.instance) && fit_apply_tile.contains(u, v)) return creator_apply_hit;
    if (creator.instance)
      return creator.can_save && asset_tray_save_tile.contains(u, v) ? creator_save_hit : -1;
    for (size_t i = 0; i < vroid_baselines.size(); ++i)
      if (creator_baseline_tile(i).contains(u, v)) return creator_first_base + int(i);
    for (size_t i = 0; i < humanoid_preset_labels.size(); ++i)
      if (creator_preset_tile(i).contains(u, v)) return creator_first_preset + int(i);
    for (size_t i = 0; i < creator_field_count(creator.page); ++i)
      if (asset_source_tile(i).contains(u, v)) return creator_first_field + int(i);
    if (creator.page && projection_page_tile(false).contains(u, v)) return creator_previous_hit;
    if (creator.page + 1 < creator_pages && projection_page_tile(true).contains(u, v)) return creator_next_hit;
    if (creator_decrease_tile.contains(u, v)) return creator_decrease_hit;
    if (creator_increase_tile.contains(u, v)) return creator_increase_hit;
    if (creator_slider_tile.contains(u, v)) return creator_slider_hit;
    return -1;
  }
  if (page == Page::AddSculpt) {
    if (view.sculpt_creation.busy) {
      if (asset_tray_cancel_tile.contains(u, v)) return node_actions_cancel_work_hit;
      if (asset_tray_save_tile.contains(u, v)) return node_actions_save_hit;
    } else {
      if (sculpt_sphere_tile.contains(u, v)) return sculpt_sphere_hit;
      if (sculpt_empty_tile.contains(u, v)) return sculpt_empty_hit;
      if (asset_tray_cancel_tile.contains(u, v)) return sculpt_back_hit;
    }
    return -1;
  }
  if (page == Page::NodeActions) {
    const auto &actions = view.node_actions;
    if (actions.busy) {
      if (asset_tray_cancel_tile.contains(u, v)) return node_actions_cancel_work_hit;
      if (asset_tray_save_tile.contains(u, v)) return node_actions_save_hit;
      return -1;
    }
    if (node_actions_back_tile.contains(u, v)) return node_actions_back_hit;
    if (actions.review) {
      if (asset_tray_cancel_tile.contains(u, v)) return node_actions_back_hit;
      return actions.enabled[size_t(*actions.review)] && node_actions_confirm_tile.contains(u, v)
          ? node_actions_confirm_hit : -1;
    }
    if (actions.target.group) {
      for (size_t i = 0; i < group_node_actions.size(); ++i) {
        const auto kind = size_t(group_node_actions[i]);
        if (actions.enabled[kind] && node_actions_tile(i).contains(u, v)) return first_slot + int(kind);
      }
    } else if (actions.selection.empty()) {
      for (size_t i = 0; i < actions.enabled.size(); ++i)
        if (actions.enabled[i] && node_actions_tile(i).contains(u, v)) return first_slot + int(i);
    } else {
      for (size_t i = 0; i < batch_node_actions.size(); ++i) {
        const auto kind = size_t(batch_node_actions[i]);
        if (actions.enabled[kind] && node_actions_tile(i).contains(u, v)) return first_slot + int(kind);
      }
    }
    return -1;
  }
  if (node_document_page(page)) {
    for (size_t i = 0; i < node_document_tiles.size(); ++i)
      if (view.document_enabled[i] && node_document_tile(page, i).contains(u, v)) return node_document_first + int(i);
  }
  if (page == Page::Nodes) {
    for (size_t i = view.graph.nodes.size(); i > 0; --i)
      if (node_tile(view.graph, view.graph.nodes[i - 1]).contains(u, v)) return first_slot + graph_first_node + int(i - 1);
    for (int action = PageBack; action < graph_first_node; ++action) {
      const auto scaled = view.graph.transform_mode == TransformMode::Scale;
      if ((scaled && action >= XDown && action <= ZUp) ||
          (!scaled && (action == ScaleUp || action == ScaleDown))) continue;
      if ((action == ShowChildren || action == ShowParent) && !show_node_navigation(view.graph, action)) continue;
      if ((action == SelectObjects || action == ClearObjects) && view.graph.link) continue;
      if (action == ClearObjects && (!view.graph.selecting || !view.graph.selection_count)) continue;
      if (action == AddSculpt && !view.graph.can_add_sculpt) continue;
      if (action == SetTransformValues && (!view.graph.editable || view.graph.link || view.graph.drag)) continue;
      if (action == EditUvs && !view.graph.can_edit_uv) continue;
      if (action == EditPolygons && !view.graph.can_edit_polygons) continue;
      if (action == Retopologize && !view.graph.can_retopologize) continue;
      if (action == MakeActive && !view.graph.can_activate) continue;
      if (graph_control(view.graph, action).contains(u, v)) return first_slot + action;
    }
  }
  if (page == Page::Projection && view.projection.browser) {
    for (size_t i = 0; i < view.projection.entry_count; ++i)
      if (projection_entry_tile(i).contains(u, v)) return projection_entry_first + int(i);
    if (view.projection.pages > 1) {
      if (projection_page_tile(false).contains(u, v)) return projection_previous;
      if (projection_page_tile(true).contains(u, v)) return projection_next;
    }
  }
  if (page == Page::TextureSets) {
    const auto &tray = view.texture_sets;
    for (size_t i = 0; i < tray.count; ++i)
      if (texture_set_tile(i).contains(u, v)) return texture_set_first + int(i);
    if (tray.pages > 1) {
      if (projection_page_tile(false).contains(u, v)) return texture_set_previous;
      if (projection_page_tile(true).contains(u, v)) return texture_set_next;
    }
  }
  if (object_nodes_page(page)) {
    const auto &layers = view.object_nodes;
    if (page == Page::Shapes && layers.can_open_expressions && shape_expressions_tile.contains(u, v))
      return shape_expressions_hit;
    if (page == Page::Layers && layers.can_delete && layer_delete_tile.contains(u, v)) return layer_delete_hit;
    if (!layers.rename_name.empty() && object_node_rename_tile.contains(u, v)) return object_node_rename;
    if (page == Page::Materials || (page == Page::Layers && layers.paint)) {
      if (layers.busy) return -1;
      if (material_layers_tile.contains(u, v)) return material_layers;
      if (page == Page::Materials && layers.can_edit_faces && material_faces_tile.contains(u, v)) return material_faces;
    }
    if (page == Page::Joints) {
      if (layers.busy) return -1;
      const auto &joints = layers.joints;
      if (joints.parent >= 0 && joint_parent_tile.contains(u, v)) return joint_parent;
      if (joints.has_children && joints.scope != layers.active && joint_children_tile.contains(u, v)) return joint_children;
      if (joints.scope && joint_all_tile.contains(u, v)) return joint_all;
    }
    if (layers.can_activate && object_node_activate_tile.contains(u, v)) return object_node_activate;
    for (size_t i = 0; i < layers.count; ++i)
      if (object_node_tile(i).contains(u, v)) return object_node_first + int(i);
    if (layers.pages > 1) {
      if (projection_page_tile(false).contains(u, v)) return object_node_previous;
      if (projection_page_tile(true).contains(u, v)) return object_node_next;
    }
  }
  if (page == Page::History && view.document_enabled[2] && history_save_tile.contains(u, v))
    return node_document_first + 2;
  if (page == Page::History && view.history.return_graph && history_return_tile.contains(u, v))
    return history_return_hit;
  if (page == Page::History && view.draft.kind == Draft::None && view.history.branch_count) {
    if (history_branches_tab.contains(u, v)) return history_branches_hit;
    if (view.history.show_branches && !view.history.open_branch) {
      for (size_t i = 0; i < view.history.branch_count; ++i) {
        if (history_browse_tile(i).contains(u, v))
          return history_browse_first + int(i);
        if (history_branch_tile(i).contains(u, v)) return history_branch_first + int(i);
      }
      return -1;
    }
    if (view.history.fork && history_fork_tile.contains(u, v)) return history_restore_fork_hit;
  }
  if (page == Page::History && (view.draft.kind == Draft::None || view.history.draft_history) &&
      (view.history.open_branch || view.history.count > 1 || view.history.pages > 1)) {
    for (size_t i = 0; i < view.history.count; ++i)
      if (history_card_tile(i).contains(u, v)) return first_slot + int(history_first_card + i);
    if (view.history.pages > 1) {
      if (history_page_tile(false).contains(u, v)) return first_slot + int(history_older);
      if (history_page_tile(true).contains(u, v)) return first_slot + int(history_newer);
    }
  }
  if (page == Page::History && view.history.open_branch) return -1;
  if (page == Page::Tools) {
    for (size_t i = 0; i < view.brush_slider_count; ++i)
      if (view.brush_sliders[i].enabled && brush_slider_tile(i).contains(u, v)) return brush_slider_first + int(i);
  }
  if (page == Page::Selection) {
    const auto &tray = view.selection_tray;
    for (int i = 0; i < selection_control_count; ++i) {
      if ((i == SelectVisible && !tray.can_select_visible) || (i == SelectClear && !tray.can_clear) ||
          (i == SelectIsolate && !tray.can_toggle_isolation)) continue;
      if (selection_control(i).contains(u, v)) return first_slot + i;
    }
    for (size_t i = 0; i < tray.count; ++i) {
      const auto group = tray.rows[i].group;
      if (group && selection_disclosure_tile(i).contains(u, v)) return selection_first_disclosure + int(i);
      if (selection_inspect_tile(i).contains(u, v)) return selection_first_inspect + int(i);
      if (selection_row_tile(i, group).contains(u, v)) return selection_first_row + int(i);
    }
    if (tray.page && selection_page_tile(false).contains(u, v)) return selection_previous;
    if (tray.page + 1 < tray.pages && selection_page_tile(true).contains(u, v)) return selection_next;
    return -1;
  }
  for (size_t i = 0; i < action_count(view); ++i) {
    const auto tile = page == Page::Tools ? tool_slot(i) : page == Page::Functions ? function_slot(view, i) :
                      page == Page::History ? history_node(i) :
                      page == Page::Projection ? projection_control_tile(view.projection, i) :
                      page == Page::TextureSets ? texture_set_control_tile(i) :
                      object_nodes_page(page) ? object_node_control_tile(page, i) : slot(i);
    if (tile.contains(u, v)) return first_slot + int(i);
  }
  return -1;
}
}
