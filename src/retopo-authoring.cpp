// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/retopo-authoring.hpp"
#include "dome/affine.hpp"
#include "dome/bake-recipe.hpp"
#include "dome/color-preparation.hpp"
#include "dome/normal-preparation.hpp"
#include "dome/polygon-scene.hpp"
#include "dome/source-placement.hpp"
#include "dome/tangents.hpp"
#include "affine-surface.hpp"
#include "affine-query-metric.hpp"
#include "normal-bake-encoding.hpp"
#include "normal-bake-frames.hpp"
#include "normal-frame-runtime.hpp"
#include "baked-normal-field.hpp"
#include "canonical-normal-uv.hpp"
#include "deformation-active.hpp"
#include "native-paint-sampling.hpp"
#include "paint-normal-access.hpp"
#include "polygon-paint.hpp"
#include "remesh-surface.hpp"
#include "retopo-transfer.hpp"
#include "retopo-framed-paint.hpp"
#include "retopo-surface.hpp"
#include "skin-affine.hpp"
#include "source-bake-normal.hpp"
#include "source-paint-pairing.hpp"
#include "source-skin-link.hpp"
#include "source-skin-world.hpp"
#include "text-utf8.hpp"
#include "texture-set-paint-access.hpp"
#include "texture-set-surface.hpp"
#include "uv-canonical-transport.hpp"
#include "vrm1-constraint-preview.hpp"
#include <algorithm>
#include <bit>
#include <limits>
#include <map>
#include <type_traits>
namespace dome {
static_assert(std::is_nothrow_move_assignable_v<RetopoView>);
bool detail::mtoon_bake_backfaces(const SourceMaterialBindings *binding,const Material &material){
  if(!binding||!binding->has_mtoon||binding->material.version()!=MToonVersion::V1)return false;
  const auto &parameters=binding->material.parameters;
  const bool double_sided=material.double_sided!=binding->native_reference.double_sided
      ?material.double_sided:parameters.cull!=MToonCull::Back;
  return double_sided||(parameters.outline!=MToonOutline::None&&parameters.outline_width>0&&
                        parameters.outline_cull!=MToonCull::Back);
}
namespace {
using detail::mtoon_bake_backfaces;
ob::Vec3 obv(Vec3 p) { return {p.x, p.y, p.z}; }
Vec3 vec(ob::Vec3 p) { return {p.x, p.y, p.z}; }
void stop(const std::function<bool()> &cancelled) {
  if (cancelled && cancelled()) throw std::runtime_error("Retopology cancelled");
}
TopologyID selected_edge(const RetopoMesh &mesh, std::span<const TopologyID> selected,
                         const std::function<bool()> &cancelled, bool required = true, bool *incident = nullptr) {
  if (selected.size() != 2) { if (!required) return 0; throw std::runtime_error("Select two boundary-edge endpoints before extruding"); }
  TopologyID edge = 0;
  for (const auto &[id, e] : mesh.edges()) {
    stop(cancelled);
    if ((e.a == selected[0] && e.b == selected[1]) || (e.b == selected[0] && e.a == selected[1])) edge = id;
  }
  if (!edge) { if (!required) return 0; throw std::runtime_error("Connect the selected endpoints before extruding"); }
  unsigned uses = 0;
  for (const auto &[id, f] : mesh.faces()) {
    (void)id; stop(cancelled);
    for (size_t i = 0; i < f.vertices.size(); ++i) {
      auto a = f.vertices[i], b = f.vertices[(i + 1) % f.vertices.size()];
      uses += (a == selected[0] && b == selected[1]) || (b == selected[0] && a == selected[1]);
    }
  }
  if (uses > 1) { if (!required) return 0; throw std::runtime_error("Choose a wire or boundary edge"); }
  if (incident) *incident = uses != 0;
  return edge;
}
Vec3 face_normal(const RetopoMesh &mesh, const RetopoFace &face) {
  Vec3 normal{};
  for (size_t i = 0; i < face.vertices.size(); ++i)
    normal += cross(mesh.vertices().at(face.vertices[i]).position,
                    mesh.vertices().at(face.vertices[(i + 1) % face.vertices.size()]).position);
  return normal;
}

bool same_position(Vec3 a, Vec3 b) {
  return a.x == b.x && a.y == b.y && a.z == b.z;
}

AffineVector coordinates(Vec3 value) { return {value.x, value.y, value.z}; }

Vec3 normal_direction(const AffineTransform &frame, Vec3 normal) {
  const auto value = frame.normal(coordinates(normal));
  const double magnitude = std::hypot(value[0], value[1], value[2]);
  if (!(magnitude > 0) || !std::isfinite(magnitude))
    throw std::invalid_argument("Retopology correspondence has an invalid normal");
  return {float(value[0] / magnitude), float(value[1] / magnitude), float(value[2] / magnitude)};
}
}

struct detail::RetopoTransfer::RemeshProjection {
  const Mesh &posed;
  RemeshPaintCharts charts;
  RemeshSurface surface;
  std::vector<retopo_surface::ChartPoint> points;
  std::vector<detail::RemeshProjection> hits;
};

detail::RetopoTransfer::~RetopoTransfer() = default;

const Mesh &detail::RetopoTransfer::source_geometry() const {
  if (remesh_) return remesh_->posed;
  return ordered_uv_ ? *ordered_uv_ : old_surface_->mesh();
}

detail::RetopoTransfer::RetopoTransfer(const Mesh &previous_mesh,
    const AffineTransform &previous, const AffineTransform &replacement,
    RetopoTransferBudget &budget, std::span<const RetopoCorrespondence> retained, bool first_patch,
    const DeformationState *source_pose, std::span<const Vec3> posed_positions)
    : budget_(budget), retained_(retained), first_patch_(first_patch), posed_source_(evaluates_geometry(source_pose)),
      placement_change_(replacement.inverse() * previous) {
  // Subtract a common translation before narrowing the query point. Meshes
  // far from the world origin still use the authored affine metric.
  auto old = previous.matrix();
  auto next = replacement.matrix();
  for (size_t axis = 12; axis < 15; ++axis) {
    next[axis] -= old[axis];
    old[axis] = 0;
  }
  previous_metric_ = AffineTransform(old);
  replacement_metric_ = AffineTransform(next);
  const size_t faces = previous_mesh.indices.size() / 3;
  reserve(previous_mesh.positions.size(), 2 * sizeof(Vec3) + sizeof(std::array<float, 2>) + 1);
  // The detached BVH owns triangle order, bounds and nodes as well as the mesh.
  reserve(faces, 224);
  work(previous_mesh.positions.size() + previous_mesh.indices.size());
  std::optional<Mesh> posed;
  if (posed_source_) {
    // The evaluator can hold its working mesh and a new skin or morph result
    // at once. The BVH's copy is already included in the source budget above.
    reserve(previous_mesh.positions.size(), 2 * (2 * sizeof(Vec3) + sizeof(std::array<float, 2>)));
    reserve(previous_mesh.indices.size(), 2 * sizeof(uint32_t));
    reserve(previous_mesh.uv_pins.size() + previous_mesh.uv_seams.size(), 2);
    work(source_pose->resource_entries() * 128);
    stop(cancelled());
    posed = source_pose->preview(previous_mesh);
    stop(cancelled());
    if (posed->indices != previous_mesh.indices || posed->uv != previous_mesh.uv)
      throw std::invalid_argument("The posed retopology source lost its original material corners");
  }
  if (!posed_positions.empty()) {
    if (!posed || posed_positions.size() != previous_mesh.positions.size())
      throw std::invalid_argument("The evaluated retopology source lost its original vertex correspondence");
    std::ranges::copy(posed_positions, posed->positions.begin());
  }
  const auto &geometry = posed ? *posed : previous_mesh;
  old_surface_ = std::make_unique<SurfaceQuery>(geometry, cancelled());
  world_normals_.reserve(faces);
  for (size_t corner = 0; corner < geometry.indices.size(); corner += 3) {
    if ((corner & 1023) == 0) stop(cancelled());
    const auto a = geometry.positions[geometry.indices[corner]];
    const auto b = geometry.positions[geometry.indices[corner + 1]];
    const auto c = geometry.positions[geometry.indices[corner + 2]];
    const auto normal = cross(b - a, c - a);
    world_normals_.push_back(length(normal) > 0 ? normal_direction(previous_metric_, normal) : Vec3{});
  }
}

detail::RetopoTransfer::RetopoTransfer(const Mesh &mesh,const AffineTransform &placement,
    RetopoTransferBudget &budget,bool preserve_normal_basis,bool uniform_uv_charts)
    : budget_(budget),first_patch_(false),posed_source_(false),ordered_uv_(&mesh),
      preserve_normal_basis_(preserve_normal_basis),uniform_uv_charts_(uniform_uv_charts) {
  auto metric=placement.matrix();
  std::fill_n(metric.begin()+12,3,0.);
  previous_metric_=replacement_metric_=AffineTransform(metric);
}

detail::RetopoTransfer::RetopoTransfer(const Mesh &posed, const Mesh &world,
    const AffineTransform &placement, RetopoTransferBudget &budget,
    const RemeshPaintCharts &charts, bool posed_source)
    : budget_(budget), first_patch_(true), posed_source_(posed_source),
      previous_metric_(placement), replacement_metric_(placement) {
  const size_t faces = world.indices.size() / 3;
  if (!faces || charts.source.size() != faces || charts.target.empty() ||
      world.indices.size() != posed.indices.size() ||
      !std::isfinite(charts.maximum_distance) || charts.maximum_distance <= 0)
    throw std::invalid_argument("Invalid remesh paint correspondence");
  reserve(world.positions.size(), 2 * sizeof(Vec3) + sizeof(std::array<float, 2>) + 1);
  reserve(faces, 224);
  work(world.positions.size() + world.indices.size());
  old_surface_ = std::make_unique<SurfaceQuery>(world, cancelled());
  world_normals_.reserve(faces);
  for (size_t face = 0; face < faces; ++face) {
    if ((face & 255) == 0) stop(cancelled());
    const auto a = world.positions[world.indices[3 * face]];
    const auto b = world.positions[world.indices[3 * face + 1]];
    const auto c = world.positions[world.indices[3 * face + 2]];
    world_normals_.push_back(normalized(cross(b - a, c - a)));
  }
  remesh_.reset(new RemeshProjection{posed, charts,
      RemeshSurface(*old_surface_, charts.source, world_normals_), {}, {}});
}

bool detail::native_paired_bake_uv(const SculptObject &source) noexcept {
  const auto &paint=source.painted;
  const auto &binding=source.material_bindings;
  return paint&&binding&&binding->has_mtoon&&!binding->normal_frames&&!binding->normal_preparation&&
      !binding->color_preparation&&!source.appearance&&!source.texture_sets&&!source.polygon&&
      !paint->paint_sampling_domain()&&!paint->source_sampling_prepared()&&
      paint->surface_diagnostics().policy==PaintUvPolicy::Strict&&paint->baked()&&
      paint->baked()->normal_interpretation==BakedNormalInterpretation::CanonicalMikk&&
      !paint->baked()->maps.mtoon_normal.rgba.empty();
}

detail::RetopoTextureField detail::reparameterize_paired_bake(const SculptObject &source,
    const Mesh &target,std::span<const uint32_t> source_vertices,const AffineTransform &placement,
    const std::function<bool()> &cancelled) {
  if(!native_paired_bake_uv(source))
    throw std::invalid_argument("Paired Bake UV transfer needs a standalone native atlas");
  const auto &old=*source.painted;
  const auto &binding=source.material_bindings;
  RetopoTransferBudget budget(cancelled);
  const bool deformable=source.deformation&&(source.deformation->skin||source.deformation->morphs);
  if(deformable){
    const auto &maps=old.source_maps();
    const auto &toon=binding->material;
    constexpr auto normal=size_t(MToonSlot::Normal);
    const auto &mapping=toon.textures[toon.version()==MToonVersion::V0?size_t(MToonSlot::Base):normal];
    if((maps&&maps->normal.image&&(maps->normal.texcoord!=0||
         maps->normal.uv_transform!=std::array<float,6>{1,0,0,1,0,0}))||
       (binding->roles[normal].image&&((mapping.transform_texcoord>=0?mapping.transform_texcoord:int(mapping.texcoord))!=0||
         mapping.offset!=std::array<float,2>{}||mapping.scale!=std::array<float,2>{1,1}||mapping.rotation!=0)))
      throw std::invalid_argument("Deformable paired Bake needs aligned intrinsic normal UV0 before UV transfer");
    if(!preserves_canonical_uv_derivatives(old.mesh(),target,source_vertices,budget.remaining_bytes(),cancelled))
      throw std::invalid_argument("This UV edit changes the paired Bake tangent basis during deformation. Translate the chart without rotating or scaling it.");
  }
  budget.reserve(1,TextureSetPaintAccess::working_bytes(old,old.resolution()));
  PaintSurfaceOptions options;
  options.cancelled=cancelled;
  options.max_raster_samples=options.max_candidate_checks=budget.remaining_work();
  auto paint=PaintedMesh::from_mesh(target,old.resolution(),options);
  const auto &stats=paint->surface_diagnostics();
  budget.work(stats.raster_samples+stats.candidate_checks);
  RetopoTransfer transfer(old.mesh(),placement,budget,deformable);
  auto material=TextureSetPaintAccess::reproject_retopology_roles(old,*paint,source.material,binding,transfer);
  TextureSetPaintAccess::reproject_retopology(old,*paint,transfer,false,nullptr,nullptr,true,
      mtoon_bake_backfaces(binding.get(),source.material));
  return {std::move(paint),std::move(material),{}};
}

detail::RetopoTextureField detail::reproject_retopology_field(const TextureSetView &field,
    const std::shared_ptr<const TextureSetFaceDomain> &domain,RetopoTransfer &projection) {
  const auto &source = *field.painted;
  const auto &binding = field.material_bindings;
  const bool mapped_pbr = !field.material.toon && !binding && native_texture_set_pbr_maps(source);
  if (field.appearance || (field.source && !projection.first_patch()) ||
      (!field.source && binding && !native_texture_set_mtoon(&source,nullptr,binding.get())))
    throw std::invalid_argument("Retopology needs the original texture set's retained material adapter");
  TextureSetLimits limits;
  limits.cancelled = projection.cancelled();
  limits.maximum_work = projection.remaining_work();
  const auto size = source.resolution();
  projection.reserve(1, TextureSetPaintAccess::initial_raster_bytes(size));
  auto output = TextureSetPaintAccess::empty(domain, size, limits);
  const auto &raster = output->surface_diagnostics();
  projection.work(20 * size_t(size) * size + raster.raster_samples + raster.candidate_checks);
  if (field.source) {
    TextureSetPaintAccess::reproject_retopology(source, *output, projection, false, &field);
    return {std::move(output),{},binding->physical_emission};
  }
  TextureSetPaintAccess::reproject_retopology(source,*output,projection,false,nullptr,nullptr,bool(binding)||mapped_pbr,
      mtoon_bake_backfaces(binding.get(),field.material));
  const bool retained_toon=binding&&!domain->topology()->mtoon_uv().empty();
  auto material=retained_toon?binding:nullptr;
  if((binding&&!retained_toon)||mapped_pbr||(retained_toon&&source.source_maps())){
    const auto typed=retained_toon?nullptr:binding;
    auto projected=TextureSetPaintAccess::reproject_retopology_roles(source,*output,field.material,typed,projection);
    if(!retained_toon)material=std::move(projected);
  }
  return {std::move(output),std::move(material),{}};
}

bool detail::retopology_mapped_pbr(const PaintedMesh &paint,const std::shared_ptr<const SourceMaterialBindings> &material) {
  if (!paint.source_maps() || paint.source_sampling_prepared() || paint.paint_sampling_domain() ||
      paint.color_projection() || paint.normal_projection()) return false;
  return !material || (!material->has_mtoon && !material->normal_frames && !material->normal_preparation &&
      !material->color_preparation && !material->uv_origin && !material->canonical_attributes &&
      !material->canonical_uv && !material->native_paint_sampling && !material->native_paint_frames &&
      !material->canonical_paint_sampling && !material->polygon_surface_transfer &&
      !material->sampling_reparameterized && !material->key_derivation);
}

bool detail::prepared_retopology_mtoon(const SculptObject &source) noexcept {
  return source.mesh_active&&source.painted&&source.material_bindings&&source.material_bindings->has_mtoon&&
      source.painted->normal_projection()&&source.material_bindings->normal_preparation;
}

detail::RetopoPreparedNormals detail::capture_prepared_retopology_normals(const SculptObject &source,
    const AffineTransform &world,const std::function<bool()> &cancelled) {
  const auto &paint=*source.painted;
  RetopoPreparedNormals result;
  auto intrinsic=source;
  if(paint.baked()){
    intrinsic.painted=paint.snapshot();
    intrinsic.painted->clear_bake();
  }
  // The preparation replay has its own scratch limit. Finish that replay
  // before allocating the destination atlas or GPU transfer batches.
  const AffineInteractionFrame placement(world);
  SourceBakeNormalOptions capture;
  capture.cancelled=cancelled;
  capture.placement=&placement;
  result.intrinsic=source_bake_normals(intrinsic,{},capture);
  if(!result.intrinsic.bake_normal_images())
    throw std::invalid_argument("Material transfer lost its prepared MToon normal maps and frames");
  if(paint.baked()&&(paint.baked()->normal_authority||paint.baked()->maps.mtoon_back_normal)){
    result.active_bake=source_bake_normals(source,{},capture);
    if(!result.active_bake.bake_normal_images())
      throw std::invalid_argument("Material transfer lost its active retained normal maps");
  }
  return result;
}

std::shared_ptr<const SourceMaterialBindings> detail::reproject_framed_retopology_paint(
    const SculptObject &source,PaintedMesh &replacement,RetopoTransfer &projection,const RetopoPreparedNormals &normals) {
  const auto &paint=*source.painted;
  const auto &binding=source.material_bindings;
  const auto *prepared=normals.intrinsic?&normals.intrinsic:nullptr;
  const auto *resolved=normals.active_bake?&normals.active_bake:nullptr;
  if(prepared)projection.reserve(paint.mesh().indices.size(),(resolved?4:2)*sizeof(NormalBakeVertex));
  std::shared_ptr<const SourceMaterialBindings> material;
  if(binding->has_mtoon)
    material=TextureSetPaintAccess::reproject_retopology_roles(paint,replacement,source.material,
        binding,projection,&source,nullptr,prepared);
  TextureSetPaintAccess::reproject_retopology(paint,replacement,projection,false,nullptr,&source,
      binding->has_mtoon,mtoon_bake_backfaces(binding.get(),source.material),prepared,resolved);
  return material;
}

void detail::RetopoTransferBudget::work(size_t amount) {
  if (amount > work_left_) throw std::length_error("Retopology transfer exceeds the surface work budget");
  work_left_ -= amount;
}

void detail::RetopoTransferBudget::reserve(size_t count, size_t stride) {
  if (count > bytes_left_ / stride) throw std::length_error("Retopology transfer exceeds working storage");
  bytes_left_ -= count * stride;
}

void detail::RetopoTransfer::reserve_query_staging(const TextureSetFaceDomain *domain) {
  if (remesh_) {
    if (remesh_->points.capacity()) return;
    constexpr auto capacity = retopo_surface::transfer_capacity;
    reserve(capacity, sizeof(retopo_surface::ChartPoint) + sizeof(detail::RemeshProjection));
    reserve(retopo_surface::chart_batch_capacity, sizeof(retopo_surface::ChartHit));
    remesh_->points.reserve(capacity);
    remesh_->hits.reserve(capacity);
    return;
  }
  if(!queries_.capacity()){
    const auto capacity=retopo_surface::transfer_capacity;
    reserve(capacity,sizeof(RetopoMatchPoint)+sizeof(retopo_surface::TransferPoint)+sizeof(retopo_surface::TransferHit));
    queries_.reserve(capacity);
  }
  if(domain&&!membership_reserved_){
    reserve(world_normals_.size(),sizeof(uint8_t));
    membership_reserved_=true;
  }
}

void detail::RetopoTransfer::submit(std::span<RetopoMatch> hits,const TextureSetFaceDomain *domain){
  if(queries_.empty())return;
  if(!projection_)projection_=std::make_unique<RetopoSurface>(*old_surface_);
  const auto members=domain?std::optional(domain->triangles()):std::nullopt;
  work(projection_->match(queries_,hits,previous_metric_,world_normals_,members,
                          uint32_t(remaining_work()),cancelled()));
}
void detail::RetopoTransfer::match(std::span<const RetopoMatchPoint> points,std::span<RetopoMatch> hits){
  if (remesh_) throw std::logic_error("Remesh paint projection needs a target face chart");
  if(points.size()!=hits.size()||points.size()>retopo_surface::transfer_capacity)
    throw std::logic_error("Invalid Retopology transfer batch");
  work(points.size());
  queries_.clear();
  if(!points.empty())reserve_query_staging();
  for(const auto &point:points)
    queries_.push_back({skin_affine_point(replacement_metric_,point.position),
                        normal_direction(replacement_metric_,point.normal),false});
  submit(hits,nullptr);
}

void detail::RetopoTransfer::visit_source_bounds(const std::array<double,3> &low,
    const std::array<double,3> &high, const std::function<void(uint32_t)> &visit) {
  if (!old_surface_) throw std::logic_error("Retopology source bounds need an ordinary source surface");
  if (!projection_) projection_ = std::make_unique<RetopoSurface>(*old_surface_);
  work(projection_->visit_bounds(low,high,visit,remaining_work(),cancelled()));
}

bool detail::RetopoTransfer::has_retained(uint32_t face) const noexcept {
  return face < retained_.size() && retained_[face].witnessed && retained_[face].triangle < world_normals_.size();
}

detail::RetopoMatch detail::RetopoTransfer::match_retained(Vec3 normal,
    uint32_t face, std::array<float,3> weights, const TextureSetFaceDomain *source_domain) {
  work();
  if (!has_retained(face)) return {};
  const auto &reference = retained_[face];
  if ((source_domain && !source_domain->contains(reference.triangle)) ||
      dot(world_normals_[reference.triangle],normal_direction(replacement_metric_,normal)) <= 0)
    return {};
  auto hit = RetopoMatch{.triangle=reference.triangle};
  for (size_t i=0;i<3;++i) for (size_t k=0;k<3;++k)
    hit.barycentric[k] += std::max(0.f,weights[i])*reference.corners[i][k];
  const auto total = hit.barycentric[0]+hit.barycentric[1]+hit.barycentric[2];
  if (!(total>0)) return {};
  for(auto &weight:hit.barycentric)weight/=total;
  return hit;
}

void detail::RetopoTransfer::match_patch(std::span<const RetopoPatchPoint> points,std::span<RetopoMatch> hits,
    const TextureSetFaceDomain *domain) {
  if(points.size()!=hits.size()||points.size()>retopo_surface::transfer_capacity)
    throw std::logic_error("Invalid Retopology patch batch");
  work(points.size());
  if (remesh_) {
    reserve_query_staging(domain);
    auto &state = *remesh_;
    state.points.clear();
    for (const auto &point : points) {
      if (point.face >= state.charts.target.size())
        throw std::logic_error("Remesh paint texel lost its target chart");
      state.points.push_back({skin_affine_point(replacement_metric_, point.position),
          normal_direction(replacement_metric_, point.normal), state.charts.target[point.face], true});
    }
    state.hits.resize(points.size());
    const auto allowance = std::max<size_t>(1, std::min(state.charts.source.size(), remaining_work()));
    state.surface.project(state.points, state.hits, uint32_t(allowance), cancelled());
    const bool reverse = previous_metric_.orientation() == AffineOrientation::Reversing;
    for (size_t i = 0; i < hits.size(); ++i) {
      const auto &hit = state.hits[i];
      work(hit.visits);
      if (!hit.hit || hit.hit->distance > state.charts.maximum_distance)
        throw std::invalid_argument("A remesh paint texel has no matching source in its chart");
      if (domain && !domain->contains(hit.hit->triangle))
        throw std::invalid_argument("A remesh paint texel crossed its source material boundary");
      auto bary = hit.hit->barycentric;
      if (reverse) std::swap(bary[1], bary[2]);
      hits[i] = {hit.hit->triangle, bary};
    }
    return;
  }
  queries_.clear();
  if(!points.empty())reserve_query_staging(domain);
  for(const auto &point:points){
    // On the first patch, an interior texel must agree with the material
    // picked at the centre. Looking only in that slot hides crossed seams.
    const bool restricted=domain&&!(first_patch_&&std::ranges::min(point.barycentric)>1e-6f);
    queries_.push_back({skin_affine_point(replacement_metric_,point.position),
                        normal_direction(replacement_metric_,point.normal),restricted});
  }
  submit(hits,domain);
  for(size_t i=0;i<hits.size();++i){
    if(domain&&!queries_[i].restrict_material){
      if(!hits[i])throw std::invalid_argument("A patch face is outside the source material surface");
      if(!domain->contains(hits[i].triangle))
        throw std::invalid_argument("Split the patch along its source material boundary before Apply");
    }
    if(hits[i])continue;
    if(first_patch_&&!domain)
      throw std::invalid_argument("A retopology texel has no matching source surface within the projection range");
    const auto &point=points[i];
    hits[i]=match_retained(point.normal,point.face,point.barycentric,domain);
  }
}
RetopoWorkspace::RetopoWorkspace(const Scene &scene, const std::function<bool()> &cancelled) {
  const auto &active = scene.active();
  if (!active.visible || active.locked) throw std::logic_error("Show and unlock the object before retopology");
  source_object_ = active.retopology ? active.retopology->source : active.id;
  auto source_it = std::find_if(scene.objects().begin(), scene.objects().end(),
                                [&](const auto &object) { return object.id == source_object_; });
  if (source_it == scene.objects().end())
    throw std::logic_error("Retopology reference deleted or unavailable; restore or choose a source");
  const auto evaluated = detail::vrm1_constraint_preview(scene, cancelled, std::span(&source_object_, 1));
  const auto &geometry = evaluated ? *evaluated : scene;
  const auto &source = geometry.object(source_object_);
  const bool affine = scene.has_affine_placement(active.id) ||
                      geometry.has_affine_placement(source.id);
  // An affine workspace uses actual world metres, so its existing similarity
  // view can remain identity. No approximate TRS factorization is permitted.
  view_.transform = affine ? CanvasTransform{} : scene.world_transform(active.id);
  auto mesh = source.mesh_active ? detail::native_paint_pose(source,cancelled)
                                : surface_mesh(*source.volume, cancelled);
  if (mesh.indices.empty()) throw std::runtime_error("The retopology source has no surface");
  // Both projection and editable points use the active object's local space,
  // including differently grouped/transformed or currently posed sources.
  if (affine) {
    const auto matrix = geometry.world_matrix(source.id);
    auto positioned = source.deformation != source_it->deformation
        ? detail::source_skin_world_positions(geometry, source, AffineTransform{}, cancelled) : std::nullopt;
    if (positioned) mesh.positions = std::move(*positioned);
    else {
      for (auto &p : mesh.positions) {
        stop(cancelled);
        p = detail::affine_position(matrix.point({p.x, p.y, p.z}));
      }
    }
    for (auto &n : mesh.normals) {
      stop(cancelled);
      const auto q = matrix.normal({n.x, n.y, n.z});
      const double magnitude = std::hypot(q[0], q[1], q[2]);
      if (!std::isfinite(magnitude) || magnitude == 0)
        throw std::invalid_argument("Affine retopology source has an invalid world normal");
      n = {float(q[0] / magnitude), float(q[1] / magnitude), float(q[2] / magnitude)};
    }
    if (matrix.orientation() == AffineOrientation::Reversing)
      for (size_t i = 0; i < mesh.indices.size(); i += 3) {
        stop(cancelled);
        std::swap(mesh.indices[i + 1], mesh.indices[i + 2]);
        if (!mesh.uv_seams.empty()) std::swap(mesh.uv_seams[i], mesh.uv_seams[i + 2]);
      }
  } else {
    const auto relative = ob::compose(ob::inverse(view_.transform), geometry.world_transform(source.id));
    for (auto &p : mesh.positions) p = vec(ob::transform(relative, obv(p)));
    for (auto &n : mesh.normals) n = vec(ob::rotate(relative.orientation, obv(n)));
  }
  view_.source = std::make_shared<const SurfaceQuery>(mesh, cancelled);
  projection_ = std::make_shared<detail::RetopoSurface>(*view_.source);
  if (active.retopology) {
    auto topology = active.retopology->topology;
    if (affine) topology.transform(scene.world_matrix(active.id), cancelled);
    view_.topology = std::make_shared<const RetopoMesh>(std::move(topology));
  } else view_.topology = std::make_shared<const RetopoMesh>();
  view_.topology->validate(cancelled);
  original_ = view_.topology;
}
TopologyHistory RetopoWorkspace::history() const {
  TopologyHistory history;
  history.current = undo_.size();
  history.states.reserve(undo_.size() + redo_.size() + 1);
  for (const auto &state : undo_) history.states.push_back(state.history_label);
  history.states.push_back(view_.history_label);
  for (auto i = redo_.rbegin(); i != redo_.rend(); ++i) history.states.push_back(i->history_label);
  return history;
}

void RetopoWorkspace::remember(RetopoView before) {
  undo_.push_back(std::move(before));
  size_t entries = 0;
  auto retained = undo_.end();
  while (retained != undo_.begin()) {
    auto previous = std::prev(retained);
    const auto &t = *previous->topology;
    auto size = t.vertices().size() + t.edges().size() + t.faces().size();
    if (entries + size > 1'000'000 || size_t(undo_.end() - previous) > 128) break;
    entries += size; retained = previous;
  }
  undo_.erase(undo_.begin(), retained);
  redo_.clear();
}
void RetopoWorkspace::finish_gesture(bool cancel) {
  if (!gesture_) return;
  if (cancel) view_ = std::move(*gesture_);
  else if (gesture_->topology != view_.topology) {
    remember(*gesture_);
    view_.history_label = gesture_->extruding ? "Extrude edge" : gesture_->moving ? "Move points" : "Place point";
  }
  gesture_.reset(); moving_vertex_ = 0; sampled_ = false;
}
void RetopoWorkspace::edit(RetopoAction action, Vec3 point, float snap_mm,
                            const std::function<bool()> &cancelled) {
  stop(cancelled);
  if (!std::isfinite(snap_mm) || snap_mm < 1 || snap_mm > 200)
    throw std::invalid_argument("Retopology projection distance must be 1 to 200 mm");
  view_.snap_mm = snap_mm;
  if (action == RetopoAction::BeginGesture) {
    finish_gesture(false); gesture_ = view_; sampled_ = false;
  } else if (action == RetopoAction::EndGesture || action == RetopoAction::CancelGesture) {
    finish_gesture(action == RetopoAction::CancelGesture);
  } else if (action == RetopoAction::Undo || action == RetopoAction::Redo) {
    if (gesture_) finish_gesture(true);
    else {
      auto &from = action == RetopoAction::Undo ? undo_ : redo_;
      auto &to = action == RetopoAction::Undo ? redo_ : undo_;
      if (!from.empty()) { auto next = from.back(); to.push_back(view_); view_ = std::move(next); from.pop_back(); }
    }
  } else if (action == RetopoAction::Mode || action == RetopoAction::PlaceMode || action == RetopoAction::MoveMode || action == RetopoAction::ExtrudeMode) {
    bool moving = action == RetopoAction::MoveMode, extruding = action == RetopoAction::ExtrudeMode;
    if (action == RetopoAction::Mode) {
      moving = !view_.moving && !view_.extruding;
      extruding = view_.moving && selected_edge(*view_.topology, view_.selected, cancelled, false) != 0;
    }
    if (extruding) selected_edge(*view_.topology, view_.selected, cancelled);
    if (moving == view_.moving && extruding == view_.extruding && !gesture_) return;
    finish_gesture(false); view_.moving = moving; view_.extruding = extruding;
  } else if (action == RetopoAction::Clear) {
    finish_gesture(false); view_.selected.clear(); view_.extruding = false;
  } else {
    auto before = view_;
    if (action != RetopoAction::Sample) finish_gesture(false);
    const bool extrusion_sample = action == RetopoAction::Sample && view_.extruding;
    RetopoMesh draft = *(extrusion_sample && gesture_ ? gesture_->topology : view_.topology);
    auto selected = extrusion_sample && gesture_ ? gesture_->selected : view_.selected;
    float maximum = snap_mm * .001f / view_.transform.scale;
    auto projected_position = [&](const SurfaceHit &hit) {
      if (hit.distance > maximum) throw std::runtime_error("Point is outside the source projection distance");
      return hit.position;
    };
    auto project = [&](Vec3 p) {
      return projected_position(projection_->closest(p,cancelled));
    };
    auto outward = [&](const RetopoMesh &mesh, TopologyID face) {
      const auto &f = mesh.faces().at(face); Vec3 center{};
      for (auto id : f.vertices) center += mesh.vertices().at(id).position;
      auto hit = projection_->closest(center / float(f.vertices.size()),cancelled);
      return hit.distance <= maximum && dot(face_normal(mesh, f), hit.normal) > 0;
    };
    if (action == RetopoAction::Sample) {
      if (!gesture_) throw std::logic_error("Begin a retopology gesture first");
      if (sampled_ && !view_.moving && !view_.extruding) return;
      if (!finite(point)) throw std::invalid_argument("Invalid retopology point");
      if (view_.extruding) {
        const auto touched = point;
        point = project(point);
        bool incident = false;
        auto edge_id = selected_edge(draft, selected, cancelled, true, &incident);
        auto e = draft.edges().at(edge_id);
        auto a = draft.vertices().at(e.a).position, b = draft.vertices().at(e.b).position;
        if (!sampled_) {
          auto ab = b - a; const float square = dot(ab, ab);
          if (!(square > 0)) throw std::runtime_error("Choose a nonzero boundary edge");
          auto edge_distance = [&](Vec3 p) {
            return length(p - a - ab * std::clamp(dot(p - a, ab) / square, 0.f, 1.f));
          };
          if (std::min(edge_distance(touched),edge_distance(point)) >
              std::min(.01f, snap_mm * .00025f) / view_.transform.scale)
            throw std::runtime_error("Touch the selected edge before dragging an extrusion");
        } else {
          const auto offset = point - extrude_anchor_;
          if (dot(offset, offset) > 0) {
            const std::array points{a+offset,b+offset};
            std::array<SurfaceHit,2> hits;
            projection_->closest(points,hits,cancelled);
            auto result = draft.extrude_edge(edge_id,
                {projected_position(hits[0]),projected_position(hits[1])},cancelled);
            bool valid = outward(draft, result.face);
            if (!incident && !valid) {
              // A wire has no adjacent face to fix its winding. Orient the
              // candidate to the reference without changing existing IDs.
              auto face = draft.faces().at(result.face);
              std::reverse(face.vertices.begin(), face.vertices.end());
              draft.remove_face(result.face);
              result.face = draft.add_face(face.vertices, face.material);
              valid = outward(draft, result.face);
            }
            if (!valid) throw std::runtime_error("Extruded face is outside the source bound or faces inward");
            selected.assign(result.outer.begin(), result.outer.end());
          }
        }
      } else if (!sampled_) {
        auto touched_vertex = [&](Vec3 p) {
          TopologyID nearest = 0;
          float distance = std::min(.01f, snap_mm * .00025f) / view_.transform.scale;
          for (const auto &[id, v] : draft.vertices()) {
            stop(cancelled);
            const auto d = length(v.position - p);
            if (d <= distance) { nearest = id; distance = d; }
          }
          return nearest;
        };
        // A reopened patch may have been offset for Bake. First pick its
        // visible vertices at their actual placement, then use projection for
        // contact close to the reference and for newly placed points.
        auto nearest = touched_vertex(point);
        if (!nearest) {
          point = project(point);
          nearest = touched_vertex(point);
        }
        if (view_.moving) {
          if (!nearest) throw std::runtime_error("Touch an existing point to move it");
          if (draft.vertices().at(nearest).pinned) throw std::runtime_error("Unpin the point before moving it");
          selected = {nearest}; moving_vertex_ = nearest;
        } else {
          auto found = std::find(selected.begin(), selected.end(), nearest);
          if (nearest && found != selected.end()) selected.erase(found);
          else {
            if (selected.size() == 4) throw std::runtime_error("Make a face, bridge edges or clear the four selected points");
            if (!nearest) nearest = draft.add_vertex({point});
            selected.push_back(nearest);
          }
        }
      } else if (view_.moving && moving_vertex_) draft.move_vertex(moving_vertex_, project(point));
    } else if (action == RetopoAction::BridgeEdges) {
      if (selected.size() != 4) throw std::runtime_error("Select two boundary edges as four endpoints");
      const auto a = selected[0], b = selected[1], c = selected[2], d = selected[3];
      std::optional<RetopoMesh> best; float cost = std::numeric_limits<float>::infinity();
      for (auto ids : {std::array<TopologyID,4>{a,b,c,d}, {b,a,d,c}, {a,b,d,c}, {b,a,c,d}}) {
        stop(cancelled); auto candidate = draft; TopologyID face;
        // Candidate errors are geometry-only: cancellation/source queries are
        // evaluated outside this catch and can never become another candidate.
        try { face = candidate.bridge_edges(ids); } catch (const std::runtime_error &) { continue; }
        stop(cancelled);
        if (!outward(candidate, face)) continue;
        const auto delta0 = candidate.vertices().at(ids[1]).position - candidate.vertices().at(ids[2]).position;
        const auto delta1 = candidate.vertices().at(ids[3]).position - candidate.vertices().at(ids[0]).position;
        const float distance = dot(delta0,delta0) + dot(delta1,delta1);
        if (distance < cost) { best = std::move(candidate); cost = distance; }
      }
      if (!best) throw std::runtime_error("Boundary edges cannot be bridged outward within the source bound");
      draft = std::move(*best); selected.clear();
    } else if (action == RetopoAction::Face) {
      if (selected.size() < 3) throw std::runtime_error("Select three or four points in boundary order");
      Vec3 normal = cross(draft.vertices().at(selected[1]).position - draft.vertices().at(selected[0]).position,
                          draft.vertices().at(selected[2]).position - draft.vertices().at(selected[0]).position);
      Vec3 center{}; for (auto id : selected) center = center + draft.vertices().at(id).position;
      if (dot(normal, projection_->closest(center / float(selected.size()),cancelled).normal) < 0)
        std::reverse(selected.begin(), selected.end());
      draft.add_face(selected); selected.clear();
    } else if (action == RetopoAction::Wire || action == RetopoAction::Seam) {
      if (selected.size() != 2) throw std::runtime_error("Select two edge endpoints");
      if (action == RetopoAction::Wire) draft.add_edge(selected[0], selected[1]);
      else draft.toggle_seam(selected[0],selected[1],cancelled);
    } else if (action == RetopoAction::SubdivideEdge) {
      if (selected.size() != 2) throw std::runtime_error("Select the two endpoints of an existing edge");
      const auto edge = draft.edge_between(selected[0],selected[1]);
      if (!edge) throw std::runtime_error("Connect the endpoints before subdividing an edge");
      selected = {draft.subdivide_edge(edge,cancelled)};
    } else if (action == RetopoAction::Pin) {
      if (selected.empty()) throw std::runtime_error("Select points to pin or unpin");
      bool pin = std::any_of(selected.begin(), selected.end(), [&](auto id) { return !draft.vertices().at(id).pinned; });
      for (auto id : selected) draft.set_pinned(id, pin);
    } else if (action == RetopoAction::Delete) {
      if (selected.empty()) throw std::runtime_error("Select points to delete with their incident faces and edges");
      draft.erase_vertices(selected);
      selected.clear();
    } else if (action == RetopoAction::Relax) {
      RetopoRelaxOptions relax; relax.maximum_snap_distance = maximum; relax.cancelled = cancelled;
      draft.relax(*projection_, relax);
    } else if (action == RetopoAction::Snap) {
      if (selected.empty()) throw std::runtime_error("Select points to project");
      draft.project(selected, *projection_, maximum, cancelled);
    }
    stop(cancelled);
    bool changed = draft.encode() != view_.topology->encode();
    auto next_topology = changed ? std::make_shared<const RetopoMesh>(std::move(draft)) : view_.topology;
    if (extrusion_sample && sampled_ && dot(point - extrude_anchor_, point - extrude_anchor_) == 0)
      next_topology = gesture_->topology;
    if (action != RetopoAction::Sample && changed) {
      remember(std::move(before));
      switch (action) {
      case RetopoAction::BridgeEdges: view_.history_label = "Bridge edges"; break;
      case RetopoAction::Face: view_.history_label = "Make face"; break;
      case RetopoAction::Wire: view_.history_label = "Make edge"; break;
      case RetopoAction::Seam: view_.history_label = "Toggle seam"; break;
      case RetopoAction::SubdivideEdge: view_.history_label = "Subdivide edge"; break;
      case RetopoAction::Pin: view_.history_label = "Toggle pins"; break;
      case RetopoAction::Delete: view_.history_label = "Delete points"; break;
      case RetopoAction::Relax: view_.history_label = "Relax patch"; break;
      case RetopoAction::Snap: view_.history_label = "Project points"; break;
      default: break;
      }
    }
    view_.topology = std::move(next_topology);
    view_.selected = std::move(selected);
    if (view_.selected.size() != 2) view_.extruding = false;
    if (action == RetopoAction::Sample) {
      if (view_.extruding && !sampled_) extrude_anchor_ = point;
      sampled_ = true;
    }
  }
  view_.can_undo = !undo_.empty() || (gesture_ && gesture_->topology != view_.topology);
  view_.can_redo = !redo_.empty() && !gesture_;
  view_.selected_edge_id = view_.selected.size() == 2 ?
      view_.topology->edge_between(view_.selected[0],view_.selected[1]) : 0;
  view_.changed = view_.topology != original_;
  ++view_.revision;
}
namespace {

bool same_patch_surface(const RetopoSurface &a, const RetopoSurface &b) {
  return a.source_vertices == b.source_vertices && a.source_faces == b.source_faces &&
         a.materials == b.materials && a.mesh.indices == b.mesh.indices &&
         a.mesh.uv == b.mesh.uv && a.mesh.uv_pins == b.mesh.uv_pins &&
         a.mesh.uv_seams == b.mesh.uv_seams &&
         std::ranges::equal(a.mesh.positions, b.mesh.positions, same_position);
}

bool same_rest_corners(const Mesh &a,const Mesh &b,const std::function<bool()> &cancelled) {
  if (a.indices.size()!=b.indices.size()) return false;
  for (size_t c=0;c<a.indices.size();++c) {
    if ((c&1023)==0) stop(cancelled);
    if (!same_position(a.positions[a.indices[c]],b.positions[b.indices[c]])) return false;
  }
  return true;
}

using StableTriangle = std::array<TopologyID,3>;
struct CornerParent { TopologyID vertex = 0; float weight = 0; };
using CornerParents = std::array<CornerParent,3>;

CornerParents combine_corner_support(std::initializer_list<CornerParents> corners) {
  CornerParents result{};
  size_t used = 0;
  for (const auto &corner : corners) {
    if (!corner[0].vertex) return {};
    for (const auto &parent : corner) {
      if (!parent.vertex) continue;
      const auto existing = std::ranges::find(result,parent.vertex,&CornerParent::vertex);
      const auto weight = parent.weight / float(corners.size());
      if (existing != result.end()) existing->weight += weight;
      else {
        if (used == result.size()) return {};
        result[used++] = {parent.vertex,weight};
      }
    }
  }
  std::ranges::sort(std::span(result).first(used),{},&CornerParent::vertex);
  return result;
}

std::vector<detail::RetopoCorrespondence> match_patch_triangles(const RetopoSurface &before,
    const RetopoSurface &after, const RetopoMesh &previous, const RetopoMesh &replacement,
    bool witnessed_order,
    const std::function<bool()> &cancelled) {
  const auto corners = [](const RetopoSurface &surface, size_t face) {
    StableTriangle ids;
    for (size_t k = 0; k < ids.size(); ++k)
      ids[k] = surface.source_vertices[surface.mesh.indices[face * 3 + k]];
    return ids;
  };
  const auto sorted = [](StableTriangle ids) { std::ranges::sort(ids); return ids; };
  // Stop at vertices in the preceding topology, even if they were created
  // by an earlier subdivision. Material correspondence is to that generation.
  std::map<TopologyID,CornerParents> midpoint_support;
  const auto support = [&](TopologyID id) -> CornerParents {
    if (previous.vertices().contains(id)) return {{{id,1},{},{}}};
    const auto found = midpoint_support.find(id);
    return found == midpoint_support.end() ? CornerParents{} : found->second;
  };
  for (const auto &[id,vertex] : replacement.vertices()) {
    stop(cancelled);
    const auto [a,b] = vertex.split_edge;
    if (a && !previous.vertices().contains(id))
      midpoint_support.emplace(id,combine_corner_support({support(a),support(b)}));
  }
  std::map<StableTriangle,uint32_t> source_triangles;
  std::vector<detail::RetopoCorrespondence> result(after.source_faces.size());
  for (size_t i = 0; i < result.size(); ++i) {
    if ((i & 1023) == 0) stop(cancelled);
    const auto new_corners = corners(after,i);
    const auto ids = sorted(new_corners);
    const std::array parents{support(new_corners[0]),support(new_corners[1]),support(new_corners[2])};
    const auto combined = midpoint_support.empty() ? CornerParents{} :
        combine_corner_support({parents[0],parents[1],parents[2]});
    const StableTriangle original{combined[0].vertex,combined[1].vertex,combined[2].vertex};
    const auto face = after.source_faces[i];
    auto &reference = result[i];
    for (auto parent : {face, replacement.faces().at(face).split_from}) {
      if (!parent) break;
      const auto candidates = std::ranges::equal_range(before.source_faces, parent);
      for (auto it = candidates.begin(); it != candidates.end(); ++it) {
        const auto candidate = size_t(it - before.source_faces.begin());
        const auto old_corners = sorted(corners(before,candidate));
        if (old_corners == ids || old_corners == original) {
          reference.triangle = uint32_t(candidate);
          break;
        }
      }
      if (reference.triangle != UINT32_MAX) break;
    }
    if (reference.triangle == UINT32_MAX && original[2]) {
      if (source_triangles.empty()) {
        for (size_t triangle = 0; triangle < before.source_faces.size(); ++triangle) {
          if ((triangle & 1023) == 0) stop(cancelled);
          const auto [position, inserted] = source_triangles.try_emplace(sorted(corners(before,triangle)),uint32_t(triangle));
          if (!inserted) position->second = UINT32_MAX;
        }
      }
      if (const auto found = source_triangles.find(original); found != source_triangles.end()) {
        if (found->second == UINT32_MAX) throw std::invalid_argument("Retopology subdivision has ambiguous material ancestry");
        reference.triangle = found->second;
      }
    }
    if (reference.triangle == UINT32_MAX || !witnessed_order) continue;
    const auto old_corners = corners(before,reference.triangle);
    for (size_t c=0;c<3;++c) {
      for (size_t k=0;k<3;++k) {
        const auto ancestor = std::ranges::find(parents[c],old_corners[k],&CornerParent::vertex);
        if (ancestor != parents[c].end()) reference.corners[c][k] = ancestor->weight;
      }
    }
    reference.witnessed = true;
  }
  return result;
}

std::shared_ptr<DeformationState> transfer_patch_deformation(const DeformationState &before,
    const Mesh &old_mesh, const Mesh &new_mesh, detail::RetopoTransfer &transfer) {
  const auto vertices = new_mesh.positions.size();
  const size_t targets = before.morphs ? before.morphs->targets.size() : 0;
  if (targets && vertices > 8'000'000 / targets)
    throw std::length_error("Retopology shapekeys exceed native deformation storage");
  if (targets) transfer.reserve(vertices * targets, sizeof(Vec3));
  if (before.skin) transfer.reserve(vertices, sizeof(VertexWeights));
  auto result = std::make_shared<DeformationState>(new_mesh);
  result->skeleton = before.skeleton;
  result->humanoid = before.humanoid;
  result->landmarks = before.landmarks;
  result->expressions = before.expressions;
  result->pose = before.pose;
  result->morph_weights = before.morph_weights;
  result->source_skin_instance = before.source_skin_instance;
  result->source_skin_node = before.source_skin_node;
  result->source_skin_joints = before.source_skin_joints;
  const auto &change = transfer.placement_change();
  if (change.matrix() != AffineTransform{}.matrix()) {
    detail::SkinGeometryWork work(500'000'000, transfer.cancelled());
    if (before.skeleton) result->skeleton = detail::skin_reframe(*before.skeleton, change, work);
    if (before.landmarks) result->landmarks = detail::skin_reframe_landmarks(*before.landmarks, change, work);
  }
  if (before.morphs) {
    result->morphs.emplace(new_mesh);
    for (const auto &target : before.morphs->targets)
      result->morphs->targets.push_back({target.name, std::vector<Vec3>(vertices)});
  }
  if (before.skin) {
    result->skin.emplace();
    result->skin->vertices.reserve(vertices);
  }
  if (targets || before.skin) {
    size_t entries = result->resource_entries();
    std::vector<uint32_t> retained_corners;
    const auto batch=std::min(vertices,detail::retopo_surface::transfer_capacity);
    transfer.reserve(batch,sizeof(detail::RetopoMatchPoint)+sizeof(detail::RetopoMatch));
    std::vector<detail::RetopoMatchPoint> points;
    std::vector<detail::RetopoMatch> hits(batch);
    points.reserve(batch);
    for (size_t vertex = 0; vertex < vertices; ++vertex) {
      if ((vertex & 1023) == 0) stop(transfer.cancelled());
      const auto normal=new_mesh.normals[vertex];
      const auto index=vertex%batch;
      if(index==0){
        points.clear();
        const auto end=vertex+std::min(batch,vertices-vertex);
        for(size_t i=vertex;i<end;++i)
          points.push_back({new_mesh.positions[i],new_mesh.normals[i]});
        transfer.match(points,std::span(hits).first(points.size()));
      }
      auto hit=hits[index];
      if (!hit) {
        if (retained_corners.empty()) {
          transfer.reserve(vertices,sizeof(uint32_t));
          transfer.work(new_mesh.indices.size());
          retained_corners.assign(vertices,UINT32_MAX);
          for (size_t corner=0;corner<new_mesh.indices.size();++corner) {
            if ((corner & 1023) == 0) stop(transfer.cancelled());
            auto &first = retained_corners[new_mesh.indices[corner]];
            if (first==UINT32_MAX && transfer.has_retained(uint32_t(corner/3))) first=uint32_t(corner);
          }
        }
        const auto corner=retained_corners[vertex];
        if (corner!=UINT32_MAX) {
          std::array<float,3> weights{};
          weights[corner%3]=1;
          hit=transfer.match_retained(normal,corner/3,weights);
        }
      }
      if (!hit)
        throw std::invalid_argument("Some retopology vertices have no matching rest surface for weights or shapekeys");
      std::array<uint32_t,3> old;
      std::copy_n(old_mesh.indices.begin() + size_t(hit.triangle) * 3, 3, old.begin());
      const auto &bary = hit.barycentric;
      if (before.skin) {
        const auto bones = before.skeleton->bones.size();
        std::array<double,256> by_joint{};
        for (size_t c = 0; c < 3; ++c) {
          if (bary[c] <= 0) continue;
          const auto &corner = before.skin->vertices[old[c]];
          transfer.work(corner.size());
          for (const auto &influence : corner)
            by_joint[influence.joint] += double(influence.weight) * bary[c];
        }
        // Two or three source vertices may name the same joint.
        VertexWeights weights;
        transfer.work(bones);
        for (uint32_t joint = 0; joint < bones; ++joint)
          if (by_joint[joint] > 0) weights.push_back({joint,float(std::min(by_joint[joint],1.0))});
        auto normalized = normalize_weights(std::move(weights), bones, {}, {32, 0});
        if (normalized.size() > 8'000'000 - entries)
          throw std::length_error("Retopology weights exceed native deformation storage");
        entries += normalized.size();
        transfer.reserve(normalized.capacity(), sizeof(Influence));
        result->skin->vertices.push_back(std::move(normalized));
      }
      transfer.work(targets * 3);
      for (size_t target = 0; target < targets; ++target) {
        const auto &delta = before.morphs->targets[target].delta;
        const Vec3 value = delta[old[0]] * bary[0] + delta[old[1]] * bary[1] + delta[old[2]] * bary[2];
        const auto direction = change.direction(coordinates(value));
        result->morphs->targets[target].delta[vertex] = {float(direction[0]),float(direction[1]),float(direction[2])};
      }
    }
  }
  result->validate(new_mesh);
  return result;
}

std::shared_ptr<const SourceMaterialBindings> transfer_patch_material(const PaintedMesh &before,
    const std::shared_ptr<const SourceMaterialBindings> &before_material,
    const PaintedMesh &paint, const std::shared_ptr<const DeformationState> &deformation,
    detail::RetopoTransfer &transfer) {
  if (!before_material) return {};
  const auto &binding = *before_material;
  if (binding.has_mtoon || binding.normal_preparation || binding.color_preparation ||
      binding.canonical_attributes || binding.canonical_uv || binding.native_paint_sampling ||
      binding.native_paint_frames || binding.canonical_paint_sampling ||
      binding.polygon_surface_transfer || binding.sampling_reparameterized || binding.key_derivation)
    throw std::invalid_argument("Retopology cannot reproject this source-retaining material yet");
  auto result = std::make_shared<SourceMaterialBindings>(binding);
  if (const auto &frames = binding.normal_frames) {
    const auto &old = before.mesh();
    if (!frames->pbr || frames->pbr != frames->mtoon || frames->position_domain || frames->canonical ||
        frames->pbr->source_vertex_count || frames->pbr->source_corner_count ||
        (!frames->pbr->tangents.empty() && !frames->pbr->generated_tangents) ||
        frames->pbr->normals.size() != old.indices.size())
      throw std::invalid_argument("Retopology cannot reproject independent artist normal frames yet");
    for (size_t i = 0; i < old.indices.size(); ++i) {
      if ((i & 1023) == 0) stop(transfer.cancelled());
      if (!same_position(frames->pbr->normals[i], old.normals[old.indices[i]]))
        throw std::invalid_argument("Retopology cannot reproject edited rest normals yet");
    }
    const auto &mesh = paint.mesh();
    const size_t targets = deformation && deformation->morphs ? deformation->morphs->targets.size() : 0;
    transfer.reserve(mesh.indices.size(), (2 + 2 * targets) * sizeof(Vec3) + sizeof(Tangent));
    result->normal_frames = detail::normal_bake_frame_candidate(mesh, deformation.get(), nullptr,
        {128 * 1024 * 1024, 128 * 1024 * 1024, transfer.cancelled()}).frames;
  }
  if (binding.uv_origin) {
    auto origin = std::make_shared<SourceUvOrigin>();
    origin->paint = paint.snapshot();
    origin->deformation = deformation;
    result->uv_origin = std::move(origin);
  }
  result->validate();
  return result;
}

SculptObject prepare_refined_retopology_source(SculptObject source,const AffineTransform &world,
                                               const std::function<bool()> &cancelled) {
  const auto &binding=source.material_bindings;
  const auto &paint=source.painted;
  if (source.material.toon || source.appearance || source.polygon || source.texture_sets || binding->has_mtoon ||
      !paint->source_maps() || paint->paint_sampling_domain() ||
      (paint->normal_projection() && paint->normal_projection()->version!=1) ||
      (binding->color_preparation && binding->color_preparation->receipt.source_field!=SourceColorField::RefinedRest))
    throw std::invalid_argument("Retopology requires the refined core PBR material on its writable UV0 grid");
  ColorPreparationOptions colors;
  colors.resolve_identity=true;
  colors.cancelled=cancelled;
  auto prepared=prepare_source_colors({paint,{},binding,source.deformation,source.material,{}},colors);
  source.painted=std::move(prepared.paint);
  source.material_bindings=std::move(prepared.material_bindings);
  // The projection to a different atlas samples the genuine base roles
  // directly. Only the source frames and paint need this intermediate grid.
  auto atlas=detail::resolve_polygon_source_maps(source,world,cancelled,false);
  const auto &rest=source.painted->mesh();
  const auto evaluated=source.deformation?std::optional{source.deformation->preview(rest)}:std::nullopt;
  const auto &pose=evaluated?*evaluated:rest;
  // The detached normal map is encoded in each visible face's geometric
  // frame. Recreate that frame on the sampling mesh without changing order
  // or the writable chart coordinates.
  Mesh posed;
  posed.positions.reserve(pose.indices.size());
  posed.normals.reserve(pose.indices.size());
  posed.uv.reserve(pose.indices.size());
  posed.indices.reserve(pose.indices.size());
  for (size_t c=0;c<pose.indices.size();c+=3) {
    if ((c&1023)==0) stop(cancelled);
    const auto a=pose.positions[pose.indices[c]],b=pose.positions[pose.indices[c+1]],d=pose.positions[pose.indices[c+2]];
    const auto normal=normalized(cross(b-a,d-a));
    for (size_t k=0;k<3;++k) {
      const auto v=pose.indices[c+k];
      posed.indices.push_back(uint32_t(posed.positions.size()));
      posed.positions.push_back(pose.positions[v]);
      posed.normals.push_back(normal);
      posed.uv.push_back(rest.uv[v]);
    }
  }
  PaintSurfaceOptions options;
  options.cancelled=cancelled;
  options.policy=PaintUvPolicy::PolygonAuthored;
  source.painted=polygon_paint_geometry(*source.painted,std::move(posed),std::move(atlas),options);
  source.deformation.reset();
  if (source.material_bindings->physical_emission) {
    auto current=std::make_shared<SourceMaterialBindings>();
    current->has_mtoon=false;
    current->native_reference=source.material_bindings->native_reference;
    current->physical_emission=source.material_bindings->physical_emission;
    source.material_bindings=std::move(current);
  } else source.material_bindings.reset();
  return source;
}

struct RetopoMToonUv {
  std::shared_ptr<const Mesh> geometry;
  std::vector<std::array<float,2>> uv;
};

using RetopoFootprintPoint = std::array<double,2>;
constexpr size_t retopo_uv_probe_count = 7;

struct RetopoUvFootprint {
  // The target triangle is clipped by at most six half-planes.
  static constexpr size_t capacity = 12;
  std::array<RetopoFootprintPoint,capacity> corners{};
  size_t count = 3;

