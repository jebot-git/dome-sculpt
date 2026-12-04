// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <nlohmann/json.hpp>
namespace dome::detail {
// Count and structurally validate the new bounded numeric channel before any
// authoring arrays are allocated. Outer Scene feature admission is separate.
inline size_t encoded_pose_matrix_entries(const nlohmann::json &deformation){
 if(deformation.is_null())return 0;
 const auto &pose=deformation.at("pose");if(!pose.is_array()||pose.size()>256)throw std::invalid_argument("Invalid pose matrix table dimensions");
 size_t entries=0;bool found=false;
 for(const auto &joint:pose){if(!joint.is_object())throw std::invalid_argument("Invalid pose joint record");if(!joint.contains("full_local_matrix"))continue;
  if(deformation.at("version")!=2&&deformation.at("version")!=3&&deformation.at("version")!=4&&deformation.at("version")!=5)throw std::invalid_argument("Exact pose-local matrix requires an owning deformation version");
  const auto &m=joint.at("full_local_matrix");if(!m.is_array()||m.size()!=16)throw std::invalid_argument("Invalid exact pose-local matrix dimensions");for(const auto &v:m)if(!v.is_number())throw std::invalid_argument("Invalid exact pose-local matrix component");entries+=16;found=true;
 }
 if(deformation.at("version")==2&&!found)throw std::invalid_argument("Deformation version two requires exact pose-local authority");
 return entries;
}
inline size_t encoded_refined_skin_entries(const nlohmann::json &deformation){
 if(deformation.is_null())return 0;
 const bool refined=deformation.at("version")==4||
     (deformation.at("version")==5&&deformation.contains("refined_skin_source"));
 if(refined!=deformation.contains("refined_skin_source"))throw std::invalid_argument("Incomplete refined skin source");
 if(!refined)return 0;
 const auto &record=deformation.at("refined_skin_source");
 if(!record.is_object()||record.size()!=2+size_t(record.contains("joint_nodes"))||!record.at("instance").is_number_integer()||record.at("instance")<=0||
    !record.at("node").is_number_integer()||record.at("node")<0||record.at("node")>=100000)
   throw std::invalid_argument("Invalid refined skin source instance or node");
 if(!record.contains("joint_nodes"))return 0;
 const auto &nodes=record.at("joint_nodes");
 if(!nodes.is_array()||nodes.empty()||nodes.size()>256)
   throw std::invalid_argument("Invalid refined skin joint table dimensions");
 for(const auto &node:nodes)
   if(!node.is_number_integer()||node<0||node>=100000)throw std::invalid_argument("Invalid refined skin joint identity");
 return nodes.size();
}
inline size_t encoded_source_skin_entries(const nlohmann::json &deformation){
 if(deformation.is_null())return 0;
 const bool linked=deformation.at("version")==3||
     (deformation.at("version")==5&&deformation.contains("source_skin_instance"));
 for(const auto *key:{"source_skin_instance","source_skin_node","source_skin_joints"})
  if(linked!=deformation.contains(key))throw std::invalid_argument("Incomplete source skin link");
 if(!linked)return 0;
 const auto &instance=deformation.at("source_skin_instance"), &node_id=deformation.at("source_skin_node");
 if(!instance.is_number_integer()||instance<=0||!node_id.is_number_integer()||node_id<0||node_id>=100000)
  throw std::invalid_argument("Invalid source skin instance or mesh node");
 const auto &nodes=deformation.at("source_skin_joints");
 if(!nodes.is_array()||nodes.empty()||nodes.size()>256)throw std::invalid_argument("Invalid source skin joint table dimensions");
 for(const auto &node:nodes)
   if(!node.is_number_integer()||node<0||node>=100000)throw std::invalid_argument("Invalid source skin joint identity");
 return nodes.size();
}
inline size_t encoded_morph_normal_origins_entries(const nlohmann::json &deformation){
 if(deformation.is_null())return 0;
 const bool present=deformation.contains("morph_normal_origins");
 if(present!=(deformation.at("version")==5))
  throw std::invalid_argument("Incomplete morph normal origins");
 if(!present)return 0;
 const auto &origins=deformation.at("morph_normal_origins");
 if(!origins.is_array()||origins.empty()||origins.size()>2'000'000)
  throw std::invalid_argument("Invalid morph normal origin dimensions");
 for(const auto &root:origins)
  if(!root.is_number_integer()||root<0||root>=origins.size())
   throw std::invalid_argument("Invalid morph normal origin");
 return origins.size();
}
} // namespace dome::detail
