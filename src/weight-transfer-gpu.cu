// SPDX-License-Identifier: GPL-3.0-or-later
#if defined(__HIPCC__)
#include <hip/hip_runtime.h>
#define DOME_GPU(name) hip##name
#else
#include <cuda_runtime.h>
#define DOME_GPU(name) cuda##name
#endif
#include "weight-transfer-device-query.hpp"
#include "retopo-material-kernel.hpp"
#include "surface-ray-kernel.hpp"
#include "key-mirror-device-query.hpp"
#include "key-mirror-overlap-device.hpp"
#include "skin-deformation-device.hpp"
#include "morph-geometry-device.hpp"
#include "normal-frame-pose-device.hpp"
#include "source-skin-world-device.hpp"
#include "weight-cleanup-device-query.hpp"

namespace dome::detail::source_skin_device {
namespace {
__global__ void source_world_vertices(const Vertex *points,const Influence *weights,const Joint *joints,
                                      PointBits origin,Output *result,size_t count){
  const size_t v=size_t(blockIdx.x)*blockDim.x+threadIdx.x;
  if(v<count)result[v]=evaluate(points[v],weights,joints,origin);
}
} // namespace
} // namespace dome::detail::source_skin_device

namespace dome::detail::frame_pose {
namespace {
__global__ void evaluate_corner_frames(Sample *samples,const Directions *deltas,const Term *terms,size_t term_count,
    const Row *rows,const Influence *influences,const Joint *joints,bool has_tangents,size_t count){
  const size_t v=size_t(blockIdx.x)*blockDim.x+threadIdx.x;
  if(v<count)samples[v]=evaluate(samples[v],deltas,terms,term_count,v,count,rows,influences,joints,has_tangents);
}
} // namespace
} // namespace dome::detail::frame_pose

namespace dome::detail::morph_device {
namespace {
struct SquareRoot {
  __device__ float operator()(float x) const {return sqrtf(x);}
};
__global__ void blend_positions(Vec3 *p,const Vec3 *delta,const float *weights,size_t terms,size_t count){
  const size_t i=size_t(blockIdx.x)*blockDim.x+threadIdx.x;
  if(i<count)p[i]=blend(p[i],delta,weights,i,count,terms);
}
__global__ void face_normals(const Vec3 *p,const uint32_t *indices,Vec3 *output,size_t first,size_t count){
  const size_t i=size_t(blockIdx.x)*blockDim.x+threadIdx.x;
  if(i<count)output[first+i]=face(p,indices+3*(first+i));
}
__global__ void accumulate_normals(const Vec3 *faces,const uint32_t *corners,const uint32_t *offsets,
    const uint32_t *groups,Vec3 *sums,size_t first,size_t count,uint32_t resume){
  const size_t i=size_t(blockIdx.x)*blockDim.x+threadIdx.x;
  if(i<count){
    const auto group=groups?groups[first+i]:uint32_t(first+i);
    sums[group]=accumulate(faces,corners,offsets,group,resume,resume?sums[group]:Vec3{});
  }
}
__global__ void vertex_normals(const Vec3 *sums,const uint32_t *groups,Vec3 *output,size_t first,size_t count){
  const size_t i=size_t(blockIdx.x)*blockDim.x+threadIdx.x;
  if(i<count){
    const auto v=first+i;
    output[v]=unit_normal(sums[groups?groups[v]:v],SquareRoot{});
  }
}
} // namespace
} // namespace dome::detail::morph_device

namespace dome::detail::skin_deformation {
namespace {
struct SquareRoot {
  __device__ float operator()(float x) const {return sqrtf(x);}
};
struct IsFinite {
  __device__ bool operator()(float x) const {return isfinite(x);}
};
__global__ void weighted_skin_vertices(const Joint *joints,const Vertex *vertices,
    const Influence *influences,Result *output,size_t count){
  const size_t i=size_t(blockIdx.x)*blockDim.x+threadIdx.x;
  if(i<count)output[i]=evaluate(vertices[i],influences,joints,SquareRoot{},IsFinite{});
}
} // namespace
} // namespace dome::detail::skin_deformation

