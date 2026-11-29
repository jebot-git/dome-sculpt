// SPDX-License-Identifier: GPL-3.0-or-later
#include "morph-geometry.hpp"

namespace dome::detail {
std::vector<MorphTerm> active_morph_terms(const MorphSet &morphs,std::span<const float> weights) {
  if(weights.size()!=morphs.targets.size())throw std::invalid_argument("Morph value count mismatch");
  std::vector<MorphTerm> terms;
  for(size_t t=0;t<weights.size();++t){
    const auto weight=weights[t];
    if(!std::isfinite(weight)||std::abs(weight)>10)throw std::invalid_argument("Invalid morph weight");
    if(weight!=0)terms.push_back({morphs.targets[t].delta,weight});
  }
  return terms;
}
bool morph_positions_changed(const Mesh &rest,const Mesh &posed) {
  return !std::equal(rest.positions.begin(),rest.positions.end(),posed.positions.begin(),
      [](Vec3 a,Vec3 b){return a.x==b.x&&a.y==b.y&&a.z==b.z;});
}

#ifdef DOME_MORPH_GEOMETRY_REFERENCE
void morph_geometry(Mesh &mesh,std::span<const MorphTerm> terms,const MorphNormalSelection &select,
                    const std::function<bool()> &cancelled) {
  const auto stop=[&](size_t i){if((i&1023)==0&&cancelled&&cancelled())
    throw std::runtime_error("Morph geometry evaluation cancelled");};
  for(const auto &term:terms)
    for(size_t v=0;v<mesh.positions.size();++v){
      stop(v);
      mesh.positions[v]+=term.delta[v]*term.weight;
    }
  const auto selection=select?select(mesh):std::nullopt;
  if(!selection)return;
  const auto &groups=*selection;
  const auto group=[&](uint32_t v){return groups.vertices.empty()?v:groups.vertices[v];};
  std::vector<Vec3> normal(groups.count);
  for(size_t c=0;c<mesh.indices.size();c+=3){
    stop(c/3);
    const auto a=mesh.indices[c],b=mesh.indices[c+1],d=mesh.indices[c+2];
    const auto n=cross(mesh.positions[b]-mesh.positions[a],mesh.positions[d]-mesh.positions[a]);
    normal[group(a)]+=n;
    normal[group(b)]+=n;
    normal[group(d)]+=n;
  }
  for(size_t g=0;g<normal.size();++g){stop(g);normal[g]=normalized(normal[g]);}
  for(size_t v=0;v<mesh.normals.size();++v){stop(v);mesh.normals[v]=normal[group(uint32_t(v))];}
}
#endif
} // namespace dome::detail
