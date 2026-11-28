// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/normal-frames.hpp"
#include "frame-position-domain.hpp"
#include <algorithm>
#include <bit>
#include <limits>
#include <cstring>
#include <set>
#include <nlohmann/json.hpp>
namespace dome {
namespace {
constexpr size_t max_bytes=128*1024*1024,max_corners=6'000'000,max_vertices=2'000'000,max_targets=128;
template<class T> nlohmann::json binary(const std::vector<T> &v) {
  static_assert(std::is_trivially_copyable_v<T> && sizeof(T)%4==0);
  static_assert(sizeof(float)==4 && std::numeric_limits<float>::is_iec559);
  std::vector<uint8_t> bytes(v.size()*sizeof(T));
  if(!bytes.empty())std::memcpy(bytes.data(),v.data(),bytes.size());
  if constexpr(std::endian::native==std::endian::big)for(size_t at=0;at<bytes.size();at+=4)std::reverse(bytes.begin()+at,bytes.begin()+at+4);
  return nlohmann::json::binary(std::move(bytes));
}
template<class T> std::vector<T> unbinary(const nlohmann::json &j,size_t cap) {
  if(!j.is_binary() || j.get_binary().size()%sizeof(T) || j.get_binary().size()/sizeof(T)>cap)
    throw std::runtime_error("Invalid native frame binary data");
  std::vector<T> result(j.get_binary().size()/sizeof(T));if(!result.empty())std::memcpy(result.data(),j.get_binary().data(),j.get_binary().size());
  if constexpr(std::endian::native==std::endian::big){auto *bytes=reinterpret_cast<uint8_t*>(result.data());for(size_t at=0;at<result.size()*sizeof(T);at+=4)std::reverse(bytes+at,bytes+at+4);}
  return result;
}
uint64_t identity(const nlohmann::json &j,bool zero=false) {
  if(!j.is_number_unsigned() && (!j.is_number_integer() || j.get<int64_t>()<0))throw std::runtime_error("Invalid frame identity");
  auto value=j.get<uint64_t>();if(!zero && !value)throw std::runtime_error("Missing frame identity");return value;
}
uint32_t u32(const nlohmann::json &j,uint32_t cap) {auto value=identity(j,true);if(value>cap)throw std::runtime_error("Native frame integer is out of range");return uint32_t(value);}
uint32_t index(const nlohmann::json &j,size_t size) {auto value=identity(j,true);if(value>=size)throw std::runtime_error("Frame archive identity is out of range");return uint32_t(value);}
void vectors(const std::vector<Vec3> &values,size_t count,bool optional=false) {
  if(values.empty() && optional)return;
  if(values.size()!=count)throw std::invalid_argument("Normal frame direction count differs from corners");
  for(auto v:values)if(!finite(v) || std::max({std::abs(v.x),std::abs(v.y),std::abs(v.z)})>1e6f)throw std::invalid_argument("Normal frame direction is nonfinite or outside native limits");
}
void checked_add(size_t &sum,size_t bytes) {if(bytes>max_bytes-sum)throw std::length_error("Native normal frame payload exceeds 128 MiB");sum+=bytes;}
void preflight_colors(const nlohmann::json &value,size_t &bytes) {
  constexpr size_t stride=sizeof(std::array<float,4>);
  if(!value.is_binary()||value.get_binary().empty()||
     value.get_binary().size()%stride||value.get_binary().size()/stride>max_vertices)
    throw std::invalid_argument("Invalid refined vertex color buffer");
  checked_add(bytes,value.get_binary().size());
}
}
size_t NormalFrames::storage_bytes() const {
  size_t sum=0;for(const auto *v:{&origin_vertices,&source_vertices,&source_corners})checked_add(sum,v->size()*sizeof(uint32_t));
  checked_add(sum,normals.size()*sizeof(Vec3));checked_add(sum,tangents.size()*sizeof(tangents[0]));
  for(const auto &t:targets){checked_add(sum,t.normals.size()*sizeof(Vec3));checked_add(sum,t.tangents.size()*sizeof(Vec3));}return sum;
}
void NormalFrames::validate(bool deep) const {
  static_assert(sizeof(Vec3)==12 && sizeof(std::array<float,4>)==16);
  const size_t corners=normals.size();
  if(size_t(transport)>1 || !corners || corners%3 || corners>max_corners || !origin_vertex_count || origin_vertex_count>max_vertices ||
     source_vertex_count>max_vertices || source_corner_count>max_corners || origin_vertices.size()!=corners || targets.size()>max_targets ||
     (!tangents.empty() && tangents.size()!=corners) || (generated_uv && (!generated_tangents || *generated_uv>7)) ||
     (generated_tangents && (tangents.empty() || !generated_uv)))throw std::invalid_argument("Invalid normal frame shape or provenance");
  storage_bytes();
  for(const auto &target:targets)if((!target.normals.empty() && target.normals.size()!=corners)||(!target.tangents.empty() && target.tangents.size()!=corners))throw std::invalid_argument("Normal frame target size differs");
  if(source_vertices.empty() && source_corners.empty()) {
    if(source_vertex_count || source_corner_count)throw std::invalid_argument("Normal frame has missing source identities");
  } else if(source_vertices.size()!=corners || source_corners.size()!=corners || !source_vertex_count || !source_corner_count || source_corner_count%3)
    throw std::invalid_argument("Normal frame source corner table is incomplete");
  for(const auto &target:targets)if(tangents.empty() && !target.tangents.empty())throw std::invalid_argument("N-only frame cannot invent target tangents");
  if(!deep)return;
  vectors(normals,corners);
  for(auto n:normals){float l=length(n);if(!std::isfinite(l)||std::abs(l-1)>.001f)throw std::invalid_argument("Normal frame base normals must be unit vectors");}
  for(auto id:origin_vertices)if(id>=origin_vertex_count)throw std::invalid_argument("Normal frame origin vertex is out of range");
  if(source_vertices.empty() && source_corners.empty()) {
    if(source_vertex_count || source_corner_count)throw std::invalid_argument("Normal frame has missing source identities");
  } else {
    if(source_vertices.size()!=corners || source_corners.size()!=corners || !source_vertex_count || !source_corner_count)throw std::invalid_argument("Normal frame source corner table is incomplete");
    for(size_t c=0;c<corners;++c)if(source_vertices[c]>=source_vertex_count || source_corners[c]>=source_corner_count)throw std::invalid_argument("Normal frame source identity is out of range");
  }
  for(size_t c=0;c<tangents.size();++c){auto t=tangents[c];float l=length(Vec3{t[0],t[1],t[2]});if(!finite(Vec3{t[0],t[1],t[2]})||!std::isfinite(l)||std::abs(l-1)>.001f||(t[3]!=-1&&t[3]!=1)||t[3]!=tangents[c/3*3][3])throw std::invalid_argument("Invalid normal frame tangent or triangle handedness");}
  std::set<uint64_t> ids;
  for(const auto &target:targets){if(!target.id || !ids.insert(target.id).second)throw std::invalid_argument("Duplicate or missing normal frame target identity");vectors(target.normals,corners,true);vectors(target.tangents,corners,true);if(tangents.empty() && !target.tangents.empty())throw std::invalid_argument("N-only frame cannot invent target tangents");}
}
nlohmann::json NormalFrames::encode() const {
  validate();nlohmann::json j={{"version",generated_uv&&*generated_uv>=2?2:1},{"transport",int(transport)},{"generated",generated_tangents},{"generated_uv",generated_uv?nlohmann::json(*generated_uv):nlohmann::json(nullptr)},
    {"origin_count",origin_vertex_count},{"source_count",source_vertex_count},{"source_corner_count",source_corner_count},
    {"origin_vertices",binary(origin_vertices)},{"source_vertices",binary(source_vertices)},{"source_corners",binary(source_corners)},
    {"normals",binary(normals)},{"tangents",binary(tangents)},{"targets",nlohmann::json::array()}};
  for(const auto &t:targets)j["targets"].push_back({{"id",t.id},{"normals",binary(t.normals)},{"tangents",binary(t.tangents)}});
  return j;
}
NormalFrames NormalFrames::decode(const nlohmann::json &j) {
  if(!j.is_object() || j.size()!=13 || !j.at("version").is_number_integer() || (j.at("version").get<int64_t>()!=1&&j.at("version").get<int64_t>()!=2) || !j.at("targets").is_array() || j.at("targets").size()>max_targets)throw std::runtime_error("Unsupported normal frame payload");
  const bool extra=j.at("version").get<int64_t>()==2;
  if(extra&&(!j.at("generated").is_boolean()||!j.at("generated").get<bool>()||!j.at("generated_uv").is_number_integer()||j.at("generated_uv").get<int64_t>()<2||j.at("generated_uv").get<uint64_t>()>7))throw std::invalid_argument("Invalid additional normal tangent UV provenance");
  size_t bytes=0;for(auto key:{"origin_vertices","source_vertices","source_corners","normals","tangents"}){const auto &v=j.at(key);if(!v.is_binary())throw std::runtime_error("Invalid frame buffer");checked_add(bytes,v.get_binary().size());}
  for(const auto &t:j.at("targets"))if(!t.is_object() || t.size()!=3)throw std::runtime_error("Invalid normal target fields");
  for(const auto &t:j.at("targets"))for(auto key:{"normals","tangents"}){const auto &v=t.at(key);if(!v.is_binary())throw std::runtime_error("Invalid frame target buffer");checked_add(bytes,v.get_binary().size());}
  NormalFrames f;f.transport=NormalFrameTransport(u32(j.at("transport"),1));f.generated_tangents=j.at("generated").get<bool>();if(!j.at("generated_uv").is_null())f.generated_uv=u32(j.at("generated_uv"),extra?7:1);
  f.origin_vertex_count=u32(j.at("origin_count"),max_vertices);f.source_vertex_count=u32(j.at("source_count"),max_vertices);f.source_corner_count=u32(j.at("source_corner_count"),max_corners);
  f.origin_vertices=unbinary<uint32_t>(j.at("origin_vertices"),max_corners);f.source_vertices=unbinary<uint32_t>(j.at("source_vertices"),max_corners);f.source_corners=unbinary<uint32_t>(j.at("source_corners"),max_corners);
  f.normals=unbinary<Vec3>(j.at("normals"),max_corners);f.tangents=unbinary<std::array<float,4>>(j.at("tangents"),max_corners);
  for(const auto &t:j.at("targets"))f.targets.push_back({identity(t.at("id")),unbinary<Vec3>(t.at("normals"),max_corners),unbinary<Vec3>(t.at("tangents"),max_corners)});
  f.validate();return f;
}
void NormalFrameSet::validate(bool deep) const {
  if(skin_policy!=NormalFrameSkinPolicy::WeightedJointInverseTranspose)throw std::invalid_argument("Unknown native normal frame skin policy");
  if(canonical_evaluation!=NativeCanonicalNormalEvaluation::RawInterpolatedVertexTbn)throw std::invalid_argument("Unknown native canonical normal evaluation");
  if(!pbr && !mtoon && !canonical)throw std::invalid_argument("Empty native normal frame set");
  if(!next_target || targets.size()>max_targets || current_targets.size()>max_targets)throw std::invalid_argument("Invalid frame target registry bounds");
  std::set<uint64_t> ids,active;std::optional<uint32_t> count;std::optional<size_t> corners;const NormalFrames *first=nullptr;
  for(const auto &frame:{pbr,mtoon,canonical})if(frame){frame->validate(deep);if(deep && first && frame->origin_vertices!=first->origin_vertices)throw std::invalid_argument("Normal frame origin corner identities differ");if(!first)first=frame.get();if((count && *count!=frame->origin_vertex_count)||(corners && *corners!=frame->normals.size()))throw std::invalid_argument("Normal frame domains differ");count=frame->origin_vertex_count;corners=frame->normals.size();if(frame->targets.size()!=targets.size())throw std::invalid_argument("Normal frame target registry is incomplete");for(size_t i=0;i<targets.size();++i)if(frame->targets[i].id!=targets[i].id)throw std::invalid_argument("Normal frame target order differs from registry");}
  for(const auto &target:targets){if(!target.id || target.id>=next_target || !ids.insert(target.id).second || (!target.origin_slot && target.positions.empty()))throw std::invalid_argument("Invalid frame target authority");if(target.origin_slot && *target.origin_slot>=max_targets)throw std::invalid_argument("Frame origin target slot is out of range");if(!target.positions.empty() && target.positions.size()!=*count)throw std::invalid_argument("Frame POSITION authority size differs");if(deep)vectors(target.positions,*count,true);}
  for(auto id:current_targets)if(!ids.contains(id)||!active.insert(id).second)throw std::invalid_argument("Current native morph slots have ambiguous or unknown frame IDs");
  if(position_domain){position_domain->validate(deep);if(*count!=position_domain->basis()->positions.size())throw std::invalid_argument("Derived frame POSITION count differs from its actual native basis");for(const auto &frame:{pbr,mtoon,canonical})if(frame&&frame->origin_vertices!=position_domain->basis()->indices)throw std::invalid_argument("Derived frame origin corners differ from their native POSITION basis");}
  if(vertex_colors) {
    if(vertex_colors->empty()||vertex_colors->size()>max_vertices||
       (!position_domain&&vertex_colors->size()!=*count)||
       (position_domain&&vertex_colors->size()!=position_domain->source_frame_basis()->positions.size()))
      throw std::invalid_argument("Refined vertex colors differ from their original frame domain");
    if(deep)for(const auto &rgba:*vertex_colors)for(const float channel:rgba)
      if(!std::isfinite(channel)||channel<0||channel>1)
        throw std::invalid_argument("Refined vertex colors must contain finite linear unit RGBA");
  }
  storage_bytes();
}
size_t NormalFrameSet::storage_bytes() const {
  size_t bytes=0;if(position_domain)checked_add(bytes,position_domain->storage_bytes());std::set<const NormalFrames*> seen;for(const auto &f:{pbr,mtoon,canonical})if(f && seen.insert(f.get()).second)checked_add(bytes,f->storage_bytes());
  for(const auto &t:targets)checked_add(bytes,t.positions.size()*sizeof(Vec3));
  if(vertex_colors)checked_add(bytes,vertex_colors->size()*sizeof(vertex_colors->front()));
  return bytes;
}
uint32_t NormalFrameArchive::add(std::shared_ptr<const NormalFrameSet> set,bool deep) {
  if(!set)throw std::invalid_argument("Missing normal frame set");
  set->validate(deep);auto it=std::find(sets_.begin(),sets_.end(),set);if(it!=sets_.end())return uint32_t(it-sets_.begin());if(sets_.size()>=256)throw std::length_error("Too many native normal frame sets");sets_.push_back(std::move(set));return uint32_t(sets_.size()-1);
}
const std::shared_ptr<const NormalFrameSet> &NormalFrameArchive::at(uint32_t id) const {return sets_.at(id);}
size_t NormalFrameArchive::storage_bytes() const {
  size_t bytes=0;std::set<const NormalFrames*> frames;std::set<const detail::FramePositionDomain*> domains;std::set<const Mesh*> meshes;
  for(const auto &s:sets_){if(s->position_domain)s->position_domain->charge_storage(bytes,max_bytes,domains,meshes);for(const auto &f:{s->pbr,s->mtoon,s->canonical})if(f && frames.insert(f.get()).second)checked_add(bytes,f->storage_bytes());for(const auto &t:s->targets)checked_add(bytes,t.positions.size()*sizeof(Vec3));if(s->vertex_colors)checked_add(bytes,s->vertex_colors->size()*sizeof(s->vertex_colors->front()));}return bytes;
}
nlohmann::json NormalFrameArchive::encode() const {return encode_impl({});}
nlohmann::json NormalFrameArchive::encode_impl(const std::function<uint32_t(std::shared_ptr<const detail::FramePositionDomain>)> &domain_id) const {
  for(const auto &set:sets_)if(set->position_domain&&!domain_id)throw std::invalid_argument("Derived native key domains require their owning frame archive2 codec");
  nlohmann::json j={{"version",1},{"frames",nlohmann::json::array()},{"sets",nlohmann::json::array()}};std::vector<std::shared_ptr<const NormalFrames>> frames;
  auto add=[&](auto frame)->nlohmann::json{if(!frame)return nullptr;auto it=std::find(frames.begin(),frames.end(),frame);if(it==frames.end()){frames.push_back(frame);return frames.size()-1;}return size_t(it-frames.begin());};
  size_t bytes=0;
  for(const auto &set:sets_){
    set->validate();
    nlohmann::json value={{"canonical_evaluation",int(set->canonical_evaluation)},
      {"skin_policy",int(set->skin_policy)},{"pbr",add(set->pbr)},{"mtoon",add(set->mtoon)},
      {"canonical",add(set->canonical)},{"next_target",set->next_target},
      {"current_targets",set->current_targets},{"targets",nlohmann::json::array()}};
    for(const auto &t:set->targets){
      checked_add(bytes,t.positions.size()*sizeof(Vec3));
      value["targets"].push_back({{"id",t.id},
        {"origin_slot",t.origin_slot?nlohmann::json(*t.origin_slot):nlohmann::json(nullptr)},
        {"source_target",t.source_target?nlohmann::json(*t.source_target):nlohmann::json(nullptr)},
        {"positions",binary(t.positions)}});
    }
    if(domain_id)value["position_domain"]=set->position_domain
        ?nlohmann::json(domain_id(set->position_domain)):nlohmann::json(nullptr);
    if(set->vertex_colors) {
      checked_add(bytes,set->vertex_colors->size()*sizeof(set->vertex_colors->front()));
      value["refined_vertex_colors"]=binary(*set->vertex_colors);
    }
    j["sets"].push_back(std::move(value));
  }
  for(const auto &f:frames){checked_add(bytes,f->storage_bytes());j["frames"].push_back(f->encode());}return j;
}
NormalFrameArchive NormalFrameArchive::decode(const nlohmann::json &j) {return decode_impl(j,false);}
NormalFrameArchive NormalFrameArchive::decode_impl(const nlohmann::json &j,bool owning_context) {
  const bool derived=owning_context&&j.is_object()&&j.contains("version")&&j.at("version").is_number_integer()&&j.at("version")==2;
  if(!j.is_object() || j.size()!=(derived?4u:3u) || !j.at("version").is_number_integer() || j.at("version")!=(derived?2:1) || !j.at("frames").is_array() || j.at("frames").size()>768 || !j.at("sets").is_array() || j.at("sets").size()>256)throw std::runtime_error("Invalid native frame archive");
  size_t bytes=0;for(const auto &f:j.at("frames")){for(auto key:{"origin_vertices","source_vertices","source_corners","normals","tangents"}){const auto &b=f.at(key);if(!b.is_binary())throw std::runtime_error("Invalid frame archive buffer");checked_add(bytes,b.get_binary().size());}if(!f.at("targets").is_array() || f.at("targets").size()>max_targets)throw std::runtime_error("Invalid frame target count");for(const auto &t:f.at("targets"))for(auto key:{"normals","tangents"}){const auto &b=t.at(key);if(!b.is_binary())throw std::runtime_error("Invalid frame target buffer");checked_add(bytes,b.get_binary().size());}}
  for(const auto &s:j.at("sets")){
    const bool colored=s.contains("refined_vertex_colors");
    if(!s.is_object()||s.size()!=(derived?9u:8u)+size_t(colored)||
       !s.at("canonical_evaluation").is_number_integer()||s.at("canonical_evaluation")!=1||
       !s.at("skin_policy").is_number_integer()||s.at("skin_policy")!=1||
       !s.at("current_targets").is_array()||s.at("current_targets").size()>max_targets)
      throw std::runtime_error("Invalid frame set fields or transport policy");
    if(colored)preflight_colors(s.at("refined_vertex_colors"),bytes);
    identity(s.at("next_target"));
    for(auto key:{"pbr","mtoon","canonical"})
      if(!s.at(key).is_null())index(s.at(key),j.at("frames").size());
    if(!s.at("targets").is_array()||s.at("targets").size()>max_targets)
      throw std::runtime_error("Invalid frame registry count");
    for(const auto &t:s.at("targets")){
      if(!t.is_object()||t.size()!=4)throw std::runtime_error("Invalid frame target authority fields");
      const auto &positions=t.at("positions");
      if(!positions.is_binary())throw std::runtime_error("Invalid frame position authority");
      checked_add(bytes,positions.get_binary().size());
    }
  }
  std::vector<std::shared_ptr<const NormalFrames>> frames;
  for(const auto &f:j.at("frames"))frames.push_back(std::make_shared<const NormalFrames>(NormalFrames::decode(f)));
  NormalFrameArchive archive;
  for(const auto &value:j.at("sets")){
    auto set=std::make_shared<NormalFrameSet>();
    auto frame=[&](const char *key){
      const auto &v=value.at(key);
      return v.is_null()?std::shared_ptr<const NormalFrames>{}:frames.at(index(v,frames.size()));
    };
    set->pbr=frame("pbr");
    set->mtoon=frame("mtoon");
    set->canonical=frame("canonical");
    set->next_target=identity(value.at("next_target"));
    for(const auto &v:value.at("current_targets"))set->current_targets.push_back(identity(v));
    for(const auto &t:value.at("targets")){
      FrameTargetIdentity record;
      record.id=identity(t.at("id"));
      if(!t.at("origin_slot").is_null())record.origin_slot=u32(t.at("origin_slot"),max_targets-1);
      if(!t.at("source_target").is_null())record.source_target=u32(t.at("source_target"),4095);
      record.positions=unbinary<Vec3>(t.at("positions"),max_vertices);
      set->targets.push_back(std::move(record));
    }
    if(!value.contains("refined_vertex_colors"))set->validate();
    else {
      const bool needs_owner=derived&&!value.at("position_domain").is_null();
      if(needs_owner)set->validate();
      set->vertex_colors=std::make_shared<const std::vector<std::array<float,4>>>(
          unbinary<std::array<float,4>>(value.at("refined_vertex_colors"),max_vertices));
      // KeyFrameArchive validates the colors against the actual origin
      // after rebinding the independently expanded position domain.
      if(!needs_owner)set->validate();
    }
    archive.sets_.push_back(std::move(set));
  }
  return archive;
}
} // namespace dome