  RetopoUvFootprint() {
    constexpr double inset = 1e-6;
    corners[0] = {inset,inset};
    corners[1] = {1-2*inset,inset};
    corners[2] = {inset,1-2*inset};
  }
  std::span<const RetopoFootprintPoint> vertices() const { return std::span(corners).first(count); }
  static double area(RetopoFootprintPoint a,RetopoFootprintPoint b,RetopoFootprintPoint c) {
    return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]);
  }
  bool has_interior() const {
    double covered_area = 0;
    for (size_t k = 1; k+1 < count; ++k) covered_area += area(corners[0],corners[k],corners[k+1]);
    return covered_area > 1e-12;
  }
  void clip(const auto &distance) {
    std::array<RetopoFootprintPoint,capacity> clipped;
    size_t next = 0;
    for (size_t k = 0; k < count; ++k) {
      const auto &from = corners[k], &to = corners[(k+1)%count];
      const double left = distance(from), right = distance(to);
      if (left >= 0) clipped.at(next++) = from;
      if ((left < 0 && right > 0) || (left > 0 && right < 0)) {
        const double t = left/(left-right);
        clipped.at(next++) = {std::lerp(from[0],to[0],t),std::lerp(from[1],to[1],t)};
      }
    }
    std::copy_n(clipped.begin(),next,corners.begin());
    count = next;
  }
  RetopoFootprintPoint centre() const {
    RetopoFootprintPoint out{};
    for (const auto &point : vertices()) { out[0] += point[0]; out[1] += point[1]; }
    return {out[0]/count,out[1]/count};
  }
};

