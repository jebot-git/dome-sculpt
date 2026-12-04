// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/mesh.hpp"
#include "atlas-detail.hpp"
#include "uv-overlap.hpp"
#include "xatlas.h"
#include <bit>
#include <memory>
#include <mutex>
#include <numeric>
#include <exception>
#include <atomic>
namespace dome {
namespace {
// xatlas may invoke progress on arbitrary native workers. Serialize the caller's
// predicate and capture every exception before returning across the C callback.
// This context outlives Atlas destruction, including AddMesh task completion.
class AtlasCancellation {
  const std::function<bool()> &predicate_;
  std::mutex mutex_;
  std::exception_ptr error_;
  bool cancelled_ = false;
  std::atomic_bool synchronization_failed_{false};
public:
  explicit AtlasCancellation(const std::function<bool()> &predicate):predicate_(predicate){}
  bool progress() noexcept {
    try {
      std::lock_guard lock(mutex_);
      if(cancelled_||error_)return false;
      try {cancelled_=predicate_&&predicate_();}
      catch(...){error_=std::current_exception();}
      return !cancelled_&&!error_;
    } catch(...) {synchronization_failed_.store(true);return false;}
  }
  void checkpoint() {
    if(!predicate_)return;
    if(synchronization_failed_.load())throw std::runtime_error("Atlas cancellation synchronization failed");
    (void)progress();
    std::exception_ptr error;bool cancelled;
    {std::lock_guard lock(mutex_);error=error_;cancelled=cancelled_;}
    if(error)std::rethrow_exception(error);
    if(cancelled)throw std::runtime_error("UV atlas preparation cancelled");
  }
  static bool callback(xatlas::ProgressCategory,int,void *context) noexcept {
    return static_cast<AtlasCancellation*>(context)->progress();
  }
};
// Use precisely the float differences consumed by strict paint rasterization.
double paint_uv_area(const std::array<float,2> &a,const std::array<float,2> &b,
                     const std::array<float,2> &c) {
  return double(b[1]-c[1])*(a[0]-c[0])+double(c[0]-b[0])*(a[1]-c[1]);
}

std::vector<uint32_t> color_chart_materials(const Mesh &mesh,
    std::span<const std::array<float,4>> colors,size_t max_bytes,
    const std::function<bool()> &cancelled) {
  if(colors.empty())return {};
  const auto stop=[&]{if(cancelled&&cancelled())throw std::runtime_error("Color seam atlas cancelled");};
  stop();
  const size_t corners=mesh.indices.size(),faces=corners/3;
  if(colors.size()!=mesh.positions.size()||colors.size()>2'000'000||corners>6'000'000)
    throw std::invalid_argument("Color seam atlas requires complete ordered source geometry");
  if(std::ranges::all_of(colors,[&](const auto &rgba){return rgba==colors.front();}))return {};
  struct Position {
    std::array<uint32_t,3> bits;
    uint32_t vertex;
    auto operator<=>(const Position &)const=default;
  };
  struct Edge {
    uint32_t start,end,corner;
    auto operator<=>(const Edge &)const=default;
  };
  const auto vertex_bytes=colors.size()*(sizeof(Position)+sizeof(colors.front())+sizeof(uint32_t));
  const auto edge_bytes=corners*(sizeof(Edge)+2*sizeof(uint32_t))+
      faces*(4*sizeof(uint32_t)+sizeof(uint8_t));
  if(vertex_bytes>max_bytes)
    throw std::length_error("Color seam atlas exceeds its working budget");
  std::vector<uint32_t> coincident(colors.size());
  bool distinct_coincident_colors=false;
  {
    std::vector<Position> ordered;
    ordered.reserve(colors.size());
    const auto bits=[](float x){return x==0?0u:std::bit_cast<uint32_t>(x);};
    for(size_t v=0;v<mesh.positions.size();++v){
      if((v&1023)==0)stop();
      const auto p=mesh.positions[v];
      ordered.push_back({{bits(p.x),bits(p.y),bits(p.z)},uint32_t(v)});
    }
    std::ranges::sort(ordered);
    uint32_t owner=0;
    for(size_t v=0;v<ordered.size();++v){
      if((v&1023)==0)stop();
      if(v){
        if(ordered[v].bits!=ordered[v-1].bits)++owner;
        else distinct_coincident_colors|=colors[ordered[v].vertex]!=colors[ordered[v-1].vertex];
      }
      coincident[ordered[v].vertex]=owner;
    }
  }
  if(!distinct_coincident_colors)return {};
  if(edge_bytes>max_bytes-vertex_bytes)
    throw std::length_error("Color seam atlas exceeds its working budget");
  const auto endpoints=[&](uint32_t c){
    auto a=mesh.indices[c],b=mesh.indices[c-c%3+(c+1)%3];
    if(coincident[a]>coincident[b])std::swap(a,b);
    return std::array{a,b};
  };
  std::vector<Edge> edges;
  edges.reserve(corners);
  for(uint32_t c=0;c<corners;++c){
    if((c&1023)==0)stop();
    const auto [a,b]=endpoints(c);
    edges.push_back({coincident[a],coincident[b],c});
  }
  std::ranges::sort(edges);
  std::vector<uint32_t> groups(faces),sizes(faces,1);
  std::iota(groups.begin(),groups.end(),0u);
  const auto root=[&](uint32_t f){
    while(groups[f]!=f){groups[f]=groups[groups[f]];f=groups[f];}
    return f;
  };
  const auto same_color=[&](const Edge &a,const Edge &b){
    const auto [a0,a1]=endpoints(a.corner);
    const auto [b0,b1]=endpoints(b.corner);
    return colors[a0]==colors[b0]&&colors[a1]==colors[b1];
  };
  // Each geometric edge's color signature is affine between its endpoints.
  // Connected faces with matching endpoint colors may share a chart.
  std::vector<std::array<uint32_t,2>> seams;
  for(uint32_t begin=0;begin<edges.size();){
    uint32_t end=begin+1;
    bool different=false;
    while(end<edges.size()&&edges[end].start==edges[begin].start&&edges[end].end==edges[begin].end){
      if((end&1023)==0)stop();
      different|=!same_color(edges[begin],edges[end]);
      ++end;
    }
    if(different)seams.push_back({begin,end});
    else for(uint32_t i=begin+1;i<end;++i){
      if((i&1023)==0)stop();
      auto a=root(edges[begin].corner/3),b=root(edges[i].corner/3);
      if(a==b)continue;
      if(sizes[a]<sizes[b])std::swap(a,b);
      groups[b]=a;sizes[a]+=sizes[b];
    }
    begin=end;
    stop();
  }
  if(seams.empty())return {};
  std::vector<uint32_t> seen(faces,UINT32_MAX),materials(faces);
  std::vector<uint8_t> separate(faces);
  // A color seam can end inside a connected region. If faces on its two
  // sides rejoin around that endpoint, isolate the incident faces so the
  // chart builder still cannot weld over the discontinuity.
  for(const auto [begin,end]:seams){
    stop();
    bool connected=false;
    for(uint32_t i=begin;i<end;++i){
      if((i&1023)==0)stop();
      auto &previous=seen[root(edges[i].corner/3)];
      if(previous==UINT32_MAX||previous<begin)previous=i;
      else connected|=!same_color(edges[previous],edges[i]);
    }
    if(connected)for(uint32_t i=begin;i<end;++i){
      if((i&1023)==0)stop();
      separate[edges[i].corner/3]=1;
    }
  }
  for(uint32_t f=0;f<faces;++f){
    if((f&1023)==0)stop();
    materials[f]=separate[f]?uint32_t(faces)+f:root(f);
  }
  return materials;
}
}
static AtlasInfo unwrap_with_materials(Mesh &mesh,uint32_t resolution,uint32_t padding,
    detail::AtlasDiagnostics *diagnostics,const std::function<bool()> &cancelled,
    std::span<const uint32_t> chart_materials) {
  AtlasCancellation cancellation(cancelled);
  cancellation.checkpoint();
  mesh.validate();
  if (!chart_materials.empty() && chart_materials.size()!=mesh.indices.size()/3)
    throw std::invalid_argument("Atlas face charts do not match the ordered mesh");
  cancellation.checkpoint();
  if (resolution < 64 || resolution > 8192 || padding > resolution / 8)
    throw std::invalid_argument("Invalid atlas resolution or padding");
  constexpr size_t maximum_vertices=2'000'000, maximum_corners=6'000'000;
  if(mesh.positions.size()>maximum_vertices || mesh.indices.size()>maximum_corners)
    throw std::length_error("Atlas mesh exceeds the bounded vertex/face policy");
  std::unique_ptr<xatlas::Atlas, decltype(&xatlas::Destroy)> atlas(
      xatlas::Create(), xatlas::Destroy);
  if (!atlas)
    throw std::bad_alloc();
  if(cancelled)xatlas::SetProgressCallback(atlas.get(),AtlasCancellation::callback,&cancellation);
  // xatlas rejects triangles using an absolute area epsilon. Authoring units
  // are metres, and valid small sculpt features can fall below that epsilon.
  // Parameterize normalized positions, then keep original metre-space geometry
  // through xref. Do not discard tiny faces and leave holes in the export.
  Vec3 low = mesh.positions.front(), high = low;
  for (auto p : mesh.positions) {
    cancellation.checkpoint();
    low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
    high = {std::max(high.x, p.x), std::max(high.y, p.y),
            std::max(high.z, p.z)};
  }
  double minimum_area = INFINITY;
  for (size_t i = 0; i < mesh.indices.size(); i += 3) {
    cancellation.checkpoint();
    auto a = mesh.positions[mesh.indices[i]],
         b = mesh.positions[mesh.indices[i + 1]],
         c = mesh.positions[mesh.indices[i + 2]];
    double ux=double(b.x)-a.x,uy=double(b.y)-a.y,uz=double(b.z)-a.z,
           vx=double(c.x)-a.x,vy=double(c.y)-a.y,vz=double(c.z)-a.z;
    minimum_area = std::min(minimum_area,std::hypot(uy*vz-uz*vy,uz*vx-ux*vz,ux*vy-uy*vx)*.5);
  }
  double extent = std::max({double(high.x)-low.x,double(high.y)-low.y,double(high.z)-low.z});
  double scale = std::max(1024. / extent, std::sqrt(.0001 / minimum_area));
  // Keep xatlas's float cross products and their squared lengths finite. A
  // geometry range too wide for this common float frame can still have ignored
  // tiny faces; the independent chart fallback below preserves those faces.
  scale=std::min(scale,1e7/extent);
  std::array<double,3> center{(double(low.x)+high.x)*.5,(double(low.y)+high.y)*.5,(double(low.z)+high.z)*.5};
  std::vector<Vec3> normalized_positions;
  normalized_positions.reserve(mesh.positions.size());
  for (auto p : mesh.positions) {
    cancellation.checkpoint();
    normalized_positions.push_back({float((double(p.x)-center[0])*scale),float((double(p.y)-center[1])*scale),float((double(p.z)-center[2])*scale)});
  }
  xatlas::MeshDecl input{};
  input.vertexCount = uint32_t(mesh.positions.size());
  input.vertexPositionData = normalized_positions.data();
  input.vertexPositionStride = sizeof(Vec3);
  input.vertexNormalData = mesh.normals.data();
  input.vertexNormalStride = sizeof(Vec3);
  input.indexCount = uint32_t(mesh.indices.size());
  input.indexData = mesh.indices.data();
  input.indexFormat = xatlas::IndexFormat::UInt32;
  input.faceMaterialData = chart_materials.empty()?nullptr:chart_materials.data();
  auto error = xatlas::AddMesh(atlas.get(), input);
  cancellation.checkpoint();
  if (error != xatlas::AddMeshError::Success)
    throw std::runtime_error(std::string("Atlas input: ") +
                             xatlas::StringForEnum(error));
  xatlas::ChartOptions chart{};
  chart.maxIterations = 4;
  xatlas::PackOptions pack{};
  pack.resolution = resolution;
  pack.padding = padding;
  pack.bilinear = true;
  pack.rotateCharts = true;
  pack.bruteForce = true;
  xatlas::Generate(atlas.get(), chart, pack);
  cancellation.checkpoint();
  if (atlas->meshCount != 1 || atlas->atlasCount != 1 || !atlas->width ||
      !atlas->height || atlas->width>8192 || atlas->height>8192)
    throw std::runtime_error(
        "The mesh needs multiple atlases; increase the texture resolution");
  const xatlas::Mesh *generated=&atlas->meshes[0];
  auto read_output=[&] {
    Mesh value;
    if(generated->vertexCount>maximum_vertices || generated->indexCount!=mesh.indices.size())
      throw std::length_error("Generated atlas exceeds native vertex limits or changed the source face count");
    value.positions.reserve(generated->vertexCount);value.normals.reserve(generated->vertexCount);value.uv.reserve(generated->vertexCount);
    for(uint32_t i=0;i<generated->vertexCount;++i) {
      cancellation.checkpoint();
      const auto &v=generated->vertexArray[i];
      if(v.xref>=mesh.positions.size())throw std::runtime_error("Invalid generated chart mapping");
      value.positions.push_back(mesh.positions[v.xref]);value.normals.push_back(mesh.normals[v.xref]);
      value.uv.push_back({v.uv[0]/atlas->width,v.uv[1]/atlas->height});
    }
    value.indices.assign(generated->indexArray,generated->indexArray+generated->indexCount);
    for(size_t c=0;c<value.indices.size();++c)
      if(value.indices[c]>=generated->vertexCount || generated->vertexArray[value.indices[c]].xref!=mesh.indices[c])
        throw std::runtime_error("Generated atlas changed source face/corner order");
    return value;
  };
  Mesh output=read_output();
  // A physically valid sculpt sliver may be rounded to a line or point by
  // xatlas's float UVs. Never move just one shared vertex (which can fold its
  // neighbours), discard the face, or relax strict paint validation. Promote
  // the affected face to its own padded, integer-texel chart in a reserved band.
  const size_t faces=output.indices.size()/3;
  std::vector<uint8_t> separate(faces);
  size_t separated=0;
  constexpr double safe_area=1e-12; // Margin above strict paint's 1e-14 cutoff.
  auto invalid=[&](size_t face,float u_scale,float u_offset=0) {
    cancellation.checkpoint();
    std::array<std::array<float,2>,3> uv;
    for(size_t k=0;k<3;++k) {
      auto id=output.indices[face*3+k];uv[k]=output.uv[id];
      if(generated->vertexArray[id].atlasIndex!=0 || generated->vertexArray[id].chartIndex<0 || !std::isfinite(uv[k][0]) || !std::isfinite(uv[k][1]) ||
         uv[k][0]<0 || uv[k][0]>1 || uv[k][1]<0 || uv[k][1]>1)return true;
      uv[k][0]=u_offset+uv[k][0]*u_scale;
    }
    return std::abs(paint_uv_area(uv[0],uv[1],uv[2]))<safe_area;
  };
  auto separate_overlaps=[&](float scale,float offset) {
    std::vector<std::array<float,2>> transformed;
    std::span<const std::array<float,2>> coordinates=output.uv;
    if(scale!=1||offset!=0){transformed=output.uv;for(auto &uv:transformed)uv[0]=offset+uv[0]*scale;coordinates=transformed;}
    auto area=[&](uint32_t f){auto a=coordinates[output.indices[f*3]],b=coordinates[output.indices[f*3+1]],c=coordinates[output.indices[f*3+2]];
      return std::abs((double(b[0])-a[0])*(double(c[1])-a[1])-(double(b[1])-a[1])*(double(c[0])-a[0]));};
    detail::visit_uv_overlaps(output,coordinates,[&](uint32_t f){return separate[f]!=0;},[&](uint32_t a,uint32_t b){
      // Promote one colliding face at a time, preferring the smallest footprint.
      // No vertex is moved in its old chart, so adjacent faces cannot fold.
      auto chosen=area(a)<area(b)?a:b;if(!separate[chosen]){separate[chosen]=1;++separated;}return true;
    },cancelled);
    cancellation.checkpoint();
  };
  for(size_t face=0;face<faces;++face)if(invalid(face,1)){separate[face]=1;++separated;}
  separate_overlaps(1,0);
  if(separated) {
    const size_t initial=separated;
    // The later affine U compression must not shrink existing chart padding.
    // Repack only on fallback, with at least twice the requested padding and
    // bilinear margin; the reserved-band bound below guarantees U scale >= .5.
    pack.padding=2*(padding+1);xatlas::PackCharts(atlas.get(),pack);cancellation.checkpoint();
    if(atlas->meshCount!=1 || atlas->atlasCount!=1 || !atlas->width || !atlas->height || atlas->width>8192 || atlas->height>8192)
      throw std::length_error("Atlas at requested resolution "+std::to_string(resolution)+" cannot preserve chart padding while reserving "+
        std::to_string(initial)+" independent padded small-face charts; increase resolution or reduce padding");
    // PackCharts can replace output arrays. Do not retain the previous mesh or
    // vertex references across the repack.
    generated=&atlas->meshes[0];output=read_output();std::fill(separate.begin(),separate.end(),0);separated=0;
    for(size_t face=0;face<faces;++face)if(invalid(face,1)){separate[face]=1;++separated;}
  separate_overlaps(1,0);
  }
  uint32_t band=0, columns=0;
  const uint32_t gutter=padding+1, side=4, cell=side+2*gutter;
  const uint32_t rows=atlas->height/cell;
  uint32_t chart_count=atlas->chartCount;
  float u_scale=1,u_offset=0;
  if(separated) {
    auto capacity=[&] {
      return std::length_error("Atlas at requested resolution "+std::to_string(resolution)+
        " ("+std::to_string(atlas->width)+"x"+std::to_string(atlas->height)+") cannot fit "+
        std::to_string(separated)+" independent padded small-face charts; increase resolution or reduce padding");
    };
    // Columns double only when promotions exceed the current band capacity.
    // At most 13 passes are possible for the supported 8192-pixel bound.
    bool stable=false;
    for(unsigned pass=0;pass<14;++pass) {
      cancellation.checkpoint();
      if(!rows)throw capacity();
      const size_t needed=(separated+rows-1)/rows,half_width=atlas->width/2;
      if(half_width<=2*gutter)throw capacity();
      const size_t maximum_columns=(half_width-2*gutter)/cell;
      if(needed>maximum_columns)throw capacity();
      columns=1;
      // Retain bounded geometric growth, but use the final non-power-of-two
      // capacity rather than refusing a valid fit (e.g. 9 legal columns).
      while(columns<needed)columns=uint32_t(std::min(size_t(columns)*2,maximum_columns));
      band=columns*cell;u_offset=float(double(gutter)/atlas->width);u_scale=float(double(atlas->width-band-2*gutter)/atlas->width);
      const size_t previous=separated;
      for(size_t face=0;face<faces;++face)if(!separate[face] && invalid(face,u_scale,u_offset)){separate[face]=1;++separated;}
      separate_overlaps(u_scale,u_offset);
      if(separated==previous || separated<=size_t(columns)*rows){stable=true;break;}
    }
    if(!stable)throw std::length_error("Atlas small-face promotion exceeded its bounded packing passes");
    Mesh repaired;repaired.indices.resize(output.indices.size());
    const size_t predicted=size_t(output.positions.size())+3*separated;
    const size_t reserve=std::min(predicted,maximum_vertices);
    repaired.positions.reserve(reserve);repaired.normals.reserve(reserve);repaired.uv.reserve(reserve);
    std::vector<uint32_t> remap(output.positions.size(),UINT32_MAX);
    std::vector<uint8_t> active_charts(generated->chartCount);
    size_t chart=0;
    for(size_t face=0;face<faces;++face)for(size_t k=0;k<3;++k) {
      cancellation.checkpoint();
      const uint32_t old=output.indices[face*3+k];uint32_t id;
      if(separate[face]) {
        if(repaired.positions.size()>=maximum_vertices)throw std::length_error("Atlas small-face charts exceed the native vertex budget");
        id=uint32_t(repaired.positions.size());
        const uint32_t x=atlas->width-band+uint32_t(chart%columns)*cell+gutter,
                       y=uint32_t(chart/columns)*cell+gutter;
        repaired.positions.push_back(output.positions[old]);repaired.normals.push_back(output.normals[old]);
        repaired.uv.push_back({float(double(x+(k==1?side:0))/atlas->width),float(double(y+(k==2?side:0))/atlas->height)});
        if(k==2)++chart;
      } else {
        id=remap[old];
        if(id==UINT32_MAX) {
          if(repaired.positions.size()>=maximum_vertices)throw std::length_error("Atlas small-face charts exceed the native vertex budget");
          id=remap[old]=uint32_t(repaired.positions.size());repaired.positions.push_back(output.positions[old]);
          repaired.normals.push_back(output.normals[old]);auto uv=output.uv[old];uv[0]=u_offset+uv[0]*u_scale;repaired.uv.push_back(uv);
        }
        const auto index=generated->vertexArray[old].chartIndex;
        if(index<0 || size_t(index)>=active_charts.size())throw std::runtime_error("Invalid surviving atlas chart identity");
        active_charts[size_t(index)]=1;
      }
      repaired.indices[face*3+k]=id;
    }
    output=std::move(repaired);
    chart_count=uint32_t(std::count(active_charts.begin(),active_charts.end(),uint8_t(1))+separated);
  }
  double occupied=0;
  for(size_t c=0;c<output.indices.size();c+=3) {
    cancellation.checkpoint();
    auto a=output.uv[output.indices[c]],b=output.uv[output.indices[c+1]],d=output.uv[output.indices[c+2]];
    const double area=std::abs(paint_uv_area(a,b,d));
    if(!std::isfinite(area) || area<1e-14)throw std::runtime_error("Atlas produced a nonpaintable UV face after bounded repair");
    occupied+=area*.5;
  }
  output.validate();
  AtlasInfo info{atlas->width, atlas->height, chart_count,
                 separated?float(std::clamp(occupied,0.,1.)):atlas->utilization[0]};
  detail::AtlasDiagnostics report;
  if(diagnostics) {
    report.internal_padding=pack.padding;report.band_width=band;report.u_scale=u_scale;report.u_offset=u_offset;
    report.repaired_faces=separate;report.face_charts.resize(faces);uint32_t next=generated->chartCount;
    for(size_t face=0;face<faces;++face)report.face_charts[face]=separate[face]?next++:
      uint32_t(generated->vertexArray[generated->indexArray[face*3]].chartIndex);
  }
  cancellation.checkpoint();
  mesh = std::move(output);
  if(diagnostics)*diagnostics=std::move(report);
  return info;
}
AtlasInfo detail::unwrap_atlas(Mesh &mesh,uint32_t resolution,uint32_t padding,
    AtlasDiagnostics *diagnostics,const std::function<bool()> &cancelled,std::span<const uint32_t> face_charts) {
  return unwrap_with_materials(mesh,resolution,padding,diagnostics,cancelled,face_charts);
}
AtlasInfo detail::unwrap_source_color_atlas(Mesh &mesh,std::span<const std::array<float,4>> colors,
    uint32_t resolution,uint32_t padding,size_t max_bytes,const std::function<bool()> &cancelled) {
  mesh.validate();
  const auto materials=color_chart_materials(mesh,colors,max_bytes,cancelled);
  return unwrap_with_materials(mesh,resolution,padding,nullptr,cancelled,materials);
}
AtlasInfo detail::unwrap_atlas(Mesh &mesh,uint32_t resolution,uint32_t padding,AtlasDiagnostics *diagnostics) {
  return detail::unwrap_atlas(mesh,resolution,padding,diagnostics,{});
}
std::vector<std::array<float,2>> detail::pack_oriented_chart_uvs(
    std::span<const std::array<float,2>> corners,std::span<const uint32_t> face_charts,
    uint32_t resolution,uint32_t padding,const std::function<bool()> &cancelled) {
  AtlasCancellation cancellation(cancelled);
  cancellation.checkpoint();
  if(corners.empty()||corners.size()>1'200'000||corners.size()!=face_charts.size()*3||
      resolution<64||resolution>2048||padding>resolution/8)
    throw std::invalid_argument("Invalid oriented remesh atlas input");
  for(size_t i=0;i<corners.size();++i){
    if((i&1023)==0)cancellation.checkpoint();
    for(float coordinate:corners[i])if(!std::isfinite(coordinate)||std::abs(coordinate)>1e5f)
      throw std::invalid_argument("Remesh chart coordinates exceed the finite packing range");
  }
  // UV-only charts join equal projected corners within each protected chart.
  // Independent corner indices keep coincident UVs in different slots apart.
  Mesh ordered;
  ordered.indices.resize(corners.size());
  std::iota(ordered.indices.begin(),ordered.indices.end(),0u);
  std::unique_ptr<xatlas::Atlas,decltype(&xatlas::Destroy)> atlas(xatlas::Create(),xatlas::Destroy);
  if(!atlas)throw std::bad_alloc();
  if(cancelled)xatlas::SetProgressCallback(atlas.get(),AtlasCancellation::callback,&cancellation);
  xatlas::UvMeshDecl input{};
  input.vertexUvData=corners.data();
  input.vertexCount=uint32_t(corners.size());
  input.vertexStride=sizeof(corners.front());
  input.indexData=ordered.indices.data();
  input.indexCount=uint32_t(ordered.indices.size());
  input.indexFormat=xatlas::IndexFormat::UInt32;
  input.faceMaterialData=face_charts.data();
  const auto error=xatlas::AddUvMesh(atlas.get(),input);
  cancellation.checkpoint();
  if(error!=xatlas::AddMeshError::Success)
    throw std::invalid_argument(std::string("Oriented remesh atlas input: ")+xatlas::StringForEnum(error));
  xatlas::ComputeCharts(atlas.get());
  cancellation.checkpoint();
  xatlas::PackOptions pack{};
  pack.resolution=resolution;
  pack.padding=padding;
  pack.rotateChartsToAxis=false;
  pack.rotateCharts=false;
  pack.bilinear=true;
  bool fitted=false;
  for(unsigned attempt=0;attempt<4;++attempt){
    xatlas::PackCharts(atlas.get(),pack);
    cancellation.checkpoint();
    fitted=atlas->meshCount==1&&atlas->atlasCount==1&&atlas->width&&atlas->height&&
        atlas->width<=resolution&&atlas->height<=resolution;
    if(fitted)break;
    pack.texelsPerUnit=atlas->texelsPerUnit*.72f;
  }
  if(!fitted)throw std::length_error("Projected remesh UV charts need more writable atlas space");
  const auto &mesh=atlas->meshes[0];
  if(mesh.indexCount!=corners.size())
    throw std::logic_error("Oriented remesh atlas lost its ordered corners");
  std::vector<std::array<float,2>> output(corners.size());
  for(size_t i=0;i<corners.size();++i){
    if((i&1023)==0)cancellation.checkpoint();
    const auto index=mesh.indexArray[i];
    if(index>=mesh.vertexCount)
      throw std::logic_error("Oriented remesh atlas emitted an invalid vertex index");
    const auto &vertex=mesh.vertexArray[index];
    if(vertex.xref!=i||vertex.atlasIndex!=0||vertex.chartIndex<0)
      throw std::invalid_argument("Projected remesh UVs lost a paintable corner");
    output[i]={vertex.uv[0]/atlas->width,vertex.uv[1]/atlas->height};
    for(float coordinate:output[i])if(!std::isfinite(coordinate)||coordinate<0||coordinate>1)
      throw std::invalid_argument("Oriented remesh atlas left the writable tile");
  }
  // Match the strict paint area test and reject analytic overlaps even when a
  // crossing happens to fall between raster texels.
  for(size_t i=0;i<output.size();i+=3){
    if((i&1023)==0)cancellation.checkpoint();
    const auto before=paint_uv_area(corners[i],corners[i+1],corners[i+2]);
    const auto after=paint_uv_area(output[i],output[i+1],output[i+2]);
    if(std::abs(after)<1e-12||std::signbit(before)!=std::signbit(after))
      throw std::invalid_argument("Oriented remesh atlas collapsed or reversed a projected UV face");
  }
  ordered.positions.resize(output.size());
  if(!visit_uv_overlaps(ordered,output,[](uint32_t){return false;},
                      [](uint32_t,uint32_t){return false;},cancelled))
    throw std::invalid_argument("Projected remesh UV charts overlap in their writable atlas");
  cancellation.checkpoint();
  return output;
}
AtlasInfo unwrap(Mesh &mesh,uint32_t resolution,uint32_t padding,const std::function<bool()> &cancelled) {
  return detail::unwrap_atlas(mesh,resolution,padding,nullptr,cancelled);
}
AtlasInfo unwrap(Mesh &mesh,uint32_t resolution,uint32_t padding) {
  return detail::unwrap_atlas(mesh,resolution,padding,nullptr);
}
} // namespace dome
