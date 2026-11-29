// SPDX-License-Identifier: GPL-3.0-or-later
#include "normal-frame-runtime.hpp"
#include "normal-frame-pose.hpp"

namespace dome::detail {
namespace frame_pose {
Sample base_sample(const NormalFrames &frame,uint32_t corner) {
  Sample sample{{frame.normals.at(corner),{}},1};
  if(!frame.tangents.empty()){
    const auto &t=frame.tangents.at(corner);
    sample.directions.tangent={t[0],t[1],t[2]};
    sample.handedness=t[3];
  }
  return sample;
}

void append(PosedNormalFrames &out,size_t role,bool has_tangents,Sample sample) {
  const auto n=sample.directions.normal,t=sample.directions.tangent;
  const auto n_length=length(n),t_length=length(t);
  if(has_tangents&&sample.handedness!=-1&&sample.handedness!=1)
    throw std::invalid_argument("Invalid retained normal frame handedness");
  if(!finite(n)||!std::isfinite(n_length)||n_length<1e-10f||
     (has_tangents&&(!finite(t)||!std::isfinite(t_length)||t_length<1e-10f)))
    throw std::invalid_argument("Posed retained normal frame is singular");
  out.normals[role].push_back(n);
  if(has_tangents)out.tangents[role].push_back({t.x,t.y,t.z,sample.handedness});
}

#ifdef DOME_FRAME_POSE_REFERENCE
void apply(const NormalFrameLayout &layout,const Channels &channels,std::span<const Joint> joints,
           const SkinWeights *skin,PosedNormalFrames &out,const std::function<bool()> &cancelled) {
  for(size_t role=0;role<channels.size();++role)if(const auto *frame=channels[role].frame){
    const bool has_tangents=!frame->tangents.empty();
    for(size_t v=0;v<layout.vertices.size();++v){
      if((v&1023)==0&&cancelled&&cancelled())throw std::runtime_error("Normal frame preview cancelled");
      const auto corner=layout.corners.at(v);
      auto sample=base_sample(*frame,corner);
      for(const auto &[target,weight]:channels[role].active){
        if(!target->normals.empty())sample.directions.normal+=target->normals[corner]*weight;
        if(!target->tangents.empty())sample.directions.tangent+=target->tangents[corner]*weight;
      }
      if(skin){
        Directions posed{};
        for(const auto influence:skin->vertices.at(layout.vertices[v])){
          const auto &joint=joints[influence.joint];
          posed.normal+=direction(joint.normal,sample.directions.normal)*influence.weight;
          if(has_tangents)posed.tangent+=direction(joint.tangent,sample.directions.tangent)*influence.weight;
        }
        sample.directions=posed;
      }
      append(out,role,has_tangents,sample);
    }
  }
}
#endif
} // namespace frame_pose

PosedNormalFrames normal_frame_preview(const NormalFrameSet &set,const NormalFrameLayout &layout,
    const DeformationState *deformation,const std::function<bool()> &cancelled,unsigned roles_mask) {
  const auto stop=[&]{if(cancelled&&cancelled())throw std::runtime_error("Normal frame preview cancelled");};
  stop();
  if(roles_mask>7)throw std::invalid_argument("Invalid requested normal frame role mask");
  set.validate(false);
  std::unordered_map<uint64_t,float> weights;
  if(deformation&&!deformation->morph_weights.empty())
    for(size_t slot=0;slot<set.current_targets.size();++slot)
      weights.emplace(set.current_targets[slot],deformation->morph_weights.at(slot));

  PosedNormalFrames out;
  frame_pose::Channels animated;
  const std::array roles{set.pbr,set.mtoon,set.canonical};
  const bool skinned=deformation&&deformation->skeleton&&deformation->skin&&
      (!deformation->pose.empty()||deformation->skeleton->inverse_bind_override);
  for(size_t r=0;r<roles.size();++r)if(const auto &frame=roles[r];frame&&(roles_mask&(1u<<r))){
    auto &channel=animated[r];
    for(const auto &target:frame->targets){
      const auto found=weights.find(target.id);
      if(found!=weights.end()&&found->second!=0&&(!target.normals.empty()||!target.tangents.empty()))
        channel.active.push_back({&target,found->second});
    }
    const bool has_tangents=!frame->tangents.empty();
    out.normals[r].reserve(layout.vertices.size());
    if(has_tangents)out.tangents[r].reserve(layout.vertices.size());
    if(skinned||!channel.active.empty())channel.frame=frame.get();
    else for(size_t v=0;v<layout.vertices.size();++v){
      if((v&1023)==0)stop();
      frame_pose::append(out,r,has_tangents,frame_pose::base_sample(*frame,layout.corners.at(v)));
    }
  }
  if(!layout.vertices.empty()&&std::ranges::any_of(animated,[](const auto &channel){return channel.frame;})){
    std::vector<frame_pose::Joint> joints;
    const auto *skin=skinned?&*deformation->skin:nullptr;
    if(skin){
      const auto linear=deformation->skeleton->skin_matrices(deformation->pose);
      joints.resize(linear.size());
      skin->validate(skin->vertices.size(),linear.size());
      for(size_t j=0;j<linear.size();++j){
        const auto inverse=source_frame_inverse_transpose(linear[j]);
        for(size_t row=0;row<3;++row)for(size_t col=0;col<3;++col){
          joints[j].tangent[row][col]=linear[j][col*4+row];
          joints[j].normal[row][col]=inverse[col*4+row];
        }
      }
    }
    stop();
    frame_pose::apply(layout,animated,joints,skin,out,cancelled);
  }
  stop();
  return out;
}
} // namespace dome::detail