RetopoFootprintPoint interpolate(RetopoFootprintPoint a,RetopoFootprintPoint b,double t) {
  return {std::lerp(a[0],b[0],t),std::lerp(a[1],b[1],t)};
}

// For each witnessed point, clip to where that point is the nearest of
// the witnesses. The squared distance to it is convex on that polygon.
// Therefore the largest vertex distance bounds the distance to the source
// throughout the patch, including where none of the regular probes landed.
double retopo_witness_radius(const AffineVector &x,const AffineVector &y,
    std::span<const AffineVector,retopo_uv_probe_count> witnesses) {
  using detail::query_dot;
  using detail::query_sub;
  std::array<double,retopo_uv_probe_count> norm_squared;
  for (size_t i = 0; i < witnesses.size(); ++i) norm_squared[i] = query_dot(witnesses[i],witnesses[i]);
  double farthest = 0;
  for (size_t i = 0; i < witnesses.size(); ++i) {
    RetopoUvFootprint cell;
    cell.corners[0] = {0,0};
    cell.corners[1] = {1,0};
    cell.corners[2] = {0,1};
    for (size_t j = 0; j < witnesses.size() && cell.count; ++j) {
      if (j == i) continue;
      const auto delta = query_sub(witnesses[j],witnesses[i]);
      const double u = 2*query_dot(x,delta), v = 2*query_dot(y,delta);
      const double slack = 64*std::numeric_limits<double>::epsilon()*
          (norm_squared[i]+norm_squared[j]+std::abs(u)+std::abs(v));
      const double intercept = norm_squared[j]-norm_squared[i]+slack;
      cell.clip([&](auto point){return intercept-point[0]*u-point[1]*v;});
    }
    for (const auto point : cell.vertices()) {
      AffineVector delta;
      for (size_t axis = 0; axis < 3; ++axis)
        delta[axis] = point[0]*x[axis]+point[1]*y[axis]-witnesses[i][axis];
      farthest = std::max(farthest,query_dot(delta,delta));
    }
  }
  return std::min<double>(detail::retopo_transfer_distance,std::sqrt(farthest));
}