namespace dome::detail::weight_transfer {
namespace {
__global__ void clean_weight_rows(Influence *influences, weight_cleanup::Row *rows,
                                  const uint8_t *locks, size_t count, WeightLimits limits) {
  const size_t i = size_t(blockIdx.x) * blockDim.x + threadIdx.x;
  if (i < count) weight_cleanup::clean_weights<surface_ray::NativePrecision>(influences, rows[i], locks, limits);
}
void checked(DOME_GPU(Error_t) status){
  if(status!=DOME_GPU(Success))throw std::runtime_error(DOME_GPU(GetErrorString)(status));
}
struct Counter {
  uint32_t *address;
  __host__ __device__ uint32_t add(uint32_t value) const {
#if defined(__CUDA_ARCH__) || defined(__HIP_DEVICE_COMPILE__)
    return atomicAdd(address,value);
#else
    return 0;
#endif
  }
};
struct MirrorHits {
  mirror_overlap::Pair *pairs;
  Counter counter;
  __host__ __device__ void operator()(mirror_overlap::Pair pair) const {
    pairs[counter.add(1)]=pair;
  }
};
__global__ void key_reflected_bounds(mirror_overlap::View view,uint32_t first,uint32_t count,
    mirror_overlap::Metric metric,uint32_t allowance,mirror_overlap::Progress *progress,
    mirror_overlap::Pair *pairs,mirror_overlap::Status *status,bool initialize){
  const uint32_t i=blockIdx.x*blockDim.x+threadIdx.x;
  if(i>=count)return;
  if(initialize)progress[i]={};
  const auto visits=mirror_overlap::visit<surface_ray::NativePrecision>(
      view,first+i,metric,allowance,progress[i],MirrorHits{pairs,{&status->hits}});
  if(visits&mirror_overlap::pending)atomicOr(&status->visits,mirror_overlap::pending);
  if(visits&~mirror_overlap::pending)atomicAdd(&status->visits,visits&~mirror_overlap::pending);
}
template<class Data,class State,class Match>
__global__ void key_mirror_search(key_mirror::View view,const Vec3 *rest,const Data *data,size_t first,
    const key_mirror::Cell *cells,key_mirror::Metric metric,uint32_t allowance,State *progress,Match *matches,
    size_t count,uint32_t *status,bool initialize){
  const size_t i=size_t(blockIdx.x)*blockDim.x+threadIdx.x;
  if(i>=count)return;
  if(initialize)progress[i]={};
  const auto visited=key_mirror::visit<surface_ray::NativePrecision>(
      view,rest,data,first+i,cells[i],metric,allowance,progress[i],matches[i]);
  if(visited&key_mirror::pending)atomicOr(status,key_mirror::pending);
  if(visited&~key_mirror::pending)atomicAdd(status,visited&~key_mirror::pending);
}
__global__ void weight_brush_hits(weight_brush::Stroke stroke,const Vec3 *points,float *previous,size_t count,
    weight_brush::Hit *hits,uint32_t *size){
  const size_t i=size_t(blockIdx.x)*blockDim.x+threadIdx.x;
  if(i>=count)return;
  const auto alpha=weight_brush::changed_falloff(stroke,points[i],previous?previous+i:nullptr);
  if(alpha!=0)hits[atomicAdd(size,1)]={uint32_t(i),alpha};
}
__global__ void closest_triangles(SurfaceView view,const Vec3 *points,float radius,Hit *hits,size_t count,
                                  uint32_t *visits,uint32_t work,bool all_queries_fit){
  const size_t id=size_t(blockIdx.x)*blockDim.x+threadIdx.x;
  if(id<count){
    Counter counter{visits};
    hits[id]=budgeted_search(view,points[id],radius,counter,work,all_queries_fit);
  }
}
__global__ void signed_voxels(SurfaceView view,const uint64_t *ray_inverses,voxelize::Grid grid,
    uint32_t first,size_t count,voxelize::Progress *progress,uint64_t *distances,uint32_t *status,bool initialize){
  const size_t i=size_t(blockIdx.x)*blockDim.x+threadIdx.x;
  if(i<count){
    const auto flags=voxelize::evaluate<surface_ray::NativePrecision>(
        view,ray_inverses,grid,first+uint32_t(i),progress[i],distances[i],initialize);
    if(flags)atomicOr(status,flags);
  }
}
__global__ void project_source_charts(SurfaceView view,const uint32_t *charts,const Vec3 *normals,
    const retopo_surface::ChartPoint *points,retopo_surface::ChartHit *hits,
    retopo_surface::Progress *progress,size_t count,uint32_t budget,uint32_t *status,bool first){
  const size_t i=size_t(blockIdx.x)*blockDim.x+threadIdx.x;
  if(i<count){
    const auto flags=retopo_surface::search_chart<surface_ray::NativePrecision>(
        view,charts,normals,points[i],budget,hits[i],progress[i],first);
    if(flags)atomicOr(status,flags);
  }
}
__global__ void nearest_triangles(SurfaceView view,const Vec3 *points,retopo_surface::Hit *hits,
    retopo_surface::Progress *progress,size_t count,uint32_t budget,uint32_t *status,bool first){
  const size_t i=size_t(blockIdx.x)*blockDim.x+threadIdx.x;
  if(i<count){
    const auto flags=retopo_surface::search<surface_ray::NativePrecision>(
        view,points[i],budget,hits[i],progress[i],first);
    if(flags)atomicOr(status,flags);
  }
}
template<bool Affine>
__global__ void transfer_triangles(SurfaceView view,const Vec3 *normals,const uint8_t *membership,
    retopo_surface::TransferMetric metric,const retopo_surface::TransferPoint *points,
    retopo_surface::TransferHit *hits,retopo_surface::Progress *progress,size_t count,
    retopo_surface::TransferStatus *status,bool first){
  const size_t i=size_t(blockIdx.x)*blockDim.x+threadIdx.x;
  if(i<count){
    const uint32_t before=first?0:progress[i].visited;
    const auto flags=retopo_surface::search_material<surface_ray::NativePrecision,Affine>(
        view,normals,membership,metric,points[i],hits[i],progress[i],first);
    if(flags)atomicOr(&status->flags,flags);
    const auto visited=progress[i].visited-before;
    if(visited)atomicAdd(&status->visits,visited);
  }
}

class GpuApi {
  DOME_GPU(Stream_t) stream_{};
public:
  GpuApi(){checked(DOME_GPU(StreamCreateWithFlags)(&stream_,DOME_GPU(StreamNonBlocking)));}
  ~GpuApi(){(void)DOME_GPU(StreamDestroy)(stream_);}
  void *allocate(size_t bytes){
    void *pointer=nullptr;
    const auto status=DOME_GPU(Malloc)(&pointer,bytes);
#if defined(__HIPCC__)
    const bool insufficient=status==hipErrorOutOfMemory;
#else
    const bool insufficient=status==cudaErrorMemoryAllocation;
#endif
    if(insufficient){
      (void)DOME_GPU(GetLastError)();
      throw std::bad_alloc();
    }
    checked(status);
    return pointer;
  }
  void release(void *pointer) noexcept {(void)DOME_GPU(Free)(pointer);}
  void wait(){checked(DOME_GPU(StreamSynchronize)(stream_));}
  void drain() noexcept {(void)DOME_GPU(StreamSynchronize)(stream_);}
  void upload(void *to,const void *from,size_t bytes){
    checked(DOME_GPU(MemcpyAsync)(to,from,bytes,DOME_GPU(MemcpyHostToDevice),stream_));
  }
  void read(void *to,const void *from,size_t bytes){
    checked(DOME_GPU(MemcpyAsync)(to,from,bytes,DOME_GPU(MemcpyDeviceToHost),stream_));
    wait();
  }
  void reset(uint32_t *value){checked(DOME_GPU(MemsetAsync)(value,0,sizeof(*value),stream_));}
  void clean_weights(Influence *influences, weight_cleanup::Row *rows, const uint8_t *locks,
                     size_t count, WeightLimits limits) {
    constexpr unsigned lanes = 128;
    clean_weight_rows<<<(count + lanes - 1) / lanes, lanes, 0, stream_>>>(influences, rows, locks, count, limits);
    checked(DOME_GPU(GetLastError)());
  }
  void source_skin_world(const source_skin_device::Vertex *points,const Influence *weights,
      const source_skin_device::Joint *joints,source_skin_device::PointBits origin,
      source_skin_device::Output *result,size_t count){
    constexpr unsigned lanes=128;
    source_skin_device::source_world_vertices<<<(count+lanes-1)/lanes,lanes,0,stream_>>>(
        points,weights,joints,origin,result,count);
    checked(DOME_GPU(GetLastError)());
  }
  void pose_frames(frame_pose::Sample *samples,const frame_pose::Directions *deltas,const frame_pose::Term *terms,
      size_t term_count,const frame_pose::Row *rows,const Influence *influences,const frame_pose::Joint *joints,
      bool has_tangents,size_t count){
    constexpr unsigned lanes=128;
    frame_pose::evaluate_corner_frames<<<(count+lanes-1)/lanes,lanes,0,stream_>>>(
        samples,deltas,terms,term_count,rows,influences,joints,has_tangents,count);
    checked(DOME_GPU(GetLastError)());
  }
  void morph_blend(Vec3 *positions,const Vec3 *delta,const float *weights,size_t terms,size_t count){
    constexpr unsigned lanes=128;
    morph_device::blend_positions<<<(count+lanes-1)/lanes,lanes,0,stream_>>>(positions,delta,weights,terms,count);
    checked(DOME_GPU(GetLastError)());
  }
  void morph_faces(const Vec3 *positions,const uint32_t *indices,Vec3 *output,size_t first,size_t count){
    constexpr unsigned lanes=128;
    morph_device::face_normals<<<(count+lanes-1)/lanes,lanes,0,stream_>>>(positions,indices,output,first,count);
    checked(DOME_GPU(GetLastError)());
  }
  void morph_accumulate(const Vec3 *faces,const uint32_t *corners,const uint32_t *offsets,
      const uint32_t *groups,Vec3 *sums,size_t first,size_t count,uint32_t resume){
    constexpr unsigned lanes=128;
    morph_device::accumulate_normals<<<(count+lanes-1)/lanes,lanes,0,stream_>>>(
        faces,corners,offsets,groups,sums,first,count,resume);
    checked(DOME_GPU(GetLastError)());
  }
  void morph_normals(const Vec3 *sums,const uint32_t *groups,Vec3 *output,size_t first,size_t count){
    constexpr unsigned lanes=128;
    morph_device::vertex_normals<<<(count+lanes-1)/lanes,lanes,0,stream_>>>(sums,groups,output,first,count);
    checked(DOME_GPU(GetLastError)());
  }
  void skin_vertices(const skin_deformation::Joint *joints,const skin_deformation::Vertex *vertices,
      const Influence *influences,skin_deformation::Result *output,size_t count){
    constexpr unsigned lanes=128;
    skin_deformation::weighted_skin_vertices<<<(count+lanes-1)/lanes,lanes,0,stream_>>>(
        joints,vertices,influences,output,count);
    checked(DOME_GPU(GetLastError)());
  }
  void mirror_overlaps(mirror_overlap::View view,uint32_t first,uint32_t count,
      mirror_overlap::Metric metric,uint32_t allowance,mirror_overlap::Progress *progress,
      mirror_overlap::Pair *pairs,mirror_overlap::Status *status,bool initialize){
    constexpr unsigned lanes=128;
    checked(DOME_GPU(MemsetAsync)(status,0,sizeof(*status),stream_));
    key_reflected_bounds<<<(count+lanes-1)/lanes,lanes,0,stream_>>>(
        view,first,count,metric,allowance,progress,pairs,status,initialize);
    checked(DOME_GPU(GetLastError)());
  }
  template<class Data,class State,class Match>
  void mirror_keys(key_mirror::View view,const Vec3 *rest,const Data *data,size_t first,
      const key_mirror::Cell *cells,key_mirror::Metric metric,uint32_t allowance,State *progress,Match *matches,
      size_t count,uint32_t *status,bool initialize){
    constexpr unsigned lanes=128;
    key_mirror_search<<<(count+lanes-1)/lanes,lanes,0,stream_>>>(
        view,rest,data,first,cells,metric,allowance,progress,matches,count,status,initialize);
    checked(DOME_GPU(GetLastError)());
  }
  void clear_brush(float *values,size_t count){
    checked(DOME_GPU(MemsetAsync)(values,0,count*sizeof(float),stream_));
  }
  void brush(weight_brush::Stroke stroke,const Vec3 *points,float *previous,size_t count,
      weight_brush::Hit *hits,uint32_t *size){
    constexpr unsigned lanes=128;
    weight_brush_hits<<<(count+lanes-1)/lanes,lanes,0,stream_>>>(stroke,points,previous,count,hits,size);
    checked(DOME_GPU(GetLastError)());
  }
  void launch(SurfaceView view,const Vec3 *points,float radius,Hit *hits,size_t count,
              uint32_t *visits,uint32_t work,bool all_queries_fit){
    constexpr unsigned lanes=128;
    closest_triangles<<<(count+lanes-1)/lanes,lanes,0,stream_>>>(view,points,radius,hits,count,visits,work,all_queries_fit);
    checked(DOME_GPU(GetLastError)());
  }
  void voxelize(SurfaceView view,const uint64_t *ray_inverses,voxelize::Grid grid,uint32_t first,size_t count,
                voxelize::Progress *progress,uint64_t *distances,uint32_t *status,bool initialize){
    constexpr unsigned lanes=128;
    signed_voxels<<<(count+lanes-1)/lanes,lanes,0,stream_>>>(
        view,ray_inverses,grid,first,count,progress,distances,status,initialize);
    checked(DOME_GPU(GetLastError)());
  }
  void project_charts(SurfaceView view,const uint32_t *charts,const Vec3 *normals,
      const retopo_surface::ChartPoint *points,retopo_surface::ChartHit *hits,
      retopo_surface::Progress *progress,size_t count,uint32_t budget,uint32_t *status,bool first){
    constexpr unsigned lanes=128;
    project_source_charts<<<(count+lanes-1)/lanes,lanes,0,stream_>>>(
        view,charts,normals,points,hits,progress,count,budget,status,first);
    checked(DOME_GPU(GetLastError)());
  }
  void nearest(SurfaceView view,const Vec3 *points,retopo_surface::Hit *hits,
      retopo_surface::Progress *progress,size_t count,uint32_t budget,uint32_t *status,bool first){
    constexpr unsigned lanes=128;
    nearest_triangles<<<(count+lanes-1)/lanes,lanes,0,stream_>>>(view,points,hits,progress,count,budget,status,first);
    checked(DOME_GPU(GetLastError)());
  }
  void reset_transfer(retopo_surface::TransferStatus *status){
    checked(DOME_GPU(MemsetAsync)(status,0,sizeof(*status),stream_));
  }
  void transfer(SurfaceView view,const Vec3 *normals,const uint8_t *membership,
      retopo_surface::TransferMetric metric,const retopo_surface::TransferPoint *points,
      retopo_surface::TransferHit *hits,retopo_surface::Progress *progress,size_t count,
      retopo_surface::TransferStatus *status,bool first){
    constexpr unsigned lanes=128;
    const auto blocks=(count+lanes-1)/lanes;
    if(metric.affine)transfer_triangles<true><<<blocks,lanes,0,stream_>>>(
        view,normals,membership,metric,points,hits,progress,count,status,first);
    else transfer_triangles<false><<<blocks,lanes,0,stream_>>>(
        view,normals,membership,metric,points,hits,progress,count,status,first);
    checked(DOME_GPU(GetLastError)());
  }
};
} // namespace

std::unique_ptr<Query> upload(const Surface &surface){return std::make_unique<DeviceQuery<GpuApi>>(surface);}
} // namespace dome::detail::weight_transfer

