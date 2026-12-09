// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm-spring-data.hpp"
#include "vrm1-spring-edit.hpp"
#include "vrm1-constraint-edit.hpp"
#include "vrm1-constraint-preview.hpp"
#include "affine-matrix.hpp"
#include "vrm1-look-at.hpp"
#include "vrm1-view-edit.hpp"
#include "emission-export.hpp"
#include "vrm1-export.hpp"
#include "dome/material-bindings.hpp"
#include "normal-frame-export.hpp"
#include "vrm-painted.hpp"
#include "vrm-source-graph.hpp"
#include "vrm1-metadata.hpp"
#include "vrm-meta-edit.hpp"
#include "vrm1-authoring.hpp"
#include "vrm1-normal-export.hpp"
#include "native-authoring-attach.hpp"
#include "texture-set-surface.hpp"
#include "source-rigid-pose.hpp"
#include "mtoon-role-sampling.hpp"
#include "emission-authority.hpp"
#include "raw-source-canonical.hpp"
#include "source-extra-uv-authority.hpp"
#include "source-paint-export.hpp"
#include "current-colors.hpp"
#include <set>
#include <bit>
namespace dome::detail {
namespace {
using J = nlohmann::json;
void require(bool value, const char *message) {
  if (!value)
    throw std::invalid_argument(std::string("VRM1 export: ") + message);
}
void stop(const VrmExportOptions &o) {
  if (o.cancelled && o.cancelled())
    throw std::runtime_error("VRM1 export cancelled");
}
double physics_model_scale(std::span<const SceneGroup> prefix) {
  AffineTransform placement;
  for (const auto &group : prefix)
    placement = placement * group_local_matrix(group);
  require(placement.orientation() == AffineOrientation::Preserving,
          "reflected native physics placement needs an exact handedness adapter");
  const auto &m = placement.matrix();
  const double scale = std::hypot(m[0], m[1], m[2]);
  for (size_t a = 0; a < 3; ++a)
    for (size_t b = a; b < 3; ++b) {
      double dot = 0;
      for (size_t k = 0; k < 3; ++k)
        dot += (m[a * 4 + k] / scale) * (m[b * 4 + k] / scale);
      require(std::abs(dot - double(a == b)) < 1e-6,
              "native physics placement must have uniform positive scale without shear");
    }
  return std::abs(scale - 1) < 1e-6 ? 1 : scale;
}

void prepare_runtime_transform(VrmSourceGraph &graph, size_t node) {
  const auto &original = graph.model->asset->nodes.at(node);
  const auto &local = graph.current_local.at(node);
  if (local == original.local || graph.runtime_trs.contains(node)) return;
  // Keep the pivot on the original node and match the signed axes used by native preview.
  require(gltf_trs_matrix(local), "fitted VRM runtime frames must be glTF TRS");
  auto reference = vrm1_node_reference(original, local);
  reference.rotation = reference.rotation.unit();
  const auto reconstructed = reference.rotation.matrix();
  const float scales[]{reference.scale.x, reference.scale.y, reference.scale.z};
  for (size_t column = 0; column < 3; ++column)
    for (size_t row = 0; row < 3; ++row)
      require(std::abs(local[column * 4 + row] - reconstructed[column * 4 + row] * scales[column]) <=
                  2e-6f * std::abs(scales[column]),
              "fitted VRM runtime TRS cannot reproduce the native frame");
  graph.runtime_trs.emplace(node, reference);
}

void prepare_physics_rest(VrmSourceGraph &graph, const VrmExportOptions &options) {
  const auto &instance = graph.prefix.back();
  const auto springs = effective_vrm_springs(instance, graph.model);
  const auto constraints = effective_vrm1_constraints(instance, graph.model);
  std::vector<bool> visited(graph.parents.size());
  auto visit = [&](size_t node) {
    for (int id = int(node); id >= 0 && !visited.at(size_t(id));
         id = graph.parents.at(size_t(id))) {
      stop(options);
      visited[size_t(id)] = true;
      require(graph.current_local.at(size_t(id)) == graph.rest_local.at(size_t(id)),
              "fitted spring/constraint nodes must be in their rest pose. Use Reset Pose before export");
      prepare_runtime_transform(graph, size_t(id));
    }
  };
  for (const auto &constraint : constraints) {
    visit(constraint.destination);
    visit(constraint.source);
  }
  if (!springs) return;
  for (const auto &collider : springs->colliders) visit(collider.node);
  std::vector<AffineVector> endpoints;
  if (instance.vrm_springs) {
    for (const auto &[parent, translation] : instance.vrm_springs->endpoints) {
      visit(parent);
      endpoints.push_back(AffineTransform(graph.rest_world.at(parent)).point(
          {translation[0], translation[1], translation[2]}));
    }
  }
  for (const auto &chain : springs->chains) {
    if (chain.center) visit(*chain.center);
    for (const auto &segment : chain.segments) {
      stop(options);
      visit(segment.head.node);
      const auto tail = segment.tail.value();
      AffineVector tail_position;
      if (tail < graph.parents.size()) {
        visit(tail);
        tail_position = AffineTransform(graph.rest_world.at(tail)).point({});
      } else {
        tail_position = endpoints.at(tail - graph.parents.size());
      }
      const auto head_position = AffineTransform(graph.rest_world.at(segment.head.node)).point({});
      require(std::hypot(tail_position[0] - head_position[0], tail_position[1] - head_position[1],
                         tail_position[2] - head_position[2]) > 0,
              "fitted spring segment has zero rest length");
    }
  }
}

std::optional<AffineVector> prepare_look_at_rest(VrmSourceGraph &graph, const J &source,
                                               const VrmExportOptions &options) {
  if (!source.contains("lookAt")) return {};
  const auto &old_bones = source.at("humanoid").at("humanBones");
  const auto &bones = graph.humanoid.at("humanBones");
  if (!graph.fitted_rest && bones == old_bones) return {};
  const auto &look = source.at("lookAt");
  const auto &nodes = graph.model->asset->nodes;
  const auto old_head = old_bones.at("head").at("node").get<size_t>();
  const auto head = bones.at("head").at("node").get<size_t>();
  const auto same_axes = [](const RigMatrix &a, const RigMatrix &b) {
    return std::equal(a.begin(), a.begin() + 12, b.begin());
  };
  bool fitted_axes = old_head != head;
  std::vector<bool> visited(nodes.size());
  std::vector<size_t> ancestry;
  for (const char *role : {"head", "leftEye", "rightEye"}) {
    if (!bones.contains(role) || (std::string_view(role) != "head" && look.value("type", "bone") == "expression")) continue;
    const auto node = bones.at(role).at("node").get<int>();
    fitted_axes |= !old_bones.contains(role) || old_bones.at(role).at("node") != node;
    for (int id = node; id >= 0 && !visited.at(size_t(id)); id = graph.parents.at(size_t(id))) {
      stop(options);
      visited[size_t(id)] = true;
      ancestry.push_back(size_t(id));
      fitted_axes |= graph.parents.at(size_t(id)) != nodes.at(size_t(id)).parent ||
                     !same_axes(graph.rest_local.at(size_t(id)), nodes.at(size_t(id)).local);
    }
  }
  if (fitted_axes) {
    for (const auto node : ancestry) {
      stop(options);
      // VRM readers measure rotations relative to the exported neutral axes.
      require(same_axes(graph.current_local.at(node), graph.rest_local.at(node)),
              "fitted look-at axes have a separate pose. Use Reset Pose before export");
      prepare_runtime_transform(graph, node);
    }
  }
  return vrm1_look_at_offset(nodes.at(old_head).world, graph.rest_world.at(head), look);
}

void convert_physics_units(J &extensions, double scale, const VrmExportOptions &options) {
  auto multiply = [scale](J &value) { value = value.get<double>() * scale; };
  auto &avatar = extensions.at("VRMC_vrm");
  if (avatar.contains("lookAt") && avatar.at("lookAt").contains("offsetFromHeadBone"))
    for (auto &value : avatar.at("lookAt").at("offsetFromHeadBone")) multiply(value);
  if (!extensions.contains("VRMC_springBone")) return;
  auto &spring = extensions.at("VRMC_springBone");
  if (spring.contains("colliders"))
    for (auto &collider : spring.at("colliders")) {
      stop(options);
      auto &shape = collider.at("shape");
      auto &data = shape.at(shape.contains("sphere") ? "sphere" : "capsule");
      multiply(data.at("radius"));
      for (auto &value : data.at("offset")) multiply(value);
      if (data.contains("tail"))
        for (auto &value : data.at("tail")) multiply(value);
    }
  if (spring.contains("springs"))
    for (auto &chain : spring.at("springs")) {
      auto &joints = chain.at("joints");
      for (size_t i = 0; i < joints.size(); ++i) {
        stop(options);
        auto &joint = joints.at(i);
        // The last joint supplies the endpoint. Other joints may use the
        // specification's implicit stiffness of 1 in the original model.
        if (i + 1 < joints.size() && !joint.contains("stiffness")) joint["stiffness"] = 1.;
        for (const char *name : {"stiffness", "hitRadius", "gravityPower"})
          if (joint.contains(name)) multiply(joint.at(name));
      }
    }
}

bool painted(const Image &image) {
  for (size_t p = 0; p < image.rgba.size(); p += 4)
    if (image.rgba[p])
      return true;
  return false;
}
bool can_blend_emission_layer(const ObjectSurface &object,
    const J &material,const std::optional<PreparedVrm1Uv> &uv,const VrmExportOptions &options){
  const auto &binding=*object.material_bindings;
  const auto &parameters=binding.material.parameters;
  if(material.value("alphaMode",std::string("OPAQUE"))!="OPAQUE"||
     parameters.outline!=MToonOutline::None||parameters.scroll!=std::array<float,2>{}||
     parameters.rotation_speed!=0||(uv&&std::ranges::any_of(uv->invariant,std::identity{})))
    return false;
  // A core glTF renderer multiplies the new alpha by COLOR_0.a. In the
  // opaque original that channel has no visibility effect.
  const auto colors=current_vertex_colors(object,options.cancelled);
  for(size_t i=0;i<colors.size();++i){
    if((i&4095)==0)stop(options);
    if(colors[i][3]!=1)return false;
  }
  return true;
}
} // namespace

std::optional<Vrm1SourcePaint> vrm1_source_paint(const SculptObject &object,const std::function<bool()> &cancelled) {
  const auto &appearance=object.appearance;
  const auto &binding=object.material_bindings;
  const auto &paint=object.painted;
  if(!object.mesh_active||!paint||object.texture_sets||!appearance||!appearance->asset||
     appearance->asset->avatar_version!=ImportedAvatarVersion::Vrm1||
     appearance->source_material<0||!binding||binding->physical_emission||
     binding->sampling_reparameterized||binding->animation_frozen||binding->normal_preparation||
     binding->color_preparation||binding->key_derivation||paint->baked()||paint->color_projection()||
     paint->normal_projection()||paint->paint_sampling_domain()||paint->in_stroke()||object.polygon)
    return std::nullopt;
  const auto &material=appearance->asset->materials.at(size_t(appearance->material));
  auto native=material.emissive;
  for(auto &channel:native)channel*=material.emissive_strength;
  if((!hdr_emission(native)&&!paint->has_physical_emission())||
     native!=object.material.emissive||native!=binding->native_reference.emission)
    return std::nullopt;
  const auto source=paint->source_sampling_prepared()?paint->source_sampling_original():paint;
  if(!source||!source->source_maps()||source->surface_diagnostics().policy!=PaintUvPolicy::SourceAuthored||
     (paint->source_sampling_prepared()&&!paint->valid_source_sampling_attachment()))
    return std::nullopt;
  Vrm1SourcePaint result;
  for(const auto &layer:paint->layers()){
    if(cancelled&&cancelled())throw std::runtime_error("VRM1 source emission validation cancelled");
    if(!layer.visible||layer.opacity==0)continue;
    const auto contributes=[](const auto &tiles){return std::ranges::any_of(tiles,[](const auto &tile){return bool(tile);});};
    if(contributes(layer.pbr_tiles))return std::nullopt;
    result.emission|=contributes(layer.emission_tiles);
    for(const auto &tile:layer.tiles)if(tile){
      if(cancelled&&cancelled())throw std::runtime_error("VRM1 paint contribution check cancelled");
      for(const auto &pixel:tile->pixels)if(pixel.data[13]){
        result.color|=pixel.data[9]!=0;
        result.orm|=pixel.data[10]!=0||pixel.data[11]!=0;
        result.metallic|=pixel.data[10]!=0;
        result.emission|=pixel.data[12]!=0;
      }
    }
  }
  if((result.emission||result.orm||result.color)&&(!paint->source_sampling_prepared()||!binding->has_mtoon||
      binding->material.version()!=MToonVersion::V1||object.material.unlit))
    return std::nullopt;
  return result;
}

void prepare_vrm1_source_emission_view(const SculptObject &owner,ObjectSurface &surface,
                                      const std::function<bool()> &cancelled) {
  if(!vrm1_source_paint(owner,cancelled)||surface.id!=owner.id||
     !surface.textures||!surface.textures->source_only||
     surface.textures->source_maps!=owner.painted->source_maps())
    throw std::invalid_argument("VRM1 HDR view needs its unmodified source and original image sampling");
  if(owner.painted->source_sampling_prepared()){
    source_paint_export(*owner.painted,surface,cancelled,SourcePaintExport::AuthoredRoles);
  }else if(surface.textures->overlay){
    require(surface.textures->overlay->empty(),"VRM1 raw HDR view still has paint contributions");
    auto view=std::make_shared<TextureMaps>(*surface.textures);
    view->overlay.reset();
    surface.textures=std::move(view);
  }
}

Vrm1SourceEmission Vrm1SourceEmission::authenticate(const SculptObject &owner,const ObjectSurface &surface,
                                                    std::optional<PreparedVrm1Uv> uv,
                                                    std::span<const std::array<float,3>> emission_targets,
                                                    const std::function<bool()> &cancelled) {
  constexpr auto message="HDR material requires unchanged original VRM1 emission authority";
  const auto mode=vrm1_source_paint(owner,cancelled);
  require(bool(mode)&&surface.id==owner.id&&
          surface.appearance==owner.appearance&&surface.material_bindings==owner.material_bindings&&
          surface.material.emissive==owner.material.emissive&&surface.textures&&surface.textures->source_only&&
          !surface.textures->overlay&&surface.textures->source_maps,message);
  const auto &appearance=*surface.appearance;
  const auto &primitive=imported_sampling_primitive(appearance,cancelled);
  require(primitive.material==uint32_t(appearance.material)&&appearance.source_material==appearance.material-1,message);
  const auto &material=appearance.asset->materials.at(primitive.material);
  RawSourceCanonical canonical(appearance,cancelled);
  const auto *original=canonical.material();
  require(original,message);
  std::array<float,3> factors;
  std::copy_n(original->emissive_factor,3,factors.begin());
  const float strength=original->has_emissive_strength?original->emissive_strength.emissive_strength:1.f;
  require(factors==material.emissive&&strength==material.emissive_strength,message);
  canonical.role(original->emissive_texture,material.emissive_texture,material.emissive_texcoord,material.emissive_transform);
  const auto &binding=*surface.material_bindings;
  const auto &parameters=binding.material.parameters;
  const auto &typed=binding.material.textures[size_t(MToonSlot::Emission)];
  const auto &slot=surface.textures->source_maps->emission;
  const ImportedTextureTransform typed_transform{true,typed.offset,typed.scale,typed.rotation,typed.transform_texcoord};
  if(binding.has_mtoon){
    const auto &role=binding.roles[size_t(MToonSlot::Emission)];
    require(binding.material.version()==MToonVersion::V1&&typed.index==material.emissive_texture&&
            std::array{parameters.emission.x,parameters.emission.y,parameters.emission.z}==factors&&
            parameters.emission_strength==material.emissive_strength&&role.image==slot.image&&
            role.wrap_s==slot.wrap_s&&role.wrap_t==slot.wrap_t&&role.min_filter==slot.min_filter&&role.mag_filter==slot.mag_filter,
            message);
  }
  require(bool(slot.image)==(material.emissive_texture>=0),message);
  if(slot.image){
    const auto &texture=appearance.asset->textures.at(size_t(material.emissive_texture));
    const auto coordinate=imported_texture_coordinate(material.emissive_texcoord,material.emissive_transform);
    const auto transform=imported_texture_matrix(material.emissive_transform);
    require(slot.image==appearance.decoded_images->at(size_t(texture.image))&&slot.wrap_s==texture.wrap_s&&
            slot.wrap_t==texture.wrap_t&&slot.min_filter==texture.min_filter&&slot.mag_filter==texture.mag_filter&&
            slot.texcoord==coordinate&&slot.uv_transform==transform,message);
    if(binding.has_mtoon)
      require(imported_texture_coordinate(int(typed.texcoord),typed_transform)==coordinate&&
              imported_texture_matrix(typed_transform)==transform,message);
    const auto *uv=imported_uv_set(primitive,coordinate);
    require(uv&&uv->size()==primitive.mesh.positions.size(),message);
    canonical.coordinates(coordinate,*uv);
    const auto current=source_texture_coordinates(surface.mesh,*surface.textures->source_maps,coordinate);
    require(current.size()==appearance.source_vertices.size(),message);
    for(size_t vertex=0;vertex<current.size();++vertex){
      if((vertex&1023)==0&&cancelled&&cancelled())throw std::runtime_error("VRM1 emission coordinate validation cancelled");
      require(current[vertex]==uv->at(appearance.source_vertices[vertex]),message);
    }
  }
  const auto authenticate_role=[&](const PaintSourceTexture &source,const cgltf_texture_view &raw,
      int texture_id,int texcoord,const ImportedTextureTransform &transform){
    canonical.role(raw,texture_id,texcoord,transform);
    require(bool(source.image)==(texture_id>=0),message);
    if(source.image){
      const auto &texture=appearance.asset->textures.at(size_t(texture_id));
      require(source.image==appearance.decoded_images->at(size_t(texture.image))&&source.wrap_s==texture.wrap_s&&
              source.wrap_t==texture.wrap_t&&source.min_filter==texture.min_filter&&source.mag_filter==texture.mag_filter&&
              source.texcoord==imported_texture_coordinate(texcoord,transform)&&
              source.uv_transform==imported_texture_matrix(transform),message);
      const auto *original_uv=imported_uv_set(primitive,source.texcoord);
      require(original_uv&&original_uv->size()==primitive.mesh.positions.size(),message);
      canonical.coordinates(source.texcoord,*original_uv);
      const auto current=source_texture_coordinates(surface.mesh,*surface.textures->source_maps,source.texcoord);
      require(current.size()==appearance.source_vertices.size(),message);
      for(size_t vertex=0;vertex<current.size();++vertex){
        if((vertex&1023)==0&&cancelled&&cancelled())
          throw std::runtime_error("VRM1 painted material coordinate validation cancelled");
        require(current[vertex]==original_uv->at(appearance.source_vertices[vertex]),message);
      }
    }
  };
  const auto &pbr=original->pbr_metallic_roughness;
  if(mode->orm){
    authenticate_role(surface.textures->source_maps->metal_rough,pbr.metallic_roughness_texture,
                      material.metal_rough_texture,material.metal_rough_texcoord,material.metal_rough_transform);
    require(surface.material.metallic==owner.material.metallic&&surface.material.roughness==owner.material.roughness,message);
  }
  if(mode->color){
    const auto &source=surface.textures->source_maps->color;
    const auto &role=binding.roles[size_t(MToonSlot::Base)];
    const auto &slot=binding.material.textures[size_t(MToonSlot::Base)];
    const ImportedTextureTransform transform{true,slot.offset,slot.scale,slot.rotation,slot.transform_texcoord};
    authenticate_role(source,pbr.base_color_texture,material.color_texture,material.color_texcoord,material.color_transform);
    require(slot.index==material.color_texture&&role.image==source.image&&
            surface.material.color==owner.material.color&&owner.material.color==binding.native_reference.color&&
            owner.material.color==parameters.base_color&&owner.material.color==material.color&&
            std::ranges::equal(material.color,pbr.base_color_factor),message);
    if(source.image)
      require(role.wrap_s==source.wrap_s&&role.wrap_t==source.wrap_t&&role.min_filter==source.min_filter&&
              role.mag_filter==source.mag_filter&&mtoon_coordinate(slot,7)==source.texcoord&&
              imported_texture_matrix(transform)==source.uv_transform,message);
  }
  const auto *writable=mode->emission||mode->orm||mode->color?&owner.painted->mesh():nullptr;
  if(writable){
    require(writable->indices==surface.mesh.indices&&writable->positions.size()==surface.mesh.positions.size(),message);
  }else uv.reset();
  const bool stationary=!mode->emission||!uv||painted_vrm1_emission_source_stationary(owner,*uv,emission_targets,cancelled);
  return Vrm1SourceEmission(surface,writable,owner.painted->resolution(),uv,*mode,stationary);
}

static VrmExportReport export_vrm1_impl(const std::vector<ObjectSurface> &objects,
                            const J &authored_file,
                            const std::filesystem::path &path,
                            const VrmExportOptions &options,EmissionExportPrepared *physical,
                            const Vrm1AuthoringCompilation *authoring) {
  stop(options);
  const auto source_part = std::ranges::find_if(objects,
      [](const auto &object) { return bool(object.appearance); });
  require(source_part != objects.end() && source_part->appearance->asset,
          "missing immutable original source");
  const auto &origin = *source_part->appearance;
  const auto &asset = *origin.asset;
  std::optional<J> metadata_overlay;
  const auto spring = vrm_export_spring_edit(*source_part, origin);
  if (spring) {
    metadata_overlay.emplace(authored_file);
    metadata_overlay->at("extensions")["VRMC_springBone"] = *spring->springs->source;
    auto &extensions = (*metadata_overlay)["extensionsUsed"];
    if (std::ranges::find(extensions, "VRMC_springBone") == extensions.end())
      extensions.push_back("VRMC_springBone");
  }
  const auto *instance = vrm_export_source_instance(*source_part, origin);
  if (instance && instance->vrm1_constraints) {
    const auto &edit = *instance->vrm1_constraints;
    require(edit.model->asset == origin.asset && edit.model->original_bytes == origin.original_bytes,
            "constraint edits belong to a different source");
    if (!metadata_overlay) metadata_overlay.emplace(authored_file);
    overlay_vrm1_constraints(*metadata_overlay, edit, options.cancelled);
  }
  if (instance && instance->vrm_view) {
    const auto &edit = *instance->vrm_view;
    require(edit.model->asset == origin.asset && edit.model->original_bytes == origin.original_bytes,
            "first-person and look-at edits belong to a different source");
    if (!metadata_overlay) metadata_overlay.emplace(authored_file);
    overlay_vrm_view(*metadata_overlay, edit);
  }
  const ImportedImage *imported_thumbnail = nullptr;
  if (instance && instance->vrm_meta) {
    const auto &edit = *instance->vrm_meta;
    require(edit.model->asset == origin.asset && edit.model->original_bytes == origin.original_bytes,
            "metadata edits belong to a different source");
    if (!metadata_overlay) metadata_overlay.emplace(authored_file);
    metadata_overlay->at("extensions").at("VRMC_vrm")["meta"] = edit.metadata;
    imported_thumbnail = edit.thumbnail.get();
  }
  if (spring) overlay_vrm_spring_endpoints(*metadata_overlay, *spring);
  const auto &original = metadata_overlay ? *metadata_overlay : authored_file;
  validate_vrm1_metadata(original, options.cancelled, true);
  std::optional<EmissionExportPrepared> editable_bakes;
  if(authoring&&authoring->baked_sources())editable_bakes=*authoring->baked_sources();
  auto *bakes=physical?physical:editable_bakes?&*editable_bakes:nullptr;
  const auto prepared_bake=[&](uint64_t id)->EmissionExportImage *{
    if(!bakes)return nullptr;
    const auto found=std::ranges::find(bakes->images,id,&EmissionExportImage::object);
    return found!=bakes->images.end()&&found->authored_mtoon&&found->prepared_mtoon_color.image?&*found:nullptr;
  };
  require(asset.mode == ImportMode::PreserveGltf,
          "original source is not a preserving capture");
  if (original.contains("animations") && !original.at("animations").empty())
    throw std::invalid_argument(
        "VRM1 export: animation tracks require a separate adapter");
  for (const auto &extension : original.value("extensionsUsed", J::array())) {
    const auto &name = extension.get_ref<const std::string &>();
    require(name == "VRMC_vrm" || name == "VRMC_materials_mtoon" ||
                name == "VRMC_springBone" || name == "VRMC_node_constraint" ||
                name == "KHR_materials_unlit" ||
                name == "KHR_texture_transform" ||
                name == "KHR_materials_emissive_strength",
            "source extension has no typed preserving remapper");
  }
  for (const auto &node : asset.nodes)
    require(node.camera < 0 && node.light < 0,
            "cameras/lights require explicit source-node export");
  require(!original.contains("scenes") || original.at("scenes").size() <= 1,
          "multiple authored scenes need an explicit scene-identity adapter");
  for (const auto &extension : original.at("extensions").items())
    require(extension.key() == "VRMC_vrm" ||
                extension.key() == "VRMC_springBone",
            "root extension has no typed reference remapper");
  for (const auto &node : original.at("nodes"))
    if (node.contains("extensions"))
      for (const auto &extension : node.at("extensions").items())
        require(extension.key() == "VRMC_node_constraint",
                "node extension has no typed reference remapper");
  enum class FixedPaint { Base, Emission, BaseAndEmission };
  constexpr int joint_hdr_queue=-9,joint_color_queue=-8,joint_overlap_queue=-7;
  struct ExpressionLayerIdentity {
    int lower,upper;
    bool forward_uv,shade_alias;
    FixedPaint paint;
    std::array<float,3> shade_divisor;
  };
  std::vector<ExpressionLayerIdentity> expression_layers;
  std::set<int> joint_blend_materials;
  std::map<int,std::array<float,3>> baked_shade_scales;
  std::map<int,const PreparedBaseColor *> baked_base_responses;
  std::set<int> prepared_uv_materials;
  std::map<uint64_t,EmissionExportImage::Expression> baked_emission_expressions;
  struct EmissionTargets { std::array<float,3> low, high;std::vector<std::array<float,3>> targets; };
  std::map<int,EmissionTargets> emission_targets;
  const auto source_emission_targets=[&](int material)->std::span<const std::array<float,3>> {
    const auto entry=emission_targets.find(material);
    return entry==emission_targets.end()?std::span<const std::array<float,3>>{}:
        std::span<const std::array<float,3>>(entry->second.targets);
  };
  struct EmissionResponse {std::array<float,3> initial,factor;std::array<double,3> response;};
  std::map<int,EmissionResponse> source_emission_responses;
  std::map<int,std::optional<Vrm1PaintedColorResponse>> painted_base_materials;
  std::set<int> uv_expression_materials, color_expression_materials;
  std::map<int,std::vector<std::array<float,4>>> base_targets;
  std::vector<Vrm1SourceEmission> retained_emission;
  size_t source_emission_pixels=0;
  size_t additional_base_bytes=0;
  const auto &vrm = original.at("extensions").at("VRMC_vrm");
  if (vrm.contains("expressions"))
    for (const char *table : {"preset", "custom"})
      if (vrm.at("expressions").contains(table))
        for (const auto &expression : vrm.at("expressions").at(table)) {
          if (expression.contains("textureTransformBinds"))
            for (const auto &bind : expression.at("textureTransformBinds"))
              uv_expression_materials.insert(bind.at("material").get<int>());
          if (expression.contains("materialColorBinds"))
            for (const auto &bind : expression.at("materialColorBinds")) {
              const auto material=bind.at("material").get<int>();
              const auto &type=bind.at("type");
              color_expression_materials.insert(material);
              if(type=="color")base_targets[material].push_back(bind.at("targetValue").get<std::array<float,4>>());
              if(type=="emissionColor"){
                // Match the native VRM expression evaluator's FLOAT targets.
                std::array<float,3> rgb;
                for(size_t k=0;k<3;++k)rgb[k]=bind.at("targetValue").at(k).get<float>();
                auto [entry,inserted]=emission_targets.try_emplace(material,EmissionTargets{rgb,rgb,{}});
                entry->second.targets.push_back(rgb);
                if(!inserted)for(size_t k=0;k<3;++k){
                  entry->second.low[k]=std::min(entry->second.low[k],rgb[k]);
                  entry->second.high[k]=std::max(entry->second.high[k],rgb[k]);
                }
              }
            }
        }
  for (const auto &object : objects) {
    stop(options);
    if (native_vrm_texture_set_accessory(object)) {
      const bool linked = object.deformation && !object.deformation->source_skin_joints.empty();
      require((linked || (rigid_accessory_deformation(object.deformation) && !object.rig_source)) && !object.source_dormant,
              "texture-set accessory needs a current rigid or original-skin-linked native VRM1 mesh");
      require(std::ranges::none_of(object.texture_set_surface->fields(),
                  [](const auto &field) { return bool(field.appearance); }),
              "texture-set accessory cannot borrow retained source material identities");
      continue;
    }
    require(object.appearance && object.appearance->asset == origin.asset &&
                object.appearance->original_bytes == origin.original_bytes,
            "parts do not share one immutable original model");
    require(!object.source_dormant, "original source is dormant");
    const auto &appearance = *object.appearance;
    const auto source_material=appearance.source_material;
    const bool hdr_object=bakes&&std::ranges::any_of(bakes->images,[&](const auto &image){return image.object==object.id;});
    const auto *scene=authoring?&authoring->capture().scene():
        physical&&options.emission?options.emission->scene.get():nullptr;
    const auto *captured=scene?&scene->object(object.id):nullptr;
    if(hdr_emission(object.material.emissive)||(object.material_bindings&&physical_emission(*object.material_bindings))||
       (!hdr_object&&captured&&captured->painted&&captured->painted->has_physical_emission())){
      require(scene,"physical emission requires its owning VRM1 export adapter");
      const auto &owner=*captured;
      const auto uv=uv_expression_materials.contains(appearance.source_material)?
          prepared_vrm1_uv(original,appearance.source_material,options.cancelled):std::nullopt;
      auto proof=Vrm1SourceEmission::authenticate(owner,object,uv,
          source_emission_targets(appearance.source_material),options.cancelled);
      if(proof.writable_mesh()){
        const size_t pixels=size_t(proof.resolution())*proof.resolution()*
            (size_t(proof.paint().emission)+size_t(proof.paint().orm)+2*size_t(proof.paint().color));
        require(pixels<=emission_stream_pixels-source_emission_pixels,"painted HDR exceeds aggregate atlas limits");
        source_emission_pixels+=pixels;
      }
      retained_emission.push_back(proof);
    }
    auto *prepared=prepared_bake(object.id);
    if(prepared&&uv_expression_materials.contains(source_material)){
      const auto &scene=physical?*options.emission->scene:authoring->capture().scene();
      prepared->prepared_uv=prepared_vrm1_uv(original,source_material,options.cancelled);
      require(bool(prepared->prepared_uv),"prepared UV expression lost its original target");
      require_prepared_vrm1_uv_sources(scene.object(object.id),original,*prepared->prepared_uv,options.cancelled);
    }
    if(hdr_object){
      require(prepared||!uv_expression_materials.contains(source_material),
              "HDR emission on a UV-expression material requires an exact animated sampling adapter");
      if(const auto targets=emission_targets.find(source_material);targets!=emission_targets.end()){
        require(prepared,"HDR emission expressions require a prepared material-factor adapter");
        const auto &scene=physical?*options.emission->scene:authoring->capture().scene();
        const auto &owner=scene.object(object.id);
        const auto &binding=*owner.material_bindings;
        require(!binding.physical_emission,"HDR emission expressions need a source factor before absolute background replacement");
        const auto authored=binding.material.parameters.emission;
        const std::array nominal{authored.x,authored.y,authored.z};
        auto &expression=baked_emission_expressions[object.id];
        for(size_t k=0;k<3;++k){
          const auto initial=mtoon_factor(nominal[k],binding.native_reference.emission[k],owner.material.emissive[k]);
          expression.initial[k]=initial;
          expression.animated[k]=targets->second.low[k]!=initial||targets->second.high[k]!=initial;
        }
      }
    }
    if(prepared)if(const auto targets=base_targets.find(source_material);targets!=base_targets.end()){
      const auto &scene=physical?*options.emission->scene:authoring->capture().scene();
      const auto &owner=scene.object(object.id);
      const auto &binding=*owner.material_bindings;
      auto initial=binding.material.parameters.base_color;
      std::array<bool,4> animated{};
      for(size_t k=0;k<4;++k){
        initial[k]=mtoon_factor(initial[k],binding.native_reference.color[k],owner.material.color[k]);
        animated[k]=std::ranges::any_of(targets->second,[&](const auto &target){return target[k]!=initial[k];});
      }
      auto alpha=binding.material.parameters.alpha;
      if(owner.material.alpha!=Material::AlphaMode::Automatic&&int(owner.material.alpha)!=binding.native_reference.alpha)
        alpha=owner.material.alpha==Material::AlphaMode::Mask?MToonAlpha::Mask:
              owner.material.alpha==Material::AlphaMode::Blend?MToonAlpha::Blend:MToonAlpha::Opaque;
      if(alpha==MToonAlpha::Opaque)animated[3]=false;
      std::optional<BaseColorMaskRange> mask;
      if(alpha==MToonAlpha::Mask&&animated[3]){
        mask=BaseColorMaskRange{initial[3],initial[3],owner.material.alpha_cutoff!=binding.native_reference.alpha_cutoff?
            owner.material.alpha_cutoff:binding.material.parameters.alpha_cutoff};
        for(const auto &target:targets->second){
          const double delta=double(target[3])-initial[3];
          mask->minimum_factor+=std::min(0.,delta);
          mask->maximum_factor+=std::max(0.,delta);
        }
      }
      const auto &atlas=*prepared->prepared_mtoon_color.image;
      require(atlas.rgba.size()<=options.max_output_bytes-additional_base_bytes,
              "compiled base expression atlases exceed the aggregate resource budget");
      auto response=prepare_baked_base_color_expression(owner,atlas,initial,animated,mask,options.cancelled);
      if(response.atlas){
        additional_base_bytes+=response.atlas->rgba.size();
        prepared->prepared_mtoon_color.image=std::move(response.atlas);
      }
      prepared->base_expression=std::move(response);
    }
    if (!prepared&&uv_expression_materials.contains(appearance.source_material)) {
      require(
          !object.paint_sampling_attachment &&
              (!object.textures || object.textures->source_only),
          "UV expressions on compiled paint require a source-domain adapter");
      if (object.material_bindings)
        require(!object.material_bindings->sampling_reparameterized &&
                    !object.material_bindings->animation_frozen,
                "UV expression targets require explicit transport through "
                "prepared/frozen sampling");
    }
    if (color_expression_materials.contains(appearance.source_material) &&
        (!object.material_bindings || !object.material_bindings->has_mtoon))
      require(!object.textures || object.textures->source_only,
              "PBR colour expressions on compiled factors require an explicit "
              "target adapter");
    const ImportedPrimitive *primitive = nullptr;
    require(appearance.source_basis_quaternion &&
                appearance.source_basis_quaternion->x == 0 &&
                appearance.source_basis_quaternion->y == 0 &&
                appearance.source_basis_quaternion->z == 0 &&
                std::abs(appearance.source_basis_quaternion->w) == 1,
            "VRM1 source axes require exact native glTF basis");
    if (object.material_bindings && object.material_bindings->has_mtoon) {
      const auto frames = object.material_bindings->normal_frames;
      require(frames && frames->pbr && frames->mtoon &&
                  ((prepared&&prepared->prepared_mtoon_normal.image)||
                   normal_frame_attribute_equal(*frames->pbr, *frames->mtoon,true, options.cancelled)),
              "MToon1 and core PBR require one independently compatible glTF "
              "normal/tangent frame");
    }
    for (const auto &candidate : asset.primitives)
      if (candidate.source_mesh == appearance.source_mesh &&
          candidate.source_primitive == appearance.source_primitive) {
        require(!primitive, "ambiguous original primitive");
        primitive = &candidate;
      }
    require(primitive && appearance.source_vertices.size() ==
                             object.mesh.positions.size(),
            "current geometry has no original vertex witness");
    for (size_t v = 0; v < appearance.source_vertices.size(); ++v) {
      if ((v & 4095) == 0)
        stop(options);
      auto id = appearance.source_vertices[v];
      require(id < primitive->mesh.positions.size(),
              "original vertex witness is out of range");
      const auto &a = object.mesh.positions[v],
                 &b = primitive->mesh.positions[id];
      require(a.x == b.x && a.y == b.y && a.z == b.z,
              "base shape refitting requires explicit VRM1 metadata transport");
    }
    if (!prepared&&object.textures && !object.textures->source_only &&
        !(authoring && authoring->compiled(object))) {
      require(!painted(object.textures->color_coverage) &&
                  !painted(object.textures->emission_coverage),
              "painted MToon1 role composition requires the version-specific "
              "compiler");
    }
  }
  auto graph = vrm_source_graph(objects, original, options.cancelled,
                                options.max_output_bytes);
  bool constraints = false;
  for (const auto &node : original.at("nodes"))
    constraints |= node.contains("extensions") &&
                   node.at("extensions").contains("VRMC_node_constraint");
  const bool physics = constraints || original.at("extensions").contains("VRMC_springBone");
  const double model_scale = physics ? physics_model_scale(graph.prefix) : 1;
  if (graph.fitted_rest && physics) prepare_physics_rest(graph, options);
  if (constraints)
    for (size_t n = 0; n < graph.current_local.size(); ++n)
      require(graph.current_local[n] == graph.rest_local[n],
              "posed constraint sources require native constraint evaluation "
              "before source-retaining export");
  const auto look_at_offset = prepare_look_at_rest(graph, original.at("extensions").at("VRMC_vrm"), options);
  // VRM1 uses native glTF axes. Original is the older VRM0 basis conversion,
  // not a version-neutral switch for all VRM formats.
  auto document = authoring ? make_vrm1_authoring_gltf(*authoring, bakes, retained_emission,options.cancelled) :
      make_vrm1_source_gltf(objects, physical,retained_emission,options.cancelled);
  auto &j = document.json;
  auto &binary = document.binary;
  Vrm1IdentityMap identities;
  identities.nodes =
      emit_vrm_source_graph(document, objects, graph, options.cancelled, nullptr, model_scale);
  identities.surfaces.resize(asset.nodes.size());
  identities.materials.resize(original.value("materials", J::array()).size());
  auto budget = [&] {
    stop(options);
    require(binary.size() <= options.max_output_bytes,
            "binary output resource bound exceeded");
  };
  auto append_image = [&](std::span<const uint8_t> bytes,
                          const std::string &mime, const std::string &name) {
    require(mime == "image/png" || mime == "image/jpeg",
            "non-core source image encoding");
    require(bytes.size() <=
                options.max_output_bytes -
                    std::min(options.max_output_bytes, binary.size()),
            "encoded image output bound exceeded");
    int view = int(j["bufferViews"].size()), image = int(j["images"].size());
    j["bufferViews"].push_back({{"buffer", 0},
                                {"byteOffset", binary.size()},
                                {"byteLength", bytes.size()}});
    binary.insert(binary.end(), bytes.begin(), bytes.end());
    while (binary.size() % 4)
      binary.push_back(0);
    j["images"].push_back(
        {{"bufferView", view}, {"mimeType", mime}, {"name", name}});
    budget();
    return image;
  };
  for (const auto &image : asset.images)
    identities.images.push_back(
        append_image(image.bytes, image.mime_type, image.name));
  std::vector<int> original_textures;
  for (const auto &texture : asset.textures) {
    require(texture.image >= 0 &&
                size_t(texture.image) < identities.images.size(),
            "source texture has no image");
    auto sampler = int(j["samplers"].size());
    J value = {{"wrapS", texture.wrap_s}, {"wrapT", texture.wrap_t}};
    if (texture.min_filter)
      value["minFilter"] = texture.min_filter;
    if (texture.mag_filter)
      value["magFilter"] = texture.mag_filter;
    j["samplers"].push_back(std::move(value));
    original_textures.push_back(int(j["textures"].size()));
    j["textures"].push_back(
        {{"source", identities.images[size_t(texture.image)]},
         {"sampler", sampler}});
  }
  std::map<const Image *, int> images;
  if (origin.decoded_images) {
    require(origin.decoded_images->size() == identities.images.size(),
            "source decoded image identity differs");
    for (size_t i = 0; i < identities.images.size(); ++i)
      images.try_emplace(origin.decoded_images->at(i).get(),
                         identities.images[i]);
  }
  std::map<std::array<int, 4>, int> samplers;
  std::map<std::pair<int, int>, int> textures;
  auto role_texture = [&](const PaintSourceTexture &view,bool retain_image=true) {
    stop(options);
    view.validate(8);
    require(bool(view.image), "typed role has no image");
    require(view.uv_transform == std::array<float, 6>{1, 0, 0, 1, 0, 0} &&
                view.texcoord == 0,
            "typed role sampling must remain in its versioned descriptor");
    int image;
    if (auto at = images.find(view.image.get()); retain_image&&at != images.end())
      image = at->second;
    else {
      auto png = view.image->png();
      image = append_image(png, "image/png", "Native MToon1 role");
      if(retain_image)images.emplace(view.image.get(), image);
    }
    std::array key{view.wrap_s, view.wrap_t, view.min_filter, view.mag_filter};
    int sampler;
    if (auto at = samplers.find(key); at != samplers.end())
      sampler = at->second;
    else {
      sampler = int(j["samplers"].size());
      J value = {{"wrapS", view.wrap_s}, {"wrapT", view.wrap_t}};
      if (view.min_filter)
        value["minFilter"] = view.min_filter;
      if (view.mag_filter)
        value["magFilter"] = view.mag_filter;
      j["samplers"].push_back(std::move(value));
      samplers.emplace(key, sampler);
    }
    auto pair = std::pair{image, sampler};
    if (auto at = textures.find(pair); at != textures.end())
      return at->second;
    auto texture = int(j["textures"].size());
    j["textures"].push_back({{"source", image}, {"sampler", sampler}});
    textures.emplace(pair, texture);
    return texture;
  };
  auto remap_info = [&](J &info) {
    auto index = info.at("index").get<int64_t>();
    require(index >= 0 && uint64_t(index) < original_textures.size(),
            "source texture identity is out of range");
    info["index"] = original_textures[size_t(index)];
  };
  auto remap_material = [&](J value) {
    for (const char *slot :
         {"normalTexture", "occlusionTexture", "emissiveTexture"})
      if (value.contains(slot))
        remap_info(value[slot]);
    if (value.contains("pbrMetallicRoughness"))
      for (const char *slot : {"baseColorTexture", "metallicRoughnessTexture"})
        if (value["pbrMetallicRoughness"].contains(slot))
          remap_info(value["pbrMetallicRoughness"][slot]);
    if (value.contains("extensions")) {
      for (const auto &extension : value["extensions"].items())
        require(extension.key() == "KHR_materials_unlit" ||
                    extension.key() == "KHR_materials_emissive_strength" ||
                    extension.key() == "VRMC_materials_mtoon",
                "material extension lacks an exact remapper");
      if (value["extensions"].contains("VRMC_materials_mtoon")) {
        auto &toon = value["extensions"]["VRMC_materials_mtoon"];
        for (const char *slot :
             {"shadeMultiplyTexture", "shadingShiftTexture", "matcapTexture",
              "rimMultiplyTexture", "outlineWidthMultiplyTexture",
              "uvAnimationMaskTexture"})
          if (toon.contains(slot))
            remap_info(toon[slot]);
      }
    }
    return value;
  };
  VrmExportReport report;
  report.normal_targets_recomputed = document.normal_targets_recomputed;
  std::set<std::tuple<int, int, int>> instances;
  std::set<uint32_t> joints;
  static constexpr std::array<const char *, size_t(MToonSlot::Count)> slots = {
      "baseColorTexture",
      "shadeMultiplyTexture",
      "normalTexture",
      "emissiveTexture",
      "rimMultiplyTexture",
      "matcapTexture",
      "shadingShiftTexture",
      "outlineWidthMultiplyTexture",
      "uvAnimationMaskTexture",
      "",
      ""};
  for (size_t i = 0; i < objects.size(); ++i) {
    stop(options);
    const auto &object = objects[i];
    if (native_vrm_texture_set_accessory(object))
      continue;
    const auto source_emission=std::ranges::find_if(retained_emission,[&](const auto &proof){return proof.matches(object);});
    const bool keep_emission=source_emission!=retained_emission.end();
    const auto &a = *object.appearance;
    const auto &emitted = document.objects[i];
    require(a.source_node >= 0 && size_t(a.source_node) < asset.nodes.size() &&
                asset.nodes[size_t(a.source_node)].mesh == a.source_mesh,
            "source node/mesh identity differs");
    require(instances.emplace(a.source_node, a.source_mesh, a.source_primitive)
                .second,
            "duplicate native source primitive");
    const ImportedPrimitive *primitive = nullptr;
    for (const auto &p : asset.primitives)
      if (p.source_mesh == a.source_mesh &&
          p.source_primitive == a.source_primitive)
        primitive = &p;
    require(primitive, "original primitive missing");
    const auto &raw_mesh = original.at("meshes").at(size_t(a.source_mesh));
    const auto &raw_primitive =
        raw_mesh.at("primitives").at(size_t(a.source_primitive));
    require(!raw_mesh.contains("extensions") ||
                raw_mesh.at("extensions").empty(),
            "mesh extension needs an explicit payload/reference adapter");
    require(!raw_primitive.contains("extensions") ||
                raw_primitive.at("extensions").empty(),
            "primitive extension needs an explicit payload/reference adapter");
    for (const auto &attribute : raw_primitive.at("attributes").items()) {
      const auto &name = attribute.key();
      bool supported = name == "POSITION" || name == "NORMAL" ||
                       name == "TANGENT" || name == "COLOR_0";
      for (int uv = 0; uv < 8; ++uv)
        supported |= name == "TEXCOORD_" + std::to_string(uv);
      // The preserving importer has already authenticated consecutive paired
      // influence-set names and their complete native skin ownership.
      supported |= name.starts_with("JOINTS_") || name.starts_with("WEIGHTS_");
      require(supported,
              "custom vertex attribute needs an exact current-corner adapter");
    }
    auto &current_mesh = j["meshes"][emitted.mesh];
    if (raw_mesh.contains("extras")) {
      // Opaque extras retain their values. targetNames is the one
      // recognized field whose current morph identities the writer owns.
      require(raw_mesh.at("extras").is_object(),
              "non-object mesh extras need an explicit metadata adapter");
      auto extras = raw_mesh.at("extras");
      extras.erase("targetNames");
      if (current_mesh.contains("extras") &&
          current_mesh.at("extras").contains("targetNames"))
        extras["targetNames"] = current_mesh.at("extras").at("targetNames");
      if (!extras.empty())
        current_mesh["extras"] = std::move(extras);
    }
    if (raw_primitive.contains("extras"))
      current_mesh["primitives"][0]["extras"] = raw_primitive.at("extras");
    Vrm1SurfaceIdentity surface;
    surface.node = emitted.node;
    surface.morph_targets.assign(primitive->morph_targets.size(), -1);
    const size_t targets = object.deformation && object.deformation->morphs
                               ? object.deformation->morphs->targets.size()
                               : 0;
    if (object.material_bindings && object.material_bindings->normal_frames) {
      const auto &frames = *object.material_bindings->normal_frames;
      require(frames.current_targets.size() == targets,
              "current target-frame identity count differs");
      for (size_t target = 0; target < targets; ++target) {
        auto at = std::find_if(frames.targets.begin(), frames.targets.end(),
                               [&](const auto &t) {
                                 return t.id == frames.current_targets[target];
                               });
        require(at != frames.targets.end(), "current target frame missing");
        if (at->source_target) {
          auto source = *at->source_target;
          require(source < surface.morph_targets.size() &&
                      surface.morph_targets[source] < 0,
                  "ambiguous source morph witness");
          surface.morph_targets[source] = int(target);
        }
      }
    } else {
      require(a.source_morph_targets.size() == targets,
              "current morphs lack exact source identities");
      for (size_t t = 0; t < targets; ++t) {
        auto source = a.source_morph_targets[t];
        require(source < surface.morph_targets.size() &&
                    surface.morph_targets[source] < 0,
                "source morph witness out of range or duplicate");
        surface.morph_targets[source] = int(t);
      }
    }
    identities.surfaces[size_t(a.source_node)].push_back(std::move(surface));
    for (auto joint : emitted.joints)
      joints.insert(joint);
    if (a.source_material < 0) {
      require(primitive->material == 0,
              "implicit material source identity differs");
      continue;
    }
    require(size_t(a.source_material) < identities.materials.size() &&
                primitive->material == uint32_t(a.source_material + 1),
            "source material witness differs");
    if(const auto *prepared=prepared_bake(object.id)){
      auto &materials=j.at("materials");
      const auto &source_material=original.at("materials").at(size_t(a.source_material));
      const auto remember=[&](int id){
        auto &material=materials.at(id);
        require(material.at("extensions").at("VRMC_materials_mtoon").at("specVersion")=="1.0",
                "prepared Bake lost its directly emitted MToon material");
        if(source_material.contains("extras"))material["extras"]=source_material.at("extras");
        identities.materials.at(size_t(a.source_material)).push_back(id);
        if(prepared->prepared_mtoon_shade.image)
          baked_shade_scales.emplace(id,mtoon_bake_shade_factors(*object.material_bindings,object.material.color).atlas);
        if(prepared->base_expression)baked_base_responses.emplace(id,&*prepared->base_expression);
        if(prepared->prepared_uv)prepared_uv_materials.insert(id);
      };
      require(!emitted.prepared_mtoon_variant&&
              bool(emitted.prepared_mtoon_back_material)==bool(prepared->prepared_mtoon_back_normal.image),
              "prepared Bake lost its two-sided primitive ownership");
      remember(emitted.material);
      if(emitted.prepared_mtoon_back_material)remember(int(*emitted.prepared_mtoon_back_material));
      continue;
    }
    auto value =
        remap_material(original.at("materials").at(size_t(a.source_material)));
    const auto generated = j["materials"][emitted.material];
    if (object.material_bindings && object.material_bindings->has_mtoon) {
      const auto &binding = *object.material_bindings;
      binding.validate();
      require(binding.material.version() == MToonVersion::V1,
              "current MToon binding is a different source version");
      require(!binding.canonical_attributes&&!binding.canonical_uv&&!binding.native_paint_sampling,
              "retained normal/native paint needs its exact typed V1 adapter");
      require(!binding.normal_preparation,
              "prepared normal interpretation needs a typed V1 adapter");
      require(!binding.color_preparation,
              "independent PBR/MToon colour planes need a proven shared V1 "
              "base-colour representation");
      const auto *compiled = authoring ? authoring->material(object) : nullptr;
      auto material = compiled ? compiled->material : binding.material;
      auto roles = compiled ? compiled->roles : binding.roles;
      if (!compiled) {
      for (size_t c = 0; c < 4; ++c)
        material.parameters.base_color[c] = vrm_native_factor(
            material.parameters.base_color[c],
            binding.native_reference.color[c], object.material.color[c]);
      material.parameters.emission = {
          vrm_native_factor(material.parameters.emission.x,
                            binding.native_reference.emission[0],
                            object.material.emissive[0]),
          vrm_native_factor(material.parameters.emission.y,
                            binding.native_reference.emission[1],
                            object.material.emissive[1]),
          vrm_native_factor(material.parameters.emission.z,
                            binding.native_reference.emission[2],
                            object.material.emissive[2])};
      }
      if (object.material.double_sided != binding.native_reference.double_sided)
        material.parameters.cull =
            object.material.double_sided ? MToonCull::Off : MToonCull::Back;
      if (object.material.alpha != Material::AlphaMode::Automatic &&
          int(object.material.alpha) != binding.native_reference.alpha)
        material.parameters.alpha =
            object.material.alpha == Material::AlphaMode::Opaque
                ? MToonAlpha::Opaque
            : object.material.alpha == Material::AlphaMode::Mask
                ? MToonAlpha::Mask
                : MToonAlpha::Blend;
      if(object.material.alpha_cutoff!=binding.native_reference.alpha_cutoff)
        material.parameters.alpha_cutoff = object.material.alpha_cutoff;
      for (size_t role = 0; role < roles.size(); ++role)
        if (*slots[role]) {
          if(keep_emission&&role==size_t(MToonSlot::Emission))continue;
          if (roles[role].image) {
            if(role!=size_t(MToonSlot::Matcap)){
              const auto coordinate=mtoon_coordinate(material.textures[role],7);
              const auto &attributes=j.at("meshes").at(emitted.mesh).at("primitives").at(0).at("attributes");
              require(attributes.contains("TEXCOORD_"+std::to_string(coordinate)),
                      "typed role has no emitted source UV witness");
            }
            material.textures[role].index = role_texture(roles[role]);
          } else
            material.textures[role].index = -1;
        }
      value = material.source_json();
      for (const char *slot :
           {"metallicFactor", "roughnessFactor", "metallicRoughnessTexture"}) {
        value["pbrMetallicRoughness"].erase(slot);
        if (generated.at("pbrMetallicRoughness").contains(slot))
          value["pbrMetallicRoughness"][slot] =
              generated.at("pbrMetallicRoughness").at(slot);
      }
      value.erase("occlusionTexture");
      if (generated.contains("occlusionTexture"))
        value["occlusionTexture"] = generated.at("occlusionTexture");
    } else {
      // The generic writer owns actual current PBR images/factors. Preserve
      // other original fields while replacing these explicitly versioned core
      // roles.
      value["pbrMetallicRoughness"] = generated.at("pbrMetallicRoughness");
      for (const char *slot :
           {"normalTexture", "occlusionTexture", "emissiveTexture",
            "emissiveFactor", "alphaMode", "alphaCutoff", "doubleSided"}) {
        value.erase(slot);
        if (generated.contains(slot))
          value[slot] = generated.at(slot);
      }
      if (value.contains("extensions"))
        value["extensions"].erase("KHR_materials_emissive_strength");
    }
    std::optional<Vrm1EmissionLayer> separate_emission;
    std::optional<Vrm1SourceEmissionAtlas> composed_emission;
    std::optional<Vrm1PaintedColor> painted_color;
    std::optional<Vrm1ExpressionLayer> independent_color;
    std::optional<Vrm1JointPaint> joint_paint;
    const auto working_limit=authoring?authoring->source_emission_working_limit():size_t(256)*1024*1024;
    const auto fixed_texture_info=[&](const PaintSourceTexture &texture){
      const auto &uv=source_emission->uv();
      const auto coordinate=emitted.prepared_emission_texcoord.value();
      J info={{"index",role_texture(texture,false)}};
      if(uv){
        require_prepared_vrm1_uv_image(*texture.image,*uv,options.cancelled);
        bind_prepared_vrm1_uv(info,*uv,coordinate,emitted.prepared_uv_carrier.value_or(coordinate));
        prepared_uv_materials.insert(emitted.material);
      }else if(coordinate)info["texCoord"]=coordinate;
      return info;
    };
    if(keep_emission&&source_emission->paint().color){
      const auto &scene=authoring?authoring->capture().scene():*options.emission->scene;
      const auto &owner=scene.object(object.id);
      const auto alpha_name=value.value("alphaMode",std::string("OPAQUE"));
      const auto alpha=alpha_name=="OPAQUE"?MToonAlpha::Opaque:alpha_name=="MASK"?MToonAlpha::Mask:MToonAlpha::Blend;
      const auto targets=base_targets.find(a.source_material);
      Vrm1BaseColorRange range;
      std::ranges::copy(owner.material.color,range.minimum.begin());
      range.maximum=range.minimum;
      if(targets!=base_targets.end()){
        range.bindings=targets->second.size();
        for(const auto &target:targets->second){
          stop(options);
          for(unsigned k=0;k<(alpha==MToonAlpha::Opaque?3u:4u);++k){
            const double delta=double(target[k])-owner.material.color[k];
            range.minimum[k]+=std::min(0.,delta);
            range.maximum[k]+=std::max(0.,delta);
          }
        }
      }
      const bool varying_color=range.minimum!=range.maximum;
      const auto can_layer=[&]{
        // Core metallic/roughness BRDF is affine in base RGB at metallicity
        // zero or one. Intermediate metal values add a quadratic diffuse term
        // which two independently shaded primitives would change.
        if(source_emission->paint().metallic||!can_blend_emission_layer(object,value,source_emission->uv(),options))
          return false;
        const auto &pbr=value.at("pbrMetallicRoughness");
        const float metallic=pbr.value("metallicFactor",1.f);
        if(metallic==0)return true;
        if(metallic!=1)return false;
        const auto &metal_image=object.textures->source_maps->metal_rough.image;
        if(metal_image)for(size_t at=2;at<metal_image->rgba.size();at+=4){
          if((at&16383)==2)stop(options);
          if(metal_image->rgba[at]!=255)return false;
        }
        return true;
      };
      const bool use_layer=varying_color&&can_layer();
      if(!use_layer)try{
        painted_color=compile_vrm1_painted_color(owner,object,source_emission->uv(),alpha,
            value.value("alphaCutoff",.5f),varying_color?std::optional{range}:std::nullopt,working_limit,options.cancelled);
      }catch(const Vrm1IndependentColorRequired &){
        if(varying_color||!can_layer())throw;
      }
      if(!painted_color){
        const auto &uv=source_emission->uv();
        SourceUvBakeOptions limits;
        limits.max_working_bytes=working_limit;
        limits.max_output_bytes=options.max_output_bytes;
        const auto packet=PaintOverlayFactory::capture(*owner.painted,options.cancelled);
        require(packet->storage_bytes()<limits.max_working_bytes,"independent base paint exceeds export working storage");
        limits.max_working_bytes-=packet->storage_bytes();
        independent_color=compile_vrm1_expression_layer(original,owner,*packet,source_emission->resolution(),
            limits,options.cancelled,Vrm1ExpressionPaint::WithCompiledMaterial);
        require(!uv||(independent_color->forward_uv&&independent_color->scale==uv->scale&&
                      independent_color->offset==uv->offset),"independent base paint lost its fixed UV carrier");
      }else{
        if(targets!=base_targets.end())painted_base_materials.emplace(emitted.material,painted_color->response);
        auto &pbr=value["pbrMetallicRoughness"];
        pbr["baseColorTexture"]=fixed_texture_info(painted_color->base);
        pbr["baseColorFactor"]={1,1,1,1};
        if(painted_color->response)pbr["baseColorFactor"]=painted_color->response->neutral;
        if(painted_color->shade.image){
          auto &toon=value["extensions"]["VRMC_materials_mtoon"];
          toon["shadeMultiplyTexture"]=fixed_texture_info(painted_color->shade);
          const auto shade=owner.material_bindings->material.parameters.shade_color;
          const auto &divisor=painted_color->shade_divisor;
          toon["shadeColorFactor"]={shade.x/divisor[0],shade.y/divisor[1],shade.z/divisor[2]};
          baked_shade_scales.emplace(emitted.material,divisor);
        }
        if(!value.contains("extras")||value.at("extras").is_object())
          value["extras"]["domeSculptPaintedBaseColor"]={{"maximumContinuousLinearError",painted_color->linear_error}};
      }
    }
    if(keep_emission&&source_emission->paint().orm){
      const auto &scene=authoring?authoring->capture().scene():*options.emission->scene;
      const auto &uv=source_emission->uv();
      const auto compiled=compile_vrm1_painted_orm(scene.object(object.id),object.textures->source_maps->metal_rough,
          uv,working_limit,options.cancelled);
      if(uv)require_prepared_vrm1_uv_image(*compiled.texture.image,*uv,options.cancelled);
      auto &pbr=value["pbrMetallicRoughness"];
      pbr["metallicRoughnessTexture"]=fixed_texture_info(compiled.texture);
      pbr["metallicFactor"]=pbr["roughnessFactor"]=1;
      if(!value.contains("extras")||value.at("extras").is_object())
        value["extras"]["domeSculptPaintedMetalRoughness"]={
            {"maximumContinuousLinearError",compiled.linear_error}};
      report.diagnostics.push_back("Object "+std::to_string(object.id)+
          ": painted metallic/roughness maximum continuous linear error "+std::to_string(compiled.linear_error));
    }
    if(keep_emission&&source_emission->paint().emission){
      const auto &scene=authoring?authoring->capture().scene():*options.emission->scene;
      const auto &owner=scene.object(object.id);
      const auto values=source_emission_targets(a.source_material);
      try{
        if(!source_emission->source_stationary())
          throw Vrm1IndependentEmissionRequired("VRM1 painted HDR UV expressions move varying original emission");
        composed_emission=compile_vrm1_source_emission_atlas(owner,values,working_limit,options.cancelled);
      }catch(const Vrm1IndependentEmissionRequired &error){
        const auto &uv=source_emission->uv();
        std::optional<Vrm1EmissionBase> base;
        if(can_blend_emission_layer(object,value,uv,options)){
          if(painted_color)base=Vrm1EmissionBase{{},false,painted_color->base.image.get(),painted_color->linear_error};
          else base=vrm1_emission_layer_base(owner,uv,options.cancelled);
        }
        if(!base)throw std::invalid_argument(std::string(error.what())+
            "; separate HDR paint needs opaque outline-free shading, unit vertex alpha, compatible UV targets and constant or stationary linear base RGB");
        const auto pixels=size_t(source_emission->resolution())*source_emission->resolution();
        // The source preflight reserved two color atlases. Joint paint uses
        // them for color-only and overlap; each carries its own shared shade.
        require(pixels<=emission_stream_pixels-source_emission_pixels,
                "separate HDR paint exceeds aggregate atlas limits");
        source_emission_pixels+=pixels;
        const auto color_bytes=independent_color?independent_color->image->rgba.size():0;
        require(color_bytes<=working_limit,"retained base paint exceeds the HDR working budget");
        separate_emission=compile_vrm1_emission_layer(owner,*base,values,working_limit-color_bytes,options.cancelled);
        if(independent_color){
          const auto retained=color_bytes+separate_emission->coverage.image->rgba.size()+
              separate_emission->emission.image->rgba.size();
          require(retained<=working_limit,"retained paint exceeds the VRM1 joint working budget");
          joint_paint=compile_vrm1_joint_paint(*independent_color,*separate_emission,
                                               working_limit-retained,options.cancelled);
        }
      }
    }
    if(composed_emission){
      const auto &atlas=*composed_emission;
      const auto coordinate=emitted.prepared_emission_texcoord.value();
      const auto &uv=source_emission->uv();
      if(uv)require_prepared_vrm1_uv_image(*atlas.texture.image,*uv,options.cancelled);
      value["emissiveTexture"]={{"index",role_texture(atlas.texture,false)}};
      if(uv){
        bind_prepared_vrm1_uv(value["emissiveTexture"],*uv,coordinate,emitted.prepared_uv_carrier.value_or(coordinate));
        prepared_uv_materials.insert(emitted.material);
      }else if(coordinate)value["emissiveTexture"]["texCoord"]=coordinate;
      value["emissiveFactor"]=atlas.factor;
      if(atlas.strength>1)value["extensions"]["KHR_materials_emissive_strength"]={{"emissiveStrength",atlas.strength}};
      else value["extensions"].erase("KHR_materials_emissive_strength");
      if(!value.contains("extras")||value.at("extras").is_object())
        value["extras"]["domeSculptPortableEmission"]={{"version",1},{"evaluation","current-painted-source"},
            {"errorScope","encoded-texel-quantization"},{"lossless",false},
            {"maximumAbsoluteTexelQuantizationError",atlas.error.maximum_absolute_error},
            {"maximumRelativeTexelQuantizationError",atlas.error.maximum_relative_error},
            {"erasedNonzeroTexelSamples",atlas.error.erased_nonzero_samples}};
      report.diagnostics.push_back("Object "+std::to_string(object.id)+
          ": painted HDR maximum absolute encoded-texel error "+std::to_string(atlas.error.maximum_absolute_error));
      if(!source_emission_targets(a.source_material).empty())
        source_emission_responses.emplace(emitted.material,EmissionResponse{atlas.initial,atlas.factor,atlas.response});
    }else if(keep_emission){
      const auto &source=original.at("materials").at(size_t(a.source_material));
      if(source.contains("emissiveFactor"))value["emissiveFactor"]=source.at("emissiveFactor");
      else value.erase("emissiveFactor");
      const auto extensions=source.find("extensions");
      if(extensions!=source.end()&&extensions->contains("KHR_materials_emissive_strength"))
        value["extensions"]["KHR_materials_emissive_strength"]=extensions->at("KHR_materials_emissive_strength");
      else if(value.contains("extensions"))value["extensions"].erase("KHR_materials_emissive_strength");
      value.erase("emissiveTexture");
      if(source.contains("emissiveTexture")){
        value["emissiveTexture"]=source.at("emissiveTexture");
        remap_info(value["emissiveTexture"]);
      }
    }
    j["materials"][emitted.material] = std::move(value);
    identities.materials[size_t(a.source_material)].push_back(emitted.material);
    const auto append_paint_primitive=[&](J material,FixedPaint paint,bool shade_alias,
                                          std::array<float,3> shade_divisor){
      (void)MToonMaterial::from_vrm1(material,j["textures"].size());
      const int material_id=int(j["materials"].size());
      j["materials"].push_back(std::move(material));
      auto &primitives=j["meshes"][emitted.mesh]["primitives"];
      auto primitive=primitives.at(0);
      primitive.erase("extras");
      primitive["material"]=material_id;
      primitives.push_back(std::move(primitive));
      expression_layers.push_back({emitted.material,material_id,bool(source_emission->uv()),
                                   shade_alias,paint,shade_divisor});
      budget();
      return material_id;
    };
    int hdr_material=-1;
    if(separate_emission){
      const auto &layer=*separate_emission;
      const auto coordinate=emitted.prepared_emission_texcoord.value();
      auto upper=j["materials"][emitted.material];
      auto texture_info=[&](const PaintSourceTexture &view){
        J info={{"index",role_texture(view,false)}};
        if(const auto &uv=source_emission->uv())
          bind_prepared_vrm1_uv(info,*uv,coordinate,emitted.prepared_uv_carrier.value_or(coordinate));
        else if(coordinate)info["texCoord"]=coordinate;
        return info;
      };
      auto &pbr=upper["pbrMetallicRoughness"];
      auto factor=pbr.value("baseColorFactor",std::array{1.f,1.f,1.f,1.f});
      factor[3]=1;
      pbr["baseColorFactor"]=factor;
      pbr["baseColorTexture"]=texture_info(layer.coverage);
      upper["emissiveTexture"]=texture_info(layer.emission);
      upper["emissiveFactor"]=layer.factor;
      auto &extensions=upper["extensions"];
      if(layer.strength>1)extensions["KHR_materials_emissive_strength"]={{"emissiveStrength",layer.strength}};
      else extensions.erase("KHR_materials_emissive_strength");
      upper["alphaMode"]="BLEND";
      upper.erase("alphaCutoff");
      auto &toon=extensions["VRMC_materials_mtoon"];
      toon["transparentWithZWrite"]=false;
      if(joint_paint)toon["renderQueueOffsetNumber"]=joint_hdr_queue;
      upper["name"]=object.name+" HDR paint";
      upper["extras"]={{"domeSculptPortableEmission",{{"version",1},{"evaluation","independent-hdr-paint"},
          {"maximumLinearRadianceError",layer.maximum_linear_error},{"maximumCoverageError",layer.maximum_coverage_error},
          {"lossless",false}}}};
      if(layer.maximum_base_error)
        upper["extras"]["domeSculptPortableEmission"]["maximumWeightedBaseRgbError"]=*layer.maximum_base_error;
      hdr_material=append_paint_primitive(std::move(upper),FixedPaint::Emission,false,{1,1,1});
      if(source_emission->uv())prepared_uv_materials.insert(emitted.material);
      report.diagnostics.push_back("Object "+std::to_string(object.id)+
          ": separate HDR paint with continuous linear radiance error bound "+std::to_string(layer.maximum_linear_error));
    }
    if(independent_color){
      const auto &layer=*independent_color;
      auto upper=j["materials"][emitted.material];
      auto &pbr=upper["pbrMetallicRoughness"];
      auto &toon=upper["extensions"]["VRMC_materials_mtoon"];
      PaintSourceTexture paint;
      paint.image=layer.image;
      paint.wrap_s=paint.wrap_t=33071;
      paint.min_filter=paint.mag_filter=9729;
      pbr["baseColorTexture"]=fixed_texture_info(joint_paint?joint_paint->color:paint);
      pbr["baseColorFactor"]={1/layer.paint_rgb_scale[0],1/layer.paint_rgb_scale[1],1/layer.paint_rgb_scale[2],1};
      if(layer.shade_alias){
        toon["shadeMultiplyTexture"]=pbr["baseColorTexture"];
        auto factor=toon.value("shadeColorFactor",std::array<float,3>{1,1,1});
        for(size_t k=0;k<3;++k)factor[k]/=layer.shade_divisor[k];
        toon["shadeColorFactor"]=factor;
      }
      upper["alphaMode"]="BLEND";
      upper.erase("alphaCutoff");
      toon["transparentWithZWrite"]=false;
      if(joint_paint)toon["renderQueueOffsetNumber"]=joint_color_queue;
      upper["name"]=object.name+" fixed base paint";
      if(joint_paint)upper["extras"]={{"domeSculptJointPaintRole","base-color"}};
      else upper["extras"]={{"domeSculptPortableBasePaint",{
          {"evaluation","independent-base-paint"},{"maximumPremultipliedRgbError",layer.maximum_color_error},
          {"maximumCoverageError",layer.maximum_coverage_error},{"lossless",false}}}};
      const int upper_material=append_paint_primitive(joint_paint?upper:std::move(upper),
                                                       FixedPaint::Base,layer.shade_alias,layer.shade_divisor);
      if(joint_paint){
        const auto &hdr=j.at("materials").at(hdr_material);
        upper["emissiveTexture"]=hdr.at("emissiveTexture");
        upper["emissiveFactor"]=hdr.at("emissiveFactor");
        auto &extensions=upper["extensions"];
        const auto strength="KHR_materials_emissive_strength";
        if(hdr.at("extensions").contains(strength))extensions[strength]=hdr.at("extensions").at(strength);
        else extensions.erase(strength);
        auto &overlap_toon=extensions["VRMC_materials_mtoon"];
        overlap_toon["renderQueueOffsetNumber"]=joint_overlap_queue;
        auto &color_texture=upper["pbrMetallicRoughness"]["baseColorTexture"];
        color_texture=fixed_texture_info(joint_paint->overlap);
        if(layer.shade_alias)overlap_toon["shadeMultiplyTexture"]=color_texture;
        upper["name"]=object.name+" base and HDR paint overlap";
        upper["extras"]={{"domeSculptJointPaint",{
            {"maximumColorWeightError",joint_paint->color_weight_error},
            {"maximumEmissionWeightError",joint_paint->emission_weight_error},
            {"maximumLinearBaseError",joint_paint->base_error},
            {"maximumLinearRadianceError",joint_paint->hdr_error},{"lossless",false}}}};
        const int overlap_material=append_paint_primitive(std::move(upper),FixedPaint::BaseAndEmission,
                                                           layer.shade_alias,layer.shade_divisor);
        joint_blend_materials.insert({hdr_material,upper_material,overlap_material});
      }
      if(const auto response=source_emission_responses.find(emitted.material);response!=source_emission_responses.end())
        source_emission_responses.emplace(upper_material,response->second);
      report.diagnostics.push_back("Object "+std::to_string(object.id)+
          (joint_paint?": ordered blend preserves overlapping base and HDR paint":
                       ": separate base paint preserves changing original color with fixed paint coverage"));
    }
    if(const auto *layer=authoring?authoring->expression_layer(object):nullptr){
      // Replay the same owning frame expansion as make_gltf, then authenticate
      // the actual emitted index bytes. Never infer correspondence by position.
      auto frame=normal_frame_export_vrm1(*authoring,object,options.cancelled);
      const auto lower=j["meshes"][emitted.mesh]["primitives"][0];
      const auto &position=j["accessors"][lower.at("attributes").at("POSITION").get<size_t>()];
      require(position.at("count").get<size_t>()==frame.rest_vertices.size(),"expression layer frame expansion count differs");
      require(frame.surface.mesh.indices.size()==object.mesh.indices.size(),"expression layer ordered corners differ");
      const auto &index=j["accessors"][lower.at("indices").get<size_t>()];
      require(index.at("componentType")==5125&&index.at("type")=="SCALAR"&&index.at("count")==frame.surface.mesh.indices.size(),"expression layer emitted index representation differs");
      const auto &view=j["bufferViews"][index.at("bufferView").get<size_t>()];
      const size_t index_offset=view.value("byteOffset",size_t(0))+index.value("byteOffset",size_t(0));
      require(index_offset<=binary.size()&&frame.surface.mesh.indices.size()<=(binary.size()-index_offset)/4,"expression layer emitted indices exceed binary");
      for(size_t c=0;c<frame.surface.mesh.indices.size();++c){
        if((c&4095)==0)stop(options);
        const size_t at=index_offset+c*4;const uint32_t actual=uint32_t(binary[at])|(uint32_t(binary[at+1])<<8)|(uint32_t(binary[at+2])<<16)|(uint32_t(binary[at+3])<<24);
        require(actual==frame.surface.mesh.indices[c]&&frame.rest_vertices.at(actual)==object.mesh.indices[c],"expression layer actual corner identity differs");
      }
      auto upper=j["materials"][emitted.material];auto &toon=upper["extensions"]["VRMC_materials_mtoon"];
      unsigned channel=0;std::set<unsigned> used;
      auto coordinate=[&](const J &info){unsigned c=info.value("texCoord",0u);if(info.contains("extensions")&&info.at("extensions").contains("KHR_texture_transform"))c=info.at("extensions").at("KHR_texture_transform").value("texCoord",c);used.insert(c);};
      // Every lower role, including the PBR fallback, retains its coordinates.
      const auto &pbr=upper.at("pbrMetallicRoughness");for(const char *key:{"baseColorTexture","metallicRoughnessTexture"})if(pbr.contains(key))coordinate(pbr.at(key));
      for(const char *key:{"normalTexture","occlusionTexture","emissiveTexture"})if(upper.contains(key))coordinate(upper.at(key));
      for(const auto &entry:toon.items())if(entry.value().is_object()&&entry.value().contains("index"))coordinate(entry.value());
      while(channel<8&&used.contains(channel))++channel;
      require(channel<8,"expression layer has no unused genuine texture-coordinate set");
      require(frame.rest_vertices.size()<=(options.max_output_bytes-std::min(binary.size(),options.max_output_bytes))/8,"expression layer coordinates exceed output bound");
      const size_t offset=binary.size();for(auto rest:frame.rest_vertices){stop(options);const auto uv=layer->paint_coordinates.at(rest);for(float f:uv){const uint32_t bits=std::bit_cast<uint32_t>(f);for(unsigned b=0;b<4;++b)binary.push_back(uint8_t(bits>>(b*8)));}}
      const int uv_view=int(j["bufferViews"].size());j["bufferViews"].push_back({{"buffer",0},{"byteOffset",offset},{"byteLength",binary.size()-offset},{"target",34962}});
      const int uv_accessor=int(j["accessors"].size());j["accessors"].push_back({{"bufferView",uv_view},{"componentType",5126},{"count",frame.rest_vertices.size()},{"type","VEC2"}});
      PaintSourceTexture paint;paint.image=layer->image;paint.wrap_s=paint.wrap_t=33071;paint.min_filter=paint.mag_filter=9729;
      const int texture=role_texture(paint);
      upper["pbrMetallicRoughness"]["baseColorFactor"]=std::array<float,4>{1/layer->paint_rgb_scale[0],1/layer->paint_rgb_scale[1],1/layer->paint_rgb_scale[2],1};
      upper["pbrMetallicRoughness"]["baseColorTexture"]={{"index",texture},{"texCoord",channel},{"extensions",{{"KHR_texture_transform",{{"scale",layer->scale},{"offset",layer->offset}}}}}};
      if(layer->shade_alias){
        // The native shared image modifies the shade sample by P/nativeRGB.
        // Keep that independent contribution and its actual shade expressions,
        // rather than reuse the moving original image or tint the paint base.
        toon["shadeMultiplyTexture"]=upper["pbrMetallicRoughness"]["baseColorTexture"];
        auto factor=toon.value("shadeColorFactor",std::array<float,3>{1,1,1});
        for(size_t k=0;k<3;++k){const double value=double(factor[k])/layer->shade_divisor[k];require(std::isfinite(value)&&value>=0&&value<=1,"expression layer shade factor exceeds unit representation");factor[k]=float(value);}
        toon["shadeColorFactor"]=factor;
      }
      upper["alphaMode"]="BLEND";upper.erase("alphaCutoff");toon["transparentWithZWrite"]=false;toon["renderQueueOffsetNumber"]=0;toon["outlineWidthMode"]="none";toon["outlineWidthFactor"]=0;
      upper["name"]=object.name+" independent paint contribution";
      // Source material extras stay on the original lower material. The upper
      // is a derived standard primitive, with no editor authority of its own.
      upper.erase("extras");(void)MToonMaterial::from_vrm1(upper,j["textures"].size());
      const int upper_material=int(j["materials"].size());j["materials"].push_back(std::move(upper));auto primitive=lower;primitive.erase("extras");primitive["material"]=upper_material;primitive["attributes"]["TEXCOORD_"+std::to_string(channel)]=uv_accessor;j["meshes"][emitted.mesh]["primitives"].push_back(std::move(primitive));
      expression_layers.push_back({emitted.material,upper_material,layer->forward_uv,layer->shade_alias,FixedPaint::Base,layer->shade_divisor});budget();
    }

    ++report.meshes;
  }
  if(!joint_blend_materials.empty()){
    // These three draws finish an opaque surface before ordinary transparency.
    // An earlier translucent draw can blend into or write depth over that
    // unfinished surface. Its spatial coverage is unknown to the exporter.
    for(const auto &mesh:j.at("meshes"))for(const auto &primitive:mesh.at("primitives")){
      stop(options);
      const int id=primitive.value("material",-1);
      if(id<0||joint_blend_materials.contains(id))continue;
      const auto &material=j.at("materials").at(id);
      if(material.value("alphaMode",std::string("OPAQUE"))!="BLEND"||!material.contains("extensions"))continue;
      const auto &extensions=material.at("extensions");
      if(!extensions.contains("VRMC_materials_mtoon"))continue;
      const auto &toon=extensions.at("VRMC_materials_mtoon");
      require(!toon.value("transparentWithZWrite",false)&&toon.value("renderQueueOffsetNumber",0)>joint_overlap_queue,
              "joint paint would interleave with an authored transparent MToon material");
    }
  }
  size_t expected = 0;
  for (size_t n = 0; n < asset.nodes.size(); ++n)
    if (asset.nodes[n].mesh >= 0)
      for (auto primitive :
           asset.meshes.at(size_t(asset.nodes[n].mesh)).primitives) {
        const auto &p = asset.primitives.at(primitive);
        require(
            ++expected <= instances.size() &&
                instances.contains({int(n), p.source_mesh, p.source_primitive}),
            "missing original mesh instance cannot be discarded");
      }
  require(expected == instances.size(), "source mesh instance set differs");
  for (size_t source = 0; source < identities.materials.size(); ++source)
    if (identities.materials[source].empty()) {
      identities.materials[source].push_back(int(j["materials"].size()));
      j["materials"].push_back(
          remap_material(original.at("materials")[source]));
    }
  auto source = original;
  source["extensions"]["VRMC_vrm"]["humanoid"] = graph.humanoid;
  if (look_at_offset)
    source["extensions"]["VRMC_vrm"]["lookAt"]["offsetFromHeadBone"] = *look_at_offset;
  auto extensions = remap_vrm1_metadata(source, identities, options.cancelled);
  if (imported_thumbnail)
    extensions.at("VRMC_vrm").at("meta")["thumbnailImage"] =
        append_image(imported_thumbnail->bytes, imported_thumbnail->mime_type, imported_thumbnail->name);
  if (model_scale != 1) convert_physics_units(extensions, model_scale, options);
  for (auto &extension : extensions.items())
    j["extensions"][extension.key()] = std::move(extension.value());
  remap_vrm1_constraints(j, source, identities, options.cancelled);
  if(!baked_shade_scales.empty()||!baked_base_responses.empty()||!prepared_uv_materials.empty()||!painted_base_materials.empty()){
    auto &metadata=j["extensions"]["VRMC_vrm"];
    if(auto definitions=metadata.find("expressions");definitions!=metadata.end())
      for(const auto *table:{"preset","custom"})if(definitions->contains(table))
        for(auto &expression:definitions->at(table)){
          if(!prepared_uv_materials.empty()&&expression.contains("textureTransformBinds"))
            for(auto &bind:expression.at("textureTransformBinds")){
              stop(options);
              if(!prepared_uv_materials.contains(bind.at("material").get<int>()))continue;
              // Use the same FLOAT values in the carrier and every target.
              // Equal terms give an exact zero delta in a binary64 consumer too.
              if(bind.contains("scale"))bind["scale"]=bind.at("scale").get<std::array<float,2>>();
              if(bind.contains("offset"))bind["offset"]=bind.at("offset").get<std::array<float,2>>();
            }
          if(expression.contains("materialColorBinds"))for(auto &bind:expression.at("materialColorBinds")){
            stop(options);
            const auto material=bind.at("material").get<int>();
            if(bind.at("type")=="color"){
              if(const auto painted=painted_base_materials.find(material);painted!=painted_base_materials.end()){
                if(painted->second){
                  const auto &response=*painted->second;
                  for(unsigned k=0;k<4;++k){
                    auto &target=bind["targetValue"][k];
                    const double factor=response.neutral[k]+response.slope[k]*(double(target.get<float>())-response.initial[k]);
                    require(std::isfinite(factor)&&factor>=-1e-7&&factor<=1+1e-7,
                            "compiled paint expression exceeds the portable unit factor range");
                    target=float(std::clamp(factor,0.,1.));
                  }
                }else bind["targetValue"]={1,1,1,1};
                continue;
              }
              const auto found=baked_base_responses.find(material);
              if(found==baked_base_responses.end())continue;
              const auto &response=*found->second;
              auto &target=bind.at("targetValue");
              for(size_t k=0;k<4;++k){
                const double value=response.neutral[k]+double(response.response[k])*(double(target.at(k).get<float>())-response.initial[k]);
                require(std::isfinite(value)&&std::abs(value)<=1e20,"compiled Bake base expression exceeds finite representation");
                target[k]=value;
              }
              continue;
            }
            if(bind.at("type")!="shadeColor")continue;
            const auto scale=baked_shade_scales.find(material);
            if(scale==baked_shade_scales.end())continue;
            auto &target=bind.at("targetValue");
            for(size_t k=0;k<scale->second.size();++k){
              const double value=target.at(k).get<double>()/scale->second[k];
              require(std::isfinite(value)&&std::abs(value)<=1e20,"compiled Bake shade expression exceeds finite representation");
              target[k]=value;
            }
          }
        }
  }
  if(!expression_layers.empty()){
    auto &definitions=j["extensions"]["VRMC_vrm"]["expressions"];
    for(const auto *table:{"preset","custom"})if(definitions.contains(table))for(auto &expression:definitions[table]){
      for(const char *kind:{"textureTransformBinds","materialColorBinds"})if(expression.contains(kind)){
        const auto original_binds=expression[kind];
        for(const auto &bind:original_binds)for(const auto &layer:expression_layers)if(bind.at("material").get<int>()==layer.lower){
          const bool material_color=std::string_view(kind)=="materialColorBinds";
          if(!material_color&&!layer.forward_uv)continue;
          if(material_color){
            const auto &type=bind.at("type");
            if(type=="outlineColor"||(type=="color"&&layer.paint!=FixedPaint::Emission)||
                (type=="emissionColor"&&layer.paint!=FixedPaint::Base))continue;
          }
          auto forwarded=bind;forwarded["material"]=layer.upper;
          if(layer.paint==FixedPaint::Emission&&material_color&&bind.at("type")=="color")forwarded["targetValue"][3]=1;
          if(layer.shade_alias&&material_color&&bind.at("type")=="shadeColor")for(size_t k=0;k<3;++k){const double value=bind.at("targetValue").at(k).get<double>()/layer.shade_divisor[k];require(std::isfinite(value)&&value>=0&&value<=1e20,"expression layer shade target exceeds finite nonnegative source representation");forwarded["targetValue"][k]=value;}
          expression[kind].push_back(std::move(forwarded));
        }
      }
    }
  }

  if(!source_emission_responses.empty()){
    auto &definitions=j.at("extensions").at("VRMC_vrm").at("expressions");
    for(const auto *table:{"preset","custom"})if(definitions.contains(table))
      for(auto &expression:definitions.at(table))if(expression.contains("materialColorBinds"))
        for(auto &bind:expression.at("materialColorBinds")){
          stop(options);
          if(bind.at("type")!="emissionColor")continue;
          const auto found=source_emission_responses.find(bind.at("material").get<int>());
          if(found==source_emission_responses.end())continue;
          auto &target=bind.at("targetValue");
          const auto &[initial,factor,response]=found->second;
          for(size_t k=0;k<3;++k){
            const double encoded=factor[k]+response[k]*(double(target.at(k).get<float>())-initial[k]);
            require(std::isfinite(encoded)&&encoded>=-.000001&&encoded<=1.000001,"painted HDR expression exceeds its portable factor range");
            target[k]=std::clamp(encoded,0.,1.);
          }
        }
  }

  auto use = [&](const J &extension) {
    auto &used = j["extensionsUsed"];
    if (!used.is_array())
      used = J::array();
    if (std::find(used.begin(), used.end(), extension) == used.end())
      used.push_back(extension);
  };
  for (const auto &extension : original.value("extensionsUsed", J::array()))
    use(extension);
  use("VRMC_vrm");
  if(std::ranges::any_of(j.at("materials"),[](const auto &material){
      const auto extensions=material.find("extensions");
      return extensions!=material.end()&&extensions->contains("KHR_materials_emissive_strength");
    }))use("KHR_materials_emissive_strength");
  if(!expression_layers.empty()||std::ranges::any_of(retained_emission,[](const auto &proof){
      return proof.uv()&&!proof.uv()->identity();
    }))use("KHR_texture_transform");
  if (original.contains("extensionsRequired"))
    j["extensionsRequired"] = original.at("extensionsRequired");
  if (original.contains("extras"))
    j["extras"] = original.at("extras");
  if (look_at_offset || (graph.fitted_rest && physics) || model_scale != 1)
    validate_vrm1_metadata(j, options.cancelled, true);
  report.meshes = objects.size();
  report.joints = joints.size();
  report.materials = j["materials"].size();
  report.diagnostics.push_back(
      "Source-version VRM1 metadata/node/material/morph identities preserved; "
      "physics and constraint simulation are not evaluated by this exporter");
  const auto finish_bakes=[&](EmissionExportPrepared &prepared,const NativeEmissionExport &owner,bool attach){
    for(auto &image:prepared.images)
      if(const auto expression=baked_emission_expressions.find(image.object);expression!=baked_emission_expressions.end())
        image.expression=expression->second;
    finish_emission_export(document,prepared,owner,options.max_output_bytes,options.cancelled,attach);
    validate_vrm1_metadata(j,options.cancelled,true);
  };
  if(physical&&(!physical->images.empty()||retained_emission.empty())){
    finish_bakes(*physical,*options.emission,true);
    for(const auto &image:physical->images)
      report.diagnostics.push_back("Exact native/FLOAT32 HDR object "+std::to_string(image.object)+
          "; measured VRM1 fallback maximum radiance error "+std::to_string(image.maximum_absolute_error));
  }
  if(std::ranges::any_of(retained_emission,[](const auto &proof){return !proof.writable_mesh();}))
    report.diagnostics.push_back("Original VRM1 HDR image, sampler, UV and emissive strength retained");
  if(source_emission_pixels)report.diagnostics.push_back("Painted VRM1 HDR emission sampled on its writable atlas with measured PNG texel error");
  if(authoring) {
    if(bakes){
      NativeEmissionExport owner;
      owner.scene=authoring->capture().scene_owner();
      owner.allow_measured_core_fallback=true;
      finish_bakes(*bakes,owner,false);
    }
    attach_native_authoring(document,authoring->capture(),options.max_output_bytes,options.cancelled);
    report.diagnostics.insert(report.diagnostics.end(),authoring->diagnostics().begin(),authoring->diagnostics().end());
    for(const auto &object:objects) if(authoring->compiled(object)) ++report.painted_materials;
    report.diagnostics.push_back("Exact native authoring Scene retained; portable typed MToon1 view is not declared lossless");
  }
  budget();
  const auto json_bytes = j.dump().size();
  require(json_bytes <= options.max_output_bytes - binary.size() &&
              json_bytes + binary.size() + 28 <= options.max_output_bytes,
          "complete GLB output bound exceeded");
  write_glb(std::move(document), path, options.cancelled,
            options.before_commit, options.create_in_directory);
  return report;
}
VrmExportReport export_vrm1(const std::vector<ObjectSurface> &objects,
    const J &original,const std::filesystem::path &path,
    const VrmExportOptions &options,EmissionExportPrepared *physical) {
  return export_vrm1_impl(objects,original,path,options,physical,nullptr);
}
VrmExportReport export_vrm1_authoring(const Vrm1AuthoringCompilation &compiled,
    const std::filesystem::path &path,const VrmExportOptions &options) {
  if(options.emission)throw std::invalid_argument("Competing native HDR and VRM1 authoring export owners");
  return export_vrm1_impl(compiled.surfaces(),compiled.original(),path,options,nullptr,&compiled);
}
} // namespace dome::detail