// The affine residual is the displacement to the candidate edge or vertex.
// Find its least squared length over the convex footprint, testing the
// boundary as well as an unconstrained interior minimum when one exists.
std::pair<RetopoFootprintPoint,double> closest_feature_witness(const RetopoUvFootprint &region,
    const auto &residual) {
  using detail::query_cross;
  using detail::query_dot;
  using detail::query_sub;
  double best = INFINITY;
  RetopoFootprintPoint point = region.corners[0];
  const auto measure = [&](RetopoFootprintPoint probe) {
    const auto delta = residual(probe);
    const double squared = query_dot(delta,delta);
    if (squared < best) { point = probe; best = squared; }
  };
  const auto origin = residual(RetopoFootprintPoint{0,0});
  const auto x = query_sub(residual(RetopoFootprintPoint{1,0}),origin);
  const auto y = query_sub(residual(RetopoFootprintPoint{0,1}),origin);
  const auto normal = query_cross(x,y);
  const double determinant = query_dot(normal,normal);
  if (determinant > 1e-14*query_dot(x,x)*query_dot(y,y)) {
    const RetopoFootprintPoint interior{-query_dot(query_cross(origin,y),normal)/determinant,
                                       -query_dot(query_cross(x,origin),normal)/determinant};
    bool inside = true;
    for (size_t k = 0; k < region.count && inside; ++k)
      inside = RetopoUvFootprint::area(region.corners[k],region.corners[(k+1)%region.count],interior) >= 0;
    if (inside) measure(interior);
  }
  for (size_t k = 0; k < region.count; ++k) {
    const auto a = region.corners[k], b = region.corners[(k+1)%region.count];
    const auto from = residual(a), delta = query_sub(residual(b),from);
    const double length = query_dot(delta,delta);
    const double t = length > 0 ? std::clamp(-query_dot(from,delta)/length,0.,1.) : 0;
    measure(interpolate(a,b,t));
  }
  return {point,best};
}