namespace dome::detail::source_skin_device {
std::vector<Vec3> apply(std::span<const Vec3> points,const SkinWeights &skin,
    std::span<const AffineTransform> matrices,AffineVector origin,size_t scratch_bytes,
    const std::function<bool()> &cancelled) {
  const auto capacity=batch_capacity(points.size(),matrices.size(),scratch_bytes);
  weight_transfer::GpuApi api;
  return run(api,points,skin,matrices,origin,capacity,cancelled);
}
} // namespace dome::detail::source_skin_device

namespace dome::detail::frame_pose {
void apply(const NormalFrameLayout &layout,const Channels &channels,std::span<const Joint> joints,
           const SkinWeights *skin,PosedNormalFrames &out,const std::function<bool()> &cancelled) {
  weight_transfer::GpuApi api;
  run(api,layout,channels,joints,skin,out,cancelled);
}
} // namespace dome::detail::frame_pose

void dome::detail::morph_geometry(Mesh &mesh,std::span<const MorphTerm> terms,
    const MorphNormalSelection &select,const std::function<bool()> &cancelled) {
  weight_transfer::GpuApi api;
  morph_device::run(api,mesh,terms,select,cancelled);
}

namespace dome::detail::skin_deformation {
void apply(std::span<const Joint> joints,const Mesh &rest,const SkinWeights &weights,Mesh &posed,
           const std::function<bool()> &cancelled) {
  weight_transfer::GpuApi api;
  run(api,joints,rest,weights,posed,cancelled);
}
} // namespace dome::detail::skin_deformation

