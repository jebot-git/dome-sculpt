// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "retopo-surface-kernel.hpp"
#include "surface-ray-kernel.hpp"
#include "voxelize-device.hpp"

#if defined(__CUDACC__) || defined(__HIPCC__)
#define DOME_VOXEL_FN __host__ __device__ inline
#else
#define DOME_VOXEL_FN inline
#endif

namespace dome::detail::voxelize {
inline constexpr uint64_t sign_bit=UINT64_C(1)<<63;
inline constexpr uint8_t nearest_phase=0,done_phase=4,crossing_capacity=8;

struct Progress {
  retopo_surface::Progress tree;
  uint64_t crossings[crossing_capacity];
  uint64_t cursor,previous;
  uint8_t count,phase,votes;
  bool edge,odd,overflow;
};

inline constexpr auto lower_barycentric=std::bit_cast<uint64_t>(-1e-7);
inline constexpr auto upper_barycentric=std::bit_cast<uint64_t>(1.+1e-7);
inline constexpr auto ray_minimum=std::bit_cast<uint64_t>(1e-8);
inline constexpr auto edge_epsilon=std::bit_cast<uint64_t>(1e-6);

DOME_VOXEL_FN Vec3 delta(Vec3 a,Vec3 b) {return {a.x-b.x,a.y-b.y,a.z-b.z};}
DOME_VOXEL_FN Vec3 cross32(Vec3 a,Vec3 b) {
  return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
DOME_VOXEL_FN float dot32(Vec3 a,Vec3 b) {return a.x*b.x+a.y*b.y+a.z*b.z;}

DOME_VOXEL_FN Int3 coordinate(Grid grid,uint32_t cell) {
  return {grid.low.x+int(cell%grid.width),
          grid.low.y+int((cell/grid.width)%grid.height),
          grid.low.z+int(cell/(grid.width*grid.height))};
}

DOME_VOXEL_FN void remember_crossing(Progress &state,uint64_t distance) {
  if(distance<=state.cursor)return;
  uint8_t place=0;
  while(place<state.count&&state.crossings[place]<distance)++place;
  if(place<state.count&&state.crossings[place]==distance)return;
  if(state.count==crossing_capacity)state.overflow=true;
  else ++state.count;
  if(place==state.count)return;
  for(uint8_t tail=state.count-1;tail>place;--tail)
    state.crossings[tail]=state.crossings[tail-1];
  state.crossings[place]=distance;
}

DOME_VOXEL_FN float minimum(float a,float b) {return a<b?a:b;}
DOME_VOXEL_FN float maximum(float a,float b) {return a>b?a:b;}

DOME_VOXEL_FN float distance_lower_bound(Vec3 lo,Vec3 hi,Vec3 p) {
  const auto axis=[](float low,float high,float value) {
    return value<low?low-value:value>high?value-high:0.f;
  };
  const Vec3 separation{axis(lo.x,hi.x,p.x),axis(lo.y,hi.y,p.y),axis(lo.z,hi.z,p.z)};
  const float squared=dot32(separation,separation);
  // These coordinates are finite binary32 in a bounded metre workspace.
  // Allow outward rounding for subtraction, three squares, reduction and
  // the rounded-up/down float comparison to the exact current closest hit.
  return squared<8.f*FLT_MIN?0.f:squared*(1.f-16.f*FLT_EPSILON);
}

template<class Precision>
DOME_VOXEL_FN bool ray_box(Vec3 lo,Vec3 hi,Vec3 origin,Vec3 direction,Vec3 inverse) {
  const auto lower=delta(lo,origin),upper=delta(hi,origin);
  const auto a=Vec3{lower.x*inverse.x,lower.y*inverse.y,lower.z*inverse.z};
  const auto b=Vec3{upper.x*inverse.x,upper.y*inverse.y,upper.z*inverse.z};
  const float near=maximum(maximum(a.x,a.y),maximum(a.z,0.f));
  const float far=minimum(minimum(b.x,b.y),b.z);
  using surface_ray::magnitude;
  const float scale=maximum(1.f,maximum(maximum(magnitude(a.x),magnitude(b.x)),
      maximum(maximum(magnitude(a.y),magnitude(b.y)),maximum(magnitude(a.z),magnitude(b.z)))));
  // All three directions are positive and well conditioned. The separation
  // or overlap is decisive except near a tie in the slab endpoints, where
  // the original precise predicate handles edge contact.
  const float separation=far-near;
  if(magnitude(separation)>32.f*FLT_EPSILON*scale)return separation>0;
  return surface_ray::intersects_box(lo,hi,origin,direction,typename Precision::Scalar(0.f),
                                     Precision::finite_max);
}

template<class Precision>
DOME_VOXEL_FN void cross_face(Vec3 p,Vec3 direction,Vec3 a,Vec3 b,Vec3 c,
                              uint64_t inverse_bits,Progress &state) {
  using Real=typename Precision::Scalar;
  if(!inverse_bits)return;
  const auto e1=delta(b,a),e2=delta(c,a),h=cross32(direction,e2);
  const auto inverse=Precision::from_bits(inverse_bits);
  const auto s=delta(p,a),q=cross32(s,e1);
  const auto u=Real(dot32(s,h))*inverse;
  const auto v=Real(dot32(direction,q))*inverse;
  const auto t=Real(dot32(e2,q))*inverse;
  const auto low=Precision::from_bits(lower_barycentric);
  if(u<low||v<low||u+v>Precision::from_bits(upper_barycentric)||t<=Precision::from_bits(ray_minimum))return;
  const auto edge=Precision::from_bits(edge_epsilon);
  state.edge|=u<edge||v<edge||Real(1.f)-u-v<edge;
  remember_crossing(state,Precision::bits(t));
}

template<class Precision>
DOME_VOXEL_FN uint32_t evaluate(weight_transfer::SurfaceView surface,const uint64_t *ray_inverses,
                                Grid grid,uint32_t cell,Progress &state,uint64_t &distance,bool first) {
  using Real=typename Precision::Scalar;
  if(first){
    state={};
    retopo_surface::begin(state.tree);
    distance=grid.margin_squared;
  }else if(state.phase==done_phase)return 0;
  const auto index=coordinate(grid,cell);
  const Vec3 p{index.x*grid.spacing,index.y*grid.spacing,index.z*grid.spacing};
  const auto vertex=[&](uint32_t triangle,unsigned corner) {
    return surface.vertices[surface.indices[size_t(triangle)*3+corner]];
  };
  if(state.phase==nearest_phase){
    auto best=Precision::from_bits(distance);
    float bound=Precision::narrow(best);
    const auto bounds=[&](const auto &node){return distance_lower_bound(node.lo,node.hi,p);};
    const auto flags=retopo_surface::walk(surface,UINT32_MAX,state.tree,bounds,[&]{return bound;},
        [&](uint32_t triangle){
          const auto a=vertex(triangle,0),b=vertex(triangle,1),c=vertex(triangle,2);
          const Vec3 lo{minimum(a.x,minimum(b.x,c.x)),minimum(a.y,minimum(b.y,c.y)),minimum(a.z,minimum(b.z,c.z))};
          const Vec3 hi{maximum(a.x,maximum(b.x,c.x)),maximum(a.y,maximum(b.y,c.y)),maximum(a.z,maximum(b.z,c.z))};
          if(distance_lower_bound(lo,hi,p)>bound)return true;
          surface_closest::Hit<Real> hit;
          if(!surface_closest::triangle<Precision>(p,a,b,c,hit))return false;
          if(hit.distance2<best){
            best=hit.distance2;
            bound=Precision::narrow(best);
          }
          return true;
        });
    distance=Precision::bits(best);
    if(flags)return flags;
    const auto &root=surface.nodes[0];
    if(distance<=grid.surface_epsilon||p.x<root.lo.x||p.x>root.hi.x||
        p.y<root.lo.y||p.y>root.hi.y||p.z<root.lo.z||p.z>root.hi.z){
      if(distance<=grid.surface_epsilon)distance=0;
      state.phase=done_phase;
      return 0;
    }
    state.phase=1;
    retopo_surface::begin(state.tree);
  }

  const auto axis=state.phase-1;
  const auto direction=grid.directions[axis],inverse=grid.inverse_directions[axis];
  for(uint32_t step=0;step<retopo_surface::nodes_per_dispatch&&state.tree.length;++step){
    const auto &node=surface.nodes[state.tree.pending[--state.tree.length]];
    if(!ray_box<Precision>(node.lo,node.hi,p,direction,inverse))
      continue;
    if(node.count){
      for(uint32_t i=node.first;i<node.first+node.count;++i){
        const auto triangle=surface.order[i];
        cross_face<Precision>(p,direction,vertex(triangle,0),vertex(triangle,1),vertex(triangle,2),
                              ray_inverses[size_t(triangle)*3+axis],state);
      }
    }else{
      state.tree.pending[state.tree.length++]=node.right;
      state.tree.pending[state.tree.length++]=node.left;
    }
  }
  if(state.tree.length)return retopo_surface::pending_nodes;

  // The bounded buffer retains the nearest distinct positive crossings.
  // Replay from the cursor if a ray crosses more shells than it can hold.
  // The previous accepted distance survives the replay so near-coincident
  // hits are merged by the same ordered rule as the headless reference.
  const auto epsilon=Precision::from_bits(edge_epsilon);
  for(uint8_t i=0;i<state.count;++i){
    const auto bits=state.crossings[i];
    const auto t=Precision::from_bits(bits);
    const auto previous=Precision::from_bits(state.previous);
    if(!state.previous||t-previous>epsilon*(t>Real(1.f)?t:Real(1.f))){
      state.odd=!state.odd;
      state.previous=bits;
    }
  }
  if(state.overflow){
    state.cursor=state.crossings[state.count-1];
    state.count=0;
    state.overflow=false;
    retopo_surface::begin(state.tree);
    return retopo_surface::pending_nodes;
  }
  state.votes+=state.odd;
  if(!state.edge||state.phase==3){
    if(state.edge?state.votes>=2:state.odd)distance|=sign_bit;
    state.phase=done_phase;
    return 0;
  }
  ++state.phase;
  state.cursor=state.previous=0;
  state.count=0;
  state.edge=state.odd=false;
  retopo_surface::begin(state.tree);
  return retopo_surface::pending_nodes;
}
}
#undef DOME_VOXEL_FN