std::array<double,2> retopo_patch_uv(const std::array<std::array<double,2>,3> &corners, double u, double v) {
  std::array<double,2> uv;
  for (size_t axis = 0; axis < 2; ++axis)
    uv[axis] = corners[0][axis]+u*(corners[1][axis]-corners[0][axis])+v*(corners[2][axis]-corners[0][axis]);
  return uv;
}

// Reuse the posed source BVH to find candidate triangles for the patch.
// Their face, edge and vertex footprints bound the regions where each
// feature can supply the closest point. The GPU checks the actual sample
// when these regions suggest a different material or UV field.
void check_mtoon_uv_coverage(const std::array<Vec3,3> &triangle,
    const std::array<std::array<double,2>,3> &corners, std::span<const detail::RetopoMatch,retopo_uv_probe_count> witnesses,
    const AffineTransform &target_to_source, const AffineTransform &world_to_source,
    bool reflected, std::span<const std::array<float,2>> authored,
    std::span<const TextureSetId> source_slots, TextureSetId slot, double tolerance,
    detail::RetopoTransfer &projection, const auto &queue_witness) {
  using detail::query_cross;
  using detail::query_dot;
  using detail::query_point;
  using detail::query_sub;
  const auto &source = projection.source_geometry();
  const auto local_origin = query_point(triangle[0]);
  const auto local_end_x = query_point(triangle[1]);
  const auto local_end_y = query_point(triangle[2]);
  const auto source_origin = target_to_source.point(local_origin);
  const auto source_offset = [&](Vec3 p) {
    return projection.previous_metric().direction(query_sub(query_point(p),source_origin));
  };
  const auto local_x = query_sub(local_end_x,local_origin);
  const auto local_y = query_sub(local_end_y,local_origin);
  const auto x = projection.replacement_metric().direction(local_x);
  const auto y = projection.replacement_metric().direction(local_y);
  const auto magnitude = [](const AffineVector &v) { return std::hypot(v[0],v[1],v[2]); };
  const auto normal = query_cross(x,y);
  const double normal_length = magnitude(normal);
  if (!(normal_length > 0)) throw std::invalid_argument("Retopology lost the animated patch plane");
  const double margin = 2e-6*std::max(magnitude(x),magnitude(y));
  const double plane_limit = margin*normal_length;

  std::array<AffineVector,retopo_uv_probe_count> witness_points;
  for (size_t i = 0; i < witnesses.size(); ++i) {
    const auto &hit = witnesses[i];
    AffineVector offset{};
    double total = 0;
    for (size_t k = 0; k < 3; ++k) {
      const auto p = source_offset(source.positions[source.indices[3*size_t(hit.triangle)+k]]);
      for (size_t axis = 0; axis < 3; ++axis) offset[axis] += p[axis]*hit.barycentric[k];
      total += hit.barycentric[k];
    }
    for (auto &value : offset) value /= total;
    witness_points[i] = offset;
  }
  projection.work(retopo_uv_probe_count*retopo_uv_probe_count*8);
  // Both the local and world query points are narrowed to binary32. Bound
  // the local rounding after placement, even when translation cancels a
  // large part of the linear transform.
  const auto &placement = projection.replacement_metric();
  const auto &matrix = placement.matrix();
  double transformed_local_bound = 0;
  for (size_t axis = 0; axis < 3; ++axis) {
    const double local_bound = std::max({std::abs(local_origin[axis]),
        std::abs(local_end_x[axis]),std::abs(local_end_y[axis])});
    transformed_local_bound += local_bound*std::hypot(matrix[4*axis],matrix[4*axis+1],matrix[4*axis+2]);
  }
  const double roundoff = 32*std::numeric_limits<float>::epsilon()*
      (1+transformed_local_bound+magnitude(placement.point(local_origin))+magnitude(x)+magnitude(y));
  const double radius = retopo_witness_radius(x,y,witness_points)+margin+roundoff;
  const std::array source_corners{source_origin,target_to_source.point(local_end_x),
                                 target_to_source.point(local_end_y)};
  AffineVector low,high;
  const auto &inverse = world_to_source.matrix();
  for (size_t axis = 0; axis < 3; ++axis) {
    const double pad = radius*std::hypot(inverse[axis],inverse[axis+4],inverse[axis+8]);
    low[axis] = std::min({source_corners[0][axis],source_corners[1][axis],source_corners[2][axis]})-pad;
    high[axis] = std::max({source_corners[0][axis],source_corners[1][axis],source_corners[2][axis]})+pad;
  }
  const auto local_normal = cross(triangle[1]-triangle[0],triangle[2]-triangle[0]);
  const auto target_point = [&](RetopoFootprintPoint p) {
    return AffineVector{p[0]*x[0]+p[1]*y[0],p[0]*x[1]+p[1]*y[1],p[0]*x[2]+p[1]*y[2]};
  };
  const auto probe = [&](RetopoFootprintPoint p) {
    AffineVector local;
    for (size_t axis = 0; axis < 3; ++axis) local[axis] = local_origin[axis]+p[0]*local_x[axis]+p[1]*local_y[axis];
    queue_witness(detail::affine_position(local),local_normal,retopo_patch_uv(corners,p[0],p[1]),slot);
  };
  projection.visit_source_bounds(low,high,[&](uint32_t face) {
    const auto first = source.indices.begin()+3*size_t(face);
    const std::array source_uv{authored[first[0]],authored[first[1]],authored[first[2]]};
    const auto p = source.positions[first[0]], q = source.positions[first[1]], r = source.positions[first[2]];
    const auto pq = projection.previous_metric().direction(query_sub(query_point(q),query_point(p)));
    const auto pr = projection.previous_metric().direction(query_sub(query_point(r),query_point(p)));
    const auto sn = query_cross(pq,pr);
    const double cosine_area = query_dot(normal,sn);
    if ((reflected ? -cosine_area : cosine_area) <= 0) return;
    const std::array offsets{source_offset(p),source_offset(q),source_offset(r)};
    const bool planar = std::ranges::all_of(offsets,[&](const auto &d) {
      return std::abs(query_dot(normal,d)) <= plane_limit;
    });
    const double length = magnitude(sn);
    const double squared_area = query_dot(sn,sn);
    const auto bad_slot = source_slots[face] != slot;
    const auto relative = [&](RetopoFootprintPoint v, size_t k) {return query_sub(target_point(v),offsets[k]);};

    // Clip in the target plane using the source barycentric fields. This
    // formulation remains defined when the two face normals nearly graze.
    const auto u_axis = query_cross(pr,sn), v_axis = query_cross(sn,pq);
    const auto u = [&](RetopoFootprintPoint v) {return query_dot(relative(v,0),u_axis)/squared_area;};
    const auto v = [&](RetopoFootprintPoint v) {return query_dot(relative(v,0),v_axis)/squared_area;};
    const auto error = [&](RetopoFootprintPoint point,const auto &predict) {
      const auto candidate = predict(point);
      const auto fitted = retopo_patch_uv(corners,point[0],point[1]);
      return std::array{candidate[0]-fitted[0],candidate[1]-fitted[1]};
    };
    const std::array<std::array<double,2>,3> face_uv{{{source_uv[0][0],source_uv[0][1]},
        {source_uv[1][0],source_uv[1][1]},{source_uv[2][0],source_uv[2][1]}}};
    const auto predict_surface = [&](RetopoFootprintPoint point) {
      return retopo_patch_uv(face_uv,u(point),v(point));
    };
    const auto review_feature = [&](const RetopoUvFootprint &footprint,const auto &predict,const auto &residual) {
      if (!footprint.has_interior()) return;
      const auto review = [&](const RetopoUvFootprint &region) {
        if (!region.has_interior()) return;
        // The difference between squared distance to a fixed source point
        // and squared orthogonal distance to a feature is convex. A point
        // closer at every region vertex rules out ownership everywhere in
        // the region. Use a strict margin for the device's float input.
        std::array<AffineVector,RetopoUvFootprint::capacity> world_corners;
        std::array<double,RetopoUvFootprint::capacity> feature_distance;
        for (size_t k = 0; k < region.count; ++k) {
          world_corners[k] = target_point(region.corners[k]);
          const auto offset = residual(region.corners[k]);
          feature_distance[k] = query_dot(offset,offset);
        }
        for (const auto &witness : witness_points) {
          bool closer = true;
          for (size_t k = 0; k < region.count && closer; ++k) {
            const auto delta = query_sub(world_corners[k],witness);
            const double upper = std::abs(delta[0])+std::abs(delta[1])+std::abs(delta[2]);
            closer = query_dot(delta,delta)+roundoff*(2*upper+roundoff) < feature_distance[k];
          }
          if (closer) return;
        }
        const auto [near,squared] = closest_feature_witness(region,residual);
        if (squared > radius*radius) return;
        probe(interpolate(near,region.centre(),1./4096));
      };
      if (bad_slot) {
        review(footprint);
        return;
      }
      if (std::ranges::none_of(footprint.vertices(),[&](auto point) {
            const auto d = error(point,predict);
            return std::hypot(d[0],d[1]) > tolerance;
          })) return;
      // A vector outside the tolerance circle exceeds one of these four
      // component bounds. The device checks the actual distance in UV space.
      const double component_limit = tolerance/std::sqrt(2.);
      for (size_t axis = 0; axis < 2; ++axis) for (double sign : {-1.,1.}) {
        auto region = footprint;
        region.clip([&](auto point){return sign*error(point,predict)[axis]-component_limit;});
        review(region);
      }
    };

    RetopoUvFootprint surface;
    surface.clip(u);
    surface.clip(v);
    surface.clip([&](auto point){return 1-u(point)-v(point);});
    if (!planar) {
      const auto depth = [&](auto point){return query_dot(relative(point,0),sn)/length;};
      surface.clip([&](auto point){return radius-depth(point);});
      surface.clip([&](auto point){return radius+depth(point);});
    }
    const auto face_differs = [&](auto point) {
      const auto d = error(point,predict_surface);
      return bad_slot || std::hypot(d[0],d[1]) > tolerance;
    };
    if (surface.has_interior() && std::ranges::any_of(surface.vertices(),face_differs)) {
      if (planar) {
        if (bad_slot) throw std::invalid_argument("Split the patch along its animated source material boundary before Apply");
        throw std::invalid_argument("Split or refine the patch to follow the source's animated UVs before Apply");
      }
      review_feature(surface,predict_surface,[&](auto point) {
        const double t = query_dot(relative(point,0),sn)/squared_area;
        return AffineVector{t*sn[0],t*sn[1],t*sn[2]};
      });
      const auto centre = surface.centre();
      probe(centre);
      for (const auto &point : surface.vertices())
        if (face_differs(point)) probe(interpolate(centre,point,15./16));
    }

    for (size_t k = 0; k < 3; ++k) {
      const size_t next = (k+1)%3, previous = (k+2)%3;
      const auto side = query_sub(offsets[next],offsets[k]);
      const auto back = query_sub(offsets[previous],offsets[k]);
      const auto outward = query_cross(side,sn);
      const double side_squared = query_dot(side,side);
      const auto along = [&](auto point) {return query_dot(relative(point,k),side)/side_squared;};
      RetopoUvFootprint edge;
      edge.clip(along);
      edge.clip([&](auto point){return 1-along(point);});
      edge.clip([&](auto point){return query_dot(relative(point,k),outward);});
      review_feature(edge,[&](auto point) {
        const double t = along(point);
        return std::array{std::lerp(double(source_uv[k][0]),double(source_uv[next][0]),t),
                          std::lerp(double(source_uv[k][1]),double(source_uv[next][1]),t)};
      },[&](auto point) {
        auto delta = relative(point,k);
        const double t = along(point);
        for (size_t axis = 0; axis < 3; ++axis) delta[axis] -= t*side[axis];
        return delta;
      });

      RetopoUvFootprint vertex;
      vertex.clip([&](auto point){return -query_dot(relative(point,k),side);});
      vertex.clip([&](auto point){return -query_dot(relative(point,k),back);});
      review_feature(vertex,[&](auto) {return source_uv[k];},[&](auto point){return relative(point,k);});
    }
  });
}