namespace dome::detail::mirror_overlap {
std::unique_ptr<Query> upload(std::span<const Box> boxes,std::span<const Node> nodes,
                             std::span<const uint32_t> order){
  return std::make_unique<DeviceQuery<weight_transfer::GpuApi>>(boxes,nodes,order);
}
}

namespace dome::detail::key_mirror {
std::unique_ptr<Query<uint32_t>> upload(std::span<const Bin> bins,std::span<const uint32_t> order,
                                       std::span<const Vec3> rest,std::span<const Vec3> delta){
  return std::make_unique<VertexQuery<weight_transfer::GpuApi>>(bins,order,rest,delta,std::min(rest.size(),batch_capacity));
}
std::unique_ptr<Query<TriangleMatch>> upload_triangles(std::span<const Bin> bins,std::span<const uint32_t> order,
    std::span<const Vec3> rest,std::span<const uint32_t> indices,size_t capacity){
  return std::make_unique<TriangleQuery<weight_transfer::GpuApi>>(bins,order,rest,indices,capacity);
}
}

namespace dome::detail::weight_brush {
std::unique_ptr<Query> upload(std::span<const Capsule> direct,std::span<const Capsule> reflected,bool reusable){
  return std::make_unique<DeviceQuery<weight_transfer::GpuApi>>(direct,reflected,reusable);
}
}

