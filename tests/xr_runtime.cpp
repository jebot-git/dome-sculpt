#include "../include/dome/bake-distance.hpp"
#include "../src/spatial-text-grid.hpp"
// SPDX-License-Identifier: GPL-3.0-or-later
// A deterministic OpenXR test runtime. It creates real GL swapchain images;
// poses and actions are synthetic fixtures, never evidence of hardware
// tracking.
#define XR_NO_PROTOTYPES
#define XR_USE_PLATFORM_EGL
#define XR_USE_GRAPHICS_API_OPENGL
#define GL_GLEXT_PROTOTYPES
#include <EGL/egl.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <map>
#include <memory>
#include <string_view>
#include <nlohmann/json.hpp>
#include <optional>
#include <openxr/openxr.h>
#include <openxr/openxr_loader_negotiation.h>
#include <openxr/openxr_platform.h>
#include <thread>
#include <vector>
namespace {
using Json = nlohmann::json;
struct Action {
  std::string name;
  XrActionType type;
};
struct Space {
  Action *action = nullptr;
  XrPath hand = 0;
  XrReferenceSpaceType reference = XR_REFERENCE_SPACE_TYPE_LOCAL;
};
struct Swap {
  GLuint texture[2]{};
  GLuint read_fbo = 0;
  int64_t format = GL_RGBA8;
  uint32_t width, height, index = 0;
  bool acquired = false, waited = false;
  int eye;
};
std::vector<std::unique_ptr<Action>> actions;
std::vector<std::unique_ptr<Space>> spaces;
std::vector<std::unique_ptr<Swap>> chains;
std::map<std::string, XrPath> paths;
std::map<XrPath, std::string> names;
Json report = Json::object();
int instance_tag, session_tag, action_set_tag;
unsigned frame = 0, physical_frame = 0, event = 0, restart_phase = 0;
unsigned menu_completion_event = 0;
std::string canonical_conversion_mode(){auto p=getenv("DOME_XR_FIXTURE_CANONICAL");return p?p:"";}
std::string cage_mode(){auto p=getenv("DOME_XR_FIXTURE_CAGE");return p?p:canonical_conversion_mode();}
bool canonical_conversion_click(){return frame==8||frame==14||frame==20||frame==26||frame==32;}
int canonical_conversion_sector(){if(frame>=12&&frame<=14)return 8;if(frame>=18&&frame<=20)return 9;if(frame>=24&&frame<=26)return 6;if(frame>=30&&frame<=32)return 0;return -1;}
bool bake_recipe_fixture(){return getenv("DOME_XR_FIXTURE_RECIPE")!=nullptr;}
bool bake_group_fixture(){return getenv("DOME_XR_FIXTURE_BAKE_GROUP")!=nullptr;}
bool bake_mask_fixture(){return getenv("DOME_XR_FIXTURE_BAKE_MASK")&&cage_mode()=="accept";}
bool bake_sampling_fixture(){return (getenv("DOME_XR_FIXTURE_BAKE_SAMPLING")||bake_mask_fixture())&&cage_mode()=="accept";}
bool bake_cage_trigger(){return frame==38||frame==56||(frame==62&&cage_mode()=="cancel")||
                               (frame==53&&bake_group_fixture())||
                               (frame==74&&bake_sampling_fixture());}

std::string expression_mode(){auto p=getenv("DOME_XR_FIXTURE_EXPRESSIONS");return p?p:"";}
bool expression_click(){return frame==8||frame==16||frame==24||frame==32||frame==52||frame==60||frame==72||frame==80||(frame==100&&expression_mode()!="focus");}
int expression_sector(){if(frame>=14&&frame<=16)return 9;if(frame>=22&&frame<=24)return 9;if(frame>=30&&frame<=32)return 3;if((frame>=50&&frame<=52)||(frame>=58&&frame<=60))return 3;if(frame>=70&&frame<=72)return 9;if(frame>=78&&frame<=80)return 7;if(frame>=98&&frame<=100&&expression_mode()!="focus")return expression_mode()=="cancel"?6:5;return -1;}
bool cage_click(){return frame==8||frame==14||frame==20||frame==26||frame==32||frame==44||frame==50||
    (cage_mode()=="accept"&&(frame==62||frame==68))||(bake_sampling_fixture()&&(frame==80||frame==86));}
int cage_sector(){
  if(frame>=12&&frame<=14)return 8;
  if(frame>=18&&frame<=20)return 9;
  if(frame>=24&&frame<=26)return 6;
  if(frame>=30&&frame<=32)return 1;
  if(frame>=48&&frame<=50)return 0;
  if(frame>=66&&frame<=68&&cage_mode()=="accept")return bake_sampling_fixture()?2:3;
  if(frame>=84&&frame<=86&&bake_sampling_fixture())return 3;
  return -1;
}
std::string mirror_mode(){auto p=getenv("DOME_XR_FIXTURE_MIRROR");return p?p:"";}
int mirror_method(){auto p=getenv("DOME_XR_FIXTURE_MIRROR_METHOD");return p?std::clamp(std::atoi(p),0,3):0;}
bool mirror_click(){return frame==8||frame==14||frame==20||frame==26||frame==32;}
int mirror_sector(){if(frame>=12&&frame<=14)return 8;if(frame>=18&&frame<=20)return 9;if(frame>=24&&frame<=26)return 7;if(frame>=30&&frame<=32)return 3;return -1;}
std::string corner_uv_mode(){auto mode=getenv("DOME_XR_FIXTURE_CORNER_UV");return mode?mode:"";}
std::string rig_fit_mode(){auto p=getenv("DOME_XR_FIXTURE_RIG_FIT");return p?p:"";}
bool rig_fit_click(){return frame==8||frame==14||frame==20||frame==26||frame==32||frame==38||frame==58;}
int rig_fit_sector(){if(frame>=12&&frame<=14)return 8;if(frame>=18&&frame<=20)return 10;if(frame>=24&&frame<=26)return 5;if(frame>=30&&frame<=32)return 7;if(frame>=36&&frame<=38)return 2;if(frame>=56&&frame<=58)return 10;return -1;}
std::string_view attachment_mode() {
  const auto *value = getenv("DOME_XR_FIXTURE_ATTACHMENT");
  return value ? value : "";
}
bool attachment_click() {
  return frame == 8 || frame == 14 || frame == 20 || frame == 26 || frame == 32 ||
         frame == 38 || frame == 44 || frame == 50;
}
int attachment_sector() {
  if (frame >= 12 && frame <= 14) return 8;
  if (frame >= 18 && frame <= 20) return 10;
  if (frame >= 24 && frame <= 26) return 5;
  if (frame >= 30 && frame <= 32) return 0;
  if (frame >= 36 && frame <= 38) return 1;
  if (frame >= 42 && frame <= 44) return 3;
  if (frame >= 48 && frame <= 50) return attachment_mode() == "cancel" ? 8 : 10;
  return -1;
}
std::string projection_mode(){auto p=getenv("DOME_XR_FIXTURE_PROJECTION");return p?p:"";}
bool projection_click(){return frame==8||frame==14||frame==20||frame==26||frame==32||frame==38||frame==50||frame==62||frame==68;}
int projection_sector(){if(frame>=12&&frame<=14)return 9;if(frame>=18&&frame<=20)return 3;if(frame>=24&&frame<=26)return 11;if(frame>=30&&frame<=32)return 9;if(frame>=36&&frame<=38)return 0;if(frame>=48&&frame<=50)return 3;if(frame>=60&&frame<=62)return 8;if(frame>=66&&frame<=68)return 2;return -1;}
std::string affine_contact_mode(){auto p=getenv("DOME_XR_FIXTURE_AFFINE_CONTACT");return p?p:"";}
std::string import_atlas_mode(){auto value=getenv("DOME_XR_FIXTURE_IMPORT_ATLAS");return value?value:"";}
bool import_atlas_click(){if(frame==50&&getenv("DOME_XR_FIXTURE_IMPORT_EXTRA_RAW"))return false;return frame==8||frame==14||frame==20||frame==26||frame==42||frame==50||frame==58||frame==66||frame==74||frame==82||(import_atlas_mode()=="accept"&&frame==90);}
int import_atlas_sector(){
 if(frame>=12&&frame<=14)return 8;if(frame>=18&&frame<=20)return 9;if(frame>=24&&frame<=26)return 10;
 if(frame>=40&&frame<=42)return 5;if(frame>=48&&frame<=50)return 9;
 if((frame>=56&&frame<=58)||(frame>=64&&frame<=66)||(frame>=72&&frame<=74))return 4;
 if(frame>=80&&frame<=82)return 8;if(import_atlas_mode()=="accept"&&frame>=88&&frame<=90)return 6;return -1;
}
bool pbr_preview_fixture(){return getenv("DOME_XR_FIXTURE_PBR_VIEW")!=nullptr;}
bool visibility_fixture(){return getenv("DOME_XR_FIXTURE_VRM_VISIBILITY")!=nullptr;}
bool head_camera_fixture() { return getenv("DOME_XR_FIXTURE_VRM_HEAD_CAMERA") != nullptr; }
bool gaze_fixture() { return getenv("DOME_XR_FIXTURE_VRM_GAZE") != nullptr; }
bool creator_gaze_fixture() {
  const auto *mode = getenv("DOME_XR_FIXTURE_VRM_GAZE");
  return mode && std::string_view(mode) == "creator";
}
std::string_view spring_settings_mode() {
  const auto *value = getenv("DOME_XR_FIXTURE_SPRING_SETTINGS");
  return value ? value : "";
}
std::string_view spring_structure_mode() {
  const auto *value = getenv("DOME_XR_FIXTURE_SPRING_STRUCTURE");
  return value ? value : "";
}
std::string_view constraint_mode() {
  const auto *value = getenv("DOME_XR_FIXTURE_CONSTRAINT");
  return value ? value : "";
}
std::string_view vrm_view_settings_mode() {
  const auto *value = getenv("DOME_XR_FIXTURE_VRM_VIEW_SETTINGS");
  return value ? value : "";
}
std::string_view vrm_meta_mode() {
  const auto *value = getenv("DOME_XR_FIXTURE_VRM_METADATA");
  return value ? value : "";
}
int vrm_meta_key() {
  constexpr std::array keys{46, 31, 13, 41, 47, 5, 6, 9, 7, 49, 49};
  if (frame < 42 || frame > 82 || (frame - 42) % 4) return -1;
  return keys.at((frame - 42) / 4);
}
int vrm_meta_sector() {
  constexpr std::array sectors{9, 9, 2, 3, 2};
  if (frame >= 12 && frame <= 38 && (frame - 12) % 6 <= 2)
    return sectors.at((frame - 12) / 6);
  if (frame >= 84 && frame <= 86) return vrm_meta_mode() == "accept" ? 11 : 8;
  return -1;
}
bool vrm_authoring_fixture() {
  return !spring_settings_mode().empty() || !spring_structure_mode().empty() || !constraint_mode().empty() ||
      !vrm_view_settings_mode().empty() || !vrm_meta_mode().empty() || visibility_fixture() || head_camera_fixture() || gaze_fixture();
}
constexpr std::array<int, 24> vrm_view_sectors{
    9, 9, 2, 2, 0, 7, 1, 4, 8, 6, 6, 1, 5, 1, 6, 4, 8, 3, 5, 1, 4, 8, 10, 11};
constexpr std::array<int, 19> legacy_view_sectors{
    9, 9, 2, 2, 0, 7, 8, 7, 6, 5, 8, 1, 5, 8, 3, 5, 8, 10, 11};
constexpr std::array<int, 23> legacy_curve_sectors{
    9, 9, 2, 2, 3, 2, 7, 3, 5, 3, 5, 3, 6, 5, 3, 5, 1, 7, 9, 10, 8, 8, 11};
bool legacy_view_fixture() { return vrm_view_settings_mode().starts_with("legacy-"); }
bool legacy_curve_fixture() { return vrm_view_settings_mode().starts_with("legacy-curve-"); }
int vrm_view_last_click() { return legacy_curve_fixture() ? 146 : legacy_view_fixture() ? 122 : 152; }
bool vrm_view_settings_click() {
  const auto last = vrm_view_last_click();
  return frame == 8 || (frame >= 14 && frame <= last && (frame - 14) % 6 == 0);
}
int vrm_view_settings_sector() {
  const auto last = vrm_view_last_click();
  if (frame < 12 || frame > last || (frame - 12) % 6 > 2) return -1;
  if (vrm_view_settings_mode().ends_with("cancel") && frame >= last - 2) return 8;
  const auto index = (frame - 12) / 6;
  return legacy_curve_fixture() ? legacy_curve_sectors.at(index) :
      legacy_view_fixture() ? legacy_view_sectors.at(index) : vrm_view_sectors.at(index);
}
constexpr std::array<int, 11> spring_settings_sectors{9, 9, 6, 3, 3, 5, 6, 5, 1, 7, 11};
constexpr std::array<int, 11> legacy_spring_settings_sectors{9, 9, 6, 3, 5, 1, 1, 2, 2, 5, 11};
bool spring_settings_click() {
  const int last = spring_settings_mode().ends_with("cancel") ? 50 : 74;
  return frame == 8 || (frame >= 14 && frame <= last && (frame - 14) % 6 == 0);
}
int spring_settings_sector() {
  if (frame < 12 || frame > 74 || (frame - 12) % 6 > 2) return -1;
  if (spring_settings_mode().ends_with("cancel") && frame >= 48) return frame <= 50 ? 8 : -1;
  const auto &sectors = spring_settings_mode().starts_with("legacy-")
      ? legacy_spring_settings_sectors : spring_settings_sectors;
  return sectors.at((frame - 12) / 6);
}
// Navigate a real source fixture. The head picker starts at its first
// eligible node, so skip ten and advance twice to select the spring root.
constexpr std::array<int, 23> spring_structure_sectors{
    9, 9, 7, 5, 3, 1, 1, 11, 11, 10, 1, 11, 3, 5, 11, 4, 5, 11, 2, 7, 4, 8, 11};
constexpr std::array<int, 17> legacy_structure_sectors{
    9, 9, 7, 4, 6, 4, 5, 4, 8, 1, 9, 2, 7, 1, 4, 8, 11};
constexpr std::array<int, 12> spring_endpoint_sectors{9, 9, 7, 6, 6, 5, 1, 6, 5, 11, 8, 11};
constexpr std::array<int, 14> legacy_endpoint_sectors{9, 9, 7, 6, 6, 11, 5, 5, 0, 6, 4, 11, 8, 11};
bool legacy_structure_fixture() { return spring_structure_mode().starts_with("legacy-"); }
bool spring_endpoint_fixture() { return spring_structure_mode().starts_with("endpoint-"); }
bool legacy_endpoint_fixture() { return spring_structure_mode().starts_with("legacy-endpoint-"); }
int spring_structure_last_click() {
  if (spring_endpoint_fixture()) return 80;
  if (legacy_endpoint_fixture()) return 92;
  return legacy_structure_fixture() ? 110 : 146;
}
bool spring_structure_click() {
  return frame == 8 || (frame >= 14 && frame <= spring_structure_last_click() && (frame - 14) % 6 == 0);
}
int spring_structure_sector() {
  const auto last = spring_structure_last_click();
  if (frame < 12 || frame > last || (frame - 12) % 6 > 2) return -1;
  if (spring_structure_mode().ends_with("cancel") && frame >= last - 2) return 8;
  const auto index = (frame - 12) / 6;
  if (legacy_endpoint_fixture()) return legacy_endpoint_sectors.at(index);
  return spring_endpoint_fixture() ? spring_endpoint_sectors.at(index) :
      legacy_structure_fixture() ? legacy_structure_sectors.at(index) : spring_structure_sectors.at(index);
}
constexpr std::array<int, 14> constraint_sectors{9, 9, 9, 2, 3, 3, 11, 11, 7, 4, 6, 4, 8, 11};
bool constraint_click() {
  return frame == 8 || (frame >= 14 && frame <= 92 && (frame - 14) % 6 == 0);
}
int constraint_sector() {
  if (frame < 12 || frame > 92 || (frame - 12) % 6 > 2) return -1;
  if (constraint_mode() == "cancel" && frame >= 90) return 8;
  return constraint_sectors.at((frame - 12) / 6);
}
bool visibility_click() {
  return (frame >= 8 && frame <= 26 && (frame-8)%6 == 0) ||
      (frame >= 32 && frame <= 50 && (frame-32)%6 == 0) ||
      (frame >= 56 && frame <= 74 && (frame-56)%6 == 0);
}
int visibility_sector() {
  if (frame >= 12 && frame <= 20 && (frame-12)%6 <= 2) return 9;
  if (frame >= 24 && frame <= 26) return 10;
  if (frame >= 36 && frame <= 44 && (frame-36)%6 <= 2) return 9;
  if (frame >= 48 && frame <= 50) return 11;
  if (frame >= 60 && frame <= 68 && (frame-60)%6 <= 2) return 9;
  if (frame >= 72 && frame <= 74) return 11;
  return -1;
}
bool head_camera_click() {
  const int step = frame < 56 ? frame - 8 : frame - 56;
  return step >= 0 && step <= 18 && step % 6 == 0;
}
int head_camera_sector() {
  const int step = frame < 56 ? frame - 8 : frame - 56;
  if ((step >= 4 && step <= 6) || (step >= 10 && step <= 12)) return 9;
  if (step >= 16 && step <= 18) return 4;
  return -1;
}
int gaze_step() {
  const int stop_menu = creator_gaze_fixture() ? 137 : 56;
  return int(frame) - (frame < stop_menu ? 8 : stop_menu);
}
bool gaze_click() {
  const int step = gaze_step();
  return step >= 0 && step <= 24 && step % 6 == 0;
}
int gaze_sector() {
  const int step = gaze_step();
  if ((step >= 4 && step <= 6) || (step >= 10 && step <= 12)) return 9;
  if (step >= 16 && step <= 18) return 2;
  if (step >= 22 && step <= 24) return 0;
  return -1;
}
bool selection_fixture(){return getenv("DOME_XR_FIXTURE_SELECTION")!=nullptr;}
bool workspace_fixture() { return getenv("DOME_XR_FIXTURE_WORKSPACE") != nullptr; }
std::string_view workspace_mode() {
  const auto *mode = getenv("DOME_XR_FIXTURE_WORKSPACE");
  return mode ? mode : "";
}
bool nodes_fixture() { return workspace_mode() == "nodes"; }
bool node_drag_fixture() { return workspace_mode() == "node-drags"; }
bool node_navigation_fixture() { return workspace_mode() == "node-navigation"; }
bool node_values_fixture() { return workspace_mode() == "node-values"; }
bool projection_tray_fixture() { return workspace_mode() == "projection-tray"; }
bool mounted_projection_fixture() { return workspace_mode() == "projection-mounted-paint"; }
bool sculpt_tools_fixture() { return workspace_mode() == "sculpt-tools"; }
bool brush_sliders_fixture() { return workspace_mode() == "brush-sliders"; }
bool paint_tools_fixture() { return workspace_mode() == "paint-tools"; }
bool paint_layer_handoff_fixture() { return workspace_mode() == "paint-layer-handoff"; }
bool polygon_tools_fixture() { return workspace_mode() == "polygon-tools"; }
bool retopo_tools_fixture() { return workspace_mode() == "retopo-tools"; }
bool uv_handoff_fixture() { return workspace_mode() == "uv-handoff"; }
bool uv_remount_fixture() { return workspace_mode() == "uv-remount"; }
bool uv_tools_fixture() { return workspace_mode() == "uv-tools" || uv_handoff_fixture() || uv_remount_fixture(); }
bool texture_set_tray_fixture() { return workspace_mode() == "texture-set-tray"; }
bool history_branches_fixture() { return workspace_mode() == "history-branches"; }
bool history_selection_fixture() { return workspace_mode() == "history-selection"; }
bool layer_nodes_fixture() { return workspace_mode() == "layer-nodes"; }
bool layer_opacity_fixture() { return workspace_mode() == "layer-opacity"; }
bool shape_nodes_fixture() { return workspace_mode() == "shape-nodes"; }
bool shape_weight_fixture() { return workspace_mode() == "shape-weight"; }
bool joint_pose_apply_fixture() { return workspace_mode() == "joint-pose-apply"; }
bool joint_nodes_fixture() { return workspace_mode() == "joint-nodes" || joint_pose_apply_fixture(); }
bool material_grid_fixture() { return workspace_mode() == "material-grid"; }
bool material_nodes_fixture() { return workspace_mode() == "material-nodes" || material_grid_fixture(); }
bool material_membership_fixture() { return workspace_mode() == "material-membership"; }
bool bake_tray_fixture() { return workspace_mode() == "bake-tray"; }
bool node_remesh_fixture() { return workspace_mode() == "node-remesh-tray"; }
bool remesh_tray_fixture() { return workspace_mode() == "remesh-tray" || node_remesh_fixture(); }
bool node_cut_fixture() { return workspace_mode() == "node-cut-tray"; }
bool cut_tray_fixture() { return workspace_mode() == "cut-tray" || node_cut_fixture(); }
bool cut_owner_recovery_fixture() { return cut_tray_fixture() && !node_cut_fixture(); }
bool layer_detail_fixture() { return workspace_mode() == "layer-detail-tray"; }
bool detail_tray_fixture() { return workspace_mode() == "detail-tray" || layer_detail_fixture(); }
bool recovery_tray_fixture() { return workspace_mode() == "recovery-tray"; }
bool project_tray_fixture() { return workspace_mode() == "project-tray"; }
bool project_save_as_fixture() { return workspace_mode() == "project-save-as"; }
bool skin_tray_fixture() { return workspace_mode() == "skin-tray"; }
bool skin_cleanup_fixture() { return workspace_mode() == "skin-cleanup"; }
bool rig_fit_tray_fixture() { return workspace_mode() == "rig-fit-tray"; }
bool files_tray_fixture() { return workspace_mode() == "files-tray"; }
bool files_import_handoff_fixture() { return workspace_mode() == "files-import-handoff"; }
bool avatar_tray_fixture() { return workspace_mode() == "avatar-tray"; }
bool expression_tray_fixture() { return workspace_mode() == "expression-tray"; }
bool creator_tray_fixture() { return workspace_mode() == "creator-tray"; }
bool add_sculpt_fixture() { return workspace_mode() == "add-sculpt"; }
bool node_actions_fixture() { return workspace_mode() == "node-actions"; }
bool node_ungroup_fixture() { return workspace_mode() == "node-ungroup"; }
bool node_names_fixture() { return workspace_mode() == "node-names"; }
bool node_selection_fixture() { return workspace_mode() == "node-selection"; }
bool selection_drawer_fixture() { return workspace_mode() == "selection-drawer"; }
bool selection_inspect_fixture() { return workspace_mode() == "selection-inspect"; }
bool readonly_nodes_fixture() { return workspace_mode() == "readonly-nodes"; }
bool node_batch_actions_fixture() { return workspace_mode() == "node-batch-actions"; }
// Let each background draft edit reach the mounted controls before the next
// controller press. The last gate waits for Polygons on the accepted patch
// card after the trays return to Nodes.
struct RetopoControlSample { unsigned step; float u, v; };
constexpr std::array<RetopoControlSample, 7> retopo_tray_gates{{
    {17, .18f, .375f}, {34, .18f, .498f}, {41, .18f, .525f}, {44, .82f, .525f},
    {47, .18f, .525f}, {50, .82f, .375f}, {58, .587f, .145f}}};
unsigned retopo_tray_ready = 0;
unsigned retopo_tray_wait = 0;
int avatar_tray_sector() {
  if (frame == 24 || frame == 25) return 0;    // Mesh visibility
  if (frame == 28 || frame == 29) return 7;    // First person
  if (frame == 32 || frame == 33) return 11;   // Apply
  return -1;
}
bool workspace_mount_at(unsigned step, bool right_hand) {
  if (!right_hand) return (node_navigation_fixture() && step == 38) || (uv_handoff_fixture() && step == 34) ||
      (uv_remount_fixture() && step == 39) ||
      (cut_owner_recovery_fixture() && step == 54) || (bake_tray_fixture() && step == 49) ||
      (skin_cleanup_fixture() && step == 44) || (rig_fit_tray_fixture() && step == 49) ||
      (detail_tray_fixture() && step == 57) || (creator_tray_fixture() && step == 45) ||
      (files_import_handoff_fixture() && step == 45) ||
      (files_tray_fixture() && step == 56) ||
      (material_membership_fixture() && step == 39) ||
      (material_grid_fixture() && step == 51) ||
      (projection_tray_fixture() && step == 23) ||
      (expression_tray_fixture() && step == 88) ||
      (avatar_tray_fixture() && step == 39) ||
      (sculpt_tools_fixture() && step == 52) ||
      (paint_layer_handoff_fixture() && step == 20) ||
      (shape_nodes_fixture() && step == 39) ||
      (mounted_projection_fixture() && step == 62) ||
      (node_values_fixture() && step == 53) ||
      (node_names_fixture() && step == 37) ||
      (selection_inspect_fixture() && step == 40) ||
      (history_selection_fixture() && step == 121) ||
      (project_tray_fixture() && step == 225) ||
      (recovery_tray_fixture() && step == 48) ||
      (joint_nodes_fixture() && !joint_pose_apply_fixture() && step == 48) ||
      (add_sculpt_fixture() && step == 39) || (node_ungroup_fixture() && step == 39) ||
      (node_actions_fixture() && step == 67);
  return step == 8 || (paint_tools_fixture() && step == 26) ||
      (sculpt_tools_fixture() && step == 66) ||
      (shape_nodes_fixture() && step == 45) ||
      (mounted_projection_fixture() && step == 65) ||
      (node_values_fixture() && step == 57) ||
      (node_names_fixture() && step == 42) ||
      (selection_inspect_fixture() && step == 46) ||
      (history_selection_fixture() && step == 126) ||
      (project_tray_fixture() && step == 231) ||
      (recovery_tray_fixture() && step == 52) ||
      (files_tray_fixture() && step == 62) ||
      (joint_nodes_fixture() && !joint_pose_apply_fixture() && step == 60) ||
      (node_navigation_fixture() && (step == 29 || step == 48)) ||
      (joint_nodes_fixture() && (step == 81 || (step == 112 && !joint_pose_apply_fixture()))) ||
      (readonly_nodes_fixture() && step == 60) ||
      (creator_tray_fixture() && step == 74) ||
      (add_sculpt_fixture() && step == 53) ||
      (projection_tray_fixture() && (step == 34 || step == 65)) ||
      (expression_tray_fixture() && step == 93) ||
      (paint_tools_fixture() && step == 47);
}
bool workspace_right_pointer() {
  return (node_navigation_fixture() && frame >= 38 && frame < 48) || (uv_handoff_fixture() && frame >= 34) ||
      (uv_remount_fixture() && frame >= 39) ||
      (cut_owner_recovery_fixture() && frame >= 54) || (bake_tray_fixture() && frame >= 49) ||
      (skin_cleanup_fixture() && frame >= 44) || (rig_fit_tray_fixture() && frame >= 49) ||
      (detail_tray_fixture() && frame >= 57) || (creator_tray_fixture() && frame >= 45 && frame < 74) ||
      (files_import_handoff_fixture() && frame >= 45) ||
      (files_tray_fixture() && frame >= 56 && frame < 62) ||
      (material_membership_fixture() && frame >= 39) ||
      (material_grid_fixture() && frame >= 51) ||
      (projection_tray_fixture() && frame >= 23 && frame < 34) ||
      (expression_tray_fixture() && frame >= 88 && frame < 93) ||
      (avatar_tray_fixture() && frame >= 39) ||
      (sculpt_tools_fixture() && frame >= 52 && frame < 66) ||
      (paint_layer_handoff_fixture() && frame >= 20) ||
      (shape_nodes_fixture() && frame >= 39 && frame < 45) ||
      (mounted_projection_fixture() && frame >= 62 && frame < 65) ||
      (node_values_fixture() && frame >= 53 && frame < 57) ||
      (node_names_fixture() && frame >= 37 && frame < 42) ||
      (selection_inspect_fixture() && frame >= 40 && frame < 46) ||
      (history_selection_fixture() && frame >= 121 && frame < 126) ||
      (project_tray_fixture() && frame >= 225 && frame < 231) ||
      (recovery_tray_fixture() && frame >= 48 && frame < 52) ||
      (joint_nodes_fixture() && !joint_pose_apply_fixture() && frame >= 48 && frame < 60) ||
      (add_sculpt_fixture() && frame >= 39 && frame < 53) ||
      (node_ungroup_fixture() && frame >= 39) || (node_actions_fixture() && frame >= 67);
}
std::optional<XrVector3f> workspace_surface_point() {
  if (paint_tools_fixture() && frame >= 74 && frame <= 77)
    return XrVector3f{.015f + .006f * float(frame - 74), 1.48f, -.847f};
  if (sculpt_tools_fixture() && frame >= 22 && frame <= 25)
    return XrVector3f{.12f, 1.48f, -.74f - .008f * float(frame - 22)};
  if (selection_drawer_fixture() && (frame == 26 || frame == 27))
    return XrVector3f{.373f, 1.62f, -.40f}; // Panel B, beyond the right edge of the tray.
  if (node_selection_fixture() && frame >= 18 && frame <= 20)
    return XrVector3f{.373f, 1.62f, -.40f}; // Hover, press and release on Panel B in the scene.
  if (rig_fit_tray_fixture() && frame >= 32 && frame <= 34) return XrVector3f{.01f, 2.48f, -.85f};
  if (joint_nodes_fixture() && frame >= 40 && frame <= 42) return XrVector3f{-.073f, 1.403f, -.846f};
  if (shape_nodes_fixture() && frame >= 31 && frame <= 33) return XrVector3f{-.073f, 1.403f, -.47f};
  if (texture_set_tray_fixture() && frame == 19) return XrVector3f{.03f, 1.45f, -.75f};
  if (material_membership_fixture() && frame == 29) return XrVector3f{.03f, 1.45f, -.75f};
  if (polygon_tools_fixture()) {
    if (frame == 22 || frame == 26) return XrVector3f{-.20f, 1.48f, -.10f};
    if (frame >= 27 && frame <= 29) return XrVector3f{-.12f, 1.48f, -.10f};
  }
  if (!retopo_tools_fixture()) return {};
  if (frame == 20) return XrVector3f{-.053f, 1.422f, -.83f};
  if (frame == 23) return XrVector3f{.054f, 1.425f, -.83f};
  if (frame == 26) return XrVector3f{0, 1.541f, -.83f};
  return {};
}
std::optional<std::array<float, 2>> workspace_target() {
  if (node_values_fixture()) {
    const auto number = [](size_t key) -> std::array<float, 2> {
      return {.14f + float(key % 4) * .24f, .399f + float(key / 4) * .113f};
    };
    switch (frame) {
    case 12: return {{.887f, .22f}};           // Nodes
    case 16: return {{.67f, .945f}};           // Set values
    case 20: return number(3);                // Clear
    case 23: return number(11);               // Sign
    case 26: return number(13);               // Decimal point
    case 29: return number(8);                // 1
    case 32: return number(10);               // 3
    case 35: return number(0);                // 7
    case 38: return number(4);                // 4
    case 43: case 44: case 45: case 46:         // Hold Apply for the preview
    case 59: case 60: return {{.74f, .928f}};   // Confirm the remounted values
    case 47: return {{.26f, .928f}};            // Release off Apply
    case 65: return {{.695f, .22f}};            // History
    case 68: return {{.18f, .525f}};            // Undo the numeric placement
    case 73: return {{.82f, .525f}};            // Redo
    case 78: return {{.308f, .22f}};            // Functions
    case 81: return {{.26f, .55f}};             // Save
    default: return {};
    }
  }
  const auto key = [](int index) -> std::array<float, 2> {
    using namespace dome::detail;
    return {spatial_text_left + (float(index % spatial_text_columns) + .5f) * spatial_text_cell_w,
            spatial_text_top + (float(index / spatial_text_columns) + .5f) * spatial_text_cell_h};
  };
  if (project_save_as_fixture()) {
    switch (frame) {
    case 12: return {{.308f, .22f}};           // Functions
    case 16: return {{.82f, .95f}};            // Files
    case 20: return {{.262f, .075f}};          // Projects
    case 24: return {{.50f, .927f}};          // Open Projects folder
    case 30: case 31: return {{.14f, .82f}};  // Save as new
    case 35: return key(47);                  // U+
    case 37: return key(14);                  // e
    case 39: return key(8);                   // 9
    case 41: return key(49);                  // Insert the Unicode character
    case 43: case 44: case 45: case 46:
    case 47: case 48: case 49: return key(20); // Keep pointing at a for two taps
    case 51: return key(49);                  // Review the name
    case 54: case 59: case 60: return {{.74f, .78f}};
    case 55: return {{.26f, .78f}};           // Release over Edit name
    case 65: return {{.72f, .075f}};         // Back to Functions
    case 68: return {{.889f, .22f}};          // Nodes
    default: return {};
    }
  }
  if (project_tray_fixture()) {
    switch (frame) {
    case 62: return {{.26f, .78f}};           // Move the loaded object's node
    case 65: return {{.692f, .22f}};          // History
    case 69: return {{.18f, .525f}};          // Undo the move before saving
    case 76: return {{.889f, .22f}};          // Nodes after Undo
    case 80: case 81: return {{.85f, .664f}}; // Save the opened project
    default: break;
    }
  }
  if (project_tray_fixture()) {
    switch (frame) {
    case 12: return {{.692f, .22f}};           // History
    case 16: case 23: return {{.36f, .075f}};   // Projects directly from History
    case 20: return {{.72f, .075f}};           // Back to History
    case 83: return {{.308f, .22f}};           // Functions
    case 86: return {{.82f, .95f}};            // Files
    case 90: return {{.262f, .075f}};          // Projects
    case 27: return {{.50f, .927f}};          // Open Projects folder
    case 30: return {{.82f, .929f}};          // Next page
    case 34: case 35: return {{.18f, .495f}};  // Select target
    case 39: case 40: return {{.50f, .927f}};  // Review open
    case 44: case 100: return {{.26f, .78f}}; // Cancel review
    case 48: case 49: return {{.50f, .927f}};  // Review again
    case 52: case 53: return {{.74f, .78f}};   // Confirm project open
    case 163: return {{.889f, .22f}};        // Nodes from Selection
    case 191: return {{.694f, .22f}};        // History after Redo
    case 196: case 197: return {{.135f, .075f}}; // Save recovery directly from History
    case 204: return {{.889f, .22f}};       // Nodes after the first recovery Save
    case 208: return {{.26f, .78f}};        // Move again to make the scene dirty
    case 211: return {{.694f, .22f}};       // History
    case 214: return {{.36f, .075f}};       // Projects selects the saved recovery copy
    case 220: return {{.623f, .734f}};      // Save current from Projects
    case 228: case 229: return {{.50f, .927f}}; // Review the updated recovery project
    case 234: case 235: return {{.74f, .78f}}; // Confirm Open
    case 244: return {{.26f, .78f}};        // Move the reopened sphere +X
    case 249: case 250: return {{.85f, .664f}}; // Save to the adopted project path
    case 96: case 97: case 104: case 105: return {{.862f, .737f}}; // New project
    case 110: case 111: return {{.26f, .52f}}; // Create clay sphere
    case 136: return {{.50f, .145f}};         // Add sculpt from Nodes
    case 141: case 142: return {{.74f, .52f}}; // Append empty sculpt
    case 154: return {{.503f, .22f}};         // Selection
    case 158: case 159: return {{.50f, .489f}}; // Select the original sphere
    case 168: return {{.26f, .78f}};          // Move its focused node +X
    case 177: case 178: return {{.13f, .664f}}; // Undo the move from Nodes
    case 184: case 185: return {{.35f, .664f}}; // Redo the move from Nodes
    default: return {};
    }
  }
  if (recovery_tray_fixture()) {
    switch (frame) {
    case 12: return {{.308f, .22f}};         // Functions
    case 16: return {{.82f, .95f}};           // Files
    case 20: return {{.13f, .075f}};          // Recovery
    case 30: return {{.82f, .929f}};          // Next page
    case 34: case 35: return {{.18f, .495f}}; // Select checkpoint
    case 39: case 40: return {{.825f, .783f}};// Review restore
    case 43: case 44: return {{.74f, .78f}};  // Hold confirmation as the tray holder loses tracking
    case 57: case 58: return {{.825f, .783f}};// Review the retained checkpoint
    case 61: case 62: return {{.74f, .78f}};  // Confirm restore
    case 73: return {{.26f, .78f}};          // Move the recovered object
    case 76: return {{.692f, .22f}};         // History
    case 80: return {{.18f, .525f}};         // Undo the move before saving
    case 87: return {{.308f, .22f}};         // Functions
    case 91: return {{.26f, .55f}};          // Save the restored copy
    default: return {};
    }
  }
  if (detail_tray_fixture()) {
    if (layer_detail_fixture() && frame >= 60) {
      switch (frame) {
      case 62: case 63: return {{.13f, .416f}}; // Undo in Layers
      case 66: case 67: return {{.35f, .416f}}; // Redo in Layers
      case 75: case 76: return {{.85f, .416f}}; // Save from the restored layer graph
      default: return {};
      }
    }
    switch (frame) {
    case 12: return layer_detail_fixture() ? std::array{.889f, .22f} : std::array{.308f, .22f};
    case 16: return layer_detail_fixture() ? std::array{.645f, .075f} : std::array{.50f, .305f};
    case 19: if (layer_detail_fixture()) return {{.12f, .34f}}; break; // Detail from Layers
    case 22: return {{.82f, .375f}};           // Grid
    case 25: return {{.15625f, .375f}};        // One row
    case 29: return {{.15625f, .50f}};         // One column
    case 33: case 34: case 35: return {{.734375f, .9515625f}}; // Hold and release Apply for the grid
    case 37: return {{.18f, .622f}};           // Next seed
    case 42: return {{.50f, .797f}};           // Press Apply
    case 43: return {{.18f, .797f}};           // Release away
    case 48: case 49: case 50: case 51: return {{.50f, .797f}}; // Hold and release Apply
    case 53: if (!layer_detail_fixture()) return {{.895f, .075f}}; break; // Close the Functions tray
    case 77: return {{.82f, .925f}};           // Save accepted scene
    case 80: return {{.18f, .925f}};           // Sculpt layer nodes
    case 83: return {{.12f, .34f}};            // Detail from layer nodes
    case 86: return {{.645f, .075f}};          // Back to sculpt layers
    default: break;
    }
    return {};
  }
  if (cut_tray_fixture()) {
    if (node_cut_fixture() && frame >= 60) {
      switch (frame) {
      case 62: case 63: return {{.13f, .664f}};  // Press Undo
      case 64: return {{.60f, .664f}};           // Release outside the button
      case 66: case 67: return {{.13f, .664f}};  // Undo on release
      case 70: case 71: return {{.35f, .664f}};  // Redo on release
      case 75: case 76: return {{.85f, .664f}};  // Save from Nodes
      default: return {};
      }
    }
    switch (frame) {
    case 12: return node_cut_fixture() ? std::array{.889f, .22f} : std::array{.308f, .22f};
    case 16: return node_cut_fixture() ? std::array{.3515f, .7175f} : std::array{.18f, .305f}; // Plane cut
    case 17: if (node_cut_fixture()) return {{.3515f, .7175f}}; break;
    case 22: return {{.82f, .373f}};         // Arm placement
    case 31: case 32: return {{.82f, .62f}};  // Press Apply
    case 33: return {{.18f, .62f}};          // Release away
    case 35: if (!node_cut_fixture()) return {{.694f, .22f}}; break; // Draft History
    case 37: case 38: if (!node_cut_fixture()) return {{.18f, .694f}}; break;
    case 39: if (node_cut_fixture()) return {{.82f, .62f}}; break;
    case 40: return node_cut_fixture() ? std::array{.82f, .62f} : std::array{.50f, .694f};
    case 41: if (!node_cut_fixture()) return {{.50f, .694f}}; break;
    case 45: if (!node_cut_fixture()) return {{.308f, .22f}}; break;
    case 47: case 48: if (!node_cut_fixture()) return {{.82f, .62f}}; break;
    case 56: if (cut_owner_recovery_fixture()) return {{.895f, .075f}}; break; // Held trigger on reacquisition
    case 72: return {{.308f, .22f}};        // Functions
    case 76: return {{.26f, .55f}};          // Save accepted scene
    case 80: return {{.89f, .22f}};          // Nodes
    default: break;
    }
    return {};
  }
  if (remesh_tray_fixture()) {
    switch (frame) {
    case 12: return node_remesh_fixture() ? std::array{.887f, .22f} : std::array{.308f, .22f};
    case 16: return node_remesh_fixture() ? std::array{.267f, .145f} : std::array{.645f, .075f};
    case 17: if (node_remesh_fixture()) return {{.267f, .145f}}; break;
    case 19: return {{.82f, .40f}};           // Isotropic remesh
    case 23: return {{.103f, .646f}};         // Decrease edge length
    case 26: return {{.50f, .819f}};          // Press Apply
    case 27: return {{.10f, .819f}};          // Cancel by releasing elsewhere
    case 31: case 32: return {{.50f, .819f}}; // Accept Apply on release
    case 36: if (!node_remesh_fixture()) return {{.74f, .78f}}; break; // Save when ready
    case 58: if (!node_remesh_fixture()) return {{.26f, .55f}}; break; // Save a ready result
    case 64: if (node_remesh_fixture()) return {{.694f, .22f}}; break; // History
    case 66: if (node_remesh_fixture()) return {{.18f, .525f}}; break; // Undo
    case 68: return node_remesh_fixture() ? std::array{.82f, .525f} : std::array{.26f, .40f};
    case 72: if (node_remesh_fixture()) return {{.308f, .22f}}; break; // Functions
    case 75: if (node_remesh_fixture()) return {{.26f, .55f}}; break;  // Save after Redo
    case 81: if (node_remesh_fixture()) return {{.887f, .22f}}; break; // Inspect the result card
    default: return {};
    }
    return {};
  }
  if (brush_sliders_fixture()) {
    switch (frame) {
    case 12: return {{.11f, .85f}};           // Start changing radius
    case 13: case 14: case 15: return {{.25f, .85f}}; // Keep holding the larger brush preview
    case 16: return {{.18f, .85f}};           // Commit 100 mm radius
    case 19: return {{.50f, .498f}};          // Edit mask
    case 23: return {{.43f, .85f}};           // Start changing mask strength
    case 24: return {{.57f, .85f}};           // Preview strength
    case 25: return {{.70f, .85f}};           // Release outside the slider
    case 29: return {{.50f, .85f}};           // Start a new strength adjustment
    case 30: return {{.45f, .85f}};           // Preview lower strength
    case 31: return {{.435f, .85f}};          // Commit 25% mask strength
    case 34: return {{.694f, .22f}};          // History
    case 37: return {{.18f, .525f}};          // Undo mask strength
    case 39: return {{.82f, .525f}};          // Redo mask strength
    case 43: return {{.308f, .22f}};          // Functions
    case 46: return {{.26f, .55f}};           // Save
    default: return {};
    }
  }
  if (selection_drawer_fixture()) {
    switch (frame) {
    case 10: return {{.887f, .22f}};          // Open Nodes on the initial Panel A
    case 12: return {{.503f, .22f}};           // Selection
    case 16: case 17: return {{.50f, .56f}};  // Panel A
    case 20: return {{.18f, .408f}};          // Multi-select
    case 23: return {{.18f, .332f}};          // Enable Direct Select while mounted
    case 30: case 31: return {{.645f, .075f}}; // Isolate Panel B from the rest of the selection
    case 33: return {{.887f, .22f}};          // Nodes
    case 36: return {{.26f, .78f}};           // Move the isolated Panel B
    case 39: return {{.18f, .145f}};          // Follow the shared selection
    case 42: return {{.26f, .78f}};           // A batch move is unavailable during isolation
    case 45: return {{.503f, .22f}};          // Selection
    case 48: case 49: return {{.645f, .075f}}; // End isolation
    case 52: return {{.692f, .22f}};          // History
    case 55: return {{.18f, .525f}};          // Undo move
    case 58: return {{.82f, .525f}};          // Redo move
    case 61: return {{.887f, .22f}};          // Nodes
    case 65: return {{.18f, .318f}};          // Group selected
    case 68: return {{.308f, .22f}};          // Functions
    case 73: return {{.26f, .55f}};           // Save
    default: return {};
    }
  }
  if (selection_inspect_fixture()) {
    switch (frame) {
    case 12: case 32: return {{.503f, .22f}}; // Selection and the revealed Reserve row
    case 16: case 17: return {{.50f, .56f}}; // Select Panel A
    case 20: case 24: case 25: return {{.89f, .63f}}; // Inspect the hidden Reserve
    case 21: return {{.50f, .63f}}; // Release away on its selection area
    case 35: case 36: return {{.89f, .489f}}; // Hold Inspect on Left branch while the holder disappears
    case 50: case 51: return {{.89f, .489f}}; // From the retained Selection tray, inspect Left branch
    case 57: return {{.308f, .22f}}; // Functions
    case 60: return {{.26f, .55f}}; // Save without scene edits
    default: return {};
    }
  }
  if (readonly_nodes_fixture()) {
    switch (frame) {
    case 12: return {{.503f, .22f}}; // Selection
    case 16: case 17: return {{.89f, .630f}}; // Inspect the locked reference
    case 20: return {{.36f, .075f}}; // Shape keys
    case 22: return {{.82f, .928f}}; // Second page
    case 24: case 25: return {{.50f, .498f}}; // Inspect Key 8
    case 32: return {{.70f, .22f}}; // History
    case 36: case 37: return {{.50f, .305f}}; // Back to shape keys
    case 43: return {{.707f, .075f}}; // Scene nodes
    case 45: return {{.707f, .075f}}; // Layers of the same reference
    case 48: case 49: return {{.18f, .498f}}; // Inspect the base paint layer
    case 55: return {{.895f, .075f}}; // Close before remounting at frame 60
    case 67: case 68: return {{.855f, .416f}}; // Save from the reopened reference inspector
    default: return {};
    }
  }
  if (history_selection_fixture()) {
    switch (frame) {
    case 12: case 53: case 72: return {{.887f, .22f}}; // Nodes
    case 93: case 103: return {{.503f, .22f}};        // Selection, then Show active
    case 16: return {{.18f, .145f}};                  // Select objects
    case 19: case 20: return {{.155f, .584f}};         // Add panel B
    case 24: case 75: return {{.82f, .145f}};          // Manage selected
    case 29: return {{.26f, .70f}};                    // Duplicate
    case 41: case 81: return {{.65f, .08f}};           // Scene nodes
    case 44: case 57: return {{.58f, .777f}};          // Move Y+ before and after the fork
    case 47: case 60: return {{.694f, .22f}};          // History
    case 50: case 51: return {{.18f, .694f}};          // Jump to the fork
    case 64: return {{.645f, .075f}};                  // Branches
    case 66: return {{.86f, .388f}};                   // Browse
    case 68: case 69: return {{.18f, .694f}};          // Restore just the duplicate checkpoint
    case 78: return {{.26f, .55f}};                    // Lock the restored selection
    case 85: return {{.694f, .22f}};                   // History
    case 99: return {{.155f, .93f}};                  // Page away from the restored row
    case 110: return {{.155f, .93f}};                 // Browse an earlier selection page
    case 113: return {{.694f, .22f}};                 // History from Selection
    case 116: case 117: return {{.50f, .305f}};        // Hold Back across tracking loss
    case 130: case 131: return {{.50f, .305f}};        // Restore the browsed Selection page
    case 134: return {{.887f, .22f}};                 // Nodes for the restored selection
    case 137: case 153: return {{.694f, .22f}};        // History from Nodes
    case 139: return {{.18f, .525f}};                 // Undo the batch lock
    case 145: return {{.82f, .525f}};                 // Redo the batch lock
    case 149: case 150: return {{.50f, .305f}};        // Back to the active graph
    case 156: case 157: return {{.135f, .075f}};       // Save the accepted state from History
    default: return {};
    }
  }
  if (node_batch_actions_fixture()) {
    switch (frame) {
    case 12: return {{.887f, .22f}};           // Nodes
    case 16: return {{.18f, .145f}};           // Select objects
    case 19: case 20: return {{.155f, .584f}}; // Add panel B
    case 24: return {{.82f, .145f}};           // Manage selected
    case 29: return {{.26f, .40f}};            // Hide
    case 36: return {{.74f, .40f}};            // Show
    case 40: return {{.26f, .70f}};            // Duplicate
    case 51: return {{.74f, .70f}};            // Delete copies
    case 57: return {{.26f, .78f}};            // Cancel Delete
    case 59: return {{.26f, .55f}};            // Lock copies
    case 64: return {{.65f, .08f}};            // Scene nodes
    case 66: return {{.308f, .22f}};           // Functions
    case 69: return {{.26f, .55f}};            // Save
    default: return {};
    }
  }
  if (node_selection_fixture()) {
    switch (frame) {
    case 12: return {{.887f, .22f}};           // Nodes
    case 16: return {{.18f, .145f}};           // Enter Select objects
    case 24: return {{.18f, .318f}};           // Group selected
    case 30: return {{.261f, .778f}};          // Move +X
    case 34: return {{.50f, .86f}};            // Rotate
    case 37: return {{.897f, .778f}};          // Rotate +Z
    case 41: return {{.82f, .86f}};            // Scale
    case 45: return {{.64f, .778f}};           // Scale +
    case 50: return {{.82f, .317f}};           // Connect parent
    case 54: return {{.12f, .945f}};           // Previous group page
    case 58: case 59: return {{.50f, .414f}};  // Press and release over Destination
    case 62: return {{.18f, .145f}};           // Leave Select objects
    case 64: return {{.155f, .584f}};          // Inspect Panel A
    case 67: case 68: return {{.355f, .7175f}}; // Press and release Make active
    case 71: return {{.308f, .22f}};           // Functions
    case 74: return {{.26f, .55f}};            // Save
    default: return {};
    }
  }
  if (node_names_fixture()) {
    switch (frame) {
    case 12: return {{.887f, .22f}};           // Nodes
    case 16: return {{.535f, .075f}};          // Materials on the active field
    case 20: case 57: return {{.82f, .145f}};  // Open the field or layer keyboard
    case 23: case 60: return key(46);          // Clear the existing label
    case 26: return key(31);                   // x
    case 29: return key(13);                   // r
    case 32: case 33: return key(49);          // Hold Use as the tray controller loses tracking
    case 46: case 47: return key(49);          // Confirm the retained name
    case 53: return {{.17f, .339f}};           // Paint layers for the exact field
    case 63: return key(17);                   // i
    case 66: return key(35);                   // n
    case 69: return key(27);                   // k
    case 73: case 74: return key(49);          // Confirm the layer name
    case 82: return {{.308f, .22f}};           // Functions
    case 85: return {{.26f, .55f}};            // Save
    default: return {};
    }
  }
  if (node_ungroup_fixture()) {
    switch (frame) {
    case 12: return {{.887f, .22f}};           // Nodes
    case 16: return {{.50f, .4135f}};         // Select the middle group
    case 20: return {{.82f, .145f}};          // Manage node
    case 24: return {{.74f, .40f}};           // Review Ungroup
    case 27: case 32: case 33: return {{.74f, .78f}};
    case 28: return {{.50f, .61f}};           // Release away from confirmation
    case 36: return {{.895f, .075f}};          // Close after confirming and remount on the other hand
    case 43: return {{.692f, .22f}};          // History
    case 46: return {{.18f, .525f}};          // Undo
    case 50: return {{.82f, .525f}};          // Redo
    case 54: return {{.308f, .22f}};          // Functions
    case 58: return {{.26f, .55f}};           // Save
    default: return {};
    }
  }
  if (node_actions_fixture()) {
    switch (frame) {
    case 12: return {{.887f, .22f}};           // Nodes
    case 16: return {{.82f, .145f}};           // Manage node
    case 20: return {{.26f, .40f}};            // Rename
    case 24: return key(46);                   // Clear
    case 26: return key(31);                   // x
    case 29: return key(13);                   // r
    case 32: case 33: return key(49);          // Use
    case 36: case 39: return {{.74f, .40f}};   // Hide and show the painted object
    case 44: case 47: return {{.26f, .55f}};   // Lock and unlock
    case 51: return {{.26f, .70f}};            // Request delete
    case 54: return {{.74f, .78f}};            // Press confirmation
    case 55: return {{.50f, .61f}};            // Release elsewhere
    case 58: case 59: return {{.74f, .78f}};   // Confirm with same-target release
    case 64: return {{.895f, .075f}};          // Close after confirming and remount on the other hand
    case 71: case 72: return {{.13f, .664f}};  // Undo the accepted deletion
    case 78: case 79: return {{.85f, .664f}};  // Save the restored object
    default: return {};
    }
  }
  if (add_sculpt_fixture()) {
    switch (frame) {
    case 12: case 69: return {{.887f, .22f}};           // Nodes
    case 16: return {{.855f, .7175f}};                  // Go to the off-page parent
    case 19: return {{.145f, .7175f}};                  // Focus its children
    case 24: return {{.43f, .145f}};                    // Add sculpt under the group
    case 26: case 29: case 30: return {{.26f, .520f}};   // Hover and hold Clay sphere
    case 31: return {{.74f, .520f}};                    // Release over the other starter
    case 36: case 48: return {{.895f, .075f}};           // Close, once before and once after confirmation
    case 43: case 44: return {{.74f, .520f}};           // Create Empty sculpt on the other hand
    case 57: return {{.692f, .22f}};                    // History
    case 61: case 62: return {{.18f, .525f}};            // Undo
    case 65: case 66: return {{.82f, .525f}};            // Redo
    case 73: case 74: return {{.855f, .664f}};           // Save from Nodes
    default: return {};
    }
  }
  if (creator_tray_fixture()) {
    switch (frame) {
    case 12: return {{.308f, .22f}};           // Functions
    case 16: return {{.82f, .308f}};           // Create avatar
    case 19: return {{.66f, .322f}};           // VRoid male
    case 23: return {{.82f, .402f}};           // Anime
    case 25: case 26: return {{.50f, .77f}};   // Finish height slider
    case 34: case 35: case 36: case 37: case 38: return {{.50f, .927f}}; // Hold and release Create
    case 41: return {{.895f, .075f}};          // Close the accepted Create
    case 49: return {{.74f, .778f}};           // Save from the other controller
    case 65: return {{.50f, .927f}};           // Open Avatar
    case 68: return {{.15f, .075f}};           // Copy style from the created avatar
    case 71: return {{.895f, .075f}};          // Park the copied style and remount at 74
    case 78: return {{.645f, .075f}};          // Cancel the copy and return to the avatar
    default: return {};
    }
  }
  if (expression_tray_fixture()) {
    switch (frame) {
    case 12: return {{.887f, .22f}};           // Nodes
    case 16: return {{.50f, .945f}};           // Avatar
    case 20: return {{.864f, .733f}};          // Expressions
    case 24: return {{.82f, .93f}};           // Next catalog page
    case 28: return {{.18f, .93f}};           // Previous catalog page
    case 32: case 33: return {{.25f, .75f}};  // Toggle the binary happy expression
    case 42: return {{.835f, .347f}};         // Show the original shape binding
    case 48: case 52: case 53: return {{.50f, .446f}}; // Follow the bound key on release
    case 49: return {{.835f, .347f}};         // Release away from the source card
    case 58: return {{.87f, .339f}};          // Return to Expressions from the shape graph
    case 64: case 65: return {{.25f, .75f}};  // Stage the binary pose again
    case 76: case 80: case 81: return {{.855f, .75f}}; // Arm or accept Apply
    case 77: return {{.61f, .75f}};           // Release away from Apply
    case 83: return {{.895f, .075f}};         // Close after Apply
    case 95: return {{.692f, .22f}};          // History after remount and handoff
    case 99: return {{.18f, .525f}};          // Undo the pose
    case 103: return {{.82f, .525f}};         // Redo the pose
    case 108: return {{.308f, .22f}};         // Functions
    case 113: return {{.26f, .55f}};          // Save project
    default: return {};
    }
  }
  if (avatar_tray_fixture()) {
    switch (frame) {
    case 12: return {{.887f, .22f}};           // Nodes
    case 16: return {{.50f, .945f}};           // Avatar
    case 20: return {{.623f, .733f}};          // First-person / look-at
    case 45: return {{.864f, .820f}};          // Export from the remounted avatar
    case 50: case 51: return {{.14f, .82f}};   // Export as new
    case 54: return key(20);                  // a
    case 57: return key(49);                  // Review a.vrm
    case 61: case 62: return {{.74f, .78f}};   // Publish named VRM
    case 68: return {{.14f, .733f}};           // Save project
    case 73: return {{.72f, .075f}};           // Return to avatar
    default: return {};
    }
  }
  if (files_import_handoff_fixture()) {
    switch (frame) {
    case 12: return {{.308f, .22f}};           // Functions
    case 16: return {{.82f, .951f}};           // Files
    case 20: return {{.50f, .927f}};           // Open Models folder
    case 24: return {{.82f, .928f}};           // Next file page
    case 29: case 30: return {{.18f, .496f}};  // Choose Target triangle.obj
    case 34: case 36: case 37: case 38: return {{.50f, .927f}}; // Hover, then hold Import
    case 39: return {{.50f, .496f}};           // Release over a different file
    case 42: return {{.895f, .075f}};          // Close and remount on the other hand
    case 50: case 51: return {{.50f, .927f}};  // Import the same named OBJ
    case 57: return {{.864f, .733f}};          // Show imported
    case 61: return {{.692f, .22f}};           // History
    case 64: case 65: return {{.18f, .525f}};  // Undo the import
    case 68: case 69: return {{.82f, .525f}};  // Redo the import
    case 72: return {{.887f, .22f}};           // Return to the imported node
    case 75: case 76: return {{.855f, .664f}}; // Save from Nodes
    default: return {};
    }
  }
  if (files_tray_fixture()) {
    switch (frame) {
    case 12: return {{.308f, .22f}};           // Functions
    case 16: return {{.82f, .951f}};           // Files
    case 20: return {{.50f, .927f}};           // Open Models folder
    case 24: return {{.82f, .928f}};           // Next file page
    case 29: case 30: return {{.18f, .496f}};  // Choose Target triangle.obj
    case 34: case 35: return {{.50f, .927f}};  // Import on release
    case 48: return {{.535f, .075f}};          // Export formats
    case 51: case 52: return {{.50f, .927f}};  // Hold Export while the tray holder loses tracking
    case 67: case 68: return {{.14f, .82f}};   // Export as new
    case 71: return key(47);                   // U+
    case 73: return key(14);                   // e
    case 75: return key(8);                    // 9
    case 77: return key(49);                   // Insert é
    case 79: return key(49);                   // Review é.glb
    case 83: case 88: case 89: return {{.74f, .78f}};
    case 84: return {{.26f, .78f}};            // Release away from confirmation
    case 97: return {{.14f, .733f}};           // Save native project
    default: return {};
    }
  }
  if (rig_fit_tray_fixture()) {
    switch (frame) {
    case 12: return {{.308f, .22f}};           // Functions
    case 16: return {{.18f, .951f}};           // Fit rig
    case 19: case 26: return {{.435f, .075f}}; // Options and back to landmarks
    case 22: case 23: return {{.50f, .496f}};  // Select Bind weights
    case 29: return {{.623f, .820f}};          // Arm tracked placement
    case 38: case 39: case 40: case 41: return {{.50f, .927f}}; // Hold and release Fit and bind
    case 44: return {{.895f, .075f}};          // Close the accepted worker's tray
    case 54: return {{.74f, .775f}};           // Save accepted result on the other hand
    case 57: return {{.50f, .927f}};           // Rig joints
    default: return {};
    }
  }
  if (skin_tray_fixture()) {
    switch (frame) {
    case 12: return {{.308f, .22f}};           // Functions
    case 16: return {{.50f, .951f}};           // Skin binding
    case 19: return {{.308f, .335f}};          // Transfer
    case 22: return {{.82f, .928f}};           // Next donor page
    case 25: case 26: return {{.18f, .496f}};  // Hidden transfer rig
    case 32: case 33: case 34: case 35: return {{.623f, .820f}}; // Hold and release Transfer
    case 48: return {{.864f, .820f}};          // Save accepted result
    case 54: return {{.645f, .075f}};          // Rig joints
    default: return {};
    }
  }
  if (skin_cleanup_fixture()) {
    switch (frame) {
    case 12: return {{.887f, .22f}};   // Nodes
    case 16: return {{.125f, .075f}};  // Rig joints
    case 19: return {{.82f, .753f}};   // Lock the root influence
    case 21: return {{.88f, .339f}};   // Show the locked root's children
    case 23: return {{.50f, .075f}};   // Skin from the scoped Joints graph
    case 25: return {{.16f, .075f}};   // Clean weights
    case 29: return {{.623f, .820f}};  // Press Apply cleanup
    case 30: return {{.18f, .820f}};   // Release away
    case 36: case 37: return {{.623f, .820f}}; // Confirm cleanup
    case 60: return {{.864f, .820f}};  // Save accepted weights
    case 64: return {{.645f, .075f}};  // Return to Rig joints
    default: return {};
    }
  }
  if (bake_tray_fixture()) {
    switch (frame) {
    case 12: return {{.308f, .22f}};           // Functions
    case 16: return {{.26f, .85f}};            // Bake surface
    case 19: case 30: return {{.82f, .928f}};  // Next page of sources or cages
    case 22: case 23: return {{.18f, .496f}};  // Green source
    case 26: return {{.50f, .335f}};           // Cage
    case 33: case 34: return {{.82f, .496f}};  // Raised cage
    case 38: case 39: case 40: case 41: return {{.623f, .820f}}; // Hold and release Bake
    case 44: return {{.895f, .075f}};          // Close the Bake tray
    case 56: return {{.864f, .820f}};          // Save accepted result
    default: return {};
    }
  }
  if (material_membership_fixture()) {
    switch (frame) {
    case 12: return {{.887f, .22f}};           // Nodes
    case 16: return {{.535f, .075f}};          // Materials
    case 19: return {{.82f, .928f}};           // Next material page
    case 22: case 23: return {{.50f, .498f}};  // Field 7
    case 26: return {{.88f, .339f}};           // Edit faces
    case 31: return {{.82f, .723f}};           // Press New set from faces
    case 32: return {{.18f, .816f}};           // Release away from Create
    case 34: case 35: return {{.90f, .075f}};  // Close the picker with the staged face
    case 43: case 44: return {{.18f, .816f}};  // Assign from the remounted tray
    case 49: case 50: return {{.13f, .416f}};  // Undo on Materials
    case 54: case 55: return {{.35f, .416f}};  // Redo on Materials
    case 60: case 61: return {{.85f, .416f}};  // Save from Materials
    default: return {};
    }
  }
  if (material_nodes_fixture()) {
    if (material_grid_fixture()) {
      switch (frame) {
      case 47: case 48: return {{.90f, .075f}};   // Close after Apply
      case 54: case 55: return {{.13f, .416f}};   // Undo from the remounted material
      case 59: case 60: return {{.35f, .416f}};   // Redo resize
      case 63: case 64: return {{.85f, .416f}};   // Save from the other controller
      default: break;
      }
    }
    switch (frame) {
    case 12: return {{.887f, .22f}};           // Nodes
    case 16: return {{.535f, .075f}};          // Materials
    case 19: return {{.82f, .928f}};           // Next material page
    case 22: case 23: return {{.50f, .498f}};  // Field 7
    case 26: case 32: return {{.12f, .339f}};  // Paint layers, then Materials
    case 34: return material_grid_fixture() ? std::array{.50f, .837f} : std::array{.82f, .753f};
    case 39: return {{(material_grid_fixture() ? 184.f : 415.f)/640, 300.f/640}}; // Resize to 128 or set roughness
    case 42: case 43: return {{470.f/640, 609.f/640}};  // Press and release Apply
    case 55: case 56: if (!material_grid_fixture()) return {{.85f, .416f}}; break; // Save from Materials
    default: return {};
    }
    return {};
  }
  if (joint_nodes_fixture()) {
    if (joint_pose_apply_fixture()) {
      switch (frame) {
      case 112: return {{.70f, .22f}};           // History after the accepted turn
      case 115: case 116: return {{.18f, .525f}}; // Undo the Wrist pose
      case 119: case 120: return {{.82f, .525f}}; // Redo the turn
      case 122: case 123: return {{.50f, .305f}}; // Return to Wrist in Joints
      default: break;
      }
    }
    switch (frame) {
    case 12: return {{.887f, .22f}};   // Nodes
    case 16: return {{.125f, .075f}};  // Joints
    case 19: return {{.82f, .928f}};   // Next joint page
    case 22: case 23: return {{.50f, .498f}}; // Wrist
    case 26: return {{.88f, .34f}};   // Children
    case 30: case 31: return {{.18f, .498f}}; // Hand
    case 33: return {{.12f, .34f}};   // Parent (Wrist)
    case 36: return {{.50f, .753f}};  // Paint weights
    case 58: return {{.82f, .926f}};  // Save directly from mounted Tools
    case 64: return {{.125f, .075f}}; // Return to Wrist in Joints
    case 68: return {{.88f, .34f}};   // Children of Wrist
    case 72: case 73: return {{.18f, .498f}}; // Focus Hand within the branch
    case 75: return {{.70f, .22f}};   // History from the Hand graph
    case 77: return {{.90f, .075f}};  // Close History
    case 86: case 87: return {{.50f, .305f}}; // Back to rig joints after reopening
    case 92: return {{.12f, .34f}};   // Parent after returning from History
    case 98: return {{.18f, .753f}};  // Pose Wrist from Joints
    case 101: return {{415.f/640, 240.f/640}}; // Stage a rotation
    case 103: case 104: case 107: case 108: case 109: return {{470.f/640, 609.f/640}}; // Hold Apply
    case 105: return {{170.f/640, 609.f/640}}; // Release off Apply over Cancel
    case 116: return {{.887f, .22f}}; // Browse Nodes after remounting
    case 120: return {{.125f, .075f}}; // Joints
    case 124: case 125: return {{.855f, .416f}}; // Save with the accepted pose intact
    default: return {};
    }
  }
  if (shape_weight_fixture()) {
    if (frame >= 28 && frame <= 35) return {{.0825f, .753f}}; // Preview -75%
    if (frame >= 42 && frame <= 49) return {{.245f, .753f}};  // Preview and accept +50%
    switch (frame) {
    case 12: return {{.887f, .22f}};          // Nodes
    case 16: return {{.36f, .075f}};          // Shape keys
    case 19: return {{.82f, .928f}};          // Next page of keys
    case 22: case 23: return {{.50f, .498f}}; // Key 8
    case 36: return {{.50f, .498f}};          // Release away from the slider
    case 64: case 65: return {{.13f, .416f}}; // Undo the weight from Shape keys
    case 68: case 69: return {{.35f, .416f}}; // Redo the weight
    case 77: case 78: return {{.85f, .416f}}; // Save project
    default: return {};
    }
  }
  if (shape_nodes_fixture()) {
    if (frame >= 106 && frame <= 109) return {{.50f, .69f}}; // Source key before duplication
    if (frame >= 115 && frame <= 118) return {{.82f, .69f}}; // Duplicate in Redo
    switch (frame) {
    case 12: return {{.887f, .22f}};   // Nodes
    case 16: return {{.36f, .075f}};   // Shape keys
    case 19: return {{.82f, .928f}};   // Next page of keys
    case 22: case 23: return {{.50f, .498f}}; // Key 8
    case 26: return {{.50f, .753f}};  // Sculpt key
    case 43: return {{.82f, .926f}};  // Save the released stroke from mounted Tools
    case 47: return {{.125f, .075f}}; // Return to the same Shape keys page after the transfer
    case 50: return {{.50f, .753f}};  // Finish sculpting
    case 54: return {{.50f, .836f}};  // Duplicate the sculpted key
    case 62: return {{.692f, .22f}};  // History
    case 73: return {{.308f, .22f}};  // Functions
    case 78: return {{.26f, .55f}};   // Save both shape edits
    case 82: return {{.887f, .22f}};  // Nodes
    case 86: return {{.36f, .075f}};  // Shape keys
    case 89: return {{.50f, .753f}};  // Sculpt the duplicate
    case 103: return {{.692f, .22f}}; // Review the saved edit on History
    default: return {};
    }
  }
  if (layer_opacity_fixture()) {
    switch (frame) {
    case 12: return {{.887f, .22f}};   // Nodes
    case 16: return {{.645f, .075f}};  // Layers
    case 19: return {{.82f, .928f}};   // Next sculpt layer page
    case 22: case 23: return {{.50f, .498f}}; // Sculpt 8
    case 26: case 48: return {{.626f, .793f}}; // Open opacity
    case 31: case 52: return {{.14f, .46875f}}; // Set the strength to zero
    case 42: case 43: return {{.266f, .951f}}; // Press and release Cancel
    case 61: case 62: return {{.735f, .951f}}; // Press and release Apply
    case 68: return {{.308f, .22f}};  // Functions
    case 72: return {{.26f, .55f}};   // Save
    default: return {};
    }
  }
  if (layer_nodes_fixture()) {
    switch (frame) {
    case 12: return {{.887f, .22f}};   // Nodes
    case 16: case 31: case 36: return {{.645f, .075f}}; // Layers, Scene nodes, Layers
    case 19: return {{.82f, .928f}};   // Next sculpt layer page
    case 22: case 23: return {{.50f, .498f}}; // Sculpt 8
    case 26: return {{.383f, .793f}}; // Hide the sculpt detail
    case 28: case 29: return {{.866f, .793f}}; // Hold Lock across the skipped render frame
    case 33: case 34: return {{.155f, .4135f}}; // Material object card
    case 39: return {{.50f, .793f}};  // Make material object active
    case 44: case 45: return {{.82f, .498f}}; // Highlights paint layer
    case 53: case 61: return {{.50f, .145f}}; // Review deletion of Highlights
    case 57: return {{.26f, .78f}};   // Cancel review
    case 65: case 66: return {{.74f, .78f}}; // Confirm deletion
    case 84: case 85: return {{.13f, .416f}};   // Undo layer deletion in Layers
    case 92: case 93: return {{.35f, .416f}};   // Redo layer deletion
    case 103: case 104: return {{.85f, .416f}}; // Save from Layers
    default: return {};
    }
  }
  if (history_branches_fixture()) {
    switch (frame) {
    case 12: case 30: return {{.887f, .22f}}; // Nodes
    case 16: case 19: return {{.261f, .777f}}; // Move X+ twice
    case 22: case 36: return {{.694f, .22f}}; // History
    case 25: case 26: return {{.18f, .694f}}; // Jump to the original state
    case 33: return {{.58f, .777f}};          // Move Y+ to diverge
    case 39: case 51: return {{.645f, .075f}}; // Branches
    case 42: case 55: return {{.86f, .388f}};  // Browse the alternate X edits
    case 46: case 47: return {{.18f, .694f}}; // Restore only the first X edit
    case 58: case 59: return {{.50f, .534f}}; // Restore the shared fork
    case 64: return {{.308f, .22f}};          // Functions
    case 67: return {{.26f, .55f}};           // Save
    default: return {};
    }
  }
  if (texture_set_tray_fixture()) {
    switch (frame) {
    case 12: return {{.50f, .926f}};   // Texture sets
    case 16: case 30: return {{.18f, .72f}}; // Pick faces, then Done picking
    case 22: case 23: return {{.82f, .72f}}; // Confirm New set from faces
    case 33: case 34: return {{.26f, .377f}}; // Select the original set
    case 38: case 39: return {{.74f, .377f}}; // Select the new set
    case 44: return {{.308f, .22f}};   // Functions
    case 47: return {{.26f, .55f}};    // Save
    default: return {};
    }
  }
  if (projection_tray_fixture()) {
    switch (frame) {
    case 12: return {{.645f, .075f}};           // Image projection
    case 16: return {{.18f, .375f}};            // Browse images
    case 19: return {{.895f, .075f}};           // Close the browser
    case 29: case 30: return {{.50f, .36f}};    // Open a PNG on the remounted browser
    case 37: return {{.18f, .498f}};            // Place projector
    case 48: return {{.895f, .075f}};           // Close before standalone paint
    case 68: return {{.308f, .22f}};            // Functions after painting
    case 72: return {{.26f, .55f}};             // Save
    default: return {};
    }
  }
  if (mounted_projection_fixture()) {
    if (frame > 37) {
      switch (frame) {
      case 41: return {{.18f, .929f}};           // Paint on mesh
      case 47: return {{.50f, .55f}};            // Cross the tray during the first stroke
      case 67: case 68: return {{.13f, .416f}};  // Undo on the mounted paint panel
      case 73: case 74: return {{.35f, .416f}};  // Redo
      case 79: case 80: return {{.855f, .416f}}; // Save with the tray still mounted
      default: return {};
      }
    }
    switch (frame) {
    case 12: return {{.645f, .075f}};   // Image projection
    case 16: return {{.18f, .375f}};    // Browse images
    case 22: case 23: return {{.50f, .36f}};  // Press and release on a PNG
    case 29: return {{.18f, .498f}};    // Place projector
    default: return {};
    }
  }
  if (node_navigation_fixture()) {
    switch (frame) {
    case 12: return {{.887f, .22f}};   // Nodes
    case 16: return {{.855f, .7175f}}; // Go to the off-page parent
    case 19: return {{.145f, .7175f}}; // Focus its children
    case 22: return {{.50f, .4135f}};  // Select Body from the focused branch
    case 25: return {{.895f, .075f}};  // Close the focused graph
    case 32: return {{.82f, .315f}};   // Connect parent after reopening
    case 34: return {{.88f, .945f}};   // Browse to the next page before grip loss
    case 43: case 46: case 47: return {{.155f, .4135f}}; // Delivery group on the remounted page
    case 44: return {{.50f, .4135f}};  // Release over a different group
    case 50: return {{.855f, .7175f}}; // Inspect the new parent
    case 53: return {{.887f, .22f}};   // Show active
    case 58: return {{.308f, .22f}};   // Functions
    case 62: return {{.26f, .55f}};    // Save
    case 65: case 89: case 103: return {{.887f, .22f}}; // Return to Nodes after Save, Undo and Redo
    case 68: return {{.855f, .7175f}}; // Go to Delivery group
    case 72: return {{.145f, .7175f}}; // Focus its children
    case 75: return {{.155f, .4135f}}; // Focus Body within that group
    case 81: case 95: return {{.308f, .22f}}; // Keep Functions mounted for the history buttons
    default: return {};
    }
  }
  if (node_drag_fixture()) {
    switch (frame) {
    case 12: return {{.887f, .22f}};   // Nodes
    case 16: case 26: case 36: return {{.50f, .945f}};  // Begin the current transform
    case 24: return {{.50f, .86f}};    // Rotate
    case 34: return {{.82f, .86f}};    // Scale
    case 46: return {{.308f, .22f}};   // Functions
    case 50: return {{.26f, .55f}};    // Save
    default: return {};
    }
  }
  if (uv_tools_fixture()) {
    switch (frame) {
    case 12: return {{.887f, .22f}};                   // Nodes
    case 14: if (uv_handoff_fixture() || uv_remount_fixture()) return {{.155f, .4135f}}; break; // Inspect the painted mesh
    case 16: case 17: return {{.578f, .317f}};         // Edit UVs on the active node
    case 19: return {{366.f / 640, 85.f / 640}};       // Turn 90
    case 23: return {{460.f / 640, 85.f / 640}};       // Undo
    case 25: return {{554.f / 640, 85.f / 640}};       // Redo
    case 30: case 31: return {{470.f / 640, 609.f / 640}}; // Press and release Apply
    case 36: if (uv_remount_fixture()) return {{.895f, .075f}}; break;  // Close the returning tray
    case 43: return {{.692f, .22f}};                   // History after the transfer
    case 46: return {{.18f, .525f}};                   // Undo the accepted UV edit
    case 49: return {{.82f, .525f}};                   // Redo the accepted UV edit
    case 52: return {{.308f, .22f}};                   // Functions
    case 55: return {{.26f, .55f}};                    // Save the redone UV layout
    default: break;
    }
    return {};
  }
  if (polygon_tools_fixture()) {
    switch (frame) {
    case 12: return {{.887f, .22f}};   // Nodes
    case 15: case 16: case 17: return {{.587f, .145f}};  // Hold Polygons, then confirm on release
    case 19: return {{.82f, .375f}};   // Faces in the mounted Tools tray
    case 24: case 32: return {{.18f, .498f}}; // Toggle Move selection
    case 30: return {{.18f, .621f}};   // Cross onto the tray while held
    case 44: case 64: return {{.308f, .22f}}; // Functions
    case 33: return {{.18f, .621f}};   // Hover Extrude while released
    case 34: return {{.18f, .621f}};   // Extrude the selected face
    case 36: return {{.694f, .22f}};   // History
    case 38: return {{.18f, .525f}};   // Undo
    case 40: return {{.82f, .525f}};   // Redo
    case 47: return {{.82f, .375f}};   // Apply polygons
    case 54: return {{.694f, .22f}};   // Document History
    case 58: return {{.18f, .525f}};   // Undo the accepted edit
    case 61: return {{.82f, .525f}};   // Redo the accepted edit
    case 67: return {{.26f, .55f}};    // Save after Redo
    default: return {};
    }
  }
  if (retopo_tools_fixture()) {
    switch (frame) {
    case 12: return {{.887f, .22f}};   // Nodes
    case 16: case 17: return {{.728f, .145f}};  // Retopology on the active card
    case 18: return {{.18f, .375f}};   // Place points on the mounted Tools tray
    case 36: return {{.18f, .498f}};   // Make face
    case 39: return {{.694f, .22f}};   // History
    case 43: case 44: return {{.18f, .690f}};   // Jump to the initial draft
    case 45: case 46: return {{.50f, .797f}};   // Return directly to Make face
    case 48: case 72: return {{.308f, .22f}}; // Functions
    case 51: return {{.82f, .375f}};   // Apply patch and open the result in Nodes
    case 62: return {{.694f, .22f}};   // Document History
    case 64: return {{.18f, .525f}};   // Undo the applied patch
    case 67: return {{.82f, .525f}};   // Redo the applied patch
    case 76: return {{.26f, .55f}};    // Save the redone patch
    default: return {};
    }
  }
  if (sculpt_tools_fixture()) {
    switch (frame) {
    case 10: return {{.887f, .22f}};   // Open Nodes on the active sculpt
    case 12: case 13: return {{.125f, .075f}};  // Sculpt directly from the card
    case 16: return {{.18f, .621f}};   // Mirror X
    case 18: return {{.50f, .498f}};   // Edit mask
    case 20: return {{.50f, .375f}};   // Remove protection
    case 31: return {{.694f, .22f}};   // History
    case 34: return {{.18f, .525f}};   // Undo the mask stroke
    case 37: return {{.82f, .525f}};   // Restore the stroke
    case 40: return {{.115f, .22f}};   // Tools
    case 47: return {{.18f, .744f}};   // Fill mask through the mounted worker
    case 57: return {{.694f, .22f}};   // History on the remounted tray
    case 61: return {{.18f, .525f}};   // Undo only the bulk mask edit
    case 64: return {{.115f, .22f}};   // Return to the same mask brush
    case 69: return {{.82f, .926f}};   // Save after transferring Tools back
    default: return {};
    }
  }
  if (paint_layer_handoff_fixture()) {
    switch (frame) {
    case 10: return {{.887f, .22f}};           // Nodes
    case 12: case 13: return {{.535f, .664f}}; // Paint the active texture field
    case 14: return {{.18f, .621f}};           // Add paint layer
    case 26: return {{.50f, .621f}};           // Next paint layer on the other hand
    case 33: return {{.694f, .22f}};           // History
    case 37: return {{.18f, .525f}};           // Undo the layer selection
    case 40: return {{.82f, .525f}};           // Redo the layer selection
    case 43: return {{.115f, .22f}};           // Tools
    case 46: return {{.18f, .926f}};           // Rearm after the intervening History edits
    case 50: return {{.82f, .926f}};           // Save from the recovered Tools tray
    default: return {};
    }
  }
  if (paint_tools_fixture()) {
    switch (frame) {
    case 10: return {{.887f, .22f}};   // Nodes
    case 12: case 13: return {{.535f, .664f}};  // Paint from the mesh card
    case 14: return {{.18f, .621f}};   // Add paint layer
    case 16: return {{.82f, .498f}};   // Eraser
    case 18: return {{.18f, .926f}};   // Disarm before testing the ordinary channel shortcut
    case 20: return {{.82f, .375f}};   // Roughness
    case 29: case 30: case 31: case 32: return {{.18f, .744f}}; // Point at Flow -, click, and hold the aim
    case 33: return {{.82f, .744f}};   // Weight paint
    case 36: return {{.82f, .498f}};   // Next joint
    case 39: case 42: return {{.18f, .621f}}; // Lock and unlock the joint
    case 44: return {{.82f, .375f}};   // Replace weights
    case 50: return {{.18f, .744f}};   // Return to texture paint
    case 52: return {{.125f, .075f}};  // Open the paint layer graph
    case 55: case 56: return {{.18f, .498f}}; // Select the base
    case 59: case 60: return {{.50f, .498f}}; // Select the named overlay
    case 63: return {{.125f, .075f}};  // Paint layer from the graph
    case 65: return {{.82f, .498f}};   // Turn the eraser off
    case 67: return {{.50f, .375f}};   // Metallic, without dismissing Tools
    case 69: return {{.35f, .075f}};   // Open Materials directly from Tools
    case 72: return {{.125f, .075f}};  // Return with Paint field
    case 83: return {{.82f, .926f}};   // Save the released stroke
    case 87: return {{.18f, .621f}};   // Add a temporary layer with the brush armed
    case 90: return {{.694f, .22f}};   // History
    case 93: return {{.18f, .525f}};   // Undo the temporary layer
    case 96: return {{.115f, .22f}};   // Tools on the restored layer
    case 100: return {{.18f, .926f}};  // Arm the restored overlay
    case 103: return {{.125f, .075f}}; // Layers
    case 106: case 107: return {{.18f, .498f}}; // Accept the base layer
    case 113: return {{.115f, .22f}};  // Ordinary Tools tab leaves paint disarmed
    case 117: return {{.125f, .075f}}; // Reopen Layers
    case 120: return {{.125f, .075f}}; // Explicitly arm the base with Paint layer
    default: return {};
    }
  }
  if (nodes_fixture()) {
    switch (frame) {
    case 11: return {{.887f, .22f}};   // Nodes
    case 16: return {{.845f, .4135f}}; // Pick Body
    case 17: case 18: case 19: return {{.780f, .507f}}; // Drag and release Body
    case 25: return {{.82f, .315f}};   // Connect parent
    case 29: case 30: return {{.50f, .4135f}};  // Press and release over Parts
    case 33: return {{.261f, .777f}};  // X+
    case 36: return {{.50f, .86f}};    // Rotate
    case 39: return {{.897f, .777f}};  // Z+
    case 43: return {{.82f, .86f}};    // Scale
    case 46: return {{.64f, .777f}};   // Scale up
    case 50: return {{.694f, .22f}};   // History
    case 53: case 54: return {{.18f, .694f}};   // Jump back to the original scene
    case 57: case 58: return {{.82f, .799f}};   // Jump forward to all five node edits
    case 61: return {{.887f, .22f}};   // Nodes
    case 64: return {{.16f, .315f}};   // New group
    case 67: return {{.308f, .22f}};   // Functions
    case 71: return {{.26f, .55f}};    // Save
    default: return {};
    }
  }
  switch (frame) {
  case 16: return {{.308f, .22f}}; // Functions
  case 22: return {{.26f, .55f}};  // Save
  case 26: return {{.694f, .22f}}; // History
  case 34: return {{.501f, .22f}}; // Selection
  case 39: return {{.26f, .40f}};  // Selection mode
  default: return {};
  }
}
std::string_view editable_avatar_mode(){const auto *p=getenv("DOME_XR_FIXTURE_EDITABLE_AVATAR");return p?p:"";}
bool editable_avatar_path(const char *name){const auto *directory=getenv("DOME_TEST_EXPORT_GATE_DIR");return directory&&std::filesystem::exists(std::filesystem::path(directory)/name);}
bool menu_gate() { return getenv("DOME_XR_FIXTURE_MENU_GATE") != nullptr; }
bool lost = false, regained = false, reference_event = false;
bool ink() { return getenv("DOME_XR_FIXTURE_STYLUS") != nullptr; }
std::string bake_mode(){auto mode=getenv("DOME_XR_FIXTURE_BAKE");return mode?mode:"";}
std::string skin_mode(){auto mode=getenv("DOME_XR_FIXTURE_SKIN");return mode?mode:"";}
bool mixed_skin(){return skin_mode()=="mixed-surface-heat";}
unsigned skin_step(){return mixed_skin()?(frame>=40?frame-40:0):frame;}
std::string affine_weight_mode(){const auto *mode=getenv("DOME_XR_FIXTURE_AFFINE_WEIGHT");return mode?mode:"";}
std::string retopo_mode(){auto mode=getenv("DOME_XR_FIXTURE_RETOPO");return mode?mode:"";}
bool retopo_history(){return retopo_mode().starts_with("history-");}
bool history_undo(unsigned n){return (n>=4&&n<=16)||(n>=20&&n<=23)||(n>=48&&n<=54);}
bool history_redo(unsigned n){return (n>=26&&n<=29)||(n>=33&&n<=36)||(n>=48&&n<=54);}
std::string cut_mode(){auto mode=getenv("DOME_XR_FIXTURE_CUT");return mode?mode:"";}
unsigned cut_step=0;
bool cut_held(){return getenv("DOME_XR_FIXTURE_CUT_HELD")!=nullptr;}
unsigned cut_stage(){return !cut_held()?cut_step:cut_step<28?0:cut_step-14;}
bool cut_preview_ready=false,cut_apply_ready=false;
std::string mask_mode(){auto mode=getenv("DOME_XR_FIXTURE_SCULPT_MASK");return mode?mode:"";}
bool bake_normal_mode(){return getenv("DOME_XR_FIXTURE_BAKE_NORMAL")!=nullptr;}
bool bake_color_mode(){return getenv("DOME_XR_FIXTURE_BAKE_COLOR")!=nullptr||bake_normal_mode();}
std::string bake_policy_mode(){auto mode=getenv("DOME_XR_FIXTURE_BAKE_POLICY");if(!mode)mode=getenv("DOME_XR_FIXTURE_BAKE_COLOR");if(!mode)mode=getenv("DOME_XR_FIXTURE_BAKE_NORMAL");return mode?mode:"";}
bool bake_projection_mode(){return getenv("DOME_XR_FIXTURE_BAKE_POLICY")!=nullptr;}
// Projection-policy tests first select their live source explicitly. The saved
// recipe can correctly retain an unavailable historical source after deletion.
unsigned bake_policy_stage(){return !bake_projection_mode()||frame<=20?frame:frame<=22?0:frame-8;}
std::string procedural_mode(){auto mode=getenv("DOME_XR_FIXTURE_PROCEDURAL");return mode?mode:"";}
std::string resolution_mode(){auto mode=getenv("DOME_XR_FIXTURE_RESOLUTION");return mode?mode:"";}
std::string polygon_mode(){auto mode=getenv("DOME_XR_FIXTURE_POLYGON");return mode?mode:"";}
float tracked_head_x() {
  if (workspace_fixture()) return 0;
  if (head_camera_fixture()) return frame >= 36 && frame <= 45 ? .24f : 0.f;
  if (creator_gaze_fixture()) return frame >= 76 && frame <= 108 ? .24f : 0.f;
  if (gaze_fixture()) return frame >= 43 && frame <= 52 ? .24f : 0.f;
  return !vrm_authoring_fixture() && frame >= 38 && cage_mode().empty() &&
         mirror_mode().empty() && expression_mode().empty() && import_atlas_mode().empty() &&
         projection_mode().empty() && rig_fit_mode().empty() && polygon_mode().empty() &&
         corner_uv_mode().empty() && !selection_fixture() ? -.2f : 0.f;
}
unsigned polygon_step=0;bool polygon_initial_ready=false,polygon_source_ready=false,polygon_selection_ready=false,polygon_edit_ready=false,polygon_motion_base_ready=false,polygon_motion_visible=false;
bool polygon_color(){return getenv("DOME_XR_FIXTURE_POLYGON_COLOR")!=nullptr;}
bool polygon_color_conversion(){return polygon_color() && !polygon_mode().starts_with("restore") && polygon_step>=17 && polygon_step<=22;}
unsigned polygon_stage(){
  if(!polygon_color() || polygon_mode().starts_with("restore"))return polygon_step;
  if(polygon_step>=23)return polygon_step-4;
  return polygon_step>=17?0:polygon_step;
}
std::vector<uint8_t> polygon_motion_before;
unsigned mask_step=0;bool mask_work_ready=false, mask_work_completed=false, mask_released=false;
unsigned retopo_step = 0;
// Give the Base Color panel a released sample between each RGB slider edit.
unsigned retopo_stage(){return retopo_step<=12?retopo_step:retopo_step<=20?13:retopo_step-8;}
int color_slider_channel(unsigned step,unsigned first){
  return step>=first&&step<=first+4&&(step-first)%2==0?int((step-first)/2):-1;
}
bool retopo_source_ready=false,retopo_face_ready=false,retopo_apply_ready=false;

std::string voxel_mode() {
  auto mode = getenv("DOME_XR_FIXTURE_VOXEL");
  return mode ? mode : "";
}
bool voxel_menu_seen = false, voxel_undo_seen = false, voxel_menu_visible = false;
unsigned voxel_menu_wait = 0, voxel_undo_wait = 0;
bool scene_menu_visible = false, scene_materials_seen = false, scene_sliders_seen = false;
unsigned scene_material_wait = 0, scene_slider_wait = 0;
bool uv_atlas_ready = false;
unsigned uv_atlas_wait = 0;
XrPath path(std::string text) {
  auto found = paths.find(text);
  if (found != paths.end())
    return found->second;
  XrPath value = paths.size() + 1;
  paths[text] = value;
  names[value] = text;
  return value;
}
bool right(XrPath p) { return names[p].find("right") != std::string::npos; }
void count(const char *key) { report[key] = report.value(key, 0) + 1; }
void save() {
  auto out = getenv("DOME_XR_FIXTURE_REPORT");
  if (out) {
    std::ofstream file(out);
    file << report.dump(2) << '\n';
  }
}
#define FN(name, ...) XrResult XRAPI_CALL f_##name(__VA_ARGS__)
FN(EnumerateInstanceExtensionProperties, const char *, uint32_t cap,
   uint32_t *n, XrExtensionProperties *out) {
  std::vector<const char *> values = {
      XR_KHR_OPENGL_ENABLE_EXTENSION_NAME, XR_MNDX_EGL_ENABLE_EXTENSION_NAME,
      "XR_LOGITECH_mx_ink_stylus_interaction", "XR_META_touch_controller_plus"};
  if (!getenv("DOME_XR_FIXTURE_NO_OVERLAY"))
    values.push_back(XR_EXTX_OVERLAY_EXTENSION_NAME);
  *n = values.size();
  if (!cap)
    return XR_SUCCESS;
  if (cap < *n)
    return XR_ERROR_SIZE_INSUFFICIENT;
  for (uint32_t i = 0; i < *n; ++i) {
    out[i].type = XR_TYPE_EXTENSION_PROPERTIES;
    strcpy(out[i].extensionName, values[i]);
    out[i].extensionVersion = 1;
  }
  return XR_SUCCESS;
}
FN(CreateInstance, const XrInstanceCreateInfo *info, XrInstance *out) {
  report = Json::object();
  report["application"] = info->applicationInfo.applicationName;
  *out = reinterpret_cast<XrInstance>(&instance_tag);
  return XR_SUCCESS;
}
FN(DestroyInstance, XrInstance) {
  save();
  actions.clear();
  spaces.clear();
  chains.clear();
  return XR_SUCCESS;
}
FN(GetInstanceProperties, XrInstance, XrInstanceProperties *p) {
  strcpy(p->runtimeName, "Dome Sculpt deterministic test runtime");
  p->runtimeVersion = XR_MAKE_VERSION(1, 0, 0);
  return XR_SUCCESS;
}
FN(GetSystem, XrInstance, const XrSystemGetInfo *, XrSystemId *id) {
  *id = 1;
  return XR_SUCCESS;
}
FN(GetSystemProperties, XrInstance, XrSystemId, XrSystemProperties *p) {
  p->systemId = 1;
  strcpy(p->systemName, "Synthetic stereo fixture");
  p->graphicsProperties = {1024, 1024, 8};
  p->trackingProperties = {XR_TRUE, XR_TRUE};
  return XR_SUCCESS;
}
FN(GetOpenGLGraphicsRequirementsKHR, XrInstance, XrSystemId,
   XrGraphicsRequirementsOpenGLKHR *p) {
  p->minApiVersionSupported = XR_MAKE_VERSION(3, 3, 0);
  p->maxApiVersionSupported = XR_MAKE_VERSION(4, 6, 0);
  return XR_SUCCESS;
}
FN(CreateSession, XrInstance, const XrSessionCreateInfo *info, XrSession *out) {
  auto binding = static_cast<const XrGraphicsBindingEGLMNDX *>(info->next);
  if (!binding || binding->type != XR_TYPE_GRAPHICS_BINDING_EGL_MNDX ||
      eglGetCurrentContext() != binding->context)
    return XR_ERROR_GRAPHICS_DEVICE_INVALID;
  report["egl_binding"] = true;
  report["overlay"] = binding->next != nullptr;
  *out = reinterpret_cast<XrSession>(&session_tag);
  return XR_SUCCESS;
}
FN(DestroySession, XrSession) {
  count("sessions_destroyed");
  save();
  return XR_SUCCESS;
}
FN(EnumerateReferenceSpaces, XrSession, uint32_t cap, uint32_t *n,
   XrReferenceSpaceType *p) {
  *n = 3;
  if (!cap)
    return XR_SUCCESS;
  if (cap < 3)
    return XR_ERROR_SIZE_INSUFFICIENT;
  p[0] = XR_REFERENCE_SPACE_TYPE_STAGE;
  p[1] = XR_REFERENCE_SPACE_TYPE_LOCAL;
  p[2] = XR_REFERENCE_SPACE_TYPE_VIEW;
  return XR_SUCCESS;
}
FN(CreateReferenceSpace, XrSession, const XrReferenceSpaceCreateInfo *p,
   XrSpace *out) {
  auto s = std::make_unique<Space>();
  s->reference = p->referenceSpaceType;
  *out = reinterpret_cast<XrSpace>(s.get());
  spaces.push_back(std::move(s));
  return XR_SUCCESS;
}
FN(DestroySpace, XrSpace p) {
  auto s = reinterpret_cast<Space *>(p);
  std::erase_if(spaces, [&](auto &v) { return v.get() == s; });
  return XR_SUCCESS;
}
FN(CreateActionSet, XrInstance, const XrActionSetCreateInfo *,
   XrActionSet *out) {
  *out = reinterpret_cast<XrActionSet>(&action_set_tag);
  return XR_SUCCESS;
}
FN(DestroyActionSet, XrActionSet) {
  actions.clear();
  return XR_SUCCESS;
}
FN(CreateAction, XrActionSet, const XrActionCreateInfo *p, XrAction *out) {
  auto a = std::make_unique<Action>(Action{p->actionName, p->actionType});
  *out = reinterpret_cast<XrAction>(a.get());
  actions.push_back(std::move(a));
  return XR_SUCCESS;
}
FN(DestroyAction, XrAction) { return XR_SUCCESS; }
FN(StringToPath, XrInstance, const char *value, XrPath *out) {
  *out = path(value);
  return XR_SUCCESS;
}
FN(PathToString, XrInstance, XrPath p, uint32_t cap, uint32_t *n, char *out) {
  if (!names.contains(p))
    return XR_ERROR_PATH_INVALID;
  *n = names[p].size() + 1;
  if (!cap)
    return XR_SUCCESS;
  if (cap < *n)
    return XR_ERROR_SIZE_INSUFFICIENT;
  memcpy(out, names[p].c_str(), *n);
  return XR_SUCCESS;
}
FN(SuggestInteractionProfileBindings, XrInstance,
   const XrInteractionProfileSuggestedBinding *p) {
  std::string profile = names[p->interactionProfile];
  for (uint32_t i = 0; i < p->countSuggestedBindings; ++i) {
    auto a = reinterpret_cast<Action *>(p->suggestedBindings[i].action);
    auto binding = names[p->suggestedBindings[i].binding];
    report["bindings"][profile][a->name].push_back(binding);
  }
  return XR_SUCCESS;
}
FN(AttachSessionActionSets, XrSession, const XrSessionActionSetsAttachInfo *) {
  return XR_SUCCESS;
}
FN(CreateActionSpace, XrSession, const XrActionSpaceCreateInfo *p,
   XrSpace *out) {
  auto s = std::make_unique<Space>();
  s->action = reinterpret_cast<Action *>(p->action);
  s->hand = p->subactionPath;
  *out = reinterpret_cast<XrSpace>(s.get());
  spaces.push_back(std::move(s));
  return XR_SUCCESS;
}
FN(EnumerateEnvironmentBlendModes, XrInstance, XrSystemId,
   XrViewConfigurationType, uint32_t cap, uint32_t *n,
   XrEnvironmentBlendMode *p) {
  *n = 1;
  if (cap)
    p[0] = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
  return XR_SUCCESS;
}
FN(EnumerateViewConfigurationViews, XrInstance, XrSystemId,
   XrViewConfigurationType, uint32_t cap, uint32_t *n,
   XrViewConfigurationView *p) {
  *n = 2;
  if (!cap)
    return XR_SUCCESS;
  if (cap < 2)
    return XR_ERROR_SIZE_INSUFFICIENT;
  for (int i = 0; i < 2; ++i) {
    const bool detailed = nodes_fixture() || node_drag_fixture() || node_navigation_fixture() ||
        node_values_fixture() || projection_tray_fixture() || mounted_projection_fixture() ||
        sculpt_tools_fixture() || paint_tools_fixture() || paint_layer_handoff_fixture() || brush_sliders_fixture() ||
        polygon_tools_fixture() || retopo_tools_fixture() || uv_tools_fixture() || texture_set_tray_fixture() ||
        history_branches_fixture() || history_selection_fixture() || layer_nodes_fixture() || layer_opacity_fixture() ||
        shape_nodes_fixture() || shape_weight_fixture() || joint_nodes_fixture() ||
        material_nodes_fixture() || material_membership_fixture() || bake_tray_fixture() ||
        remesh_tray_fixture() || cut_tray_fixture() || detail_tray_fixture() ||
        recovery_tray_fixture() || project_tray_fixture() || project_save_as_fixture() ||
        skin_tray_fixture() || skin_cleanup_fixture() || rig_fit_tray_fixture() ||
        files_tray_fixture() || files_import_handoff_fixture() || avatar_tray_fixture() || expression_tray_fixture() || creator_tray_fixture() ||
        add_sculpt_fixture() || node_actions_fixture() || node_ungroup_fixture() ||
        node_names_fixture() || node_selection_fixture() || node_batch_actions_fixture() ||
        selection_drawer_fixture() || selection_inspect_fixture() || readonly_nodes_fixture() ||
        !mirror_mode().empty() || !expression_mode().empty() || !cage_mode().empty() ||
        !editable_avatar_mode().empty() || !constraint_mode().empty() || visibility_fixture() ||
        head_camera_fixture() || gaze_fixture() || !vrm_view_settings_mode().empty() || !vrm_meta_mode().empty();
    p[i].recommendedImageRectWidth = p[i].recommendedImageRectHeight = detailed ? 1024 : 320;
    p[i].maxImageRectWidth = p[i].maxImageRectHeight = 1024;
    p[i].recommendedSwapchainSampleCount = p[i].maxSwapchainSampleCount = 1;
  }
  return XR_SUCCESS;
}
FN(EnumerateSwapchainFormats, XrSession, uint32_t cap, uint32_t *n,
   int64_t *p) {
  *n = 1;
  if (cap)
    p[0] = getenv("DOME_XR_FIXTURE_SRGB") ? GL_SRGB8_ALPHA8 : GL_RGBA8;
  return XR_SUCCESS;
}
FN(CreateSwapchain, XrSession, const XrSwapchainCreateInfo *p,
   XrSwapchain *out) {
  auto s = std::make_unique<Swap>();
  s->width = p->width;
  s->height = p->height;
  s->eye = chains.size();
  s->format = p->format;
  report["swapchain_format"] = p->format;
  if(auto v=glGetString(GL_VENDOR))report["gl_vendor"]=reinterpret_cast<const char*>(v);
  if(auto v=glGetString(GL_RENDERER))report["gl_renderer"]=reinterpret_cast<const char*>(v);
  glGenFramebuffers(1, &s->read_fbo);
  glGenTextures(2, s->texture);
  for (auto id : s->texture) {
    glBindTexture(GL_TEXTURE_2D, id);
    glTexImage2D(GL_TEXTURE_2D, 0, p->format, s->width, s->height, 0, GL_RGBA,
                 GL_UNSIGNED_BYTE, nullptr);
  }
  *out = reinterpret_cast<XrSwapchain>(s.get());
  chains.push_back(std::move(s));
  count("swapchains_created");
  return XR_SUCCESS;
}
FN(DestroySwapchain, XrSwapchain p) {
  auto s = reinterpret_cast<Swap *>(p);
  glDeleteTextures(2, s->texture);
  glDeleteFramebuffers(1, &s->read_fbo);
  count("swapchains_destroyed");
  return XR_SUCCESS;
}
FN(EnumerateSwapchainImages, XrSwapchain p, uint32_t cap, uint32_t *n,
   XrSwapchainImageBaseHeader *out) {
  *n = 2;
  if (!cap)
    return XR_SUCCESS;
  if (cap < 2)
    return XR_ERROR_SIZE_INSUFFICIENT;
  auto s = reinterpret_cast<Swap *>(p);
  auto images = reinterpret_cast<XrSwapchainImageOpenGLKHR *>(out);
  for (int i = 0; i < 2; ++i)
    images[i].image = s->texture[i];
  return XR_SUCCESS;
}
FN(AcquireSwapchainImage, XrSwapchain p, const XrSwapchainImageAcquireInfo *,
   uint32_t *index) {
  auto s = reinterpret_cast<Swap *>(p);
  if (s->acquired)
    return XR_ERROR_CALL_ORDER_INVALID;
  s->acquired = true;
  s->waited = false;
  s->index = (s->index + 1) % 2;
  *index = s->index;
  count("acquires");
  return XR_SUCCESS;
}
FN(WaitSwapchainImage, XrSwapchain p, const XrSwapchainImageWaitInfo *) {
  auto s = reinterpret_cast<Swap *>(p);
  if (!s->acquired)
    return XR_ERROR_CALL_ORDER_INVALID;
  s->waited = true;
  count("image_waits");
  return XR_SUCCESS;
}
FN(ReleaseSwapchainImage, XrSwapchain p, const XrSwapchainImageReleaseInfo *) {
  auto s = reinterpret_cast<Swap *>(p);
  if (!s->acquired || !s->waited)
    return XR_ERROR_CALL_ORDER_INVALID;
  s->acquired = false;
  count("releases");
  std::vector<uint8_t> bytes(size_t(s->width) * s->height * 4);
  // Inspect the actual released image, independent of the application's read
  // framebuffer binding. RGBA8 swapchains contain linear premultiplied RGB;
  // SRGB8 swapchains store the corresponding sRGB transfer encoding.
  GLint previous_read = 0;
  glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previous_read);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, s->read_fbo);
  glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                         s->texture[s->index], 0);
  if (glCheckFramebufferStatus(GL_READ_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    return XR_ERROR_RUNTIME_FAILURE;
  glReadPixels(0, 0, s->width, s->height, GL_RGBA, GL_UNSIGNED_BYTE,
               bytes.data());
  glBindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(previous_read));
  if (glGetError() != GL_NO_ERROR) return XR_ERROR_RUNTIME_FAILURE;
  auto displayed = [&](uint8_t value) {
    if (s->format == GL_SRGB8_ALPHA8) return int(value);
    float linear = value / 255.f;
    float encoded = linear <= .0031308f ? linear * 12.92f
        : 1.055f * std::pow(linear, 1 / 2.4f) - .055f;
    return int(std::lround(encoded * 255));
  };
  const bool spring_settings_frame = !spring_settings_mode().empty() && (frame == 6 || frame == 29 || frame == 47 || frame == 80);
  const bool spring_structure_frame = !spring_structure_mode().empty() && (frame == 6 ||
      (spring_endpoint_fixture() ? (frame == 41 || frame == 65 || frame == 86) :
       legacy_endpoint_fixture() ? (frame == 47 || frame == 78 || frame == 99) :
       frame == 29 || (legacy_structure_fixture() ? (frame == 101 || frame == 116) : (frame == 137 || frame == 152))));
  const bool constraint_frame = !constraint_mode().empty() && (frame == 6 || frame == 29 || frame == 83 || frame == 106);
  const bool visibility_frame = visibility_fixture() && (frame == 6 || frame == 30 || frame == 54 || frame == 82);
  const bool head_camera_frame = head_camera_fixture() &&
      (frame == 6 || frame == 32 || frame == 43 || frame == 51 || frame == 82);
  const bool gaze_frame = gaze_fixture() && (frame == 6 ||
      (creator_gaze_fixture() ? (frame == 72 || frame == 104 || frame == 134 || frame == 180) :
       (frame == 39 || frame == 48 || frame == 54 || frame == 89)));
  const bool view_settings_frame = !vrm_view_settings_mode().empty() && (frame == 6 ||
      (legacy_curve_fixture() ? (frame == 47 || frame == 125 || frame == 156) :
       legacy_view_fixture() ? (frame == 36 || frame == 113 || frame == 132) :
       (frame == 36 || frame == 137 || frame == 160)));
  const bool meta_frame = !vrm_meta_mode().empty() && (frame == 6 || frame == 36 || frame == 40 || frame == 81 || frame == 92);
  if (spring_settings_frame || spring_structure_frame || constraint_frame || visibility_frame ||
      head_camera_frame || gaze_frame || view_settings_frame || meta_frame) {
    size_t opaque = 0, witness_pixels = 0, witness_x = 0;
    uint64_t hash = 14695981039346656037ull;
    for (size_t pixel = 0; pixel < bytes.size(); pixel += 4) {
      opaque += bytes[pixel + 3] > 240;
      const auto red = displayed(bytes[pixel]);
      const auto green = displayed(bytes[pixel + 1]);
      const auto blue = displayed(bytes[pixel + 2]);
      for (const int component : {red, green, blue}) hash = (hash ^ component) * 1099511628211ull;
      if ((head_camera_frame || gaze_frame) && bytes[pixel + 3] > 240 && red > 180 && green < 80 && blue > 180) {
        ++witness_pixels;
        witness_x += (pixel / 4) % s->width;
      }
    }
    auto &capture = report[meta_frame ? "vrm_metadata_images" : view_settings_frame ? "vrm_view_settings_images" : gaze_frame ? "gaze_images"
        : head_camera_frame ? "head_camera_images" : visibility_frame ? "visibility_images"
        : constraint_frame ? "constraint_images"
        : spring_settings_frame ? "spring_settings_images" : "spring_structure_images"]
        [std::to_string(frame)][std::to_string(s->eye)];
    capture = {{"opaque", opaque}, {"hash", hash}};
    if (head_camera_frame || gaze_frame) {
      capture["witness_pixels"] = witness_pixels;
      if (witness_pixels) capture["witness_x"] = double(witness_x) / double(witness_pixels);
    }
  }
  if(pbr_preview_fixture()&&(frame==6||frame==18||frame==34||constraint_frame||visibility_frame||
      head_camera_frame||gaze_frame||view_settings_frame)){
    size_t solid=0;for(size_t at=3;at<bytes.size();at+=4)solid+=bytes[at]>240;
    report["pbr_preview_images"][std::to_string(frame)][std::to_string(s->eye)]={{"opaque",solid}};
    if(auto path=getenv("DOME_XR_FIXTURE_REPORT")){
      std::ofstream capture(std::string(path)+".pbr-"+std::to_string(frame)+"-"+std::to_string(s->eye)+".ppm",std::ios::binary);capture<<"P6\n"<<s->width<<' '<<s->height<<"\n255\n";
      for(int y=int(s->height)-1;y>=0;--y)for(unsigned x=0;x<s->width;++x)for(int c=0;c<3;++c)capture.put(char(displayed(bytes[(size_t(y)*s->width+x)*4+c])));
    }
  }
  if(!canonical_conversion_mode().empty()&&(frame==34||frame==40)){
    report["canonical_images"][std::to_string(frame)][std::to_string(s->eye)]=std::count_if(bytes.begin(),bytes.end(),[](uint8_t v){return v!=0;});
    if(auto path=getenv("DOME_XR_FIXTURE_REPORT")){
      std::ofstream capture(std::string(path)+".canonical-"+std::to_string(frame)+"-"+std::to_string(s->eye)+".ppm",std::ios::binary);capture<<"P6\n"<<s->width<<' '<<s->height<<"\n255\n";
      for(int y=int(s->height)-1;y>=0;--y)for(unsigned x=0;x<s->width;++x)for(int c=0;c<3;++c)capture.put(char(displayed(bytes[(size_t(y)*s->width+x)*4+c])));
    }
  }
  if(!cage_mode().empty()&&(frame==54||frame==58||frame==64||(bake_recipe_fixture()&&(frame==34||frame==40))||
                             (bake_sampling_fixture()&&frame==76))){
    report["cage_images"][std::to_string(frame)][std::to_string(s->eye)]=std::count_if(bytes.begin(),bytes.end(),[](uint8_t v){return v!=0;});
    if(auto path=getenv("DOME_XR_FIXTURE_REPORT")){
      std::ofstream capture(std::string(path)+".cage-"+std::to_string(frame)+"-"+std::to_string(s->eye)+".ppm",std::ios::binary);capture<<"P6\n"<<s->width<<' '<<s->height<<"\n255\n";
      for(int y=int(s->height)-1;y>=0;--y)for(unsigned x=0;x<s->width;++x)for(int c=0;c<3;++c)capture.put(char(displayed(bytes[(size_t(y)*s->width+x)*4+c])));
    }
  }
  if(!expression_mode().empty()&&(frame==43||frame==68||frame==85||frame==114)){
    report["expression_images"][std::to_string(frame)][std::to_string(s->eye)]=std::count_if(bytes.begin(),bytes.end(),[](uint8_t v){return v!=0;});
    if(auto path=getenv("DOME_XR_FIXTURE_REPORT")){
      std::ofstream capture(std::string(path)+".expressions-"+std::to_string(frame)+"-"+std::to_string(s->eye)+".ppm",std::ios::binary);capture<<"P6\n"<<s->width<<' '<<s->height<<"\n255\n";
      for(int y=int(s->height)-1;y>=0;--y)for(unsigned x=0;x<s->width;++x)for(int c=0;c<3;++c)capture.put(char(displayed(bytes[(size_t(y)*s->width+x)*4+c])));
    }
  }
  if(!mirror_mode().empty()&&(frame==36||frame==66||frame==110)){
    report["mirror_images"][std::to_string(frame)][std::to_string(s->eye)]=std::count_if(bytes.begin(),bytes.end(),[](uint8_t v){return v!=0;});
    if(auto path=getenv("DOME_XR_FIXTURE_REPORT")){
      std::ofstream capture(std::string(path)+".mirror-"+std::to_string(frame)+"-"+std::to_string(s->eye)+".ppm",std::ios::binary);capture<<"P6\n"<<s->width<<' '<<s->height<<"\n255\n";
      for(int y=int(s->height)-1;y>=0;--y)for(unsigned x=0;x<s->width;++x)for(int c=0;c<3;++c)capture.put(char(displayed(bytes[(size_t(y)*s->width+x)*4+c])));
    }
  }
  if(!import_atlas_mode().empty()&&(frame==54||frame==78||frame==110)){
    report["import_atlas_images"][std::to_string(frame)][std::to_string(s->eye)]=std::count_if(bytes.begin(),bytes.end(),[](uint8_t value){return value!=0;});
    if(s->eye==0)if(auto path=getenv("DOME_XR_FIXTURE_REPORT")){
      std::ofstream capture(std::string(path)+".import-atlas-"+std::to_string(frame)+".ppm",std::ios::binary);capture<<"P6\n"<<s->width<<' '<<s->height<<"\n255\n";
      for(int y=int(s->height)-1;y>=0;--y)for(unsigned x=0;x<s->width;++x)for(int c=0;c<3;++c)capture.put(char(displayed(bytes[(size_t(y)*s->width+x)*4+c])));
    }
  }
  if(!editable_avatar_mode().empty()&&(frame==13||frame==27)){
    report["editable_avatar_images"][std::to_string(frame)][std::to_string(s->eye)]=std::count_if(bytes.begin(),bytes.end(),[](uint8_t v){return v!=0;});
    if(const auto *path=getenv("DOME_XR_FIXTURE_REPORT")){std::ofstream capture(std::string(path)+".editable-avatar-"+std::to_string(frame)+"-"+std::to_string(s->eye)+".ppm",std::ios::binary);capture<<"P6\n"<<s->width<<' '<<s->height<<"\n255\n";for(int y=int(s->height)-1;y>=0;--y)for(unsigned x=0;x<s->width;++x)for(int c=0;c<3;++c)capture.put(char(displayed(bytes[(size_t(y)*s->width+x)*4+c])));}
  }
  if(getenv("DOME_XR_FIXTURE_FILES") && frame==32){
    report["file_export_images"]["32"][std::to_string(s->eye)]=std::count_if(bytes.begin(),bytes.end(),[](uint8_t value){return value!=0;});
    if(auto path=getenv("DOME_XR_FIXTURE_REPORT")){
      std::ofstream capture(std::string(path)+".file-export-32-"+std::to_string(s->eye)+".ppm",std::ios::binary);capture<<"P6\n"<<s->width<<' '<<s->height<<"\n255\n";
      for(int y=int(s->height)-1;y>=0;--y)for(unsigned x=0;x<s->width;++x)for(int c=0;c<3;++c)capture.put(char(displayed(bytes[(size_t(y)*s->width+x)*4+c])));
    }
  }
  if(selection_fixture()&&(frame==24||frame==29||frame==40)){
    unsigned red=0,green=0,ghost=0,solid=0;
    for(size_t k=0;k<bytes.size();k+=4){
      if(bytes[k+3]>240)++solid;
      if(bytes[k+3]>240&&bytes[k]>150&&bytes[k+1]<100)++red;
      if(bytes[k+3]>240&&bytes[k+1]>150&&bytes[k]<100)++green;
      if(bytes[k+3]>20&&bytes[k+3]<80)++ghost;
    }
    report["selection_images"][std::to_string(frame)][std::to_string(s->eye)]={{"red_solid",red},{"green_solid",green},{"ghost",ghost},{"opaque",solid}};
    if(s->eye==0)if(auto path=getenv("DOME_XR_FIXTURE_REPORT")){
      std::ofstream capture(std::string(path)+".selection-"+std::to_string(frame)+".ppm",std::ios::binary);
      capture<<"P6\n"<<s->width<<' '<<s->height<<"\n255\n";
      for(int y=int(s->height)-1;y>=0;--y)for(unsigned x=0;x<s->width;++x)for(int c=0;c<3;++c)capture.put(char(displayed(bytes[(size_t(y)*s->width+x)*4+c])));
    }
  }
  int opaque = 0, blue = 0;
  for (size_t i = 0; i < bytes.size(); i += 4) {
    if (bytes[i + 3] > 0)
      ++opaque;
    if (displayed(bytes[i]) < 150 && displayed(bytes[i + 1]) > 130 && displayed(bytes[i + 2]) > 220)
      ++blue;
  }
  if (opaque > 100)
    count(s->eye ? "right_eye_nonblank" : "left_eye_nonblank");
  if (blue > 30) {
    count("palette_images");
    if(!editable_avatar_mode().empty()){
      if(frame==18||frame==19)report["editable_avatar_save_menu_seen"]=true;
      if(frame==22||frame==23)report["editable_avatar_cancel_root_seen"]=true;
      if(frame==27)report["editable_avatar_cancel_menu_seen"]=true;
    }
  }
  const auto tray_backing_pixel = [&](size_t at) {
    const int r = displayed(bytes[at]), g = displayed(bytes[at + 1]), b = displayed(bytes[at + 2]);
    return r >= 25 && r <= 31 && g >= 35 && g <= 41 && b >= 43 && b <= 49;
  };
  auto backing_pixels = [&](unsigned first_row = 0, unsigned end_row = 0) {
    if (!end_row) {
      first_row = s->height / 3;
      end_row = s->height * 2 / 3;
    }
    int backing = 0;
    for (unsigned row = first_row; row < end_row; ++row)
      for (unsigned col = s->width / 3; col < s->width * 2 / 3; ++col) {
        const auto at = (size_t(row) * s->width + col) * 4;
        if (tray_backing_pixel(at)) ++backing;
      }
    return backing;
  };
  if ((retopo_tools_fixture() || remesh_tray_fixture() || cut_tray_fixture() || bake_tray_fixture() ||
       skin_tray_fixture() || skin_cleanup_fixture() || rig_fit_tray_fixture() || detail_tray_fixture() || shape_weight_fixture() ||
       material_membership_fixture() || material_grid_fixture() || uv_handoff_fixture() || uv_remount_fixture() ||
       mounted_projection_fixture() ||
       expression_tray_fixture() ||
       avatar_tray_fixture() ||
       node_actions_fixture() || node_ungroup_fixture() || files_import_handoff_fixture() ||
       sculpt_tools_fixture() || paint_layer_handoff_fixture() || joint_nodes_fixture()) && s->eye == 0) {
    const auto tray_label_visible = [&](float u, float v) {
      const auto perspective = .69f * std::tan(.6f);
      const auto center = workspace_right_pointer() ? -.15f : .15f;
      const int cx = int(std::lround(s->width * .5f * (1 + (center + .032f + (u - .5f) * .402f) / perspective)));
      const int cy = int(std::lround(s->height * .5f * (1 + (1.52f - 1.6f + (.5f - v) * .402f) / perspective)));
      unsigned label = 0;
      for (int y = std::max(0, cy - 9); y <= std::min(int(s->height) - 1, cy + 10); ++y)
        for (int x = std::max(0, cx - 31); x <= std::min(int(s->width) - 1, cx + 31); ++x) {
          const auto at = (size_t(y) * s->width + x) * 4;
          if (displayed(bytes[at]) > 170 && displayed(bytes[at+1]) > 170 && displayed(bytes[at+2]) > 170) ++label;
        }
      return label >= 10 && backing_pixels() > 1000;
    };
    if (shape_weight_fixture() && frame == 62 && tray_label_visible(.13f, .416f))
      report["shape_weight_undo_ready"] = true;
    if (files_import_handoff_fixture() && frame == 54 && tray_label_visible(.864f, .733f))
      report["files_import_ready"] = true;
    if (shape_weight_fixture() && frame == 66 && tray_label_visible(.35f, .416f))
      report["shape_weight_redo_ready"] = true;
    if (sculpt_tools_fixture()) {
      if (frame == 11 && tray_label_visible(.125f, .075f))
        report["node_sculpt_shortcut_visible"] = true;
      if (frame == 15 && tray_label_visible(.18f, .375f) && tray_label_visible(.82f, .926f))
        report["node_sculpt_tools_ready"] = true;
      if (frame == 55 && tray_label_visible(.50f, .375f) && tray_label_visible(.82f, .926f))
        report["sculpt_mask_tools_restored"] = true;
    }
    if (paint_layer_handoff_fixture() && (frame == 23 || frame == 30) &&
        tray_label_visible(.50f, .621f) && tray_label_visible(.82f, .926f))
      report[frame == 23 ? "paint_layer_tools_remounted" : "paint_layer_next_ready"] = true;
    if (joint_nodes_fixture() && !joint_pose_apply_fixture() && frame == 54 &&
        tray_label_visible(.50f, .308f) && tray_label_visible(.82f, .926f))
      report["weight_tray_remounted"] = true;
    if (node_actions_fixture()) {
      if (frame == 57 && tray_label_visible(.74f, .78f))
        report["node_delete_review_preserved"] = true;
      if ((frame == 61 || frame == 69) && tray_label_visible(.13f, .664f) && tray_label_visible(.85f, .664f))
        report[frame == 61 ? "node_delete_published" : "node_delete_remounted"] = true;
      if (frame == 74 && tray_label_visible(.35f, .664f))
        report["node_delete_undone"] = true;
    }
    if (node_ungroup_fixture() && (frame == 34 || frame == 41) &&
        tray_label_visible(.13f, .664f) && tray_label_visible(.85f, .664f))
      report[frame == 34 ? "node_ungroup_published" : "node_ungroup_remounted"] = true;
    if (retopo_tools_fixture()) for (const auto &[step, u, v] : retopo_tray_gates) {
      if (frame == step && tray_label_visible(u, v)) {
        retopo_tray_ready = frame;
        report["retopo_tray_ready"][std::to_string(frame)] = true;
      }
    }
    if (node_remesh_fixture() && frame == 62 && tray_label_visible(.267f, .145f))
      report["node_remesh_result_ready"] = true;
    if (bake_tray_fixture() && frame == 54 && tray_label_visible(.864f, .82f) && tray_label_visible(.50f, .335f))
      report["bake_tray_remounted"] = true;
    if (((skin_tray_fixture() && frame == 45) || (skin_cleanup_fixture() && frame == 59)) &&
        tray_label_visible(.864f, .82f) && tray_label_visible(.645f, .075f))
      report["skin_tray_result_ready"] = true;
    if (rig_fit_tray_fixture() && frame == 52 && tray_label_visible(.74f, .775f) && tray_label_visible(.50f, .927f))
      report["rig_fit_tray_result_ready"] = true;
    // The Functions route reveals Scene nodes and Save project after Apply.
    // Wait with the trigger released before aiming at the result's Save tile.
    if (remesh_tray_fixture() && !node_remesh_fixture() && frame == 57 &&
        tray_label_visible(.26f, .40f) && tray_label_visible(.26f, .55f))
      report["remesh_tray_result_ready"] = true;
    if (layer_detail_fixture() && frame == 60 && tray_label_visible(.12f, .34f))
      report["layer_detail_result_ready"] = true;
    if (detail_tray_fixture() && !layer_detail_fixture() && frame == 74 &&
        tray_label_visible(.18f, .926f) && tray_label_visible(.82f, .926f))
      report["detail_tray_result_ready"] = true;
    if (material_membership_fixture()) {
      if (frame == 41 && tray_label_visible(.18f, .816f))
        report["material_membership_remounted"] = true;
      if (frame == 46 && tray_label_visible(.12f, .339f))
        report["material_membership_result_ready"] = true;
    }
    if ((uv_handoff_fixture() || uv_remount_fixture()) && frame == 41 && tray_label_visible(.58f, .317f))
      report["uv_handoff_ready"] = true;
    if (uv_remount_fixture() && frame == 34 && tray_label_visible(.58f, .317f))
      report["uv_before_close_ready"] = true;
    if (material_grid_fixture()) {
      if (frame == 46 && tray_label_visible(.13f, .416f) && tray_label_visible(.50f, .837f))
        report["material_grid_undo_ready"] = true;
      if (frame == 53 && tray_label_visible(.13f, .416f) && tray_label_visible(.50f, .837f))
        report["material_grid_remounted"] = true;
      if (frame == 57 && tray_label_visible(.35f, .416f))
        report["material_grid_redo_ready"] = true;
      if (frame == 61 && tray_label_visible(.85f, .416f) && tray_label_visible(.13f, .416f))
        report["material_grid_save_ready"] = true;
    }
    if (mounted_projection_fixture() && frame == 66 && tray_label_visible(.18f, .929f) &&
        tray_label_visible(.13f, .416f))
      report["mounted_projection_result_ready"] = true;
    if (expression_tray_fixture() && frame == 90 && tray_label_visible(.13f, .416f) &&
        tray_label_visible(.87f, .339f))
      report["expression_apply_remounted"] = true;
    if (avatar_tray_fixture() && frame == 41 && tray_label_visible(.645f, .075f) &&
        tray_label_visible(.865f, .820f))
      report["avatar_apply_remounted"] = true;
    if (cut_tray_fixture()) {
      if (frame == 20 && tray_label_visible(.82f, .375f)) report["cut_tray_source_ready"] = true;
      if (frame == 30 && tray_label_visible(.82f, .620f)) report["cut_tray_preview_ready"] = true;
      if (!node_cut_fixture() && frame == 39 && tray_label_visible(.50f, .694f))
        report["cut_tray_history_initial_ready"] = true;
      if (!node_cut_fixture() && frame == 43 && tray_label_visible(.18f, .694f))
        report["cut_tray_history_placed_ready"] = true;
      // Wait for either the shell card or the ordinary Functions save control.
      if (frame == 60 && (node_cut_fixture() ? tray_label_visible(.587f, .145f) : tray_label_visible(.26f, .55f)))
        report["cut_tray_result_ready"] = true;
    }
  }
  const bool workspace_capture = mounted_projection_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 24 || frame == 33 ||
        frame == 37 || frame == 44 || frame == 46 || frame == 51 || frame == 60 || frame == 64 || frame == 66 ||
        frame == 71 || frame == 76 || frame == 85
      : projection_tray_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 22 || frame == 25 ||
        frame == 36 || frame == 41 || frame == 46 || frame == 69
      : node_navigation_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 20 || frame == 24 || frame == 26 ||
        frame == 31 || frame == 34 || frame == 36 || frame == 39 || frame == 44 || frame == 47 || frame == 50 ||
        frame == 51 || frame == 54 || frame == 59 || frame == 79 || frame == 93 || frame == 106
      : node_values_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 24 || frame == 30 || frame == 41 ||
        frame == 45 || frame == 48 || frame == 51 || frame == 55 || frame == 58 ||
        frame == 62 || frame == 66 || frame == 71 || frame == 76 || frame == 82
      : node_drag_fixture()
      ? frame == 6 || frame == 13 || frame == 19 || frame == 22 || frame == 30 ||
        frame == 33 || frame == 39 || frame == 41 || frame == 51
      : uv_tools_fixture()
      ? frame == 6 || frame == 9 || frame == 13 || frame == 18 || frame == 20 || frame == 41 ||
        frame == 44 || frame == 47 || frame == 51 || frame == 54 ||
        ((uv_handoff_fixture() || uv_remount_fixture()) && frame == 37)
      : texture_set_tray_fixture()
      ? frame == 6 || frame == 9 || frame == 13 || frame == 18 || frame == 20 ||
        frame == 31 || frame == 36 || frame == 41 || frame == 46
      : history_branches_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 20 || frame == 23 ||
        frame == 34 || frame == 38 || frame == 40 || frame == 43 || frame == 48 ||
        frame == 57 || frame == 60 || frame == 65
      : history_selection_fixture()
      ? frame == 6 || frame == 13 || frame == 22 || frame == 25 || frame == 48 ||
        frame == 65 || frame == 67 || frame == 73 || frame == 80 || frame == 86 || frame == 96 ||
        frame == 101 || frame == 106 || frame == 111 || frame == 114 || frame == 118 || frame == 123 ||
        frame == 128 || frame == 132 || frame == 135 || frame == 143 || frame == 148 || frame == 151 || frame == 159
      : selection_drawer_fixture()
      ? frame == 6 || frame == 11 || frame == 13 || frame == 18 || frame == 22 || frame == 25 ||
        frame == 29 || frame == 32 || frame == 34 || frame == 38 || frame == 40 || frame == 44 ||
        frame == 47 || frame == 51 || frame == 54 || frame == 57 || frame == 60 || frame == 62 ||
        frame == 66 || frame == 69
      : selection_inspect_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 23 || frame == 29 || frame == 33 ||
        frame == 37 || frame == 43 || frame == 48 || frame == 53 || frame == 58
      : readonly_nodes_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 22 || frame == 29 || frame == 34 ||
        frame == 38 || frame == 47 || frame == 52 || frame == 57 || frame == 64 || frame == 69
      : layer_nodes_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 20 || frame == 24 || frame == 29 ||
        frame == 37 || frame == 41 || frame == 51 || frame == 55 || frame == 58 ||
        frame == 62 || frame == 75 || frame == 81 || frame == 90 || frame == 99 || frame == 107
      : layer_opacity_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 24 || frame == 29 ||
        frame == 38 || frame == 46 || frame == 58 || frame == 65 || frame == 73
      : shape_nodes_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 20 || frame == 24 ||
        frame == 29 || frame == 32 || frame == 38 || frame == 41 || frame == 48 || frame == 51 ||
        frame == 57 || frame == 64 || frame == 66 || frame == 69 || frame == 74 ||
        frame == 92 || frame == 97 || frame == 108 || frame == 117
      : shape_weight_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 20 || frame == 26 || frame == 34 || frame == 39 ||
        frame == 47 || frame == 57 || frame == 62 || frame == 66 || frame == 71 || frame == 75
      : joint_nodes_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 20 || frame == 24 || frame == 29 ||
        frame == 32 || frame == 38 || frame == 41 || frame == 54 || frame == 66 ||
        frame == 74 || frame == 79 || frame == 85 || frame == 88 || frame == 95 ||
        frame == 104 || frame == 106 || frame == 109 || frame == 110 || frame == 122 || frame == 128 ||
        (!joint_pose_apply_fixture() && (frame == 45 || frame == 62)) ||
        (joint_pose_apply_fixture() && (frame == 114 || frame == 117 || frame == 121))
      : material_nodes_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 20 || frame == 24 || frame == 29 ||
        frame == 33 || frame == 37 || frame == 40 || frame == 50 || frame == 53 ||
        (material_grid_fixture() && (frame == 46 || frame == 57 || frame == 61))
      : material_membership_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 20 || frame == 24 ||
        frame == 30 || frame == 33 || frame == 37 || frame == 41 || frame == 46 ||
        frame == 53 || frame == 57 || frame == 64
      : bake_tray_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 20 || frame == 24 || frame == 29 ||
        frame == 32 || frame == 37 || frame == 40 || frame == 46 || frame == 52 || frame == 54
      : node_remesh_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 20 || frame == 24 || frame == 29 || frame == 33 ||
        frame == 62 || frame == 65 || frame == 67 || frame == 69 || frame == 74 || frame == 82
      : remesh_tray_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 20 || frame == 24 ||
        frame == 29 || frame == 33 || frame == 64 || frame == 67 || frame == 71
      : node_cut_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 24 || frame == 29 || frame == 34 ||
        frame == 60 || frame == 65 || frame == 69 || frame == 73 || frame == 81
      : cut_tray_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 24 || frame == 29 ||
        frame == 34 || frame == 36 || frame == 39 || frame == 43 || frame == 53 ||
        frame == 60 || frame == 73 || frame == 81
      : layer_detail_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 23 || frame == 34 || frame == 38 ||
        frame == 44 || frame == 47 || frame == 50 || frame == 55 || frame == 60 || frame == 65 || frame == 69 || frame == 81
      : detail_tray_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 23 || frame == 34 ||
        frame == 38 || frame == 44 || frame == 47 || frame == 50 || frame == 55 || frame == 75 ||
        frame == 81 || frame == 85 || frame == 87
      : recovery_tray_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 25 || frame == 31 || frame == 36 ||
        frame == 41 || frame == 45 || frame == 50 || frame == 54 || frame == 59 || frame == 69 ||
        frame == 74 || frame == 78 || frame == 82 || frame == 89
      : project_tray_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 22 || frame == 29 || frame == 31 ||
        frame == 36 || frame == 41 || frame == 45 || frame == 59 || frame == 64 ||
        frame == 67 || frame == 71 || frame == 81 ||
        frame == 99 || frame == 101 || frame == 107 || frame == 121 ||
        frame == 138 || frame == 151 || frame == 156 || frame == 160 || frame == 166 ||
        frame == 174 || frame == 180 || frame == 187 || frame == 194 || frame == 202 ||
        frame == 218 || frame == 222 || frame == 227 || frame == 232 || frame == 242 || frame == 247
      : project_save_as_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 23 || frame == 33 ||
        frame == 45 || frame == 48 || frame == 52 || frame == 57 || frame == 64 || frame == 71
      : skin_tray_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 20 || frame == 23 || frame == 29 ||
        frame == 31 || frame == 34 || frame == 45 || frame == 55
      : skin_cleanup_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 22 || frame == 24 || frame == 26 || frame == 32 ||
        frame == 43 || frame == 48 || frame == 59 || frame == 67
      : rig_fit_tray_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 20 || frame == 24 || frame == 31 ||
        frame == 37 || frame == 40 || frame == 46 || frame == 52 || frame == 59
      : files_tray_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 23 || frame == 26 || frame == 32 ||
        frame == 45 || frame == 50 || frame == 53 || frame == 58 || frame == 64 || frame == 69 ||
        frame == 76 || frame == 80 || frame == 86 || frame == 93
      : files_import_handoff_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 23 || frame == 26 || frame == 32 ||
        frame == 34 || frame == 37 || frame == 43 || frame == 47 || frame == 54 ||
        frame == 59 || frame == 62 || frame == 67 || frame == 71 || frame == 74 || frame == 81
      : avatar_tray_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 23 || frame == 30 || frame == 36 ||
        frame == 41 || frame == 47 || frame == 52 || frame == 58 || frame == 65 || frame == 75
      : expression_tray_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 23 || frame == 26 || frame == 30 ||
        frame == 39 || frame == 45 || frame == 51 || frame == 55 || frame == 61 || frame == 73 ||
        frame == 79 || frame == 85 || frame == 90 || frame == 94 || frame == 97 || frame == 101 ||
        frame == 106 || frame == 110 || frame == 115
      : creator_tray_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 20 || frame == 24 || frame == 29 ||
        frame == 31 || frame == 36 || frame == 37 || frame == 43 || frame == 62 || frame == 66 ||
        frame == 69 || frame == 72 || frame == 76 || frame == 81
      : add_sculpt_fixture()
      ? frame == 6 || frame == 13 || frame == 20 || frame == 25 || frame == 26 || frame == 30 ||
        frame == 32 || frame == 37 || frame == 41 || frame == 50 || frame == 55 || frame == 59 ||
        frame == 64 || frame == 67 || frame == 71 || frame == 76
      : node_actions_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 22 || frame == 25 || frame == 30 ||
        frame == 34 || frame == 37 || frame == 45 || frame == 53 || frame == 57 || frame == 66 ||
        frame == 69 || frame == 74 || frame == 81
      : node_ungroup_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 22 || frame == 25 || frame == 30 ||
        frame == 37 || frame == 41 || frame == 44 || frame == 47 || frame == 52 || frame == 55
      : node_names_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 22 || frame == 30 || frame == 34 ||
        frame == 39 || frame == 44 || frame == 51 || frame == 55 || frame == 71 || frame == 79 || frame == 86
      : node_selection_fixture()
      ? frame == 6 || frame == 13 || frame == 17 || frame == 18 || frame == 22 || frame == 25 || frame == 32 ||
        frame == 38 || frame == 46 || frame == 51 || frame == 55 || frame == 60 || frame == 66 ||
        frame == 69 || frame == 75
      : node_batch_actions_fixture()
      ? frame == 6 || frame == 13 || frame == 18 || frame == 22 || frame == 25 || frame == 32 ||
        frame == 38 || frame == 53 || frame == 62 || frame == 67
      : polygon_tools_fixture()
      ? frame == 6 || frame == 9 || frame == 13 || frame == 16 || frame == 18 || frame == 23 || frame == 25 || frame == 29 ||
        frame == 31 || frame == 33 || frame == 37 || frame == 39 ||
        frame == 43 || frame == 46 || frame == 51 || frame == 55 || frame == 59 || frame == 62 || frame == 65
      : retopo_tools_fixture()
      ? frame == 6 || frame == 9 || frame == 13 || frame == 17 || frame == 22 || frame == 25 || frame == 29 ||
        frame == 34 || frame == 38 || frame == 41 || frame == 44 ||
        frame == 46 || frame == 47 || frame == 50 || frame == 58 || frame == 61 || frame == 65 || frame == 68 || frame == 73
      : sculpt_tools_fixture()
      ? frame == 6 || frame == 9 || frame == 11 || frame == 15 || frame == 19 || frame == 24 || frame == 29 ||
        frame == 36 || frame == 38 || frame == 45 || frame == 50 || frame == 55 || frame == 59 || frame == 62 || frame == 68
      : brush_sliders_fixture()
      ? frame == 6 || frame == 9 || frame == 13 || frame == 17 || frame == 20 || frame == 24 ||
        frame == 26 || frame == 32 || frame == 36 || frame == 38 || frame == 41 || frame == 45
      : paint_tools_fixture()
      ? frame == 6 || frame == 9 || frame == 13 || frame == 17 || frame == 18 || frame == 29 || frame == 30 || frame == 32 || frame == 34 ||
        frame == 37 || frame == 40 || frame == 48 || frame == 51 || frame == 53 || frame == 57 ||
        frame == 61 || frame == 64 || frame == 68 || frame == 71 || frame == 73 || frame == 76 ||
        frame == 86 || frame == 89 || frame == 97 || frame == 101 || frame == 116 || frame == 122
      : paint_layer_handoff_fixture()
      ? frame == 6 || frame == 11 || frame == 15 || frame == 17 || frame == 23 || frame == 30 ||
        frame == 36 || frame == 39 || frame == 41 || frame == 44 || frame == 48 || frame == 53
      : nodes_fixture()
      ? frame == 6 || frame == 13 || frame == 20 || frame == 31 || frame == 34 || frame == 38 ||
        frame == 41 || frame == 45 || frame == 48 || frame == 55 || frame == 59 || frame == 65 || frame == 75
      : frame == 6 || frame == 12 || frame == 20 || frame == 30 || frame == 38 || frame == 46;
  if (workspace_fixture() && workspace_capture) {
    uint64_t hash = 14695981039346656037ull;
    for (const auto byte : bytes) hash = (hash ^ byte) * 1099511628211ull;
    auto &image = report["workspace_images"][std::to_string(frame)][std::to_string(s->eye)];
    image = {{"hash", hash}, {"backing_pixels", backing_pixels()}};
    if (((uv_handoff_fixture() || uv_remount_fixture()) && (frame == 13 || frame == 37 || frame == 41)) ||
        (add_sculpt_fixture() && (frame == 25 || frame == 41)) ||
        (node_actions_fixture() && (frame == 57 || frame == 69)) ||
        (node_ungroup_fixture() && (frame == 30 || frame == 41)) ||
        (material_membership_fixture() && (frame == 33 || frame == 41)) ||
        (material_grid_fixture() && (frame == 46 || frame == 53)) ||
        (projection_tray_fixture() && (frame == 18 || frame == 25)) ||
        (mounted_projection_fixture() && (frame == 51 || frame == 64 || frame == 66)) ||
        (node_values_fixture() && (frame == 48 || frame == 55 || frame == 58)) ||
        (node_names_fixture() && (frame == 30 || frame == 39 || frame == 44)) ||
        (selection_inspect_fixture() && (frame == 33 || frame == 43 || frame == 48)) ||
        (history_selection_fixture() && (frame == 114 || frame == 123 || frame == 128)) ||
        (project_tray_fixture() && (frame == 218 || frame == 227 || frame == 232)) ||
        (recovery_tray_fixture() && (frame == 36 || frame == 50 || frame == 54)) ||
        (files_tray_fixture() && (frame == 50 || frame == 58 || frame == 64)) ||
        (expression_tray_fixture() && (frame == 79 || frame == 90)) ||
        (avatar_tray_fixture() && (frame == 18 || frame == 41)) ||
        (sculpt_tools_fixture() && (frame == 45 || frame == 55 || frame == 68)) ||
        (paint_layer_handoff_fixture() && (frame == 11 || frame == 23)) ||
        (shape_nodes_fixture() && (frame == 29 || frame == 41 || frame == 51)) ||
        (joint_nodes_fixture() && !joint_pose_apply_fixture() && (frame == 38 || frame == 54 || frame == 62)) ||
        (files_import_handoff_fixture() && (frame == 32 || frame == 47))) {
      int64_t column_sum = 0;
      size_t count = 0;
      for (unsigned y = s->height / 3; y < s->height * 2 / 3; ++y)
        for (unsigned x = 0; x < s->width; ++x)
          if (tray_backing_pixel((size_t(y) * s->width + x) * 4)) {
            column_sum += int(x) - int(s->width / 2);
            ++count;
          }
      image["tray_center_offset"] = count ? double(column_sum) / count : 0;
    }
    const bool captures_joint_heading = joint_nodes_fixture() && (frame == 74 || frame == 88 || frame == 95);
    if ((shape_nodes_fixture() && (frame == 108 || frame == 117)) || captures_joint_heading) {
      // Capture the panel heading above the cards, clear of the pointer.
      const auto perspective = .69f * std::tan(.6f);
      const float eye = s->eye ? -.032f : .032f;
      const auto x = [&](float u) { return int(s->width * .5f * (1 + (.15f + eye + (u - .5f) * .402f) / perspective)); };
      const auto y = [&](float v) { return int(s->height * .5f * (1 + (-.08f + (.5f - v) * .402f) / perspective)); };
      uint64_t heading = 14695981039346656037ull;
      size_t glyph_pixels = 0;
      for (int row = y(.37f); row < y(.327f); ++row)
        for (int col = x(.04f); col < x(.96f); ++col) {
          const auto at = (size_t(row) * s->width + col) * 4;
          const bool bright = displayed(bytes[at]) > 200 && displayed(bytes[at + 1]) > 200 && displayed(bytes[at + 2]) > 200;
          glyph_pixels += bright;
          heading = (heading ^ bright) * 1099511628211ull;
        }
      image[captures_joint_heading ? "joint_heading" : "history_heading"] = heading;
      image[captures_joint_heading ? "joint_heading_pixels" : "history_heading_pixels"] = glyph_pixels;
      if (captures_joint_heading) {
        // The Hand card is the only child in this branch and occupies the first slot.
        unsigned accent = 0;
        for (int row = y(.516f); row < y(.48f); ++row)
          for (int col = x(.066f); col < x(.088f); ++col) {
            const auto at = (size_t(row) * s->width + col) * 4;
            if (displayed(bytes[at]) < 150 && displayed(bytes[at + 1]) > 130 && displayed(bytes[at + 2]) > 220)
              ++accent;
          }
        image["joint_child_accent_pixels"] = accent;
      }
    }
    const bool captures_history_target = history_branches_fixture() && frame == 23;
    const bool captures_live_selection = history_selection_fixture() && frame == 48;
    if (captures_history_target || captures_live_selection) {
      // Sample the object name or the selection count below the title and Saved badge.
      const auto perspective = .69f * std::tan(.6f);
      const float eye = s->eye ? -.032f : .032f;
      const auto x = [&](float u) { return int(s->width * .5f * (1 + (.15f + eye + (u - .5f) * .402f) / perspective)); };
      const auto y = [&](float v) { return int(s->height * .5f * (1 + (-.08f + (.5f - v) * .402f) / perspective)); };
      const auto ink_threshold = captures_live_selection ? 200 : 170;
      unsigned foreground = 0;
      for (int row = y(.731f); row < y(.708f); ++row)
        for (int col = x(captures_live_selection ? .225f : .046f); col < x(captures_live_selection ? .315f : .195f); ++col) {
          const auto at = (size_t(row) * s->width + col) * 4;
          if (displayed(bytes[at]) > ink_threshold && displayed(bytes[at + 1]) > ink_threshold &&
              displayed(bytes[at + 2]) > ink_threshold)
            ++foreground;
        }
      image[captures_live_selection ? "history_selection_pixels" : "history_target_pixels"] = foreground;
    }
    if (history_selection_fixture() &&
        (frame == 96 || frame == 101 || frame == 106 || frame == 111 || frame == 132)) {
      // The restored active copy is the last row of the second hierarchy page.
      const auto perspective = .69f * std::tan(.6f);
      const float eye = s->eye ? -.032f : .032f;
      const auto x = [&](float u) { return int(s->width * .5f * (1 + (.15f + eye + (u - .5f) * .402f) / perspective)); };
      const auto y = [&](float v) { return int(s->height * .5f * (1 + (-.08f + (.5f - v) * .402f) / perspective)); };
      unsigned marker = 0;
      for (int row = y(.862f); row < y(.827f); ++row)
        for (int col = x(.036f); col < x(.044f); ++col) {
          const auto at = (size_t(row) * s->width + col) * 4;
          if (displayed(bytes[at]) > 200 && displayed(bytes[at + 1]) > 200 && displayed(bytes[at + 2]) > 200) ++marker;
        }
      image["active_selection_marker_pixels"] = marker;
    }
    const bool captured_shape_arm = shape_nodes_fixture() && (frame == 92 || frame == 97);
    const bool captured_paint_toggle = paint_tools_fixture() && (frame == 9 || frame == 17 || frame == 73 ||
        frame == 89 || frame == 97 || frame == 101 || frame == 116 || frame == 122);
    const bool captured_paint_arm = captured_paint_toggle ||
        (paint_tools_fixture() && (frame == 53 || frame == 57 || frame == 61 || frame == 71));
    if (captured_shape_arm || captured_paint_arm) {
      // Sample the accent fill away from labels and the pointing ray.
      const auto perspective = .69f * std::tan(.6f);
      const float eye = s->eye ? -.032f : .032f;
      const auto accent_fill = [&](float u, float v) {
        const int y = int(std::lround(s->height * .5f * (1 + (-.08f + (.5f - v) * .402f) / perspective)));
        const int x = int(std::lround(s->width * .5f * (1 + (.15f + eye + (u - .5f) * .402f) / perspective)));
        unsigned accent = 0;
        for (int row = y - 5; row <= y + 5; ++row)
          for (int col = x - 5; col <= x + 5; ++col) {
            const auto at = (size_t(row) * s->width + col) * 4;
            if (displayed(bytes[at]) < 150 && displayed(bytes[at + 1]) > 130 && displayed(bytes[at + 2]) > 220)
              ++accent;
          }
        return accent > 60;
      };
      if (captured_shape_arm) {
        image["shape_with_tray_accent"] = accent_fill(.18f, .902f);
      } else if (captured_paint_toggle) {
        image["paint_with_tray_accent"] = accent_fill(.18f, .902f);
      } else if (frame == 71) {
        image["material_card_accent"] = accent_fill(.18f, .465f);
      } else {
        for (float u : {.18f, .50f}) image["layer_card_accent"].push_back(accent_fill(u, .465f));
      }
    }
    if (node_navigation_fixture() && (frame == 34 || frame == 39 || frame == 47 || frame == 50)) {
      uint64_t columns = 0, pixels = 0;
      for (unsigned row = s->height / 3; row < s->height * 2 / 3; ++row)
        for (unsigned col = 0; col < s->width; ++col)
          if (tray_backing_pixel((size_t(row) * s->width + col) * 4)) {
            columns += col;
            ++pixels;
          }
      if (pixels) image["panel_center_x"] = double(columns) / pixels;
    }
    if (node_navigation_fixture() && (frame == 51 || frame == 54 || frame == 79 || frame == 93 || frame == 106)) {
      // Body is third in the full graph, first in Delivery and second in Body parts.
      const auto u = frame <= 54 ? .75f : frame == 93 ? .40f : .07f;
      const auto perspective = .69f * std::tan(.6f);
      const float eye = s->eye ? -.032f : .032f;
      const int x = int(s->width * .5f * (1 + (.15f + eye + (u - .5f) * .402f) / perspective));
      const int y = int(s->height * .5f * (1 + (-.08f + (.5f - .382f) * .402f) / perspective));
      unsigned accent = 0;
      for (int row = y - 5; row <= y + 5; ++row)
        for (int col = x - 5; col <= x + 5; ++col) {
          const auto at = (size_t(row) * s->width + col) * 4;
          if (displayed(bytes[at]) < 150 && displayed(bytes[at + 1]) > 130 && displayed(bytes[at + 2]) > 220)
            ++accent;
        }
      image["body_card_accent"] = accent > 60;
    }
    if ((node_remesh_fixture() && (frame == 62 || frame == 82)) ||
        (shape_nodes_fixture() && (frame == 24 || frame == 48)) ||
        (joint_nodes_fixture() && (frame == 24 || frame == 54 || frame == 66 || frame == 122)) ||
        (polygon_tools_fixture() && (frame == 13 || frame == 51)) ||
        (uv_tools_fixture() && (frame == 13 || frame == 18 || frame == 41))) {
      // Sample the projected graph cards above the document status row.
      image["node_cards_backing_pixels"] = backing_pixels(s->height * 37 / 100, s->height / 2);
    }
    if (expression_tray_fixture() && (frame == 55 || frame == 94)) {
      // The Shape keys cards are below the document controls and status row.
      image["object_cards_backing_pixels"] = backing_pixels(s->height * 35 / 100, s->height * 43 / 100);
    }
    if ((nodes_fixture() && (frame == 48 || frame == 55 || frame == 59)) ||
        (node_drag_fixture() && (frame == 13 || frame == 19 || frame == 22 || frame == 30 ||
                                 frame == 33 || frame == 39 || frame == 41)) ||
        (node_values_fixture() && (frame == 41 || frame == 45 || frame == 48 || frame == 62 || frame == 71 || frame == 76)) ||
        (layer_opacity_fixture() && (frame == 29 || frame == 38 || frame == 46 || frame == 58 || frame == 65)) ||
        (shape_weight_fixture() && (frame == 26 || frame == 34 || frame == 39 || frame == 47 ||
                                    frame == 57 || frame == 66 || frame == 71))) {
      uint64_t body_mask = 14695981039346656037ull;
      unsigned body_pixels = 0;
      uint64_t body_x = 0, body_y = 0;
      const bool numeric_preview = node_values_fixture();
      // The unlit red body is the only red object. Its silhouette tests
      // the authored viewport separately from the visible History labels.
      for (size_t i = 0; i < bytes.size(); i += 4) {
        // The bottom of the shape stays clear of the pointing ray in both eyes.
        if (shape_weight_fixture() && (i / 4) / s->width >= s->height * 38 / 100) break;
        const bool red = displayed(bytes[i]) > 160 && displayed(bytes[i + 1]) < 110 &&
                         displayed(bytes[i + 2]) < 110;
        body_mask = (body_mask ^ red) * 1099511628211ull;
        body_pixels += red;
        if (red && numeric_preview) {
          body_x += (i / 4) % s->width;
          body_y += (i / 4) / s->width;
        }
      }
      const auto key = shape_weight_fixture() ? "shape_weight_body" : layer_opacity_fixture() ? "sculpt_opacity_body"
          : node_drag_fixture() ? "node_drag_body" : numeric_preview ? "node_values_body" : "history_body";
      auto &body = report[key][std::to_string(frame)][std::to_string(s->eye)];
      body = {{"mask", body_mask}, {"pixels", body_pixels}};
      if (shape_weight_fixture() && (frame == 66 || frame == 71)) {
        const auto expected = frame == 66 ? "26" : "47";
        const auto &poses = report[key];
        if (poses.contains(expected) && poses.at(std::to_string(frame)) == poses.at(expected))
          report[frame == 66 ? "shape_weight_undone" : "shape_weight_redone"] = true;
      }
      if (numeric_preview && body_pixels) {
        body["x"] = double(body_x) / body_pixels;
        body["y"] = double(body_y) / body_pixels;
      }
    }
    const bool capture_nodes = nodes_fixture() && (frame == 41 || frame == 48);
    const bool capture_tools = (sculpt_tools_fixture() && frame == 18) ||
        (mounted_projection_fixture() && (frame == 44 || frame == 46 || frame == 51 ||
                                           (frame == 66 && report.value("mounted_projection_result_ready", false)) ||
                                           frame == 71 || frame == 76 || frame == 85)) ||
        (brush_sliders_fixture() && (frame == 13 || frame == 17 || frame == 24 || frame == 32)) ||
        (paint_tools_fixture() && (frame == 30 || frame == 32 || frame == 53 || frame == 57 ||
                                   frame == 61 || frame == 71 || frame == 76)) ||
        (polygon_tools_fixture() && (frame == 13 || frame == 16 || frame == 29 || frame == 31)) ||
        (retopo_tools_fixture() && (frame == 38 || frame == 41 || frame == 44 || frame == 47 || frame == 50)) ||
        (texture_set_tray_fixture() && (frame == 20 || frame == 31)) ||
        (history_branches_fixture() && (frame == 23 || frame == 40 || frame == 43)) ||
        (history_selection_fixture() && (frame == 48 || frame == 65 || frame == 67 || frame == 80 ||
                                         frame == 96 || frame == 101 || frame == 106 || frame == 114 ||
                                         frame == 128 || frame == 135 || frame == 151)) ||
        (selection_drawer_fixture() && (frame == 13 || frame == 29 || frame == 32 || frame == 47 || frame == 51)) ||
        (selection_inspect_fixture() && (frame == 18 || frame == 29 || frame == 33 || frame == 48 || frame == 53)) ||
        (readonly_nodes_fixture() && (frame == 29 || frame == 38 || frame == 47 || frame == 52 || frame == 64)) ||
        (layer_nodes_fixture() && (frame == 29 || frame == 51)) ||
        (shape_nodes_fixture() && (frame == 24 || frame == 29 || frame == 32 || frame == 38 ||
                                   frame == 48 || frame == 57 || frame == 66 || frame == 69 || frame == 108 || frame == 117)) ||
        (shape_weight_fixture() && (frame == 34 || frame == 47 || frame == 57)) ||
        (expression_tray_fixture() && (frame == 45 || frame == 55 || frame == 90)) ||
        (joint_nodes_fixture() && (frame == 32 || frame == 38 || frame == 41 || frame == 54 || frame == 66 ||
                                   frame == 85 || frame == 104 || frame == 106 || frame == 109 || frame == 122)) ||
        (material_nodes_fixture() && (frame == 24 || frame == 29 || frame == 37)) ||
        (material_membership_fixture() && (frame == 30 || frame == 33 || frame == 41 || frame == 46 ||
                                           frame == 53 || frame == 57 || frame == 64)) ||
        (creator_tray_fixture() && (frame == 18 || frame == 29 || frame == 31 || frame == 37 ||
                                    frame == 66 || frame == 69 || frame == 76)) ||
        (add_sculpt_fixture() && (frame == 26 || frame == 30 || frame == 41 || frame == 55 || frame == 71)) ||
        (files_import_handoff_fixture() && (frame == 34 || frame == 37 || frame == 47 || frame == 59)) ||
        (node_actions_fixture() && (frame == 18 || frame == 30 || frame == 37 || frame == 53 || frame == 69)) ||
        (node_ungroup_fixture() && (frame == 25 || frame == 41)) ||
        (node_names_fixture() && (frame == 18 || frame == 30 || frame == 44 || frame == 71 || frame == 79)) ||
        (node_selection_fixture() && (frame == 17 || frame == 18 || frame == 22 || frame == 25 || frame == 55)) ||
        (remesh_tray_fixture() && (frame == 20 || frame == 24 || frame == 64 || frame == 71)) ||
        (cut_tray_fixture() && (frame == 24 || frame == 29 || frame == 81)) ||
        (cut_tray_fixture() && !node_cut_fixture() && (frame == 36 || frame == 39 || frame == 43)) ||
        (detail_tray_fixture() && (frame == 23 || frame == 38 || frame == 47 || frame == 50 || frame == 81)) ||
        (recovery_tray_fixture() && (frame == 31 || frame == 41 || frame == 59)) ||
        (project_tray_fixture() && (frame == 13 || frame == 22 || frame == 36 || frame == 41 || frame == 59 ||
                                    frame == 202 || frame == 218 || frame == 232 || frame == 242)) ||
        (node_batch_actions_fixture() && (frame == 25 || frame == 53 || frame == 62)) ||
        (bake_tray_fixture() && (frame == 24 || frame == 37 || frame == 40 || frame == 52)) ||
        (skin_tray_fixture() && (frame == 31 || frame == 34)) ||
        (rig_fit_tray_fixture() && (frame == 37 || frame == 40));
    if (capture_nodes || capture_tools) {
      if (const auto *path = getenv("DOME_XR_FIXTURE_REPORT")) {
        std::ofstream capture(std::string(path) + (capture_nodes ? ".nodes-" : ".tools-") +
            std::to_string(frame) + "-" + std::to_string(s->eye) + ".ppm", std::ios::binary);
        capture << "P6\n" << s->width << ' ' << s->height << "\n255\n";
        for (int y = int(s->height) - 1; y >= 0; --y)
          for (unsigned x = 0; x < s->width; ++x)
            for (int c = 0; c < 3; ++c) capture.put(char(displayed(bytes[(size_t(y)*s->width + x)*4 + c])));
      }
    }
  }
  if (!attachment_mode().empty() && (frame == 34 || frame == 46 || frame == 58)) {
    const auto step = std::to_string(frame), eye = std::to_string(s->eye);
    report["attachment_palette_pixels"][step][eye] = backing_pixels();
    if (const auto *path = getenv("DOME_XR_FIXTURE_REPORT")) {
      std::ofstream capture(std::string(path) + ".attachment-" + step + "-" + eye + ".ppm", std::ios::binary);
      capture << "P6\n" << s->width << ' ' << s->height << "\n255\n";
      for (int y = int(s->height) - 1; y >= 0; --y)
        for (unsigned x = 0; x < s->width; ++x)
          for (int c = 0; c < 3; ++c)
            capture.put(char(displayed(bytes[(size_t(y) * s->width + x) * 4 + c])));
    }
  }
  if (voxel_mode() == "undo" && s->eye == 0 && (frame == 43 || frame == 45)) {
    // The selected tile uses the palette accent only when the command is
    // enabled. The fixture observes Clay when the root opens, then Undo.
    // The sample covers the right grip positions used to open the panel.
    const bool opening = frame == 43;
    constexpr float pi = 3.14159265358979323846f;
    const float angle = opening ? 0.f : 4.f * pi / 6.f;
    const float cell_x = .0375f + .6f / 640.f * 220.f * std::cos(angle) + .032f;
    const float cell_y = 1.56f + .6f / 640.f * (220.f * std::sin(angle) + 12.f) - 1.6f;
    const float perspective = .66f * std::tan(.6f);
    const int x = int(std::lround(s->width * .5f * (1 + cell_x / perspective)));
    const int y = int(std::lround(s->height * .5f * (1 + cell_y / perspective)));
    int accent = 0;
    for (int row = std::max(0, y - 5); row <= std::min(int(s->height) - 1, y + 5); ++row)
      for (int col = std::max(0, x - 12); col <= std::min(int(s->width) - 1, x + 12); ++col) {
        const auto at = (size_t(row) * s->width + col) * 4;
        if (displayed(bytes[at]) < 150 && displayed(bytes[at+1]) > 130 &&
            displayed(bytes[at+2]) > 220) ++accent;
      }
    const char *pixels = opening ? "voxel_open_pixels" : "voxel_undo_pixels";
    report[pixels] = std::max(report.value(pixels, 0), accent);
    if (!opening) {
      // Publishing the remesh can close a menu that opened while it was
      // pending. Inspect the central backing panel even with Undo disabled.
      const int backing = backing_pixels();
      voxel_menu_visible = backing > 1000;
      report["voxel_menu_pixels"] = backing;
    }
    if (accent > 30 && (opening || voxel_menu_visible)) {
      (opening ? voxel_menu_seen : voxel_undo_seen) = true;
      report[opening ? "voxel_menu_seen" : "voxel_undo_seen"] = true;
    }
  }
  if (getenv("DOME_XR_FIXTURE_SCENE") && s->eye == 0 && (frame == 17 || frame == 21)) {
    // The new object can publish after the next menu click was submitted.
    // Observe the real Materials highlight, then the three RGB tracks, with
    // a stationary right grip shared by the retry and the slider rays.
    const float perspective = .66f * std::tan(.6f);
    auto sample = [&](int px, int py, int radius, auto pixel) {
      const float world_x = .015f + .032f + .6f * (px / 640.f - .5f);
      const float world_y = 1.56f - 1.6f + .6f * (.5f - py / 640.f);
      const int x = int(std::lround(s->width * .5f * (1 + world_x / perspective)));
      const int y = int(std::lround(s->height * .5f * (1 + world_y / perspective)));
      int found = 0;
      for (int row = std::max(0, y - 2); row <= std::min(int(s->height) - 1, y + 2); ++row)
        for (int col = std::max(0, x - radius); col <= std::min(int(s->width) - 1, x + radius); ++col) {
          const auto at = (size_t(row) * s->width + col) * 4;
          if (pixel(displayed(bytes[at]), displayed(bytes[at+1]), displayed(bytes[at+2]))) ++found;
        }
      return found;
    };
    if (frame == 17) {
      scene_menu_visible = backing_pixels() > 1000;
      scene_materials_seen = scene_menu_visible &&
          sample(320, 528, 8, [](int r, int g, int b) { return r < 150 && g > 130 && b > 220; }) > 20;
      report["scene_materials_seen"] = scene_materials_seen;
    } else {
      scene_sliders_seen = true;
      for (int row : {210, 280, 350})
        scene_sliders_seen &= sample(480, row, 6, [](int r, int g, int b) {
          return r >= 57 && r <= 64 && g >= 66 && g <= 75 && b >= 81 && b <= 89;
        }) > 10;
      report["scene_sliders_seen"] = scene_sliders_seen;
    }
  }
  if (getenv("DOME_XR_FIXTURE_UV") && s->eye == 0 && frame == 13) {
    // Wait for the chart worker to publish actual edges and enable Apply.
    // A visible empty grid still ignores the following editor input.
    const float perspective = .66f * std::tan(.6f);
    const auto x = [&](int px) {
      const float world = .045f + .032f + .6f * (px / 640.f - .5f);
      return int(std::lround(s->width * .5f * (1 + world / perspective)));
    };
    const auto y = [&](int py) {
      const float world = 1.56f - 1.6f + .6f * (.5f - py / 640.f);
      return int(std::lround(s->height * .5f * (1 + world / perspective)));
    };
    const auto pixels = [&](int left, int top, int right, int bottom, auto match) {
      int count = 0;
      for (int row = std::max(0, y(bottom)); row <= std::min(int(s->height) - 1, y(top)); ++row)
        for (int col = std::max(0, x(left)); col <= std::min(int(s->width) - 1, x(right)); ++col) {
          const auto at = (size_t(row) * s->width + col) * 4;
          if (match(displayed(bytes[at]), displayed(bytes[at + 1]), displayed(bytes[at + 2])))
            ++count;
        }
      return count;
    };
    const auto accent = [](int r, int g, int b) {
      return r < 150 && g > 130 && b > 220;
    };
    const int chart = pixels(148, 148, 490, 490, [&](int r, int g, int b) {
      return (r > 155 && g > 155 && b > 155) || accent(r, g, b);
    });
    const int apply = pixels(418, 594, 520, 607, accent);
    report["uv_atlas_visible_pixels"] = chart;
    report["uv_atlas_apply_accent"] = apply;
    uv_atlas_ready = chart > 100 && apply > 20;
    report["uv_atlas_ready"] = uv_atlas_ready;
  }
  if((!mask_mode().empty() && s->eye==0 && mask_step==35) || (!resolution_mode().empty() && s->eye==0 && frame==19)) {
    if(auto path=getenv("DOME_XR_FIXTURE_REPORT")) {
      std::ofstream capture(std::string(path)+(!resolution_mode().empty()?".resolution-"+std::to_string(frame):".mask-"+std::to_string(mask_step))+".ppm",std::ios::binary);
      capture<<"P6\n"<<s->width<<' '<<s->height<<"\n255\n";
      for(int y=int(s->height)-1;y>=0;--y)for(unsigned x=0;x<s->width;++x)for(int c=0;c<3;++c)
        capture.put(char(displayed(bytes[(size_t(y)*s->width+x)*4+c])));
    }
  }
  if(!polygon_mode().empty()&&(polygon_stage()==15||polygon_stage()==19||polygon_stage()==25||polygon_stage()==27)){
    const int sector=(polygon_stage()==25||polygon_stage()==27)?(polygon_mode()=="focus"?4:polygon_mode()=="noop"?10:7):0;
    const float a=sector*6.28318530718f/12;
    const float wx=.6f*220.f/640*std::cos(a),wy=1.56f+.6f/640*(220.f*std::sin(a)+16.f);
    const float eye=(s->eye?.032f:-.032f);
    const int cx=int(std::lround(s->width*.5f*(1+(wx-eye)/(.66f*std::tan(.6f)))));
    const int cy=int(std::lround(s->height*.5f*(1+(wy-1.6f)/(.66f*std::tan(.6f)))));
    int accent=0,total=0;
    for(int y=std::max(0,cy-1);y<=std::min(int(s->height)-1,cy+1);++y)for(int x=std::max(0,cx-8);x<=std::min(int(s->width)-1,cx+8);++x){
      size_t at=(size_t(y)*s->width+x)*4;++total;if(displayed(bytes[at])<150&&displayed(bytes[at+1])>130&&displayed(bytes[at+2])>220)++accent;
    }
    auto key=polygon_stage()==15?"polygon_initial_ready":polygon_stage()==19?"polygon_source_ready":polygon_stage()==25?"polygon_selection_ready":"polygon_edit_ready";
    report[std::string(key)+"_accent"]=std::max(report.value(std::string(key)+"_accent",0),accent);
    if(polygon_mode()=="focus"&&polygon_stage()==27){
      if(s->eye==0&&total&&accent==0){polygon_motion_before=bytes;polygon_motion_base_ready=true;report["polygon_motion_base_ready"]=true;}
    }else if(total&&accent*2>total){
      bool &ready=polygon_stage()==15?polygon_initial_ready:polygon_stage()==19?polygon_source_ready:polygon_stage()==25?polygon_selection_ready:polygon_edit_ready;
      if(!ready&&s->eye==0)if(auto path=getenv("DOME_XR_FIXTURE_REPORT")){
        std::ofstream capture(std::string(path)+"."+key+".ppm",std::ios::binary);capture<<"P6\n"<<s->width<<' '<<s->height<<"\n255\n";
        for(int y=int(s->height)-1;y>=0;--y)for(unsigned x=0;x<s->width;++x)for(int c=0;c<3;++c)capture.put(char(displayed(bytes[(size_t(y)*s->width+x)*4+c])));
      }
      ready=true;report[key]=true;
    }
  }
  if(polygon_color() && polygon_stage()==19 && s->eye==0 && report.value("polygon_gate_wait_frames",0)>30) {
    static bool captured=false;
    if(!captured)if(auto path=getenv("DOME_XR_FIXTURE_REPORT")) {
      captured=true;std::ofstream capture(std::string(path)+".color-source-gate.ppm",std::ios::binary);
      capture<<"P6\n"<<s->width<<' '<<s->height<<"\n255\n";
      for(int y=int(s->height)-1;y>=0;--y)for(unsigned x=0;x<s->width;++x)for(int c=0;c<3;++c)
        capture.put(char(displayed(bytes[(size_t(y)*s->width+x)*4+c])));
    }
  }
  if(polygon_mode()=="focus"&&polygon_stage()==29&&s->eye==0&&!polygon_motion_before.empty()){
    // Count only real surface coverage/shading, excluding grip/aim/ring and
    // selection colors so a changing cursor cannot acknowledge geometry.
    auto body=[&](const auto &image,size_t i){int r=displayed(image[i]),g=displayed(image[i+1]),b=displayed(image[i+2]);return image[i+3]>250&&b<220&&b>g+3&&g>r+3;};
    size_t changed=0;for(size_t i=0;i<bytes.size();i+=4){bool a=body(bytes,i),b=body(polygon_motion_before,i);
      if((a||b)&&(a||bytes[i+3]<5)&&(b||polygon_motion_before[i+3]<5)&&
        std::abs(int(bytes[i])-polygon_motion_before[i])+std::abs(int(bytes[i+1])-polygon_motion_before[i+1])+std::abs(int(bytes[i+2])-polygon_motion_before[i+2])>12)++changed;
    }
    report["polygon_motion_changed_pixels"]=std::max(report.value("polygon_motion_changed_pixels",size_t(0)),changed);
    if(changed>100){polygon_motion_visible=true;report["polygon_motion_visible"]=true;}
  }
  const bool cut_wait=!cut_mode().empty() && (cut_stage()==20 || (cut_mode()=="accept" && cut_stage()==30));
  const bool mask_gate=!mask_mode().empty() && (mask_step==68 || mask_step==79);
  const auto retopo=retopo_mode();
  const bool retopo_face_gate=(retopo=="accept"||retopo=="focus")&&retopo_stage()==57;
  if (cut_wait || mask_gate || retopo_face_gate ||
      (!retopo.empty() && (retopo_stage() == 27 || retopo_stage() == 62))) {
    const bool initial=cut_wait?cut_stage()==20:retopo_stage()==27;
    const int sector=cut_wait?7:mask_gate||initial?0:retopo_face_gate?2:10;
    float angle = sector * 6.28318530718f / 12;
    float world_x = (cut_wait?.045f:0.f) + .6f * 220.f / 640 * std::cos(angle);
    float world_y = 1.56f + .6f / 640 * (220.f * std::sin(angle) + (mask_gate ? 16.f : 0.f));
    float eye_x = (s->eye ? .032f : -.032f) + (frame >= 38 ? -.2f : 0);
    int cx = int(std::lround(s->width * .5f * (1 + (world_x - eye_x) / (((mask_gate||cut_wait)?.66f:1.01f) * std::tan(.6f)))));
    int cy = int(std::lround(s->height * .5f * (1 + (world_y - 1.6f) / (((mask_gate||cut_wait)?.66f:1.01f) * std::tan(.6f)))));
    int accent = 0, transparent=0, inspected = 0;
    const int half_height=mask_gate?1:3; // Sample the mask cell background above its text.
    for (int y = std::max(0,cy-half_height); y <= std::min(int(s->height)-1,cy+half_height); ++y)
      for (int x = std::max(0,cx-8); x <= std::min(int(s->width)-1,cx+8); ++x) {
        size_t at = (size_t(y) * s->width + x) * 4;
        ++inspected;
        transparent+=bytes[at+3]<5;
        if (displayed(bytes[at]) < 150 && displayed(bytes[at+1]) > 130 && displayed(bytes[at+2]) > 220) ++accent;
      }
    const char *pixels_key = cut_wait?(initial?"cut_preview_accent_pixels":"cut_apply_accent_pixels"):mask_gate ? "mask_work_accent_pixels" :
        retopo_face_gate?"retopo_face_accent_pixels":initial?"retopo_source_accent_pixels":"retopo_apply_accent_pixels";
    report[pixels_key] = std::max(report.value(pixels_key,0),accent);
    if(mask_gate && mask_step==68 && inspected && transparent*2>inspected) {
      mask_work_completed=true;report["mask_work_completed"]=true;
    }
    if ((!mask_gate || mask_step==79) && inspected && accent * 2 > inspected) {
      bool first = cut_wait?(initial?!cut_preview_ready:!cut_apply_ready):mask_gate ? !mask_work_ready :
          retopo_face_gate?!retopo_face_ready:initial?!retopo_source_ready:!retopo_apply_ready;
      if (first) if (auto path = getenv("DOME_XR_FIXTURE_REPORT")) {
        std::ofstream capture(std::string(path) + (cut_wait?(initial?".cut-preview-ready.ppm":".cut-apply-ready.ppm"):mask_gate ? ".work-ready.ppm" :
            retopo_face_gate?".face-ready.ppm":initial?".source-ready.ppm":".apply-ready.ppm"), std::ios::binary);
        capture << "P6\n" << s->width << ' ' << s->height << "\n255\n";
        for (int y = int(s->height)-1; y >= 0; --y) for (unsigned x = 0; x < s->width; ++x)
          for (int channel = 0; channel < 3; ++channel)
            capture.put(char(displayed(bytes[(size_t(y)*s->width+x)*4+channel])));
      }
      if(cut_wait){
        if(initial){cut_preview_ready=true;report["cut_preview_ready"]=true;}
        else{cut_apply_ready=true;report["cut_apply_ready"]=true;}
      }else if (mask_gate) { mask_work_ready=true;report["mask_work_ready"]=true; }
      else if(retopo_face_gate){retopo_face_ready=true;report["retopo_face_ready"]=true;}
      else if (retopo_stage() == 27) { retopo_source_ready = true; report["retopo_source_ready"] = true; }
      else { retopo_apply_ready = true; report["retopo_apply_ready"] = true; }
    }
  }
  return XR_SUCCESS;
}
FN(BeginSession, XrSession, const XrSessionBeginInfo *) {
  count("sessions_begun");
  return XR_SUCCESS;
}
FN(EndSession, XrSession) {
  count("sessions_ended");
  return XR_SUCCESS;
}
FN(RequestExitSession, XrSession) { return XR_SUCCESS; }
FN(PollEvent, XrInstance, XrEventDataBuffer *out) {
  if (event < 2) {
    auto e = reinterpret_cast<XrEventDataSessionStateChanged *>(out);
    e->type = XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED;
    e->session = reinterpret_cast<XrSession>(&session_tag);
    e->state = event++ == 0 ? XR_SESSION_STATE_READY : XR_SESSION_STATE_FOCUSED;
    return XR_SUCCESS;
  }
  if (event == 2) {
    ++event;
    auto e = reinterpret_cast<XrEventDataInteractionProfileChanged *>(out);
    e->type = XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED;
    e->session = reinterpret_cast<XrSession>(&session_tag);
    return XR_SUCCESS;
  }
  const bool menu_complete = ((!editable_avatar_mode().empty() || menu_gate()) && frame >= 45) ||
      (!attachment_mode().empty() && frame >= 69);
  const bool voxel_complete = voxel_mode() == "undo" && frame >= 50;
  const bool scene_complete = getenv("DOME_XR_FIXTURE_SCENE") && frame >= 45;
  const bool uv_complete = getenv("DOME_XR_FIXTURE_UV") && frame >= 45;
  const bool retopo_complete = getenv("DOME_XR_FIXTURE_RETOPO_EXIT_AFTER_RESUME") &&
      !retopo_mode().empty() && retopo_stage() >= 72;
  const bool workspace_complete = ((retopo_tools_fixture() || remesh_tray_fixture() || cut_tray_fixture() ||
                                    layer_detail_fixture() || shape_weight_fixture() || node_actions_fixture() ||
                                    files_import_handoff_fixture()) && frame >= 84) ||
                                  ((material_membership_fixture() || material_grid_fixture() || uv_handoff_fixture() || uv_remount_fixture() ||
                                    sculpt_tools_fixture() || paint_layer_handoff_fixture() || bake_tray_fixture() ||
                                    skin_tray_fixture() || skin_cleanup_fixture() || rig_fit_tray_fixture() ||
                                    node_ungroup_fixture()) && frame >= 72) ||
                                  (mounted_projection_fixture() && frame >= 88) ||
                                  (detail_tray_fixture() && !layer_detail_fixture() && frame >= 96);
  if ((menu_complete || voxel_complete || scene_complete || uv_complete || retopo_complete || workspace_complete) && menu_completion_event < 2) {
    auto e = reinterpret_cast<XrEventDataSessionStateChanged *>(out);
    e->type = XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED;
    e->session = reinterpret_cast<XrSession>(&session_tag);
    e->state = menu_completion_event++ == 0 ? XR_SESSION_STATE_STOPPING : XR_SESSION_STATE_EXITING;
    return XR_SUCCESS;
  }
  if(!polygon_mode().empty()&&polygon_stage()>=36&&menu_completion_event<2){
    auto e=reinterpret_cast<XrEventDataSessionStateChanged*>(out);e->type=XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED;
    e->session=reinterpret_cast<XrSession>(&session_tag);e->state=menu_completion_event++==0?XR_SESSION_STATE_STOPPING:XR_SESSION_STATE_EXITING;return XR_SUCCESS;
  }
  if (getenv("DOME_XR_FIXTURE_RESTART") && frame >= 23 && restart_phase < 8) {
    static constexpr XrSessionState states[] = {
        XR_SESSION_STATE_VISIBLE,  XR_SESSION_STATE_SYNCHRONIZED,
        XR_SESSION_STATE_STOPPING, XR_SESSION_STATE_IDLE,
        XR_SESSION_STATE_READY,    XR_SESSION_STATE_SYNCHRONIZED,
        XR_SESSION_STATE_VISIBLE,  XR_SESSION_STATE_FOCUSED};
    if (restart_phase == 3 && report.value("sessions_ended", 0) != 1)
      return XR_ERROR_RUNTIME_FAILURE;
    auto e = reinterpret_cast<XrEventDataSessionStateChanged *>(out);
    e->type = XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED;
    e->session = reinterpret_cast<XrSession>(&session_tag);
    e->state = states[restart_phase++];
    count("restart_states");
    return XR_SUCCESS;
  }
  auto retopo = retopo_mode();
  unsigned focus_frame = !polygon_mode().empty()?polygon_stage():!cut_mode().empty()?cut_step:!mask_mode().empty() ? mask_step : retopo.empty() ? frame : retopo_stage();
  unsigned focus_at = retopo_history()?7:!cut_mode().empty()?90:!mask_mode().empty() ? (mask_mode()=="focus"?40:90) : retopo.empty() ? 30 : retopo == "focus" ? 40 : 90;
  if(!bake_policy_mode().empty())focus_at=bake_policy_mode()=="focus"?(bake_projection_mode()?28:20):90;
  if(!procedural_mode().empty())focus_at=procedural_mode()=="focus"?20:90;
  if(!polygon_mode().empty())focus_at=polygon_mode()=="focus"?30:90;
  if(!resolution_mode().empty())focus_at=resolution_mode()=="focus"?20:90;
  if(!corner_uv_mode().empty()){focus_frame=frame;focus_at=corner_uv_mode()=="focus"?24:90;}
  if(selection_fixture()||workspace_fixture()||pbr_preview_fixture())focus_at=90;
  if (paint_tools_fixture()) focus_at = 125;
  if (shape_nodes_fixture()) focus_at = 125;
  if (joint_nodes_fixture()) focus_at = 129;
  if (node_navigation_fixture()) focus_at = 109;
  if (history_selection_fixture()) focus_at = 165;
  if (project_tray_fixture()) focus_at = 257;
  if (recovery_tray_fixture()) focus_at = 101;
  if (files_tray_fixture()) focus_at = 109;
  if (node_names_fixture()) focus_at = 93;
  if (layer_nodes_fixture()) focus_at = 117;
  if (expression_tray_fixture()) focus_at = 200;
  if(mixed_skin()||skin_mode()=="volume")focus_at=1000;
  if(!expression_mode().empty())focus_at=expression_mode()=="focus"?88:1000;
  if(!cage_mode().empty())focus_at=cage_mode()=="focus"?60:1000;
  if(!canonical_conversion_mode().empty())focus_at=canonical_conversion_mode()=="focus"?36:1000;
  if(!mirror_mode().empty())focus_at=mirror_mode()=="focus"?70:1000;
  if(!import_atlas_mode().empty())focus_at=1000;
  if(!rig_fit_mode().empty())focus_at=rig_fit_mode()=="focus"?47:1000;
  if(getenv("DOME_XR_FIXTURE_FILES"))focus_at=90;
  if(!editable_avatar_mode().empty())focus_at=1000;
  if(!projection_mode().empty())focus_at=projection_mode()=="focus"?78:1000;
  if(!affine_contact_mode().empty())focus_at=affine_contact_mode()=="focus"?12:90;
  if(!affine_weight_mode().empty())focus_at=affine_weight_mode()=="focus"?48:1000;
  if (!attachment_mode().empty()) focus_at = attachment_mode() == "focus" ? 47 : 1000;
  if (vrm_authoring_fixture()) focus_at = 1000;
  if (vrm_meta_mode() == "focus") focus_at = 66;
  if (focus_frame >= focus_at && !lost) {
    lost = true;
    auto e = reinterpret_cast<XrEventDataSessionStateChanged *>(out);
    e->type = XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED;
    e->session = reinterpret_cast<XrSession>(&session_tag);
    e->state = XR_SESSION_STATE_VISIBLE;
    count("focus_losses");
    return XR_SUCCESS;
  }
  if (focus_frame >= focus_at + 3 && !regained) {
    regained = true;
    auto e = reinterpret_cast<XrEventDataSessionStateChanged *>(out);
    e->type = XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED;
    e->session = reinterpret_cast<XrSession>(&session_tag);
    e->state = XR_SESSION_STATE_FOCUSED;
    count("focus_regains");
    return XR_SUCCESS;
  }
  if(retopo_history()&&frame>=12&&!reference_event){
    reference_event=true;auto e=reinterpret_cast<XrEventDataReferenceSpaceChangePending*>(out);
    e->type=XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING;e->session=reinterpret_cast<XrSession>(&session_tag);
    e->referenceSpaceType=XR_REFERENCE_SPACE_TYPE_STAGE;e->changeTime=1000000000+(physical_frame+1)*18000000;
    e->poseValid=XR_TRUE;e->poseInPreviousSpace={{0,0,0,1},{0,0,0}};count("reference_changes");return XR_SUCCESS;
  }
  if (!workspace_fixture() && vrm_meta_mode().empty() && attachment_mode().empty() && editable_avatar_mode().empty() && (cage_mode().empty()&&(mirror_mode().empty()&&expression_mode().empty())&&import_atlas_mode().empty()&&projection_mode().empty()&&rig_fit_mode().empty()) && !pbr_preview_fixture() && !selection_fixture() && !mixed_skin() && (polygon_mode().empty()&&corner_uv_mode().empty()) && bake_policy_mode().empty() && procedural_mode().empty() && resolution_mode().empty() && retopo.empty() && mask_mode().empty() && cut_mode().empty() && frame >= 35 && !reference_event) {
    reference_event = true;
    auto e = reinterpret_cast<XrEventDataReferenceSpaceChangePending *>(out);
    e->type = XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING;
    e->session = reinterpret_cast<XrSession>(&session_tag);
    e->referenceSpaceType = XR_REFERENCE_SPACE_TYPE_STAGE;
    e->changeTime = 1000000000 + (physical_frame + 3) * 18000000;
    e->poseValid = XR_TRUE;
    e->poseInPreviousSpace = {{0, 0, 0, 1}, {.2f, 0, 0}};
    count("reference_changes");
    return XR_SUCCESS;
  }
  return XR_EVENT_UNAVAILABLE;
}
FN(WaitFrame, XrSession, const XrFrameWaitInfo *, XrFrameState *p) {
  std::this_thread::sleep_for(std::chrono::milliseconds(18));
  if (project_tray_fixture() && (frame == 200 || frame == 223)) {
    const auto *state = getenv("XDG_STATE_HOME");
    if (!state) return XR_ERROR_RUNTIME_FAILURE;
    const auto directory = std::filesystem::path(state) / "dome-sculpt";
    static std::filesystem::path archive;
    static std::filesystem::file_time_type initial_write;
    const auto recovery_saved = [&] {
      std::error_code error;
      if (frame == 223) return std::filesystem::last_write_time(archive, error) > initial_write && !error;
      for (std::filesystem::directory_iterator entry(directory, error), end; !error && entry != end; entry.increment(error))
        if (entry->path().filename().string().starts_with("Recovery-") && entry->path().extension() == ".dsculpt") {
          archive = entry->path();
          initial_write = std::filesystem::last_write_time(archive, error);
          return !error;
        }
      return false;
    };
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    while (!recovery_saved() && std::chrono::steady_clock::now() < deadline)
      std::this_thread::sleep_for(std::chrono::milliseconds(18));
    const bool ready = recovery_saved();
    report[frame == 200 ? "project_recovery_saved" : "project_recovery_resaved"] = ready;
    if (!ready) { save(); return XR_ERROR_RUNTIME_FAILURE; }
  }
  if (creator_tray_fixture() || add_sculpt_fixture() || files_import_handoff_fixture() || remesh_tray_fixture() || cut_tray_fixture() || detail_tray_fixture() ||
      material_membership_fixture() || mounted_projection_fixture() || joint_nodes_fixture() || shape_nodes_fixture() ||
      skin_cleanup_fixture() || rig_fit_tray_fixture()) {
    const auto *project = getenv("DOME_XR_FIXTURE_ORDERED_PROJECT");
    if (!project) return XR_ERROR_RUNTIME_FAILURE;
    std::error_code file_error;
    static const auto original = std::filesystem::last_write_time(project, file_error);
    if (original == std::filesystem::file_time_type::min()) return XR_ERROR_RUNTIME_FAILURE;
    if (frame == (shape_nodes_fixture() ? 45 : add_sculpt_fixture() || files_import_handoff_fixture() ? 80 : creator_tray_fixture() ? 60 :
                  cut_tray_fixture() || detail_tray_fixture() ? 79 :
                  node_remesh_fixture() ? 80 : material_membership_fixture() ? 66 : mounted_projection_fixture() ? 83 :
                  rig_fit_tray_fixture() ? 56 : 62)) {
      // The file worker observes the accepted result independently of frame
      // delivery. Its ordered save acknowledges when the result can be opened.
      const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
      auto saved = std::filesystem::last_write_time(project, file_error);
      while ((file_error || saved == original) && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(18));
        saved = std::filesystem::last_write_time(project, file_error);
      }
      const bool ready = !file_error && saved > original;
      report[shape_nodes_fixture() ? "shape_brush_tray_save_ready" :
             skin_cleanup_fixture() ? "skin_cleanup_save_ready" :
             rig_fit_tray_fixture() ? "rig_fit_tray_save_ready" :
             joint_nodes_fixture() ? "weight_tray_save_ready" :
             mounted_projection_fixture() ? "mounted_projection_save_ready" :
             material_membership_fixture() ? "material_membership_save_ready" :
             layer_detail_fixture() ? "layer_detail_save_ready" : detail_tray_fixture() ? "detail_tray_save_ready" :
             creator_tray_fixture() ? "creator_tray_ordered_save_ready" :
             files_import_handoff_fixture() ? "files_import_ordered_save_ready" :
             add_sculpt_fixture() ? "add_sculpt_ordered_save_ready" : cut_tray_fixture() ?
             "cut_tray_save_ready" : node_remesh_fixture() ?
             "node_remesh_save_ready" : "remesh_tray_ordered_save_ready"] = ready;
      if (!ready) {
        save();
        return XR_ERROR_RUNTIME_FAILURE;
      }
    }
  }
  ++physical_frame;
  if(!expression_mode().empty()&&physical_frame==10)if(const auto *path=getenv("DOME_XR_FIXTURE_REPORT")){std::ifstream maps("/proc/self/maps");std::ofstream capture(std::string(path)+".maps");capture<<maps.rdbuf();}
  // Keep delivering released input and real stereo frames until the menu has
  // actually reached a released swapchain. Advancing straight from click8 to
  // click10 can process open+close on the input worker between two snapshots.
  // This is a test-runtime acknowledgement, never an XR application wait.
  const bool avatar_wait=!editable_avatar_mode().empty()&&editable_avatar_mode()!="recover"&&
    ((frame==15&&!editable_avatar_path("entered"))||
     (frame==19&&!report.value("editable_avatar_save_menu_seen",false))||
     (editable_avatar_mode()=="cancel"&&((frame==23&&!report.value("editable_avatar_cancel_root_seen",false))||
      (frame==27&&!report.value("editable_avatar_cancel_menu_seen",false)))));
  if(avatar_wait){count("editable_avatar_wait_frames");if(physical_frame>3000){report["editable_avatar_gate_exhausted"]=true;save();return XR_ERROR_RUNTIME_FAILURE;}}
  const bool wait_voxel_menu = voxel_mode() == "undo" && frame == 43 && !voxel_menu_seen;
  const bool wait_voxel_undo = voxel_mode() == "undo" && frame == 45 && !voxel_undo_seen;
  const bool wait_scene_menu = getenv("DOME_XR_FIXTURE_SCENE") && frame == 17 && !scene_materials_seen;
  const bool wait_scene_sliders = getenv("DOME_XR_FIXTURE_SCENE") && frame == 21 && !scene_sliders_seen;
  const bool wait_retopo_tray = retopo_tools_fixture() && retopo_tray_ready != frame &&
      std::ranges::any_of(retopo_tray_gates, [](const auto &gate) { return frame == gate.step; });
  const bool node_remesh = node_remesh_fixture();
  const bool wait_remesh_tray = remesh_tray_fixture() && frame == (node_remesh ? 62 : 57) &&
      !report.value(node_remesh ? "node_remesh_result_ready" : "remesh_tray_result_ready", false);
  const bool wait_layer_detail = layer_detail_fixture() && frame == 60 && !report.value("layer_detail_result_ready", false);
  const bool wait_detail_tray = detail_tray_fixture() && !layer_detail_fixture() && frame == 74 &&
      !report.value("detail_tray_result_ready", false);
  const bool wait_material_membership = material_membership_fixture() && (
      (frame == 41 && !report.value("material_membership_remounted", false)) ||
      (frame == 46 && !report.value("material_membership_result_ready", false)));
  const bool wait_material_grid = material_grid_fixture() && (
      (frame == 46 && !report.value("material_grid_undo_ready", false)) ||
      (frame == 53 && !report.value("material_grid_remounted", false)) ||
      (frame == 57 && !report.value("material_grid_redo_ready", false)) ||
      (frame == 61 && !report.value("material_grid_save_ready", false)));
  const bool wait_uv_handoff =
      ((uv_handoff_fixture() || uv_remount_fixture()) && frame == 41 && !report.value("uv_handoff_ready", false)) ||
      (uv_remount_fixture() && frame == 34 && !report.value("uv_before_close_ready", false));
  const bool wait_mounted_projection = mounted_projection_fixture() && frame == 66 &&
      !report.value("mounted_projection_result_ready", false);
  const bool wait_expression_apply = expression_tray_fixture() && frame == 90 &&
      !report.value("expression_apply_remounted", false);
  const bool wait_avatar_apply = avatar_tray_fixture() && frame == 41 &&
      !report.value("avatar_apply_remounted", false);
  const bool wait_shape_weight = shape_weight_fixture() && (
      (frame == 62 && !report.value("shape_weight_undo_ready", false)) ||
      (frame == 66 && (!report.value("shape_weight_undone", false) || !report.value("shape_weight_redo_ready", false))) ||
      (frame == 71 && !report.value("shape_weight_redone", false)));
  const bool wait_node_edit = (node_actions_fixture() && (
      (frame == 61 && !report.value("node_delete_published", false)) ||
      (frame == 69 && !report.value("node_delete_remounted", false)) ||
      (frame == 74 && !report.value("node_delete_undone", false)))) ||
      (node_ungroup_fixture() && (
       (frame == 34 && !report.value("node_ungroup_published", false)) ||
       (frame == 41 && !report.value("node_ungroup_remounted", false))));
  const bool wait_sculpt_mask = sculpt_tools_fixture() && frame == 55 &&
      !report.value("sculpt_mask_tools_restored", false);
  const bool wait_paint_layer = paint_layer_handoff_fixture() && ((frame == 23 &&
      !report.value("paint_layer_tools_remounted", false)) || (frame == 30 &&
      !report.value("paint_layer_next_ready", false)));
  const bool wait_files_import = files_import_handoff_fixture() && frame == 54 &&
      !report.value("files_import_ready", false);
  const bool wait_cut_tray = cut_tray_fixture() && (
      (frame == 20 && !report.value("cut_tray_source_ready", false)) ||
      (frame == 30 && !report.value("cut_tray_preview_ready", false)) ||
      (!node_cut_fixture() && frame == 39 && !report.value("cut_tray_history_initial_ready", false)) ||
      (!node_cut_fixture() && frame == 43 && !report.value("cut_tray_history_placed_ready", false)) ||
      (frame == 60 && !report.value("cut_tray_result_ready", false)));
  const bool wait_bake_tray = bake_tray_fixture() && frame == 54 && !report.value("bake_tray_remounted", false);
  const bool wait_skin_tray = ((skin_tray_fixture() && frame == 45) || (skin_cleanup_fixture() && frame == 59)) &&
      !report.value("skin_tray_result_ready", false);
  const bool wait_fit_tray = rig_fit_tray_fixture() && frame == 52 && !report.value("rig_fit_tray_result_ready", false);
  if (getenv("DOME_XR_FIXTURE_UV") && frame == 13 && !uv_atlas_ready) {
    report["uv_atlas_wait_frames"] = ++uv_atlas_wait;
    if (uv_atlas_wait >= 750) {
      report["uv_atlas_gate_exhausted"] = true;
      save();
      return XR_ERROR_RUNTIME_FAILURE;
    }
  } else if (wait_scene_menu || wait_scene_sliders) {
    auto &waited = wait_scene_menu ? scene_material_wait : scene_slider_wait;
    report[wait_scene_menu ? "scene_material_wait_frames" : "scene_slider_wait_frames"] = ++waited;
    if (scene_material_wait + scene_slider_wait >= 750) {
      report["scene_material_gate_exhausted"] = true;
      save();
      return XR_ERROR_RUNTIME_FAILURE;
    }
  } else if (wait_material_grid || wait_uv_handoff) {
    // The paint worker can outlast the nominal script frames on a cold GPU.
    static const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(40);
    count(wait_uv_handoff ? "uv_handoff_wait_frames" : "material_grid_wait_frames");
    if (std::chrono::steady_clock::now() >= deadline) {
      report[wait_uv_handoff ? "uv_handoff_waiting_for" : "material_grid_waiting_for"] = frame;
      save();
      return XR_ERROR_RUNTIME_FAILURE;
    }
  } else if (wait_expression_apply || wait_avatar_apply) {
    static const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    count(wait_avatar_apply ? "avatar_apply_wait_frames" : "expression_apply_wait_frames");
    if (std::chrono::steady_clock::now() >= deadline) {
      report[wait_avatar_apply ? "avatar_apply_gate_exhausted" : "expression_apply_gate_exhausted"] = true;
      save();
      return XR_ERROR_RUNTIME_FAILURE;
    }
  } else if (wait_remesh_tray) {
    // The edit runs on a worker. Bound the wait by time so render throughput
    // does not change how long the worker has to publish the result.
    static const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(70);
    count(node_remesh ? "node_remesh_wait_frames" : "remesh_tray_wait_frames");
    if (std::chrono::steady_clock::now() >= deadline) {
      report["remesh_tray_gate_exhausted"] = true;
      save();
      return XR_ERROR_RUNTIME_FAILURE;
    }
  } else if (wait_shape_weight || wait_node_edit || wait_sculpt_mask || wait_files_import || wait_paint_layer) {
    // Keep the trigger released while the accepted result or Undo publishes.
    static const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    count(wait_paint_layer ? "paint_layer_wait_frames" : wait_sculpt_mask ? "sculpt_mask_wait_frames" :
          wait_node_edit ? "node_edit_wait_frames" : wait_files_import ? "files_import_wait_frames" : "shape_weight_wait_frames");
    if (std::chrono::steady_clock::now() >= deadline) {
      report[wait_paint_layer ? "paint_layer_waiting_for" : wait_sculpt_mask ? "sculpt_mask_waiting_for" :
             wait_node_edit ? "node_edit_waiting_for" : wait_files_import ? "files_import_waiting_for" : "shape_weight_waiting_for"] = frame;
      save();
      return XR_ERROR_RUNTIME_FAILURE;
    }
  } else if (wait_retopo_tray || wait_cut_tray || wait_bake_tray || wait_skin_tray || wait_fit_tray || wait_layer_detail ||
             wait_detail_tray ||
             wait_material_membership || wait_mounted_projection) {
    count(wait_mounted_projection ? "mounted_projection_wait_frames" :
          wait_material_membership ? "material_membership_wait_frames" :
          wait_layer_detail ? "layer_detail_wait_frames" : wait_detail_tray ? "detail_tray_wait_frames" :
          wait_cut_tray ? "cut_tray_wait_frames" :
          wait_bake_tray ? "bake_tray_wait_frames" : wait_skin_tray ? "skin_tray_wait_frames" :
          wait_fit_tray ? "rig_fit_tray_wait_frames" : "retopo_tray_wait_frames");
    report[wait_mounted_projection ? "mounted_projection_waiting_for" :
           wait_material_membership ? "material_membership_waiting_for" :
           wait_layer_detail ? "layer_detail_waiting_for" : wait_detail_tray ? "detail_tray_waiting_for" :
           wait_cut_tray ? "cut_tray_waiting_for" :
           wait_bake_tray ? "bake_tray_waiting_for" : wait_skin_tray ? "skin_tray_waiting_for" :
           wait_fit_tray ? "rig_fit_tray_waiting_for" : "retopo_tray_waiting_for"] = frame;
    if (++retopo_tray_wait >= 480) {
      save();
      return XR_ERROR_RUNTIME_FAILURE;
    }
  } else if (wait_voxel_menu || wait_voxel_undo) {
    auto &waited = wait_voxel_menu ? voxel_menu_wait : voxel_undo_wait;
    report[wait_voxel_menu ? "voxel_menu_wait_frames" : "voxel_undo_wait_frames"] = ++waited;
    if (voxel_menu_wait + voxel_undo_wait >= 750) {
      report["voxel_undo_gate_exhausted"] = true;
      save();
      return XR_ERROR_RUNTIME_FAILURE;
    }
  } else if (!avatar_wait && !(menu_gate() && frame == 9 && report.value("palette_images", 0) == 0)) {
    ++frame;
  } else if (!avatar_wait) {
    count("menu_gate_wait_frames");
  }
  if(!editable_avatar_mode().empty()){
    report["editable_avatar_script_step"]=frame;
    if(physical_frame==10)if(const auto *path=getenv("DOME_XR_FIXTURE_REPORT")){std::ifstream maps("/proc/self/maps");std::ofstream capture(std::string(path)+".maps");capture<<maps.rdbuf();}
    if(frame>=16&&editable_avatar_mode()!="recover")report["editable_avatar_durable_gate_observed"]=editable_avatar_path("entered");
    if(frame==31){if(const auto *directory=getenv("DOME_TEST_EXPORT_GATE_DIR")){std::ofstream release(std::filesystem::path(directory)/"release");}}
  }
  if (menu_gate()) {
    report["menu_script_step"] = frame;
    if (physical_frame > 1200) {
      report["menu_gate_exhausted"] = true; save();
      return XR_ERROR_RUNTIME_FAILURE;
    }
  }
  if (auto mode=retopo_mode(); !mode.empty()) {
    bool waiting = !retopo_history()&&((retopo_stage() == 27 && !retopo_source_ready) ||
                   ((mode=="accept"||mode=="focus")&&retopo_stage()==57&&!retopo_face_ready) ||
                   (mode!="unconfirmed" && retopo_stage() == 62 && !retopo_apply_ready));
    if (!waiting) ++retopo_step;
    report["retopo_script_step"] = retopo_stage();
  }
  if(auto mode=cut_mode();!mode.empty()){
    bool waiting=(cut_stage()==20&&!cut_preview_ready)||(mode=="accept"&&cut_stage()==30&&!cut_apply_ready);
    if(!waiting)++cut_step;
    report["cut_script_step"]=cut_stage();report["cut_raw_step"]=cut_step;report["cut_held_prefix"]=cut_held();
  }
  if(auto mode=mask_mode();!mode.empty()) {
    // A completed radial action disarms its input lease. The first released
    // sample rearms; a second released sample selects the next sector.
    if(mask_step==17 && !mask_released) mask_released=true;
    else if(!((mode=="fill" || mode=="undo") && ((mask_step==68 && !mask_work_completed) || (mask_step==79 && !mask_work_ready)))) ++mask_step;
    report["mask_script_step"]=mask_step;
  }
  if(auto mode=polygon_mode();!mode.empty()){
    const bool restore=mode.starts_with("restore");
    const bool waiting=(polygon_stage()==15&&!polygon_initial_ready)||(!restore&&polygon_stage()==19&&!polygon_source_ready)||(!restore&&polygon_stage()==25&&!polygon_selection_ready)||
      (mode=="focus"&&((polygon_stage()==27&&!polygon_motion_base_ready)||(polygon_stage()==29&&!polygon_motion_visible)))||
      ((mode=="accept"||mode=="cancel"||mode=="unconfirmed")&&polygon_stage()==27&&!polygon_edit_ready);
    if(!waiting)++polygon_step;else count("polygon_gate_wait_frames");
    report["polygon_script_step"]=polygon_stage();
    if(physical_frame>1200){report["polygon_gate_exhausted"]=true;save();return XR_ERROR_RUNTIME_FAILURE;}
  }
  p->predictedDisplayTime = 1000000000 + physical_frame * 18000000;
  p->predictedDisplayPeriod = 18000000;
  // Sample the slider panel even while its logical step is held. Keep
  // periodic skipped frames on the actual presentation clock.
  const bool scene_slider_probe = getenv("DOME_XR_FIXTURE_SCENE") && frame == 21;
  p->shouldRender = (scene_slider_probe ? physical_frame : frame) % 7 ? XR_TRUE : XR_FALSE;
  count("frames_waited");
  return XR_SUCCESS;
}
FN(BeginFrame, XrSession, const XrFrameBeginInfo *) {
  count("frames_begun");
  return XR_SUCCESS;
}
FN(EndFrame, XrSession, const XrFrameEndInfo *p) {
  count("frames_ended");
  if (p->layerCount) {
    if (p->layerCount != 1 ||
        p->layers[0]->type != XR_TYPE_COMPOSITION_LAYER_PROJECTION)
      return XR_ERROR_LAYER_INVALID;
    auto layer =
        reinterpret_cast<const XrCompositionLayerProjection *>(p->layers[0]);
    if (layer->viewCount != 2)
      return XR_ERROR_LAYER_INVALID;
    for (int eye = 0; eye < 2; ++eye) {
      auto &v = layer->views[eye];
      auto *swap = reinterpret_cast<Swap *>(v.subImage.swapchain);
      auto known = std::find_if(chains.begin(), chains.end(),
                                [swap](const auto &chain) { return chain.get() == swap; });
      if (known == chains.end() || swap->eye != eye ||
          v.subImage.imageRect.offset.x != 0 || v.subImage.imageRect.offset.y != 0 ||
          v.subImage.imageRect.extent.width != int32_t(swap->width) ||
          v.subImage.imageRect.extent.height != int32_t(swap->height) ||
          std::abs(v.pose.position.x - ((eye ? .032f : -.032f) + tracked_head_x())) > .0001f)
        return XR_ERROR_POSE_INVALID;
    }
    count("stereo_submissions");
  } else
    count("empty_submissions");
  // Synchronize external interruption with a real in-progress controller
  // stroke; the parent never relies on an arbitrary startup delay.
  if(frame==16) if(auto marker=getenv("DOME_XR_FIXTURE_SIGNAL_READY"))
    std::ofstream(marker)<<frame<<'\n';
  if(menu_gate() && frame==9)save();
  if(!cut_mode().empty()||!polygon_mode().empty())save(); // Preserve actual progress even if a later stage stalls.
  return XR_SUCCESS;
}
FN(LocateViews, XrSession, const XrViewLocateInfo *, XrViewState *state,
   uint32_t cap, uint32_t *n, XrView *p) {
  *n = 2;
  state->viewStateFlags = frame == 27 && !vrm_authoring_fixture() && !getenv("DOME_XR_FIXTURE_FILES") && (cage_mode().empty()&&(mirror_mode().empty()&&expression_mode().empty())&&import_atlas_mode().empty()&&projection_mode().empty()&&rig_fit_mode().empty()) && !selection_fixture() && affine_contact_mode().empty() && (polygon_mode().empty()&&corner_uv_mode().empty()) && bake_policy_mode().empty() && procedural_mode().empty() && resolution_mode().empty() && skin_mode()!="focus" && skin_mode()!="volume" && retopo_mode().empty() && mask_mode().empty() && cut_mode().empty() ? 0
                                      : XR_VIEW_STATE_POSITION_VALID_BIT |
                                            XR_VIEW_STATE_ORIENTATION_VALID_BIT;
  if (cap < 2)
    return XR_ERROR_SIZE_INSUFFICIENT;
  for (int i = 0; i < 2; ++i) {
    p[i].pose = {{0, 0, 0, 1}, {(i ? .032f : -.032f) + tracked_head_x(), 1.6f, 0}};
    p[i].fov = {-.6f, .6f, .6f, -.6f};
  }
  return XR_SUCCESS;
}
FN(SyncActions, XrSession, const XrActionsSyncInfo *) {
  count("action_syncs");
  return XR_SUCCESS;
}
FN(GetActionStateBoolean, XrSession, const XrActionStateGetInfo *p,
   XrActionStateBoolean *out) {
  auto a = reinterpret_cast<Action *>(p->action);
  bool button = right(p->subactionPath) && a->name == "recenter";
  out->isActive = XR_TRUE;
  if (workspace_fixture()) {
    if (node_navigation_fixture() && right(p->subactionPath) && (a->name == "undo" || a->name == "redo")) {
      const auto start = a->name == "undo" ? 85u : 99u;
      out->currentState = frame >= start && frame < start + 2;
      out->changedSinceLastSync = frame == start || frame == start + 2;
      return XR_SUCCESS;
    }
    if (shape_nodes_fixture() && right(p->subactionPath) && (a->name == "undo" || a->name == "redo")) {
      const auto pressed = [&](unsigned step) {
        if (a->name == "undo") return (step >= 65 && step <= 66) || (step >= 94 && step <= 95) || (step >= 111 && step <= 112);
        return (step >= 68 && step <= 70) || (step >= 99 && step <= 100) || (step >= 120 && step <= 121);
      };
      out->currentState = pressed(frame);
      out->changedSinceLastSync = frame && pressed(frame - 1) != pressed(frame);
      return XR_SUCCESS;
    }
    if (avatar_tray_fixture() && !right(p->subactionPath) && a->name == "mirror") {
      out->currentState = frame == 25 || frame == 29 || frame == 33 || workspace_mount_at(frame, false);
      out->changedSinceLastSync = out->currentState || frame == 26 || frame == 30 || frame == 34 || frame == 40;
      return XR_SUCCESS;
    }
    const bool right_hand = right(p->subactionPath);
    const bool stick = right_hand ? button : a->name == "mirror";
    out->currentState = stick && workspace_mount_at(frame, right_hand);
    out->changedSinceLastSync = stick &&
        (workspace_mount_at(frame, right_hand) || (frame && workspace_mount_at(frame - 1, right_hand)));
    return XR_SUCCESS;
  }
  if (visibility_fixture() || head_camera_fixture() || gaze_fixture()) {
    out->currentState = button && (gaze_fixture() ? gaze_click() : head_camera_fixture() ? head_camera_click() : visibility_click());
    out->changedSinceLastSync = button;
    return XR_SUCCESS;
  }
  if (!constraint_mode().empty()) {
    out->currentState = button && constraint_click();
    out->changedSinceLastSync = button;
    return XR_SUCCESS;
  }
  if (!vrm_view_settings_mode().empty()) {
    out->currentState = button && vrm_view_settings_click();
    out->changedSinceLastSync = button;
    return XR_SUCCESS;
  }
  if (!vrm_meta_mode().empty()) {
    out->currentState = button && (frame == 8 || frame == 86 || (frame >= 14 && frame <= 38 && (frame - 14) % 6 == 0));
    out->changedSinceLastSync = button;
    return XR_SUCCESS;
  }
  if (!spring_structure_mode().empty()) {
    out->currentState = button && spring_structure_click();
    out->changedSinceLastSync = button;
    return XR_SUCCESS;
  }
  if (!spring_settings_mode().empty()) {
    out->currentState = button && spring_settings_click();
    out->changedSinceLastSync = button;
    return XR_SUCCESS;
  }
  if(retopo_history()){
    const bool hand=right(p->subactionPath);bool current=false,previous=false;
    if(hand&&a->name=="undo"){current=history_undo(frame);previous=frame&&history_undo(frame-1);count("history_undo_queries");}
    if(hand&&a->name=="redo"){current=history_redo(frame);previous=frame&&history_redo(frame-1);count("history_redo_queries");}
    if(button){current=frame==42||frame==44||frame==48;previous=frame==43||frame==45||frame==49;}
    out->currentState=current;out->changedSinceLastSync=current!=previous;
    if(hand&&(a->name=="undo"||a->name=="redo")){
      report["history_levels"].push_back({{"frame",frame},{"action",a->name},{"current",current},{"changed",current!=previous}});
      if(current&&!out->changedSinceLastSync)count("history_held_queries");
    }
    return XR_SUCCESS;
  }
  if(!expression_mode().empty()){out->currentState=button&&expression_click();out->changedSinceLastSync=button;return XR_SUCCESS;}
  if(!affine_weight_mode().empty()){
    out->currentState=button&&(frame==8||frame==10||frame==12||frame==14||frame==16||frame==18);
    out->changedSinceLastSync=button;
    return XR_SUCCESS;
  }
  if(auto mode=editable_avatar_mode();!mode.empty()){
    out->currentState=button&&(mode=="recover"?(frame==8||frame==10):(frame==8||frame==10||frame==14||frame==18||frame==20||(mode=="cancel"&&(frame==22||frame==24||frame==28))));
    out->changedSinceLastSync=button;return XR_SUCCESS;
  }
  if(auto mode=corner_uv_mode();!mode.empty()){
    out->currentState=button&&(frame==8||frame==10||frame==12||frame==14||(mode=="accept"&&frame==28)||(mode!="accept"&&frame==32));
    out->changedSinceLastSync=button;return XR_SUCCESS;
  }
  if(!canonical_conversion_mode().empty()){out->currentState=button&&canonical_conversion_click();out->changedSinceLastSync=button;return XR_SUCCESS;}
  if(!cage_mode().empty()){out->currentState=button&&cage_click();out->changedSinceLastSync=button;return XR_SUCCESS;}
  if(!mirror_mode().empty()){out->currentState=button&&mirror_click();out->changedSinceLastSync=button;return XR_SUCCESS;}
  if(!rig_fit_mode().empty()){out->currentState=button&&rig_fit_click();out->changedSinceLastSync=button;return XR_SUCCESS;}
  if (!attachment_mode().empty()) {
    out->currentState = button && attachment_click();
    out->changedSinceLastSync = button;
    return XR_SUCCESS;
  }
  if(!projection_mode().empty()){out->currentState=button&&projection_click();out->changedSinceLastSync=button;return XR_SUCCESS;}
  if(!import_atlas_mode().empty()){out->currentState=button&&import_atlas_click();out->changedSinceLastSync=button;return XR_SUCCESS;}
  if(pbr_preview_fixture()){out->currentState=button&&(frame==8||frame==16||frame==22||frame==30);out->changedSinceLastSync=button;return XR_SUCCESS;}
  if(selection_fixture()){out->currentState=button&&(frame==8||frame==12||frame==32);out->changedSinceLastSync=button;return XR_SUCCESS;}
  if(!affine_contact_mode().empty()){out->currentState=XR_FALSE;out->changedSinceLastSync=XR_FALSE;return XR_SUCCESS;}
  out->currentState =
      button &&
      (frame == 8 || frame == 10 ||
       (getenv("DOME_XR_FIXTURE_PAINT") &&
        (frame == 12 || frame == 14 || frame == 16 || frame == 18 || frame == 20)) ||
       (getenv("DOME_XR_FIXTURE_CONTROLS") && (frame == 12 || frame == 21)) ||
       (getenv("DOME_XR_FIXTURE_UV") && frame == 12) ||
       (getenv("DOME_XR_FIXTURE_LAYERS") && (frame == 12 || frame == 14)) ||
       (getenv("DOME_XR_FIXTURE_SCENE") &&
        (frame == 12 || frame == 16 || frame == 18 || frame == 20 || frame == 28 ||
         (frame == 17 && !scene_menu_visible && scene_material_wait && scene_material_wait % 12 == 0))) ||
       (getenv("DOME_XR_FIXTURE_FILES") &&
        (frame == 24 || frame == 26 || frame == 28 || frame == 30 || frame == 34)));
  out->changedSinceLastSync = button && ((frame >= 8 && frame <= 11) ||
      (getenv("DOME_XR_FIXTURE_FILES") && frame >= 24 && frame <= 35));
  if (auto mode = voxel_mode(); !mode.empty()) {
    // A publication can invalidate a press or close an open palette.
    // Retry only after real frames show the palette is absent.
    const bool retry_open = frame == 43 && !voxel_menu_seen && voxel_menu_wait &&
                            voxel_menu_wait % 12 == 0;
    const bool reopen = frame == 45 && !voxel_menu_visible && voxel_undo_wait &&
                        voxel_undo_wait % 12 == 0;
    if (button && mode == "undo" && reopen) count("voxel_menu_reopens");
    out->currentState = button &&
        (frame == 8 || frame == 10 || frame == 12 || frame == 14 ||
         ((mode == "accept" || mode == "undo") && frame == 18) ||
         (mode == "undo" && (frame == 42 || retry_open || reopen || frame == 46)));
    out->changedSinceLastSync = button;
  }
  if(auto mode=bake_mode();!mode.empty()){
    out->currentState=button && (frame==8||frame==10||frame==12||frame==14||frame==16||((mode=="accept"||mode=="undo")&&(frame==20||frame==24))||(mode=="undo"&&(frame==42||frame==44)));
    out->changedSinceLastSync=button;
  }
  if(auto mode=skin_mode();!mode.empty()) {
    const auto step=skin_step();
    out->currentState=button && (step==8 || step==10 || step==12 || step==14 || step==16 || step==18 || step==20 ||
      (mode!="focus" && (step==24 || step==26)) || (mode=="volume"&&(step==30||step==32)) || (mixed_skin() && (frame==8 || frame==12)));
    out->changedSinceLastSync=button;
  }
  if (auto mode = retopo_mode(); !mode.empty()) {
    auto step = retopo_stage();
    bool common = step==8 || step==10 || step==12 || retopo_step==20 || step==16 || step==18 || step==20 ||
                  step==22 || step==24 || step==26 || step==28;
    bool apply = (mode=="accept" || mode=="focus") && (step==56 || step==58 || step==59 || step==64 || step==65);
    out->currentState = button && (common || apply);
    out->changedSinceLastSync = button;
  }
  if(auto mode=cut_mode();!mode.empty()){
    auto step=cut_stage();
    const bool setup=cut_held()&&cut_step<28&&(cut_step==8||cut_step==10||cut_step==12||cut_step==14||cut_step==16||cut_step==19||cut_step==22||cut_step==25);
    out->currentState=button&&(setup||step==8||step==10||step==12||step==14||step==16||step==18||step==22||
                               (mode=="accept"&&(step==26||step==32)));
    out->changedSinceLastSync=button;
  }
  if(auto mode=mask_mode();!mode.empty()) {
    auto step=mask_step;
    bool common=step==8 || step==10 || step==12 || step==14 || step==16 || step==18 || step==22 || step==24 || step==28 || step==30 || step==46 || step==48 || step==50 || step==52 || step==54;
    bool fill=(mode=="fill" || mode=="undo") && (step==66 || step==70 || step==72 || step==74 || step==76 || step==80);
    bool undo=mode=="undo" && (step==84 || step==86);
    out->currentState=button && (common || fill || undo);out->changedSinceLastSync=button;
    if(button)report["mask_buttons"][std::to_string(step)]=bool(out->currentState);
  }
  if(auto mode=bake_policy_mode();!mode.empty()) {
    const auto step=bake_policy_stage();out->currentState=button && (step==8 || step==10 || step==12 || step==14 || step==16 || (mode!="focus" && (!bake_normal_mode()||mode=="accept") && step==24));
    out->changedSinceLastSync=button;
  }
  if(!procedural_mode().empty()) {
    out->currentState=button && (frame==8 || frame==10 || frame==12 || frame==14 || frame==16);
    out->changedSinceLastSync=button;
  }
  if(!resolution_mode().empty()) {
    out->currentState=button && (frame==8 || frame==10 || frame==12 || frame==14);
    out->changedSinceLastSync=button;
  }
  if(auto mode=polygon_mode();!mode.empty()){
    auto step=polygon_stage();const bool restore=mode.starts_with("restore");
    bool press=step==8||step==10||step==12||step==14||step==16;
    if(!restore)press|=step==18||step==20||step==24||step==26||((mode=="accept"||mode=="cancel")&&step==30);
    out->currentState=button&&press;out->changedSinceLastSync=button;
  }
  return XR_SUCCESS;
}
FN(GetActionStateFloat, XrSession, const XrActionStateGetInfo *p,
   XrActionStateFloat *out) {
  auto a = reinterpret_cast<Action *>(p->action);
  bool active = a->name == "paint_pressure" || a->name == "canvas_grab" ||
                (a->name == "tip_force" && ink());
  out->isActive = active;
  out->currentState = 0;
  if (workspace_fixture()) {
    const bool right_hand = right(p->subactionPath);
    if (a->name == "canvas_grab" && (workspace_mount_at(frame, right_hand) || workspace_mount_at(frame + 1, right_hand)))
      out->currentState = 1;
    if (cut_owner_recovery_fixture() && a->name == "paint_pressure" && right_hand && frame >= 50 && frame <= 56) {
      out->currentState = 1;
      return XR_SUCCESS;
    }
    if (projection_tray_fixture() || mounted_projection_fixture()) {
      const bool mounted = mounted_projection_fixture();
      const bool placing = mounted ? frame >= 32 && frame <= 34 : frame >= 40 && frame <= 42;
      const bool painting = mounted ? (frame >= 45 && frame <= 47) || (frame >= 53 && frame <= 57)
                                    : frame >= 53 && frame <= 57;
      const bool release = mounted ? frame == 23 || frame == 68 || frame == 74 || frame == 80 : frame == 30;
      if (right_hand == workspace_right_pointer() && a->name == "paint_pressure" &&
          (placing || painting || (!release && workspace_target().has_value())))
        out->currentState = 1;
      return XR_SUCCESS;
    }
    const bool transforming = node_drag_fixture() &&
        ((frame >= 16 && frame <= 20) || (frame >= 26 && frame <= 31) || (frame >= 36 && frame <= 39));
    const bool releasing_node_editor = ((sculpt_tools_fixture() || paint_tools_fixture() || paint_layer_handoff_fixture()) && frame == 13) ||
        ((polygon_tools_fixture() || retopo_tools_fixture() || uv_tools_fixture() ||
          node_remesh_fixture() || node_cut_fixture()) && frame == 17);
    const bool releasing_card = releasing_node_editor ||
        (texture_set_tray_fixture() && (frame == 23 || frame == 34 || frame == 39)) ||
        (polygon_tools_fixture() && frame == 33) ||
        (retopo_tools_fixture() && (frame == 44 || frame == 46)) ||
        (remesh_tray_fixture() && (frame == 27 || frame == 32)) ||
        (cut_tray_fixture() && (frame == 33 || (node_cut_fixture() && frame == 40) ||
                                (!node_cut_fixture() && (frame == 38 || frame == 41 || frame == 48)))) ||
        (node_cut_fixture() && (frame == 64 || frame == 67 || frame == 71 || frame == 76)) ||
        (detail_tray_fixture() && (frame == 35 || frame == 43 || frame == 51)) ||
        (layer_detail_fixture() && (frame == 63 || frame == 67 || frame == 76)) ||
        (recovery_tray_fixture() && (frame == 35 || frame == 40 || frame == 58 || frame == 62)) ||
        (project_tray_fixture() && (frame == 35 || frame == 40 || frame == 49 || frame == 53)) ||
        (project_tray_fixture() && (frame == 81 || frame == 97 || frame == 105 || frame == 111 ||
                                    frame == 142 || frame == 159 || frame == 178 || frame == 185 || frame == 197 ||
                                    frame == 229 || frame == 235 || frame == 250)) ||
        (project_save_as_fixture() && (frame == 31 || frame == 43 || frame == 45 || frame == 46 ||
                                       frame == 48 || frame == 49 || frame == 55 || frame == 60)) ||
        (node_navigation_fixture() && (frame == 44 || frame == 47)) ||
        (node_values_fixture() && (frame == 47 || frame == 60)) ||
        (node_selection_fixture() && (frame == 59 || frame == 68)) ||
        (sculpt_tools_fixture() && frame == 25) ||
        (paint_tools_fixture() && (frame == 56 || frame == 60 || frame == 77 || frame == 107)) ||
        (brush_sliders_fixture() && (frame == 16 || frame == 25 || frame == 31)) ||
        (history_branches_fixture() && (frame == 26 || frame == 47 || frame == 59)) ||
        (history_selection_fixture() && (frame == 20 || frame == 51 || frame == 69 || frame == 131 ||
                                         frame == 150 || frame == 157)) ||
        (selection_drawer_fixture() && (frame == 17 || frame == 27 || frame == 31 || frame == 49)) ||
        (selection_inspect_fixture() && (frame == 17 || frame == 21 || frame == 25 || frame == 51)) ||
        (readonly_nodes_fixture() && (frame == 17 || frame == 25 || frame == 37 || frame == 49 || frame == 68)) ||
        (node_ungroup_fixture() && (frame == 28 || frame == 33)) ||
        (node_actions_fixture() && (frame == 33 || frame == 55 || frame == 59 || frame == 72 || frame == 79)) ||
        (node_names_fixture() && (frame == 47 || frame == 74)) ||
        (layer_nodes_fixture() && frame == 23) ||
        (layer_opacity_fixture() && (frame == 23 || frame == 43 || frame == 62)) ||
        (layer_nodes_fixture() && (frame == 34 || frame == 45 || frame == 66 || frame == 85 || frame == 93 || frame == 104)) ||
        (shape_nodes_fixture() && (frame == 23 || (frame >= 106 && frame <= 109) || (frame >= 115 && frame <= 118))) ||
        (shape_weight_fixture() && (frame == 23 || frame == 36 || frame == 49 || frame == 65 || frame == 69 || frame == 78)) ||
        (joint_nodes_fixture() && (frame == 23 || frame == 31 || frame == 73 || frame == 87 || frame == 105 || frame == 125)) ||
        (joint_pose_apply_fixture() && (frame == 109 || frame == 116 || frame == 120 || frame == 123)) ||
        (material_nodes_fixture() && (frame == 23 || frame == 43 || frame == 56)) ||
        (bake_tray_fixture() && (frame == 23 || frame == 34 || frame == 41)) ||
        (material_grid_fixture() && (frame == 48 || frame == 55 || frame == 60 || frame == 64)) ||
        (uv_tools_fixture() && frame == 31) ||
        (material_membership_fixture() && (frame == 23 || frame == 32 || frame == 35 ||
                                           frame == 44 || frame == 50 || frame == 55 || frame == 61)) ||
        (skin_tray_fixture() && (frame == 26 || frame == 35)) ||
        (skin_cleanup_fixture() && (frame == 30 || frame == 37)) ||
        (rig_fit_tray_fixture() && (frame == 23 || frame == 41)) ||
        (files_tray_fixture() && (frame == 30 || frame == 35 || frame == 68 || frame == 84 || frame == 89)) ||
        (files_import_handoff_fixture() && (frame == 30 || frame == 34 || frame == 39 || frame == 51 ||
                                           frame == 65 || frame == 69 || frame == 76)) ||
        (avatar_tray_fixture() && (frame == 51 || frame == 62)) ||
        (creator_tray_fixture() && (frame == 26 || frame == 38)) ||
        (add_sculpt_fixture() && (frame == 26 || frame == 31 || frame == 44 || frame == 62 || frame == 66 || frame == 74)) ||
        (expression_tray_fixture() && (frame == 33 || frame == 49 || frame == 53 || frame == 65 || frame == 77 || frame == 81)) ||
        (node_selection_fixture() && (frame == 18 || frame == 20)) ||
        (node_batch_actions_fixture() && frame == 20);
    const bool trigger = nodes_fixture() ? frame != 19 && frame != 30 && frame != 54 && frame != 58 && workspace_target().has_value() :
        transforming ||
        ((workspace_target().has_value() || workspace_surface_point().has_value()) && !releasing_card) ||
        (cut_tray_fixture() && frame == 26) ||
        (workspace_mode() == "1" && frame >= 40 && frame <= 42);
    const bool aiming_at_flow = paint_tools_fixture() && frame >= 29 && frame <= 32;
    if (right_hand == workspace_right_pointer() && a->name == "paint_pressure" && trigger && (!aiming_at_flow || frame == 30))
      out->currentState = 1;
    return XR_SUCCESS;
  }
  if (!vrm_meta_mode().empty() && right(p->subactionPath) && a->name == "paint_pressure" && vrm_meta_key() >= 0)
    out->currentState = 1;
  if (vrm_authoring_fixture()) return XR_SUCCESS;
  if(!affine_weight_mode().empty()){
    if(right(p->subactionPath)&&a->name=="paint_pressure"&&frame>=46&&frame<=50)out->currentState=.8f;
    return XR_SUCCESS;
  }
  if(retopo_history())return XR_SUCCESS;
  if(!expression_mode().empty())return XR_SUCCESS;
  if(!editable_avatar_mode().empty())return XR_SUCCESS;
  if(!corner_uv_mode().empty()){if(corner_uv_mode()=="cancel"&&right(p->subactionPath)&&a->name=="paint_pressure"&&frame==28)out->currentState=.9f;return XR_SUCCESS;}
  if(!rig_fit_mode().empty()){if(right(p->subactionPath)&&a->name=="paint_pressure"&&frame>=44&&frame<=48)out->currentState=.8f;return XR_SUCCESS;}
  if (!attachment_mode().empty()) {
    if (right(p->subactionPath) && a->name == "paint_pressure" && frame >= 50 && frame <= 54)
      out->currentState = .8f;
    return XR_SUCCESS;
  }
  if(!projection_mode().empty()){if(right(p->subactionPath)&&a->name=="paint_pressure"&&frame>=76&&frame<=82)out->currentState=1;return XR_SUCCESS;}
  if(!canonical_conversion_mode().empty()){if(right(p->subactionPath)&&a->name=="paint_pressure"&&frame>=38&&frame<=42)out->currentState=.9f;return XR_SUCCESS;}
  if(!cage_mode().empty()){if(right(p->subactionPath)&&a->name=="paint_pressure"&&bake_cage_trigger())out->currentState=.9f;return XR_SUCCESS;}
  if(!mirror_mode().empty()){if(right(p->subactionPath)&&a->name=="paint_pressure"&&(frame==40||frame==50||frame==60||(frame==78&&mirror_mode()!="focus")))out->currentState=.9f;return XR_SUCCESS;}
  if(!import_atlas_mode().empty())return XR_SUCCESS;
  if(selection_fixture()){if(right(p->subactionPath)){if(a->name=="paint_pressure"&&(frame==18||frame==22||frame==26||frame==36))out->currentState=.9f;if(a->name=="canvas_grab"&&frame>=25&&frame<=27)out->currentState=1;}return XR_SUCCESS;}
  if(mixed_skin()){
    if(right(p->subactionPath)){
      if(a->name=="paint_pressure"&&(frame==34||skin_step()==22))out->currentState=.9f;
      if(a->name=="canvas_grab"&&frame>=33&&frame<=35)out->currentState=1.f;
    }
    return XR_SUCCESS;
  }
  if (right(p->subactionPath)) {
    bool stroke =
        (frame >= 2 && frame <= 5) ||
        (!getenv("DOME_XR_FIXTURE_SCENE") && frame >= 13 && frame <= 18);
    if(getenv("DOME_XR_FIXTURE_SCENE"))stroke=stroke||color_slider_channel(frame,22)>=0;
    if(pbr_preview_fixture())stroke=frame==12||frame==26;
    if (getenv("DOME_XR_FIXTURE_PAINT"))
      // Frame22 deliberately drops controller tracking in the generic runtime.
      // Paint after the recovered neutral frame so the real release guard stays
      // exercised instead of discarding the only blue pressure sample.
      stroke = (frame >= 2 && frame <= 5) || (frame == 24);
    if (getenv("DOME_XR_FIXTURE_CONTROLS"))
      stroke = frame == 19;
    if (getenv("DOME_XR_FIXTURE_UV"))
      stroke = frame == 14 || frame == 20;
    if (const auto mode=getenv("DOME_XR_FIXTURE_NORMAL_DOMAIN"))
      stroke = frame==15 || frame==18 || (std::string_view(mode)!="focus" && frame==26);
    if (getenv("DOME_XR_FIXTURE_LAYERS"))
      stroke = frame >= 18 && frame <= 20;
    if (getenv("DOME_XR_FIXTURE_RESTART"))
      stroke = (frame >= 2 && frame <= 5) || (frame >= 13 && frame <= 18) ||
               frame == 25;
    if (auto mode = voxel_mode(); !mode.empty())
      stroke = frame == 16 || (mode == "cancel" && frame == 18);
    if(auto mode=bake_mode();!mode.empty())stroke=frame==18||(mode=="cancel"&&frame==20);
    if(!skin_mode().empty())stroke=frame==22||(skin_mode()=="volume"&&frame==28);
    if (auto mode = retopo_mode(); !mode.empty()) {
      auto step = retopo_stage();
      stroke = color_slider_channel(retopo_step,14)>=0 ||
               (mode!="committed" && (step==32 || (mode=="focus" ? (step>=36 && step<=41) || step==48 || step==52
                                                                                 : step==36 || step==40)));
    }
    if(!cut_mode().empty())stroke=cut_stage()==24;
    if(auto mode=mask_mode();!mode.empty()) {
      auto step=mask_step;stroke=step==20 || step==26 || step==32 || step==56 || step==58 || step==62 || (mode=="focus" && step>=36 && step<=41);
    }
    if(auto mode=resolution_mode();!mode.empty())stroke=(mode!="noop" && frame==18) || ((mode=="accept" || mode=="cancel" || mode=="noop") && frame==22);
    if(auto mode=procedural_mode();!mode.empty())stroke=mode!="accept" && (frame==18 || (mode=="cancel" && frame==22));
    if(auto mode=bake_policy_mode();!mode.empty()){const auto step=bake_policy_stage();stroke=(bake_projection_mode()&&(frame==18||frame==20))||step==18||(mode!="focus"&&step==20);}
    if(auto mode=polygon_mode();!mode.empty()){
      const bool restore=mode.starts_with("restore");
      stroke=restore?((mode!="restore-default"&&polygon_stage()==18)||polygon_stage()==22):
        mode=="noop"?false:polygon_stage()==22||(mode=="focus"&&polygon_stage()>=28&&polygon_stage()<=32);
      if(polygon_color_conversion())stroke=polygon_step==18||polygon_step==22;
    }
    if(!affine_contact_mode().empty())stroke=frame>=8&&frame<=18;
    bool correct =
        a->name == (ink() && frame >= 13 ? "tip_force" : "paint_pressure");
    if (stroke && correct) {
      out->currentState = .9f;
      if (!retopo_mode().empty()&&retopo_stage()>13) count("retopo_pressure_samples");
      if(!polygon_mode().empty())count("polygon_pressure_samples");
      if (!cut_mode().empty()) count("cut_slider_samples");
      if (!mask_mode().empty()) count("mask_pressure_samples");
      count(a->name == "tip_force" ? "tip_pressure_samples"
                                   : "trigger_pressure_samples");
    }
  }
  return XR_SUCCESS;
}
FN(GetActionStateVector2f, XrSession, const XrActionStateGetInfo *p,
   XrActionStateVector2f *out) {
  auto a = reinterpret_cast<Action *>(p->action);
  if (workspace_fixture()) {
    out->isActive = XR_TRUE;
    out->currentState = {};
    if (avatar_tray_fixture() && !right(p->subactionPath) && a->name == "left_stick") {
      const auto sector = avatar_tray_sector();
      if (sector >= 0) {
        const auto angle = sector * 3.14159265358979323846f / 6;
        out->currentState = {std::cos(angle), std::sin(angle)};
      }
    }
    return XR_SUCCESS;
  }
  if (vrm_authoring_fixture()) {
    const int sector = gaze_fixture() ? gaze_sector() : head_camera_fixture() ? head_camera_sector() : visibility_fixture() ? visibility_sector()
        : !vrm_meta_mode().empty() ? vrm_meta_sector()
        : !vrm_view_settings_mode().empty() ? vrm_view_settings_sector()
        : !constraint_mode().empty() ? constraint_sector()
        : spring_structure_mode().empty() ? spring_settings_sector() : spring_structure_sector();
    const float angle = sector * 3.14159265358979323846f / 6;
    out->isActive = XR_TRUE;
    out->currentState = right(p->subactionPath) && a->name == "right_stick" && sector >= 0
        ? XrVector2f{std::cos(angle), std::sin(angle)} : XrVector2f{0, 0};
    return XR_SUCCESS;
  }
  out->isActive = XR_TRUE;
  if(!affine_weight_mode().empty()){
    const int sector=frame==9||frame==10?8:frame==11||frame==12?10:
                     frame==13||frame==14?5:frame==15||frame==16?10:frame==17||frame==18?0:-1;
    const float angle=sector*3.14159265358979323846f/6;
    out->currentState=right(p->subactionPath)&&a->name=="right_stick"&&sector>=0?
        XrVector2f{std::cos(angle),std::sin(angle)}:XrVector2f{0,0};
    return XR_SUCCESS;
  }
  if(retopo_history()){
    out->currentState={0,0};
    if(right(p->subactionPath)&&a->name=="right_stick"){
      int sector=(frame==43||frame==44)?2:(frame==47||frame==48)?(retopo_mode()=="history-cancel"?11:10):-1;
      if(sector>=0){const float angle=sector*6.283185307f/12;out->currentState={std::cos(angle),std::sin(angle)};}
    }
    return XR_SUCCESS;
  }
  if(!canonical_conversion_mode().empty()){int sector=canonical_conversion_sector();float angle=sector*3.14159265358979323846f/6;out->currentState=right(p->subactionPath)&&a->name=="right_stick"&&sector>=0?XrVector2f{std::cos(angle),std::sin(angle)}:XrVector2f{0,0};return XR_SUCCESS;}
  if(!expression_mode().empty()){int sector=expression_sector();float angle=sector*3.14159265358979323846f/6;out->currentState=right(p->subactionPath)&&a->name=="right_stick"&&sector>=0?XrVector2f{std::cos(angle),std::sin(angle)}:XrVector2f{0,0};return XR_SUCCESS;}
  if(!cage_mode().empty()){int sector=cage_sector();float angle=sector*3.14159265358979323846f/6;out->currentState=right(p->subactionPath)&&a->name=="right_stick"&&sector>=0?XrVector2f{std::cos(angle),std::sin(angle)}:XrVector2f{0,0};return XR_SUCCESS;}
  if(!mirror_mode().empty()){int sector=mirror_sector();float angle=sector*3.14159265358979323846f/6;out->currentState=right(p->subactionPath)&&a->name=="right_stick"&&sector>=0?XrVector2f{std::cos(angle),std::sin(angle)}:XrVector2f{0,0};return XR_SUCCESS;}
  if(!rig_fit_mode().empty()){int sector=rig_fit_sector();float angle=sector*3.14159265358979323846f/6;out->currentState=right(p->subactionPath)&&a->name=="right_stick"&&sector>=0?XrVector2f{std::cos(angle),std::sin(angle)}:XrVector2f{0,0};return XR_SUCCESS;}
  if (!attachment_mode().empty()) {
    const int sector = attachment_sector();
    const float angle = sector * 3.14159265358979323846f / 6;
    out->currentState = right(p->subactionPath) && a->name == "right_stick" && sector >= 0 ?
        XrVector2f{std::cos(angle), std::sin(angle)} : XrVector2f{0, 0};
    return XR_SUCCESS;
  }
  if(!projection_mode().empty()){int sector=projection_sector();float angle=sector*3.14159265358979323846f/6;out->currentState=right(p->subactionPath)&&a->name=="right_stick"&&sector>=0?XrVector2f{std::cos(angle),std::sin(angle)}:XrVector2f{0,0};return XR_SUCCESS;}
  if(!import_atlas_mode().empty()){
    int sector=import_atlas_sector();float angle=sector*3.14159265358979323846f/6;
    out->currentState=right(p->subactionPath)&&a->name=="right_stick"&&sector>=0?XrVector2f{std::cos(angle),std::sin(angle)}:XrVector2f{0,0};return XR_SUCCESS;
  }
  if(!corner_uv_mode().empty()){
    out->currentState={0,0};if(right(p->subactionPath)&&a->name=="right_stick"){
      int sector=-1;if(frame==9||frame==10)sector=8;if(frame==11||frame==12)sector=9;if(frame==13||frame==14)sector=3;
      if(sector>=0){float angle=sector*6.28318530718f/12;out->currentState={std::cos(angle),std::sin(angle)};}
      if(frame>=18&&frame<=22)out->currentState={-1,0};
    }return XR_SUCCESS;
  }
  if(auto mode=editable_avatar_mode();!mode.empty()){
    out->currentState={0,0};if(!right(p->subactionPath)||a->name!="right_stick")return XR_SUCCESS;
    if(mode=="recover"){if(frame==9||frame==10)out->currentState={-1,0};return XR_SUCCESS;}
    if(frame==9||frame==10||frame==23||frame==24)out->currentState={-.8660254f,-.5f};
    if(frame==13||frame==14){
      if(mode=="project")out->currentState={.8660254f,.5f};
      else if(mode=="512")out->currentState={.5f,-.8660254f};
      else if(mode=="1024")out->currentState={.8660254f,-.5f};
      else out->currentState={-1,0};
    }
    if(frame==19||frame==20)out->currentState={-1,0};
    if(frame==27||frame==28)out->currentState={-.8660254f,-.5f};
    return XR_SUCCESS;
  }
  if(pbr_preview_fixture()){out->currentState=right(p->subactionPath)&&a->name=="right_stick"?(frame==15||frame==16?XrVector2f{.8660254f,.5f}:frame==29||frame==30?XrVector2f{1,0}:XrVector2f{0,0}):XrVector2f{0,0};return XR_SUCCESS;}
  if(selection_fixture()){out->currentState=right(p->subactionPath)&&frame>=9&&frame<=12?XrVector2f{.8660254f,-.5f}:XrVector2f{0,0};return XR_SUCCESS;}
  if(!affine_contact_mode().empty()){out->currentState={0,0};return XR_SUCCESS;}
  out->currentState = right(p->subactionPath) && a->name == "right_stick" &&
                              frame >= 9 && frame <= 10
                          ? XrVector2f{.8660254f, .5f}
                          : XrVector2f{0, 0};
  if (getenv("DOME_XR_FIXTURE_FILES") && right(p->subactionPath) &&
      a->name == "right_stick") {
    if (frame == 25 || frame == 26)
      out->currentState = {-1, 0};
    if (frame == 29 || frame == 30)
      out->currentState = {-.8660254f, -.5f};
    // The main-page sector opens Export options. Release/re-arm, then
    // explicitly choose Strict glTF on the current policy page.
    if (frame == 33 || frame == 34)
      out->currentState = {1, 0};
  }
  if (getenv("DOME_XR_FIXTURE_SCENE") && right(p->subactionPath) &&
      a->name == "right_stick") {
    if (frame == 9 || frame == 10)
      out->currentState = {-.5f, -.8660254f};
    if (frame == 11 || frame == 12)
      out->currentState = {1, 0};
    if (frame == 17 || frame == 18)
      out->currentState = {0, -1};
    if (frame == 19 || frame == 20)
      out->currentState = {1, 0};
  }
  if (getenv("DOME_XR_FIXTURE_PAINT") && right(p->subactionPath) &&
      a->name == "right_stick") {
    if (frame == 9 || frame == 10)
      out->currentState = {0, -1};
    if (frame == 11 || frame == 12)
      out->currentState = {0, 1};
    if (frame == 13 || frame == 14)
      out->currentState = {.8660254f, -.5f};
    if (frame == 15 || frame == 16)
      out->currentState = {0, -1};
    // Paint controls now expose projection first; its presets cell reaches
    // the original colour palette. Exercise both real submenu transitions.
    if (frame == 17 || frame == 18)
      out->currentState = {0, -1};
    if (frame == 19 || frame == 20)
      out->currentState = {.5f, .8660254f};
  }
  if (getenv("DOME_XR_FIXTURE_CONTROLS") && right(p->subactionPath) &&
      a->name == "right_stick") {
    if (frame == 9 || frame == 10)
      out->currentState = {0, -1};
    if (frame == 11 || frame == 12)
      out->currentState = {-.5f, .8660254f};
    if (frame >= 14 && frame <= 18)
      out->currentState = {1, 0};
  }
  if (getenv("DOME_XR_FIXTURE_UV") && right(p->subactionPath) &&
      a->name == "right_stick") {
    if (frame == 9 || frame == 10)
      out->currentState = {0, -1};
    if (frame == 11 || frame == 12)
      out->currentState = {-.8660254f, -.5f};
    if (frame >= 15 && frame <= 18)
      out->currentState = {-1, 0};
    if(getenv("DOME_XR_FIXTURE_NORMAL_DOMAIN"))
      out->currentState=frame>=20&&frame<=23?XrVector2f{-1,0}:frame>=15?XrVector2f{0,0}:out->currentState;
  }
  if (getenv("DOME_XR_FIXTURE_LAYERS") && right(p->subactionPath) &&
      a->name == "right_stick") {
    if (frame == 9 || frame == 10)
      out->currentState = {-.5f, -.8660254f};
    if (frame == 11 || frame == 12)
      out->currentState = {.8660254f, -.5f};
    if (frame == 13 || frame == 14)
      out->currentState = {1, 0};
  }
  if (auto mode = voxel_mode(); !mode.empty() && right(p->subactionPath) &&
      a->name == "right_stick") {
    out->currentState = {0, 0};
    if (frame == 9 || frame == 10) out->currentState = {-.5f, -.8660254f};
    if (frame == 11 || frame == 12) out->currentState = {0, -1};
    if (frame == 13 || frame == 14) out->currentState = {.8660254f, .5f};
    if (mode == "undo" && frame >= 44 && frame <= 46)
      out->currentState = {-.5f, .8660254f};
  }
  if(auto mode=bake_mode();!mode.empty() && right(p->subactionPath) && a->name=="right_stick"){
    out->currentState={0,0};
    if(frame==9||frame==10)out->currentState={-.5f,-.8660254f};
    if(frame==11||frame==12)out->currentState={0,-1};
    if(frame==13||frame==14)out->currentState={-1,0};
    if(frame==15||frame==16)out->currentState={.8660254f,.5f};
    if((mode=="accept"||mode=="undo") && frame>=21 && frame<=24)out->currentState={0,1};
    if(mode=="undo"&&(frame==43||frame==44))out->currentState={-.5f,.8660254f};
  }
  if(!skin_mode().empty() && right(p->subactionPath) && a->name=="right_stick") {
    out->currentState={0,0};
    const auto step=skin_step();
    if(step==9 || step==10)out->currentState={-.5f,-.8660254f};
    if(step==11 || step==12 || step==15 || step==16)out->currentState={.5f,-.8660254f};
    if(step==13 || step==14)out->currentState={-.8660254f,.5f};
    if(step==17 || step==18)out->currentState={.8660254f,-.5f};
    if(step==19 || step==20)out->currentState={.8660254f,.5f};
    if(step==25 || step==26)out->currentState={-.8660254f,-.5f};
    if(skin_mode()=="volume"){
      if(step==25||step==26)out->currentState={.5f,.8660254f};
      if(step==31||step==32)out->currentState={-.8660254f,-.5f};
    }
    if(mixed_skin()&&frame>=9&&frame<=12)out->currentState={.8660254f,-.5f};
  }
  if (!retopo_mode().empty() && right(p->subactionPath) && a->name=="right_stick") {
    auto step=retopo_stage();
    out->currentState={0,0};
    if(step==9 || step==10 || step==19 || step==20) out->currentState={0,-1};
    if(step==11 || step==12) out->currentState={1,0};
    if(step==15 || step==16 || step==17 || step==18) out->currentState={-.5f,-.8660254f};
    if(step==21 || step==22) out->currentState={.8660254f,-.5f};
    if(step==23 || step==24 || step==27 || step==28) out->currentState={1,0};
    if(step>=57 && step<=61) out->currentState={.5f,.8660254f};
    if(step>=62 && step<=65) out->currentState={.5f,-.8660254f};
  }
  if(!cut_mode().empty()&&right(p->subactionPath)&&a->name=="right_stick"){
    auto step=cut_stage();out->currentState={0,0};
    if(cut_held()&&cut_step<28){
      int sector=-1;
      if(cut_step==9||cut_step==10||cut_step==24||cut_step==25)sector=8;
      if(cut_step==11||cut_step==12||cut_step==13||cut_step==14)sector=9;
      if(cut_step==15||cut_step==16)sector=0;
      if(cut_step==18||cut_step==19)sector=1;
      if(cut_step==21||cut_step==22)sector=3;
      if(cut_step==27)sector=4;
      if(sector>=0){const float angle=sector*6.283185307f/12;out->currentState={std::cos(angle),std::sin(angle)};}
    }
    if(step==9||step==10)out->currentState={-.5f,-.8660254f};
    if(step==11||step==12)out->currentState={0,-1};
    if(step==13||step==14)out->currentState={-.5f,.8660254f};
    if(step==15||step==16)out->currentState={1,0};
    if(step==19||step==20||(step>=29&&step<=32))out->currentState={-.8660254f,-.5f};
    if(step==21||step==22)out->currentState={.8660254f,.5f};
  }
  if(!mask_mode().empty() && right(p->subactionPath) && a->name=="right_stick") {
    auto step=mask_step;out->currentState={0,0};
    int sector=-1;
    if(step==9 || step==10 || step==47 || step==48) sector=8;
    if(step==11 || step==12 || step==13 || step==14 || step==49 || step==50 || step==51 || step==52) sector=11;
    if(step==15 || step==16) sector=6;
    if(step==17 || step==18) sector=2;
    if(step==23 || step==24) sector=1;
    if(step==29 || step==30 || (step>=68 && step<=69) || (step>=77 && step<=80)) sector=0;
    if(step==71 || step==72) sector=8;
    if(step==73 || step==74 || step==75 || step==76) sector=11;
    if(step==53 || step==54) sector=10;
    if(step==65 || step==66) sector=3;
    if(step==85 || step==86) sector=4;
    if(sector>=0) {float angle=sector*6.28318530718f/12;out->currentState={std::cos(angle),std::sin(angle)};}
    report["mask_vectors"][std::to_string(step)]={out->currentState.x,out->currentState.y};
  }
  if(!bake_policy_mode().empty() && right(p->subactionPath) && a->name=="right_stick") {
    out->currentState={0,0};int sector=-1;const auto step=bake_policy_stage();
    if(step==9 || step==10)sector=8;
    if(step==11 || step==12)sector=9;
    if(step==13 || step==14)sector=6;
    if(step==15 || step==16)sector=bake_projection_mode()&&frame<=20?0:bake_color_mode()?9:11;
    if(step==23 || step==24)sector=3;
    if(sector>=0){float angle=sector*6.28318530718f/12;out->currentState={std::cos(angle),std::sin(angle)};}
  }
  if(auto mode=procedural_mode();!mode.empty() && right(p->subactionPath) && a->name=="right_stick") {
    out->currentState={0,0};int sector=-1;
    if(frame==9 || frame==10)sector=8;
    if(frame==11 || frame==12)sector=11;
    if(frame==13 || frame==14)sector=9;
    if(frame==15 || frame==16)sector=mode=="accept"?6:4;
    if(sector>=0){float angle=sector*6.28318530718f/12;out->currentState={std::cos(angle),std::sin(angle)};}
  }
  if(!resolution_mode().empty() && right(p->subactionPath) && a->name=="right_stick") {
    out->currentState={0,0};int sector=-1;
    if(frame==9 || frame==10)sector=8;
    if(frame==11 || frame==12)sector=11;
    if(frame==13 || frame==14)sector=7;
    if(sector>=0){float angle=sector*6.28318530718f/12;out->currentState={std::cos(angle),std::sin(angle)};}
  }
  if(auto mode=polygon_mode();!mode.empty()&&right(p->subactionPath)&&a->name=="right_stick"){
    int sector=-1;auto step=polygon_stage();
    if(step==9||step==10)sector=8;
    if(step==11||step==12)sector=9;
    if(step==13||step==14)sector=2;
    if(step==15||step==16||step==19||step==20)sector=0;
    if(step>=25&&step<=27)sector=mode=="focus"?4:mode=="noop"?10:7;
    if(step>=28&&step<=30)sector=mode=="cancel"?11:10;
    out->currentState={0,0};if(sector>=0){float a=sector*6.28318530718f/12;out->currentState={std::cos(a),std::sin(a)};}
  }
  return XR_SUCCESS;
}
FN(GetActionStatePose, XrSession, const XrActionStateGetInfo *,
   XrActionStatePose *p) {
  p->isActive = XR_TRUE;
  return XR_SUCCESS;
}
FN(GetCurrentInteractionProfile, XrSession, XrPath hand,
   XrInteractionProfileState *p) {
  p->interactionProfile =
      path(right(hand) && ink()
               ? "/interaction_profiles/logitech/mx_ink_stylus_logitech"
               : "/interaction_profiles/meta/touch_controller_plus");
  return XR_SUCCESS;
}
FN(LocateSpace, XrSpace handle, XrSpace, XrTime, XrSpaceLocation *p) {
  auto s = reinterpret_cast<Space *>(handle);
  p->locationFlags = XR_SPACE_LOCATION_POSITION_VALID_BIT |
                     XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
  if (workspace_fixture()) {
    p->pose.orientation = {0, 0, 0, 1};
    if (joint_nodes_fixture() && !joint_pose_apply_fixture() && s->action && right(s->hand) && frame == 108) {
      p->locationFlags = 0;
      report["joint_pose_tray_tracking_loss"] = true;
    }
    if (joint_nodes_fixture() && !joint_pose_apply_fixture() && s->action && right(s->hand) && frame >= 44 && frame <= 46) {
      p->locationFlags = 0;
      report["weight_tray_holder_lost"] = true;
    }
    if (shape_nodes_fixture() && s->action && right(s->hand) && frame >= 36 && frame <= 40) {
      p->locationFlags = 0;
      report["shape_tray_holder_lost"] = true;
    }
    if (mounted_projection_fixture() && s->action && right(s->hand) && frame >= 59 && frame <= 61) {
      p->locationFlags = 0;
      report["mounted_projection_holder_lost"] = true;
    }
    if (node_values_fixture() && s->action && right(s->hand) && frame >= 49 && frame <= 52) {
      p->locationFlags = 0;
      report["numeric_tray_holder_lost"] = true;
    }
    if (node_navigation_fixture() && s->action && right(s->hand) && frame >= 35 && frame <= 37) {
      p->locationFlags = 0;
      report["parent_tray_holder_lost"] = true;
    }
    if (project_tray_fixture() && s->action && right(s->hand) && frame >= 221 && frame <= 223) {
      p->locationFlags = 0;
      report["projects_tray_holder_lost"] = true;
    }
    if (recovery_tray_fixture() && s->action && right(s->hand) && frame >= 44 && frame <= 46) {
      p->locationFlags = 0;
      report["recovery_tray_holder_lost"] = true;
    }
    if (files_tray_fixture() && s->action && right(s->hand) && frame >= 52 && frame <= 54) {
      p->locationFlags = 0;
      report["export_tray_holder_lost"] = true;
    }
    if (node_names_fixture() && s->action && right(s->hand) && frame >= 33 && frame <= 35) {
      p->locationFlags = 0;
      report["name_tray_holder_lost"] = true;
    }
    if (selection_inspect_fixture() && s->action && right(s->hand) && frame >= 36 && frame <= 38) {
      p->locationFlags = 0;
      report["selection_tray_holder_lost"] = true;
    }
    if (history_selection_fixture() && s->action && right(s->hand) && frame >= 117 && frame <= 119) {
      p->locationFlags = 0;
      report["history_tray_holder_lost"] = true;
    }
    if (avatar_tray_fixture() && s->action && right(s->hand) && frame >= 34 && frame <= 36) {
      p->locationFlags = 0;
      report["avatar_apply_holder_lost"] = true;
    }
    if (sculpt_tools_fixture() && s->action && right(s->hand) && frame >= 49 && frame <= 51) {
      p->locationFlags = 0;
      report["sculpt_mask_holder_lost"] = true;
    }
    if (paint_layer_handoff_fixture() && s->action && right(s->hand) && frame >= 16 && frame <= 18) {
      p->locationFlags = 0;
      report["paint_layer_holder_lost"] = true;
    }
    if ((uv_handoff_fixture() || uv_remount_fixture()) && s->action && right(s->hand) && (frame == 37 || frame == 38)) {
      p->locationFlags = 0;
      report["uv_original_controller_lost"] = true;
    }
    if (cut_owner_recovery_fixture() && s->action && right(s->hand) && frame >= 50 && frame <= 55) {
      p->locationFlags = 0;
      report["cut_holder_tracking_lost"] = true;
    }
    if (skin_cleanup_fixture() && s->action && right(s->hand) && frame >= 41 && frame <= 45) {
      p->locationFlags = 0;
      report["skin_tray_holder_lost"] = true;
    }
    if (layer_detail_fixture() && s->action && right(s->hand) && frame >= 53 && frame <= 56) {
      p->locationFlags = 0;
      report["layer_detail_holder_lost"] = true;
    }
    if (!s->action) p->pose.position = {0, 1.6f, 0};
    else if (right(s->hand)) {
      p->pose.position = {node_values_fixture() ? -.17f : .10f, 1.36f, -.53f};
      if (s->action->name == "aim_pose" && workspace_right_pointer())
        if (const auto target = workspace_target())
          p->pose.position = {-.15f + ((*target)[0] - .5f) * .402f, 1.52f + (.5f - (*target)[1]) * .402f, -.40f};
    }
    else {
      // Keep the idle Selection pointer outside both meshes' touch range.
      p->pose.position = node_navigation_fixture() || (uv_handoff_fixture() && frame >= 34) ||
          (uv_remount_fixture() && frame >= 39) ||
          (cut_owner_recovery_fixture() && frame >= 54) || (bake_tray_fixture() && frame >= 49) ||
          (skin_cleanup_fixture() && frame >= 44) || (rig_fit_tray_fixture() && frame >= 49) ||
          (detail_tray_fixture() && frame >= 57) || (creator_tray_fixture() && frame >= 45 && frame < 74) ||
          ((add_sculpt_fixture() || node_actions_fixture() || node_ungroup_fixture() ||
            files_import_handoff_fixture() || files_tray_fixture() ||
            material_grid_fixture() || material_membership_fixture() || projection_tray_fixture() ||
            expression_tray_fixture() || avatar_tray_fixture() || sculpt_tools_fixture() || paint_layer_handoff_fixture() ||
            joint_nodes_fixture() || shape_nodes_fixture() || mounted_projection_fixture() ||
            project_tray_fixture() || recovery_tray_fixture() || node_names_fixture() || selection_inspect_fixture() ||
            history_selection_fixture()) &&
           workspace_right_pointer()) ?
          XrVector3f{-.10f, 1.36f, -.53f}
          : XrVector3f{selection_drawer_fixture() ? -.55f : -.16f, 1.48f, -.83f};
      if (node_values_fixture() && workspace_right_pointer())
        p->pose.position = {.20f, 1.36f, -.53f};
      if ((projection_tray_fixture() || mounted_projection_fixture()) && s->action->name == "grip_pose") {
        if (mounted_projection_fixture()) {
          if (frame >= 32 && frame <= 35) p->pose.position = {0, 1.48f, .65f};
          if (frame >= 44 && frame <= 48) p->pose.position = {.035f, 1.48f, -.85f};
          if (frame >= 52 && frame <= 58) p->pose.position = {0, 1.48f, -.85f};
        } else {
          if (frame >= 40 && frame <= 43) p->pose.position = {0, 1.48f, .65f};
          if (frame >= 52 && frame <= 58) p->pose.position = {0, 1.48f, -.85f};
        }
      }
      if (node_drag_fixture() && s->action->name == "grip_pose") {
        if (frame >= 18 && frame <= 21) p->pose.position = {-.06f, 1.51f, -.81f};
        if (frame >= 28 && frame <= 32) p->pose.orientation = {0, .38268343f, 0, .92387953f};
        if (frame >= 38 && frame <= 40) p->pose.position = {-.264f, 1.528f, -.950f};
      }
      if (s->action->name == "aim_pose" && !workspace_right_pointer()) {
        const auto target = workspace_target();
        if (target) p->pose.position = {(node_values_fixture() ? -.12f : .15f) + ((*target)[0] - .5f) * .402f,
                                        1.52f + (.5f - (*target)[1]) * .402f, -.40f};
      }
      if (cut_tray_fixture() && frame == 26) {
        if (s->action->name == "aim_pose") p->pose.position = {-.40f, 1.48f, -.40f};
        if (s->action->name == "grip_pose") {
          p->pose.position = {.05f, 1.48f, -.85f};
          p->pose.orientation = {0, .70710678f, 0, .70710678f};
        }
      }
      if (const auto point = workspace_surface_point()) p->pose.position = *point;
    }
    return XR_SUCCESS;
  }
  if (!vrm_meta_mode().empty()) {
    using namespace dome::detail;
    p->pose.orientation = {0, 0, 0, 1};
    p->pose.position = s->action ? XrVector3f{right(s->hand) ? 0.f : -.3f, 1.48f, -.48f}
                                 : XrVector3f{0, 1.6f, 0};
    if (s->action && right(s->hand) && s->action->name == "aim_pose") {
      if (const auto key = vrm_meta_key(); key >= 0) {
        const auto u = spatial_text_left + (key % spatial_text_columns + .5f) * spatial_text_cell_w;
        const auto v = spatial_text_top + (key / spatial_text_columns + .5f) * spatial_text_cell_h;
        p->pose.position = {(u - .5f) * .6f, 1.54f + (.5f - v) * .6f, -.4f};
      }
    }
    return XR_SUCCESS;
  }
  if(!canonical_conversion_mode().empty()){
    p->pose.orientation={0,0,0,1};p->pose.position=s->action?XrVector3f{right(s->hand)?0.f:-.3f,1.48f,-.48f}:XrVector3f{0,1.6f,0};
    if(s->action&&right(s->hand)&&s->action->name=="aim_pose"&&frame>=38&&frame<=42){
      const float x=canonical_conversion_mode()=="cancel"?170:320,y=canonical_conversion_mode()=="cancel"?609:492;
      p->pose.position={(x/640-.5f)*.6f,1.56f+(.5f-y/640)*.6f,-.3f};
    }
    return XR_SUCCESS;
  }
  if(!expression_mode().empty()){p->pose.orientation={0,0,0,1};p->pose.position=s->action?XrVector3f{right(s->hand)?0.f:-.3f,1.48f,-.5f}:XrVector3f{0,1.6f,0};return XR_SUCCESS;}
  if(!cage_mode().empty()){
    p->pose.orientation={0,0,0,1};p->pose.position=s->action?XrVector3f{right(s->hand)?0.f:-.3f,1.48f,-.48f}:XrVector3f{0,1.6f,0};
    if(s->action&&right(s->hand)&&s->action->name=="aim_pose"&&bake_cage_trigger()){
      float x=frame==38?100+420*float(dome::bake_distance_to_unit(bake_recipe_fixture()?40:100)):frame==56?(bake_recipe_fixture()?320:520):170;
      float y=frame==38?210:frame==56?(bake_recipe_fixture()?432:320):609;
      if(frame==38&&getenv("DOME_XR_FIXTURE_MTOON_BAKE")){x=415;y=420;}
      if(frame==53){x=105;y=240;}
      if(frame==74){x=520;y=bake_mask_fixture()?420:350;}
      p->pose.position={(x/640-.5f)*.6f,1.56f+(.5f-y/640)*.6f,-.3f};
    }
    return XR_SUCCESS;
  }
  if(!mirror_mode().empty()){
    p->pose.orientation={0,0,0,1};p->pose.position=s->action?XrVector3f{right(s->hand)?0.f:-.3f,1.48f,-.5f}:XrVector3f{0,1.6f,0};
    if(s->action&&right(s->hand)&&frame>=38){
      const bool refined=mirror_method()==3;
      float x=100+420*(refined?.75f:mirror_method()*.5f),y=240;
      if(frame>=48){
        const bool centred=refined||getenv("DOME_XR_FIXTURE_MIRROR_CENTERED");
        x=100+420*(centred?.5f:float(.5+.5*std::log1p(70.)/std::log1p(1e9)));y=320;
      }
      if(frame>=58){x=240;y=400;}
      if(frame>=76){x=mirror_mode()=="cancel"?170:470;y=609;}
      p->pose.position={(x/640-.5f)*.6f,1.56f+(.5f-y/640)*.6f,-.43f};
    }
    return XR_SUCCESS;
  }
  if(!rig_fit_mode().empty()){p->pose.orientation={0,0,0,1};p->pose.position=s->action?(right(s->hand)&&frame>=44?XrVector3f{.01f,2.48f,-.85f}:XrVector3f{right(s->hand)?0.f:-.3f,1.48f,-.5f}):XrVector3f{0,1.6f,0};return XR_SUCCESS;}
  if (const auto mode = attachment_mode(); !mode.empty()) {
    p->pose.orientation = {0, 0, 0, 1};
    const bool owner = s->action && right(s->hand);
    if (owner && mode == "tracking" && frame >= 47 && frame <= 50) {
      p->locationFlags = 0;
      report["attachment_tracking_loss"] = true;
      count("tracking_losses");
    }
    p->pose.position = s->action ? XrVector3f{owner ? (frame >= 50 ? .13f : 0.f) : -.3f,
        owner && frame >= 50 ? 1.62f : 1.48f, -.5f} : XrVector3f{0, 1.6f, 0};
    return XR_SUCCESS;
  }
  if(!projection_mode().empty()){p->pose.orientation={0,0,0,1};p->pose.position=s->action?XrVector3f{right(s->hand)?0.f:-.3f,1.48f,frame>=72?-.85f:-.5f}:XrVector3f{0,1.6f,0};return XR_SUCCESS;}
  if(!import_atlas_mode().empty()){p->pose.orientation={0,0,0,1};p->pose.position=s->action?XrVector3f{right(s->hand)?0.f:-.3f,1.48f,-.5f}:XrVector3f{0,1.6f,0};return XR_SUCCESS;}
  if(!affine_weight_mode().empty()){
    p->pose.orientation={0,0,0,1};
    // After the fixture's reference-space change, the same physical point is
    // expressed 20 cm to the left in the new stage coordinates.
    const float shift=frame>=43?.2f:0;
    p->pose.position=s->action?XrVector3f{(right(s->hand)?.35f:-.3f)-shift,1.42f,-.77f}
                             :XrVector3f{-shift,1.6f,0};
    return XR_SUCCESS;
  }
  if(selection_fixture()){
    p->pose.orientation={0,0,0,1};
    if(!s->action)p->pose.position={0,1.6f,0};
    else if(!right(s->hand))p->pose.position={-.8f,1.4f,-.4f};
    else if(frame>=16&&frame<=19)p->pose.position={.602f,1.844f,-.7f};
    else if(frame>=34)p->pose.position={.34f,1.824f,-.61f};
    else p->pose.position={frame>=25?.16f:-.16f,1.48f,-.83f};
    return XR_SUCCESS;
  }
  if(mixed_skin()){
    p->pose.orientation={0,0,0,1};
    p->pose.position=s->action?XrVector3f{right(s->hand)?.045f:-.3f,1.48f,-.48f}:XrVector3f{0,1.6f,0};
    if(s->action&&right(s->hand)&&frame>=31&&frame<=37){
      const auto *point=getenv("DOME_XR_FIXTURE_ACCESSORY_POINT");
      float x=0,y=0,z=0;
      if(!point||std::sscanf(point,"%f %f %f",&x,&y,&z)!=3)return XR_ERROR_VALIDATION_FAILURE;
      p->pose.position={x,1.48f+y,-.85f+z};
    }
    if(s->action&&right(s->hand)&&s->action->name=="aim_pose"&&skin_step()==22)
      p->pose.position={.045f+(415.f/640-.5f)*.6f,1.56f+(.5f-300.f/640)*.6f,-.3f};
    return XR_SUCCESS;
  }
  if (frame == (getenv("DOME_XR_FIXTURE_SCENE")?29:22) && editable_avatar_mode().empty() && !pbr_preview_fixture() && !getenv("DOME_XR_FIXTURE_NORMAL_DOMAIN") && affine_contact_mode().empty() && (polygon_mode().empty()&&corner_uv_mode().empty()) && bake_policy_mode().empty() && procedural_mode().empty() && resolution_mode().empty() && s->action && voxel_mode() != "focus" && bake_mode().empty() && skin_mode().empty() && retopo_mode().empty() && mask_mode().empty() && cut_mode().empty()) {
    p->locationFlags = 0;
    count("tracking_losses");
  }
  p->pose.orientation = {0, 0, 0, 1};
  if(!affine_contact_mode().empty()){p->pose.position=s->action?XrVector3f{right(s->hand)?0.f:-.3f,1.48f,-.85f}:XrVector3f{0,1.6f,0};return XR_SUCCESS;}
  if (s->reference == XR_REFERENCE_SPACE_TYPE_VIEW && !s->action)
    p->pose.position = {tracked_head_x(), 1.6f, 0};
  else
    p->pose.position = {(right(s->hand) ? float((frame % 5) * .015f) : -.3f) +
                            (frame >= 38 ? -.2f : 0),
                        1.48f, -.48f};
  if (getenv("DOME_XR_FIXTURE_SCENE") && s->action && right(s->hand) &&
      frame >= 16 && frame <= 20)
    p->pose.position.x = .015f;
  if(corner_uv_mode()=="cancel"&&s->action&&s->action->name=="aim_pose"&&right(s->hand)&&frame==28){
    p->pose.position={.045f+(170.f/640-.5f)*.6f,1.56f+(.5f-609.f/640)*.6f,-.3f};
  }
  // Cut controls use an independently specified world-space ray. Keep their
  // menu anchor fixed when the Holding preamble shifts the frame timeline.
  if(!cut_mode().empty()&&s->action&&right(s->hand))p->pose.position={.045f,1.48f,-.48f};
  if (getenv("DOME_XR_FIXTURE_RESTART") && s->action && right(s->hand) &&
      frame >= 24 && frame <= 26)
    p->pose.position = {-.22f, 1.48f, -.48f};
  if(pbr_preview_fixture()&&s->action)p->pose.position={right(s->hand)?.045f:-.3f,1.48f,-.3f};
  if(pbr_preview_fixture()&&s->action&&s->action->name=="aim_pose"&&right(s->hand)&&(frame==12||frame==26)){
    p->pose.position={.045f,1.56f+(.5f-.06f)*.6f,-.3f};
  }
  if (getenv("DOME_XR_FIXTURE_CONTROLS") && s->action &&
      s->action->name == "aim_pose" && right(s->hand) && frame == 19) {
    p->pose.position = {.045f + (((100 + 420 * .75f) / 640) - .5f) * .6f,
                        1.56f + (.5f - 300.f / 640) * .6f, -.3f};
  }
  if (getenv("DOME_XR_FIXTURE_UV") && s->action &&
      s->action->name == "aim_pose" && right(s->hand) &&
      (frame == 14 || frame == 20)) {
    float x = frame == 14 ? 178 : 470, y = frame == 14 ? 85 : 609;
    p->pose.position = {.045f + (x / 640 - .5f) * .6f,
                        1.56f + (.5f - y / 640) * .6f, -.3f};
  }
  if (const auto mode=getenv("DOME_XR_FIXTURE_NORMAL_DOMAIN");mode && s->action &&
      s->action->name=="aim_pose" && right(s->hand) && (frame==15||frame==18||frame==26)) {
    const float x=frame==15?55:frame==18?178:std::string_view(mode)=="cancel"?170:470;
    const float y=frame==15?(getenv("DOME_XR_FIXTURE_PAINT_DOMAIN")?322:270):frame==18?85:609;
    p->pose.position={.045f+(x/640-.5f)*.6f,1.56f+(.5f-y/640)*.6f,-.3f};
  }
  if (auto mode = voxel_mode(); !mode.empty() && s->action &&
      s->action->name == "aim_pose" && right(s->hand) &&
      (frame == 16 || (mode == "cancel" && frame == 18))) {
    float t = std::log(50.f / .01f) / std::log(1000.f / .01f);
    float x = frame == 16 ? 100 + 420 * t : 170;
    float y = frame == 16 ? 300 : 609;
    p->pose.position = {.045f + (x / 640 - .5f) * .6f,
                        1.56f + (.5f - y / 640) * .6f, -.3f};
  }
  if(auto mode=bake_mode();!mode.empty() && s->action && s->action->name=="aim_pose" && right(s->hand) && (frame==18||(mode=="cancel"&&frame==20))){
    float t=std::log(20.f/.01f)/std::log(10000.f/.01f);
    float x=frame==18?100+420*t:170,y=frame==18?240:609;
    p->pose.position={.045f+(x/640-.5f)*.6f,1.56f+(.5f-y/640)*.6f,-.3f};
  }
  if(auto mode=skin_mode();!mode.empty() && s->action && s->action->name=="aim_pose" && right(s->hand) && frame==22) {
    const float t=mode=="fitted"?0.f:mode=="texture-set-heat"?.75f:mode=="volume"?1.f:.25f;
    p->pose.position={.045f+((100+420*t)/640-.5f)*.6f,1.56f+(.5f-300.f/640)*.6f,-.3f};
  }
  if(skin_mode()=="volume"&&s->action&&s->action->name=="aim_pose"&&right(s->hand)&&frame==28){
    const float t=std::log(400.f)/std::log(1e6f);
    p->pose.position={.045f+((100+420*t)/640-.5f)*.6f,1.56f+(.5f-400.f/640)*.6f,-.3f};
  }
  if(!cut_mode().empty()&&s->action&&s->action->name=="aim_pose"&&right(s->hand)&&cut_stage()==24){
    p->pose.position={.045f+((100+420*.6f)/640-.5f)*.6f,1.56f+(.5f-300.f/640)*.6f,-.3f};
  }
  if (auto mode=retopo_mode(); !mode.empty() && s->action && right(s->hand)) {
    float x=0,y=0;
    auto step=retopo_stage();
    if(step==32) { x=-.2f; y=-.2f; }
    else if(mode=="focus" && step>=36 && step<=41) { x=.35f; y=.25f; }
    else if(step==36 || step==48) { x=.2f; y=-.2f; }
    else if(step==40 || step==52) { x=0; y=.2f; }
    p->pose.position={x,1.48f+y,-.83f};
  }
  if(s->action&&s->action->name=="aim_pose"&&right(s->hand)){
    const bool scene=getenv("DOME_XR_FIXTURE_SCENE");
    const int channel=scene?color_slider_channel(frame,22):
      retopo_mode().empty()||retopo_history()? -1:color_slider_channel(retopo_step,14);
    if(channel>=0){
      constexpr float rgb[]={.04f,.12f,.8f};
      const float x=100+420*rgb[channel],y=210+70*channel;
      const float anchor=scene?.015f:0.f;
      p->pose.position={anchor+(x/640-.5f)*.6f,1.56f+(.5f-y/640)*.6f,-.3f};
    }
  }
  if(auto mode=mask_mode();!mode.empty() && s->action && right(s->hand)) {
    auto step=mask_step;p->pose.position={0,1.48f,-.48f};
    if(step==32) p->pose.position={.11f,1.48f,-.67f};
    if(mode=="focus" && step>=36 && step<=41) p->pose.position={-.1f,1.60f,-.68f};
    if(s->action->name=="aim_pose" && (step==20 || step==26 || step==56 || step==58 || step==62)) {
      float x=100+420*.35f,y=300;
      if(step==26)x=100;
      if(step==56){x=100+420*.6f;y=210;}
      if(step==58){x=100;y=420;}
      if(step==62){x=mode=="accept"?470:170;y=609;}
      p->pose.position={(x/640-.5f)*.6f,1.56f+(.5f-y/640)*.6f,-.3f};
    }
  }
  if(auto mode=bake_policy_mode();!mode.empty() && s->action && right(s->hand)) {
    p->pose.position={0,1.48f,-.48f};const auto step=bake_policy_stage();
    if(s->action->name=="aim_pose" && (step==18 || step==20)) {
      float x=520,y=mode=="topology"?400:bake_normal_mode()?350:bake_color_mode()?210:240;if(bake_projection_mode()&&frame<=20){x=100;y=210;if(frame==20){x=470;y=609;}}else if(step==20){x=mode=="cancel"?170:470;y=609;}
      p->pose.position={(x/640-.5f)*.6f,1.56f+(.5f-y/640)*.6f,-.3f};
    }
  }
  if(auto mode=procedural_mode();!mode.empty() && s->action && right(s->hand)) {
    p->pose.position={0,1.48f,-.48f};
    if(s->action->name=="aim_pose" && (frame==18 || frame==22)) {
      float x=100+420*.6f,y=300;
      if(frame==22){x=170;y=609;}
      p->pose.position={(x/640-.5f)*.6f,1.56f+(.5f-y/640)*.6f,-.3f};
    }
  }
  if(auto mode=resolution_mode();!mode.empty() && s->action && right(s->hand)) {
    p->pose.position={0,1.48f,-.48f};
    if(s->action->name=="aim_pose" && (frame==18 || frame==22)) {
      float x=100+420*float(std::log(.02/.00001)/std::log(100000.)),y=300;
      if(frame==22){x=mode=="cancel"?170:470;y=609;}
      p->pose.position={(x/640-.5f)*.6f,1.56f+(.5f-y/640)*.6f,-.3f};
    }
  }
  if(!polygon_mode().empty()&&s->action&&!right(s->hand))p->pose.position={-.3f,1.48f,-.48f};
  if(auto mode=polygon_mode();!mode.empty()&&s->action&&right(s->hand)){
    p->pose.position={0,1.48f,-.48f};
    if(s->action->name=="aim_pose"){
      p->pose.position={mode=="focus"&&polygon_stage()>=29?.1f:0.f,1.48f,-.1f};
      if((mode.starts_with("restore")&&(polygon_stage()==18||polygon_stage()==22)) ||
          (polygon_color_conversion()&&(polygon_step==18||polygon_step==22))){
        const bool slider=polygon_color_conversion()?polygon_step==18:polygon_stage()==18;
        float x=slider?520:mode=="restore-cancel"?170:470,y=slider?300:609;
        p->pose.position={(x/640-.5f)*.6f,1.56f+(.5f-y/640)*.6f,-.3f};
      }
    }
  }
  return XR_SUCCESS;
}
FN(ApplyHapticFeedback, XrSession, const XrHapticActionInfo *,
   const XrHapticBaseHeader *) {
  count("haptics");
  return XR_SUCCESS;
}
FN(StopHapticFeedback, XrSession, const XrHapticActionInfo *) {
  return XR_SUCCESS;
}
FN(GetInstanceProcAddr, XrInstance, const char *name, PFN_xrVoidFunction *out) {
#define ENTRY(s)                                                               \
  if (!strcmp(name, "xr" #s)) {                                                \
    *out = reinterpret_cast<PFN_xrVoidFunction>(f_##s);                        \
    return XR_SUCCESS;                                                         \
  }
  ENTRY(GetInstanceProcAddr)
  ENTRY(EnumerateInstanceExtensionProperties)
  ENTRY(CreateInstance)
  ENTRY(DestroyInstance)
  ENTRY(GetInstanceProperties)
  ENTRY(GetSystem)
  ENTRY(GetSystemProperties)
  ENTRY(GetOpenGLGraphicsRequirementsKHR)
  ENTRY(CreateSession)
  ENTRY(DestroySession)
  ENTRY(EnumerateReferenceSpaces)
  ENTRY(CreateReferenceSpace)
  ENTRY(DestroySpace)
  ENTRY(CreateActionSet)
  ENTRY(DestroyActionSet)
  ENTRY(CreateAction)
  ENTRY(DestroyAction) ENTRY(StringToPath) ENTRY(PathToString)
      ENTRY(SuggestInteractionProfileBindings) ENTRY(AttachSessionActionSets)
          ENTRY(CreateActionSpace) ENTRY(EnumerateEnvironmentBlendModes) ENTRY(
              EnumerateViewConfigurationViews) ENTRY(EnumerateSwapchainFormats)
              ENTRY(CreateSwapchain) ENTRY(DestroySwapchain) ENTRY(
                  EnumerateSwapchainImages) ENTRY(AcquireSwapchainImage)
                  ENTRY(WaitSwapchainImage) ENTRY(ReleaseSwapchainImage) ENTRY(
                      BeginSession) ENTRY(EndSession) ENTRY(RequestExitSession)
                      ENTRY(PollEvent) ENTRY(WaitFrame) ENTRY(BeginFrame)
                          ENTRY(EndFrame) ENTRY(LocateViews) ENTRY(SyncActions)
                              ENTRY(GetActionStateBoolean)
                                  ENTRY(GetActionStateFloat)
                                      ENTRY(GetActionStateVector2f)
                                          ENTRY(GetActionStatePose) ENTRY(
                                              GetCurrentInteractionProfile)
                                              ENTRY(LocateSpace)
                                                  ENTRY(ApplyHapticFeedback)
                                                      ENTRY(StopHapticFeedback)
#undef ENTRY
                                                          *out = nullptr;
  return XR_ERROR_FUNCTION_UNSUPPORTED;
}
} // namespace
extern "C" XRAPI_ATTR XrResult XRAPI_CALL xrNegotiateLoaderRuntimeInterface(
    const XrNegotiateLoaderInfo *loader, XrNegotiateRuntimeRequest *request) {
  if (!loader || !request || loader->maxInterfaceVersion < 1)
    return XR_ERROR_INITIALIZATION_FAILED;
  request->runtimeInterfaceVersion = 1;
  request->runtimeApiVersion = XR_MAKE_VERSION(1, 0, 0);
  request->getInstanceProcAddr = f_GetInstanceProcAddr;
  return XR_SUCCESS;
}