RetopoMToonUv transfer_mtoon_uv(const std::shared_ptr<const Mesh> &target,
    const TextureSetCollection &sets, const SourceMaterialBindings *primary,
    std::span<const TextureSetId> assignments, detail::RetopoTransfer &projection) {
  const auto authored = detail::texture_set_mtoon_coordinates(sets, primary);
  if (authored.empty()) return {target, {}};
  const auto &source = projection.source_geometry();
  if (authored.size() != source.positions.size() || sets.topology()->geometry()->indices != source.indices)
    throw std::invalid_argument("Retopology lost the animated source corner order");

  double pixels_per_uv = 1;
  const auto measure = [&](const SourceMaterialBindings *binding) {
    if (!binding || !binding->has_mtoon) return;
    for (size_t role = 0; role < binding->roles.size(); ++role) {
      const auto &image = binding->roles[role].image;
      if (!image || role == size_t(MToonSlot::Matcap)) continue;
      const auto &scale = binding->material.textures[role].scale;
      pixels_per_uv = std::max(pixels_per_uv, double(std::max(image->width,image->height)) *
          std::max({1.f,std::abs(scale[0]),std::abs(scale[1])}));
    }
  };
  measure(primary);
  for (const auto &field : sets.additional()) measure(field.material_bindings.get());
  const double tolerance = .125 / pixels_per_uv;
  const auto target_to_source = projection.placement_change().inverse();
  const auto world_to_source = projection.previous_metric().inverse();
  const bool reflected = target_to_source.orientation() == AffineOrientation::Reversing;
  const auto distance = [](const auto &a, const auto &b) {
    return std::hypot(double(a[0])-b[0],double(a[1])-b[1]);
  };

  // Query just inside each corner so a ray on a shared edge samples this
  // face's side. The three samples determine its UVs; independent edge and
  // centre samples check that one affine triangle can represent that field.
  constexpr float inset = 1.f / 256, near = 1 - 2*inset, middle = (1-inset)/2;
  constexpr std::array<std::array<float,3>,retopo_uv_probe_count> probes{{
      {near,inset,inset}, {inset,near,inset}, {inset,inset,near},
      {inset,middle,middle}, {middle,inset,middle}, {middle,middle,inset},
      {1.f/3,1.f/3,1.f/3}}};
  const auto source_slots = sets.triangle_sets();
  const auto sample = [&](const detail::RetopoMatch &hit, TextureSetId slot) {
    if (!hit || source_slots[hit.triangle] != slot)
      throw std::invalid_argument("Split the patch along its animated source material boundary before Apply");
    const double total = double(hit.barycentric[0])+hit.barycentric[1]+hit.barycentric[2];
    if (!std::isfinite(total) || total <= 0)
      throw std::logic_error("An animated UV projection lost its source barycentric weights");
    std::array<double,2> uv{};
    for (size_t k = 0; k < 3; ++k) {
      const auto &corner = authored[source.indices[3*size_t(hit.triangle)+k]];
      for (size_t axis = 0; axis < 2; ++axis) uv[axis] += double(corner[axis])*hit.barycentric[k];
    }
    for (auto &value : uv) value /= total;
    return uv;
  };

  auto scratch = projection.scratch();
  const size_t vertices = target->positions.size();
  const size_t faces = assignments.size();
  const size_t batch = std::min(faces,detail::retopo_surface::transfer_capacity / probes.size());
  scratch.reserve(batch*probes.size()*(sizeof(detail::RetopoMatchPoint)+sizeof(detail::RetopoMatch)));
  scratch.reserve(vertices*sizeof(uint8_t));
  projection.reserve(vertices,sizeof(std::array<float,2>));
  projection.work(faces*probes.size()*8);
  std::vector<std::array<float,2>> uv(vertices);
  std::vector<uint8_t> written(vertices);
  std::vector<detail::RetopoMatchPoint> points;
  std::vector<detail::RetopoMatch> hits;
  points.reserve(batch*probes.size());
  hits.reserve(batch*probes.size());
  struct UvWitness { std::array<double,2> expected; TextureSetId slot; };
  std::vector<detail::RetopoMatchPoint> coverage_points;
  std::vector<detail::RetopoMatch> coverage_hits;
  std::vector<UvWitness> coverage_uv;
  const auto flush_coverage = [&] {
    if (coverage_points.empty()) return;
    coverage_hits.resize(coverage_points.size());
    projection.match(coverage_points,coverage_hits);
    for (size_t i = 0; i < coverage_hits.size(); ++i)
      if (distance(coverage_uv[i].expected,sample(coverage_hits[i],coverage_uv[i].slot)) > tolerance)
        throw std::invalid_argument("Split or refine the patch to follow the source's animated UVs before Apply");
    coverage_points.clear();
    coverage_uv.clear();
  };
  const auto queue_witness = [&](Vec3 point,Vec3 normal,std::array<double,2> expected, TextureSetId slot) {
    constexpr auto capacity = detail::retopo_surface::transfer_capacity;
    if (!coverage_points.capacity()) {
      scratch.reserve(capacity*(sizeof(detail::RetopoMatchPoint)+sizeof(detail::RetopoMatch)+sizeof(UvWitness)));
      coverage_points.reserve(capacity);
      coverage_hits.reserve(capacity);
      coverage_uv.reserve(capacity);
    }
    coverage_points.push_back({point,normal});
    coverage_uv.push_back({expected,slot});
    if (coverage_points.size() == capacity) flush_coverage();
  };

  std::shared_ptr<Mesh> split;
  std::multimap<uint32_t,uint32_t> seam_vertices;
  const auto store = [&](size_t corner, const std::array<double,2> &value) {
    const auto vertex = target->indices[corner];
    const std::array coordinate{float(value[0]),float(value[1])};
    if (!written[vertex]) {
      uv[vertex] = coordinate;
      written[vertex] = 1;
      return;
    }
    // Coincident paint UVs along the boundary are valid. Duplicate the
    // derivative vertex while keeping the editable face and paint grid.
    const double seam_tolerance = std::min(tolerance,2e-6);
    if (distance(uv[vertex],coordinate) <= seam_tolerance) return;
    if (!split) {
      projection.reserve(vertices,2*sizeof(Vec3)+sizeof(std::array<float,2>)+1);
      projection.reserve(target->indices.size(),sizeof(uint32_t)+1);
      split = std::make_shared<Mesh>(*target);
    }
    const auto [begin,end] = seam_vertices.equal_range(vertex);
    for (auto it = begin; it != end; ++it) {
      projection.work();
      if (distance(uv[it->second],coordinate) <= seam_tolerance) {
        split->indices[corner] = it->second;
        return;
      }
    }
    if (uv.size() >= 2'000'000) throw std::length_error("Retopology animated UVs exceed the vertex limit");
    scratch.reserve(64);
    projection.reserve(2,2*sizeof(Vec3)+2*sizeof(std::array<float,2>)+1);
    const auto id = uint32_t(uv.size());
    seam_vertices.emplace(vertex,id);
    uv.push_back(coordinate);
    split->positions.push_back(target->positions[vertex]);
    split->normals.push_back(target->normals[vertex]);
    split->uv.push_back(target->uv[vertex]);
    if (!target->uv_pins.empty()) split->uv_pins.push_back(target->uv_pins[vertex]);
    split->indices[corner] = id;
  };
  const auto triangle = [&](size_t face) {
    return std::array{target->positions[target->indices[3*face]],
        target->positions[target->indices[3*face+1]],target->positions[target->indices[3*face+2]]};
  };
  for (size_t first = 0; first < faces; first += batch) {
    stop(projection.cancelled());
    const size_t end = std::min(faces, first+batch);
    points.clear();
    for (size_t face = first; face < end; ++face) {
      if (projection.has_retained(uint32_t(face))) continue;
      const auto p = triangle(face);
      const auto normal = cross(p[1]-p[0],p[2]-p[0]);
      for (const auto &w : probes) points.push_back({p[0]*w[0]+p[1]*w[1]+p[2]*w[2],normal});
    }
    hits.resize(points.size());
    projection.match(points,hits);
    size_t read = 0;
    for (size_t face = first; face < end; ++face) {
      const auto slot = assignments[face];
      if (projection.has_retained(uint32_t(face))) {
        const auto p = triangle(face);
        const auto normal = cross(p[1]-p[0],p[2]-p[0]);
        for (size_t k = 0; k < 3; ++k) {
          std::array<float,3> weights{};
          weights[k] = 1;
          store(3*face+k,sample(projection.match_retained(normal,uint32_t(face),weights),slot));
        }
        continue;
      }
      const auto witnesses = std::span<const detail::RetopoMatch,retopo_uv_probe_count>(hits.data()+read,probes.size());
      std::array<std::array<double,2>,3> corners;
      for (auto &corner : corners) corner = sample(hits[read++],slot);
      for (size_t axis = 0; axis < 2; ++axis) {
        const double sum = corners[0][axis]+corners[1][axis]+corners[2][axis];
        for (auto &corner : corners) corner[axis] = (corner[axis]-inset*sum)/(1-3*inset);
      }
      for (size_t at = 3; at < probes.size(); ++at) {
        std::array<double,2> expected{};
        for (size_t k = 0; k < 3; ++k)
          for (size_t axis = 0; axis < 2; ++axis) expected[axis] += corners[k][axis]*probes[at][k];
        if (distance(expected,sample(hits[read++],slot)) > tolerance)
          throw std::invalid_argument("Split or refine the patch to follow the source's animated UVs before Apply");
      }
      check_mtoon_uv_coverage(triangle(face),corners,witnesses,target_to_source,world_to_source,reflected,
          authored,source_slots,slot,tolerance,projection,queue_witness);
      for (size_t k = 0; k < 3; ++k) store(3*face+k,corners[k]);
    }
  }
  flush_coverage();
  return {split?std::move(split):target,std::move(uv)};
}

class RetopoReplacement {
public:
  struct State {
    std::shared_ptr<const PaintedMesh> paint;
    std::shared_ptr<const DeformationState> deformation;
    std::shared_ptr<const SourceMaterialBindings> material;
    std::shared_ptr<const TextureSetCollection> texture_sets;
    std::optional<std::array<float,3>> emission = {};
  };

  RetopoReplacement(std::shared_ptr<const PaintedMesh> grid,const Mesh &original_rest,AffineTransform old_world,
                    AffineTransform new_world, std::span<const TopologyID> old_faces,
                    std::span<const TopologyID> new_faces, std::vector<detail::RetopoCorrespondence> correspondence,
                    const std::function<bool()> &cancelled, std::shared_ptr<const DeformationState> first_source_pose={})
      : budget_(cancelled), old_world_(old_world), new_world_(new_world), first_grid_(std::move(grid)),
        original_rest_(original_rest), first_source_pose_(std::move(first_source_pose)),
        old_faces_(old_faces), new_faces_(new_faces), correspondence_(std::move(correspondence)) {
    const auto resolution = first_grid_->resolution();
    budget_.reserve(correspondence_.size(), sizeof(detail::RetopoCorrespondence));
    budget_.reserve(1, detail::TextureSetPaintAccess::working_bytes(*first_grid_, resolution));
    charge_raster(*first_grid_);
    grids_.emplace(resolution, first_grid_);
  }

