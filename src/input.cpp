// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/input.hpp"
#include "dome/uv.hpp"
#include "spatial-text-grid.hpp"
namespace dome {
const std::array<const char *, 12> &spatial_labels(int page) {
  static const std::array<const char *, 12> meta = {
      "Previous field", "Next field", "Edit text", "Previous value", "Next value", "Image file",
      "Clear", "", "Cancel", "Restore source", "Save project", "Apply"};
  if (page == vrm_meta_page) return meta;
  static const std::array<const char *, 12> view_settings = {
      "Mesh visibility", "Head offset", "Horizontal inner", "Horizontal outer",
      "Vertical up", "Vertical down", "Look-at type", "Look-at settings", "Cancel", "Restore original", "Save", "Apply"};
  static const std::array<const char *, 12> view_mesh = {
      "Previous mesh", "Next mesh", "Ten earlier", "Ten later", "Inherit", "Auto",
      "Both", "First person", "Back", "Third person", "Save", "Apply"};
  static const std::array<const char *, 12> view_numbers = {
      "Previous field", "Next field", "Curve keys", "Use linear", "Decrease", "Increase",
      "Fine steps", "Use default", "Back", "", "Save", "Apply"};
  static const std::array<const char *, 12> view_curve = {
      "Previous key", "Next key", "Previous field", "Next field", "Decrease", "Increase",
      "Fine steps", "Insert key", "Back", "Delete key", "Save", "Apply"};
  if (page == vrm_view_settings_page) return view_settings;
  if (page == vrm_view_mesh_page) return view_mesh;
  if (page == vrm_view_numbers_page) return view_numbers;
  if (page == vrm_view_curve_page) return view_curve;
  static const std::array<const char *, 12> attachment = {
      "Previous avatar", "Next avatar", "Previous bone", "Next bone", "", "",
      "", "", "Cancel", "", "Attach", ""};
  if (page == avatar_attachment_page) return attachment;
  static const std::array<const char *, 12> spring_settings = {
      "Previous target", "Next target", "Previous setting", "Next setting",
      "Decrease", "Increase", "Fine steps", "Collider shape", "Cancel", "Revert target", "", "Apply"};
  if (page == vrm_spring_settings_page) return spring_settings;
  static const std::array<const char *, 12> spring_structure = {
      "Previous record", "Next record", "Chains", "Colliders", "Groups", "Add", "Edit", "Groups used",
      "Cancel", "Remove record", "Set center", "Apply"};
  if (page == vrm_spring_structure_page) return spring_structure;
  static const std::array<const char *, 12> spring_picker = {
      "Previous", "Next", "Skip back 10", "Skip ahead 10", "", "", "", "", "Back", "", "", "Select"};
  if (page == vrm_spring_picker_page) return spring_picker;
  static const std::array<const char *, 12> spring_joints = {
      "Previous joint", "Next joint", "Skip back 10", "Skip ahead 10", "Insert joint", "Remove joint",
      "Endpoint", "", "Back", "", "", ""};
  if (page == vrm_spring_joints_page) return spring_joints;
  static const std::array<const char *, 12> spring_endpoint = {
      "Previous axis", "Next axis", "", "", "Decrease", "Increase", "Fine steps", "",
      "Back", "Remove", "", "Set endpoint"};
  if (page == vrm_spring_endpoint_page) return spring_endpoint;
  static const std::array<const char *, 12> spring_members = {
      "Previous", "Next", "Skip back 10", "Skip ahead 10", "Toggle link", "", "", "", "Back", "", "", ""};
  if (page == vrm_spring_members_page) return spring_members;
  static const std::array<const char *, 12> constraints = {
      "Previous", "Next", "Add", "Set source", "Roll", "Aim", "Rotation", "Axis / weight",
      "Cancel", "Remove", "Restore original", "Apply"};
  if (page == vrm_constraint_page) return constraints;
  if (page == vrm_constraint_picker_page) return spring_picker;
  static const std::array<const char *, 12> constraint_settings = {
      "Previous axis", "Next axis", "", "", "Weight -", "Weight +", "Fine steps", "", "Back", "", "", ""};
  if (page == vrm_constraint_settings_page) return constraint_settings;
  static const std::array<const char*,12> filters={"Brush controls","Blur color layer","Use MToon 1.0 on set","","","","Cancel work","Save","Back","Undo","Redo",""};
  if(page==32)return filters;
  static const std::array<const char*,12> emission={"Brush RGB","Brush units","Material radiance","Source factors","Relative / normalize","Physical brush","Brush black","Paint emission","Back","Undo","Redo","Close"};
  if(page==30)return emission;
  static const std::array<const char*,12> sets={"Previous set","Next set","Pick faces","Clear faces","New from faces","Assign to set","Resolution","Material color","Back","Undo","Redo","Save"};
  if(page==31)return sets;
  static const std::array<const char *,12> exporting={"Strict glTF","Editable 256","Editable 512","Editable 1024","Avatar VRM","Native Save","V1 edit256","Cancel work","Back","Close","V1 edit512","V1 edit1024"};
  if(page==28)return exporting;
  static const std::array<const char*,12> expressions={"Previous expression","Next expression","Weight -","Weight +","Reset weights","Apply static pose","Cancel preview","Authored","Back","Core PBR","",""};
  if(page==29)return expressions;
  static const std::array<const char *,12> preview={"Authored","Core PBR","More views","Expressions","Head camera","VRM springs","Spring settings","Spring structure","Back","Node constraints","First person","Third person"};
  if(page==26)return preview;
  static const std::array<const char *,12> additional_views = {
      "Look at viewer", "Toon preview", "First-person and look-at", "Avatar metadata",
      "Export VRM 1.0", "Editable VRM 1.0", "Creator VRM 1.0 metadata", "", "Back", "", "", ""};
  if(page==vrm_additional_view_page)return additional_views;
  static const std::array<const char *, 12> root = {
      "Clay", "Carve",       "Smooth",  "Flatten",   "Undo",       "Redo",
      "Save", "Export options", "Objects", "Materials", "Brush size", "Selection"};
  static const std::array<const char *, 12> objects = {
      "New sphere", "New empty",  "Duplicate",  "Next",
      "Previous",   "Visibility", "Lock",       "Delete",
      "Back",       "Mesh tools", "Avatars",    "Sculpt layers"};
  static const std::array<const char *, 12> materials = {
      "Base color", "Texture sets", "White",   "Paint tools",
      "Metallic",   "Roughness", "Opacity", "UV editor",
      "Back",       "View options",      "PBR",     "Flow"};
  static const std::array<const char *, 12> paint = {
      "Make mesh",   "Edit source", "Paint color", "Paint metal",
      "Paint rough", "Paint glow",  "Mask",        "Add layer",
      "Back",        "Next layer",  "Erase",       "Controls"};
  static const std::array<const char *, 12> colors = {
      "Red",    "Green",  "Blue", "White",      "Black",        "Warm",
      "Flow +", "Flow -", "Back", "Show layer", "Delete layer", "Layer alpha"};
  static const std::array<const char *, 12> controls = {
      "Color",      "Metal value", "Rough value", "Emission / HDR",
      "Mask value", "Flow",        "Layer alpha", "Brush size",
      "Back",       "Image projection",     "Filters",     "Layer order"};
  static const std::array<const char *, 12> sculpt = {
      "Add layer",  "Next layer", "Previous",     "Show layer",
      "Lock layer", "Strength",   "Delete layer", "Resolution",
      "Back",       "Procedural", "Recovery",     "Masks / symmetry"};
  static const std::array<const char *, 12> recovery = {
      "Refresh", "Next project", "Previous", "Recover", "Save", "Center",
      "Undo", "Redo", "Back", "Export glTF", "Objects", "Materials"};
  static const std::array<const char *, 12> avatars = {
      "Female CC0", "Male CC0", "Center part", "Next part", "Previous part", "Rig and shapes",
      "Delete group", "Ungroup", "Back", "Undo", "Redo", "Save"};
  static const std::array<const char *, 12> mesh = {
      "Prepare paint", "Voxel remesh", "Polygon edit", "UV editor",
      "Plane cut", "Isotropic remesh", "Baking", "Shapekeys",
      "Back", "Holding", "Import", "Retopology"};
  static const std::array<const char *, 12> rig = {
      "Rotate joint", "Next joint", "Previous joint", "Shapekey weight",
      "Next shape", "Previous shape", "Reset pose", "Humanoid fitting",
      "Back", "Redo", "Weights", "Export avatar"};
  static const std::array<const char *, 12> weights = {
      "Paint weights", "Next joint", "Previous joint", "Mode",
      "Strength", "Target", "Symmetry", "Joint lock",
      "Back", "Linked parts", "Brush size", "Bind / transfer"};
  static const std::array<const char *,12> baking={"Source / cage", "Projection bounds", "Bake quality", "Bake surface", "Clear baked", "Cancel work", "Undo", "Redo", "Back", "Preparation policy", "Export glTF", "Projection policy"};
  static const std::array<const char *,12> skin={"Source", "Method", "Distances", "Falloff", "Influence cap", "Prune", "Use locks", "Bind / transfer", "Back", "Undo", "Redo", "Cancel work"};
  static const std::array<const char *,12> retopo = {
      "New patch", "Tool mode", "Make face", "Connect edge", "Delete points", "Relax",
      "Pin points", "Seam edge", "Back", "Snap range", "Apply patch", "Cancel patch"};
  static const std::array<const char *,12> cut={"Start cut","Offset","Direction","Cap color","From hand","Flip side","Cap","Apply cut","Back","Undo","Redo","Cancel cut"};
  static const std::array<const char *,12> masks = {
    "Paint mask", "Mask mode", "Strength", "Protect all", "Clear mask", "Invert mask",
    "Mirror X", "Mirror Y", "Back", "Mirror Z", "Planes / view", "Cancel work"};
  static const std::array<const char *,12> procedural={"Pattern","Face","Grid","Coverage / shape","Depth","Seed","Apply detail","Next seed","Back","Undo","Redo","Cancel work"};
  static const std::array<const char *,12> holding={"Object grab mode","Hold selected","Release held","Ghost others","Visibility","Previous","Next","Center","Back","Move left","Move right","Cancel motion"};
  static const std::array<const char*,12> importing={"Browse / refresh","Previous file","Next file","Open folder","Parent folder","Options","Import","Cancel","Back","Undo","Redo","Save"};
  static const std::array<const char*,12> import_options={"Format","Units","Axes","Normals","Paint size","Materials","Custom unit","Defaults","Back","Editable atlas","Import","Cancel"};
  static const std::array<const char*,12> polygon={"Start / resume","Vertices","Edges","Faces","Move / select","Add / toggle","Distance","Extrude","Back","Topology","Apply","Cancel"};
  static const std::array<const char*,12> polygon_topology={"All / none","Inset faces","Bridge loops","Dissolve edges","Weld vertices","Cut edges","Cuts","Connect vertices","Back","Delete faces","Flip faces","Cancel"};
  static const std::array<const char*,12> shapes={"New neutral","Capture mix","Duplicate","Mirror","Shape weight","Previous shape","Next shape","Restore original","Back","Undo","Redo","Edit / finish target"};
  static const std::array<const char*,12> projection={"Browse images","Previous","Next","Options","Preview","Use image","Color / stencil","Place projector","Back","Color presets","Decrease","Increase"};
  static const std::array<const char*,12> fitting={"Previous landmark","Next landmark","Place landmark","Remove landmark","X -","X +","Y -","Y +","Z -","Z +","Fit and bind","Cancel fitting"};
  return page == 27 ? fitting : page == 25 ? projection : page == 24 ? shapes : page == 22 ? polygon_topology : page == 19 ? polygon : page == 23 ? import_options : page == 21 ? importing : page == 20 ? holding : page == 18 ? procedural : page == 17 ? cut : page == 16 ? retopo : page == 15 ? masks : page == 14 ? skin
         : page == 13 ? weights : page == 12 ? baking
         : page == 11 ? rig
         : page == 10 ? mesh
         : page == 9 ? avatars
         : page == 8 ? recovery
         : page == 7 ? sculpt
         : page == 1 ? objects
         : page == 2 ? materials
         : page == 3 ? paint
         : page == 4 ? colors
         : page == 6 ? controls
                     : root;
}
std::optional<VrParameter> spatial_parameter(int page, int sector) {
  if(page==31){if(sector==6)return VrParameter::TextureResolution;if(sector==7)return VrParameter::BaseColor;return {};}
  if(page==24&&sector==3)return VrParameter::ShapeMirror;
  if(page==30){if(sector==0)return VrParameter::InkEmission;if(sector==1)return VrParameter::InkEmissionUnits;if(sector==2)return VrParameter::MaterialEmission;if(sector==3)return VrParameter::EmissionSource;return {};}
  if(page==24&&sector==4)return VrParameter::MorphWeight;
  if(page==24&&sector==7)return VrParameter::ShapeRestore;
  if(page==12&&sector==9)return VrParameter::BakeColors;
  if(page==19&&sector==6)return VrParameter::PolygonDistance;
  if(page==22&&sector==6)return VrParameter::PolygonCuts;
  if(page==12&&sector==11)return VrParameter::BakeProjection;
  if(page==18 && sector>=0 && sector<6) {
    static const VrParameter params[]={VrParameter::ProceduralPattern,VrParameter::ProceduralFace,VrParameter::ProceduralGrid,VrParameter::ProceduralCoverage,VrParameter::ProceduralDepth,VrParameter::ProceduralSeed};
    return params[sector];
  }
  if(page==23&&sector==6)return VrParameter::ImportUnitScale;
  if(page==17&&sector>=1&&sector<=3)return sector==1?VrParameter::CutOffset:sector==2?VrParameter::CutDirection:VrParameter::CutCapColor;
  if (page == 15) {
    if (sector == 1) return VrParameter::SculptMaskMode;
    if (sector == 2) return VrParameter::SculptMaskStrength;
    if (sector == 10) return VrParameter::SculptPlanes;
  }
  if (page == 16 && sector == 9) return VrParameter::RetopoDistance;
  if(page==12 && sector>=0 && sector<3)return sector==0?VrParameter::BakeSource:sector==1?VrParameter::BakeDistances:VrParameter::BakeQuality;
  if(page==14 && sector>=0 && sector<6) {
    static const std::array<VrParameter,6> parameters={VrParameter::SkinSource,VrParameter::SkinMode,VrParameter::SkinDistances,VrParameter::SkinFalloff,VrParameter::SkinInfluences,VrParameter::SkinPrune};
    return parameters[sector];
  }
  if (page == 13 && sector == 4) return VrParameter::WeightStrength;
  if (page == 13 && sector == 5) return VrParameter::WeightValue;
  if (page == 13 && sector == 10) return VrParameter::BrushRadius;
  if (page == 11 && sector == 0) return VrParameter::RigRotation;
  if (page == 11 && sector == 3) return VrParameter::MorphWeight;
  if (page == 10 && sector == 1)
    return VrParameter::VoxelSize;
  if (page == 10 && sector == 3)
    return VrParameter::UvEdit;
  if(page==10&&sector==5)return VrParameter::TriangleEdge;
  if (page == 7 && sector == 7)
    return VrParameter::SculptResolution;
  if (page == 7 && sector == 5)
    return VrParameter::SculptOpacity;
  if (page == 0) {
    if (sector == 10)
      return VrParameter::BrushRadius;

  }
  if (page == 2) {
    switch (sector) {
    case 0:
      return VrParameter::BaseColor;
    case 4:
      return VrParameter::Metallic;
    case 5:
      return VrParameter::Roughness;
    case 6:
      return VrParameter::Opacity;
    case 7:
      return VrParameter::UvEdit;
    case 11:
      return VrParameter::Flow;
    default:
      break;
    }
  }
  if (page == 6) {
    static const std::array<VrParameter, 12> controls = {
        VrParameter::InkColor,     VrParameter::InkMetallic,
        VrParameter::InkRoughness, VrParameter::None,
        VrParameter::Mask,         VrParameter::Flow,
        VrParameter::LayerOpacity, VrParameter::BrushRadius,
        VrParameter::None,         VrParameter::None,
        VrParameter::None,         VrParameter::LayerOrder};
    if (sector >= 0 && sector < 12 && controls[sector] != VrParameter::None)
      return controls[sector];
  }
  return {};
}
std::optional<SpatialCommand> spatial_action(int page, int index) {
  if (page == vrm_meta_page && index >= 0 && index < 12 && index != 7)
    return SpatialCommand(int(SpatialCommand::VrmMetaPrevious) + index - (index > 7));
  if (vrm_view_page(page)) {
    if (index < 0 || index >= 12) return {};
    using C = SpatialCommand;
    static const std::array<C, 12> settings = {
        C::VrmViewMesh, C::VrmViewOffset, C::VrmViewInner, C::VrmViewOuter, C::VrmViewUp, C::VrmViewDown,
        C::VrmViewType, C::VrmViewToggle, C::VrmViewCancel, C::VrmViewRestore, C::VrmViewSave, C::VrmViewApply};
    static const std::array<C, 12> mesh = {
        C::VrmViewPreviousMesh, C::VrmViewNextMesh, C::VrmViewEarlierMesh, C::VrmViewLaterMesh,
        C::VrmViewInherit, C::VrmViewAuto, C::VrmViewBoth, C::VrmViewFirst,
        C::VrmViewBack, C::VrmViewThird, C::VrmViewSave, C::VrmViewApply};
    static const std::array<C, 12> curve = {
        C::VrmViewPreviousKey, C::VrmViewNextKey, C::VrmViewPreviousField, C::VrmViewNextField,
        C::VrmViewDecrease, C::VrmViewIncrease, C::VrmViewFine, C::VrmViewInsertKey,
        C::VrmViewBack, C::VrmViewDeleteKey, C::VrmViewSave, C::VrmViewApply};
    if (page == vrm_view_settings_page) return settings[index];
    if (page == vrm_view_mesh_page) return mesh[index];
    if (page == vrm_view_curve_page) return curve[index];
    switch (index) {
    case 0: return C::VrmViewPreviousField;
    case 1: return C::VrmViewNextField;
    case 2: return C::VrmViewCurve;
    case 3: return C::VrmViewCurveLinear;
    case 4: return C::VrmViewDecrease;
    case 5: return C::VrmViewIncrease;
    case 6: return C::VrmViewFine;
    case 7: return C::VrmViewDefaultField;
    case 8: return C::VrmViewBack;
    case 10: return C::VrmViewSave;
    case 11: return C::VrmViewApply;
    default: return {};
    }
  }
  if(page==32){if(index==1)return SpatialCommand::BlurColorLayer;if(index==2)return SpatialCommand::TextureMToon;if(index==6)return SpatialCommand::CancelWork;if(index==7)return SpatialCommand::Save;if(index==9)return SpatialCommand::Undo;if(index==10)return SpatialCommand::Redo;return {};}
  if(page==31){if(index>=0&&index<6)return SpatialCommand(int(SpatialCommand::TexturePrevious)+index);if(index==9)return SpatialCommand::Undo;if(index==10)return SpatialCommand::Redo;if(index==11)return SpatialCommand::Save;return {};}
  if(page==30){if(index==4)return SpatialCommand::EmissionRelative;if(index==5)return SpatialCommand::EmissionPhysical;if(index==6)return SpatialCommand::EmissionBlack;if(index==7)return SpatialCommand::PaintGlow;if(index==9)return SpatialCommand::Undo;if(index==10)return SpatialCommand::Redo;return {};}
  if(page==29){
    switch(index){case 0:return SpatialCommand::ExpressionPrevious;case 1:return SpatialCommand::ExpressionNext;case 2:return SpatialCommand::ExpressionDecrease;case 3:return SpatialCommand::ExpressionIncrease;case 4:return SpatialCommand::ExpressionReset;case 5:return SpatialCommand::ExpressionApply;case 6:return SpatialCommand::ExpressionCancel;case 7:return SpatialCommand::PreviewAuthored;case 9:return SpatialCommand::PreviewPbr;default:return {};}
  }
  if(page==2&&index==9)return {};
  if(page==vrm_additional_view_page){
    if(index==0)return SpatialCommand::PreviewVrmGaze;
    if(index==1)return SpatialCommand::PreviewToon;
    if(index==2)return SpatialCommand::VrmViewBegin;
    if(index==3)return SpatialCommand::VrmMetaBegin;
    if(index==4)return SpatialCommand::ExportCreatorVrm1;
    if(index==5)return SpatialCommand::ExportEditableCreatorVrm1;
    if(index==6)return SpatialCommand::CreatorVrmMetaBegin;
    return {};
  }
  if(page==26){
    if(index==3)return SpatialCommand::ExpressionBegin;
    if(index==0)return SpatialCommand::PreviewAuthored;
    if(index==1)return SpatialCommand::PreviewPbr;
    if(index==4)return SpatialCommand::PreviewVrmHeadCamera;
    if(index==5)return SpatialCommand::PreviewVrmSprings;
    if(index==6)return SpatialCommand::SpringSettingsBegin;
    if(index==7)return SpatialCommand::SpringStructureBegin;
    if(index==9)return SpatialCommand::ConstraintBegin;
    if(index==10)return SpatialCommand::PreviewVrmFirstPerson;
    if(index==11)return SpatialCommand::PreviewVrmThirdPerson;
    return {};
  }
  if (index < 0 || index >= 12 || page < 0 || page >= spatial_page_count || page == 5 ||
      spatial_parameter(page, index))
    return {};
  if (page == avatar_attachment_page) {
    if (index < 4) return SpatialCommand(int(SpatialCommand::AttachPreviousAvatar) + index);
    if (index == 8) return SpatialCommand::AttachBoneCancel;
    if (index == 10) return SpatialCommand::AttachBoneApply;
    return {};
  }
  if (page == vrm_spring_settings_page) {
    if (index >= 0 && index < 8) return SpatialCommand(int(SpatialCommand::SpringPreviousTarget) + index);
    if (index == 8) return SpatialCommand::SpringSettingsCancel;
    if (index == 9) return SpatialCommand::SpringRevertTarget;
    if (index == 11) return SpatialCommand::SpringSettingsApply;
    return {};
  }
  if (page == vrm_spring_structure_page)
    return SpatialCommand(int(SpatialCommand::SpringStructurePrevious) + index);
  if (page == vrm_spring_endpoint_page) {
    switch (index) {
    case 0: return SpatialCommand::SpringEndpointPrevious;
    case 1: return SpatialCommand::SpringEndpointNext;
    case 4: return SpatialCommand::SpringEndpointDecrease;
    case 5: return SpatialCommand::SpringEndpointIncrease;
    case 6: return SpatialCommand::SpringEndpointFine;
    case 8: return SpatialCommand::SpringStructureBack;
    case 9: return SpatialCommand::SpringEndpointRemove;
    case 11: return SpatialCommand::SpringEndpointSet;
    default: return {};
    }
  }
  if (page == vrm_constraint_page)
    return SpatialCommand(int(SpatialCommand::ConstraintPrevious) + index);
  if (page == vrm_constraint_picker_page) {
    if (index < 4) return SpatialCommand(int(SpatialCommand::ConstraintPickPrevious) + index);
    if (index == 8) return SpatialCommand::ConstraintBack;
    if (index == 11) return SpatialCommand::ConstraintPickSelect;
    return {};
  }
  if (page == vrm_constraint_settings_page) {
    if (index == 0) return SpatialCommand::ConstraintPreviousAxis;
    if (index == 1) return SpatialCommand::ConstraintNextAxis;
    if (index == 4) return SpatialCommand::ConstraintDecrease;
    if (index == 5) return SpatialCommand::ConstraintIncrease;
    if (index == 6) return SpatialCommand::ConstraintFine;
    if (index == 8) return SpatialCommand::ConstraintBack;
    return {};
  }
  if (page == vrm_spring_picker_page || page == vrm_spring_joints_page || page == vrm_spring_members_page) {
    if (index >= 0 && index < 4) return SpatialCommand(int(SpatialCommand::SpringStructurePickPrevious) + index);
    if (index == 8) return SpatialCommand::SpringStructureBack;
    if (page == vrm_spring_picker_page && index == 11) return SpatialCommand::SpringStructurePickSelect;
    if (page == vrm_spring_joints_page && index == 4) return SpatialCommand::SpringStructureJointInsert;
    if (page == vrm_spring_joints_page && index == 5) return SpatialCommand::SpringStructureJointRemove;
    if (page == vrm_spring_joints_page && index == 6) return SpatialCommand::SpringEndpointOpen;
    if (page == vrm_spring_members_page && index == 4) return SpatialCommand::SpringStructureMemberToggle;
    return {};
  }
  if(page==28){
    static const SpatialCommand commands[]={SpatialCommand::Export,SpatialCommand::ExportEditable256,SpatialCommand::ExportEditable512,SpatialCommand::ExportEditable1024,SpatialCommand::ExportAvatar,SpatialCommand::Save,SpatialCommand::Undo,SpatialCommand::CancelWork};
    if(index==6)return SpatialCommand::ExportEditableAvatar256;
    if(index==10)return SpatialCommand::ExportEditableAvatar512;
    if(index==11)return SpatialCommand::ExportEditableAvatar1024;
    return index<8?std::optional<SpatialCommand>(commands[index]):std::nullopt;
  }
  if(page==0&&index==7)return {}; // Discoverable export-policy navigation.
  if(page==27){static const SpatialCommand commands[]={SpatialCommand::RigFitPrevious,SpatialCommand::RigFitNext,SpatialCommand::RigFitPlace,SpatialCommand::RigFitOptions,SpatialCommand::RigFitXDown,SpatialCommand::RigFitXUp,SpatialCommand::RigFitYDown,SpatialCommand::RigFitYUp,SpatialCommand::RigFitZDown,SpatialCommand::RigFitZUp,SpatialCommand::RigFitApply,SpatialCommand::RigFitCancel};return commands[index];}
  if(page==25){
    static const SpatialCommand commands[]={SpatialCommand::ProjectionBrowse,SpatialCommand::ProjectionPrevious,SpatialCommand::ProjectionNext,SpatialCommand::ProjectionOpen,SpatialCommand::ProjectionParent,SpatialCommand::ProjectionToggle,SpatialCommand::ProjectionUsage,SpatialCommand::ProjectionPlace,SpatialCommand::Undo,SpatialCommand::Undo,SpatialCommand::ProjectionDecrease,SpatialCommand::ProjectionIncrease};
    return index==8||index==9?std::nullopt:std::optional<SpatialCommand>(commands[index]);
  }
  if(page==24){
    static const std::array<SpatialCommand,12> shapes={SpatialCommand::ShapeNew,SpatialCommand::ShapeCapture,SpatialCommand::ShapeDuplicate,SpatialCommand::ShapeMirror,SpatialCommand::Undo,SpatialCommand::RigPreviousMorph,SpatialCommand::RigNextMorph,SpatialCommand::Undo,SpatialCommand::Undo,SpatialCommand::Undo,SpatialCommand::Redo,SpatialCommand::ShapeSculpt};
    return index==8?std::nullopt:std::optional<SpatialCommand>(shapes[index]);
  }
  if(page==19){
    static const SpatialCommand commands[]={SpatialCommand::PolygonBegin,SpatialCommand::PolygonVertices,SpatialCommand::PolygonEdges,SpatialCommand::PolygonFaces,SpatialCommand::PolygonMoveMode,SpatialCommand::PolygonAdditive,SpatialCommand::Undo,SpatialCommand::PolygonExtrude,SpatialCommand::Undo,SpatialCommand::Undo,SpatialCommand::PolygonApply,SpatialCommand::PolygonCancel};
    return index==6||index==8||index==9?std::nullopt:std::optional<SpatialCommand>(commands[index]);
  }
  if(page==22){
    static const SpatialCommand commands[]={SpatialCommand::PolygonSelectAll,SpatialCommand::PolygonInset,SpatialCommand::PolygonBridge,SpatialCommand::PolygonDissolve,SpatialCommand::PolygonWeld,SpatialCommand::PolygonCutEdges,SpatialCommand::Undo,SpatialCommand::PolygonConnect,SpatialCommand::Undo,SpatialCommand::PolygonDelete,SpatialCommand::PolygonFlip,SpatialCommand::PolygonCancel};
    return index==6||index==8?std::nullopt:std::optional<SpatialCommand>(commands[index]);
  }
  if(page==18) {
    if(index<6 || index==8)return {};
    static const SpatialCommand commands[]={SpatialCommand::ProceduralApply,SpatialCommand::ProceduralNextSeed,SpatialCommand::Undo,SpatialCommand::Undo,SpatialCommand::Redo,SpatialCommand::CancelWork};
    return commands[index-6];
  }
  if(page==21){
    static const std::array<SpatialCommand,12> actions={SpatialCommand::ImportBrowse,SpatialCommand::ImportPrevious,SpatialCommand::ImportNext,SpatialCommand::ImportOpen,
      SpatialCommand::ImportParent,SpatialCommand::Undo,SpatialCommand::ImportApply,SpatialCommand::ImportCancel,SpatialCommand::Undo,SpatialCommand::Undo,SpatialCommand::Redo,SpatialCommand::Save};
    return index==5||index==8?std::nullopt:std::optional<SpatialCommand>(actions[index]);
  }
  if(page==23){
    static const std::array<SpatialCommand,12> actions={SpatialCommand::ImportFormat,SpatialCommand::ImportUnits,SpatialCommand::ImportAxes,SpatialCommand::ImportNormals,
      SpatialCommand::ImportResolution,SpatialCommand::ImportMaterials,SpatialCommand::Undo,SpatialCommand::ImportDefaults,SpatialCommand::Undo,SpatialCommand::ImportTextureAtlas,SpatialCommand::ImportApply,SpatialCommand::ImportCancel};
    return index==6||index==8?std::nullopt:std::optional<SpatialCommand>(actions[index]);
  }
  if(page==17){
    static const std::array<SpatialCommand,12> cut={SpatialCommand::CutBegin,SpatialCommand::Undo,SpatialCommand::Undo,SpatialCommand::Undo,
      SpatialCommand::CutHand,SpatialCommand::CutFlip,SpatialCommand::CutCap,SpatialCommand::CutApply,SpatialCommand::Undo,
      SpatialCommand::Undo,SpatialCommand::Redo,SpatialCommand::CutCancel};
    if(index<0||index>11||(index>=1&&index<=3)||index==8)return {};
    return cut[index];
  }
  if(page==15) {
    static const std::array<SpatialCommand,12> actions={SpatialCommand::SculptMaskResume,SpatialCommand::Undo,SpatialCommand::Undo,SpatialCommand::SculptMaskFill,SpatialCommand::SculptMaskClear,SpatialCommand::SculptMaskInvert,SpatialCommand::SculptMirrorX,SpatialCommand::SculptMirrorY,SpatialCommand::Undo,SpatialCommand::SculptMirrorZ,SpatialCommand::Undo,SpatialCommand::CancelWork};
    return index==8?std::nullopt:std::optional<SpatialCommand>(actions[index]);
  }
  if(page==14) {
    static const std::array<SpatialCommand,6> actions={SpatialCommand::SkinUseLocks,SpatialCommand::BindSkin,SpatialCommand::Undo,SpatialCommand::Undo,SpatialCommand::Redo,SpatialCommand::CancelWork};
    return index<6 || index==8?std::nullopt:std::optional<SpatialCommand>(actions[index-6]);
  }
  if (page == 16) {
    static const std::array<SpatialCommand,12> retopo = {
      SpatialCommand::RetopoBegin, SpatialCommand::RetopoMode, SpatialCommand::RetopoFace,
      SpatialCommand::RetopoWire, SpatialCommand::RetopoDelete, SpatialCommand::RetopoRelax,
      SpatialCommand::RetopoPin, SpatialCommand::RetopoSeam, SpatialCommand::Undo,
      SpatialCommand::Undo, SpatialCommand::RetopoApply, SpatialCommand::RetopoCancel};
    if (index < 0 || index >= 12 || index == 8 || index == 9) return {};
    return retopo[index];
  }
  if(page==12){
    if(index==9)return {};
    if(index<3 || index==8 || index<0 || index>11)return {};
    static const std::array<SpatialCommand,12> commands={SpatialCommand::BakeSurface,SpatialCommand::BakeSurface,SpatialCommand::BakeSurface,SpatialCommand::BakeSurface,SpatialCommand::ClearBake,SpatialCommand::CancelWork,SpatialCommand::Undo,SpatialCommand::Redo,SpatialCommand::Undo,SpatialCommand::Save,SpatialCommand::Export,SpatialCommand::Center};
    return commands[index];
  }
  if (page == 13) {
    static const std::array<SpatialCommand, 12> weights = {
      SpatialCommand::WeightToggle, SpatialCommand::RigNextJoint, SpatialCommand::RigPreviousJoint,
      SpatialCommand::WeightMode, SpatialCommand::Undo, SpatialCommand::Undo,
      SpatialCommand::WeightSymmetry, SpatialCommand::WeightLock, SpatialCommand::Undo,
      SpatialCommand::WeightLinked, SpatialCommand::Undo, SpatialCommand::Save};
    return index == 8 || index == 11 ? std::nullopt : std::optional<SpatialCommand>(weights[index]);
  }
  if (page == 11) {
    static const std::array<SpatialCommand, 12> rig = {
      SpatialCommand::Undo, SpatialCommand::RigNextJoint, SpatialCommand::RigPreviousJoint,
      SpatialCommand::Undo, SpatialCommand::RigNextMorph, SpatialCommand::RigPreviousMorph,
      SpatialCommand::RigResetPose, SpatialCommand::RigFitBegin, SpatialCommand::Undo,
      SpatialCommand::Redo, SpatialCommand::Save, SpatialCommand::ExportAvatar};
    return index == 8 || index == 10 ? std::nullopt : std::optional<SpatialCommand>(rig[index]);
  }
  if(page==20){static const std::array<SpatialCommand,12> actions={SpatialCommand::ObjectGrabMode,SpatialCommand::HoldObject,SpatialCommand::ReleaseObject,SpatialCommand::GhostOthers,SpatialCommand::Visibility,SpatialCommand::Previous,SpatialCommand::Next,SpatialCommand::Center,SpatialCommand::Center,SpatialCommand::Left,SpatialCommand::Right,SpatialCommand::CancelObjectGrab};return index==8?std::nullopt:std::optional<SpatialCommand>(actions[index]);}
  if (page == 9) {
    static const std::array<SpatialCommand,12> avatars = {
      SpatialCommand::CreateFemale, SpatialCommand::CreateMale, SpatialCommand::Center,
      SpatialCommand::Next, SpatialCommand::Previous, SpatialCommand::Center,
      SpatialCommand::DeleteGroup, SpatialCommand::Ungroup, SpatialCommand::Undo,
      SpatialCommand::Undo, SpatialCommand::Redo, SpatialCommand::Save};
    return index == 8 || index == 5 ? std::nullopt : std::optional<SpatialCommand>(avatars[index]);
  }
  if (page == 10) {
    static const std::array<SpatialCommand, 12> mesh = {
        SpatialCommand::MakeMesh, SpatialCommand::Undo, SpatialCommand::EditSource,
        SpatialCommand::Undo, SpatialCommand::Center, SpatialCommand::Undo,
        SpatialCommand::Undo, SpatialCommand::Undo, SpatialCommand::Undo,
        SpatialCommand::Left, SpatialCommand::Right, SpatialCommand::Undo};
    return (index==2 || (index >= 4 && index <= 11)) ? std::nullopt
                                    : std::optional<SpatialCommand>(mesh[index]);
  }
  if (page == 8) {
    static const std::array<SpatialCommand, 12> recovery = {
      SpatialCommand::RecoveryRefresh, SpatialCommand::RecoveryNext,
      SpatialCommand::RecoveryPrevious, SpatialCommand::RecoveryRestore,
      SpatialCommand::Save, SpatialCommand::Center,
      SpatialCommand::Undo, SpatialCommand::Redo, SpatialCommand::Undo,
      SpatialCommand::Export, SpatialCommand::Undo, SpatialCommand::Undo};
    return index == 8 || index > 9 ? std::nullopt
                                   : std::optional<SpatialCommand>(recovery[index]);
  }
  if (page == 7) {
    static const std::array<SpatialCommand, 12> sculpt = {
        SpatialCommand::SculptAdd,      SpatialCommand::SculptNext,
        SpatialCommand::SculptPrevious, SpatialCommand::SculptVisible,
        SpatialCommand::SculptLock,     SpatialCommand::SculptOpacity,
        SpatialCommand::SculptDelete,   SpatialCommand::Undo,
        SpatialCommand::Undo,           SpatialCommand::Redo,
        SpatialCommand::Center,         SpatialCommand::Save};
    return index == 8 || index == 9 || index == 10 || index == 11 ? std::nullopt
                      : std::optional<SpatialCommand>(sculpt[index]);
  }
  if ((page == 0 && (index < 4 || index == 8 || index == 9)) ||
      (page != 0 && index == 8) || (page == 2 && index == 3) ||
      (page == 3 && index == 11) || (page == 1 && (index == 9 || index == 10 || index == 11)))
    return {};
  static const std::array<SpatialCommand, 12> root = {
      SpatialCommand::Undo, SpatialCommand::Undo,   SpatialCommand::Undo,
      SpatialCommand::Undo, SpatialCommand::Undo,   SpatialCommand::Redo,
      SpatialCommand::Save, SpatialCommand::Export, SpatialCommand::Undo,
      SpatialCommand::Undo, SpatialCommand::Larger, SpatialCommand::SelectionMode};
  static const std::array<SpatialCommand, 12> objects = {
      SpatialCommand::NewSphere, SpatialCommand::NewEmpty,
      SpatialCommand::Duplicate, SpatialCommand::Next,
      SpatialCommand::Previous,  SpatialCommand::Visibility,
      SpatialCommand::Lock,      SpatialCommand::Delete,
      SpatialCommand::Undo,      SpatialCommand::Left,
      SpatialCommand::Right,     SpatialCommand::Center};
  static const std::array<SpatialCommand, 12> materials = {
      SpatialCommand::Warm,    SpatialCommand::Blue,
      SpatialCommand::White,   SpatialCommand::Dark,
      SpatialCommand::MetalUp, SpatialCommand::MetalDown,
      SpatialCommand::RoughUp, SpatialCommand::RoughDown,
      SpatialCommand::Undo,    SpatialCommand::Toon,
      SpatialCommand::Pbr,     SpatialCommand::Opacity};
  static const std::array<SpatialCommand, 12> paint = {
      SpatialCommand::MakeMesh,   SpatialCommand::EditSource,
      SpatialCommand::PaintColor, SpatialCommand::PaintMetal,
      SpatialCommand::PaintRough, SpatialCommand::PaintGlow,
      SpatialCommand::PaintMask,  SpatialCommand::AddLayer,
      SpatialCommand::Undo,       SpatialCommand::NextLayer,
      SpatialCommand::ErasePaint, SpatialCommand::Undo};
  static const std::array<SpatialCommand, 12> colors = {
      SpatialCommand::PaintRed,    SpatialCommand::PaintGreen,
      SpatialCommand::PaintBlue,   SpatialCommand::PaintWhite,
      SpatialCommand::PaintBlack,  SpatialCommand::PaintWarm,
      SpatialCommand::FlowUp,      SpatialCommand::FlowDown,
      SpatialCommand::Undo,        SpatialCommand::LayerVisible,
      SpatialCommand::DeleteLayer, SpatialCommand::LayerOpacity};
  if (page == 6) return {};
  // Future registered-page handlers must return above; unknown pages cannot
  // accidentally fall through to the root menu's commands.
  if(page>4)return {};
  return (page == 1   ? objects
          : page == 2 ? materials
          : page == 3 ? paint
          : page == 4 ? colors
                      : root)[index];
}
void SpatialInput::cancel() {
  if (stroke_active()) {
    if (backend.cancel)
      backend.cancel();
    else
      volume_->cancel_stroke();
  }
  device_ = 0;
  menu_ = false;
  page_ = 0;
  parameter_ = VrParameter::None;
  control_press_ = {};
  controls_.clear();
  uv_dragging_ = false;
  uv_stick_active_ = uv_gesture_open_ = false;
  uv_pointer_ = 0;
  command_.reset();
  command_device_ = 0;
  devices_.clear();
}
void SpatialInput::uv_gesture_begin() {
  controls_.push_back({VrControlEventType::UvCommand, parameter_,
                       int(UvAction::BeginGesture)});
  uv_gesture_open_ = true;
}
void SpatialInput::uv_gesture_end(bool force) {
  if (uv_gesture_open_ && (force || (!uv_dragging_ && !uv_stick_active_))) {
    controls_.push_back({VrControlEventType::UvCommand, parameter_,
                         int(UvAction::EndGesture)});
    uv_gesture_open_ = false;
  }
}
namespace {
int control_components(VrParameter parameter) {
  switch(parameter) {
  case VrParameter::BakeSource:
  case VrParameter::ProceduralGrid:
  case VrParameter::CutDirection:
    return 2;
  case VrParameter::ProceduralCoverage:
  case VrParameter::ShapeMirror:
  case VrParameter::BakeProjection:
  case VrParameter::SkinDistances:
  case VrParameter::RigRotation:
  case VrParameter::InkEmission:
  case VrParameter::MaterialEmission:
    return 3;
  case VrParameter::BakeColors:
  case VrParameter::BakeDistances:
  case VrParameter::BakeQuality:
  case VrParameter::InkColor:
  case VrParameter::BaseColor:
  case VrParameter::CutCapColor:
  case VrParameter::SculptPlanes:
    return 4;
  default:
    return 1;
  }
}

VrControlButton control_button_at(const SpatialSample &sample) {
  if (!sample.panel_hit || sample.panel_v < 588.f / 640 || sample.panel_v > 630.f / 640)
    return VrControlButton::None;
  if (sample.panel_u >= 60.f / 640 && sample.panel_u <= 280.f / 640)
    return VrControlButton::Cancel;
  if (sample.panel_u >= 360.f / 640 && sample.panel_u <= 580.f / 640)
    return VrControlButton::Apply;
  return VrControlButton::None;
}
} // namespace

void SpatialInput::activate_control_button(VrControlButton button) {
  if (button == VrControlButton::None ||
      (button == VrControlButton::Apply && control_accept && !control_accept()))
    return;
  controls_.push_back({button == VrControlButton::Cancel ? VrControlEventType::Cancel
                                                       : VrControlEventType::Confirm,
                       parameter_});
  complete_control();
  if (mounted_control_)
    for (auto &entry : devices_) entry.second.armed = false;
}

void SpatialInput::ray_controls(const SpatialSample &s, bool pressed) {
  if(parameter_==VrParameter::BakeSource&&pressed&&s.panel_hit&&
      s.panel_u>=.25f&&s.panel_u<=.75f&&s.panel_v>=470.f/640&&s.panel_v<=514.f/640){
    controls_.push_back({VrControlEventType::ConvertCanonicalNormals,parameter_});return;
  }
  if(parameter_==VrParameter::BakeSource&&pressed&&s.panel_hit&&
      s.panel_u>=.25f&&s.panel_u<=.75f&&s.panel_v>=410.f/640&&s.panel_v<=454.f/640){
    controls_.push_back({VrControlEventType::RecallBakeRecipe,parameter_});return;
  }
  if (pressed) {
    const auto button = control_button_at(s);
    if (button != VrControlButton::None) {
      if (mounted_control_) control_press_ = {s.id, button};
      else activate_control_button(button);
      return;
    }
  }
  if (parameter_ == VrParameter::UvEdit) {
    if (!s.trigger) {
      if (uv_pointer_ == s.id) {
        uv_dragging_ = false;
        uv_pointer_ = 0;
        uv_gesture_end();
      }
      return;
    }
    float x = s.panel_u * 640, y = s.panel_v * 640;
    if(pressed&&x>=8&&x<=102&&y>=353&&y<=395){
      uv_gesture_end(true);controls_.push_back({VrControlEventType::UvCommand,parameter_,int(UvAction::RestorePaintSource),0});return;
    }
    if(pressed&&x>=8&&x<=102&&y>=301&&y<=343){
      uv_gesture_end(true);controls_.push_back({VrControlEventType::UvCommand,parameter_,int(UvAction::RetainPaint),0});return;
    }
    if(pressed&&x>=8&&x<=102&&y>=249&&y<=291){
      uv_gesture_end(true);
      controls_.push_back({VrControlEventType::UvCommand,parameter_,int(UvAction::RetainNormals),0});return;
    }
    if (pressed && x >= 8 && x <= 102 &&
        ((y >= 145 && y <= 187) || (y >= 197 && y <= 239))) {
      uv_gesture_end(true);
      controls_.push_back({VrControlEventType::UvCommand, parameter_,
          int(y < 190 ? UvAction::Conformal : UvAction::Stitch), 0});
      return;
    }
    if (pressed && ((y >= 68 && y <= 102) || (y >= 538 && y <= 580)) &&
        x >= 40 && x < 600) {
      int column = int((x - 40) / 94);
      if (column < 6 && (x - 40 - column * 94) < 88) {
        UvAction action;
        float value = 0;
        if (y < 110) {
          if (column < 3) {
            uv_mode_ = column;
            action = UvAction::Tool;
            value = float(column);
          } else {
            action = column == 3   ? UvAction::Rotate
                     : column == 4 ? UvAction::Undo
                                   : UvAction::Redo;
            value = column == 3 ? 1.570796327f : 0;
          }
        } else {
          static const UvAction actions[] = {
              UvAction::VertexMode, UvAction::Pin,  UvAction::Relax,
              UvAction::Pack,       UvAction::Seam, UvAction::Next};
          action = actions[column];
        }
        uv_gesture_end(true);
        controls_.push_back(
            {VrControlEventType::UvCommand, parameter_, int(action), value});
      }
      return;
    }
    if (x >= 110 && x <= 530 && y >= 110 && y <= 530) {
      if (uv_pointer_ && uv_pointer_ != s.id)
        return;
      float u = (x - 110) / 420, v = (y - 110) / 420;
      if (pressed) {
        controls_.push_back({VrControlEventType::UvPick, parameter_, 0, u, v});
        uv_dragging_ = true;
        uv_pointer_ = s.id;
      } else if (uv_dragging_) {
        uv_gesture_begin();
        if (!uv_mode_)
          controls_.push_back({VrControlEventType::UvMove, parameter_, 0,
                               u - uv_x_, v - uv_y_});
        else {
          float delta = (u - uv_x_) - (v - uv_y_) * .1f;
          auto action = uv_mode_ == 1 ? UvAction::Scale : UvAction::Rotate;
          float value =
              uv_mode_ == 1 ? std::exp(delta * 2) : delta * 3.14159265f;
          controls_.push_back(
              {VrControlEventType::UvCommand, parameter_, int(action), value});
        }
      }
      uv_x_ = u;
      uv_y_ = v;
    } else if (uv_pointer_ == s.id) {
      uv_dragging_ = false;
      uv_pointer_ = 0;
      uv_gesture_end();
    }
    return;
  }
  const int components=control_components(parameter_);
  const bool multi=components>1;
  if (s.trigger && s.panel_hit) {
    int row = 0;
    float y = .46875f;
    if (multi) {
      int base = components == 4 ? 210 : 240, step = components == 4 ? 70 : 80;
      row = int(std::round((s.panel_v * 640 - base) / step));
      row = std::clamp(row, 0, components - 1);
      y = (base + row * step) / 640.f;
    }
    if (std::abs(s.panel_v - y) < .06f && s.panel_u > .12f &&
        s.panel_u < .86f) {
      component_ = row;
      controls_.push_back(
          {VrControlEventType::Absolute, parameter_, component_,
           std::clamp((s.panel_u * 640 - 100) / 420.f, 0.f, 1.f)});
    }
  }
}
void SpatialInput::update(const SpatialSample &s) {
  if (controls_.size() > 64) {
    cancel();
    return;
  }
  bool valid =
      s.id && s.tracked && s.focused && finite(s.tip) && finite(s.normal) &&
      std::isfinite(s.time) && s.time >= 0 && std::isfinite(s.pressure) &&
      s.pressure >= 0 && s.pressure <= 1 && std::isfinite(s.stick_x) &&
      std::isfinite(s.stick_y) && std::abs(s.stick_x) <= 1 &&
      std::abs(s.stick_y) <= 1 &&
      (!s.panel_hit || (std::isfinite(s.panel_u) && std::isfinite(s.panel_v)));
  if (!valid) {
    if (control_press_.pointer == s.id) control_press_ = {};
    if (uv_pointer_ == s.id) {
      uv_dragging_ = false;
      uv_pointer_ = 0;
      uv_gesture_end();
    }
    if (s.id == device_)
      cancel();
    else
      devices_.erase(s.id);
    return;
  }
  if (!devices_.contains(s.id) && devices_.size() >= 16)
    throw std::length_error("Too many spatial input sources");
  auto old = devices_.find(s.id);
  if (old != devices_.end()) {
    if (s.sequence <= old->second.sequence || s.time < old->second.time)
      return;
    if (old->second.time >= 0 && s.time - old->second.time > .25) {
      if (control_press_.pointer == s.id) control_press_ = {};
      if (device_ == s.id)
        cancel();
      else
        devices_.erase(old);
    }
  }
  auto &d = devices_[s.id];
  double elapsed = d.time >= 0 ? std::clamp(s.time - d.time, 0.0, .1) : 0;
  d.sequence = s.sequence;
  d.time = s.time;
  if (!d.armed) {
    d.pressed = s.trigger;
    d.joystick = s.joystick_press;
    if (!s.trigger && !s.joystick_press) {
      d.armed = true;
      // Released input may immediately update a retained radial highlight.
      // It still cannot activate a command or a guarded parameter gesture.
      if(menu_&&page_!=vrm_meta_keyboard_page&&parameter_==VrParameter::None&&device_==s.id&&
         s.stick_x*s.stick_x+s.stick_y*s.stick_y>.25f){
        constexpr float pi=3.14159265358979323846f;
        float angle=std::atan2(s.stick_y,s.stick_x);
        selected_=int(std::floor((angle+pi/12+2*pi)/(pi/6)))%12;
      }
      // A command can open a guarded parameter panel. The same observed
      // all-released sample rearms its owner and its panel; otherwise the
      // next real pressure press is silently consumed a second time.
      if(menu_&&parameter_!=VrParameter::None&&device_==s.id&&
         std::abs(s.stick_x)<.25f&&std::abs(s.stick_y)<.25f)control_armed_=true;
    }
    return;
  }
  bool menu_press = s.joystick_press && !d.joystick;
  d.joystick = s.joystick_press;
  if (control_press_.pointer) {
    if (control_press_.pointer == s.id) {
      if (!control_press_.joystick && control_button_at(s) != control_press_.button)
        control_press_.button = VrControlButton::None;
      if (control_press_.joystick ? !s.joystick_press : !s.trigger) {
        const auto button = control_press_.button;
        control_press_ = {};
        activate_control_button(button);
      }
    }
    d.pressed = s.trigger;
    return;
  }
  // Idle hands cannot acquire an edit lease. A hand held while another edits
  // must release before it can take ownership of a later stroke.
  if (device_ && device_ != s.id) {

    if (menu_ && parameter_ != VrParameter::None && control_armed_ &&
        (s.panel_hit || uv_dragging_)) {
      ray_controls(s, s.trigger && !d.pressed);
      d.pressed = s.trigger;
      return;
    }
    if (s.trigger || s.joystick_press)
      d.armed = false;
    d.pressed = s.trigger;
    return;
  }
  if (menu_ && page_ == vrm_meta_keyboard_page) {
    using namespace detail;
    static_assert(spatial_text_key_count == int(SpatialCommand::VrmMetaKeyLast) - int(SpatialCommand::VrmMetaKeyFirst) + 1);
    const auto hit = s.panel_hit ? spatial_text_hit(s.panel_u, s.panel_v) : std::nullopt;
    const auto axis = std::max(std::abs(s.stick_x), std::abs(s.stick_y));
    if (axis < .3f) y_latch_ = 0;
    if (hit) selected_ = *hit;
    else if (!menu_press && axis > .65f && !y_latch_) {
      y_latch_ = 1;
      auto x = selected_ % spatial_text_columns, y = selected_ / spatial_text_columns;
      if (std::abs(s.stick_x) >= std::abs(s.stick_y)) x += s.stick_x > 0 ? 1 : -1;
      else y += s.stick_y < 0 ? 1 : -1;
      selected_ = std::clamp(y, 0, spatial_text_rows - 1) * spatial_text_columns +
                  std::clamp(x, 0, spatial_text_columns - 1);
    }
    if (menu_press || (hit && s.trigger && !d.pressed)) {
      const auto action = SpatialCommand(int(SpatialCommand::VrmMetaKeyFirst) + selected_);
      if (!allowed || allowed(action)) {
        command_ = action;
        command_device_ = s.id;
        d.armed = false;
      }
    }
    d.pressed = s.trigger;
    return;
  }
  if (menu_ && parameter_ != VrParameter::None) {
    if (menu_press) {
      if (mounted_control_) {
        if (control_armed_ && !s.trigger) control_press_ = {s.id, VrControlButton::Apply, true};
      } else activate_control_button(VrControlButton::Apply);
      d.pressed = s.trigger;
      return;
    }
    if (!control_armed_) {
      if (std::abs(s.stick_x) < .25f && std::abs(s.stick_y) < .25f &&
          !s.trigger)
        control_armed_ = true;
      d.pressed = s.trigger;
      return;
    }
    if (parameter_ == VrParameter::UvEdit) {
      auto axis = [](float v) {
        return std::abs(v) > .25f
                   ? std::copysign((std::abs(v) - .25f) / .75f, v)
                   : 0.f;
      };
      float dx = float(elapsed) * axis(s.stick_x) * .25f,
            dy = -float(elapsed) * axis(s.stick_y) * .25f;
      uv_stick_active_ = axis(s.stick_x) != 0 || axis(s.stick_y) != 0;
      if (dx || dy) {
        uv_gesture_begin();
        if (!uv_mode_)
          controls_.push_back(
              {VrControlEventType::UvMove, parameter_, 0, dx, dy});
        else {
          float delta =
              float(elapsed) * (axis(s.stick_x) + axis(s.stick_y) * .1f);
          auto action = uv_mode_ == 1 ? UvAction::Scale : UvAction::Rotate;
          float value = uv_mode_ == 1 ? std::exp(delta * .69314718f)
                                      : delta * .523598776f;
          controls_.push_back(
              {VrControlEventType::UvCommand, parameter_, int(action), value});
        }
      }
      ray_controls(s, s.trigger && !d.pressed);
      uv_gesture_end();
      d.pressed = s.trigger;
      return;
    }
    const int components=control_components(parameter_);
    const bool multi=components>1;
    if (multi) {
      if (std::abs(s.stick_y) < .3f)
        y_latch_ = 0;
      if (std::abs(s.stick_y) > .6f && !y_latch_) {
        y_latch_ = 1;
        component_ =
            (component_ + (s.stick_y < 0 ? 1 : components - 1)) % components;
        controls_.push_back(
            {VrControlEventType::Select, parameter_, component_});
      }
    }
    auto axis = [](float v) {
      return std::abs(v) > .25f ? std::copysign((std::abs(v) - .25f) / .75f, v)
                                : 0.f;
    };
    float delta = float(elapsed) *
                  (axis(s.stick_x) + (multi ? 0 : axis(s.stick_y) * .1f));
    if (delta)
      controls_.push_back(
          {VrControlEventType::Delta, parameter_, component_, delta});
    ray_controls(s, s.trigger && !d.pressed);
    d.pressed = s.trigger;
    return;
  }
  if (menu_press) {
    if (stroke_active())
      end_stroke();
    if (!menu_) {
      menu_ = true;
      page_ = polygon_editing ? 19 : cutting ? 17 : retopology ? 16 : 0;
      menu_anchor_ = s.tip;
      device_ = s.id;
      selected_ = polygon_editing ? 0 : cutting ? 1 : retopology ? 1 : int(tool_);
    } else if(page_==0&&selected_==7){
      page_=28;selected_=0;d.armed=false;
    } else if((page_==28&&selected_==9)||(page_==30&&selected_==11)){
      menu_=false;device_=0;page_=0;d.armed=false;
    } else if (page_ == 0 && (selected_ == 8 || selected_ == 9)) {
      page_ = selected_ == 8 ? 1 : 2;
      selected_ = 0;
    } else if (page_ == 7 && selected_ == 9) {
      page_ = 18; selected_ = 0;
    } else if (page_ == 7 && selected_ == 11) {
      page_ = 15; selected_ = 0;
    } else if (page_ == 7 && selected_ == 10) {
      page_ = 8;
      selected_ = 0;
    } else if (page_ == 8 && (selected_ == 10 || selected_ == 11)) {
      page_ = selected_ == 10 ? 1 : 2;
      selected_ = 0;
    } else if(page_==2&&selected_==9){page_=26;selected_=0;d.armed=false;
    } else if (page_ == 26 && selected_ == 2) {
      page_ = vrm_additional_view_page;
      selected_ = 0;
    } else if (page_ == vrm_additional_view_page && selected_ == 8) {
      page_ = 26;
      selected_ = 2;
    } else if (page_ == 2 && selected_ == 3) {
      page_ = 3;
      selected_ = 0;
    } else if(page_==13 && selected_==11) {
      page_=14;selected_=0;
    } else if (page_ == 11 && selected_ == 0 && allowed && allowed(SpatialCommand::AttachBoneBegin)) {
      command_ = SpatialCommand::AttachBoneBegin;
      command_device_ = s.id;
      d.armed = false;
    } else if(page_==11&&selected_==7){command_=SpatialCommand::RigFitBegin;command_device_=s.id;page_=27;selected_=0;
    } else if (page_ == 11 && selected_ == 10) {
      page_ = 13; selected_ = 0;
    } else if (page_ == 9 && selected_ == 5) {
      page_ = 11;
      selected_ = 0;
    } else if (page_ == 1 && selected_ == 10) {
      page_ = 9;
      selected_ = 0;
    } else if (page_ == 1 && selected_ == 11) {
      page_ = 7;
      selected_ = 0;
    } else if (page_ == 1 && selected_ == 9) {
      page_ = 10;
      selected_ = 0;
    } else if(page_==10&&selected_==2){page_=19;selected_=0;
    } else if(page_==19&&selected_==9){page_=22;selected_=0;
    } else if(page_==10&&selected_==9){page_=20;selected_=0;
    } else if (page_ == 10 && selected_ == 10) {
      page_=21;selected_=0;command_=SpatialCommand::ImportBrowse;command_device_=s.id;
    } else if(page_==21&&selected_==5){
      page_=23;selected_=0;
    } else if (page_ == 10 && selected_ == 11) {
      page_ = 16; selected_ = 0;
    } else if(page_==10&&selected_==4){
      page_=17;selected_=0;
    } else if (page_ == 10 && (selected_ == 6 || selected_ == 7)) {
      page_ = selected_ == 6 ? 12 : 24;
      selected_ = 0;
    } else if(page_==2&&selected_==1){page_=31;selected_=0;
    } else if (page_ == 3 && selected_ == 11) {
      page_ = 6;
      selected_ = 0;
    } else if(page_==6&&selected_==10){page_=32;selected_=0;
    } else if(page_==32&&selected_==0){page_=6;selected_=0;
    } else if(page_==25&&selected_==9){page_=4;selected_=0;
    } else if(page_==6 && selected_==3){page_=30;selected_=0;
    } else if (page_ == 6 && selected_ == 9) {
      page_ = 25;
      selected_ = 0;
    } else if (auto parameter = spatial_parameter(page_, selected_)) {
      if (parameter_allowed && !parameter_allowed(*parameter)) {
        d.pressed = s.trigger;
        return;
      }
      parent_page_ = page_;
      parent_sector_ = selected_;
      parameter_ = *parameter;
      parameter_owner_ = device_;
      mounted_control_ = false;
      uv_mode_ = 0;
      uv_dragging_ = false;
      uv_stick_active_ = uv_gesture_open_ = false;
      uv_pointer_ = 0;
      control_armed_ = false;
      component_ = y_latch_ = 0;
      page_ = 5;
      controls_.push_back({VrControlEventType::Begin, parameter_});
    } else if (page_ != 0 && page_ != 27 && page_ != avatar_attachment_page && !vrm_authoring_page(page_) && selected_ == 8) {
      const bool export_back=page_==28||page_==30;
      page_ = page_==32 ? 6 : page_==31 ? 2 : page_==30 ? 6 : page_==29 ? 26 : page_==26 ? 2 : page_==25 ? 3 : page_==24 ? 10 : page_==22 ? 19 : page_==19 ? 10 : page_==23 ? 21 : (page_ == 16 || page_ == 17 || page_==20 || page_==21) ? 10 : (page_ == 18 || page_ == 15) ? 7 : page_ == 14 ? 13 : page_ == 13 ? 11
              : page_ == 12 ? 10
              : page_ == 11 ? 9
              : (page_ == 9 || page_ == 10) ? 1
              : page_ == 8 ? 7
              : page_ == 7 ? 1
              : page_ == 4 ? 6
              : page_ == 6 ? 3
              : page_ == 3 ? 2
                           : 0;
      selected_ = int(tool_);
      if(export_back)d.armed=false;
    } else {
      if (page_ == 0 && selected_ < 4) {
        if ((painting || sculpt_mask_edit) && allowed && !allowed(SpatialCommand::EditSource)) {
          d.pressed = s.trigger;
          return;
        }
        tool_ = Tool(selected_);
        if (painting || sculpt_mask_edit)
          command_ = SpatialCommand::EditSource;
      } else {
        auto action = spatial_action(page_, selected_);
        if (!action || (allowed && !allowed(*action))) {
          d.pressed = s.trigger;
          return;
        }
        command_ = action;
      }
      command_device_ = s.id;
      if(command_&&*command_==SpatialCommand::PolygonBegin){parent_page_=page_;parent_sector_=selected_;parameter_owner_=s.id;}
      const bool resume_retopology = page_ == 16 && command_ &&
          (*command_ == SpatialCommand::RetopoBegin || *command_ == SpatialCommand::RetopoMode ||
           *command_ == SpatialCommand::RetopoApply || *command_ == SpatialCommand::RetopoCancel);
      const bool resume_mask = page_ == 15 && command_ && *command_ == SpatialCommand::SculptMaskResume;
      const bool resume_polygon=(page_==19||page_==22)&&command_&&
        (*command_==SpatialCommand::PolygonBegin||*command_==SpatialCommand::PolygonMoveMode||*command_==SpatialCommand::PolygonApply||*command_==SpatialCommand::PolygonCancel);
      if((page_!=19 && page_!=22 && page_!=12 && page_!=14 && page_!=15 && page_!=16 && page_!=18 && page_!=20 && page_!=21 && page_!=23 && page_!=25 && page_!=27 && page_!=29 && page_!=30 && page_!=avatar_attachment_page && !vrm_authoring_page(page_)) || resume_retopology || resume_mask || resume_polygon){menu_ = false;device_ = 0;}
      d.armed = false;
    }
    d.pressed = s.trigger;
    return;
  }
  if (menu_) {
    if (s.stick_x * s.stick_x + s.stick_y * s.stick_y > .25f) {
      constexpr float pi = 3.14159265358979323846f;
      float angle = std::atan2(s.stick_y, s.stick_x);
      int index = int(std::floor((angle + pi / 12 + 2 * pi) / (pi / 6))) % 12;
      selected_ = index;
    }
    d.pressed = s.trigger;
    return;
  }
  if (!edit_allowed) {
    d.pressed = s.trigger;
    return;
  }
  if (s.trigger) {
    if (!d.pressed) {
      device_ = s.id;
      if (backend.begin)
        backend.begin();
      else
        volume_->begin_stroke();
      previous_ = s.tip;
    }
    if (device_ == s.id && stroke_active()) {
      Brush brush;
      brush.from = previous_;
      brush.to = s.tip;
      brush.normal = s.normal;
      brush.radius = radius;
      brush.strength = strength;
      brush.pressure = s.pressure;
      brush.blend = std::min(.025f, radius * .25f);
      brush.tool = tool_;
      try {
        if (backend.stamp)
          backend.stamp(brush);
        else
          volume_->stamp(brush);
      } catch (...) {
        cancel();
        throw;
      }
      previous_ = s.tip;
    }
  } else if (d.pressed && device_ == s.id && stroke_active()) {
    end_stroke();
    device_ = 0;
  }
  d.pressed = s.trigger;
}
} // namespace dome
