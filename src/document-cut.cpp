// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/polygon-scene.hpp"
#include "current-paint-preview.hpp"
#include "cut-color.hpp"
#include "document-authority.hpp"
#include "emission-bake-source.hpp"
#include "emission-paint-access.hpp"
#include "sculpt-scene-chunks.hpp"
#include "texture-set-range.hpp"
#include "texture-set-paint-access.hpp"
#include <set>
namespace dome {
namespace {
constexpr size_t cut_checkpoint_limit = 129;
constexpr std::string_view initial_cut_label = "Initial plane";

void set_cut_history(CutView &view, std::shared_ptr<const TopologyHistory> history) {
  view.can_undo = history->current > 0;
  view.can_redo = history->current + 1 < history->states.size();
  view.history = std::move(history);
}

void append_cut_checkpoint(CutView &view, const CutSettings &settings, std::string_view label) {
  const auto end = view.history->current + 1;
  const auto count = std::min(end, cut_checkpoint_limit - 1);
  const auto start = end - count;
  auto checkpoints = std::make_shared<std::vector<CutSettings>>();
  checkpoints->reserve(count + 1);
  checkpoints->insert(checkpoints->end(), view.checkpoints->begin() + start, view.checkpoints->begin() + end);
  checkpoints->push_back(settings);
  auto history = std::make_shared<TopologyHistory>();
  history->states.reserve(count + 1);
  history->states.insert(history->states.end(), view.history->states.begin() + start, view.history->states.begin() + end);
  history->states.push_back(label);
  history->current = count;
  view.checkpoints = std::move(checkpoints);
  set_cut_history(view, std::move(history));
}

bool same(const CutSettings &a,const CutSettings &b){
  return a.yaw==b.yaw&&a.pitch==b.pitch&&a.offset_mm==b.offset_mm&&a.cap==b.cap&&a.flipped==b.flipped&&
         a.cap_material.color==b.cap_material.color&&a.cap_material.metallic==b.cap_material.metallic&&
         a.cap_material.roughness==b.cap_material.roughness&&a.cap_material.emissive==b.cap_material.emissive&&
         a.cap_material.name==b.cap_material.name&&a.cap_material.toon==b.cap_material.toon&&
         a.cap_material.double_sided==b.cap_material.double_sided&&a.cap_material.alpha==b.cap_material.alpha&&
         a.cap_material.alpha_cutoff==b.cap_material.alpha_cutoff&&a.cap_material.unlit==b.cap_material.unlit;
}
std::shared_ptr<const BakeSource> source_mesh(const MeshSnapshot &base,const SculptObject &original,const std::function<bool()> &cancelled){
  const auto object=original.id;
  if(base.sculpt_chunks)if(const auto *view=base.sculpt_chunks->find(object)) {
    const auto count=view->geometry->report().indices;
    if(!count)throw std::logic_error("The cut source has no displayed surface");
    if(count>2'000'000)throw std::length_error("The cut source range exceeds its bounded surface");
    auto source=std::make_shared<BakeSource>();source->materials[0].material=view->material;
    source->materials[0].resolved_emission=detail::emission_bake_source(original,cancelled);
    auto &mesh=source->mesh;
    mesh.positions.reserve(count);mesh.normals.reserve(count);mesh.uv.reserve(count);mesh.indices.reserve(count);
    if(!base.source_colors.empty())source->colors.reserve(count);
    // Expand the actual selected owner directly into the same world-space
    // triangle soup as the old packed adapter. No whole-scene flatten and no
    // intermediate full selected Mesh are needed by a Cut worker.
    view->geometry->for_each_ordered_triangle([&](const auto &,size_t,const auto &points,const auto &normals){
      if(cancelled&&cancelled())throw std::runtime_error("Plane cutting cancelled");
      for(size_t c=0;c<3;++c) {
        const auto corner=view->reflected()&&c?3-c:c;
        mesh.indices.push_back(uint32_t(mesh.positions.size()));
        mesh.positions.push_back(view->placed_position(points[corner]));
        mesh.normals.push_back(view->placed_normal(normals[corner]));mesh.uv.push_back({0,0});
        // Match the existing packed stream's identity padding when another
        // object actually owns artist colours; this grants no colour domain
        // to the generated Volume surface.
        if(!base.source_colors.empty())source->colors.push_back({1,1,1,1});
      }
    },cancelled);
    mesh.validate();return source;
  }
  std::vector<const SurfaceRange *> ranges;
  size_t corners=0;
  for(const auto &range:base.ranges){
    if(range.object!=object||!range.count)continue;
    if(range.first>base.mesh.indices.size()||range.count>base.mesh.indices.size()-range.first||
       range.count%3||range.count>2'000'000-corners)
      throw std::length_error("The cut source range exceeds its bounded surface");
    corners+=range.count;
    ranges.push_back(&range);
  }
  if(ranges.empty())throw std::logic_error("The cut source has no displayed surface");
  if(!original.texture_sets&&ranges.size()!=1)
    throw std::invalid_argument("The cut source has unauthenticated material ranges");
  if(original.texture_sets&&corners!=original.painted->mesh().indices.size())
    throw std::invalid_argument("The cut source omitted part of its texture-set partition");
  if(!base.source_colors.empty()&&base.source_colors.size()!=base.mesh.positions.size())
    throw std::invalid_argument("The displayed cut color stream is incomplete");

  auto source=std::make_shared<BakeSource>();
  source->materials.clear();
  source->materials.reserve(ranges.size());
  auto &mesh=source->mesh;
  mesh.positions.reserve(corners);mesh.normals.reserve(corners);mesh.indices.reserve(corners);
  if(!base.mesh.uv.empty())mesh.uv.reserve(corners);
  if(!base.source_colors.empty())source->colors.reserve(corners);
  if(ranges.size()>1)source->triangle_materials.reserve(corners/3);
  std::set<TextureSetId> seen;
  const bool colored=original.polygon&&original.polygon->active&&original.polygon->colors;
  size_t remaining=TextureSetLimits{}.maximum_bytes;
  for(const auto *range:ranges){
    if(cancelled&&cancelled())throw std::runtime_error("Plane cutting cancelled");
    BakeMaterial material{range->material,range->textures};
    const auto &proof=range->texture_set_proof;
    if(bool(proof)!=bool(original.texture_sets)||(proof&&!seen.insert(range->texture_set).second))
      throw std::invalid_argument("The cut source lacks its complete material partition");
    std::optional<TextureSetView> field;
    if(original.mesh_active)field=texture_set_view(original,range->texture_set);
    if(proof){
      proof->authenticate_stream(base.mesh,*range);
      const auto &displayed=proof->field();
      if(field->domain!=displayed.domain||field->domain.owner_before(displayed.domain)||
         displayed.domain.owner_before(field->domain)||
         !detail::TextureSetPaintAccess::same_current(*field->painted,*displayed.painted))
        throw std::invalid_argument("The displayed cut material differs from the actual texture set");
      // Multiple composed fields coexist until the detached Bake finishes.
      // Include their current paint working domains and four RGBA images.
      const auto resolution=field->painted->resolution();
      const auto bytes=detail::TextureSetPaintAccess::working_bytes(*field->painted,resolution)+
          size_t(resolution)*resolution*16;
      if(bytes>remaining)throw std::length_error("The cut texture sets exceed their material staging budget");
      remaining-=bytes;
    }
    const bool render_only=material.maps&&material.maps->current_grid_preview;
    if(render_only){
      const auto &packet=*material.maps->current_grid_preview;
      packet.authenticate_range(base.mesh,*range,true);
      if(!field)throw std::invalid_argument("The cut paint preview lacks its current field");
      const auto geometry=field->painted->mesh_owner();
      if(packet.geometry()!=geometry||packet.geometry().owner_before(geometry)||
         geometry.owner_before(packet.geometry())||!packet.matches_material(field->material))
        throw std::invalid_argument("The painted cut source changed while its preview was being prepared");
    }
    if(field&&!colored){
      auto actual=original;
      actual.painted=field->painted->snapshot();actual.material=field->material;
      actual.material_bindings=field->material_bindings;actual.appearance=field->appearance;
      if(auto emission=detail::emission_bake_source(actual,cancelled)){
        material.maps=detail::EmissionExportAccess::preview(*field->painted,field->material,cancelled);
        const bool reversed=range->paint_winding_reversed;
        const auto first=uint32_t(mesh.indices.size()/3),count=uint32_t(range->count/3);
        material.resolved_emission=[emission=std::move(emission),proof,reversed,first,count]
            (uint32_t triangle,std::array<float,3> bary){
          if(triangle<first||triangle-first>=count)
            throw std::invalid_argument("The cut Bake hit missed its emission source range");
          const auto local=triangle-first;
          if(reversed)std::swap(bary[1],bary[2]);
          return emission(proof?proof->logical_corner(size_t(local)*3,false)/3:local,bary);
        };
      }
    }
    if(render_only&&!material.resolved_emission)material.maps=field->painted->composite(field->material,cancelled);
    if(range->material.alpha==Material::AlphaMode::Automatic&&!source->materials.empty()&&
       bool(material.maps&&material.maps->transparent)!=
           bool(source->materials.front().maps&&source->materials.front().maps->transparent))
      throw std::invalid_argument("Cut texture sets require a shared transparency mode");
    const auto material_index=uint32_t(source->materials.size());
    source->materials.push_back(std::move(material));
    if(ranges.size()>1)
      source->triangle_materials.insert(source->triangle_materials.end(),range->count/3,material_index);
    for(size_t k=range->first;k<range->first+range->count;++k){
      if((k&255)==0&&cancelled&&cancelled())throw std::runtime_error("Plane cutting cancelled");
      const auto vertex=base.mesh.indices.at(k);
      mesh.indices.push_back(uint32_t(mesh.positions.size()));
      mesh.positions.push_back(base.mesh.positions.at(vertex));
      mesh.normals.push_back(base.mesh.normals.at(vertex));
      if(!base.mesh.uv.empty())mesh.uv.push_back(base.mesh.uv.at(vertex));
      if(!base.source_colors.empty())source->colors.push_back(base.source_colors.at(vertex));
    }
  }
  source->mesh.validate();return source;
}
std::shared_ptr<const MeshSnapshot> preview_snapshot(const MeshSnapshot &base,const CutPreview &preview,
                                                    uint64_t session,uint64_t request,uint64_t object){
  auto result=std::make_shared<MeshSnapshot>(base);result->cut_session=session;result->cut_request=request;
  result->clipped_object=object;result->clip_plane=preview.plane;
  size_t first=result->mesh.indices.size(),offset=result->mesh.positions.size();auto &cap=preview.cap_mesh;
  if(!cap.indices.empty()){
    // The cap changes packed geometry independently of the source scene key.
    // Own a distinct immutable identity so both eyes reuse this preview, while
    // a later plane/cap request cannot retain the source or an earlier cap VBO.
    result->geometry_identity=std::make_shared<const uint8_t>(0);
    result->mesh.positions.insert(result->mesh.positions.end(),cap.positions.begin(),cap.positions.end());
    result->mesh.normals.insert(result->mesh.normals.end(),cap.normals.begin(),cap.normals.end());
    for(size_t n=0;n<cap.positions.size();++n){result->mesh.uv.push_back(cap.uv.empty()?std::array<float,2>{}:cap.uv[n]);
      if(!result->tangents.empty())result->tangents.push_back({1,0,0,1});
      // Cap ranges use their own generic material, but shared vertex streams
      // still have one entry per packed vertex. Padding is not frame authority.
      if(!result->source_normals.empty())result->source_normals.push_back(cap.normals[n]);
      if(!result->canonical_normals.empty())result->canonical_normals.push_back(cap.normals[n]);
      if(!result->source_tangents.empty())result->source_tangents.push_back({1,0,0,1});
      if(!result->source_colors.empty())result->source_colors.push_back({1,1,1,1});
      if(!result->selected_weights.empty())result->selected_weights.push_back(-1);
      if(!result->sculpt_masks.empty())result->sculpt_masks.push_back(-1);}
    for(auto vertex:cap.indices)result->mesh.indices.push_back(uint32_t(offset+vertex));
    result->ranges.push_back({UINT64_MAX,first,cap.indices.size(),preview.settings.cap_material,{}, {},offset});
  }
  return result;
}
}
// The token is private to the actual publish_cut boundary. It authenticates
// output identities/owners, never grants structural authority to edit_scene.
void Document::validate_cut_handoff(const Scene &before,const Scene &after,const CutHandoff &permit) const {
  const auto count=permit.cap?2u:1u;
  if(!permit.sealed||!permit.source||!permit.shell||!permit.group||
     before.active().id!=permit.source||after.active().id!=permit.shell||
     after.objects().size()!=before.objects().size()+count||after.groups().size()!=before.groups().size()+1)
    throw std::logic_error("Cut handoff has incomplete structural authority");
  // The generated prefix is append-only: every pre-existing ID and owner is
  // unchanged, including the hidden source's complete original authoring data.
  for(size_t i=0;i<before.objects().size();++i){
    const auto &a=before.objects()[i];const auto &b=after.objects()[i];
    if(a.id!=b.id)throw std::logic_error("Cut handoff changed a protected object ID");
    if(a.id==permit.source){auto hidden=a;hidden.visible=false;
      if(!detail::same_object_authority(hidden,b))throw std::logic_error("Cut handoff changed its retained original");
    }else if(!detail::same_object_authority(a,b))throw std::logic_error("Cut handoff changed a read-only ghost");
  }
  for(size_t i=0;i<before.groups().size();++i){
    const auto &a=before.groups()[i];const auto &b=after.groups()[i];
    if(a.id!=b.id||a.parent!=b.parent||a.name!=b.name||a.humanoid!=b.humanoid||a.source_placement!=b.source_placement||a.affine_edit!=b.affine_edit||!detail::same_transform(a.transform,b.transform))
      throw std::logic_error("Cut handoff changed a protected group");
  }
  if(after.objects()[before.objects().size()].id!=permit.shell||
     (permit.cap&&after.objects().back().id!=permit.cap)||after.groups().back().id!=permit.group)
    throw std::logic_error("Cut handoff did not append its authenticated outputs");
  for(auto id:{permit.shell,permit.cap})if(id){const auto &o=after.object(id);
    if(o.group!=permit.group||!o.visible||o.locked||!o.mesh_active||!o.painted)
      throw std::logic_error("Cut handoff output is not an editable generated surface");}
  detail::require_isolated_scene(*permit.sealed,after,0);
}
void Document::drain_asset_shutdown() noexcept {
  try {
    std::shared_ptr<AssetWork> token;
    {std::lock_guard lock(model_mutex_);
      auto work=asset_work_.load();
      if(work&&((state_.cut&&state_.cut->committing)||work->save_requested.load()))token=std::move(work);}
    if(!token)return;
    std::unique_lock lock(file_mutex_);
    file_changed_.wait(lock,[&]{return token->done.load();});
  }catch(...) { /* Native synchronization failure cannot escape destruction. */ }
}
void Document::begin_cut(){std::lock_guard lock(model_mutex_);finish_locked();begin_cut_locked();}
bool Document::cut_source_supported_locked(const SculptObject &object) const {
  return detail::cut_color_supported(object) && scene_.objects().size() <= 254 && scene_.groups().size() < 128 &&
      (object.mesh_active || !object.volume->voxels().empty());
}
void Document::begin_cut_locked(bool from_tray){
  const auto &o=scene_.active();
  if(state_.shape_sculpt)
    throw std::logic_error("Finish selected-key sculpt mode before plane cutting");
  detail::require_cut_color_supported(o);
  if(state_.cut||state_.retopology||state_.asset_busy||state_.recovery_busy||control_before_||action_active_locked()||
     !object_editable_locked(o.id)||(!o.mesh_active&&o.volume->voxels().empty())||scene_.objects().size()>254||scene_.groups().size()>=128)
    throw std::logic_error("Finish the current action; show and unlock a source with room for cut outputs");
  cut_settings_.validate();
  auto view=std::make_shared<CutView>();
  view->history = std::make_shared<const TopologyHistory>(TopologyHistory{{initial_cut_label}, 0});
  view->checkpoints = std::make_shared<const std::vector<CutSettings>>(1, cut_settings_);
  cut_base_.reset();cut_bake_source_.reset();
  view->session=++cut_session_;view->request=++cut_request_;
  view->settings=cut_settings_;state_.cut=view;state_.weights.enabled=false;state_.error.clear();state_.message.clear();
  if (from_tray) {
    using namespace spatial_workspace;
    auto &tray = *state_.workspace;
    tray.topology_return_to_nodes = tray.page == Page::Nodes;
    tray.draft = {Draft::Cut, view->session};
    tray.page = Page::Functions;
  }
  publish_locked(true);
  cut_source_={state_.generation,state_.revision,o.id,state_.edit_authority};
  {std::lock_guard lock(cut_mutex_);cut_job_=CutJob{view->session,view->request,cut_source_,cut_settings_};}
  cut_changed_.notify_all();
}
void Document::edit_cut(CutSettings settings){std::lock_guard lock(model_mutex_);edit_cut_locked(std::move(settings));publish_locked();}
void Document::edit_cut_locked(CutSettings settings, std::string_view label) {
  settings.validate();if(!state_.cut||state_.cut->committing)throw std::logic_error("Open an editable plane-cut workspace");
  if(same(settings,cut_settings_))return;
  auto view = std::make_shared<CutView>(*state_.cut);
  if (!label.empty()) append_cut_checkpoint(*view, settings, label);
  queue_cut_preview_locked(std::move(settings), std::move(view));
}

void Document::queue_cut_preview_locked(CutSettings settings, std::shared_ptr<CutView> view) {
  if (same(settings, cut_settings_)) {
    state_.cut = std::move(view);
    return;
  }
  view->settings = settings;
  CutJob job{view->session, 0, cut_source_, settings};
  std::lock_guard lock(cut_mutex_);
  job.request = view->request = ++cut_request_;
  view->busy = true;
  view->error.clear();
  cut_settings_ = std::move(settings);
  state_.cut = std::move(view);
  state_.error.clear();
  cut_job_ = std::move(job);
  cut_changed_.notify_all();
}

bool Document::cut_history_locked(bool redo, size_t steps) {
  if (!state_.cut || state_.cut->committing || !steps) return false;
  if (control_before_) {
    if (redo) return false;
    finish_control_locked(false);
    input_.cancel();
    return true;
  }
  const auto current = state_.cut->history->current;
  if (steps > (redo ? state_.cut->history->states.size() - current - 1 : current)) return false;
  const auto target = redo ? current + steps : current - steps;
  auto view = std::make_shared<CutView>(*state_.cut);
  auto settings = view->checkpoints->at(target);
  auto history = std::make_shared<TopologyHistory>(*view->history);
  history->current = target;
  set_cut_history(*view, std::move(history));
  queue_cut_preview_locked(std::move(settings), std::move(view));
  return true;
}
void Document::finish_cut_parameter_locked(bool accept){
  if (state_.cut && accept && !same(cut_settings_, control_cut_settings_)) {
    auto view = std::make_shared<CutView>(*state_.cut);
    const auto parameter = state_.controls.parameter;
    const auto label = parameter == VrParameter::CutOffset ? "Set cut offset" :
        parameter == VrParameter::CutDirection ? "Set cut direction" : "Set cap color";
    append_cut_checkpoint(*view, cut_settings_, label);
    state_.cut = std::move(view);
  } else if (state_.cut && !accept) edit_cut_locked(control_cut_settings_, {});
  control_before_.reset();control_changed_=false;state_.controls={};
}
void Document::cancel_cut_locked(){
  ++cut_session_;++cut_request_;state_.cut.reset();cut_bake_source_.reset();
  {std::lock_guard lock(mesh_mutex_);
    if(cut_base_&&cut_base_->generation==state_.generation&&cut_base_->revision==state_.revision)mesh_.store(cut_base_);
    cut_base_.reset();mesh_changed_.notify_all();}
  {std::lock_guard lock(cut_mutex_);cut_job_.reset();cut_changed_.notify_all();}
}
void Document::end_cut(bool accept){
  std::lock_guard lock(model_mutex_);end_cut_locked(accept);
  // The accepted queue transaction already publishes its exact endpoint. A
  // second fallible publication must not report failure after admission.
  if(!accept||!state_.cut||!state_.cut->committing)publish_locked();
}
void Document::end_cut_locked(bool accept){
  if(!state_.cut)return;
  if(state_.cut->committing){
    if(!accept&&state_.asset_busy){cancel_asset_work_locked();return;}
    throw std::logic_error("Cancel background work or wait for the accepted cut");
  }
  if(!accept){
    finish_control_locked(false);
    finish_topology_tray_locked(spatial_workspace_draft_locked(), cut_source_.object);
    cancel_cut_locked();input_.cancel();desktop_=false;state_.error.clear();return;
  }
  if(control_before_||state_.cut->busy)throw std::logic_error("Finish plane controls and wait for the cut preview");
  auto preview=state_.cut->preview;
  if(!preview||state_.cut->preview_request!=state_.cut->request)throw std::logic_error("Choose a valid cutting plane before Apply");
  if(!preview->changed){
    finish_topology_tray_locked(spatial_workspace_draft_locked(), cut_source_.object);
    cancel_cut_locked();input_.cancel();return;
  }
  auto source=cut_bake_source_;if(!source)throw std::logic_error("Cut source is unavailable");
  auto view=std::make_shared<CutView>(*state_.cut);view->committing=true;
  auto report=std::make_shared<std::string>();auto work=std::make_shared<AssetWork>();
  work->scene_edit = spatial_workspace::Edit::PlaneCut;
  auto handoff=std::make_shared<CutHandoff>();handoff->source=scene_.active().id;
  handoff->draft=state_.cut;handoff->accepting=view;
  if(state_.held_object==handoff->source)handoff->held_source=handoff->source;
  const bool mounted = state_.workspace && state_.workspace->draft ==
      spatial_workspace::DraftContext{spatial_workspace::Draft::Cut, view->session};
  queue_scene_operation_locked("Apply plane cut",[preview,source,report,work,handoff,mounted](Scene &scene,const auto &cancelled){
    auto result=publish_cut(scene,*preview,*source,512,cancelled,[work](float p){work->progress.store(p);});
    if(!result.changed||!result.shell)throw std::logic_error("Accepted cut did not create its shell");
    handoff->shell=result.shell;handoff->cap=result.cap;handoff->group=scene.object(result.shell).group;
    if (mounted) work->selection_after.emplace(1, result.shell);
    handoff->sealed=std::make_shared<const Scene>(scene.snapshot());
    *report=std::to_string(result.projected)+" mapped texels; source retained";
  },cut_source_,report,work,{}, {},0,view->session,handoff);
}
void Document::begin_cut_parameter(VrParameter parameter){
  std::lock_guard lock(model_mutex_);control_event_locked({VrControlEventType::Begin,parameter});desktop_=true;publish_locked();
}
void Document::edit_cut_parameter(int component,float normalized){
  std::lock_guard lock(model_mutex_);control_event_locked({VrControlEventType::Absolute,state_.controls.parameter,component,normalized});publish_locked();
}
void Document::end_cut_parameter(bool accept){
  std::lock_guard lock(model_mutex_);finish_control_locked(accept);desktop_=false;input_.cancel();publish_locked();
}
void Document::cut_from_hand_locked(uint32_t owner){
  if(!state_.cut)throw std::logic_error("Start a cut first");
  if (!owner) owner = input_.command_device();
  auto hand=owner==1?state_.hands[0].tracked:owner==2?state_.hands[1].tracked:
      state_.hands[1].tracked.valid?state_.hands[1].tracked:state_.hands[0].tracked;
  if(!hand.valid)throw std::logic_error("A tracked hand is required to position the plane");
  auto p=world_to_model(state_.canvas,{hand.grip.position.x,hand.grip.position.y,hand.grip.position.z});
  auto n=ob::rotate(ob::conjugate(state_.canvas.orientation),ob::rotate(hand.grip.orientation,{0,0,1}));
  Vec3 normal=normalized({n.x,n.y,n.z});auto settings=cut_settings_;
  constexpr float degrees=180/3.14159265358979323846f;
  settings.yaw=std::atan2(normal.z,normal.x)*degrees;settings.pitch=std::asin(std::clamp(normal.y,-1.f,1.f))*degrees;
  settings.offset_mm=dot(normal,p-state_.cut->center)*1000;
  edit_cut_locked(std::move(settings), "Place with hand");
}
bool Document::wait_cut(std::chrono::milliseconds timeout) const {
  std::unique_lock lock(cut_mutex_);return cut_changed_.wait_for(lock,timeout,[&]{
    auto view=published_.load()->cut;return stopping_.load()||!view||(!view->busy&&!view->committing);
  });
}
void Document::cut_loop(){
  uint64_t session=0;std::shared_ptr<const MeshSnapshot> base;std::shared_ptr<const BakeSource> source;
  for(;;){
    CutJob job;
    {std::unique_lock lock(cut_mutex_);cut_changed_.wait(lock,[&]{return stopping_.load()||cut_job_||(base&&session!=cut_session_.load());});
      if(stopping_)return;
      if(base&&session!=cut_session_.load()){lock.unlock();base.reset();source.reset();session=0;continue;}
      job=std::move(*cut_job_);cut_job_.reset();}
    auto cancelled=[this,session=job.session,expected=job.expected]{
      const auto state=published_.load();
      return stopping_.load()||cut_session_.load()!=session||state->generation!=expected.generation||
          state->revision!=expected.revision||state->active_object!=expected.object;
    };
    try{
      if(cancelled())continue;
      if(!base||session!=job.session){
        {std::unique_lock lock(mesh_mutex_);mesh_changed_.wait(lock,[&]{auto m=mesh_.load();return cancelled()||
          (m->generation==job.expected.generation&&m->revision==job.expected.revision&&!m->cut_session)||!published_.load()->error.empty();});
          if(cancelled())continue;
          base=mesh_.load();}
        if(base->generation!=job.expected.generation||base->revision!=job.expected.revision)throw std::runtime_error("Cut source mesh failed to prepare");
        std::shared_ptr<const Scene> source_scene;
        {std::lock_guard lock(model_mutex_);if(cancelled())continue;source_scene=native_source_scene_;}
        if(!source_scene)throw std::runtime_error("Cut source scene failed to prepare");
        source=source_mesh(*base,source_scene->object(job.expected.object),cancelled);
        session=job.session;auto [center,radius]=cut_bounds(source->mesh);
        std::lock_guard lock(model_mutex_);if(cancelled()||!state_.cut)continue;
        cut_base_=base;cut_bake_source_=source;auto view=std::make_shared<CutView>(*state_.cut);
        view->center=center;view->radius=radius;view->ready=true;view->offset_limit_mm=std::min(100'000.f,std::max(1.f,radius*1000));state_.cut=view;publish_locked();
      }
      const auto preview_cancelled = [&] { return cancelled() || job.request != cut_request_.load(); };
      if (preview_cancelled()) continue;
      auto preview=std::make_shared<const CutPreview>(preview_cut(source->mesh,job.settings,preview_cancelled));
      auto snapshot=preview_snapshot(*base,*preview,job.session,job.request,job.expected.object);
      std::lock_guard lock(model_mutex_);if(preview_cancelled()||!state_.cut)continue;
      auto view=std::make_shared<CutView>(*state_.cut);view->preview=preview;view->preview_request=job.request;
      view->busy=false;view->error.clear();state_.error.clear();
      state_.cut=view;{std::lock_guard mesh_lock(mesh_mutex_);mesh_.store(snapshot);mesh_changed_.notify_all();}publish_locked();
    }catch(const std::exception &e){
      std::lock_guard lock(model_mutex_);if(cancelled()||!state_.cut||job.request!=cut_request_.load())continue;
      auto view=std::make_shared<CutView>(*state_.cut);view->busy=false;view->error=e.what();state_.cut=view;state_.error=e.what();publish_locked();
    }
    cut_changed_.notify_all();
  }
}
} // namespace dome