  State project(const std::shared_ptr<const PaintedMesh> &primary, const Material &material,
                const std::shared_ptr<const DeformationState> &old_deformation,
                const std::shared_ptr<const SourceMaterialBindings> &old_material,
                const std::shared_ptr<const TextureSetCollection> &old_sets,
                const std::shared_ptr<const ObjectBakeRecipe> &recipe,const SculptObject *refined_base=nullptr) {
    stop(budget_.cancelled());
    if(old_material&&old_material->normal_frames&&old_material->normal_frames->vertex_colors)
      throw std::invalid_argument("Retopology needs a transfer for the refined vertex color seams");
    const auto &old_paint = *primary;
    auto &projection = query(old_paint);
    // Each field gets its own raster over the shared replacement geometry.
    // An animated seam can split the display vertices before deforming them.
    const bool owned_set_material = old_sets && (old_sets->primary_source() || (old_material && old_material->has_mtoon));
    auto fields = old_sets ? reproject_sets(primary, material, recipe, owned_set_material ? old_material : nullptr,
                                            *old_sets, projection)
                           : detail::RetopoTextureSets{};
    std::shared_ptr<const DeformationState> deformation;
    if (old_deformation) {
      const auto &target = fields.primary ? fields.primary->mesh() : first_grid_->mesh();
      const auto match = [&](const Deformation &entry) {
        return entry.mesh == old_paint.mesh_owner().get() && entry.source == old_deformation.get() &&
               entry.target == &target;
      };
      const auto found = std::ranges::find_if(deformations_, match);
      if (found != deformations_.end()) deformation = found->projected;
      else {
        deformation = transfer_patch_deformation(*old_deformation, old_paint.mesh(), target, projection);
        deformations_.push_back({old_paint.mesh_owner().get(), old_deformation.get(), &target, deformation});
      }
    }
    if (!old_sets && !material.toon && detail::retopology_mapped_pbr(old_paint,old_material)) {
      auto paint=grid_for(old_paint.resolution())->snapshot();
      auto binding=detail::TextureSetPaintAccess::reproject_retopology_roles(old_paint,*paint,material,old_material,projection,nullptr,refined_base);
      detail::TextureSetPaintAccess::reproject_retopology(old_paint,*paint,projection,false,nullptr,nullptr,true);
      return {std::move(paint),std::move(deformation),std::move(binding),{}};
    }
    if (old_material && old_material->canonical_attributes && !old_sets)
      return reproject_canonical(old_paint,material,old_deformation,*old_material,deformation,projection);
    if (old_material && old_material->color_preparation && !old_sets)
      return reproject_color(old_paint,material,*old_material,deformation,projection);
    if (!old_sets && old_material && detail::native_texture_set_mtoon(&old_paint,nullptr,old_material.get())) {
      auto paint = grid_for(old_paint.resolution())->snapshot();
      detail::TextureSetPaintAccess::reproject_retopology(old_paint,*paint,projection,false,nullptr,nullptr,true,
          mtoon_bake_backfaces(old_material.get(),material));
      auto binding = detail::TextureSetPaintAccess::reproject_retopology_roles(old_paint,*paint,material,old_material,projection);
      return {std::move(paint),std::move(deformation),std::move(binding),{}};
    }
    std::shared_ptr<const PaintedMesh> paint = fields.primary ? std::move(fields.primary) : reproject(old_paint, projection);
    auto binding = owned_set_material ? std::move(fields.primary_binding)
                                      : transfer_patch_material(old_paint, old_material, *paint, deformation, projection);
    return {paint, deformation, std::move(binding),
            std::move(fields.membership), fields.primary_emission};
  }

private:
  detail::RetopoTransferBudget budget_;
  AffineTransform old_world_, new_world_;
  std::shared_ptr<const PaintedMesh> first_grid_;
  const Mesh &original_rest_;
  std::shared_ptr<const DeformationState> first_source_pose_;
  std::span<const TopologyID> old_faces_, new_faces_;
  std::vector<detail::RetopoCorrespondence> correspondence_;
  std::map<uint32_t,std::shared_ptr<const PaintedMesh>> grids_;
  std::map<const Mesh *,std::unique_ptr<detail::RetopoTransfer>> surfaces_;
  struct Paint {const PaintedMesh *source; std::shared_ptr<const PaintedMesh> projected;};
  struct Deformation {
    const Mesh *mesh;
    const DeformationState *source;
    const Mesh *target;
    std::shared_ptr<const DeformationState> projected;
  };
  std::vector<Paint> paints_;
  std::vector<Deformation> deformations_;
  struct ProjectedSets {
    const PaintedMesh *primary;
    const TextureSetCollection *source;
    const SourceMaterialBindings *binding;
    detail::RetopoTextureSets projected;
  };
  std::vector<ProjectedSets> projected_sets_;

  State reproject_color(const PaintedMesh &before,const Material &material,
      const SourceMaterialBindings &binding,
      const std::shared_ptr<const DeformationState> &deformation,detail::RetopoTransfer &projection,
      bool prepared_normals=false) {
    const auto &recipe = *binding.color_preparation;
    if (recipe.receipt.source_field != SourceColorField::Identity || recipe.paint_sampling ||
        recipe.uv_reprojection || before.source_maps() || before.source_sampling_prepared())
      throw std::invalid_argument("Retopology needs native prepared color with its original identity field");
    detail::source_paint_pairing(&before,&binding,nullptr,false);
    budget_.work(recipe.projection->quality_cells);
    const auto domain=before.paint_sampling_domain();
    recipe.validate_current(domain?*domain->basis():before.mesh(),nullptr,budget_.cancelled());
    const auto &grid = grid_for(before.resolution());
    const auto pixels = size_t(grid->resolution()) * grid->resolution();
    budget_.reserve(pixels,4);
    budget_.reserve(grid->mesh().positions.size(),sizeof(std::array<float,4>));

    // Certify the new atlas's unpainted identity field. The separate paint and
    // Bake roles are subsequently transported as live edits on that field.
    std::shared_ptr<const SourceMaterialBindings> rebound;
    if (!prepared_normals) {
      auto raw_binding = std::make_shared<SourceMaterialBindings>(binding);
      raw_binding->color_preparation.reset();
      rebound = transfer_patch_material(before,raw_binding,*grid,deformation,projection);
    }
    ColorPreparationOptions options;
    options.resolve_identity = true;
    options.max_projection_error = recipe.receipt.accepted_projection_error;
    options.max_working_bytes = budget_.remaining_bytes();
    options.max_quality_cells = std::min(options.max_quality_cells,uint64_t(budget_.remaining_work()));
    options.max_probe_samples = std::min(options.max_probe_samples,uint64_t(budget_.remaining_work()));
    options.cancelled = budget_.cancelled();
    auto output = prepare_source_colors({grid,{},rebound,deformation,material,{}},options);
    const auto &receipt = output.material_bindings->color_preparation->receipt;
    budget_.work(receipt.tested_quality_cells + receipt.probe_samples);
    detail::TextureSetPaintAccess::reproject_retopology(before,*output.paint,projection,prepared_normals);
    return {std::move(output.paint),deformation,std::move(output.material_bindings),{}};
  }

  State reproject_canonical(const PaintedMesh &before,const Material &material,
      const std::shared_ptr<const DeformationState> &old_deformation,const SourceMaterialBindings &binding,
      const std::shared_ptr<const DeformationState> &deformation,detail::RetopoTransfer &projection) {
    if (binding.has_mtoon || binding.normal_preparation ||
        binding.polygon_surface_transfer || binding.native_paint_sampling || binding.native_paint_frames ||
        !binding.normal_frames || !binding.normal_frames->pbr || binding.normal_frames->pbr->tangents.empty())
      throw std::invalid_argument("Retopology needs the prepared native normal material and its actual tangent frame");
    detail::source_paint_pairing(&before,&binding,nullptr,true);
    const auto *source_deformation = old_deformation ? old_deformation.get() : first_source_pose_.get();
    detail::normal_frame_current_authority(binding,before.mesh(),source_deformation,budget_.cancelled());
    const auto bake=before.baked();
    if (bake && (!bake->normal_field || bake->normal_field->origin()!=binding.canonical_attributes))
      throw std::invalid_argument("The prepared Bake no longer owns its current normal field");
    auto color = binding.color_preparation ? reproject_color(before,material,binding,deformation,projection,true) : State{};
    auto raw = color.paint ? color.paint : reproject(before,projection,true);
    // Clear Bake keeps an original conversion lease. Transport its actual
    // previous raw input to establish the new frame while keeping the live
    // replacement unbaked.
    auto conversion_input=bake?raw:reproject_canonical_anchor(before,binding,projection);
    NormalPreparationOptions options;
    options.max_angular_error=binding.canonical_attributes->receipt().accepted_angular_error;
    options.max_working_bytes=budget_.remaining_bytes();
    options.cancelled=budget_.cancelled();
    auto output=convert_canonical_normals({conversion_input,{},bake?color.material:nullptr,deformation,material,{}},options);
    budget_.reserve(1,output.material_bindings->normal_frames->storage_bytes());
    std::shared_ptr<const PaintedMesh> paint=raw;
    if (bake) {
      auto field=detail::TextureSetPaintAccess::reproject_retopology_normals(
          before,binding,*output.paint,*output.material_bindings,projection,
          projection.posed_source()?source_deformation:nullptr);
      paint=SourceNormalPreparationAccess::adopt_baked_field(*raw,std::move(field),budget_.cancelled());
    } else {
      const auto &origin=output.material_bindings->canonical_attributes;
      budget_.reserve(size_t(origin->before_paint()->resolution())*origin->before_paint()->resolution(),4);
    }
    auto material_binding=std::make_shared<SourceMaterialBindings>(*output.material_bindings);
    if (!bake && color.material) material_binding->color_preparation=color.material->color_preparation;
    material_binding->physical_emission=binding.physical_emission;
    return {std::move(paint),deformation,std::move(material_binding),{}};
  }

  std::shared_ptr<const PaintedMesh> reproject_canonical_anchor(const PaintedMesh &before,
      const SourceMaterialBindings &binding,detail::RetopoTransfer &projection) {
    const auto &anchor=*binding.canonical_attributes->before_paint();
    if (!projection.posed_source() || !binding.canonical_uv || &anchor.mesh()==&before.mesh())
      return reproject(anchor,query(anchor));

    // Remap the current pose onto the historical atlas via the retained
    // vertex identities. A split UV seam may only collapse to one pose when
    // every copy of that source vertex has the same deformation.
    binding.canonical_uv->validate_current(before.mesh(),budget_.cancelled());
    const auto &deformation=*first_source_pose_;
    auto scratch=detail::RetopoTransferBudget::Scratch(budget_);
    scratch.reserve(anchor.mesh().positions.size()*sizeof(uint32_t)+deformation.resource_entries()*sizeof(Vec3));
    const auto &roots=binding.canonical_uv->layout()->source_vertices;
    std::vector<uint32_t> original_vertices(anchor.mesh().positions.size(),UINT32_MAX);
    for (size_t vertex=0;vertex<roots.size();++vertex) {
      if ((vertex&1023)==0) stop(budget_.cancelled());
      auto &previous=original_vertices.at(roots[vertex]);
      if (previous==UINT32_MAX) {
        previous=uint32_t(vertex);
        continue;
      }
      if (deformation.skin && deformation.skin->vertices[previous]!=deformation.skin->vertices[vertex])
        throw std::invalid_argument("The posed cleared Bake has different skin weights across its original UV seam");
      if (deformation.morphs) for (const auto &target:deformation.morphs->targets) {
        budget_.work();
        if (!same_position(target.delta[previous],target.delta[vertex]))
          throw std::invalid_argument("The posed cleared Bake has different morph positions across its original UV seam");
      }
    }
    if (std::ranges::find(original_vertices,UINT32_MAX)!=original_vertices.end())
      throw std::invalid_argument("The posed cleared Bake has an original atlas vertex with no current counterpart");
    auto anchor_pose=detail::normal_frame_remap_deformation(
        first_source_pose_,before.mesh(),anchor.mesh(),original_vertices,budget_.cancelled());
    return reproject(anchor,query(anchor,anchor_pose.get()));
  }

  detail::RetopoTextureSets reproject_sets(const std::shared_ptr<const PaintedMesh> &primary,
      const Material &primary_material, const std::shared_ptr<const ObjectBakeRecipe> &recipe,
      const std::shared_ptr<const SourceMaterialBindings> &primary_binding, const TextureSetCollection &sets,
                                           detail::RetopoTransfer &projection) {
    const auto cached = std::ranges::find_if(projected_sets_, [&](const ProjectedSets &entry) {
      return entry.source == &sets && entry.binding == primary_binding.get() && (entry.primary == primary.get() ||
             detail::TextureSetPaintAccess::same_current(*primary,*entry.primary));
    });
    if (cached != projected_sets_.end()) return cached->projected;
    const auto existing = sets.triangle_sets();
    const auto &mesh = first_grid_->mesh();
    const bool first_patch = old_faces_.empty();
    if (existing.size() != primary->mesh().indices.size() / 3 || (!first_patch && existing.size() != old_faces_.size()) ||
        new_faces_.size() != mesh.indices.size() / 3)
      throw std::invalid_argument("Retopology source material slots differ from its genuine mesh");
    budget_.reserve(mesh.indices.size() / 3, sizeof(TextureSetId));
    std::vector<TextureSetId> slots(mesh.indices.size()/3);
    const auto batch=std::min(slots.size(),detail::retopo_surface::transfer_capacity);
    std::vector<detail::RetopoMatchPoint> points;
    std::vector<detail::RetopoMatch> hits;
    std::vector<size_t> pending;
    const auto flush=[&]{
      if(points.empty())return;
      hits.resize(points.size());
      projection.match(points,hits);
      for(size_t i=0;i<hits.size();++i){
        if(first_patch&&!hits[i])
          throw std::invalid_argument("A patch face is outside the source material surface");
        slots[pending[i]]=hits[i]?existing[hits[i].triangle]:0;
      }
      points.clear();
      pending.clear();
    };
    for (size_t c = 0; c < mesh.indices.size(); c += 3) {
      if ((c & 1023) == 0) stop(budget_.cancelled());
      const auto old_triangle = first_patch ? UINT32_MAX : correspondence_[c / 3].triangle;
      if (old_triangle != UINT32_MAX) {
        // A quad can carry two material slots. Its stable corners survive
        // reflection, reordering and movement across the old material seam.
        slots[c/3]=existing[old_triangle];
        continue;
      }
      budget_.work(2 * std::bit_width(old_faces_.size()) + 2);
      const auto previous = std::ranges::equal_range(old_faces_, new_faces_[c / 3]);
      if (!previous.empty()) {
        const auto fields = existing.subspan(previous.begin() - old_faces_.begin(), previous.size());
        // A moved face keeps its authored material even when its centre now
        // overlaps another face. Newly created faces use the rest surface.
        if (std::ranges::all_of(fields, [&](auto slot) { return slot == fields.front(); })) {
          slots[c/3]=fields.front();
          continue;
        }
        throw std::invalid_argument("Retopology changed a quad diagonal that carries a material boundary");
      }
      const auto a = mesh.positions[mesh.indices[c]], b = mesh.positions[mesh.indices[c + 1]],
                 d = mesh.positions[mesh.indices[c + 2]];
      if(points.capacity()==0){
        budget_.reserve(batch,sizeof(detail::RetopoMatchPoint)+sizeof(detail::RetopoMatch)+sizeof(size_t));
        points.reserve(batch);
        hits.reserve(batch);
        pending.reserve(batch);
      }
      points.push_back({(a+b+d)/3.f,cross(b-a,d-a)});
      pending.push_back(c/3);
      if(points.size()==batch)flush();
    }
    flush();
    auto authored = transfer_mtoon_uv(first_grid_->mesh_owner(),sets,primary_binding.get(),slots,projection);
    auto result = detail::project_retopology_texture_sets(primary, primary_material, recipe, primary_binding, sets,
        std::move(authored.geometry), slots, budget_, [&](const TextureSetView &field,
            const std::shared_ptr<const TextureSetFaceDomain> &domain) {
          return detail::reproject_retopology_field(field,domain,projection);
        },nullptr,{},std::move(authored.uv));
    projected_sets_.push_back({primary.get(), &sets, primary_binding.get(), result});
    return result;
  }