namespace dome::detail::weight_cleanup {
std::unique_ptr<Query> upload(std::span<const uint8_t> locks) {
  return std::make_unique<DeviceQuery<weight_transfer::GpuApi>>(locks);
}
}

namespace dome::detail::retopo_surface {
std::unique_ptr<ChartQuery> upload_charts(const weight_transfer::Surface &surface,
    std::span<const uint32_t> charts,std::span<const Vec3> normals){
  return std::make_unique<DeviceChartQuery<weight_transfer::GpuApi>>(surface,charts,normals);
}
std::unique_ptr<Query> upload(const weight_transfer::Surface &surface){
  return std::make_unique<DeviceQuery<weight_transfer::GpuApi>>(surface);
}
std::unique_ptr<TransferQuery> upload_transfer(const weight_transfer::Surface &surface,
    std::span<const Vec3> normals,TransferMetric metric){
  return std::make_unique<DeviceTransferQuery<weight_transfer::GpuApi>>(surface,normals,metric);
}
}
namespace dome::detail::voxelize {
std::unique_ptr<Query> upload(const weight_transfer::Surface &surface,std::span<const uint64_t> ray_inverses,
                              Grid grid){
  return std::make_unique<DeviceQuery<weight_transfer::GpuApi>>(surface,ray_inverses,grid);
}
}
#undef DOME_GPU
