#include "texture-set-field-source.hpp"
#include "polygon-surface-preview.hpp"
// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/texture-sets.hpp"
#include "texture-set-bake.hpp"
#include "bake-recipe-remap.hpp"
#include "dome/polygon-scene.hpp"
#include "dome/uv.hpp"
#include "texture-set-paint-access.hpp"
#include "texture-set-graph.hpp"
#include "texture-set-surface.hpp"
#include "atlas-detail.hpp"
#include "polygon-conversion.hpp"
#include "retopo-transfer.hpp"
#include "normal-frame-runtime.hpp"
#include "source-skin-link.hpp"
#include "text-utf8.hpp"
#include "uv-overlap.hpp"
#include "uv-packing.hpp"
#include <algorithm>
#include <limits>
#include <cmath>
#include <map>
#include <numeric>
#include <set>
#include <tuple>
namespace dome {
namespace {
void stop(const TextureSetLimits&l){if(l.cancelled&&l.cancelled())throw std::runtime_error("Texture-set operation cancelled");}
template<class T>bool same_owner(const std::shared_ptr<const T>&a,const std::shared_ptr<const T>&b){return a&&b&&a==b&&!a.owner_before(b)&&!b.owner_before(a);}
void name_valid(const std::string&s){if(s.empty()||s.size()>256||s.find('\0')!=std::string::npos||!text::valid_utf8(s))throw std::invalid_argument("Invalid texture-set name");}
void charge(size_t&total,size_t count,size_t unit,const TextureSetLimits&l){if(unit&&count>(l.maximum_bytes-total)/unit)throw std::length_error("Texture-set owning request exceeds its byte budget");total+=count*unit;}
}
void TextureSetLimits::validate()const{
 if(!maximum_sets_per_object||maximum_sets_per_object>64||!maximum_sets_per_scene||maximum_sets_per_scene>256||maximum_sets_per_object>maximum_sets_per_scene||!maximum_triangles||maximum_triangles>2'000'000||!maximum_corners||maximum_corners>6'000'000||!maximum_work||maximum_work>512'000'000||!maximum_bytes||maximum_bytes>512*1024*1024)throw std::invalid_argument("Invalid texture-set resource bounds");
}
bool TextureSetFaceDomain::contains(uint32_t triangle)const noexcept{return assignments_&&triangle<assignments_->size()&&(*assignments_)[triangle]==set_;}
bool TextureSetFaceDomain::matches(const std::shared_ptr<const Mesh>&mesh)const noexcept{return topology_&&same_owner(topology_->geometry(),mesh);}
const TextureSetRecord&TextureSetCollection::at(TextureSetId id)const{
 auto i=std::find_if(additional_.begin(),additional_.end(),[&](const auto&s){return s.id==id;});if(i==additional_.end())throw std::out_of_range("Unknown additional texture set");return *i;
}
TextureSetView texture_set_view(const SculptObject&o,TextureSetId id){
 if(!o.mesh_active||!o.painted)throw std::logic_error("Texture sets require an active painting mesh");
 if(!id)return {0,o.material.name,o.painted,o.material,o.appearance,o.material_bindings,o.bake_recipe,o.texture_sets?o.texture_sets->primary_domain():nullptr,o.texture_sets?o.texture_sets->primary_source():nullptr};
 if(!o.texture_sets)throw std::out_of_range("This mesh has only its original texture set");const auto&s=o.texture_sets->at(id);return {s.id,s.name,s.painted,s.material,s.appearance,s.material_bindings,s.bake_recipe,s.domain,s.source};
}
void TextureSetFaceDomain::authenticate_owner(const std::shared_ptr<const TextureSetFaceDomain>&value)const{
 const auto expected=self_.lock();if(!expected||!same_owner(expected,value))throw std::invalid_argument("Texture-set face membership borrowed another control block");
}
TextureSetView active_texture_set(const SculptObject&o){return texture_set_view(o,o.texture_sets?o.texture_sets->active():0);}
void TextureSetCollection::validate(const SculptObject&o,bool deep,const TextureSetLimits&l)const{
 validate_owner({0,o.material.name,o.painted,o.material,o.appearance,o.material_bindings,o.bake_recipe,primary_,primary_source_},o.mesh_active,o.polygon,deep,l);
}
void TextureSetCollection::validate(const PolygonOrigin&o,bool deep,const TextureSetLimits&l)const{
 validate_owner({0,o.material.name,o.paint,o.material,o.appearance,o.material_bindings,o.bake_recipe,primary_,primary_source_},o.mesh_active,o.polygon,deep,l);
}
void TextureSetCollection::validate_owner(const TextureSetView&primary,bool active,const std::shared_ptr<const PolygonAuthority>&polygon,bool deep,const TextureSetLimits&l)const{
 l.validate();if(primary_)primary_->authenticate_owner(primary_);for(const auto&s:additional_)if(s.domain)s.domain->authenticate_owner(s.domain);if(!active||!primary.painted||!detail::TextureSetPaintAccess::valid_raster(*primary.painted)||!topology_||!same_owner(topology_->geometry(),primary.painted->mesh_owner())||!primary_||primary_->set()!=0||primary_->topology()!=topology_||primary_->assignments_!=slots_||detail::TextureSetPaintAccess::domain(*primary.painted)!=primary_||additional_.empty()||additional_.size()+1>l.maximum_sets_per_object||!next_||next_>uint64_t(UINT32_MAX)+1||!slots_||slots_->size()!=primary.painted->mesh().indices.size()/3||topology_->triangle_faces().size()!=slots_->size()||topology_->triangle_corners().size()!=slots_->size()*3)throw std::invalid_argument("Texture-set collection lost its actual mesh/material membership");
 if(slots_->size()>l.maximum_triangles||topology_->triangle_corners().size()>l.maximum_corners||slots_->size()>l.maximum_work)throw std::length_error("Texture-set collection exceeds its declared geometry/work bounds");
 std::set<TextureSetId>ids{0};bool selected=active_==0;uint64_t texels=uint64_t(primary.painted->resolution())*primary.painted->resolution();
 for(const auto&s:additional_){if(!s.id||s.id>=next_||!ids.insert(s.id).second||!s.painted||!detail::TextureSetPaintAccess::valid_raster(*s.painted)||s.painted->in_stroke()||!same_owner(s.painted->mesh_owner(),topology_->geometry())||!s.domain||s.domain->set()!=s.id||s.domain->topology()!=topology_||s.domain->assignments_!=slots_||detail::TextureSetPaintAccess::domain(*s.painted)!=s.domain)throw std::invalid_argument("Texture-set paint/material belongs to another face or geometry owner");name_valid(s.name);s.material.validate();texels+=uint64_t(s.painted->resolution())*s.painted->resolution();selected|=active_==s.id;}
 const auto validate_source=[&](const TextureSetView&v){
  if(v.source){v.source->authenticate_owner(v.source);v.source->validate_field(v,l,deep);}
  else if(v.material_bindings&&v.material_bindings->polygon_surface_transfer)throw std::invalid_argument("A source-backed set requires its actual retained field descriptor");
  else if(v.material_bindings&&v.material_bindings->has_mtoon){
   if(!detail::native_texture_set_mtoon(v.painted.get(),v.appearance.get(),v.material_bindings.get()))
    throw std::invalid_argument("MToon texture set requires its supported current UV0 material and paint owners");
   v.material_bindings->validate(deep);
  }
  else if(v.painted->source_maps()&&(v.material.toon||v.appearance||v.material_bindings||
           !detail::native_texture_set_pbr_maps(*v.painted)))
   throw std::invalid_argument("Native texture-set images require their supported PBR UV0 field");
 };
 validate_source(primary);for(const auto&f:additional_)validate_source({f.id,f.name,f.painted,f.material,f.appearance,f.material_bindings,f.bake_recipe,f.domain,f.source});
 if(!selected||texels>16*1024*1024)throw std::length_error("Texture-set active ID or aggregate paint-map budget is invalid");
 if(topology_->polygon_ids()!=bool(polygon&&polygon->active))throw std::invalid_argument("Texture-set identity kind differs from its actual current polygon authority");
 if(!deep)return;
 stop(l);topology_->geometry()->validate();
 if(topology_->polygon_ids()){
  if(!polygon||!polygon->active)throw std::invalid_argument("Texture-set polygon IDs require their actual current authority");
  validate_polygon_derivative(*polygon,primary.painted.get(),true);const auto derivative=polygon->topology.triangulate();
  if(!std::equal(derivative.triangle_faces.begin(),derivative.triangle_faces.end(),topology_->triangle_faces().begin(),topology_->triangle_faces().end())||derivative.mesh.indices.size()!=topology_->triangle_corners().size())throw std::invalid_argument("Texture-set polygon face correspondence differs from its current authority");
  for(size_t c=0;c<derivative.mesh.indices.size();++c){if((c&1023)==0)stop(l);if(derivative.corners.at(derivative.mesh.indices[c])!=topology_->triangle_corners()[c])throw std::invalid_argument("Texture-set polygon corner correspondence differs from its actual derivative");}
 }else{
  std::set<uint64_t> faces,corners;
  for(auto id:topology_->triangle_faces())if(!id||!faces.insert(id).second)throw std::invalid_argument("Triangle texture-set face identities must be unique");
  for(auto id:topology_->triangle_corners())if(!id||!corners.insert(id).second)throw std::invalid_argument("Triangle texture-set corner identities must be unique");
 }
 size_t visited=0;std::vector<uint8_t>seen(slots_->size());std::map<uint64_t,TextureSetId>face_slots;
 auto domain=[&](const auto&d){uint32_t prior=0;bool first=true;for(auto face:d->triangles()){if((visited++&1023)==0)stop(l);if(visited>l.maximum_work||face>=slots_->size()||(!first&&face<=prior)||seen[face]++||(*slots_)[face]!=d->set())throw std::invalid_argument("Texture-set domains do not partition actual logical faces");prior=face;first=false;}};
 domain(primary_);for(const auto&s:additional_)domain(s.domain);if(visited!=slots_->size())throw std::invalid_argument("Texture sets omitted logical faces");
 for(size_t f=0;f<slots_->size();++f){if((f&1023)==0)stop(l);if(!ids.contains((*slots_)[f])||!topology_->triangle_faces()[f])throw std::invalid_argument("Unknown persistent texture-set face/slot identity");auto [at,fresh]=face_slots.emplace(topology_->triangle_faces()[f],(*slots_)[f]);if(!fresh&&at->second!=(*slots_)[f])throw std::invalid_argument("A polygon face was split into conflicting texture sets");for(size_t c=0;c<3;++c)if(!topology_->triangle_corners()[f*3+c])throw std::invalid_argument("Missing persistent texture-set corner identity");}
}
namespace detail {
struct TextureSetAccess {
 static void stage_bake(SculptObject &target,
       const std::shared_ptr<const TextureSetCollection> &membership,
       const TextureSetView &recipient, std::shared_ptr<PaintedMesh> paint,
       std::shared_ptr<const ObjectBakeRecipe> recipe,const TextureSetLimits &limits,
       std::shared_ptr<const Image> native_normal,bool clearing=false) {
  stop(limits);
  if (!same_owner(target.texture_sets,membership) || target.texture_sets->active()!=recipient.id)
   throw std::invalid_argument("The active texture set changed during Bake");
  const auto current=texture_set_view(target,recipient.id);
  const auto same_optional_owner=[](const auto &a,const auto &b){
   return a==b&&!a.owner_before(b)&&!b.owner_before(a);
  };
  if (!same_optional_owner(current.source,recipient.source) || !same_owner(current.domain,recipient.domain) ||
      !same_optional_owner(current.material_bindings,recipient.material_bindings) ||
      !same_optional_owner(current.appearance,recipient.appearance) ||
      !same_optional_owner(current.bake_recipe,recipient.bake_recipe) ||
      !TextureSetPaintAccess::same_current(*current.painted,*recipient.painted) ||
      !paint || paint->in_stroke() || !recipe ||
      !same_owner(TextureSetPaintAccess::domain(*paint),current.domain) ||
      !same_owner(TextureSetPaintAccess::raster_owner(*paint),
                  TextureSetPaintAccess::raster_owner(*current.painted)))
   throw std::invalid_argument("Bake lost the active texture field's paint, raster or face membership");
  std::shared_ptr<const TextureSetFieldSource> source;
  if(current.source){
   auto next=current;next.painted=paint;next.bake_recipe=recipe;
   const bool independent_normal=native_normal&&
      (current.source->independent_native_normal()||native_normal->width!=paint->resolution());
   source=clearing?current.source->with_cleared_bake(next,limits):
                   current.source->with_bake(next,limits,std::move(native_normal),independent_normal);
  }else if(native_normal)
   throw std::invalid_argument("A plain texture set cannot borrow retained normal detail");
  std::shared_ptr<TextureSetCollection> collection;
  if(recipient.id||source)
   collection=std::shared_ptr<TextureSetCollection>(new TextureSetCollection(*membership));
  if(recipient.id==0){
   target.painted=std::move(paint);
   target.bake_recipe=std::move(recipe);
   if(collection)collection->primary_source_=std::move(source);
  }else{
   auto field=std::find_if(collection->additional_.begin(),collection->additional_.end(),
                          [&](const auto &entry){return entry.id==recipient.id;});
   field->painted=std::move(paint);
   field->bake_recipe=std::move(recipe);
   field->source=std::move(source);
  }
  if(collection)target.texture_sets=std::move(collection);
 }
 static std::shared_ptr<const TextureSetFieldSource> rebind_recipe(
     const TextureSetFieldSource &original, const std::shared_ptr<const ObjectBakeRecipe> &recipe,
     const std::shared_ptr<const SourceMaterialBindings> &binding, BakeRecipeRemap &remap) {
  // Geometry, raster and validated read view keep their immutable owners.
  auto copy = std::shared_ptr<TextureSetFieldSource>(new TextureSetFieldSource);
  copy->field_ = original.field_;
  copy->field_.bake_recipe = recipe;
  copy->field_.material_bindings = binding;
  copy->original_ = original.original_;
  copy->readable_ = original.readable_;
  copy->polygon_ = binding ? binding->polygon_surface_transfer : nullptr;
  copy->preview_ = remap.preview(original.preview_, binding);
  copy->independent_native_normal_ = original.independent_native_normal_;
  std::shared_ptr<const TextureSetFieldSource> result = std::move(copy);
  result->self_ = result;
  return result;
 }
 static std::shared_ptr<const TextureSetCollection> remap_recipes(
     const std::shared_ptr<const TextureSetCollection> &original, BakeRecipeRemap &remap,
     const BakeRecipeRemap::OriginRemap &origin) {
  std::shared_ptr<TextureSetCollection> changed;
  const auto primary = remap.field_source(original->primary_source_, origin);
  if (primary != original->primary_source_) {
   changed.reset(new TextureSetCollection(*original));
   changed->primary_source_ = primary;
  }
  for (size_t i = 0; i < original->additional_.size(); ++i) {
   if (remap.cancelled_ && remap.cancelled_())
    throw std::runtime_error("Texture-set bake recipe remapping cancelled");
   const auto &field = original->additional_[i];
   const auto recipe = remap.recipe(field.bake_recipe);
   const auto binding = remap.binding(field.material_bindings, origin);
   if (recipe == field.bake_recipe && binding == field.material_bindings)
    continue;
   if (!changed)
    changed.reset(new TextureSetCollection(*original));
   changed->additional_[i].bake_recipe = recipe;
   changed->additional_[i].material_bindings = binding;
   changed->additional_[i].source = remap.field_source(field.source, origin);
  }
  if (changed)
   return changed;
  return original;
 }
 static std::shared_ptr<TextureSetCollection>initial(std::shared_ptr<const Mesh> mesh,std::span<const TextureSetId>assignments,
      const PolygonRender *polygon=nullptr,std::vector<std::array<float,2>> tangent_uv={},
      std::vector<std::array<float,2>> mtoon_uv={}){
  auto t=std::shared_ptr<TextureSetTopology>(new TextureSetTopology);t->geometry_=std::move(mesh);
  t->tangent_uv_=std::move(tangent_uv);
  if(!mtoon_uv.empty()&&mtoon_uv.size()!=t->geometry_->positions.size())
   throw std::invalid_argument("Retained MToon coordinates differ from the replacement vertices");
  t->mtoon_uv_=std::move(mtoon_uv);
  t->faces_.reserve(assignments.size());t->corners_.reserve(t->geometry_->indices.size());
  if(polygon){
   if(polygon->triangle_faces.size()!=assignments.size()||polygon->corners.size()!=t->geometry_->positions.size())
    throw std::invalid_argument("Texture-set polygon identities differ from the destination mesh");
   t->polygon_ids_=true;
   t->faces_=polygon->triangle_faces;
   for(auto vertex:t->geometry_->indices)t->corners_.push_back(polygon->corners.at(vertex));
  }else{
   for(size_t f=0;f<assignments.size();++f){t->faces_.push_back(f+1);for(size_t k=0;k<3;++k)t->corners_.push_back(f*3+k+1);}
  }
  auto c=std::shared_ptr<TextureSetCollection>(new TextureSetCollection);c->topology_=std::move(t);c->slots_=std::make_shared<const std::vector<TextureSetId>>(assignments.begin(),assignments.end());return c;
 }
 static std::shared_ptr<TextureSetCollection>begin(const SculptObject&o,const TextureSetLimits&l){
  l.validate();stop(l);if(!o.visible||o.locked||!o.mesh_active||!o.painted||o.painted->in_stroke())throw std::logic_error("Texture sets require a finished editable painting mesh");
  if(o.texture_sets){o.texture_sets->validate(o,true,l);return std::shared_ptr<TextureSetCollection>(new TextureSetCollection(*o.texture_sets));}
  const auto&m=o.painted->mesh();if(m.indices.size()/3>l.maximum_triangles||m.indices.size()>l.maximum_corners)throw std::length_error("Texture-set topology exceeds its geometry bounds");size_t bytes=0;charge(bytes,m.indices.size()/3,sizeof(uint64_t)+2*sizeof(uint32_t),l);charge(bytes,m.indices.size(),sizeof(uint64_t),l);
  auto t=std::shared_ptr<TextureSetTopology>(new TextureSetTopology);t->geometry_=o.painted->mesh_owner();t->faces_.reserve(m.indices.size()/3);t->corners_.reserve(m.indices.size());
  if(o.polygon&&o.polygon->active){
   // This actual triangulation supplies IDs; equal geometry/counts are not a
   // substitute for an owning polygon correspondence.
   validate_polygon_derivative(*o.polygon,o.painted.get(),true);const auto p=o.polygon->topology.triangulate();if(p.mesh.indices.size()!=m.indices.size())throw std::invalid_argument("Polygon texture-set triangle correspondence differs");t->polygon_ids_=true;t->faces_=p.triangle_faces;for(auto v:p.mesh.indices)t->corners_.push_back(p.corners.at(v));
  }else{
   for(size_t f=0;f<m.indices.size()/3;++f){if((f&1023)==0)stop(l);t->faces_.push_back(f+1);for(size_t k=0;k<3;++k)t->corners_.push_back(f*3+k+1);}
  }
  auto c=std::shared_ptr<TextureSetCollection>(new TextureSetCollection);c->topology_=std::move(t);c->slots_=std::make_shared<const std::vector<TextureSetId>>(m.indices.size()/3,0);return c;
 }
 static std::shared_ptr<const TextureSetFaceDomain>domain(const std::shared_ptr<const TextureSetTopology>&t,TextureSetId id,const std::shared_ptr<const std::vector<TextureSetId>>&slots){
  auto d=std::shared_ptr<TextureSetFaceDomain>(new TextureSetFaceDomain);d->topology_=t;d->set_=id;d->assignments_=slots;for(size_t f=0;f<slots->size();++f)if((*slots)[f]==id)d->triangles_.push_back(uint32_t(f));std::shared_ptr<const TextureSetFaceDomain>sealed=std::move(d);sealed->self_=sealed;return sealed;
 }
 static RetopoTextureSets project_retopology(const std::shared_ptr<const PaintedMesh> &primary,
     const Material &primary_material,const std::shared_ptr<const ObjectBakeRecipe> &primary_recipe,
     const std::shared_ptr<const SourceMaterialBindings> &primary_binding, const TextureSetCollection &old,
     std::shared_ptr<const Mesh> mesh, std::span<const TextureSetId> assignments,
     RetopoTransferBudget &budget, const RetopoFieldProjector &project,const PolygonRender *polygon,
     std::vector<std::array<float,2>> tangent_uv,std::vector<std::array<float,2>> mtoon_uv) {
   if (!old.primary_->matches(primary->mesh_owner()) ||
       assignments.size() != mesh->indices.size() / 3)
     throw std::invalid_argument("Retopology material assignments lost their genuine triangle domain");
   budget.reserve(assignments.size(), 4 * sizeof(uint64_t) + 2 * sizeof(uint32_t));
   budget.work(assignments.size() * (old.additional_.size() + 2));
   if(!old.topology_->mtoon_uv().empty()&&mtoon_uv.empty())
    throw std::invalid_argument("Geometry transfer needs the retained MToon animation coordinates");
   auto next = initial(std::move(mesh),assignments,polygon,std::move(tangent_uv),std::move(mtoon_uv));
   next->active_ = old.active_;
   next->next_ = old.next_;
   next->primary_ = domain(next->topology_, 0, next->slots_);
   auto replacement = project({0,primary_material.name,primary,primary_material,{},primary_binding,
                               primary_recipe,old.primary_,old.primary_source_},next->primary_);
   next->additional_.reserve(old.additional_.size());
   for (const auto &old_field : old.additional_) {
     auto field = old_field;
     field.domain = domain(next->topology_, field.id, next->slots_);
     auto projected = project({old_field.id,old_field.name,old_field.painted,old_field.material,
                               old_field.appearance,old_field.material_bindings,old_field.bake_recipe,
                               old_field.domain,old_field.source},field.domain);
     field.painted = std::move(projected.paint);
     field.material_bindings = std::move(projected.binding);
     if (projected.emission) field.material.emissive = *projected.emission;
     field.appearance.reset();
     field.source.reset();
     next->additional_.push_back(std::move(field));
   }
   return {std::move(replacement.paint), std::move(next), std::move(replacement.binding), replacement.emission};
 }
 static std::vector<std::shared_ptr<const TextureSetFieldSource>>field_sources(const SculptObject&o,std::span<const TextureSetId>assignments,const TextureSetLimits&l){
  if(o.texture_sets)throw std::invalid_argument("Repartitioning retained material fields needs its existing per-field source adapter");
  if(o.deformation)throw std::invalid_argument("Current deformed fields need their genuine shared pose/source adapter before partitioning");
  auto c=begin(o,l);if(assignments.size()!=c->slots_->size()||assignments.empty())throw std::invalid_argument("Source-field memberships must cover every actual logical triangle");
  std::map<uint64_t,TextureSetId>faces;std::set<TextureSetId>ids;
  for(size_t f=0;f<assignments.size();++f){if((f&1023)==0)stop(l);const auto[it,fresh]=faces.emplace(c->topology_->triangle_faces()[f],assignments[f]);if(!fresh&&it->second!=assignments[f])throw std::invalid_argument("A genuine polygon face cannot be split between field source sets");ids.insert(assignments[f]);}
  if(ids.size()<2||ids.size()>l.maximum_sets_per_object)throw std::length_error("Source-field partition needs its actual bounded material slots");
  c->slots_=std::make_shared<const std::vector<TextureSetId>>(assignments.begin(),assignments.end());std::vector<std::shared_ptr<const TextureSetFieldSource>>out;out.reserve(ids.size());size_t reserved=0;
  const auto source=texture_set_view(o,0);std::shared_ptr<const PolygonSurfacePreview>preview;
  if(source.material_bindings&&source.material_bindings->polygon_surface_transfer){
    PolygonSurfaceTransferLimits policy;policy.maximum_working_bytes=l.maximum_bytes;policy.geometry.cancelled=l.cancelled;
    reserved=PolygonSurfaceOwner::source_working_bytes(*source.material_bindings->polygon_surface_transfer->before(),policy);
    if(reserved>=l.maximum_bytes)throw std::length_error("Shared original field inputs exceed the prospective source partition quota");
    preview=PolygonSurfacePreview::create(*source.painted,source.material_bindings,policy);
  }
  for(auto id:ids){stop(l);const auto bytes=TextureSetFieldSource::working_bytes(source,l);if(bytes>l.maximum_bytes-reserved)throw std::length_error("All retained source fields exceed their simultaneous byte quota");reserved+=bytes;auto remaining=l;remaining.maximum_bytes=l.maximum_bytes-reserved+bytes;out.push_back(TextureSetFieldSource::capture_prepared(source,domain(c->topology_,id,c->slots_),preview,remaining));}
  return out;
 }
 static std::vector<uint32_t>selected(const TextureSetCollection&c,std::span<const uint64_t>faces,const TextureSetLimits&l){
  if(faces.empty())throw std::invalid_argument("Select actual faces for a texture set");if(faces.size()>l.maximum_triangles)throw std::length_error("Texture-set face selection exceeds bounds");std::set<uint64_t>wanted;for(auto id:faces)if(!id||!wanted.insert(id).second)throw std::invalid_argument("Invalid or repeated texture-set face selection");std::set<uint64_t>found;std::vector<uint32_t>indices;
  for(size_t f=0;f<c.slots_->size();++f){if((f&1023)==0)stop(l);if(wanted.contains(c.topology_->triangle_faces()[f])){found.insert(c.topology_->triangle_faces()[f]);indices.push_back(uint32_t(f));}}if(found!=wanted)throw std::out_of_range("Texture-set face selection belongs to another topology");return indices;
 }
 static void bind(SculptObject&o,TextureSetCollection&c,const TextureSetLimits&l){
  size_t bytes=0;charge(bytes,c.slots_->size(),2*sizeof(uint32_t)+sizeof(uint64_t),l);charge(bytes,c.topology_->corners_.size(),sizeof(uint64_t),l);auto add=[&](const PaintedMesh&p){charge(bytes,1,TextureSetPaintAccess::working_bytes(p,p.resolution()),l);};add(*o.painted);for(const auto&s:c.additional_)add(*s.painted);
  auto actual_domain=[&](const PaintedMesh&p,TextureSetId id){const auto&existing=TextureSetPaintAccess::domain(p);if(existing&&existing->topology_==c.topology_&&existing->assignments_==c.slots_&&existing->set_==id)return existing;return domain(c.topology_,id,c.slots_);};
  struct Bound{std::shared_ptr<const TextureSetFaceDomain>domain;std::shared_ptr<const PaintedMesh>paint;std::shared_ptr<const TextureSetFieldSource>source;};
  const auto bind_field=[&](TextureSetView v,TextureSetId id){
   Bound out;out.domain=actual_domain(*v.painted,id);
   if(v.source){v.source->validate_field(v,l,false);if(same_owner(out.domain,v.domain)){out.source=v.source;out.paint=v.painted;}else{out.source=v.source->repartition(v,out.domain,l);out.paint=out.source->field().painted;}}
   else if(v.material_bindings&&v.material_bindings->polygon_surface_transfer){out.source=TextureSetFieldSource::capture(v,out.domain,l);out.paint=out.source->field().painted;}
   else out.paint=TextureSetPaintAccess::bind(*v.painted,out.domain,v.painted->resolution(),l);
   return out;
  };
  auto primary=bind_field({0,o.material.name,o.painted,o.material,o.appearance,o.material_bindings,o.bake_recipe,TextureSetPaintAccess::domain(*o.painted),c.primary_source_},0);
  std::vector<Bound>next;next.reserve(c.additional_.size());for(const auto&f:c.additional_){stop(l);next.push_back(bind_field({f.id,f.name,f.painted,f.material,f.appearance,f.material_bindings,f.bake_recipe,f.domain,f.source},f.id));}
  o.painted=primary.paint->snapshot();c.primary_=std::move(primary.domain);c.primary_source_=std::move(primary.source);for(size_t i=0;i<next.size();++i){c.additional_[i].domain=std::move(next[i].domain);c.additional_[i].painted=std::move(next[i].paint);c.additional_[i].source=std::move(next[i].source);}

 }
};
RetopoTextureSets project_retopology_texture_sets(const std::shared_ptr<const PaintedMesh> &primary,
    const Material &primary_material,const std::shared_ptr<const ObjectBakeRecipe> &primary_recipe,
    const std::shared_ptr<const SourceMaterialBindings> &primary_binding, const TextureSetCollection &old,
    std::shared_ptr<const Mesh> replacement, std::span<const TextureSetId> assignments,
    RetopoTransferBudget &budget, const RetopoFieldProjector &project,const PolygonRender *polygon,
    std::vector<std::array<float,2>> tangent_uv,std::vector<std::array<float,2>> mtoon_uv) {
  return TextureSetAccess::project_retopology(primary, primary_material,primary_recipe,primary_binding,old,std::move(replacement),
                                              assignments,budget,project,polygon,std::move(tangent_uv),std::move(mtoon_uv));
}
void stage_texture_set_bake(SculptObject &target,
    const std::shared_ptr<const TextureSetCollection> &membership,
    const TextureSetView &recipient, std::shared_ptr<PaintedMesh> paint,
    std::shared_ptr<const ObjectBakeRecipe> recipe,const TextureSetLimits &limits,
    std::shared_ptr<const Image> native_normal) {
 TextureSetAccess::stage_bake(target,membership,recipient,std::move(paint),std::move(recipe),limits,std::move(native_normal));
}
bool texture_set_bake_present(const TextureSetView &field) noexcept {
 const auto current=field.painted?field.painted->baked():nullptr;
 if(!current)return false;
 if(!field.source)return true;
 if(const auto &preview=field.source->source_preview();preview&&
    preview->model()==PolygonSurfaceNormalModel::NativeNOnly)
  return bool(preview->native_bake());
 const auto seed=field.source->original_paint()->baked();
 if(seed&&seed->normal_field)return current->normal_field!=seed->normal_field;
 return current!=seed;
}
void clear_texture_set_bake(Scene &scene,const TextureSetLimits &limits){
 auto &object=scene.active();
 const auto field=active_texture_set(object);
 if(!texture_set_bake_present(field))throw std::invalid_argument("The selected texture set has no current Bake to clear");
 if(field.source){
  auto paint=field.painted->snapshot();
  TextureSetPaintAccess::restore_source_bake(*paint,*field.source->original_paint(),limits);
  TextureSetAccess::stage_bake(object,object.texture_sets,field,std::move(paint),field.bake_recipe,limits,{},true);
  return;
 }
 edit_texture_set(scene,object.id,field.id,[](PaintedMesh &paint,Material &){
  paint.clear_bake();return true;
 },limits);
}
std::shared_ptr<const TextureSetCollection> BakeRecipeRemap::collection(
    const std::shared_ptr<const TextureSetCollection> &original, const OriginRemap &origin) {
 if (!original)
  return {};
 if (const auto found = collections_.find(original.get()); found != collections_.end())
  return found->second;
 auto result = TextureSetAccess::remap_recipes(original, *this, origin);
 collections_.emplace(original.get(), result);
 return result;
}

std::shared_ptr<const TextureSetFieldSource> BakeRecipeRemap::field_source(
    const std::shared_ptr<const TextureSetFieldSource> &original, const OriginRemap &origin) {
 if (!original)
  return {};
 original->authenticate_owner(original);
 const auto remapped = recipe(original->field().bake_recipe);
 const auto material = binding(original->field().material_bindings, origin);
 if (remapped == original->field().bake_recipe && material == original->field().material_bindings)
  return original;
 if (const auto found = fields_.find(original.get()); found != fields_.end())
  return found->second;
 auto result = TextureSetAccess::rebind_recipe(*original, remapped, material, *this);
 fields_.emplace(original.get(), result);
 return result;
}

std::vector<std::shared_ptr<const TextureSetFieldSource>>prepare_texture_set_field_sources(const SculptObject&o,std::span<const TextureSetId>assignments,const TextureSetLimits&l){l.validate();stop(l);return TextureSetAccess::field_sources(o,assignments,l);}
} // namespace detail
void initialize_texture_sets(Scene&scene,uint64_t object,const Mesh&mesh,
    std::span<const TextureSetInitialField>fields,std::span<const TextureSetId>assignments,const TextureSetLimits&limits){
 limits.validate();stop(limits);const auto&old=scene.object(object);const auto graph=detail::validate_texture_set_graph(scene,limits);
 if(!old.visible||old.locked||old.mesh_active||old.painted||!old.volume||old.volume->in_stroke()||!old.volume->voxels().empty()||old.volume->stored_samples()||old.texture_sets||old.deformation||old.appearance||old.material_bindings||old.retopology||old.polygon||old.shape_source||old.rig_source||old.bake_recipe)
  throw std::invalid_argument("Initial material membership requires a genuinely new empty mesh actor");
 if(fields.size()<2||fields.size()>limits.maximum_sets_per_object||fields.size()-1>limits.maximum_sets_per_scene-graph.live_sets||fields.size()>limits.maximum_sets_per_scene-graph.retained_domains)
  throw std::length_error("Initial texture-set slots exceed their complete Scene bound");
 if(mesh.indices.size()%3||mesh.indices.size()/3>limits.maximum_triangles||mesh.indices.size()>limits.maximum_corners||assignments.size()!=mesh.indices.size()/3||mesh.uv.size()!=mesh.positions.size())throw std::invalid_argument("Initial texture sets need complete current geometry/UV/triangle membership");
 size_t bytes=sizeof(TextureSetTopology)+sizeof(TextureSetCollection)+sizeof(Mesh)+256,work=0,pixels=0;
 auto work_items=[&](size_t n,size_t unit){if(work>limits.maximum_work||(unit&&n>(limits.maximum_work-work)/unit))throw std::length_error("Initial texture-set geometry/raster work exceeds bounds");work+=n*unit;};
 charge(bytes,mesh.positions.size()+mesh.normals.size(),sizeof(Vec3),limits);charge(bytes,mesh.uv.size(),sizeof(std::array<float,2>),limits);charge(bytes,mesh.indices.size(),sizeof(uint32_t),limits);charge(bytes,mesh.uv_pins.size()+mesh.uv_seams.size(),1,limits);
 charge(bytes,assignments.size(),sizeof(uint64_t)+3*sizeof(uint32_t),limits);charge(bytes,mesh.indices.size(),sizeof(uint64_t),limits);
 charge(bytes,fields.size(),sizeof(TextureSetFaceDomain)+sizeof(TextureSetRecord)+128,limits);
 charge(bytes,scene.objects().size(),sizeof(SculptObject)+514,limits);charge(bytes,scene.groups().size(),sizeof(SceneGroup)+257,limits);
 work_items(mesh.positions.size()+mesh.normals.size()+mesh.uv.size(),4*(fields.size()+1));work_items(mesh.indices.size(),4*(fields.size()+1));
 for(const auto&field:fields){field.material.validate();name_valid(field.material.name);charge(bytes,field.material.name.size()*2+2,1,limits);charge(bytes,1,detail::TextureSetPaintAccess::initial_raster_bytes(field.resolution),limits);const size_t count=size_t(field.resolution)*field.resolution;if(count>16*1024*1024-pixels)throw std::length_error("Initial texture-set grids exceed the aggregate Scene paint bound");pixels+=count;work_items(count,20);}
 mesh.validate();for(auto uv:mesh.uv)if(uv[0]<0||uv[0]>1||uv[1]<0||uv[1]>1)throw std::invalid_argument("Initial plain material slots require their actual unit paint coordinates");
 for(size_t face=0;face<assignments.size();++face){
  if((face&1023)==0)stop(limits);const auto set=assignments[face];if(set>=fields.size())throw std::invalid_argument("Initial face assignment refers to a foreign material slot");const auto r=fields[set].resolution;
  const auto a=mesh.uv[mesh.indices[face*3]],b=mesh.uv[mesh.indices[face*3+1]],c=mesh.uv[mesh.indices[face*3+2]];
  const int x0=std::max(0,int(std::floor(std::min({a[0],b[0],c[0]})*r))),x1=std::min(int(r)-1,int(std::ceil(std::max({a[0],b[0],c[0]})*r)));
  const int y0=std::max(0,int(std::floor(std::min({a[1],b[1],c[1]})*r))),y1=std::min(int(r)-1,int(std::ceil(std::max({a[1],b[1],c[1]})*r)));
  work_items(size_t(std::max(0,x1-x0+1))*std::max(0,y1-y0+1),1);
 }
 // Every forecast/shape/slot check precedes the sole detached geometry copy.
 auto collection=detail::TextureSetAccess::initial(std::make_shared<const Mesh>(mesh),assignments);collection->next_=fields.size();collection->primary_=detail::TextureSetAccess::domain(collection->topology_,0,collection->slots_);collection->additional_.reserve(fields.size()-1);
 auto primary=detail::TextureSetPaintAccess::empty(collection->primary_,fields[0].resolution,limits,fields[0].source_maps);
 for(size_t k=1;k<fields.size();++k){stop(limits);auto domain=detail::TextureSetAccess::domain(collection->topology_,TextureSetId(k),collection->slots_);auto paint=detail::TextureSetPaintAccess::empty(domain,fields[k].resolution,limits,fields[k].source_maps);collection->additional_.push_back({TextureSetId(k),fields[k].material.name,std::move(paint),fields[k].material,{},{},{},std::move(domain)});}
 auto next=scene;auto&target=next.object(object);target.mesh_active=true;target.painted=std::move(primary);target.material=fields[0].material;target.texture_sets=std::move(collection);
 target.texture_sets->validate(target,true,limits);next.validate();detail::validate_texture_set_graph(next,limits);stop(limits);scene=std::move(next);
}
TextureSetId create_texture_set(Scene&scene,uint64_t object,std::span<const uint64_t>faces,std::string name,uint32_t resolution,const TextureSetLimits&l){
 name_valid(name);l.validate();const auto graph=detail::validate_texture_set_graph(scene,l);if(graph.live_sets>=l.maximum_sets_per_scene)throw std::length_error("New texture set exceeds the whole Scene material-slot bound");stop(l);auto next=scene;auto&o=next.object(object);auto c=detail::TextureSetAccess::begin(o,l);
 if(c->additional_.size()+1>=l.maximum_sets_per_object||c->next_>UINT32_MAX)throw std::length_error("Texture-set identity/count budget exceeded");
 auto chosen=detail::TextureSetAccess::selected(*c,faces,l);const auto from=c->slots_->at(chosen.front());
 for(auto f:chosen)if((*c->slots_)[f]!=from)throw std::invalid_argument("Fork a texture set from faces with one actual current material");
 const auto source=texture_set_view(o,from);const auto id=TextureSetId(c->next_++);
 auto slots=std::make_shared<std::vector<TextureSetId>>(*c->slots_);for(auto f:chosen)(*slots)[f]=id;c->slots_=std::move(slots);c->active_=id;
 auto domain=detail::TextureSetAccess::domain(c->topology_,id,c->slots_);if(!resolution)resolution=source.painted->resolution();
 std::shared_ptr<const PaintedMesh>paint;std::shared_ptr<const detail::TextureSetFieldSource>field_source;
 if(source.source||(source.material_bindings&&source.material_bindings->polygon_surface_transfer)){
  if(resolution!=source.painted->resolution())throw std::invalid_argument("Retained source-grid resolution changes need their actual per-field resampling transition");
  field_source=source.source?source.source->repartition(source,domain,l):detail::TextureSetFieldSource::capture(source,domain,l);paint=field_source->field().painted;
 }else paint=detail::TextureSetPaintAccess::bind(*source.painted,domain,resolution,l);
 TextureSetRecord record{id,std::move(name),std::move(paint),source.material,source.appearance,source.material_bindings,source.bake_recipe,std::move(domain),std::move(field_source)};
 c->additional_.push_back(std::move(record));
 detail::TextureSetAccess::bind(o,*c,l);o.texture_sets=c;c->validate(o,true,l);detail::validate_texture_set_graph(next,l);stop(l);scene=std::move(next);return id;
}
namespace {
void refine_repack_charts(const Mesh &mesh,std::span<const uint64_t> faces,
                            std::span<uint32_t> charts,detail::RetopoTransferBudget &budget,
                            const TextureSetLimits &limits) {
 detail::RetopoTransferBudget::Scratch scratch(budget);
 scratch.reserve(mesh.positions.size()*96+mesh.indices.size()*240);
 const auto topology_work=mesh.positions.size()+4*mesh.indices.size()+charts.size()+1;
 budget.work(topology_work);
 const UvTopology uv(mesh,limits.cancelled,topology_work);

 // Polygon faces are indivisible. A seam between triangles of the same
 // polygon would require giving one logical corner two UV coordinates.
 struct Region {
  uint32_t parent;
  size_t size=1;
  std::set<uint32_t> cuts;
 };
 std::vector<Region> regions;
 regions.reserve(charts.size());
 uint32_t first=0;
 for(uint32_t face=0;face<charts.size();++face){
  if((face&1023)==0)stop(limits);
  if(!face||faces[face]!=faces[face-1])first=face;
  regions.push_back({first,1,{}});
  if(first!=face)++regions[first].size;
 }
 const auto root=[&](uint32_t region) {
  while(regions[region].parent!=region){
   regions[region].parent=regions[regions[region].parent].parent;
   region=regions[region].parent;
  }
  return region;
 };
 for(const auto &edge:uv.edges){
  stop(limits);
  budget.work(edge.corners.size());
  if(mesh.uv_seams.empty()||
     std::ranges::none_of(edge.corners,[&](uint32_t corner){return mesh.uv_seams[corner]!=0;}))
   continue;
  if(edge.corners.size()>2)
   throw std::invalid_argument("Separate the faces sharing this nonmanifold UV seam before reassigning them");
  if(edge.corners.size()!=2)continue;
  const auto left=edge.corners[0]/3,right=edge.corners[1]/3;
  if(charts[left]!=charts[right])continue;
  const auto a=root(left),b=root(right);
  if(a==b)throw std::invalid_argument("Cut the polygon along its internal UV seam before reassigning it");
  regions[a].cuts.insert(b);
  regions[b].cuts.insert(a);
 }
 for(const auto &edge:uv.edges){
  stop(limits);
  budget.work();
  if(edge.seam||edge.corners.size()!=2)continue;
  const auto left=edge.corners[0]/3,right=edge.corners[1]/3;
  if(charts[left]!=charts[right])continue;
  auto a=root(left),b=root(right);
  if(a==b||regions[a].cuts.contains(b))continue;
  // Merge through continuous edges without reconnecting the two sides of
  // a cut through another path. The smaller region pays for updating links.
  if(regions[a].size<regions[b].size||(regions[a].size==regions[b].size&&a>b))
   std::swap(a,b);
  budget.work(regions[b].cuts.size());
  for(auto other:regions[b].cuts){
   stop(limits);
   regions[other].cuts.erase(b);
   regions[other].cuts.insert(a);
   regions[a].cuts.insert(other);
  }
  regions[b].cuts.clear();
  regions[b].parent=a;
  regions[a].size+=regions[b].size;
 }
 for(uint32_t face=0;face<charts.size();++face){
  if((face&1023)==0)stop(limits);
  charts[face]=root(face);
 }
}

std::vector<std::array<float,2>> pack_material_uvs(const Mesh &mesh,
    std::span<const std::array<float,2>> corners,std::span<const uint32_t> charts,
    uint32_t resolution,bool pinned,bool uniform_charts,detail::RetopoTransferBudget &budget,
    const TextureSetLimits &limits) {
 if(!pinned&&!uniform_charts)
  return detail::pack_oriented_chart_uvs(corners,charts,resolution,4,limits.cancelled);
 detail::RetopoTransferBudget::Scratch scratch(budget);
 scratch.reserve(corners.size()*32+charts.size()*40);
 std::vector<std::vector<uint32_t>> chart_corners(charts.size());
 std::vector<uint8_t> pins(corners.size()),fixed(charts.size());
 for(uint32_t corner=0;corner<corners.size();++corner){
  if((corner&1023)==0)stop(limits);
  const auto chart=charts[corner/3];
  chart_corners[chart].push_back(corner);
  if(pinned){
   pins[corner]=mesh.uv_pins[mesh.indices[corner]];
   fixed[chart]|=pins[corner];
  }
 }
 std::erase_if(chart_corners,[](const auto &chart){return chart.empty();});
 const auto work=std::min(budget.remaining_work(),budget.remaining_bytes()/(2*sizeof(uint32_t)));
 if(pinned&&!detail::visit_uv_overlaps(mesh,mesh.uv,[&](uint32_t face){return !fixed[charts[face]];},
      [](uint32_t,uint32_t){return false;},limits.cancelled,work))
  throw std::invalid_argument("Pinned UV charts overlap. Unpin one chart or keep the faces in separate sets.");
 const auto rectangles=std::min(budget.remaining_work()/2,budget.remaining_bytes()/256);
 if(!rectangles)throw std::length_error("Pinned UV packing exceeds the working budget");
 scratch.reserve(rectangles*256);
 return detail::pack_uv_rectangles(corners,chart_corners,pins,4.f/resolution,false,rectangles,[&]{
  stop(limits);
  budget.work();
 });
}

std::shared_ptr<Mesh> repacked_triangle_mesh(const Mesh &mesh,
    std::span<const std::array<float,2>> packed,detail::RetopoTransferBudget &budget,
    std::vector<uint32_t> *source_vertices) {
 auto replacement=std::make_shared<Mesh>();
 auto scratch=detail::RetopoTransferBudget::Scratch(budget);
 scratch.reserve(mesh.indices.size()*80+mesh.positions.size());
 // Duplicate only vertices whose ordered corners need two UV coordinates.
 replacement->positions=mesh.positions;
 replacement->normals=mesh.normals;
 replacement->uv=mesh.uv;
 replacement->uv_seams=mesh.uv_seams;
 replacement->uv_pins=mesh.uv_pins;
 replacement->indices.reserve(packed.size());
 if(source_vertices){
  budget.reserve(mesh.positions.size(),sizeof(uint32_t));
  source_vertices->resize(mesh.positions.size());
  std::iota(source_vertices->begin(),source_vertices->end(),0u);
 }
 std::vector<uint8_t> assigned(mesh.positions.size());
 std::map<std::tuple<uint32_t,float,float>,uint32_t> splits;
 const auto &cancelled=budget.cancelled();
 for(size_t corner=0;corner<packed.size();++corner){
  if((corner&1023)==0&&cancelled&&cancelled())
   throw std::runtime_error("Texture-set operation cancelled");
  const auto index=mesh.indices[corner];
  const auto &uv=packed[corner];
  uint32_t target=index;
  if(!assigned[index]){
   replacement->uv[index]=uv;
   assigned[index]=1;
  }else if(replacement->uv[index]!=uv){
   const auto [it,inserted]=splits.try_emplace({index,uv[0],uv[1]},uint32_t(replacement->positions.size()));
   target=it->second;
   if(inserted){
    budget.reserve(1,2*sizeof(Vec3)+sizeof(uv)+!replacement->uv_pins.empty());
    replacement->positions.push_back(mesh.positions[index]);
    replacement->normals.push_back(mesh.normals[index]);
    replacement->uv.push_back(uv);
    if(!replacement->uv_pins.empty())replacement->uv_pins.push_back(0);
    if(source_vertices){
     budget.reserve(1,sizeof(uint32_t));
     source_vertices->push_back(index);
    }
   }
  }
  replacement->indices.push_back(target);
 }
 return replacement;
}

void repack_texture_set_assignment(Scene &scene,uint64_t id,std::span<const TextureSetId> assignments,
                                   const TextureSetLimits &limits) {
 const auto &source=scene.object(id);
 const auto selected=scene.active().id;
 const auto &sets=*source.texture_sets;
 const auto &mesh=source.painted->mesh();
 const bool deformable=source.deformation&&(source.deformation->skin||source.deformation->morphs);
 const auto animated_toon=[](const auto &field){
  const auto &binding=field.material_bindings;
  return binding&&binding->has_mtoon&&(binding->material.parameters.scroll!=std::array<float,2>{}||
                                     binding->material.parameters.rotation_speed!=0);
 };
 const bool retain_toon_uv=!sets.topology()->mtoon_uv().empty()||animated_toon(source)||
     std::ranges::any_of(sets.additional(),animated_toon);
 const auto native_field=[](const TextureSetView &field) {
  return (field.material_bindings||!field.material.toon)&&detail::texture_set_layer_editable(field);
 };
 if((source.polygon&&!source.polygon->active)||
    source.retopology||(source.deformation&&source.deformation->refined_skin_source)||
    !native_field(texture_set_view(source,0))||
    std::ranges::any_of(sets.additional(),[&](const auto &field){
     return !native_field(texture_set_view(source,field.id));
    }))
  throw std::invalid_argument("These faces overlap in the destination paint UVs. Create a separate set to keep the regions independently paintable.");
 const bool linked=source.deformation&&!source.deformation->source_skin_joints.empty();
 if(linked)detail::authenticate_native_source_skin(scene,source,limits.cancelled);
 const auto keeps_normal_bake=[&](const TextureSetView &field){
  const auto &bake=field.painted->baked();
  return bake&&!bake->maps.normal.rgba.empty()&&
      std::ranges::any_of(field.domain->triangles(),[&](uint32_t face){return assignments[face]==field.id;});
 };
 const bool preserve_normal_basis=sets.topology()->has_retained_tangent_uv()||
     (deformable&&
      (keeps_normal_bake(texture_set_view(source,0))||std::ranges::any_of(sets.additional(),[&](const auto &field){
       return keeps_normal_bake(texture_set_view(source,field.id));
      })));
 const bool remap_vertices=source.deformation||preserve_normal_basis||retain_toon_uv;
 const bool pinned=std::ranges::any_of(mesh.uv_pins,[](uint8_t pin){return pin!=0;});
 const auto needs_uniform_charts=[&](const auto &field){
  const auto &maps=field.painted->source_maps();
  if(maps&&maps->normal.image)return true;
  const auto *binding=field.material_bindings.get();
  return !retain_toon_uv&&binding&&binding->roles[size_t(MToonSlot::Normal)].image&&
         (deformable||detail::mtoon_bake_backfaces(binding,field.material));
 };
 const bool uniform_charts=needs_uniform_charts(source)||std::ranges::any_of(sets.additional(),needs_uniform_charts);

 detail::RetopoTransferBudget budget(limits.cancelled,limits.maximum_work,limits.maximum_bytes);
 budget.reserve(mesh.positions.size(),2*sizeof(Vec3)+sizeof(std::array<float,2>));
 budget.reserve(mesh.indices.size(),sizeof(uint32_t));
 budget.reserve(mesh.uv_seams.size()+mesh.uv_pins.size(),1);
 std::shared_ptr<const PolygonAuthority> authority=source.polygon;
 std::optional<PolygonRender> derivative;
 std::vector<uint32_t> source_vertices;
 const auto replacement=[&]() -> std::shared_ptr<Mesh> {
  auto scratch=detail::RetopoTransferBudget::Scratch(budget);
  scratch.reserve(mesh.indices.size()*(128+sizeof(std::array<float,2>)));
  budget.work(mesh.indices.size()*16);
  const auto old=sets.triangle_sets();
  std::map<std::pair<TextureSetId,TextureSetId>,uint32_t> membership_charts;
  std::vector<uint32_t> charts;
  charts.reserve(assignments.size());
  for(size_t face=0;face<assignments.size();++face){
   if((face&1023)==0)stop(limits);
   const auto group=std::pair{old[face],assignments[face]};
   charts.push_back(membership_charts.try_emplace(group,uint32_t(membership_charts.size())).first->second);
  }
  if(pinned||std::ranges::any_of(mesh.uv_seams,[](uint8_t seam){return seam!=0;}))
   refine_repack_charts(mesh,sets.topology()->triangle_faces(),charts,budget,limits);
  std::vector<std::array<float,2>> corners;
  corners.reserve(mesh.indices.size());
  for(auto index:mesh.indices){
   if((corners.size()&1023)==0)stop(limits);
   corners.push_back(mesh.uv[index]);
  }
  uint32_t resolution=source.painted->resolution();
  for(const auto &field:sets.additional())resolution=std::min(resolution,field.painted->resolution());
  const auto packed_uvs=pack_material_uvs(mesh,corners,charts,resolution,pinned,uniform_charts,budget,limits);
  if(pinned){
   for(size_t corner=0;corner<corners.size();++corner){
    if((corner&1023)==0)stop(limits);
    if(mesh.uv_pins[mesh.indices[corner]]&&packed_uvs[corner]!=corners[corner])
     throw std::logic_error("Repacked material atlas moved a pinned UV");
   }
  }
  if(!authority)return repacked_triangle_mesh(mesh,packed_uvs,budget,remap_vertices?&source_vertices:nullptr);

  // The atlas must give both triangles of an N-gon the same UV for each
  // shared logical corner. Keep its actual topology and precise normals.
  const auto &topology=authority->topology;
  budget.reserve(mesh.positions.size(),sizeof(PolygonCorner)+2*sizeof(PolygonId));
  budget.reserve(topology.faces().size(),sizeof(PolygonFace));
  budget.reserve(topology.edges().size(),sizeof(PolygonEdge));
  budget.reserve(topology.vertices().size(),sizeof(PolygonVertex));
  for(const auto &vertex:topology.vertices()){
   stop(limits);
   budget.reserve(vertex.provenance.size(),sizeof(vertex.provenance.front()));
  }
  auto updated=std::make_shared<PolygonAuthority>();
  updated->origin=authority->origin;
  updated->colors=authority->colors;
  updated->topology=replace_polygon_ordered_uvs(topology,packed_uvs,PolygonLimits{.cancelled=limits.cancelled});
  derivative=updated->topology.triangulate(PolygonLimits{.cancelled=limits.cancelled});
  auto &packed=derivative->mesh;
  if(packed.indices!=mesh.indices||packed.positions.size()!=mesh.positions.size()||
     !std::ranges::equal(derivative->triangle_faces,sets.topology()->triangle_faces()))
   throw std::logic_error("Repacked polygon atlas changed the ordered triangle domain");
  for(size_t corner=0;corner<packed.indices.size();++corner){
   if((corner&1023)==0)stop(limits);
   if(derivative->corners.at(packed.indices[corner])!=sets.topology()->triangle_corners()[corner])
    throw std::logic_error("Repacked polygon atlas changed an ordered corner identity");
  }
  packed.normals=mesh.normals;
  packed.uv_pins=mesh.uv_pins;
  packed.uv_seams=mesh.uv_seams;
  if(remap_vertices){
   budget.reserve(mesh.positions.size(),sizeof(uint32_t));
   source_vertices.resize(mesh.positions.size());
   std::iota(source_vertices.begin(),source_vertices.end(),0u);
  }
  authority=std::move(updated);
  return std::make_shared<Mesh>(std::move(packed));
 }();
 replacement->validate();
 if(pinned||uniform_charts){
  const auto area=[](const Mesh &surface,size_t offset){
   const auto a=surface.uv[surface.indices[offset]];
   const auto b=surface.uv[surface.indices[offset+1]];
   const auto c=surface.uv[surface.indices[offset+2]];
   return (double(b[0])-a[0])*(double(c[1])-a[1])-(double(b[1])-a[1])*(double(c[0])-a[0]);
  };
  budget.work(mesh.indices.size());
  for(size_t offset=0;offset<mesh.indices.size();offset+=3){
   if((offset&1023)==0)stop(limits);
   const auto after=area(*replacement,offset);
   if(std::abs(after)<1e-12||std::signbit(after)!=std::signbit(area(mesh,offset)))
    throw std::invalid_argument("A chart loses its writable area during material UV packing");
  }
  if(!detail::visit_uv_overlaps(*replacement,replacement->uv,[](uint32_t){return false;},
       [](uint32_t,uint32_t){return false;},limits.cancelled,budget.remaining_work()))
   throw std::invalid_argument("UV charts overlap after material packing");
 }
 std::shared_ptr<const DeformationState> deformation;
 if(remap_vertices){
  budget.work(mesh.indices.size());
  for(size_t corner=0;corner<mesh.indices.size();++corner){
   if((corner&1023)==0)stop(limits);
   if(source_vertices.at(replacement->indices[corner])!=mesh.indices[corner])
    throw std::logic_error("Repacked material atlas changed an original corner");
  }
 }
 if(source.deformation){
  const auto entries=source.deformation->resource_entries();
  budget.reserve(entries,sizeof(Vec3));
  if(linked){
   budget.reserve(entries,sizeof(Vec3));
   budget.reserve(mesh.positions.size(),sizeof(VertexWeights));
  }
  budget.reserve(source_vertices.size(),sizeof(VertexWeights)+sizeof(uint32_t)*2);
  if(source.deformation->morphs)
   budget.reserve((source_vertices.size()-mesh.positions.size())*source.deformation->morphs->targets.size(),sizeof(Vec3));
  if(source.deformation->skin)
   for(size_t vertex=mesh.positions.size();vertex<source_vertices.size();++vertex){
    if((vertex&1023)==0)stop(limits);
    budget.reserve(source.deformation->skin->vertices.at(source_vertices[vertex]).size(),sizeof(Influence));
   }
  deformation=detail::normal_frame_remap_deformation(source.deformation,mesh,*replacement,
      source_vertices,limits.cancelled,true);
 }
 std::vector<std::array<float,2>> tangent_uv;
 if(preserve_normal_basis){
  const auto basis=sets.topology()->tangent_uv();
  budget.reserve(source_vertices.size(),sizeof(tangent_uv.front()));
  budget.work(source_vertices.size());
  tangent_uv.reserve(source_vertices.size());
  for(auto vertex:source_vertices){
   if((tangent_uv.size()&1023)==0)stop(limits);
   tangent_uv.push_back(basis[vertex]);
  }
 }
 detail::RetopoTransfer projection(mesh,scene.world_matrix(id),budget,preserve_normal_basis,uniform_charts);
 std::vector<std::array<float,2>> mtoon_uv;
 if(retain_toon_uv){
  const auto retained=sets.topology()->mtoon_uv();
  const auto original=retained.empty()?std::span<const std::array<float,2>>(mesh.uv):retained;
  budget.reserve(source_vertices.size(),sizeof(original.front()));
  budget.work(source_vertices.size());
  mtoon_uv.reserve(source_vertices.size());
  for(auto vertex:source_vertices){
   if((mtoon_uv.size()&1023)==0)stop(limits);
   mtoon_uv.push_back(original[vertex]);
  }
 }
 auto projected=detail::project_retopology_texture_sets(source.painted,source.material,source.bake_recipe,
     source.material_bindings,sets,std::move(replacement),assignments,budget,
     [&](const TextureSetView &field,const auto &domain){
      return detail::reproject_retopology_field(field,domain,projection);
     },derivative?&*derivative:nullptr,std::move(tangent_uv),std::move(mtoon_uv));
 stop(limits);
 const auto original_name=text::utf8_prefix(source.name,224)+" (before UV repack)";
 std::shared_ptr<const PolygonOrigin> original_link;
 std::shared_ptr<const DeformationState> archived_pose;
 if(linked){
  // The archival mesh displays the original pose independently. Keep the
  // complete linked state in its rig source so the locked copy cannot block
  // shared rig edits and the original association can still be restored.
  original_link=capture_polygon_origin(scene,id);
  auto independent=std::make_shared<DeformationState>(*source.deformation);
  independent->source_skin_instance=0;
  independent->source_skin_node=0;
  independent->source_skin_joints.clear();
  archived_pose=std::move(independent);
 }
 stop(limits);
 const auto archive=scene.duplicate(id);
 auto &original=scene.object(archive);
 original.name=original_name;
 original.visible=false;
 original.locked=true;
 if(linked){
  original.rig_source=std::move(original_link);
  original.deformation=std::move(archived_pose);
 }
 auto &target=scene.object(id);
 target.painted=std::move(projected.primary);
 target.material_bindings=std::move(projected.primary_binding);
 if(projected.primary_emission)target.material.emissive=*projected.primary_emission;
 target.texture_sets=std::move(projected.membership);
 target.polygon=std::move(authority);
 target.deformation=std::move(deformation);
 scene.select(selected);
}
}

bool assign_texture_set_faces(Scene&scene,uint64_t object,TextureSetId set,std::span<const uint64_t>faces,const TextureSetLimits&l){
 l.validate();detail::validate_texture_set_graph(scene,l);stop(l);auto next=scene;auto&o=next.object(object);auto c=detail::TextureSetAccess::begin(o,l);if(set)(void)c->at(set);
 auto chosen=detail::TextureSetAccess::selected(*c,faces,l);bool changed=false;for(auto f:chosen)changed|=(*c->slots_)[f]!=set;if(!changed)return false;
 auto slots=std::make_shared<std::vector<TextureSetId>>(*c->slots_);for(auto f:chosen)(*slots)[f]=set;c->slots_=std::move(slots);
 const auto has_intrinsic_roles=[](const auto &field){
  return detail::native_texture_set_pbr_maps(*field.painted)||
      detail::native_texture_set_mtoon(field.painted.get(),field.appearance.get(),field.material_bindings.get());
 };
 if(o.texture_sets&&(has_intrinsic_roles(o)||std::ranges::any_of(o.texture_sets->additional(),has_intrinsic_roles)||
     detail::texture_set_plain_fields(o))){
  // Verify destination charts even when the shared area is smaller than a
  // paint texel. The normal bound raster check then verifies that same domain.
  const auto &mesh=*c->topology_->geometry();
  size_t bytes=0;
  charge(bytes,mesh.indices.size()/3,sizeof(uint32_t),l);
  charge(bytes,detail::uv_overlap_grid_size*detail::uv_overlap_grid_size,sizeof(std::vector<uint32_t>),l);
  const auto work=std::min(l.maximum_work,(l.maximum_bytes-bytes)/(2*sizeof(uint32_t)));
  if(!detail::visit_uv_overlaps(mesh,mesh.uv,
      [&](uint32_t triangle){return c->slots_->at(triangle)!=set;},
      [](uint32_t,uint32_t){return false;},l.cancelled,work)){
   repack_texture_set_assignment(next,object,*c->slots_,l);
   next.validate();detail::validate_texture_set_graph(next,l);stop(l);scene=std::move(next);return true;
  }
 }
 detail::TextureSetAccess::bind(o,*c,l);o.texture_sets=c;c->validate(o,true,l);detail::validate_texture_set_graph(next,l);stop(l);scene=std::move(next);return true;
}
bool select_texture_set(Scene&scene,uint64_t object,TextureSetId set){
 auto&o=scene.object(object);if(!o.texture_sets){if(!set)return false;throw std::out_of_range("This mesh has only its original texture set");}
 if(set)(void)o.texture_sets->at(set);if(o.texture_sets->active()==set)return false;
 auto c=std::shared_ptr<TextureSetCollection>(new TextureSetCollection(*o.texture_sets));c->active_=set;o.texture_sets=std::move(c);return true;
}
bool rename_texture_set(Scene&scene,uint64_t object,TextureSetId id,std::string name,const TextureSetLimits&limits){
 name_valid(name);limits.validate();stop(limits);const auto&before=scene.object(object);
 if(!before.texture_sets||!before.visible||before.locked||!before.mesh_active||!before.painted||before.painted->in_stroke())throw std::invalid_argument("Texture-set names need an actual editable member");
 before.texture_sets->validate(before,false,limits);detail::validate_texture_set_graph(scene,limits);
 const auto field=texture_set_view(before,id);if(field.name==name)return false;
 auto next=scene;auto&o=next.object(object);auto c=std::shared_ptr<TextureSetCollection>(new TextureSetCollection(*before.texture_sets));
 if(!id)o.material.name=std::move(name);else{auto it=std::find_if(c->additional_.begin(),c->additional_.end(),[&](const auto&r){return r.id==id;});it->name=std::move(name);}o.texture_sets=std::move(c);
 next.validate(false);stop(limits);scene=std::move(next);return true;
}
bool bind_texture_set_mtoon(Scene &scene,uint64_t object,TextureSetId id,
                            const SourceMaterialBindings &binding,const TextureSetLimits &limits){
 limits.validate();stop(limits);
 const auto &before=scene.object(object);
 if(!before.texture_sets||!before.visible||before.locked||!before.mesh_active||
    !before.painted||before.painted->in_stroke())
  throw std::logic_error("MToon requires an editable texture set");
 const auto field=texture_set_view(before,id);
 if(field.source||!detail::native_texture_set_mtoon(field.painted.get(),field.appearance.get(),&binding)||
    (field.material_bindings&&!detail::native_texture_set_mtoon(
      field.painted.get(),field.appearance.get(),field.material_bindings.get())))
  throw std::invalid_argument("This texture set needs a source-aware MToon material adapter");
 if(field.material_bindings.get()==&binding)return false;
 binding.validate();
 auto owned=std::make_shared<const SourceMaterialBindings>(binding);
 auto next=scene;
 auto &target=next.object(object);
 auto sets=std::shared_ptr<TextureSetCollection>(new TextureSetCollection(*target.texture_sets));
 if(!id){
  target.material_bindings=std::move(owned);
 }else{
  auto selected=std::find_if(sets->additional_.begin(),sets->additional_.end(),
      [id](const auto &slot){return slot.id==id;});
  selected->material_bindings=std::move(owned);
 }
 target.texture_sets=std::move(sets);
 next.validate();stop(limits);
 scene=std::move(next);
 return true;
}
bool edit_texture_set(Scene&scene,uint64_t object,TextureSetId id,
    const std::function<bool(PaintedMesh&,Material&)>&edit,const TextureSetLimits&limits){
 limits.validate();stop(limits);if(!edit)throw std::invalid_argument("Missing texture-set edit operation");
 const auto &before=scene.object(object);
 if(!before.visible||before.locked||!before.mesh_active||!before.painted||before.painted->in_stroke())throw std::invalid_argument("Texture-set editing requires a visible unlocked finished mesh");
 if(!before.texture_sets)throw std::invalid_argument("Explicit texture-set editing needs actual membership");
 before.texture_sets->validate(before,true,limits);detail::validate_texture_set_graph(scene,limits);
 const auto source=texture_set_view(before,id);
 if(detail::TextureSetPaintAccess::working_bytes(*source.painted,source.painted->resolution())>limits.maximum_bytes)throw std::length_error("Texture-set edit staging exceeds its owning byte budget");
 auto paint=source.painted->snapshot();auto material=source.material;
 if(!edit(*paint,material)){stop(limits);return false;}
 if(paint->in_stroke())throw std::invalid_argument("Finish or cancel the texture-set stroke before publication");
 material.validate();stop(limits);
 auto next=scene;auto &target=next.object(object);auto collection=std::shared_ptr<TextureSetCollection>(new TextureSetCollection(*target.texture_sets));
 // A second snapshot excludes mutable callback aliases. COW tiles and the
 // immutable shared geometry remain exact without copying the authoring mesh.
 auto sealed=paint->snapshot();
 if(!id){target.painted=std::move(sealed);target.material=std::move(material);}
 else{auto at=std::find_if(collection->additional_.begin(),collection->additional_.end(),[&](const auto&r){return r.id==id;});if(at==collection->additional_.end())throw std::out_of_range("Unknown texture-set edit target");at->painted=std::move(sealed);at->material=std::move(material);}
 if(!id&&collection->primary_source_){auto view=TextureSetView{0,target.material.name,target.painted,target.material,target.appearance,target.material_bindings,target.bake_recipe,collection->primary_,collection->primary_source_};collection->primary_source_=collection->primary_source_->with_current(view,limits);}
 if(id){auto at=std::find_if(collection->additional_.begin(),collection->additional_.end(),[&](const auto&r){return r.id==id;});if(at->source)at->source=at->source->with_current({at->id,at->name,at->painted,at->material,at->appearance,at->material_bindings,at->bake_recipe,at->domain,at->source},limits);}
 target.texture_sets=std::move(collection);next.validate();detail::validate_texture_set_graph(next,limits);stop(limits);scene=std::move(next);return true;
}
} // namespace dome