  void charge_raster(const PaintedMesh &paint) {
    const auto &raster = paint.surface_diagnostics();
    budget_.work(20 * size_t(paint.resolution()) * paint.resolution() +
                 raster.raster_samples + raster.candidate_checks);
  }

  detail::RetopoTransfer &query(const PaintedMesh &paint,const DeformationState *source_pose=nullptr) {
    auto &surface = surfaces_[paint.mesh_owner().get()];
    if (!surface) {
      std::span<const detail::RetopoCorrespondence> retained;
      if (&paint.mesh()==&original_rest_ || same_rest_corners(paint.mesh(),original_rest_,budget_.cancelled()))
        retained=correspondence_;
      surface=std::make_unique<detail::RetopoTransfer>(paint.mesh(),old_world_,new_world_,budget_,retained,
          old_faces_.empty(),source_pose?source_pose:first_source_pose_.get());
    }
    return *surface;
  }

  std::shared_ptr<const PaintedMesh> reproject(const PaintedMesh &source, detail::RetopoTransfer &projection,
                                               bool prepared_normals=false) {
    const auto existing = std::ranges::find_if(paints_, [&](const Paint &entry) {
      return entry.source == &source || detail::TextureSetPaintAccess::same_current(*entry.source,source);
    });
    if (existing != paints_.end()) return existing->projected;
    auto output = grid_for(source.resolution())->snapshot();
    detail::TextureSetPaintAccess::reproject_retopology(source, *output, projection,prepared_normals);
    paints_.push_back({&source, output});
    return output;
  }

  const std::shared_ptr<const PaintedMesh> &grid_for(uint32_t resolution) {
    auto &grid = grids_[resolution];
    if (!grid) {
      budget_.reserve(1, detail::TextureSetPaintAccess::working_bytes(*first_grid_, resolution));
      TextureSetLimits limits;
      limits.cancelled = budget_.cancelled();
      limits.maximum_work = budget_.remaining_work();
      grid = detail::TextureSetPaintAccess::resize_unpainted(*first_grid_, resolution, limits);
      charge_raster(*grid);
    }
    return grid;
  }
};

class RetopoRestoreHistory {
public:
  RetopoRestoreHistory(std::shared_ptr<const RetopoPatch> patch, CanvasTransform world,
                       std::shared_ptr<const SourcePlacementCapsule> placement,
                       RetopoReplacement *replacement, const std::function<bool()> &cancelled)
      : patch_(std::move(patch)), world_(world), placement_(std::move(placement)),
        replacement_(replacement), cancelled_(cancelled) {}

  std::shared_ptr<const PolygonOrigin> rebase(const std::shared_ptr<const PolygonOrigin> &original, size_t depth = 1) {
    if (!original) return {};
    stop(cancelled_);
    // Same depth bound as the native PolygonOrigin archive.
    if (depth > 32) throw std::length_error("Retopology Restore history exceeds archive depth");
    const auto [entry, inserted] = origins_.try_emplace(original.get());
    if (!inserted) {
      if (!entry->second) throw std::invalid_argument("Retopology Restore history has a cycle");
      return entry->second;
    }
    if (!original->mesh_active || !original->paint || !original->retopology ||
        original->retopology->source != patch_->source || original->polygon || original->appearance)
      throw std::invalid_argument("Retopology cannot rebase a Restore checkpoint from a different surface model");
    auto mapped = std::make_shared<PolygonOrigin>(*original);
    mapped->retopology = patch_;
    if (replacement_) {
      // Restore uses the current object's placement. Its old checkpoints
      // belong to that same object-local space, even if the object was moved.
      const auto state = replacement_->project(original->paint,original->material,original->deformation,original->material_bindings,
                                               original->texture_sets,original->bake_recipe);
      mapped->paint = state.paint;
      mapped->deformation = state.deformation;
      mapped->material_bindings = state.material;
      mapped->texture_sets = state.texture_sets;
      if (state.emission) mapped->material.emissive = *state.emission;
      mapped->world_transform = placement_ ? CanvasTransform{} : world_;
      mapped->placement = placement_;
    }
    mapped->shape_source = rebase(original->shape_source, depth + 1);
    mapped->rig_source = rebase(original->rig_source, depth + 1);
    entry->second = mapped;
    return mapped;
  }

private:
  std::shared_ptr<const RetopoPatch> patch_;
  CanvasTransform world_;
  std::shared_ptr<const SourcePlacementCapsule> placement_;
  RetopoReplacement *replacement_;
  const std::function<bool()> &cancelled_;
  std::map<const PolygonOrigin *,std::shared_ptr<const PolygonOrigin>> origins_;
};

} // namespace

uint64_t publish_retopology(Scene &scene, const RetopoMesh &topology, uint64_t source,
                            CanvasTransform transform, const std::function<bool()> &cancelled) {
  stop(cancelled);
  auto previous = scene.active();
  if (!text::valid_utf8(previous.name)) throw std::invalid_argument("Object names must be valid UTF-8");
  if (!previous.visible || previous.locked) throw std::logic_error("Retopology target changed");
  const auto &guide = scene.object(source);
  auto triangles = topology.triangulate(cancelled);
  stop(cancelled);
  Scene staged = scene;
  const auto id = staged.add(text::utf8_prefix(previous.name,240) + " retopo", Volume{}, transform);
  auto &object = staged.object(id);
  std::shared_ptr<PaintedMesh> painted;
  std::shared_ptr<const DeformationState> deformation;
  std::shared_ptr<const SourceMaterialBindings> material;
  std::shared_ptr<const TextureSetCollection> texture_sets;
  std::shared_ptr<const ObjectBakeRecipe> recipe;
  std::optional<std::array<float,3>> emission;
  const auto patch = std::make_shared<RetopoPatch>(RetopoPatch{source, topology});
  std::shared_ptr<const PolygonOrigin> rig_source, shape_source;
  if (previous.retopology) {
    if (previous.retopology->source != source || !previous.mesh_active || !previous.painted ||
        previous.appearance || previous.polygon)
      throw std::invalid_argument("Retopology cannot replace this material or topology authority yet");
    recipe = previous.bake_recipe;
    detail::authenticate_native_source_skin(scene, previous, cancelled);
    const auto old_world = scene.world_matrix(previous.id);
    const auto desired_world = affine_similarity(transform);
    const bool same_placement = old_world.matrix() == desired_world.matrix();
    const auto &original = previous.retopology->topology;
    const auto old_surface = original.triangulate(cancelled);
    bool same_surface = same_placement && same_patch_surface(old_surface, triangles);
    if (!same_surface && desired_world.matrix() == AffineTransform{}.matrix() &&
        (scene.has_affine_placement(previous.id) || scene.has_affine_placement(guide.id))) {
      // The affine editor works in world metres. Compare in that same frame
      // and return wire edits to the original local geometry without rounding
      // its unchanged surface vertices through the inverse transform.
      auto original_view = original;
      original_view.transform(old_world, cancelled);
      same_surface = same_patch_surface(original_view.triangulate(cancelled), triangles);
      if (same_surface)
        patch->topology.transform(old_world.inverse(), original_view, original, cancelled);
    }
    // Preserve the actual avatar instance and other parent-local links. The
    // workspace presents a world similarity, so use the exact affine inverse
    // of its original parent to express the new mesh in that same hierarchy.
    object.group = previous.group;
    if (same_placement || same_surface) {
      object.transform = previous.transform;
      object.affine_edit = previous.affine_edit;
    } else if (object.group) {
      object.transform = {};
      object.affine_edit = std::make_shared<const NativeAffineEdit>(scene.parent_matrix(previous.id).inverse() * desired_world);
    }
    const auto new_world = staged.world_matrix(id);
    std::unique_ptr<RetopoReplacement> replacement;
    if (same_surface) {
      painted = previous.painted->snapshot();
      deformation = previous.deformation;
      material = previous.material_bindings;
      texture_sets = previous.texture_sets;
    } else {
      const auto size = previous.painted->resolution();
      const auto &old_rest = previous.painted->mesh();
      auto correspondence = match_patch_triangles(old_surface,triangles,original,patch->topology,
          same_rest_corners(old_surface.mesh,old_rest,cancelled),cancelled);
      unwrap(triangles.mesh, size, 4, cancelled);
      PaintSurfaceOptions options;
      options.cancelled = cancelled;
      auto grid = PaintedMesh::from_mesh(std::move(triangles.mesh), size, options);
      replacement = std::make_unique<RetopoReplacement>(std::move(grid),old_rest,old_world,new_world,
          old_surface.source_faces, triangles.source_faces, std::move(correspondence), cancelled);
      auto current = replacement->project(previous.painted,previous.material,previous.deformation,previous.material_bindings,
                                          previous.texture_sets,previous.bake_recipe);
      painted = current.paint->snapshot();
      deformation = std::move(current.deformation);
      material = std::move(current.material);
      texture_sets = std::move(current.texture_sets);
      emission = current.emission;
    }
    RetopoRestoreHistory history(patch, transform, capture_source_placement(staged,id), replacement.get(), cancelled);
    rig_source = history.rebase(previous.rig_source);
    shape_source = history.rebase(previous.shape_source);
  } else {
    const auto evaluated = detail::vrm1_constraint_preview(scene, cancelled, std::span(&source, 1));
    const auto &geometry = evaluated ? *evaluated : scene;
    const auto &displayed_guide = geometry.object(source);
    const auto world = geometry.world_matrix(source);
    const auto &sets = previous.texture_sets;
    const bool retained = sets && sets->topology()->polygon_ids() &&
        (sets->primary_source() || std::ranges::any_of(sets->additional(),[](const auto &field) { return bool(field.source); }));
    const bool animated = !detail::texture_set_mtoon_coordinates(previous).empty();
    const bool project_materials = previous.id == source && sets && !previous.appearance &&
        (retained || (!sets->topology()->polygon_ids() && detail::texture_set_editable_fields(previous)) ||
         (animated && detail::texture_set_membership_editable(previous) && !(previous.polygon && previous.polygon->colors)));
    if (previous.id == source && !project_materials && animated)
      throw std::invalid_argument("Retopology needs to preserve this guide's animated material coordinates");
    const auto &binding = previous.material_bindings;
    const bool source_mesh = previous.id == source && !sets && previous.mesh_active && previous.painted;
    const bool imported = source_mesh && previous.appearance && previous.painted->source_maps() && binding &&
        (!previous.material.toon || binding->has_mtoon);
    const bool refined_toon = source_mesh &&
        !previous.appearance && binding && binding->has_mtoon && binding->normal_frames &&
        binding->uv_origin && binding->uv_origin->material && previous.painted->source_sampling_prepared();
    const bool prepared_toon = source_mesh && detail::prepared_retopology_mtoon(previous);
    const bool native = source_mesh && !previous.appearance &&
        (detail::TextureSetPaintAccess::has_authored_layers(*previous.painted) ||
         binding || previous.bake_recipe || previous.painted->source_maps());
    if (native && previous.polygon && previous.polygon->colors)
      throw std::invalid_argument("Retopology needs a source adapter for the guide's authored corner colors");
    const auto normals=prepared_toon?detail::capture_prepared_retopology_normals(displayed_guide,
        world,cancelled):detail::RetopoPreparedNormals{};
    const auto resolution = project_materials || imported || native || prepared_toon ? previous.painted->resolution() : 512;
    unwrap(triangles.mesh, resolution, 4, cancelled);
    PaintSurfaceOptions options;
    options.cancelled = cancelled;
    painted = PaintedMesh::from_mesh(std::move(triangles.mesh), resolution, options);
    if (imported || refined_toon || prepared_toon) {
      detail::RetopoTransferBudget budget(cancelled);
      budget.reserve(1,detail::TextureSetPaintAccess::working_bytes(*painted,resolution));
      auto positions = displayed_guide.deformation != guide.deformation
          ? detail::source_skin_world_positions(geometry, displayed_guide, world.inverse(), cancelled) : std::nullopt;
      detail::RetopoTransferBudget::Scratch scratch(budget);
      if (positions) scratch.reserve(positions->size() * sizeof(Vec3));
      detail::RetopoTransfer projection(previous.painted->mesh(),world,staged.world_matrix(id),
          budget,{},true,displayed_guide.deformation.get(),positions ? std::span<const Vec3>(*positions) : std::span<const Vec3>{});
      material=detail::reproject_framed_retopology_paint(displayed_guide,*painted,projection,normals);
      recipe = previous.bake_recipe;
    } else if (project_materials || native) {
      auto guide_material=displayed_guide;
      const SculptObject *refined_base=nullptr;
      if (native && previous.material_bindings && previous.material_bindings->normal_frames &&
          previous.material_bindings->normal_frames->vertex_colors) {
        refined_base=&displayed_guide;
        guide_material=prepare_refined_retopology_source(displayed_guide,world,cancelled);
      }
      RetopoReplacement replacement(painted, guide_material.painted->mesh(), world, staged.world_matrix(id),
          {}, triangles.source_faces, {}, cancelled,guide_material.deformation);
      auto current = replacement.project(guide_material.painted, previous.material, {}, guide_material.material_bindings,
                                          sets,previous.bake_recipe,refined_base);
      painted = current.paint->snapshot();
      material = std::move(current.material);
      texture_sets = std::move(current.texture_sets);
      emission = current.emission;
      recipe = previous.bake_recipe;
    }
  }
  object.painted = std::move(painted); object.mesh_active = true;
  object.material = previous.material; object.retopology = patch;
  if (emission) object.material.emissive = *emission;
  object.material_bindings = std::move(material);
  object.bake_recipe = std::move(recipe);
  object.deformation = std::move(deformation);
  object.rig_source = std::move(rig_source);
  object.shape_source = std::move(shape_source);
  object.texture_sets = std::move(texture_sets);
  staged.object(previous.id).visible = false;
  if (source != previous.id) staged.object(source).visible = false;
  detail::authenticate_native_source_skin(staged, object, cancelled);
  staged.validate(false);
  stop(cancelled);
  scene = std::move(staged);
  return id;
}
} // namespace dome
