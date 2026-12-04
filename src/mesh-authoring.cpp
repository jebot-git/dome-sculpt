// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/mesh-authoring.hpp"
#include "native-paint-sampling.hpp"
#include "dome/mesh-processing.hpp"
#include "dome/remesh.hpp"
#include "dome/polygon-color.hpp"
#include "dome/polygon-scene.hpp"
#include "deformation-active.hpp"
#include "mtoon-uv.hpp"
#include "polygon-conversion.hpp"
#include "retopo-framed-paint.hpp"
#include "text-utf8.hpp"
#include "texture-set-paint-access.hpp"
#include "texture-set-surface.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <set>
#include <tuple>
namespace dome {
namespace {
using Point = std::array<float, 3>;
Point coordinates(Vec3 p) { return {p.x, p.y, p.z}; }

Mesh remesh_polygon_input(const PolygonAuthority &polygon, const Mesh &posed,
                          const PolygonLimits &limits, std::vector<uint64_t> &identities,
                          std::span<const std::array<float,2>> authored_uv,
                          std::vector<std::array<float,2>> &parameter_uv) {
  const auto stop = [&] {
    if (limits.cancelled && limits.cancelled())
      throw std::runtime_error("Remesh polygon preparation cancelled");
  };
  const auto render = polygon.topology.triangulate(limits);
  if (render.vertices.size()!=posed.positions.size())
    throw std::logic_error("Remesh lost the polygon vertex correspondence");
  const auto colors = polygon.colors ? polygon.colors->packed(polygon.topology, limits) : std::vector<PolygonRgba>{};
  if (!colors.empty() && colors.size()!=posed.positions.size())
    throw std::logic_error("Remesh lost the polygon colour correspondence");
  using VertexKey = std::tuple<PolygonId,std::array<float,2>,PolygonRgba,std::array<float,2>>;
  std::map<VertexKey, uint32_t> vertices;
  std::map<PolygonId, Point> positions;
  std::vector<uint32_t> remap;
  remap.reserve(render.vertices.size());
  Mesh out;
  for (size_t i=0; i<render.vertices.size(); ++i) {
    stop();
    const auto id=render.vertices[i];
    const auto point=coordinates(posed.positions[i]);
    const auto [placed, new_position]=positions.emplace(id,point);
    if (!new_position && placed->second!=point)
      throw std::invalid_argument("Remesh cannot join inconsistently posed corners of a polygon vertex");
    const auto uv=authored_uv.empty()?std::array<float,2>{}:authored_uv[i];
    const auto [entry, added]=vertices.try_emplace(
        VertexKey{id,posed.uv[i],colors.empty()?PolygonRgba{}:colors[i],uv},uint32_t(out.positions.size()));
    if (added) {
      out.positions.push_back(posed.positions[i]);
      out.normals.push_back(posed.normals[i]);
      out.uv.push_back(posed.uv[i]);
      out.uv_pins.push_back(0);
      identities.push_back(id);
      if(!authored_uv.empty())parameter_uv.push_back(uv);
    }
    remap.push_back(entry->second);
    if (!posed.uv_pins.empty() && posed.uv_pins[i]) out.uv_pins[entry->second]=1;
  }
  std::set<std::pair<PolygonId, PolygonId>> hard_edges;
  for (const auto &edge:polygon.topology.edges()) {
    stop();
    if (edge.hard) hard_edges.emplace(std::minmax(edge.a,edge.b));
  }
  out.indices.resize(posed.indices.size());
  out.uv_seams=posed.uv_seams;
  out.uv_seams.resize(posed.indices.size());
  // Two neighbouring triangles may agree at the ends of an edge yet have
  // different colour gradients. Protect that edge so their piecewise field
  // stays exact when new faces are formed.
  using Gradient = std::array<std::array<double, 2>, 4>;
  std::vector<Gradient> gradients;
  if (!colors.empty()) gradients.reserve(posed.indices.size()/3);
  std::map<std::pair<uint32_t, uint32_t>, size_t> edge_uses;
  for (size_t first=0; first<posed.indices.size(); first+=3) {
    stop();
    const auto i=posed.indices[first], j=posed.indices[first+1], k=posed.indices[first+2];
    Gradient gradient{};
    if (!colors.empty()) {
      const auto a=posed.uv[i], b=posed.uv[j], c=posed.uv[k];
      const double u=double(b[0])-a[0], v=double(b[1])-a[1];
      const double s=double(c[0])-a[0], t=double(c[1])-a[1];
      const double det=u*t-v*s;
      for (size_t channel=0; channel<4; ++channel) {
        const double x=double(colors[j][channel])-colors[i][channel];
        const double y=double(colors[k][channel])-colors[i][channel];
        gradient[channel]={(t*x-v*y)/det,(u*y-s*x)/det};
      }
      gradients.push_back(gradient);
    }
    for (size_t c=0; c<3; ++c) {
      const auto corner=first+c, next=first+(c+1)%3;
      const auto a=posed.indices[corner], b=posed.indices[next];
      out.indices[corner]=remap[a];
      if (hard_edges.contains(std::minmax(render.vertices[a],render.vertices[b]))) out.uv_seams[corner]=1;
      if (colors.empty()) continue;
      const auto [other, added]=edge_uses.try_emplace(std::minmax(remap[a],remap[b]),first/3);
      if (added) continue;
      const auto &previous=gradients[other->second];
      for (size_t channel=0; channel<4 && !out.uv_seams[corner]; ++channel)
        for (size_t axis=0; axis<2; ++axis) {
          const auto x=previous[channel][axis], y=gradient[channel][axis];
          if (!std::isfinite(x) || !std::isfinite(y) || std::abs(x-y)>1e-5*std::max({1.,std::abs(x),std::abs(y)}))
            out.uv_seams[corner]=1;
        }
      edge_uses.erase(other);
    }
  }
  return out;
}

PolygonMesh connected_remesh_polygons(const RemeshResult &remesh, const PolygonLimits &limits) {
  const auto &mesh=remesh.mesh;
  const auto stop = [&] {
    if (limits.cancelled && limits.cancelled())
      throw std::runtime_error("Remesh polygon publication cancelled");
  };
  std::vector<uint32_t> parent(mesh.positions.size());
  std::iota(parent.begin(),parent.end(),uint32_t(0));
  const auto root=[&](uint32_t i) {
    while (parent[i]!=i) { parent[i]=parent[parent[i]]; i=parent[i]; }
    return i;
  };
  const auto join=[&](uint32_t a,uint32_t b) {
    a=root(a); b=root(b);
    parent[std::max(a,b)]=std::min(a,b);
  };
  if (!remesh.vertex_ids.empty()) {
    std::map<uint64_t,uint32_t> owners;
    for (uint32_t i=0; i<mesh.positions.size(); ++i) {
      stop();
      const auto [other, added]=owners.try_emplace(remesh.vertex_ids.at(i),i);
      if (!added) {
        if (coordinates(mesh.positions[i])!=coordinates(mesh.positions[other->second]))
          throw std::logic_error("Remesh vertex identity acquired inconsistent positions");
        join(i,other->second);
      }
    }
  } else {
    // Attribute-only meshes lack an authoring identity. Pair seam copies
    // across exact shared edges without welding shells that touch at one point.
    std::map<std::pair<Point, Point>,std::array<uint32_t, 2>> edges;
    for (size_t i=0; i<mesh.indices.size(); i+=3) {
      stop();
      for (size_t c=0; c<3; ++c) {
        auto a=mesh.indices[i+c], b=mesh.indices[i+(c+1)%3];
        auto x=coordinates(mesh.positions[a]), y=coordinates(mesh.positions[b]);
        if (y<x) { std::swap(a,b); std::swap(x,y); }
        const auto [other, added]=edges.try_emplace({x,y},std::array{a,b});
        if (!added) { join(a,other->second[0]); join(b,other->second[1]); }
      }
    }
  }
  std::vector<Vec3> positions;
  std::vector<uint32_t> packed(mesh.positions.size(),UINT32_MAX);
  std::vector<std::vector<uint32_t>> faces;
  faces.reserve(mesh.indices.size()/3);
  for (size_t i=0; i<mesh.indices.size(); i+=3) {
    stop();
    auto &face=faces.emplace_back();
    face.reserve(3);
    for (size_t c=0; c<3; ++c) {
      const auto vertex=root(mesh.indices[i+c]);
      auto &id=packed[vertex];
      if (id==UINT32_MAX) { id=uint32_t(positions.size()); positions.push_back(mesh.positions[vertex]); }
      face.push_back(id);
    }
  }
  return PolygonMesh::from_faces(positions,faces,limits);
}

std::shared_ptr<const PolygonColorField> remesh_polygon_colors(
    const PolygonAuthority &source, const PolygonMesh &target,
    const RemeshResult &remesh, bool reversed, const PolygonLimits &limits) {
  const auto original = source.topology.triangulate(limits);
  const auto &faces = target.faces();
  if (remesh.source_corners.size() != faces.size() * 3)
    throw std::logic_error("Remesh lost its ordered polygon colour correspondence");
  std::vector<PolygonCornerSource> transfers;
  transfers.reserve(remesh.source_corners.size());
  constexpr std::array<size_t, 3> reversed_corner{0, 2, 1};
  for (size_t face = 0; face < faces.size(); ++face) {
    if (limits.cancelled && limits.cancelled())
      throw std::runtime_error("Remesh colour transfer cancelled");
    for (size_t k = 0; k < 3; ++k) {
      const auto &hit = remesh.source_corners[3 * face + (reversed ? reversed_corner[k] : k)];
      PolygonCornerSource transfer{faces[face].corners[k].id, {}};
      const double sum = double(hit.barycentric[0]) + hit.barycentric[1] + hit.barycentric[2];
      if (!std::isfinite(sum) || sum <= 0)
        throw std::logic_error("Remesh colour transfer lost its barycentric weights");
      for (size_t corner = 0; corner < 3; ++corner) {
        const auto local_corner = reversed ? reversed_corner[corner] : corner;
        const auto vertex = original.mesh.indices.at(3 * size_t(hit.triangle) + local_corner);
        transfer.weights.emplace_back(original.corners.at(vertex), hit.barycentric[corner] / sum);
      }
      transfers.push_back(std::move(transfer));
    }
  }
  return std::make_shared<const PolygonColorField>(transfer_polygon_colors(
      source.topology, *source.colors, target, transfers, limits));
}
std::vector<std::array<float,2>> remesh_mtoon_uv(const Mesh &source,
    std::span<const std::array<float,2>> authored,const PolygonMesh &polygon,
    const PolygonRender &derivative,const RemeshResult &remesh,bool reverse,
    detail::RetopoTransferBudget &budget){
  if(authored.empty())return {};
  const auto &faces=polygon.faces();
  if(authored.size()!=source.positions.size()||remesh.source_corners.size()!=3*faces.size()||
     derivative.corners.size()!=remesh.source_corners.size())
    throw std::logic_error("Remesh MToon UVs lost their source or destination corners");
  budget.reserve(derivative.corners.size(),sizeof(std::array<float,2>));
  budget.work(derivative.corners.size()*8);
  std::vector<std::array<float,2>> uv;
  uv.reserve(derivative.corners.size());
  constexpr std::array<size_t,3> reverse_order{0,2,1};
  for(size_t face=0;face<faces.size();++face){
    if((face&1023)==0&&budget.cancelled()&&budget.cancelled()())
      throw std::runtime_error("Remesh MToon coordinate transfer cancelled");
    for(size_t corner=0;corner<3;++corner){
      if(derivative.corners[uv.size()]!=faces[face].corners[corner].id)
        throw std::logic_error("Remesh MToon UVs differ from the packed polygon corner order");
      const auto &hit=remesh.source_corners[3*face+(reverse?reverse_order[corner]:corner)];
      const double sum=double(hit.barycentric[0])+hit.barycentric[1]+hit.barycentric[2];
      if(!std::isfinite(sum)||sum<=0)
        throw std::logic_error("Remesh MToon UVs lost their barycentric weights");
      std::array<double,2> value{};
      for(size_t k=0;k<3;++k){
        const auto owner=source.indices.at(3*size_t(hit.triangle)+(reverse?reverse_order[k]:k));
        for(size_t axis=0;axis<2;++axis)value[axis]+=authored[owner][axis]*double(hit.barycentric[k])/sum;
      }
      uv.push_back({float(value[0]),float(value[1])});
    }
  }
  return uv;
}
} // namespace

size_t condition_sculpt_normals(Mesh &mesh,const std::function<bool()> &cancelled) {
  auto stop=[&]{if(cancelled&&cancelled())throw std::runtime_error("Sculpt normal preparation cancelled");};
  stop();mesh.validate();
  if(!mesh.uv.empty()||!mesh.uv_pins.empty()||!mesh.uv_seams.empty())
    throw std::logic_error("Sculpt normals must be prepared before authored UVs and painting");
  if(mesh.positions.size()>2'000'000||mesh.indices.size()>6'000'000)
    throw std::length_error("Sculpt normal preparation exceeds the surface budget");
  std::vector<std::pair<size_t,Vec3>> repairs;
  for(size_t face=0;face<mesh.indices.size();face+=3) {
    if((face&1023)==0)stop();
    auto a=mesh.positions[mesh.indices[face]],b=mesh.positions[mesh.indices[face+1]],c=mesh.positions[mesh.indices[face+2]];
    double x=double(b.x)-a.x,y=double(b.y)-a.y,z=double(b.z)-a.z;
    double u=double(c.x)-a.x,v=double(c.y)-a.y,w=double(c.z)-a.z;
    double nx=y*w-z*v,ny=z*u-x*w,nz=x*v-y*u,length=std::hypot(nx,ny,nz);
    Vec3 normal{float(nx/length),float(ny/length),float(nz/length)};
    bool unsafe=false;
    for(int k=0;k<3;++k) {
      auto n=mesh.normals[mesh.indices[face+k]];
      unsafe|=dome::length(n)<1e-8f || dot(normalized(n),normal)<1e-4f;
    }
    if(unsafe) {
      if(repairs.size()>=(2'000'000-mesh.positions.size())/3)
        throw std::length_error("Sculpt normal corner splits exceed the surface budget");
      repairs.emplace_back(face,normal);
    }
  }
  if(repairs.empty())return 0;
  Mesh prepared=mesh;prepared.positions.reserve(mesh.positions.size()+repairs.size()*3);
  prepared.normals.reserve(mesh.normals.size()+repairs.size()*3);
  for(auto [face,normal]:repairs) {
    stop();for(int k=0;k<3;++k) {
      auto old=mesh.indices[face+k];prepared.indices[face+k]=uint32_t(prepared.positions.size());
      prepared.positions.push_back(mesh.positions[old]);prepared.normals.push_back(normal);
    }
  }
  stop();mesh=std::move(prepared);return repairs.size();
}

uint64_t create_voxel_sculpt(Scene &scene, float world_voxel_mm,
                             const std::function<bool()> &cancelled) {
  if (!std::isfinite(world_voxel_mm) || world_voxel_mm < .01f ||
      world_voxel_mm > 1000)
    throw std::invalid_argument("Voxel size must be between 0.01 and 1000 mm");
  scene.validate();
  auto source = scene.active();
  auto placement = scene.world_transform(source.id);
  if (!source.visible || source.locked)
    throw std::logic_error("Show and unlock the source before voxel remeshing");
  if (scene.objects().size() >= 256)
    throw std::length_error("The scene object limit is reached");
  size_t used = 0;
  for (auto &object : scene.objects())
    used += object.volume->stored_samples();
  if (used >= 4'000'000)
    throw std::length_error("No sculpt sample budget remains for a new object");
  Mesh mesh;
  if (source.mesh_active) {
    if (!source.painted)
      throw std::logic_error("The source has no prepared mesh");
    mesh=detail::native_paint_pose(source,cancelled);
  } else
    mesh = surface_mesh(*source.volume, cancelled);
  if (mesh.indices.empty())
    throw std::runtime_error("The source has no surface to remesh");
  VoxelizeOptions options;
  options.voxel_size = world_voxel_mm * .001f / placement.scale;
  options.max_grid_points = 4'000'000 - used;
  options.cancelled = cancelled;
  auto volume = mesh_to_volume(mesh, options);
  if (std::none_of(volume.voxels().begin(), volume.voxels().end(),
                   [](const auto &sample) { return sample.second < 0; }))
    throw std::runtime_error("Voxel size is too coarse for this shape; choose a finer size");
  if (cancelled && cancelled())
    throw std::runtime_error("Voxel remeshing cancelled");
  auto name = source.name.size() <= 250 ? source.name + " voxel" : "Voxel sculpt";
  auto id = scene.add(std::move(name), std::move(volume), placement);
  scene.object(id).material = source.material;
  scene.object(source.id).visible = false;
  return id;
}
uint64_t create_triangle_remesh(Scene &scene,float world_edge_mm,
                               const std::function<bool()> &cancelled) {
  auto stop=[&]{if(cancelled&&cancelled())throw std::runtime_error("Triangle remeshing cancelled");};
  stop();
  if(!std::isfinite(world_edge_mm)||world_edge_mm<.01f||world_edge_mm>1000)
    throw std::invalid_argument("Edge length must be between 0.01 and 1000 mm");
  scene.validate();
  const auto source=scene.active();
  if(!source.visible||source.locked)
    throw std::logic_error("Show and unlock the source before remeshing");
  const auto &sets = source.texture_sets;
  const auto authored_uv=detail::texture_set_mtoon_coordinates(source);
  if (sets && (source.appearance || (source.polygon && source.polygon->colors)))
    throw std::invalid_argument("Isotropic remesh needs prepared texture sets without separate corner colours");
  if(scene.objects().size()>=256)throw std::length_error("The scene object limit is reached");
  Mesh mesh;
  if(source.mesh_active){
    if(!source.painted)throw std::logic_error("The source has no prepared mesh");
    mesh=detail::native_paint_pose(source,cancelled);
  }else mesh=surface_mesh(*source.volume,cancelled);
  if(mesh.indices.empty())throw std::runtime_error("The source has no surface to remesh");
  const auto &original_paint = source.painted;
  const auto &binding = source.material_bindings;
  const bool polygon_source = source.polygon && source.polygon->active;
  const bool corner_colors = polygon_source && source.polygon->colors;
  const bool independent_field = source.mesh_active && original_paint && !sets &&
      !original_paint->paint_sampling_domain() && !original_paint->color_projection();
  const bool standalone = independent_field && !original_paint->normal_projection();
  const bool native_grid = standalone && !source.appearance && !original_paint->source_sampling_prepared() &&
      (polygon_source || original_paint->surface_diagnostics().policy==PaintUvPolicy::Strict) &&
      detail::TextureSetPaintAccess::remesh_native_grid(*original_paint);
  const bool plain_paint = native_grid && !binding && !original_paint->source_maps();
  const bool mapped_pbr = native_grid && !source.material.toon &&
      detail::retopology_mapped_pbr(*original_paint, binding);
  if (corner_colors && !(plain_paint || mapped_pbr))
    throw std::invalid_argument("Isotropic remesh needs native corner colours and paintable UVs on one atlas");
  const bool native_paint = plain_paint && (corner_colors ||
      detail::TextureSetPaintAccess::has_authored_layers(*original_paint));
  const bool imported = standalone && source.appearance && binding && original_paint->source_maps();
  const bool imported_pbr = imported && !binding->has_mtoon && !source.material.toon;
  const bool imported_toon = imported && binding->has_mtoon;
  const bool prepared_toon = independent_field && detail::prepared_retopology_mtoon(source);
  const bool framed = imported_pbr || imported_toon || prepared_toon;
  const bool native_toon = standalone && detail::native_texture_set_mtoon(
      original_paint.get(), source.appearance.get(), binding.get());
  const bool transfer_toon = imported_toon || prepared_toon || native_toon;
  const bool transfer_paint = native_paint || mapped_pbr || framed || native_toon || bool(sets);
  if (polygon_source && original_paint && !transfer_paint && (binding ||
      detail::TextureSetPaintAccess::has_authored_layers(*original_paint)))
    throw std::invalid_argument("Isotropic remesh cannot preserve this polygon's paint or material on its new atlas");
  const uint32_t resolution = transfer_paint ? original_paint->resolution() : 512;
  auto atlas_resolution=resolution;
  if (sets) for (const auto &field : sets->additional())
    if (!field.domain->triangles().empty()) atlas_resolution=std::min(atlas_resolution,field.painted->resolution());
  RemeshOptions options;options.target_length=world_edge_mm*.001f;
  options.maximum_projection_distance=options.target_length*.6f;options.cancelled=cancelled;
  PolygonLimits limits;limits.cancelled=cancelled;
  if(mesh.positions.size()>options.max_vertices||mesh.indices.size()/3>options.max_triangles)
    throw std::length_error("Remesh input exceeds its vertex/triangle budget");
  if(!authored_uv.empty()&&authored_uv.size()!=mesh.positions.size())
    throw std::logic_error("Remesh MToon UVs differ from the posed input vertices");
  // The paint sampler needs the original local corner order and tangent basis.
  // Remeshing and chart-restricted closest queries use the placed geometry.
  std::optional<Mesh> posed_paint;
  if (transfer_paint) {
    const auto &rest = original_paint->mesh();
    if (mesh.indices != rest.indices || mesh.uv != rest.uv)
      throw std::logic_error("Posed remesh lost its original paint corners");
    posed_paint = mesh;
  }
  // Projection and edge lengths use the full affine world frame. No TRS fit or
  // uniform-scale approximation changes a sheared/reflected source shape.
  const auto world=scene.world_matrix(source.id);
  const bool reversed = world.orientation() == AffineOrientation::Reversing;
  const auto normals=prepared_toon?detail::capture_prepared_retopology_normals(source,world,cancelled):
      detail::RetopoPreparedNormals{};
  auto point=[](AffineVector p){Vec3 out{float(p[0]),float(p[1]),float(p[2])};
    if(!std::isfinite(out.x)||!std::isfinite(out.y)||!std::isfinite(out.z)||
       (p[0]!=0&&out.x==0)||(p[1]!=0&&out.y==0)||(p[2]!=0&&out.z==0))
      throw std::invalid_argument("Remesh world coordinates exceed mesh precision");
    return out;};
  for(auto &p:mesh.positions){stop();p=point(world.point({p.x,p.y,p.z}));}
  for(auto &n:mesh.normals){stop();const auto v=world.normal({n.x,n.y,n.z});
    const auto length=std::hypot(v[0],v[1],v[2]);
    if(!(length>0))throw std::invalid_argument("Remesh source normal is degenerate");
    n={float(v[0]/length),float(v[1]/length),float(v[2]/length)};
  }
  if(reversed)
    for(size_t i=0;i<mesh.indices.size();i+=3){if((i&1023)==0)stop();std::swap(mesh.indices[i+1],mesh.indices[i+2]);
      if(!mesh.uv_seams.empty())std::swap(mesh.uv_seams[i],mesh.uv_seams[i+2]);}
  const auto source_slots=sets?sets->triangle_sets():std::span<const TextureSetId>{};
  options.parameter_uv=authored_uv;
  auto result=[&] {
    if (!polygon_source) return remesh_triangles(mesh,options,source_slots);
    std::vector<uint64_t> identities;
    std::vector<std::array<float,2>> parameter_uv;
    const auto input=remesh_polygon_input(*source.polygon,mesh,limits,identities,authored_uv,parameter_uv);
    auto identified=options;
    identified.vertex_ids=identities;
    identified.parameter_uv=parameter_uv;
    return remesh_triangles(input,identified,source_slots);
  }();
  stop();
  // Keep the source's real placement on the new object. Restore intentionally
  // preserves current placement; a world-baked identity object would restore
  // the original local REST at the wrong location. Geometry is solved in world
  // units, then returned to that exact original local frame without a TRS fit.
  const auto inverse=world.inverse();
  for(auto &p:result.mesh.positions){stop();const auto reference=p;
    p=point(inverse.point({p.x,p.y,p.z}));const auto roundtrip=world.point({p.x,p.y,p.z});
    if(std::hypot(roundtrip[0]-reference.x,roundtrip[1]-reference.y,roundtrip[2]-reference.z)>options.target_length/128.)
      throw std::invalid_argument("Remesh precision is insufficient at this placement; choose a coarser edge length");
  }
  for(auto &n:result.mesh.normals){stop();const auto v=inverse.normal({n.x,n.y,n.z});const auto length=std::hypot(v[0],v[1],v[2]);
    if(!(length>0))throw std::invalid_argument("Remesh result normal is degenerate");n={float(v[0]/length),float(v[1]/length),float(v[2]/length)};
  }
  if(reversed)
    for(size_t i=0;i<result.mesh.indices.size();i+=3){if((i&1023)==0)stop();std::swap(result.mesh.indices[i+1],result.mesh.indices[i+2]);
      if(!result.mesh.uv_seams.empty())std::swap(result.mesh.uv_seams[i],result.mesh.uv_seams[i+2]);}
  const auto target_slots=sets?std::span<const TextureSetId>(result.materials):std::span<const TextureSetId>{};
  const auto polygon=connected_remesh_polygons(result,limits);
  const auto colors = corner_colors ? remesh_polygon_colors(*source.polygon, polygon, result, reversed, limits) : nullptr;
  std::vector<uint32_t> target_charts;
  if(posed_paint){
    const auto &faces = polygon.faces();
    if (3 * faces.size() != result.source_corners.size())
      throw std::logic_error("Remesh atlas lost its source chart correspondence");
    target_charts.reserve(faces.size());
    for (size_t face = 0; face < faces.size(); ++face) {
      stop();
      const auto chart = result.source_charts.at(result.source_corners[3 * face].triangle);
      for (size_t corner = 0; corner < 3; ++corner) {
        const auto original = result.source_corners[3 * face + corner].triangle;
        if (result.source_charts.at(original) != chart)
          throw std::logic_error("A remesh face crosses its source chart");
        if (sets && source_slots[original] != target_slots[face])
          throw std::logic_error("A remesh face crosses its source material boundary");
      }
      target_charts.push_back(chart);
    }
  }
  const auto project=[&](PolygonMesh topology,detail::RetopoTransferBudget &budget){
    auto authority=std::make_shared<PolygonAuthority>();
    authority->topology=std::move(topology);
    authority->colors=colors;
    auto derivative = authority->topology.triangulate(limits);
    PaintSurfaceOptions paint_options;paint_options.cancelled=cancelled;
    auto paint = sets?nullptr:PaintedMesh::from_mesh(std::move(derivative.mesh), resolution, paint_options);
    std::shared_ptr<const SourceMaterialBindings> material_binding;
    detail::RetopoTextureSets projected_sets;
    if(posed_paint){
      const auto &faces=authority->topology.faces();
      if(derivative.triangle_faces.size()!=faces.size())
        throw std::logic_error("Remesh atlas lost its source chart correspondence");
      for(size_t face=0;face<faces.size();++face){
        stop();
        if(derivative.triangle_faces[face]!=faces[face].id)
          throw std::logic_error("Remesh atlas reordered source charts");
      }
      if (paint) budget.reserve(1, detail::TextureSetPaintAccess::working_bytes(*paint, resolution));
      detail::RetopoTransfer transfer(*posed_paint, mesh, world, budget,
          {result.source_charts, target_charts, options.maximum_projection_distance},
          detail::evaluates_geometry(source.deformation.get()));
      if (sets) {
        auto mtoon_uv=remesh_mtoon_uv(*posed_paint,authored_uv,authority->topology,derivative,result,reversed,budget);
        auto geometry=std::make_shared<const Mesh>(std::move(derivative.mesh));
        projected_sets=detail::project_retopology_texture_sets(original_paint,source.material,source.bake_recipe,
            binding,*sets,std::move(geometry),target_slots,budget,
            [&](const TextureSetView &field,const std::shared_ptr<const TextureSetFaceDomain> &domain) {
              return detail::reproject_retopology_field(field,domain,transfer);
            },&derivative,{},std::move(mtoon_uv));
        paint=std::move(projected_sets.primary);
        material_binding=std::move(projected_sets.primary_binding);
      } else if (framed) {
        material_binding=detail::reproject_framed_retopology_paint(source,*paint,transfer,normals);
      } else {
        if (native_toon || mapped_pbr) {
          material_binding = detail::TextureSetPaintAccess::reproject_retopology_roles(
              *original_paint, *paint, source.material, binding, transfer);
        }
        detail::TextureSetPaintAccess::reproject_retopology(*original_paint, *paint, transfer, false, nullptr,
            nullptr, native_toon || mapped_pbr,
            detail::mtoon_bake_backfaces(binding.get(), source.material));
      }
    }
    return std::tuple{std::move(authority),std::move(paint),std::move(material_binding),std::move(projected_sets)};
  };
  detail::RetopoTransferBudget budget(cancelled);
  auto [authority,paint,material_binding,projected_sets]=[&]{
    try{
      return project(prepare_unpainted_polygon_atlas(polygon,atlas_resolution,cancelled,
          polygon_source||!authored_uv.empty()?std::span<const uint32_t>(target_charts):std::span<const uint32_t>{}),budget);
    }catch(const detail::RetopoToonBackFrameError &){
      if((!native_toon&&!sets)||result.mesh.uv.empty())throw;
      // Retain the projected source axes when a relaxed chart cannot represent
      // both MToon sides with one intrinsic normal map.
      std::map<TextureSetId,const MToonMaterial *> toon_coordinates;
      const auto collect=[&](TextureSetId slot,const Material &current,const SourceMaterialBindings *material){
        if(detail::mtoon_bake_backfaces(material,current)&&material->material.parameters.normal_enabled&&
            material->roles[size_t(MToonSlot::Normal)].image)
          toon_coordinates.emplace(slot,&material->material);
      };
      collect(0,source.material,binding.get());
      if(sets)for(const auto &slot:sets->additional())collect(slot.id,slot.material,slot.material_bindings.get());
      if(toon_coordinates.empty())throw;
      std::vector<std::array<float,2>> coordinates;
      coordinates.reserve(result.mesh.indices.size());
      for(size_t face=0;face<result.materials.size();++face){
        if((face&1023)==0)stop();
        const auto found=toon_coordinates.find(result.materials[face]);
        for(size_t k=0;k<3;++k){
          auto uv=result.mesh.uv.at(result.mesh.indices[face*3+k]);
          if(found!=toon_coordinates.end())uv=detail::mtoon_uv_validated(*found->second,MToonSlot::Normal,uv,0,1);
          coordinates.push_back(uv);
        }
      }
      detail::RetopoTransferBudget retry(cancelled,budget.remaining_work());
      return project(pack_projected_polygon_atlas(polygon,coordinates,target_charts,atlas_resolution,cancelled),retry);
    }
  }();
  authority->origin=capture_polygon_origin(scene,source.id);
  // Construct every heavy value before mutating even a detached caller. Keep
  // the original source and its complete pose/paint/material/placement intact.
  auto prepared=scene.snapshot();
  const auto id=prepared.add(text::utf8_prefix(source.name,235)+" remesh",Volume{},source.transform);
  auto &target=prepared.object(id);target.material=source.material;
  target.group=source.group;target.affine_edit=source.affine_edit;
  target.painted=std::move(paint);target.mesh_active=true;target.polygon=std::move(authority);
  target.material_bindings=std::move(material_binding);
  if (transfer_toon || sets || native_paint || mapped_pbr) target.bake_recipe=source.bake_recipe;
  target.texture_sets=std::move(projected_sets.membership);
  if (projected_sets.primary_emission) target.material.emissive=*projected_sets.primary_emission;
  prepared.object(source.id).visible=false;prepared.validate();stop();scene=std::move(prepared);
  return id;
}
} // namespace dome
