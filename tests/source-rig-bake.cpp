// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/document.hpp"
#include "dome/bake-recipe.hpp"
#include "dome/color-preparation.hpp"
#include "dome/emission-native.hpp"
#include "dome/import.hpp"
#include "dome/import-image.hpp"
#include "dome/material-bindings.hpp"
#include "dome/native-authoring.hpp"
#include "dome/normal-preparation.hpp"
#include "dome/projection.hpp"
#include "dome/rig-edit.hpp"
#include "dome/skin-authoring.hpp"
#include "dome/texture-sets.hpp"
#include "dome/vrm.hpp"
#include "import-authoring-fixtures.hpp"
#include "emission-package.hpp"
#include "emission-paint-access.hpp"
#include "paint-overlay-sample.hpp"
#include "source4-baked.hpp"
#include "source-bake-normal.hpp"
#include "source-skin-world.hpp"
#ifdef DOME_TEST_DEVICE_BAKE
#include "bake-material-input.hpp"
#endif
#include <iostream>
#include <tuple>

namespace {
using namespace dome;
using Json=nlohmann::json;
size_t checks=0;
void check(bool good,const char *message) {
  if(!good)throw std::runtime_error(message);
  ++checks;
  std::cout<<"PASS "<<message<<std::endl;
}
void settled(Document &document) {
  if(!document.wait_asset()||!document.wait_mesh()||!document.frame().state->error.empty())
    throw std::runtime_error("Source rig Bake worker: "+document.frame().state->error);
}
#ifdef DOME_TEST_DEVICE_BAKE
void verify_device_normal_sampling(const SculptObject &object) {
  using namespace detail::bake_material;
  const auto normals=detail::source_bake_normals(object,{});
  check(normals.bake_normal_images()&&normals.bake_normal_images()->at(2).image,
        "The Bake donor owns a distinct MToon back-face image");
  const BakeMaterial material;
  const MaterialInput input(material,false,nullptr,false,nullptr,nullptr,false,nullptr,&normals);
  auto device=upload(input.images,input.parameters,input.transfer);
  const auto count=uint32_t(object.painted->mesh().indices.size()/3);
  constexpr std::array<float,3> weights{.19f,.37f,.44f};
  std::vector<Uv> coordinates(size_t(count)*input.transfer.coordinates.count);
  std::vector<Values> values(count);
  for(uint32_t face=0;face<count;++face){
    const size_t columns=input.transfer.coordinates.count;
    input.coordinates(object.painted->mesh(),face,weights,{},{},{},
                      std::span(coordinates).subspan(size_t(face)*columns,columns));
  }
  device->read(coordinates,values,{});
  bool separate=false;
  for(uint32_t face=0;face<count;++face){
    const auto &value=values[face];
    detail::SourceBakeNormalResolver::FilteredTextures filtered;
    std::ranges::copy(value.normal,filtered[0].begin());
    std::ranges::copy(value.mtoon_normal,filtered[1].begin());
    std::ranges::copy(value.mtoon_back_normal,filtered[2].begin());
    if(value.invalid||length(normals.with_filtered_textures(face,weights,filtered,true)[1]-
                             normals(face,weights,true)[1])>1e-5f)
      throw std::runtime_error("GPU Bake back-face sampling differs from the direct filtered normal");
    separate|=filtered[1]!=filtered[2];
  }
  check(separate,"GPU Bake reads the distinct back-face image and reproduces its filtered direction");
}
#endif
void verify_portable_pose(const ImportedAsset &asset,const ImportedPrimitive &primitive,
                          size_t node_index,const Scene &scene,bool reversed=false) {
  const auto &node=asset.nodes.at(node_index);
  const auto &skin=asset.skins.at(size_t(node.skin));
  const auto &weights=node.weights.empty()?asset.meshes.at(size_t(primitive.source_mesh)).weights:node.weights;
  const auto positions=detail::source_skin_world_positions(scene,scene.active(),AffineTransform{});
  const auto &rest=scene.active().painted->mesh();
  const auto point=[](const ImportedMatrix &m,std::array<double,3> p){
    std::array<double,3> result{};
    for(size_t k=0;k<3;++k)result[k]=m[k]*p[0]+m[4+k]*p[1]+m[8+k]*p[2]+m[12+k];
    return result;
  };
  if(!positions||primitive.mesh.indices.size()!=rest.indices.size()||
     weights.size()!=primitive.morph_targets.size())
    throw std::runtime_error("Portable pose lost its corner or morph correspondence");
  double error=0;
  for(size_t corner=0;corner<rest.indices.size();++corner){
    const auto vertex=primitive.mesh.indices.at(corner);
    const auto p=primitive.mesh.positions.at(vertex);
    std::array<double,3> rest_point{p.x,p.y,p.z},posed_point{};
    for(size_t target=0;target<weights.size();++target){
      const auto displacement=primitive.morph_targets[target].positions.at(vertex);
      rest_point[0]+=double(displacement.x)*weights[target];
      rest_point[1]+=double(displacement.y)*weights[target];
      rest_point[2]+=double(displacement.z)*weights[target];
    }
    for(const auto &set:primitive.influences)for(size_t k=0;k<4;++k){
      const auto weight=set.weights.at(vertex)[k];
      if(!weight)continue;
      const auto slot=set.joints.at(vertex)[k];
      const auto local=point(skin.inverse_bind_matrices.at(slot),rest_point);
      const auto world=point(asset.nodes.at(skin.joints.at(slot)).world,local);
      for(size_t axis=0;axis<3;++axis)posed_point[axis]+=world[axis]*weight;
    }
    const auto triangle_corner=corner%3;
    const auto native=reversed&&triangle_corner?corner-triangle_corner+3-triangle_corner:corner;
    const auto actual=positions->at(rest.indices[native]);
    error=std::max(error,std::hypot(posed_point[0]-actual.x,posed_point[1]-actual.y,posed_point[2]-actual.z));
  }
  std::cout<<"LINKED_PORTABLE_WORLD_ERROR "<<error<<std::endl;
  check(error<1e-5,"Independent glTF skin and morph evaluation reproduces the posed native corners");
}
uint32_t word(std::span<const uint8_t> bytes,size_t offset) {
  if(offset>bytes.size()||bytes.size()-offset<4)throw std::runtime_error("Invalid fixture GLB header");
  return uint32_t(bytes[offset])|(uint32_t(bytes[offset+1])<<8)|
      (uint32_t(bytes[offset+2])<<16)|(uint32_t(bytes[offset+3])<<24);
}
constexpr std::array shade_happy{.71f,.65f,.29f,1.f};
constexpr std::array shade_custom{.46f,.33f,.82f,1.f};
constexpr std::array glow_neutral{.25,0.,.13};
constexpr std::array glow_happy{.75,.75,.13,1.};
constexpr std::array glow_custom{.375,.25,.13,1.};
constexpr std::array base_neutral{.25,0.,.13,.3};
constexpr std::array base_happy{.6,.5,.13,.72};
constexpr std::array base_custom{.5,.25,.13,.48};
enum class AvatarExpression {None,Shade,Emission,Base,Uv,UvIdentity,UvDifferent,UvFolded};
bool uv_expression(AvatarExpression expression){return expression>=AvatarExpression::Uv;}
constexpr std::array uv_scale{.75f,1.125f},uv_offset{.125f,-.25f};
constexpr std::array rim_scale{.625f,.875f},rim_offset{.1875f,-.0625f};
Scene import_bake_scene(const std::filesystem::path &source,const std::filesystem::path &out,
                        bool keep_colors=false,bool shared_shade_ldr=false,bool intrinsic_normal=false,
                        bool avatar_bake=false,AvatarExpression expression=AvatarExpression::None) {
  std::ifstream file(source,std::ios::binary);
  const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(file),{}};
  const size_t bin=20+word(bytes,12);
  if(word(bytes,0)!=0x46546c67||word(bytes,16)!=0x4e4f534a||
      word(bytes,bin+4)!=0x004e4942||bin+8+word(bytes,bin)!=bytes.size())
    throw std::runtime_error("Invalid original VRM fixture");
  import_fixture::Fixture fixture;
  fixture.j=nlohmann::json::parse(bytes.begin()+20,bytes.begin()+bin);
  fixture.bin.assign(bytes.begin()+bin+8,bytes.end());
  if(avatar_bake){
    auto &extensions=fixture.j.at("extensionsUsed");
    for(const auto *name:{"VRMC_node_constraint","KHR_materials_emissive_strength"})
      extensions.erase(std::remove(extensions.begin(),extensions.end(),Json(name)),extensions.end());
    for(auto &node:fixture.j.at("nodes"))if(node.contains("extensions")){
      node["extensions"].erase("VRMC_node_constraint");
      if(node["extensions"].empty())node.erase("extensions");
    }
    auto &happy=fixture.j.at("extensions").at("VRMC_vrm").at("expressions").at("preset").at("happy");
    happy.erase("textureTransformBinds");
    happy["materialColorBinds"]={{{"material",0},{"type","rimColor"},{"targetValue",{.35f,.5f,.7f,1}}}};
    auto &material=fixture.j.at("materials").at(0);
    material.at("extensions").erase("KHR_materials_emissive_strength");
    material["extras"]=Json::array({"authored material data",17});
    material.at("pbrMetallicRoughness")["baseColorTexture"]={{"index",0}};
    material["emissiveTexture"]={{"index",2}};
    if(uv_expression(expression)){
      if(expression==AvatarExpression::UvIdentity){
        // This avatar's authored UV0 is already aligned to its 64-pixel
        // writable atlas. Its moving and fixed roles use the same accessor.
        constexpr float lo=.5f/64,hi=1-lo;
        const auto aligned=fixture.values({hi,hi,hi,lo,lo,lo,lo,hi},2,"VEC2");
        fixture.j["meshes"][0]["primitives"][0]["attributes"]["TEXCOORD_0"]=aligned;
      }
      auto &pbr=material.at("pbrMetallicRoughness");
      if(expression!=AvatarExpression::UvFolded)pbr.erase("baseColorTexture");
      pbr.erase("metallicRoughnessTexture");
      material.erase("occlusionTexture");
      material.erase("emissiveTexture");
      auto &toon=material.at("extensions").at("VRMC_materials_mtoon");
      toon["rimMultiplyTexture"]={{"index",0},{"extensions",{{"KHR_texture_transform",{{"scale",rim_scale},{"offset",rim_offset}}}}}};
      toon["parametricRimColorFactor"]={.4f,.6f,.75f};
      if(std::find(extensions.begin(),extensions.end(),Json("KHR_texture_transform"))==extensions.end())
        extensions.push_back("KHR_texture_transform");
      Json target={{"material",0}};
      if(expression!=AvatarExpression::UvIdentity){target["scale"]=uv_scale;target["offset"]=uv_offset;}
      happy["textureTransformBinds"]=Json::array({target});
      if(expression==AvatarExpression::UvDifferent)target["offset"][0]=.375f;
      fixture.j["extensions"]["VRMC_vrm"]["expressions"]["custom"]["uvAgain"]["textureTransformBinds"]=Json::array({target});
    }
    if(expression==AvatarExpression::Emission||expression==AvatarExpression::Base){
      const auto png=Image{2,2,{255,88,255,255,255,231,255,255,
                              255,29,255,255,255,172,255,255}}.png();
      while(fixture.bin.size()%4)fixture.bin.push_back(0);
      auto &views=fixture.j.at("bufferViews");
      auto &images=fixture.j.at("images");
      auto &textures=fixture.j.at("textures");
      views.push_back({{"buffer",0},{"byteOffset",fixture.bin.size()},{"byteLength",png.size()}});
      fixture.bin.insert(fixture.bin.end(),png.begin(),png.end());
      images.push_back({{"bufferView",views.size()-1},{"mimeType","image/png"}});
      textures.push_back({{"source",images.size()-1},{"sampler",1}});
      auto &custom=fixture.j["extensions"]["VRMC_vrm"]["expressions"]["custom"];
      if(expression==AvatarExpression::Emission){
        material["emissiveTexture"]={{"index",textures.size()-1}};
        material["emissiveFactor"]=glow_neutral;
        happy["materialColorBinds"].push_back({{"material",0},{"type","emissionColor"},{"targetValue",glow_happy}});
        custom["glowControl"]["materialColorBinds"]={{{"material",0},{"type","emissionColor"},{"targetValue",glow_custom}}};
      }else{
        material["pbrMetallicRoughness"]["baseColorTexture"]={{"index",textures.size()-1}};
        material["pbrMetallicRoughness"]["baseColorFactor"]=base_neutral;
        material["alphaMode"]="BLEND";
        happy["materialColorBinds"].push_back({{"material",0},{"type","color"},{"targetValue",base_happy}});
        custom["baseControl"]["materialColorBinds"]={{{"material",0},{"type","color"},{"targetValue",base_custom}}};
      }
    }
    if(expression==AvatarExpression::Shade){
      auto &toon=material.at("extensions").at("VRMC_materials_mtoon");
      toon["shadeMultiplyTexture"]=material.at("pbrMetallicRoughness").at("baseColorTexture");
      toon["shadeColorFactor"]={.0001f,0,.64f};
      material["pbrMetallicRoughness"]["baseColorFactor"]={.73f,.56f,.81f,1.f};
      happy["materialColorBinds"].push_back({{"material",0},{"type","shadeColor"},{"targetValue",shade_happy}});
      auto &expressions=fixture.j["extensions"]["VRMC_vrm"]["expressions"];
      expressions["custom"]["shadowControl"]["materialColorBinds"]={
          {{"material",0},{"type","shadeColor"},{"targetValue",shade_custom}}};
    }
  }
  if(!keep_colors)for(auto &mesh:fixture.j.at("meshes"))for(auto &part:mesh.at("primitives"))
    part.at("attributes").erase("COLOR_0");
  if(shared_shade_ldr){
    auto &material=fixture.j.at("materials").at(0);
    material.at("extensions").erase("KHR_materials_emissive_strength");
    material.at("extensions").at("VRMC_materials_mtoon")["shadeMultiplyTexture"]=
        material.at("pbrMetallicRoughness").at("baseColorTexture");
  }
  if(intrinsic_normal){
    Image image{4,4,std::vector<uint8_t>(64)};
    for(size_t at=0;at<16;++at){
      image.rgba[at*4]=uint8_t(142+(uv_expression(expression)?0:at*3));
      image.rgba[at*4+1]=uint8_t(103+(uv_expression(expression)?0:at*2));
      image.rgba[at*4+2]=image.rgba[at*4+3]=255;
    }
    const auto png=image.png();
    while(fixture.bin.size()%4)fixture.bin.push_back(0);
    auto &views=fixture.j.at("bufferViews");
    views.push_back({{"buffer",0},{"byteOffset",fixture.bin.size()},{"byteLength",png.size()}});
    fixture.bin.insert(fixture.bin.end(),png.begin(),png.end());
    auto &images=fixture.j.at("images");
    images.push_back({{"bufferView",views.size()-1},{"mimeType","image/png"}});
    auto &textures=fixture.j.at("textures");
    textures.push_back({{"source",images.size()-1},{"sampler",1}});
    fixture.j.at("materials").at(0)["normalTexture"]={{"index",textures.size()-1},{"scale",.8f}};
  }
  const auto input=out/(keep_colors?"colored-source.vrm":"source.vrm");
  fixture.save(input);
  Scene empty;empty.active().visible=false;
  ImportAuthoringOptions options;options.prepare_texture_atlas=true;options.paint_resolution=64;
  auto imported=prepare_authoring_import(empty,input,options);
  for(const auto id:imported.objects)imported.scene.object(id).visible=id==imported.objects.front();
  auto &target=imported.scene.object(imported.objects.front());
  imported.scene.select(target.id);
  auto &paint=*target.painted;
  const auto &mesh=paint.mesh();
  const auto a=mesh.positions[mesh.indices[0]],b=mesh.positions[mesh.indices[1]],c=mesh.positions[mesh.indices[2]];
  Brush brush;brush.from=brush.to=(a+b+c)/3;brush.normal=normalized(cross(b-a,c-a));brush.radius=.025f;
  PaintSettings ink;ink.color={.2f,.82f,.55f,.6f};ink.front_only=false;
  paint.begin_stroke();paint.stamp(brush,ink);
  check(paint.end_stroke(),"Paint on the original writable atlas gives the posed Bake an independent editable layer to keep");
  return std::move(imported.scene);
}
void verify_prepared_avatar_shade(const Scene &scene,const Json &gltf,std::span<const uint8_t> bytes,
    const Json &front,const Json &back,size_t front_id,size_t back_id) {
  const auto &object=scene.active();
  const auto &paint=*object.painted;
  const auto source_shade=object.material_bindings->material.parameters.shade_color;
  const auto &expressions=gltf.at("extensions").at("VRMC_vrm").at("expressions");
  const auto &a=front.at("extensions").at("VRMC_materials_mtoon");
  const auto &b=back.at("extensions").at("VRMC_materials_mtoon");
  check(a.at("shadeMultiplyTexture")==b.at("shadeMultiplyTexture")&&
        a.at("shadeColorFactor")==b.at("shadeColorFactor")&&a.at("shadeColorFactor").at(1)==0,
        "Both MToon sides retain one shared shade coefficient atlas and a neutral zero channel");
  const auto targets=[&](const Json &expression,size_t material){
    const auto &binds=expression.at("materialColorBinds");
    const auto bind=std::ranges::find_if(binds,[&](const auto &item){return item.at("material")==material&&item.at("type")=="shadeColor";});
    if(bind==binds.end())throw std::runtime_error("Prepared avatar lost an authored shade binding");
    return bind->at("targetValue").get<std::array<double,4>>();
  };
  const auto &happy=expressions.at("preset").at("happy"),&custom=expressions.at("custom").at("shadowControl");
  const auto happy_factor=targets(happy,front_id),custom_factor=targets(custom,front_id);
  check(happy_factor==targets(happy,back_id)&&custom_factor==targets(custom,back_id)&&
        happy_factor[1]>1&&happy_factor[3]==1&&custom_factor[3]==1,
        "Preset and custom shade bindings reach both sides with their scaled RGB and original alpha");
  const auto &texture=gltf.at("textures").at(a.at("shadeMultiplyTexture").at("index").get<size_t>());
  const auto &image=gltf.at("images").at(texture.at("source").get<size_t>());
  const auto &view=gltf.at("bufferViews").at(image.at("bufferView").get<size_t>());
  const auto offset=28+word(bytes,12)+view.value("byteOffset",size_t(0));
  const auto shade=decode_projection_png(bytes.subspan(offset,view.at("byteLength").get<size_t>()));
  const auto resolution=paint.resolution();
  check(shade.width==resolution&&shade.height==resolution,"Expression shade uses the existing Bake atlas resolution");
  const auto packet=detail::PaintOverlayFactory::capture_paired_bake(paint,paint.normal_projection());
  const auto padding=detail::EmissionExportAccess::writable_padding(paint);
  const auto &source=paint.source_maps()->color;
  const auto initial=a.at("shadeColorFactor").get<std::array<double,3>>();
  const std::array original{source_shade.x,source_shade.y,source_shade.z};
  constexpr std::array weights{std::array{0.,0.},std::array{1.,0.},std::array{0.,1.},std::array{.4,.6},std::array{.8,.7}};
  const auto linear=[](double srgb){return srgb<=.04045?srgb/12.92:std::pow((srgb+.055)/1.055,2.4);};
  size_t uncovered=0,partial=0,full=0;
  double error=0,green=0;
  for(size_t texel=0;texel<padding.size();++texel){
    if(padding[texel]!=int32_t(texel))continue;
    const auto uv=detail::EmissionExportAccess::writable_source_uv(paint,paint.mesh().uv,texel);
    const auto background=sample_source_texture(source,uv[0],uv[1],true);
    const auto contribution=detail::sample_overlay_texel_owner(*packet,texel,false).values;
    const auto cover=paint.baked()->coverage.at(texel);
    uncovered+=cover==0;
    partial+=cover>0&&cover<255;
    full+=cover==255;
    for(size_t channel=0;channel<3;++channel){
      const auto base=object.material.color[channel];
      const double coefficient=background[channel]*(1.-contribution[3][0])+contribution[0][channel]/(base==0?1:base);
      const double sampled=linear(shade.rgba.at(4*texel+channel)/255.);
      for(const auto &weight:weights){
        const auto evaluate=[&](double rest,double target_a,double target_b){return rest+weight[0]*(target_a-rest)+weight[1]*(target_b-rest);};
        const auto expected=coefficient*evaluate(original[channel],shade_happy[channel],shade_custom[channel]);
        const auto actual=sampled*evaluate(initial[channel],happy_factor[channel],custom_factor[channel]);
        error=std::max(error,std::abs(actual-expected));
        if(channel==1)green=std::max(green,actual);
      }
    }
  }
  std::cout<<"PREPARED_SHADE_ERROR "<<error<<" green_peak="<<green<<" uncovered="<<uncovered
           <<" partial="<<partial<<" full="<<full<<std::endl;
  check(error<.009&&green>.1&&uncovered>0&&partial>0&&full>0,
        "Independent shade evaluation preserves mixed expression weights and activates the zero channel across Bake coverage");
}
void verify_prepared_avatar_glow(const SculptObject &object,const Json &gltf,std::span<const uint8_t> bytes,
    const Json &front,const Json &back,size_t front_id,size_t back_id){
  const auto &expressions=gltf.at("extensions").at("VRMC_vrm").at("expressions");
  const auto targets=[&](const Json &expression,size_t material){
    const auto &binds=expression.at("materialColorBinds");
    const auto bind=std::ranges::find_if(binds,[&](const auto &item){
      return item.at("material")==material&&item.at("type")=="emissionColor";
    });
    if(bind==binds.end())throw std::runtime_error("Prepared avatar lost a glow binding");
    return bind->at("targetValue").get<std::array<double,4>>();
  };
  const auto &happy=expressions.at("preset").at("happy"),&custom=expressions.at("custom").at("glowControl");
  const auto a=targets(happy,front_id),b=targets(custom,front_id);
  const auto neutral=front.at("emissiveFactor").get<std::array<double,3>>();
  const auto strength=front.at("extensions").at("KHR_materials_emissive_strength").at("emissiveStrength").get<double>();
  check(a==targets(happy,back_id)&&b==targets(custom,back_id)&&neutral[1]==0&&a[1]>0&&
        a[2]==neutral[2]&&b[2]==neutral[2]&&front.at("emissiveFactor")==back.at("emissiveFactor")&&strength>1,
        "Both MToon sides animate the neutral-zero emission channel and keep their independent static HDR channel");
  const auto &tex=gltf.at("textures").at(front.at("emissiveTexture").at("index").get<size_t>());
  const auto &image=gltf.at("images").at(tex.at("source").get<size_t>());
  const auto &view=gltf.at("bufferViews").at(image.at("bufferView").get<size_t>());
  const auto atlas=decode_projection_png(bytes.subspan(28+word(bytes,12)+view.value("byteOffset",size_t(0)),
      view.at("byteLength").get<size_t>()));
  const auto &paint=*object.painted;
  const auto padding=detail::EmissionExportAccess::writable_padding(paint);
  const auto &source=object.material_bindings->roles[size_t(MToonSlot::Emission)];
  constexpr std::array weights{std::array{0.,0.},std::array{1.,0.},std::array{0.,1.},std::array{.35,.65},std::array{.85,.75}};
  double error=0;
  size_t responsive=0,opaque=0;
  for(size_t i=0;i<padding.size();++i){
    if(padding[i]!=int32_t(i))continue;
    const auto native=paint.baked()->emission_field->texel(i);
    const auto uv=detail::EmissionExportAccess::writable_source_uv(paint,paint.mesh().uv,i);
    const auto source_color=sample_source_texture(source,uv[0],uv[1],true);
    responsive+=native.coverage<1;opaque+=native.coverage==1;
    for(const auto &weight:weights)for(size_t k=0;k<3;++k){
      const auto mix=[&](double rest,double first,double second){return rest+weight[0]*(first-rest)+weight[1]*(second-rest);};
      const double code=atlas.rgba.at(4*i+k)/255.;
      const double texel=code<=.04045?code/12.92:std::pow((code+.055)/1.055,2.4);
      const double expected=native.absolute[k]+(1-native.coverage)*source_color[k]*mix(glow_neutral[k],glow_happy[k],glow_custom[k]);
      const double actual=texel*strength*mix(neutral[k],a[k],b[k]);
      error=std::max(error,std::abs(actual-expected));
    }
  }
  std::cout<<"PREPARED_EMISSION_ERROR "<<error<<" responsive="<<responsive<<" opaque="<<opaque<<std::endl;
  check(error<.025&&responsive>0&&opaque>0,
        "The portable expression reproduces proportional fixed glow and both animated channels across Bake coverage");
}
void verify_prepared_avatar_base(const SculptObject &object,const Json &gltf,std::span<const uint8_t> bytes,
    const Json &front,const Json &back,size_t front_id,size_t back_id){
  const auto &expressions=gltf.at("extensions").at("VRMC_vrm").at("expressions");
  const auto targets=[&](const Json &expression,size_t material){
    const auto &binds=expression.at("materialColorBinds");
    const auto bind=std::ranges::find_if(binds,[&](const auto &item){
      return item.at("material")==material&&item.at("type")=="color";
    });
    if(bind==binds.end())throw std::runtime_error("Prepared avatar lost a base color binding");
    return bind->at("targetValue").get<std::array<double,4>>();
  };
  const auto &happy=expressions.at("preset").at("happy"),&custom=expressions.at("custom").at("baseControl");
  const auto a=targets(happy,front_id),b=targets(custom,front_id);
  const auto &pbr=front.at("pbrMetallicRoughness"),&back_pbr=back.at("pbrMetallicRoughness");
  const auto &texture_info=pbr.at("baseColorTexture");
  const auto neutral=pbr.at("baseColorFactor").get<std::array<double,4>>();
  const bool masked=object.material.alpha==Material::AlphaMode::Mask;
  check(a==targets(happy,back_id)&&b==targets(custom,back_id)&&neutral[1]==0&&a[1]>0&&a[2]==neutral[2]&&
        a[3]!=neutral[3]&&pbr.at("baseColorFactor")==back_pbr.at("baseColorFactor")&&
        texture_info==back_pbr.at("baseColorTexture")&&front.at("alphaMode")==Json(masked?"MASK":"BLEND"),
        "Both sides keep the same base atlas, alpha mode and remapped expression endpoints");
  const auto &tex=gltf.at("textures").at(texture_info.at("index").get<size_t>());
  const auto &image=gltf.at("images").at(tex.at("source").get<size_t>());
  const auto &view=gltf.at("bufferViews").at(image.at("bufferView").get<size_t>());
  const auto atlas=decode_projection_png(bytes.subspan(28+word(bytes,12)+view.value("byteOffset",size_t(0)),
      view.at("byteLength").get<size_t>()));
  const auto &paint=*object.painted;
  const auto padding=detail::EmissionExportAccess::writable_padding(paint);
  const auto &source=paint.source_maps()->color;
  const auto linear=[](double srgb){return srgb<=.04045?srgb/12.92:std::pow((srgb+.055)/1.055,2.4);};
  constexpr std::array weights{std::array{0.,0.},std::array{1.,0.},std::array{0.,1.},std::array{.35,.65},std::array{.85,.75}};
  double rgb_error=0,alpha_error=0;
  size_t responsive=0,fully_covered=0;
  for(size_t i=0;i<padding.size();++i){
    if(padding[i]!=int32_t(i))continue;
    const double coverage=paint.baked()->coverage.at(i)/255.;
    responsive+=coverage<1;fully_covered+=coverage==1;
    const auto uv=detail::EmissionExportAccess::writable_source_uv(paint,paint.mesh().uv,i);
    const auto source_color=sample_source_texture(source,uv[0],uv[1],true);
    for(const auto &weight:weights)for(size_t k=0;k<4;++k){
      const auto mix=[&](double rest,double first,double second){return rest+weight[0]*(first-rest)+weight[1]*(second-rest);};
      const double code=atlas.rgba.at(4*i+k)/255.;
      const double fixed=paint.baked()->maps.color.rgba.at(4*i+k)/255.;
      const double expected=coverage*(k==3?fixed:linear(fixed))+
          (1-coverage)*source_color[k]*mix(base_neutral[k],base_happy[k],base_custom[k]);
      const double actual=(k==3?code:linear(code))*mix(neutral[k],a[k],b[k]);
      auto &error=k==3?alpha_error:rgb_error;
      error=std::max(error,std::abs(actual-expected));
      if(k==3&&masked&&(expected<object.material.alpha_cutoff||actual<object.material.alpha_cutoff))
        throw std::runtime_error("Prepared masked base expression changed admitted visibility");
    }
  }
  std::cout<<"PREPARED_BASE_ERROR rgb="<<rgb_error<<" alpha="<<alpha_error
           <<" responsive="<<responsive<<" full="<<fully_covered<<" masked="<<masked<<std::endl;
  check(rgb_error<.008&&alpha_error<.004&&responsive>0&&(masked||fully_covered>0),
        "The portable base expression reproduces mixed RGB and alpha weights across the existing Bake atlas");
}
void verify_prepared_avatar_uv(const Scene &scene,const ImportedPrimitive &part,const Json &material,
    const Json &metadata,size_t material_id,bool reversed){
  const auto &object=scene.active();
  const auto &appearance=*object.appearance;
  const auto &original=appearance.asset->primitives;
  const auto before=std::ranges::find_if(original,[&](const auto &part){
    return part.source_mesh==appearance.source_mesh&&part.source_primitive==appearance.source_primitive;
  });
  if(before==original.end())throw std::runtime_error("Prepared avatar lost the original primitive in its test fixture");
  const auto &native=object.painted->mesh();
  const auto &expressions=metadata.at("expressions");
  const auto &happy=expressions.at("preset").at("happy"),&custom=expressions.at("custom").at("uvAgain");
  const auto target=[&](const Json &expression){
    const auto &binds=expression.at("textureTransformBinds");
    const auto match=std::ranges::find_if(binds,[&](const auto &bind){return bind.at("material")==material_id;});
    if(match==binds.end())throw std::runtime_error("Prepared avatar lost a genuine UV expression target");
    return *match;
  };
  const auto a=target(happy),b=target(custom);
  const auto a_scale=a.value("scale",std::array{1.f,1.f}),b_scale=b.value("scale",std::array{1.f,1.f});
  const auto a_offset=a.value("offset",std::array{0.f,0.f}),b_offset=b.value("offset",std::array{0.f,0.f});
  using Uv=std::array<float,2>;
  struct View {unsigned coordinate;Uv scale,offset;};
  const auto view=[](const Json &info){
    const auto transform=info.value("extensions",Json::object()).value("KHR_texture_transform",Json::object());
    return View{transform.value("texCoord",info.value("texCoord",0u)),transform.value("scale",Uv{1,1}),transform.value("offset",Uv{})};
  };
  const auto &pbr=material.at("pbrMetallicRoughness");
  const auto atlas=view(pbr.at("baseColorTexture"));
  const auto fallback=pbr.at("baseColorTexture").value("texCoord",0u);
  const auto rim=view(material.at("extensions").at("VRMC_materials_mtoon").at("rimMultiplyTexture"));
  const bool stock=atlas.coordinate==0&&rim.coordinate==0;
  check(atlas.scale==a_scale&&atlas.scale==b_scale&&atlas.offset==a_offset&&atlas.offset==b_offset&&
        rim.scale==rim_scale&&rim.offset==rim_offset,
        "The compiled atlas has zero UV expression delta while the rim retains its authored source transform");
  for(const auto *info:{&pbr.at("metallicRoughnessTexture"),&material.at("normalTexture"),
                        &material.at("emissiveTexture"),&material.at("occlusionTexture")}){
    const auto role=view(*info);
    if(info->value("texCoord",0u)!=fallback||role.coordinate!=atlas.coordinate||
       role.scale!=atlas.scale||role.offset!=atlas.offset)
      throw std::runtime_error("Prepared avatar atlas roles disagree on their fixed coordinate carrier");
  }
  const auto coordinates=[&](unsigned channel)->const std::vector<Uv>&{
    if(channel==0)return part.mesh.uv;
    if(channel==1)return part.uv1;
    return part.extra_uv_sets.at(channel);
  };
  constexpr std::array weights{std::array{0.,0.},std::array{.25,.35},std::array{.8,.6},std::array{1.,1.}};
  constexpr std::array bary{.25,.3125,.4375};
  double atlas_error=0,rim_error=0,motion=0;
  for(size_t face=0;face<native.indices.size()/3;++face)for(size_t k=0;k<2;++k){
    double authored=0,writable=0,encoded=0,rim_coordinate=0;
    for(size_t c=0;c<3;++c){
      const auto vertex=native.indices.at(3*face+(reversed&&c?3-c:c));
      const auto emitted=part.mesh.indices.at(3*face+c);
      if(coordinates(fallback).at(emitted)!=native.uv.at(vertex))
        throw std::runtime_error("The glTF fallback lost the original Bake coordinates");
      authored+=before->mesh.uv.at(appearance.source_vertices.at(vertex))[k]*bary[c];
      writable+=native.uv.at(vertex)[k]*bary[c];
      encoded+=coordinates(atlas.coordinate).at(emitted)[k]*bary[c];
      rim_coordinate+=coordinates(rim.coordinate).at(emitted)[k]*bary[c];
    }
    for(const auto &weight:weights){
      const auto transform=[&](const View &role,double uv){
        const double scale=role.scale[k]+(a_scale[k]-role.scale[k])*weight[0]+(b_scale[k]-role.scale[k])*weight[1];
        const double shift=role.offset[k]+(a_offset[k]-role.offset[k])*weight[0]+(b_offset[k]-role.offset[k])*weight[1];
        return uv*scale+shift;
      };
      const auto actual=transform(rim,rim_coordinate),expected=transform(View{0,rim_scale,rim_offset},authored);
      atlas_error=std::max(atlas_error,std::abs(transform(atlas,encoded)-writable));
      rim_error=std::max(rim_error,std::abs(actual-expected));
      motion=std::max(motion,std::abs(actual-(rim_coordinate*rim_scale[k]+rim_offset[k])));
    }
  }
  std::cout<<"PREPARED_UV_ERROR atlas="<<atlas_error<<" authored="<<rim_error<<" moving="<<motion<<" uv0="<<stock<<std::endl;
  check(atlas_error<1e-6&&rim_error<1e-6&&motion>.03&&stock==(a_scale==Uv{1,1}&&a_offset==Uv{}),
        "An independent glTF decode preserves fixed and moving UV samples over weighted expressions on each face");
}
void verify_archive_free_uv(const Json &gltf,const std::vector<uint8_t> &bytes,
    const std::filesystem::path &out,size_t front,size_t back) {
  import_fixture::Fixture fixture;
  fixture.j=gltf;
  fixture.j.erase("extras");
  fixture.bin.assign(bytes.begin()+28+word(bytes,12),bytes.end());
  const auto path=out/"archive-free-source.vrm";
  fixture.save(path);
  Scene empty;
  empty.active().visible=false;
  ImportAuthoringOptions options;
  options.paint_resolution=64;
  for(const bool prepare_atlas:{false,true}){
    options.prepare_texture_atlas=prepare_atlas;
    auto imported=prepare_authoring_import(empty,path,options);
    const auto encoded=imported.scene.encode();
    const auto reopened=Scene::decode(encoded);
    size_t split=0;
    for(const auto id:imported.objects){
      const auto &object=reopened.object(id);
      if(!object.appearance||
         (object.appearance->source_material!=int(front)&&object.appearance->source_material!=int(back)))
        continue;
      const auto &material=object.material_bindings->material;
      const auto &normal=material.textures[size_t(MToonSlot::Normal)];
      const auto &rim=material.textures[size_t(MToonSlot::Rim)];
      check(normal.transform_texcoord>=2&&rim.texcoord>=2&&rim.texcoord!=unsigned(normal.transform_texcoord)&&
            object.deformation&&object.deformation->skin&&object.painted->source_sampling_prepared()==prepare_atlas,
            "Archive-free Import Mesh keeps the distinct normal and rim coordinate sets and skin");
      ++split;
    }
    check(split==2&&reopened.encode()==encoded,
          "Both imported MToon sides survive exact native save and reopen");
  }
  auto &material=fixture.j.at("materials").at(front);
  material["extensions"]["VRMC_materials_mtoon"]["rimMultiplyTexture"]["extensions"]["KHR_texture_transform"]["texCoord"]=7;
  fixture.save(out/"missing-typed-uv.vrm");
  bool refused=false;
  try{(void)prepare_authoring_import(empty,out/"missing-typed-uv.vrm",options);}
  catch(const std::exception &error){
    refused=std::string_view(error.what()).find("requires original TEXCOORD_7")!=std::string_view::npos;
  }
  check(refused,"Archive-free Import Mesh rejects a missing typed UV set before atlas preparation");

  // Use the same authored attributes with a unit-range emission factor so
  // this exercise isolates portable normal sampling from HDR preparation.
  fixture.j=gltf;
  fixture.j.erase("extras");
  constexpr auto strength="KHR_materials_emissive_strength";
  for(auto &entry:fixture.j.at("materials"))if(entry.contains("extensions"))entry["extensions"].erase(strength);
  for(const auto *table:{"extensionsUsed","extensionsRequired"})if(fixture.j.contains(table)){
    auto &list=fixture.j[table];
    list.erase(std::remove(list.begin(),list.end(),Json(strength)),list.end());
    if(list.empty())fixture.j.erase(table);
  }
  const auto ldr=out/"archive-free-reexport-ldr.vrm";
  fixture.save(ldr);
  const auto emission_record=[](const Json &json,const std::vector<uint8_t> &glb,const Json &entry){
    auto info=entry.at("emissiveTexture");
    const auto &texture=json.at("textures").at(info.at("index").get<size_t>());
    info.erase("index");
    const auto &image=json.at("images").at(texture.at("source").get<size_t>());
    const auto &view=json.at("bufferViews").at(image.at("bufferView").get<size_t>());
    const auto start=28+word(glb,12)+view.value("byteOffset",size_t(0));
    const auto length=view.at("byteLength").get<size_t>();
    if(start>glb.size()||length>glb.size()-start)throw std::runtime_error("Source emission image exceeds its GLB");
    const auto sampler=texture.contains("sampler")?json.at("samplers").at(texture.at("sampler").get<size_t>()):Json::object();
    return std::tuple{entry.at("emissiveFactor"),entry.at("extensions").at("KHR_materials_emissive_strength"),
        std::move(info),image.at("mimeType"),std::array{sampler.value("wrapS",10497),sampler.value("wrapT",10497),
            sampler.value("minFilter",0),sampler.value("magFilter",0)},
        std::vector<uint8_t>(glb.begin()+start,glb.begin()+start+length)};
  };
  const auto expected_emission=emission_record(gltf,bytes,gltf.at("materials").at(front));
  for(const auto &input:{ldr,path})for(const bool prepare_atlas:{false,true}){
    const bool hdr=input==path;
    options.prepare_texture_atlas=prepare_atlas;
    auto imported=prepare_authoring_import(empty,input,options);
    auto subset=detail::emission_export_subset(imported.scene,imported.objects);
    Document document;
    document.replace(imported.scene);
    settled(document);
    for(const bool editable:{false,true}){
      const auto target=out/(std::string(hdr?"hdr-":"")+(prepare_atlas?"prepared-":"raw-")+
                             (editable?"reexport-editable.vrm":"reexport-standard.vrm"));
      document.export_asset(target,editable?AssetExportFormat::EditableAvatar256:AssetExportFormat::Avatar).get();
      std::ifstream stream(target,std::ios::binary);
      const std::vector<uint8_t> saved{std::istreambuf_iterator<char>(stream),{}};
      const auto json=Json::parse(saved.begin()+20,saved.begin()+20+word(saved,12));
      size_t roles=0;
      for(const auto &entry:json.at("materials")){
        const auto ext=entry.value("extensions",Json::object()).value("VRMC_materials_mtoon",Json::object());
        if(!ext.contains("rimMultiplyTexture")||!entry.contains("normalTexture"))continue;
        const auto normal=entry.at("normalTexture").value("extensions",Json::object()).value("KHR_texture_transform",Json::object());
        const auto &rim=ext.at("rimMultiplyTexture");
        if(normal.value("texCoord",0u)<2||rim.value("texCoord",0u)<2)continue;
        if(hdr&&emission_record(json,saved,entry)!=expected_emission)
          throw std::runtime_error("HDR re-export changed the authored radiance factors, image or sampler");
        ++roles;
      }
      check(roles==2,"Both archive-free VRM export modes preserve the transformed normal and separate rim selectors");
      const auto recovery=extract_native_authoring(saved);
      check(editable?recovery&&recovery->encode()==subset.encode():!recovery,
            "The transformed-normal export preserves its declared package scope");
      if(hdr)check(!extract_native_emission(saved),"Original HDR re-export keeps exact image and factors without a raster package");
      check(document.copy_scene().encode()==imported.scene.encode(),"VRM export leaves the working scene unchanged");
      if(!hdr&&!editable&&!prepare_atlas){
        auto surfaces=imported.scene.export_surfaces();
        auto part=std::ranges::find_if(surfaces,[&](const auto &surface){
          return surface.appearance&&surface.appearance->source_material==int(front);
        });
        if(part==surfaces.end())throw std::runtime_error("Missing transformed normal fault fixture");
        auto binding=std::make_shared<SourceMaterialBindings>(*part->material_bindings);
        auto frames=std::make_shared<NormalFrameSet>(*binding->normal_frames);
        auto forged=std::make_shared<NormalFrames>(*frames->pbr);
        forged->tangents.front()[3]*=-1;
        frames->pbr=frames->mtoon=std::move(forged);
        binding->normal_frames=std::move(frames);
        part->material_bindings=std::move(binding);
        bool rejected=false;
        try{(void)export_vrm(surfaces,target);}
        catch(const std::invalid_argument &error){
          rejected=std::string_view(error.what()).find("differs from the original attribute")!=std::string_view::npos;
        }
        std::ifstream before(target,std::ios::binary);
        const std::vector<uint8_t> untouched{std::istreambuf_iterator<char>(before),{}};
        check(rejected&&untouched==saved,"Replacing both normal frames cannot bypass the original attribute proof or overwrite a VRM");
      }
      if(hdr&&editable&&prepare_atlas){
        const auto part=std::ranges::find_if(imported.objects,[&](uint64_t id){
          return imported.scene.object(id).appearance->source_material==int(front);
        });
        if(part==imported.objects.end())throw std::runtime_error("Missing original HDR paint fixture");
        auto hidden=imported.scene.snapshot();
        auto paint=hidden.object(*part).painted->snapshot();
        hidden.object(*part).painted=paint;
        const auto &mesh=paint->mesh();
        const auto a=mesh.positions[mesh.indices[0]],b=mesh.positions[mesh.indices[1]],c=mesh.positions[mesh.indices[2]];
        Brush spot;spot.from=spot.to=(a+b+c)/3;spot.normal=normalized(cross(b-a,c-a));spot.radius=.025f;
        PaintSettings ink;ink.channel=PaintChannel::Emission;ink.emission_units=PaintEmissionUnits::Physical;
        ink.emission={7,.005f,4};ink.front_only=false;
        paint->add_layer("Hidden physical paint");paint->begin_stroke();paint->stamp(spot,ink);
        check(paint->end_stroke()&&paint->has_physical_emission(),"The HDR fixture owns real FLOAT emission paint");
        paint->layer_properties("Hidden physical paint",false,.375f);
        document.replace(hidden);settled(document);
        const auto hidden_path=out/"hdr-hidden-editable.vrm";
        document.export_asset(hidden_path,AssetExportFormat::EditableAvatar256).get();
        auto hidden_subset=detail::emission_export_subset(hidden,imported.objects);
        check(Scene::load(hidden_path).encode()==hidden_subset.encode(),
              "Editable HDR export retains hidden FLOAT paint and its exact native scene");
        std::ifstream prior(hidden_path,std::ios::binary);
        const std::vector<uint8_t> hidden_bytes{std::istreambuf_iterator<char>(prior),{}};
        const auto hidden_json=Json::parse(hidden_bytes.begin()+20,hidden_bytes.begin()+20+word(hidden_bytes,12));
        const auto preserved=std::ranges::count_if(hidden_json.at("materials"),[&](const auto &entry){
          return entry.contains("emissiveTexture")&&entry.value("extensions",Json::object()).contains(strength)&&
              emission_record(hidden_json,hidden_bytes,entry)==expected_emission;
        });
        check(preserved==2,"Hidden FLOAT paint leaves the portable original HDR image and strength intact");
      }
    }
  }

  enum class PaintCase {
    Static, Color, SharedUv, StripedUv, MovingSource, ConflictingUv,
    SeparateColor, SeparateMotion, PatternedBase, UndersampledBase,
    Mixed, MovingOrm, BlankMixed, PaintedColor, SharedPaintedShade, SeparatePaintedColor,
    MaskPaintedColor, MovingPaintedColor, AnimatedPaintedColor, CrossingPaintedMask,
    FittedColor, FittedRed, FittedBlend, FittedMask, FittedSeparateHdr, FittedMaskCrossing,
    AnimatedDielectric, AnimatedPureMetal, MippedDielectric, JointDielectric, JointPureMetal, JointMovingBase, JointDepthWriting
  };
  const std::pair<PaintCase,const char *> cases[]{
    {PaintCase::Static,"static"},{PaintCase::Color,"expression"},
    {PaintCase::SharedUv,"shared-uv"},{PaintCase::StripedUv,"striped-uv"},
    {PaintCase::MovingSource,"moving-uv"},{PaintCase::ConflictingUv,"conflicting-uv"},
    {PaintCase::SeparateColor,"separate-color"},{PaintCase::SeparateMotion,"separate-motion"},
    {PaintCase::PatternedBase,"patterned-base"},{PaintCase::UndersampledBase,"undersampled-base"},
    {PaintCase::Mixed,"mixed-orm"},{PaintCase::MovingOrm,"moving-orm"},{PaintCase::BlankMixed,"blank-mixed"},
    {PaintCase::PaintedColor,"mixed-color"},{PaintCase::SharedPaintedShade,"mixed-shade"},
    {PaintCase::SeparatePaintedColor,"mixed-color-separate"},{PaintCase::MaskPaintedColor,"mixed-color-mask"},
    {PaintCase::MovingPaintedColor,"moving-painted-color"},{PaintCase::AnimatedPaintedColor,"animated-painted-color"},
    {PaintCase::CrossingPaintedMask,"crossing-painted-mask"},
    {PaintCase::FittedColor,"fitted-color"},{PaintCase::FittedRed,"fitted-red"},{PaintCase::FittedBlend,"fitted-blend"},
    {PaintCase::FittedMask,"fitted-mask"},{PaintCase::FittedSeparateHdr,"fitted-separate-hdr"},
    {PaintCase::FittedMaskCrossing,"fitted-mask-crossing"},
    {PaintCase::AnimatedDielectric,"animated-dielectric"},{PaintCase::AnimatedPureMetal,"animated-pure-metal"},
    {PaintCase::MippedDielectric,"mipped-dielectric"},
    {PaintCase::JointDielectric,"joint-dielectric"},{PaintCase::JointPureMetal,"joint-pure-metal"},
    {PaintCase::JointMovingBase,"joint-moving-base"},{PaintCase::JointDepthWriting,"joint-depth-writing"}
  };
  for(const auto &[test,label]:cases){
    const bool blank=test==PaintCase::BlankMixed;
    const bool mixed=test>=PaintCase::Mixed;
    const bool painted_color=test>=PaintCase::PaintedColor;
    const bool fitted=test>=PaintCase::FittedColor&&test<=PaintCase::FittedMaskCrossing;
    const bool fitted_red=test==PaintCase::FittedRed;
    const bool fitted_alpha=test==PaintCase::FittedBlend||test==PaintCase::FittedMask||test==PaintCase::FittedMaskCrossing;
    const bool independent_color=test>=PaintCase::AnimatedDielectric;
    const bool mipped=test==PaintCase::MippedDielectric;
    const bool joint=test>=PaintCase::JointDielectric;
    const bool pure_metal=test==PaintCase::AnimatedPureMetal||test==PaintCase::JointPureMetal;
    const bool shared_shade=test==PaintCase::SharedPaintedShade||pure_metal||test==PaintCase::FittedBlend;
    const bool masked_base=test==PaintCase::MaskPaintedColor||test==PaintCase::CrossingPaintedMask||
        test==PaintCase::FittedMask||test==PaintCase::FittedMaskCrossing;
    const bool animated=test!=PaintCase::Static&&!blank;
    const bool separate=(test>=PaintCase::SeparateColor&&!mixed)||test==PaintCase::SeparatePaintedColor||test==PaintCase::FittedSeparateHdr;
    const bool patterned=test==PaintCase::PatternedBase||test==PaintCase::UndersampledBase;
    const bool moving_texture=test==PaintCase::MovingSource||test==PaintCase::SeparateMotion||patterned;
    const bool rejected_motion=test==PaintCase::MovingSource||test==PaintCase::ConflictingUv||
        test==PaintCase::UndersampledBase||test==PaintCase::MovingOrm||
        test==PaintCase::MovingPaintedColor||test==PaintCase::AnimatedPaintedColor||test==PaintCase::CrossingPaintedMask||
        test==PaintCase::JointMovingBase||test==PaintCase::JointDepthWriting||test==PaintCase::FittedMaskCrossing;
    const bool expression_uv=test>=PaintCase::SharedUv&&test!=PaintCase::SeparateColor&&!blank;
    const std::string file_prefix="painted-hdr-"+std::string(label);
    fixture.j=gltf;
    fixture.j.erase("extras");
    auto &material_source=fixture.j.at("materials").at(front);
    material_source["extras"]={{"authored",material_source.at("extras")}};
    if(test==PaintCase::JointDepthWriting){
      auto &foreground=fixture.j.at("materials").at(back);
      foreground["alphaMode"]="BLEND";
      foreground["extensions"]["VRMC_materials_mtoon"]["transparentWithZWrite"]=true;
    }
    fixture.bin.assign(bytes.begin()+28+word(bytes,12),bytes.end());
    for(auto &asset_mesh:fixture.j.at("meshes"))for(auto &primitive:asset_mesh.at("primitives")){
      if(primitive.at("material")!=front)continue;
      auto &uv=primitive["attributes"]["TEXCOORD_0"];
      auto accessor=fixture.j.at("accessors").at(uv.get<size_t>());
      const auto &view=fixture.j.at("bufferViews").at(accessor.at("bufferView").get<size_t>());
      const auto offset=view.value("byteOffset",size_t(0))+accessor.value("byteOffset",size_t(0));
      const auto stride=view.value("byteStride",size_t(8));
      const auto start=fixture.bin.size();
      for(size_t vertex=0;vertex<accessor.at("count").get<size_t>();++vertex){
        const auto at=offset+vertex*stride;
        const auto u=std::bit_cast<float>(word(fixture.bin,at))+2;
        import_fixture::word(fixture.bin,std::bit_cast<uint32_t>(u));
        import_fixture::word(fixture.bin,word(fixture.bin,at+4));
      }
      accessor.erase("byteOffset");accessor.erase("min");accessor.erase("max");
      accessor["bufferView"]=fixture.j.at("bufferViews").size();
      fixture.j["bufferViews"].push_back({{"buffer",0},{"byteOffset",start},{"byteLength",fixture.bin.size()-start}});
      uv=fixture.j.at("accessors").size();
      fixture.j["accessors"].push_back(std::move(accessor));
    }
    auto &expressions=fixture.j.at("extensions").at("VRMC_vrm").at("expressions");
    for(const auto *table:{"preset","custom"})if(expressions.contains(table))for(auto &entry:expressions[table]){
      for(const auto *kind:{"textureTransformBinds","materialColorBinds"})if(entry.contains(kind)){
        auto &binds=entry[kind];
        binds.erase(std::remove_if(binds.begin(),binds.end(),[&](const auto &bind){
          return bind.at("material")==front&&(std::string_view(kind)=="textureTransformBinds"||bind.at("type")=="emissionColor");
        }),binds.end());
        if(binds.empty())entry.erase(kind);
      }
    }
    auto target=fixture.j.at("materials").at(front).at("emissiveFactor").get<std::array<float,3>>();
    target[2]=.21875f;
    if(animated)expressions["custom"]["paintedHDR"]={{"isBinary",false},{"materialColorBinds",{{
        {"material",front},{"type","emissionColor"},{"targetValue",{target[0],target[1],target[2],1}}}}}};
    using Uv=std::array<float,2>;
    const auto &transform=material_source.at("emissiveTexture").at("extensions").at("KHR_texture_transform");
    const auto source_scale=transform.value("scale",Uv{1,1}),source_offset=transform.value("offset",Uv{});
    auto requested_offset=source_offset;
    const auto replace_image=[&](Json &info,const Image &image){
      const auto png=image.png();
      auto &views=fixture.j.at("bufferViews");
      auto &images=fixture.j.at("images");
      auto &textures=fixture.j.at("textures");
      auto texture=textures.at(info.at("index").get<size_t>());
      views.push_back({{"buffer",0},{"byteOffset",fixture.bin.size()},{"byteLength",png.size()}});
      fixture.bin.insert(fixture.bin.end(),png.begin(),png.end());
      images.push_back({{"bufferView",views.size()-1},{"mimeType","image/png"}});
      texture["source"]=images.size()-1;
      info["index"]=textures.size();
      textures.push_back(std::move(texture));
    };
    const auto set_sampler=[&](Json &info,int min,int wrap_s,int wrap_t){
      auto &textures=fixture.j.at("textures");
      auto &samplers=fixture.j.at("samplers");
      auto texture=textures.at(info.at("index").get<size_t>());
      texture["sampler"]=samplers.size();
      samplers.push_back({{"minFilter",min},{"magFilter",9729},{"wrapS",wrap_s},{"wrapT",wrap_t}});
      info["index"]=textures.size();
      textures.push_back(std::move(texture));
    };
    if(test==PaintCase::Color)
      set_sampler(material_source.at("pbrMetallicRoughness").at("baseColorTexture"),9987,33071,33071);
    if(joint){
      auto &light=material_source.at("emissiveTexture");
      replace_image(light,Image{2,2,{162,102,159,255,198,127,189,255,
                                    177,119,175,255,211,139,204,255}});
      set_sampler(light,9729,33071,33071);
      if(test==PaintCase::JointDielectric)
        light["extensions"]["KHR_texture_transform"]["offset"]={.375f,source_offset[1]};
    }
    if(moving_texture||test==PaintCase::StripedUv||test==PaintCase::ConflictingUv){
      // Make motion on X harmless for the striped source, but not for the
      // genuinely two-dimensional image. Conflicting targets use a uniform
      // source to isolate movement of the compiled paint.
      const std::array<uint8_t,4> a{255,171,255,255},b{145,89,190,255};
      Image image{2,2,{}};
      for(const auto &texel:test==PaintCase::StripedUv?std::array{a,a,b,b}:
          moving_texture?std::array{a,b,b,a}:std::array{a,a,a,a})
        image.rgba.insert(image.rgba.end(),texel.begin(),texel.end());
      replace_image(material_source.at("emissiveTexture"),image);
      requested_offset[0]+=.3125f;
    }
    if(separate&&!painted_color){
      material_source["doubleSided"]=true;
      auto &pbr=material_source.at("pbrMetallicRoughness");
      if(patterned){
        auto &info=pbr.at("baseColorTexture");
        if(test==PaintCase::PatternedBase)
          replace_image(info,Image{3,2,{116,181,140,0,178,210,98,32,226,165,123,91,
                                      159,109,148,181,200,161,156,233,173,191,205,255}});
        else{
          Image detail{127,113,std::vector<uint8_t>(127*113*4,255)};
          for(unsigned y=0;y<detail.height;++y)for(unsigned x=0;x<detail.width;++x)
            if((x+y)&1)for(size_t k=0;k<3;++k)detail.rgba[4*(size_t(y)*detail.width+x)+k]=0;
          replace_image(info,detail);
        }
        set_sampler(info,9729,10497,33648);
        auto &base_transform=info["extensions"]["KHR_texture_transform"];
        base_transform["offset"]=requested_offset;
        base_transform["rotation"]=.1875f;
      }else if(moving_texture)
        replace_image(pbr.at("baseColorTexture"),Image{2,2,{175,204,133,0,175,204,133,91,175,204,133,181,175,204,133,255}});
      else pbr.erase("baseColorTexture");
      expressions["preset"]["happy"]["materialColorBinds"].push_back(
          {{"material",front},{"type","color"},{"targetValue",{.75f,.5f,.625f,.3f}}});
    }
    if(mixed){
      auto &orm=material_source.at("pbrMetallicRoughness").at("metallicRoughnessTexture");
      Image orm_pixels{2,2,{61,152,119,255,117,182,145,255,153,161,128,255,203,190,154,255}};
      if(pure_metal)for(size_t at=2;at<orm_pixels.rgba.size();at+=4)orm_pixels.rgba[at]=255;
      replace_image(orm,orm_pixels);
      set_sampler(orm,9729,33071,33071);
      if(test==PaintCase::MovingOrm)
        orm["extensions"]["KHR_texture_transform"]["offset"]={.4375f,source_offset[1]};
    }
    if(painted_color){
      auto &pbr=material_source.at("pbrMetallicRoughness");
      auto &base=pbr.at("baseColorTexture");
      replace_image(base,Image{2,2,{141,181,172,161,160,190,164,189,
                                   153,187,185,173,171,198,179,198}});
      set_sampler(base,mipped?9987:9729,33071,33071);
      if(test==PaintCase::MovingPaintedColor||test==PaintCase::AnimatedDielectric||test==PaintCase::JointMovingBase)
        base["extensions"]["KHR_texture_transform"]["offset"]={.4375f,source_offset[1]};
      if(masked_base){
        material_source["alphaMode"]="MASK";
        material_source["alphaCutoff"]=test==PaintCase::CrossingPaintedMask?.725f:
            test==PaintCase::FittedMaskCrossing?.55f:.375f;
      }
      if(shared_shade){
        pbr["baseColorFactor"]={.7f,.8f,.75f,1.f};
        if(!independent_color)material_source["alphaMode"]="BLEND";
        auto &toon=material_source["extensions"]["VRMC_materials_mtoon"];
        toon["shadeMultiplyTexture"]=base;
        expressions["preset"]["happy"]["materialColorBinds"].push_back({{"material",front},
            {"type","shadeColor"},{"targetValue",{.4f,.5f,.6f,1}}});
      }
      auto initial=pbr.at("baseColorFactor").get<std::array<float,4>>();
      if(test==PaintCase::AnimatedPaintedColor)initial[0]=0;
      if(fitted){
        if(!fitted_red)pbr["baseColorFactor"]={.63f,.79f,test==PaintCase::FittedBlend?0.f:.66f,.95f};
        initial=fitted_red?std::array{.75f,1.f,1.f,1.f}:
            std::array{.72f,.73f,test==PaintCase::FittedBlend?.32f:.62f,fitted_alpha?.83f:.95f};
        expressions["custom"]["uvAgain"]["materialColorBinds"].push_back({{"material",front},
            {"type","color"},{"targetValue",fitted_red?Json({1,1,1,1}):
                Json({.56f,.87f,test==PaintCase::FittedBlend?.08f:.69f,fitted_alpha?.89f:.95f})}});
      }
      if(independent_color){
        if(!pure_metal)pbr["metallicFactor"]=0.f;
        if(!mipped)initial={.49f,.57f,.54f,.33f};
        expressions["custom"]["uvAgain"]["materialColorBinds"].push_back({{"material",front},
            {"type","color"},{"targetValue",mipped?Json(initial):Json({.65f,.92f,.60f,1})}});
      }
      expressions["preset"]["happy"]["materialColorBinds"].push_back({{"material",front},
          {"type","color"},{"targetValue",initial}});
      if(separate)material_source["doubleSided"]=true;
    }
    if(expression_uv){
      expressions["preset"]["happy"]["textureTransformBinds"].push_back(
          {{"material",front},{"scale",source_scale},{"offset",requested_offset}});
      auto custom_offset=requested_offset;
      if(test==PaintCase::ConflictingUv)custom_offset[0]-=.25f;
      expressions["custom"]["uvAgain"]["textureTransformBinds"].push_back(
          {{"material",front},{"scale",source_scale},{"offset",custom_offset}});
    }
    if(blank){
      for(auto &entry:fixture.j["materials"])if(entry.contains("extensions"))entry["extensions"].erase(strength);
      for(const auto *table:{"extensionsUsed","extensionsRequired"})if(fixture.j.contains(table)){
        auto &names=fixture.j[table];
        names.erase(std::remove(names.begin(),names.end(),Json(strength)),names.end());
        if(names.empty())fixture.j.erase(table);
      }
      material_source.erase("emissiveTexture");
      material_source.erase("emissiveFactor");
    }
    const auto source=out/(file_prefix+"-source.vrm");
    fixture.save(source);
    auto imported=prepare_authoring_import(empty,source,options);
    const auto part=std::ranges::find_if(imported.objects,[&](uint64_t id){
      return imported.scene.object(id).appearance->source_material==int(front);
    });
    if(part==imported.objects.end())throw std::runtime_error("Missing painted HDR emission source");
    auto &object=imported.scene.object(*part);
    auto &paint=*object.painted;
    const auto &mesh=paint.mesh();
    const auto a=mesh.positions[mesh.indices[0]],b=mesh.positions[mesh.indices[1]],c=mesh.positions[mesh.indices[2]];
    Brush spot;spot.from=spot.to=(a+b+c)/3;spot.normal=normalized(cross(b-a,c-a));spot.radius=.025f;
    PaintSettings ink;ink.channel=PaintChannel::Emission;ink.emission_units=PaintEmissionUnits::Physical;
    ink.emission={11,.007f,animated&&!separate&&!joint?0.f:4.f};ink.front_only=false;
    paint.add_layer("Painted HDR");paint.begin_stroke();paint.stamp(spot,ink);
    check(paint.end_stroke(),"The original HDR surface retains a visible nonuniform FLOAT layer");
    if(mixed){
      auto scalar=ink;
      scalar.channel=PaintChannel::Roughness;
      scalar.roughness=.22f;
      paint.begin_stroke();paint.stamp(spot,scalar);
      check(paint.end_stroke(),"The HDR surface owns separately painted roughness");
      if(!independent_color){
        scalar.channel=PaintChannel::Metallic;
        scalar.metallic=.84f;
        auto shifted=spot;
        shifted.from.x+=.009f;shifted.to=shifted.from;
        paint.begin_stroke();paint.stamp(shifted,scalar);
        check(paint.end_stroke(),"The HDR surface owns a separate metallic footprint");
      }
    }
    if(painted_color){
      auto diffuse=ink;
      diffuse.channel=PaintChannel::Color;
      diffuse.color={.12f,.62f,.25f,.82f};
      if(fitted&&!fitted_red)diffuse.flow=.14f;
      if(test==PaintCase::FittedBlend)diffuse.color[2]=0;
      if(test==PaintCase::AnimatedPaintedColor)diffuse.color[0]=1;
      auto shifted=spot;
      shifted.from.y+=.007f;shifted.to=shifted.from;
      paint.begin_stroke();paint.stamp(shifted,diffuse);
      check(paint.end_stroke(),"The same surface owns a separate base-color footprint");
    }
    paint.layer_properties("Painted HDR",true,.625f);
    const auto subset=detail::emission_export_subset(imported.scene,imported.objects);
    Document document;document.replace(imported.scene);settled(document);
    for(const bool editable:{false,true}){
      const auto output=out/(file_prefix+(editable?"-editable.vrm":"-standard.vrm"));
      const auto format=editable?AssetExportFormat::EditableAvatar256:AssetExportFormat::Avatar;
      if(rejected_motion){
        const auto previous="previous export";
        std::ofstream(output,std::ios::binary)<<previous;
        bool rejected=false;
        try{document.export_asset(output,format).get();}
        catch(const std::exception &error){
          const auto problem=test==PaintCase::MovingSource?"move varying original emission":
              test==PaintCase::ConflictingUv?"move a varying axis of the fixed atlas":
              test==PaintCase::MovingOrm?"painted metallic/roughness needs stationary linear":
              test==PaintCase::MovingPaintedColor?"painted base color needs stationary linear":
              test==PaintCase::AnimatedPaintedColor?"varying color expressions":
              test==PaintCase::CrossingPaintedMask||test==PaintCase::FittedMaskCrossing?"cannot certify its original mask threshold":
              test==PaintCase::JointMovingBase?"constant or stationary linear base RGB":
              test==PaintCase::JointDepthWriting?"joint paint would interleave with an authored transparent":
              "continuous base RGB error budget";
          rejected=std::string_view(error.what()).find(problem)!=std::string_view::npos;
        }
        std::ifstream retained(output,std::ios::binary);
        check(rejected&&std::string{std::istreambuf_iterator<char>(retained),{}}==previous&&
              document.copy_scene().encode()==imported.scene.encode(),
              "Unrepresentable HDR source or atlas motion leaves both output and Scene intact");
        continue;
      }
      document.export_asset(output,format).get();
      std::ifstream file(output,std::ios::binary);
      const std::vector<uint8_t> data{std::istreambuf_iterator<char>(file),{}};
      const auto json=Json::parse(data.begin()+20,data.begin()+20+word(data,12));
      const auto &materials=json.at("materials");
      const auto found=std::ranges::find_if(materials,[&](const auto &entry){
        const auto extras=entry.find("extras");
        return extras!=entry.end()&&extras->is_object()&&
            extras->value("domeSculptPortableEmission",Json::object()).value("evaluation",std::string{})==
                ((separate||joint)?"independent-hdr-paint":"current-painted-source");
      });
      if(found==materials.end())throw std::runtime_error("HDR atlas is missing from the exported material");
      const auto material=int(found-materials.begin());
      const auto &info=found->at("emissiveTexture");
      const auto coordinate=info.value("texCoord",0u);
      ImportLimits limits;limits.allow_vrm_metadata=true;
      const auto loaded=import_glb(data,limits);
      const auto prim=std::ranges::find(loaded.primitives,uint32_t(material+1),&ImportedPrimitive::material);
      if(prim==loaded.primitives.end())throw std::runtime_error("Painted emission has no exported primitive");
      const auto &uv=coordinate==0?prim->mesh.uv:coordinate==1?prim->uv1:prim->extra_uv_sets.at(coordinate);
      bool same_atlas=prim->mesh.indices.size()==mesh.indices.size();
      for(size_t i=0;same_atlas&&i<mesh.indices.size();++i)same_atlas=uv.at(prim->mesh.indices[i])==mesh.uv.at(mesh.indices[i]);
      check(coordinate>=4&&same_atlas,"Portable emission follows an independent writable atlas at every emitted corner");
      const auto &normal=found->at("normalTexture");
      check(normal.at("extensions").at("KHR_texture_transform")==gltf.at("materials").at(front).at("normalTexture").at("extensions").at("KHR_texture_transform"),
            "Painted HDR preserves the independent authored normal transform");
      if(joint){
        const auto &group=json.at("meshes").at(prim->source_mesh).at("primitives");
        if(group.size()!=4)throw std::runtime_error("Joint paint needs four ordered primitives");
        std::array<int,4> ids;
        for(size_t pass=0;pass<ids.size();++pass)ids[pass]=group.at(pass).at("material").get<int>();
        const auto &lower=materials.at(ids[0]),&hdr=materials.at(ids[1]);
        const auto &color=materials.at(ids[2]),&overlap=materials.at(ids[3]);
        const auto &certificate=overlap.at("extras").at("domeSculptJointPaint");
        constexpr auto toon_name="VRMC_materials_mtoon";
        constexpr auto core_name="pbrMetallicRoughness";
        constexpr auto base_name="baseColorTexture";
        check(ids[1]==material&&lower.value("alphaMode",std::string("OPAQUE"))=="OPAQUE"&&
              color.at("extras")==Json({{"domeSculptJointPaintRole","base-color"}})&&
              lower.at("emissiveTexture")==color.at("emissiveTexture")&&
              hdr.at("emissiveTexture")==overlap.at("emissiveTexture")&&hdr.at("emissiveFactor")==overlap.at("emissiveFactor"),
              "HDR independently replaces original emission in its own pass and the overlap");
        for(size_t pass=1;pass<ids.size();++pass){
          const auto &part=group.at(pass),&role=materials.at(ids[pass]);
          const auto &toon=role.at("extensions").at(toon_name);
          check(part.at("attributes")==group.at(0).at("attributes")&&part.at("indices")==group.at(0).at("indices")&&
                part.value("targets",Json::array())==group.at(0).value("targets",Json::array())&&
                role.at("normalTexture")==lower.at("normalTexture")&&role.at("occlusionTexture")==lower.at("occlusionTexture")&&
                role.at(core_name).at("metallicRoughnessTexture")==lower.at(core_name).at("metallicRoughnessTexture")&&
                role.at("alphaMode")=="BLEND"&&toon.at("renderQueueOffsetNumber")==int(pass)-10&&
                toon.at("transparentWithZWrite")==false&&
                role.at(core_name).at(base_name).at("extensions")==info.at("extensions"),
                "Joint paint shares the original skin, morphs, lighting roles and fixed atlas across ordered blend passes");
        }
        const auto &bindings=json.at("extensions").at("VRMC_vrm").at("expressions");
        const auto selected_binds=[&](const Json &expression,const char *type){
          std::set<int> matches;
          for(const auto &b:expression.at("materialColorBinds")){
            const auto id=b.at("material").get<int>();
            if(b.at("type")==type&&std::ranges::find(ids,id)!=ids.end())matches.insert(id);
          }
          return matches;
        };
        check(selected_binds(bindings.at("preset").at("happy"),"color")==std::set{ids[0],ids[1]}&&
              selected_binds(bindings.at("custom").at("uvAgain"),"color")==std::set{ids[0],ids[1]}&&
              selected_binds(bindings.at("custom").at("paintedHDR"),"emissionColor")==std::set{ids[0],ids[2]},
              "Expressions address exactly the passes where their source role remains visible");
        if(shared_shade)for(const auto *role:{&color,&overlap}){
          const auto &toon=role->at("extensions").at(toon_name);
          check(toon.at("shadeMultiplyTexture")==role->at(core_name).at(base_name)&&
                selected_binds(bindings.at("preset").at("happy"),"shadeColor")==std::set(ids.begin(),ids.end()),
                "Shared MToon shade remains paint-dependent and expression-bound for both fixed color passes");
        }
        for(const auto *expression:{&bindings.at("preset").at("happy"),&bindings.at("custom").at("uvAgain")}){
          for(int id:ids)check(std::ranges::any_of(expression->at("textureTransformBinds"),[&](const auto &bind){
            return bind.at("material")==id&&bind.at("offset")==requested_offset&&bind.at("scale")==source_scale;
          }),"Joint paint synchronizes the UV expression while retaining fixed paint coordinates");
        }
        const auto decoded=[&](int texture){
          PaintSourceTexture view;
          view.wrap_s=view.wrap_t=33071;
          view.min_filter=view.mag_filter=9729;
          view.image=std::make_shared<Image>(decode_import_image(loaded.images.at(loaded.textures.at(texture).image)));
          return view;
        };
        const auto &hdr_paint=loaded.materials.at(size_t(ids[1]+1));
        const auto layer_coverage=decoded(hdr_paint.color_texture);
        const auto layer_emission=decoded(hdr_paint.emissive_texture);
        const auto layer_color=decoded(loaded.materials.at(size_t(ids[2]+1)).color_texture);
        const auto layer_overlap=decoded(loaded.materials.at(size_t(ids[3]+1)).color_texture);
        const auto paint_factor=color.at(core_name).at("baseColorFactor").get<std::array<double,4>>();
        bool matching_rgb=layer_color.image->rgba.size()==layer_overlap.image->rgba.size();
        for(size_t at=0;matching_rgb&&at<layer_color.image->rgba.size();at+=4){
          matching_rgb=std::equal(layer_color.image->rgba.data()+at,layer_color.image->rgba.data()+at+3,
                                  layer_overlap.image->rgba.data()+at);
        }
        check(matching_rgb,"The base and overlap passes encode the exact same straight paint RGB");
        const auto &maps=*paint.source_sampling_original()->source_maps();
        auto original_color=maps.color,original_emission=maps.emission;
        const auto base_uv=detail::EmissionExportAccess::prepared_role_uv(paint,original_color.texcoord,{});
        const auto light_uv=detail::EmissionExportAccess::prepared_role_uv(paint,original_emission.texcoord,{});
        original_color.texcoord=original_emission.texcoord=0;
        const auto &set=paint.layers().back();
        const auto n=paint.resolution();
        const auto padding=detail::EmissionExportAccess::writable_padding(paint);
        const auto linear=[](uint8_t byte){const double s=byte/255.;return s<=.04045?s/12.92:std::pow((s+.055)/1.055,2.4);};
        const auto original_factor=lower.at("emissiveFactor").get<std::array<double,3>>();
        const auto original_strength=lower.at("extensions").at(strength).at("emissiveStrength").get<double>();
        const auto initial=object.material.color;
        constexpr std::array target_a{.49f,.57f,.54f},target_b{.65f,.92f,.60f};
        size_t overlap_count=0,base_alone=0,hdr_alone=0;
        double maximum_color=0,maximum_hdr=0,base_response=0,hdr_response=0,hdr_uv_response=0;
        for(size_t face=0;face<mesh.indices.size();face+=3){
          constexpr int subdivisions=72;
          for(int cy=0;cy<subdivisions;++cy)for(int cx=0;cx+cy<subdivisions;++cx){
            const double u=(cx+.31)/subdivisions,v=(cy+.37)/subdivisions;
            const std::array bary{1-u-v,u,v};
            const auto interpolate=[&](const auto &coordinates){
              std::array<double,2> position{};
              for(size_t k=0;k<3;++k)for(size_t axis=0;axis<2;++axis)
                position[axis]+=bary[k]*coordinates.at(mesh.indices[face+k])[axis];
              return position;
            };
            const auto pu=interpolate(mesh.uv),bu=interpolate(*base_uv),eu=interpolate(*light_uv);
            const auto background=sample_source_texture(original_color,float(bu[0]),float(bu[1]),true);
            const auto neutral_light=sample_source_texture(original_emission,float(eu[0]),float(eu[1]),true);
            const auto e=sample_source_texture(layer_coverage,float(pu[0]),float(pu[1]),true);
            const auto c=sample_source_texture(layer_color,float(pu[0]),float(pu[1]),true);
            const auto j=sample_source_texture(layer_overlap,float(pu[0]),float(pu[1]),true);
            const auto radiance=sample_source_texture(layer_emission,float(pu[0]),float(pu[1]),true);
            const double px=std::clamp(pu[0]*n-.5,0.,double(n-1)),py=std::clamp(pu[1]*n-.5,0.,double(n-1));
            double color_coverage=0,emission_coverage=0;
            std::array<double,3> native_color{},native_emission{};
            for(unsigned y=0;y<2;++y)for(unsigned x=0;x<2;++x){
              const auto at=padding[size_t(std::min(unsigned(py)+y,n-1))*n+std::min(unsigned(px)+x,n-1)];
              if(at<0)continue;
              const auto tx=unsigned(at)%n,ty=unsigned(at)/n;
              const auto &common=paint.pixel(set.id,tx,ty).data;
              const auto &physical=paint.emission_pixel(set.id,tx,ty);
              const auto dx=px-unsigned(px),dy=py-unsigned(py);
              const double w=(x?dx:1-dx)*(y?dy:1-dy)*set.opacity*common[13]/255.;
              const double color_weight=w*common[9]/255.,emission_weight=w*physical.coverage;
              color_coverage+=color_weight;
              emission_coverage+=emission_weight;
              for(size_t k=0;k<3;++k){
                native_color[k]+=color_weight*linear(common[k]);
                native_emission[k]+=emission_weight*physical.physical[k];
              }
            }
            overlap_count+=color_coverage>.02&&emission_coverage>.02;
            base_alone+=color_coverage>.02&&emission_coverage==0;
            hdr_alone+=emission_coverage>.02&&color_coverage==0;
            for(const auto &weights:{std::array{0.,0.,0.},std::array{.37,.23,.625},std::array{1.,1.,1.}}){
              auto moving_light=original_emission;
              moving_light.uv_transform[4]+=float(weights[0]+weights[1])*(requested_offset[0]-original_emission.uv_transform[4]);
              const auto light=sample_source_texture(moving_light,float(eu[0]),float(eu[1]),true);
              for(size_t k=0;k<3;++k){
                const auto factor=initial[k]+weights[0]*(target_a[k]-initial[k])+weights[1]*(target_b[k]-initial[k]);
                const auto light_factor=std::lerp(original_factor[k],double(target[k]),weights[2]);
                const double original=original_strength*light[k]*light_factor;
                const double painted=double(radiance[k])*hdr_paint.emissive[k]*hdr_paint.emissive_strength;
                const auto output_color=std::lerp(std::lerp(std::lerp(background[k]*factor,e[k]*factor,double(e[3])),
                    paint_factor[k]*c[k],double(c[3])),paint_factor[k]*j[k],double(j[3]));
                const auto output_hdr=std::lerp(std::lerp(std::lerp(original,painted,double(e[3])),
                    original,double(c[3])),painted,double(j[3]));
                const auto expected_color=background[k]*factor*(1-color_coverage)+native_color[k];
                const auto expected_hdr=original*(1-emission_coverage)+native_emission[k];
                maximum_color=std::max(maximum_color,std::abs(output_color-expected_color));
                maximum_hdr=std::max(maximum_hdr,std::abs(output_hdr-expected_hdr));
                if(color_coverage>.02&&emission_coverage>.02){
                  base_response=std::max(base_response,std::abs(factor-initial[k])*background[k]*(1-color_coverage));
                  hdr_response=std::max(hdr_response,original_strength*light[k]*
                                        std::abs(light_factor-original_factor[k])*(1-emission_coverage));
                  hdr_uv_response=std::max(hdr_uv_response,original_strength*original_factor[k]*
                                           std::abs(double(neutral_light[k])-light[k])*(1-emission_coverage));
                }
              }
            }
          }
        }
        std::cout<<"JOINT_PAINT_VRM case="<<label<<" editable="<<editable<<" overlap="<<overlap_count
                 <<" base_alone="<<base_alone<<" hdr_alone="<<hdr_alone
                 <<" color_error="<<maximum_color<<" hdr_error="<<maximum_hdr<<" base_response="<<base_response
                 <<" hdr_response="<<hdr_response<<" hdr_uv_response="<<hdr_uv_response<<" certificate="<<certificate.dump()<<std::endl;
        check(overlap_count>100&&base_alone>10&&hdr_alone>10&&base_response>.035&&hdr_response>.2&&
              (pure_metal?hdr_uv_response==0:hdr_uv_response>.1)&&
              maximum_color<=certificate.at("maximumLinearBaseError").get<double>()+1e-5&&
              maximum_hdr<=certificate.at("maximumLinearRadianceError").get<double>()+1e-5,
              "Fractional samples preserve both overlapping native paint contributions and their separate original expressions");
        const auto recovered=extract_native_authoring(data);
        check((editable?recovered&&recovered->encode()==subset.encode():!recovered)&&
              document.copy_scene().encode()==imported.scene.encode(),
              "Joint paint exports both paths with an exact original editable surface");
        continue;
      }
      if(independent_color){
        const auto &group=json.at("meshes").at(prim->source_mesh).at("primitives");
        check(group.size()==2,"Independent base paint uses two standard primitives");
        const auto &lower=group.at(0),&upper=group.at(1);
        const int upper_id=upper.at("material").get<int>();
        const auto &portable=materials.at(upper_id);
        const auto &witness=portable.at("extras").at("domeSculptPortableBasePaint");
        const auto &lower_pbr=found->at("pbrMetallicRoughness"),&upper_pbr=portable.at("pbrMetallicRoughness");
        check(lower.at("material")==material&&lower.at("attributes")==upper.at("attributes")&&
              lower.at("indices")==upper.at("indices")&&lower.value("targets",Json::array())==upper.value("targets",Json::array())&&
              portable.at("alphaMode")=="BLEND"&&portable.at("normalTexture")==normal&&
              portable.at("occlusionTexture")==found->at("occlusionTexture")&&portable.at("emissiveTexture")==info&&
              portable.at("emissiveFactor")==found->at("emissiveFactor")&&
              lower_pbr.at("metallicRoughnessTexture")==upper_pbr.at("metallicRoughnessTexture"),
              "Both color primitives share the exact deformed geometry, retained normal, occlusion, roughness and compiled HDR");
        auto source=paint.source_sampling_original()->source_maps()->color;
        const auto lower_image=loaded.textures.at(loaded.materials.at(size_t(material+1)).color_texture).image;
        check(decode_import_image(loaded.images.at(lower_image)).rgba==source.image->rgba&&
              loaded.textures.at(loaded.materials.at(size_t(material+1)).color_texture).min_filter==source.min_filter&&
              lower_pbr.at("baseColorTexture").at("extensions")==material_source.at("pbrMetallicRoughness").at("baseColorTexture").at("extensions")&&
              upper_pbr.at("baseColorTexture").at("extensions")==info.at("extensions"),
              "The original color image and moving UVs stay below the independent fixed paint atlas");
        const auto &expressions_out=json.at("extensions").at("VRMC_vrm").at("expressions");
        const auto targets=[&](const Json &expression){
          const auto &binds=expression.at("materialColorBinds");
          const auto lower_bind=std::ranges::find_if(binds,[&](const auto &b){return b.at("type")=="color"&&b.at("material")==material;});
          check(lower_bind!=binds.end()&&std::ranges::none_of(binds,[&](const auto &b){return b.at("type")=="color"&&b.at("material")==upper_id;}),
                "Changing color factors target only the authored material");
          return lower_bind->at("targetValue").get<std::array<float,4>>();
        };
        const auto first=targets(expressions_out.at("preset").at("happy"));
        const auto second=targets(expressions_out.at("custom").at("uvAgain"));
        check(mipped?(first==object.material.color&&second==object.material.color):
              (first==std::array{.49f,.57f,.54f,.33f}&&second==std::array{.65f,.92f,.60f,1.f}),
              "Both original color expression targets survive without reparameterizing the original material");
        const auto &light_binds=expressions_out.at("custom").at("paintedHDR").at("materialColorBinds");
        const auto &lower_toon=found->at("extensions").at("VRMC_materials_mtoon");
        const auto &upper_toon=portable.at("extensions").at("VRMC_materials_mtoon");
        check(light_binds.size()==2&&light_binds.at(0).at("targetValue")==light_binds.at(1).at("targetValue")&&
              (shared_shade?upper_toon.at("shadeMultiplyTexture")==upper_pbr.at("baseColorTexture"):
                  upper_toon.at("shadeMultiplyTexture")==lower_toon.at("shadeMultiplyTexture")),
              "HDR expressions drive both color passes and shared shade receives the fixed color stroke");
        PaintSourceTexture ink_view;
        const auto paint_image=loaded.textures.at(loaded.materials.at(size_t(upper_id+1)).color_texture).image;
        ink_view.image=std::make_shared<Image>(decode_import_image(loaded.images.at(paint_image)));
        ink_view.wrap_s=ink_view.wrap_t=33071;
        ink_view.min_filter=ink_view.mag_filter=9729;
        const auto authored=detail::EmissionExportAccess::prepared_role_uv(paint,source.texcoord,{});
        source.texcoord=0;
        const auto n=paint.resolution();
        const auto padding=detail::EmissionExportAccess::writable_padding(paint);
        const auto &layer=paint.layers().back();
        const auto initial=object.material.color;
        const auto ink_factor=upper_pbr.at("baseColorFactor").get<std::array<float,4>>();
        const auto linear=[](uint8_t byte){const double s=byte/255.;return s<=.04045?s/12.92:std::pow((s+.055)/1.055,2.4);};
        const double premult_error=witness.at("maximumPremultipliedRgbError"),coverage_error=witness.at("maximumCoverageError");
        constexpr std::array weights_to_test{std::array{0.,0.},std::array{.37,.23},std::array{1.,0.},std::array{1.,1.}};
        size_t samples=0;
        double maximum=0,motion=0;
        for(size_t face=0;face<mesh.indices.size();face+=3)
          for(int cy=0;cy<42;++cy)for(int cx=0;cx+cy<42;++cx){
            const double b=(cx+.29)/42,c=(cy+.31)/42;
            const std::array bary{1-b-c,b,c};
            std::array<double,2> a_uv{},p_uv{};
            for(size_t k=0;k<3;++k){
              const auto v=mesh.indices[face+k];
              for(size_t axis=0;axis<2;++axis){
                a_uv[axis]+=bary[k]*authored->at(v)[axis];
                p_uv[axis]+=bary[k]*mesh.uv.at(v)[axis];
              }
            }
            const auto actual=sample_source_texture(ink_view,float(p_uv[0]),float(p_uv[1]),true);
            const auto gx=std::clamp(p_uv[0]*n-.5,0.,double(n-1)),gy=std::clamp(p_uv[1]*n-.5,0.,double(n-1));
            double coverage=0;
            std::array<double,3> ink{};
            for(unsigned y=0;y<2;++y)for(unsigned x=0;x<2;++x){
              const auto tx=std::min(unsigned(gx)+x,n-1),ty=std::min(unsigned(gy)+y,n-1);
              const auto view=padding[size_t(ty)*n+tx];
              if(view<0)continue;
              const auto &q=paint.pixel(layer.id,unsigned(view)%n,unsigned(view)/n).data;
              const auto dx=gx-unsigned(gx),dy=gy-unsigned(gy);
              const double weight=(x?dx:1-dx)*(y?dy:1-dy)*layer.opacity*q[13]/255.*q[9]/255.;
              coverage+=weight;
              for(size_t k=0;k<3;++k)ink[k]+=weight*linear(q[k]);
            }
            const auto neutral=sample_source_texture(source,float(a_uv[0]),float(a_uv[1]),true);
            for(const auto &weights:weights_to_test){
              auto moving=source;
              moving.uv_transform[4]+=float(weights[0]+weights[1])*(requested_offset[0]-source.uv_transform[4]);
              const auto background=sample_source_texture(moving,float(a_uv[0]),float(a_uv[1]),true);
              for(size_t k=0;k<3;++k){
                const auto factor=initial[k]+weights[0]*(first[k]-initial[k])+weights[1]*(second[k]-initial[k]);
                const auto expected=factor*background[k]*(1-coverage)+ink[k];
                const auto observed=factor*background[k]*(1-actual[3])+ink_factor[k]*actual[k]*actual[3];
                maximum=std::max(maximum,std::abs(expected-observed));
                if(coverage>0)motion=std::max(motion,std::abs(factor*background[k]-initial[k]*neutral[k]));
              }
              samples+=coverage>0;
            }
          }
        std::cout<<"INDEPENDENT_BASE_VRM_HDR case="<<label<<" editable="<<editable<<" painted_samples="<<samples
                 <<" maximum="<<maximum<<" paint_bound="<<premult_error<<" coverage_bound="<<coverage_error
                 <<" original_motion="<<motion<<std::endl;
        check(samples>100&&(mipped?motion==0:motion>.05)&&maximum<=premult_error+coverage_error+1e-5,
              "Fractional glTF samples retain independent base color motion and fixed paint across mixed weights");
        const auto recovered=extract_native_authoring(data);
        check((editable?recovered&&recovered->encode()==subset.encode():!recovered)&&
              document.copy_scene().encode()==imported.scene.encode(),
              "Independent color primitives retain an exact single editable surface and all source layers");
        continue;
      }
      const auto material_owner=separate?
          json.at("meshes").at(prim->source_mesh).at("primitives").at(0).at("material").get<int>():material;
      const auto &compiled=materials.at(material_owner);
      if(mixed){
        const auto &core=loaded.materials.at(size_t(material_owner+1));
        const auto &pbr=compiled.at("pbrMetallicRoughness");
        const auto &orm_info=pbr.at("metallicRoughnessTexture");
        const auto decode=[&](int texture){
          return decode_import_image(loaded.images.at(loaded.textures.at(texture).image));
        };
        const auto &original_maps=*paint.source_sampling_original()->source_maps();
        const auto occlusion_uv=core.occlusion_transform.texcoord>=0?
            core.occlusion_transform.texcoord:core.occlusion_texcoord;
        check(pbr.at("metallicFactor")==1&&pbr.at("roughnessFactor")==1&&orm_info.value("texCoord",0u)==coordinate&&
              orm_info.value("extensions",Json::object())==info.value("extensions",Json::object())&&
              decode(core.occlusion_texture).rgba==original_maps.occlusion.image->rgba&&
              occlusion_uv==original_maps.occlusion.texcoord,
              "Core metallic/roughness shares the fixed writable atlas and retains independent authored occlusion");
        if(blank){
          const auto &extensions=json.at("extensionsUsed");
          check(core.emissive_strength>1&&std::ranges::find(extensions,Json(strength))!=extensions.end(),
                "HDR paint creates a declared strength extension on a blank original emission channel");
        }
        auto source=original_maps.metal_rough;
        const auto original_uv=detail::EmissionExportAccess::prepared_role_uv(paint,source.texcoord,{});
        source.texcoord=0;
        PaintSourceTexture portable;
        portable.image=std::make_shared<Image>(decode(core.metal_rough_texture));
        portable.wrap_s=portable.wrap_t=33071;
        portable.min_filter=portable.mag_filter=9729;
        const auto n=paint.resolution();
        const auto padding=detail::EmissionExportAccess::writable_padding(paint);
        const auto &layer=paint.layers().back();
        const auto proof=compiled.at("extras").at("domeSculptPaintedMetalRoughness").at("maximumContinuousLinearError").get<double>();
        std::array<double,2> error{},minimum{1,1},maximum{};
        size_t painted=0,samples=0;
        for(size_t face=0;face<mesh.indices.size();face+=3)
          for(int cy=0;cy<48;++cy)for(int cx=0;cx+cy<48;++cx){
            const double b=(cx+.23)/48,c=(cy+.37)/48;
            const std::array weights{1-b-c,b,c};
            std::array<double,2> a_uv{},p_uv{};
            for(size_t k=0;k<3;++k){
              const auto v=mesh.indices[face+k];
              for(size_t axis=0;axis<2;++axis){
                a_uv[axis]+=weights[k]*original_uv->at(v)[axis];
                p_uv[axis]+=weights[k]*mesh.uv.at(v)[axis];
              }
            }
            const auto background=sample_source_texture(source,float(a_uv[0]),float(a_uv[1]),false);
            const auto emitted_orm=sample_source_texture(portable,float(p_uv[0]),float(p_uv[1]),false);
            const auto gx=std::clamp(p_uv[0]*n-.5,0.,double(n-1)),gy=std::clamp(p_uv[1]*n-.5,0.,double(n-1));
            std::array<double,2> coverage{},contribution{};
            for(unsigned y=0;y<2;++y)for(unsigned x=0;x<2;++x){
              const auto tx=std::min(unsigned(gx)+x,n-1),ty=std::min(unsigned(gy)+y,n-1);
              const auto view=padding[size_t(ty)*n+tx];
              if(view<0)continue;
              const auto &q=paint.pixel(layer.id,unsigned(view)%n,unsigned(view)/n).data;
              const auto dx=gx-unsigned(gx),dy=gy-unsigned(gy);
              const double weight=(x?dx:1-dx)*(y?dy:1-dy)*layer.opacity*q[13]/255.;
              for(size_t k=0;k<2;++k){
                const auto cover=weight*q[11-k]/255.;
                coverage[k]+=cover;
                contribution[k]+=cover*q[5-k]/255.;
              }
            }
            const std::array native_factors{object.material.roughness,object.material.metallic};
            for(size_t k=0;k<2;++k){
              const double expected=native_factors[k]*background[1+k]*(1-coverage[k])+contribution[k];
              error[k]=std::max(error[k],std::abs(expected-emitted_orm[1+k]));
              minimum[k]=std::min(minimum[k],double(emitted_orm[1+k]));
              maximum[k]=std::max(maximum[k],double(emitted_orm[1+k]));
            }
            ++samples;painted+=coverage[0]!=0||coverage[1]!=0;
          }
        std::cout<<"MIXED_VRM_HDR case="<<label<<" editable="<<editable<<" samples="<<samples<<" painted="<<painted
                 <<" roughness_error="<<error[0]<<" metallic_error="<<error[1]<<" bound="<<proof<<std::endl;
        check(painted>20&&maximum[0]-minimum[0]>.05&&maximum[1]-minimum[1]>.05&&proof<.012&&
              std::max(error[0],error[1])<=proof+1e-5,
              "Fractional glTF samples preserve separate roughness and metallic strokes with HDR paint");
      }
      if(painted_color){
        const auto &pbr=compiled.at("pbrMetallicRoughness");
        const auto &gl_base=pbr.at("baseColorTexture");
        const auto &core=loaded.materials.at(size_t(material_owner+1));
        const auto decoded_view=[&](int texture){
          PaintSourceTexture view;
          view.wrap_s=view.wrap_t=33071;
          view.min_filter=view.mag_filter=9729;
          view.image=std::make_shared<Image>(decode_import_image(loaded.images.at(loaded.textures.at(texture).image)));
          return view;
        };
        const auto base=decoded_view(core.color_texture);
        const auto &toon=compiled.at("extensions").at("VRMC_materials_mtoon");
        const auto &shade_info=toon.at("shadeMultiplyTexture");
        const auto shade_factors=toon.at("shadeColorFactor").get<std::array<double,3>>();
        const auto shade_view=shared_shade?decoded_view(shade_info.at("index").get<int>()):PaintSourceTexture{};
        const auto source_shade=object.material_bindings->material.parameters.shade_color;
        const auto base_factor=pbr.at("baseColorFactor").get<std::array<float,4>>();
        check((fitted?std::ranges::all_of(base_factor,[](float v){return v>=0&&v<=1;}):base_factor==std::array{1.f,1.f,1.f,1.f})&&
              gl_base.value("texCoord",0u)==coordinate&&
              gl_base.value("extensions",Json::object())==info.value("extensions",Json::object())&&
              (shared_shade?shade_info.at("extensions")==gl_base.at("extensions"):
                  shade_info.at("extensions")==material_source.at("extensions").at("VRMC_materials_mtoon").
                                        at("shadeMultiplyTexture").at("extensions")),
              "Base paint uses the fixed atlas and keeps the correct dependent or independent shade domain");
        if(separate){
          const auto upper=decoded_view(loaded.materials.at(size_t(material+1)).color_texture);
          bool rgb=true;
          for(size_t at=0;at<base.image->rgba.size();at+=4)
            rgb&=std::equal(base.image->rgba.data()+at,base.image->rgba.data()+at+3,upper.image->rgba.data()+at);
          check(rgb,"The blended HDR primitive uses the exact same painted RGB while keeping its own alpha coverage");
        }
        auto source=paint.source_sampling_original()->source_maps()->color;
        const auto authored=detail::EmissionExportAccess::prepared_role_uv(paint,source.texcoord,{});
        source.texcoord=0;
        const auto n=paint.resolution();
        const auto padding=detail::EmissionExportAccess::writable_padding(paint);
        const auto &layer=paint.layers().back();
        const auto proof=compiled.at("extras").at("domeSculptPaintedBaseColor").at("maximumContinuousLinearError").get<double>();
        const std::array shade_neutral{source_shade.x,source_shade.y,source_shade.z};
        const std::array shade_target{.4f,.5f,.6f};
        std::array<double,3> portable_target{};
        std::array<std::array<float,4>,2> portable_base{};
        const std::array authored_base=fitted_red?std::array{std::array{.75f,1.f,1.f,1.f},std::array{1.f,1.f,1.f,1.f}}:std::array{
          std::array{.72f,.73f,test==PaintCase::FittedBlend?.32f:.62f,fitted_alpha?.83f:.95f},
          std::array{.56f,.87f,test==PaintCase::FittedBlend?.08f:.69f,fitted_alpha?.89f:.95f}};
        if(fitted){
          const auto &body=json.at("extensions").at("VRMC_vrm").at("expressions");
          const std::array definitions{&body.at("preset").at("happy"),&body.at("custom").at("uvAgain")};
          for(size_t i=0;i<definitions.size();++i){
            const auto &binds=definitions[i]->at("materialColorBinds");
            const auto entry=std::ranges::find_if(binds,[&](const auto &bind){
              return bind.at("type")=="color"&&bind.at("material")==material_owner;
            });
            if(entry==binds.end())throw std::runtime_error("The fitted base material lost a color expression");
            portable_base[i]=entry->at("targetValue").get<std::array<float,4>>();
            check(std::ranges::all_of(portable_base[i],[](float v){return v>=0&&v<=1;}),
                  "Portable color and opacity expression targets stay in unit range");
          }
        }
        if(shared_shade){
          const auto &bindings=json.at("extensions").at("VRMC_vrm").at("expressions").at("preset").
              at("happy").at("materialColorBinds");
          const auto target=std::ranges::find_if(bindings,[&](const auto &bind){
            return bind.at("type")=="shadeColor"&&bind.at("material")==material_owner;
          });
          if(target==bindings.end())throw std::runtime_error("Shared shade lost its independent authored expression");
          for(size_t k=0;k<3;++k)portable_target[k]=target->at("targetValue").at(k).get<double>();
        }
        const auto linear=[](uint8_t code){const double s=code/255.;return s<=.04045?s/12.92:std::pow((s+.055)/1.055,2.4);};
        double color_error=0,shade_error=0,response_motion=0;
        size_t samples=0,painted_samples=0;
        for(size_t face=0;face<mesh.indices.size();face+=3)
          for(int cy=0;cy<48;++cy)for(int cx=0;cx+cy<48;++cx){
            const double b=(cx+.29)/48,c=(cy+.31)/48;
            const std::array weights{1-b-c,b,c};
            std::array<double,2> a_uv{},p_uv{};
            for(size_t k=0;k<3;++k){
              const auto v=mesh.indices[face+k];
              for(size_t axis=0;axis<2;++axis){
                a_uv[axis]+=weights[k]*authored->at(v)[axis];
                p_uv[axis]+=weights[k]*mesh.uv.at(v)[axis];
              }
            }
            const auto background=sample_source_texture(source,float(a_uv[0]),float(a_uv[1]),true);
            const auto actual=sample_source_texture(base,float(p_uv[0]),float(p_uv[1]),true);
            const auto gx=std::clamp(p_uv[0]*n-.5,0.,double(n-1)),gy=std::clamp(p_uv[1]*n-.5,0.,double(n-1));
            double coverage=0;
            std::array<double,4> ink{};
            for(unsigned y=0;y<2;++y)for(unsigned x=0;x<2;++x){
              const auto tx=std::min(unsigned(gx)+x,n-1),ty=std::min(unsigned(gy)+y,n-1);
              const auto view=padding[size_t(ty)*n+tx];
              if(view<0)continue;
              const auto &q=paint.pixel(layer.id,unsigned(view)%n,unsigned(view)/n).data;
              const double dx=gx-unsigned(gx),dy=gy-unsigned(gy);
              const double weight=(x?dx:1-dx)*(y?dy:1-dy)*layer.opacity*q[13]/255.*q[9]/255.;
              coverage+=weight;
              for(size_t k=0;k<4;++k)ink[k]+=weight*(k<3?linear(q[k]):q[k]/255.);
            }
            constexpr std::array weights_to_test{std::array{0.,0.},std::array{.37,.23},std::array{1.,0.},
                std::array{0.,1.},std::array{1.,1.}};
            for(const auto &weights:weights_to_test)for(size_t k=0;k<4;++k){
              const auto initial=object.material.color[k];
              double factor=initial,encoded=base_factor[k];
              if(fitted)for(size_t j=0;j<2;++j){
                factor+=weights[j]*(authored_base[j][k]-initial);
                encoded+=weights[j]*(portable_base[j][k]-base_factor[k]);
              }
              const auto expected=(k!=3||shared_shade||masked_base)?factor*background[k]*(1-coverage)+ink[k]:1.;
              color_error=std::max(color_error,std::abs(actual[k]*encoded-expected));
              if(coverage>0)response_motion=std::max(response_motion,std::abs(actual[k]*(encoded-base_factor[k])));
            }
            if(shared_shade){
              const auto evaluated=sample_source_texture(shade_view,float(p_uv[0]),float(p_uv[1]),true);
              for(size_t k=0;k<3;++k)for(double weight:{0.,.37,1.}){
                const auto expected=(background[k]*(1-coverage)+ink[k]/object.material.color[k])*
                    std::lerp(double(shade_neutral[k]),double(shade_target[k]),weight);
                const auto observed=evaluated[k]*std::lerp(shade_factors[k],portable_target[k],weight);
                shade_error=std::max(shade_error,std::abs(expected-observed));
              }
            }
            ++samples;painted_samples+=coverage>0;
          }
        std::cout<<"PAINTED_BASE_VRM_HDR case="<<label<<" editable="<<editable<<" samples="<<samples
                 <<" painted="<<painted_samples<<" color_error="<<color_error<<" shade_error="<<shade_error
                 <<" bound="<<proof<<std::endl;
        if(fitted){
          std::cout<<"FITTED_BASE_VRM_HDR case="<<label<<" editable="<<editable<<" bound="<<proof
                   <<" error="<<color_error<<" response="<<response_motion<<std::endl;
          check(response_motion>.035,"The compact base texture retains its authored response through painted cells");
        }
        check(painted_samples>20&&proof<.012&&std::max(color_error,shade_error)<=proof+1e-5,
              "Portable glTF filtering preserves painted color, applicable alpha and the animated shared MToon shade");
      }
      if(separate){
        const auto &group=json.at("meshes").at(prim->source_mesh).at("primitives");
        const auto &lower_part=group.at(0),&upper_part=group.at(prim->source_primitive);
        const auto lower_id=lower_part.at("material").get<int>();
        const auto &lower=materials.at(lower_id),&upper=*found;
        const auto &alpha_info=upper.at("pbrMetallicRoughness").at("baseColorTexture");
        std::ifstream authored_stream(source,std::ios::binary);
        const std::vector<uint8_t> authored{std::istreambuf_iterator<char>(authored_stream),{}};
        check(lower_id!=material&&lower_part.at("attributes")==upper_part.at("attributes")&&
              lower_part.at("indices")==upper_part.at("indices")&&lower_part.value("targets",Json::array())==upper_part.value("targets",Json::array())&&
              lower.at("normalTexture")==upper.at("normalTexture")&&lower.at("occlusionTexture")==upper.at("occlusionTexture")&&
              emission_record(json,data,lower)==emission_record(fixture.j,authored,material_source)&&
              upper.at("alphaMode")=="BLEND"&&!upper.at("extensions").at("VRMC_materials_mtoon").at("transparentWithZWrite").get<bool>(),
              "The HDR layer reuses the original skin, morphs, lighting roles and opaque emission beneath its coverage");
        const auto &bindings=json.at("extensions").at("VRMC_vrm").at("expressions");
        const auto &light=bindings.at("custom").at("paintedHDR").at("materialColorBinds");
        const auto &happy=bindings.at("preset").at("happy");
        const auto upper_color=std::ranges::find_if(happy.at("materialColorBinds"),[&](const auto &bind){
          return bind.at("type")=="color"&&bind.at("material")==material;
        });
        const auto lower_color=std::ranges::find_if(happy.at("materialColorBinds"),[&](const auto &bind){
          return bind.at("type")=="color"&&bind.at("material")==lower_id;
        });
        check(light.size()==1&&light.at(0).at("material")==lower_id&&light.at(0).at("targetValue")==Json({target[0],target[1],target[2],1})&&
              upper_color!=happy.at("materialColorBinds").end()&&
              upper_color->at("targetValue")== (fitted?lower_color->at("targetValue"):
                  painted_color?Json({1,1,1,1}):Json({.75f,.5f,.625f,1})),
              "Source emission targets the opaque primitive and the paint coverage ignores source alpha animation");
        if(expression_uv){
          const auto &carrier=info.at("extensions").at("KHR_texture_transform");
          const auto &paint_uv=prim->extra_uv_sets.at(carrier.at("texCoord").get<unsigned>());
          check(alpha_info.at("extensions")==info.at("extensions")&&carrier.at("offset")==requested_offset&&carrier.at("scale")==source_scale,
                "Separate HDR coverage and emission share the fixed inverse UV set");
          double uv_error=0;
          for(size_t i=0;i<mesh.indices.size();++i)for(size_t k=0;k<2;++k){
            const double mapped=double(paint_uv.at(prim->mesh.indices[i])[k])*source_scale[k]+requested_offset[k];
            uv_error=std::max(uv_error,std::abs(mapped-mesh.uv.at(mesh.indices[i])[k]));
          }
          for(const auto *expression:{&happy,&bindings.at("custom").at("uvAgain")}){
            const auto &targets=expression->at("textureTransformBinds");
            for(const auto material_id:{lower_id,material})
              check(std::ranges::any_of(targets,[&](const auto &bind){
                return bind.at("material")==material_id&&bind.at("offset")==requested_offset&&bind.at("scale")==source_scale;
              }),"UV expression keeps the retained roles synchronized on both HDR primitives");
          }
          check(uv_error<1e-6,"The animated material leaves both paint textures fixed on every corner");
        }
        const auto &imported_upper=loaded.materials.at(size_t(material+1));
        const auto decoded=[&](int tex){
          return decode_import_image(loaded.images.at(loaded.textures.at(tex).image));
        };
        const auto rgba=decoded(imported_upper.color_texture),emission=decoded(imported_upper.emissive_texture);
        const auto padding=detail::EmissionExportAccess::writable_padding(paint);
        const auto &layer=paint.layers().back();
        const auto n=paint.resolution();
        const auto &certificate=upper.at("extras").at("domeSculptPortableEmission");
        const double bound=certificate.at("maximumLinearRadianceError"),alpha_bound=certificate.at("maximumCoverageError");
        if(patterned){
          const auto &original=*object.material_bindings;
          auto authored_view=original.roles[size_t(MToonSlot::Base)];
          const auto &authored_transform=original.material.textures[size_t(MToonSlot::Base)];
          const int selected_uv=authored_transform.transform_texcoord>=0?
              authored_transform.transform_texcoord:int(authored_transform.texcoord);
          const auto source_uv=detail::EmissionExportAccess::prepared_role_uv(paint,selected_uv,{});
          authored_view.texcoord=0;authored_view.uv_transform={1,0,0,1,0,0};
          auto output_view=authored_view;
          output_view.image=std::make_shared<Image>(rgba);
          output_view.wrap_s=output_view.wrap_t=33071;
          const auto &lower_base=lower.at("pbrMetallicRoughness").at("baseColorTexture");
          const auto &original_base=material_source.at("pbrMetallicRoughness").at("baseColorTexture");
          check(lower_base.at("extensions")==original_base.at("extensions")&&
                decoded(loaded.materials.at(size_t(lower_id+1)).color_texture).rgba==authored_view.image->rgba,
                "The lower primitive retains the authored patterned base image and transform");
          const double certified=certificate.at("maximumWeightedBaseRgbError");
          double error=0,minimum=1,maximum=0;
          size_t exercised=0;
          constexpr unsigned samples_per_edge=64;
          for(size_t t=0;t<mesh.indices.size();t+=3)
            for(unsigned i=0;i<samples_per_edge;++i)for(unsigned j=0;i+j<samples_per_edge;++j){
              const double b=(i+.21)/samples_per_edge,c=(j+.39)/samples_per_edge;
              const std::array weights{1.-b-c,b,c};
              std::array<double,2> a_uv{},p_uv{};
              for(size_t k=0;k<3;++k){
                const size_t vertex=mesh.indices[t+k];
                for(size_t axis=0;axis<2;++axis){
                  a_uv[axis]+=weights[k]*source_uv->at(vertex)[axis];
                  p_uv[axis]+=weights[k]*mesh.uv.at(vertex)[axis];
                }
              }
              const auto actual=sample_source_texture(output_view,float(p_uv[0]),float(p_uv[1]),true);
              if(actual[3]==0)continue;
              const auto x=a_uv[0]*authored_transform.scale[0],y=a_uv[1]*authored_transform.scale[1];
              const auto cosine=std::cos(double(authored_transform.rotation)),sine=std::sin(double(authored_transform.rotation));
              const auto expected=sample_source_texture(authored_view,float(cosine*x-sine*y+authored_transform.offset[0]),
                  float(sine*x+cosine*y+authored_transform.offset[1]),true);
              for(size_t k=0;k<3;++k)error=std::max(error,double(actual[3])*std::abs(actual[k]-expected[k]));
              minimum=std::min(minimum,double(actual[0]));maximum=std::max(maximum,double(actual[0]));
              ++exercised;
            }
          std::cout<<"PATTERNED_VRM_HDR editable="<<editable<<" samples="<<exercised<<" weighted_error="<<error
                   <<" bound="<<certified<<" base_variation="<<maximum-minimum<<std::endl;
          check(exercised>75&&maximum-minimum>.02&&error<=certified+1e-5&&certified<.012,
                "Independent fractional colour samples match the rotated patterned base under HDR coverage");
        }
        const auto linear=[](uint8_t code){const double s=code/255.;return s<=.04045?s/12.92:std::pow((s+.055)/1.055,2.4);};
        auto lower_source=paint.source_maps()->emission;
        lower_source.texcoord=0;
        lower_source.uv_transform={1,0,0,1,0,0};
        const auto initial=lower.at("emissiveFactor").get<std::array<float,3>>();
        const auto original_strength=lower.at("extensions").at(strength).at("emissiveStrength").get<double>();
        double error=0,alpha_error=0,motion=0;
        size_t samples=0;
        for(double weight:{0.,.37,1.}){
          const auto sampled=sample_source_texture(lower_source,.33f*source_scale[0]+std::lerp(source_offset[0],requested_offset[0],float(weight)),
              .4f*source_scale[1]+source_offset[1],true);
          const auto neutral=sample_source_texture(lower_source,.33f*source_scale[0]+source_offset[0],.4f*source_scale[1]+source_offset[1],true);
          motion=std::max(motion,std::abs(sampled[0]-double(neutral[0]))*original_strength);
          constexpr std::array w{.63*.39,.37*.39,.63*.61,.37*.61};
          for(size_t y=0;y+1<n;++y)for(size_t x=0;x+1<n;++x){
            const size_t at=y*n+x;
            const std::array corners{at,at+1,at+n,at+n+1};
            double expected_alpha=0,actual_alpha=0;
            std::array<double,3> premult{},straight{};
            for(size_t i=0;i<corners.size();++i){
              const auto t=corners[i];
              actual_alpha+=w[i]*rgba.rgba[t*4+3]/255.;
              for(size_t k=0;k<3;++k)straight[k]+=w[i]*linear(emission.rgba[t*4+k])*
                  imported_upper.emissive[k]*imported_upper.emissive_strength;
              if(padding[t]<0)continue;
              const auto tx=uint32_t(padding[t])%n,ty=uint32_t(padding[t])/n;
              const auto &common=paint.pixel(layer.id,tx,ty);
              const auto value=paint.emission_pixel(layer.id,tx,ty);
              const double cover=double(layer.opacity)*common.data[13]/255*value.coverage;
              expected_alpha+=w[i]*cover;
              for(size_t k=0;k<3;++k)premult[k]+=w[i]*cover*value.physical[k];
            }
            if(expected_alpha>0)++samples;
            alpha_error=std::max(alpha_error,std::abs(actual_alpha-expected_alpha));
            for(size_t k=0;k<3;++k){
              const double background=std::lerp(double(initial[k]),double(target[k]),weight)*original_strength*sampled[k];
              const double independent=background*(1-actual_alpha)+actual_alpha*straight[k];
              error=std::max(error,std::abs(independent-(background*(1-expected_alpha)+premult[k])));
            }
          }
        }
        std::cout<<"INDEPENDENT_VRM_HDR case="<<label<<" editable="<<editable<<" samples="<<samples<<" maximum="<<error
                 <<" bound="<<bound<<" coverage="<<alpha_error<<" original_motion="<<motion<<std::endl;
        check(rgba.width==n&&emission.width==n&&samples>0&&error<=bound+1e-5&&alpha_error<=alpha_bound+1e-6&&
              (expression_uv&&moving_texture?motion>.25:motion==0),
              "Independent linear blend replay keeps moving source and fixed HDR paint within the continuous bound");
        const auto recovered=extract_native_authoring(data);
        check((editable?recovered&&recovered->encode()==subset.encode():!recovered)&&
              document.copy_scene().encode()==imported.scene.encode(),
              "Separate portable HDR primitives keep the exact native mesh, layers, rig and expressions");
        continue;
      }
      if(expression_uv){
        const auto &portable=json.at("extensions").at("VRMC_vrm").at("expressions");
        const auto portable_target=[&](const Json &expression){
          const auto &binds=expression.at("textureTransformBinds");
          const auto bind=std::ranges::find_if(binds,[&](const auto &entry){return entry.at("material")==material;});
          if(bind==binds.end())throw std::runtime_error("Painted HDR lost a UV expression target");
          return std::pair{bind->at("scale").get<Uv>(),bind->at("offset").get<Uv>()};
        };
        const auto [scale_a,offset_a]=portable_target(portable.at("preset").at("happy"));
        const auto [scale_b,offset_b]=portable_target(portable.at("custom").at("uvAgain"));
        const auto &extension=info.at("extensions").at("KHR_texture_transform");
        const auto carrier_index=extension.at("texCoord").get<unsigned>();
        const auto &carrier=prim->extra_uv_sets.at(carrier_index);
        const auto &latest_rim=found->at("extensions").at("VRMC_materials_mtoon").at("rimMultiplyTexture");
        const auto &original_rim=material_source.at("extensions").at("VRMC_materials_mtoon").at("rimMultiplyTexture");
        const auto rim_uv=latest_rim.at("texCoord").get<unsigned>();
        const auto &original_rim_transform=original_rim.at("extensions").at("KHR_texture_transform");
        check(scale_a==source_scale&&scale_b==source_scale&&offset_a==requested_offset&&offset_b==requested_offset&&
              carrier_index!=coordinate&&extension.at("scale")==source_scale&&extension.at("offset")==requested_offset&&
              latest_rim.at("extensions").at("KHR_texture_transform")==original_rim_transform&&rim_uv==original_rim.at("texCoord"),
              "Portable HDR binds a fixed carrier and retains the independent moving rim domain");
        const auto &original_appearance=*object.appearance;
        const auto &original_parts=original_appearance.asset->primitives;
        const auto original_part=std::ranges::find_if(original_parts,[&](const auto &p){
          return p.source_mesh==original_appearance.source_mesh&&p.source_primitive==original_appearance.source_primitive;
        });
        if(original_part==original_parts.end())throw std::runtime_error("Missing the rim's original source primitive");
        const auto &original_rim_uv=original_part->extra_uv_sets.at(rim_uv),&exported_rim_uv=prim->extra_uv_sets.at(rim_uv);
        const auto rim_neutral_scale=original_rim_transform.value("scale",Uv{1,1}),rim_neutral_offset=original_rim_transform.value("offset",Uv{});
        const auto scale=extension.at("scale").get<Uv>(),offset=extension.at("offset").get<Uv>();
        constexpr std::array weights{std::array{0.,0.},std::array{.25,.35},std::array{.75,.625},std::array{1.,1.}};
        double atlas_error=0,rim_error=0,motion=0;
        for(size_t i=0;i<mesh.indices.size();++i)for(size_t k=0;k<2;++k){
          const auto live=mesh.indices[i],emitted=prim->mesh.indices[i];
          const auto expected_rim=original_rim_uv.at(original_appearance.source_vertices.at(live))[k];
          for(const auto &weight:weights){
            const auto sample=[&](double u,const Uv &s,const Uv &o,const Uv &a,const Uv &b,const Uv &x,const Uv &y){
              return u*(s[k]+(a[k]-s[k])*weight[0]+(b[k]-s[k])*weight[1])+o[k]+(x[k]-o[k])*weight[0]+(y[k]-o[k])*weight[1];
            };
            const auto mapped=sample(carrier[emitted][k],scale,offset,scale_a,scale_b,offset_a,offset_b);
            const auto expected=sample(expected_rim,rim_neutral_scale,rim_neutral_offset,source_scale,source_scale,requested_offset,requested_offset);
            const auto current=sample(exported_rim_uv[emitted][k],rim_neutral_scale,rim_neutral_offset,scale_a,scale_b,offset_a,offset_b);
            atlas_error=std::max(atlas_error,std::abs(mapped-double(mesh.uv[live][k])));
            rim_error=std::max(rim_error,std::abs(current-expected));
            motion=std::max(motion,std::abs(current-(expected_rim*rim_neutral_scale[k]+rim_neutral_offset[k])));
          }
        }
        std::cout<<"PAINTED_VRM_UV case="<<label<<" editable="<<editable<<" atlas_error="<<atlas_error
                 <<" rim_error="<<rim_error<<" rim_motion="<<motion<<std::endl;
        check(atlas_error<1e-6&&rim_error<1e-6&&motion>.03,
              "Independent expression replay keeps painted coordinates fixed and the authored rim moving across mixed weights");
      }
      const auto &core=loaded.materials.at(size_t(material+1));
      const auto atlas=decode_import_image(loaded.images.at(loaded.textures.at(core.emissive_texture).image));
      const auto padding=detail::EmissionExportAccess::writable_padding(paint);
      const auto &layer=paint.layers().back();
      const auto &maps=*paint.source_maps();
      const auto to_linear=[](uint8_t byte){const double s=byte/255.;return s<=.04045?s/12.92:std::pow((s+.055)/1.055,2.4);};
      std::array<float,3> exported_target=core.emissive;
      if(animated){
        const auto &bind=json.at("extensions").at("VRMC_vrm").at("expressions").at("custom").at("paintedHDR").at("materialColorBinds").at(0);
        check(bind.at("material")==material,"Painted emission expression follows the actual remapped material");
        for(size_t k=0;k<3;++k)exported_target[k]=bind.at("targetValue").at(k).get<float>();
      }
      double error=0,target_error=0,peak=0;size_t painted=0;
      for(size_t i=0;i<padding.size();++i)if(padding[i]>=0){
        const auto x=uint32_t(padding[i])%paint.resolution(),y=uint32_t(padding[i])/paint.resolution();
        const auto &pixel=paint.pixel(layer.id,x,y);
        const auto sample=paint.emission_pixel(layer.id,x,y);
        const double cover=double(layer.opacity)*pixel.data[13]/255*sample.coverage;
        painted+=cover!=0;
        const auto point=detail::EmissionExportAccess::writable_sample(paint,i);
        const auto texture=sample_surface_texture(mesh,maps,maps.emission,point.face,point.bary,true);
        const auto original_scale=material_source.value("extensions",Json::object())
            .value(strength,Json::object()).value("emissiveStrength",1.f);
        for(size_t k=0;k<3;++k){
          const auto source_term=texture[k]*(1-cover);
          const auto fixed=sample.physical[k]*cover;
          const auto expect=object.material.emissive[k]*source_term+fixed;
          const auto linear=to_linear(atlas.rgba.at(i*4+k))*core.emissive_strength;
          error=std::max(error,std::abs(expect-linear*core.emissive[k]));
          if(animated)target_error=std::max(target_error,std::abs(target[k]*original_scale*source_term+fixed-linear*exported_target[k]));
          peak=std::max(peak,expect);
        }
      }
      const double receipt=found->at("extras").at("domeSculptPortableEmission").at("maximumAbsoluteTexelQuantizationError");
      std::cout<<"PAINTED_VRM_HDR case="<<label<<" editable="<<editable<<" animated="<<animated<<" peak="<<peak<<" painted="<<painted<<" neutral_error="<<error<<" target_error="<<target_error<<std::endl;
      check(atlas.width==paint.resolution()&&atlas.height==paint.resolution()&&painted>0&&peak>1&&
            error<=receipt+2e-5&&error<.075&&target_error<.075,
            "Independent decoded HDR texels reproduce original image and FLOAT paint radiance within quantization error");
      const auto recovered=extract_native_authoring(data);
      check(editable?recovered&&recovered->encode()==subset.encode():!recovered,
            "Editable retains the exact visible FLOAT layer and Standard emits the portable view");
      check(document.copy_scene().encode()==imported.scene.encode(),"HDR composition preserves the exact live paint and rig");
    }
    if(test==PaintCase::Color){
      ink.emission={0,0,11};
      paint.begin_stroke();paint.stamp(spot,ink);
      check(paint.end_stroke(),"The animated channel now has independent fixed FLOAT paint");
      document.replace(imported.scene);settled(document);
      const auto protected_file=out/"painted-hdr-expression-editable.vrm";
      const auto read=[&]{std::ifstream file(protected_file,std::ios::binary);
        return std::vector<uint8_t>{std::istreambuf_iterator<char>(file),{}};};
      const auto before=read();
      bool refused=false;
      try{document.export_asset(protected_file,AssetExportFormat::EditableAvatar256).get();}
      catch(const std::exception &error){
        refused=std::string_view(error.what()).find("independent fixed and responsive textures")!=std::string_view::npos;
      }
      check(refused&&read()==before,"Independently varying fixed and animated HDR terms preserve the prior destination on refusal");
    }
  }
}
void verify_prepared_avatar(const Scene &baked,const std::filesystem::path &out,bool emission_expression=false){
  auto scene=baked.snapshot();
  const auto source=scene.active().appearance->asset;
  std::vector<uint64_t> emitted;
  for(const auto &object:scene.objects())if(object.appearance&&object.appearance->asset==source){
    scene.object(object.id).visible=true;
    emitted.push_back(object.id);
  }
  const auto subset=detail::emission_export_subset(scene,emitted);
  Document document;
  document.replace(scene);settled(document);
  for(const bool editable:{false,true}){
    const auto path=out/(editable?"prepared-editable.vrm":"prepared-standard.vrm");
    document.export_asset(path,editable?AssetExportFormat::EditableAvatar256:AssetExportFormat::Avatar).get();
    std::ifstream stream(path,std::ios::binary);
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(stream),{}};
    const auto gltf=Json::parse(bytes.begin()+20,bytes.begin()+20+word(bytes,12));
    const auto &metadata=gltf.at("extensions").at("VRMC_vrm");
    const auto restored=editable?extract_native_authoring(bytes):extract_native_emission(bytes);
    check(restored&&restored->encode()==subset.encode()&&document.copy_scene().encode()==scene.encode(),
          "Direct avatar export reopens its exact native Bake and keeps the live avatar untouched");
    const bool has_uv_expression=metadata.at("expressions").contains("custom")&&
        metadata.at("expressions").at("custom").contains("uvAgain");
    if(editable&&has_uv_expression){
      Document reopened;
      reopened.replace(*restored);
      settled(reopened);
      const auto roundtrip=out/"prepared-editable-reopen.vrm";
      reopened.export_asset(roundtrip,AssetExportFormat::EditableAvatar256).get();
      std::ifstream again(roundtrip,std::ios::binary);
      check(std::vector<uint8_t>{std::istreambuf_iterator<char>(again),{}}==bytes,
            "Editable VRM emits identical texture-transform metadata after native reopen");
    }
    const auto &nodes=gltf.at("nodes"),&meshes=gltf.at("meshes");
    const auto node=std::find_if(nodes.begin(),nodes.end(),[&](const auto &n){
      return n.contains("mesh")&&meshes.at(n.at("mesh").template get<size_t>()).at("primitives").size()==2;
    });
    check(node!=nodes.end()&&node->contains("skin"),"The independent MToon sides share one original avatar skin node");
    const auto node_id=size_t(node-nodes.begin()),mesh_id=node->at("mesh").get<size_t>();
    const auto &parts=meshes[mesh_id]["primitives"],&materials=gltf.at("materials");
    const auto front=parts[0].at("material").get<size_t>(),back=parts[1].at("material").get<size_t>();
    const auto &a=materials.at(front),&b=materials.at(back);
    if(!editable&&has_uv_expression&&a.at("normalTexture").contains("extensions"))
      verify_archive_free_uv(gltf,bytes,out,front,back);
    check(front!=back&&a.at("doubleSided")==false&&b.at("doubleSided")==false&&
          a.at("normalTexture")!=b.at("normalTexture")&&a.at("emissiveTexture")==b.at("emissiveTexture")&&
          a.at("extensions").contains("VRMC_materials_mtoon")&&b.at("extensions").contains("VRMC_materials_mtoon")&&
          a.at("extras")==Json::array({"authored material data",17})&&a.at("extras")==b.at("extras")&&
          !gltf.at("extensions").contains("KHR_materials_variants"),
          "A standard avatar viewer receives both independently lit MToon sides directly");
    const auto &happy=metadata.at("expressions").at("preset").at("happy");
    for(const auto material:{front,back})
      check(std::ranges::any_of(happy.at("materialColorBinds"),[&](const auto &bind){return bind.at("material")==material&&bind.at("type")=="rimColor";}),
            "The authored rim expression targets each emitted MToon side");
    if(metadata.at("expressions").contains("custom")&&metadata.at("expressions").at("custom").contains("shadowControl"))
      verify_prepared_avatar_shade(scene,gltf,bytes,a,b,front,back);
    if(emission_expression)verify_prepared_avatar_glow(scene.active(),gltf,bytes,a,b,front,back);
    if(metadata.at("expressions").contains("custom")&&metadata.at("expressions").at("custom").contains("baseControl"))
      verify_prepared_avatar_base(scene.active(),gltf,bytes,a,b,front,back);
    check(std::ranges::any_of(happy.at("morphTargetBinds"),[&](const auto &bind){return bind.at("node")==node_id&&bind.at("index")==0;})&&
          std::ranges::any_of(metadata.at("firstPerson").at("meshAnnotations"),[&](const auto &entry){return entry.at("node")==node_id;})&&
          metadata.contains("lookAt")&&gltf.at("extensions").contains("VRMC_springBone"),
          "The same avatar node carries the morph expression and first-person visibility, alongside look-at and springs");
    ImportLimits limits;
    limits.allow_vrm_metadata=true;
    const auto portable=import_glb(bytes,limits);
    for(const int side:{0,1}){
      const auto part=std::ranges::find_if(portable.primitives,[&](const auto &p){return p.source_mesh==int(mesh_id)&&p.source_primitive==side;});
      check(part!=portable.primitives.end(),"An independent GLB reader opens the direct VRM primitive");
      verify_portable_pose(portable,*part,node_id,scene,side==1);
      if(has_uv_expression)
        verify_prepared_avatar_uv(scene,*part,side==0?a:b,metadata,side==0?front:back,side==1);
    }
  }
}
void verify_prepared_avatar_refusal(Scene scene,const std::filesystem::path &out,
    std::string_view reason,const char *message){
  const auto origin=scene.active().appearance->asset;
  for(const auto &part:scene.objects())if(part.appearance&&part.appearance->asset==origin)
    scene.object(part.id).visible=true;
  Document document;
  document.replace(scene);settled(document);
  const auto read=[](const std::filesystem::path &path){
    std::ifstream file(path,std::ios::binary);
    return std::vector<uint8_t>{std::istreambuf_iterator<char>(file),{}};
  };
  for(bool editable:{false,true}){
    const auto path=out/(editable?"prepared-editable.vrm":"prepared-standard.vrm");
    const auto previous=read(path);
    bool rejected=false;
    try{document.export_asset(path,editable?AssetExportFormat::EditableAvatar256:AssetExportFormat::Avatar).get();}
    catch(const std::exception &error){
      rejected=std::string_view(error.what()).find(reason)!=std::string_view::npos;
    }
    check(rejected&&!previous.empty()&&read(path)==previous&&document.copy_scene().encode()==scene.encode(),
          message);
  }
}
void verify_prepared_avatar_emission(Scene scene,const std::filesystem::path &out){
  const auto native=scene.active().painted->baked();
  const auto make_bake=[&](bool independent){
    auto bake=*native;
    bake.emission_field=BakedEmissionField::generate_compact(scene.active().painted->resolution(),[&](size_t at){
      const float coverage=std::array{.25f,.5f,1.f}[at%3];
      const float fixed=independent?coverage:.5f*(1-coverage);
      return BakedEmissionSample{{},{fixed,0.f,3.f*coverage},coverage};
    });
    auto &paint=scene.active().painted;
    paint->clear_bake();
    detail::install_native_bake(*paint,std::move(bake),BakedNormalWrite::Replace);
  };
  make_bake(false);
  verify_prepared_avatar(scene,out,true);
  make_bake(true);
  verify_prepared_avatar_refusal(std::move(scene),out,"independent fixed and responsive textures",
      "An independent fixed glow field rejects lossy export and preserves the destination and native project");
}
void verify_prepared_avatar_base(Scene scene,const std::filesystem::path &out){
  const auto native=scene.active().painted->baked();
  const auto make_bake=[&](bool independent,bool uniform_coverage){
    auto bake=*native;
    for(size_t at=0;at<bake.coverage.size();++at){
      const bool full=!uniform_coverage&&at%3==0;
      bake.coverage[at]=full?255:128;
      auto *rgba=bake.maps.color.rgba.data()+4*at;
      rgba[0]=full?(independent?110:0):110;
      rgba[1]=0;
      rgba[3]=full?0:128;
    }
    auto &paint=scene.active().painted;
    paint->clear_bake();
    paint->layer_properties(paint->layers().front().name,false,1.f);
    detail::install_native_bake(*paint,std::move(bake),BakedNormalWrite::Replace);
  };
  make_bake(false,false);
  verify_prepared_avatar(scene,out);
  make_bake(true,false);
  verify_prepared_avatar_refusal(scene,out,"independent painted and responsive textures",
      "Independent base paint rejects lossy export and preserves the destination and editable layers");
  make_bake(false,true);
  const auto masked=out/"stable-mask";
  std::filesystem::create_directories(masked);
  scene.active().material.alpha=Material::AlphaMode::Mask;
  scene.active().material.alpha_cutoff=.15f;
  verify_prepared_avatar(scene,masked);
  scene.active().material.alpha_cutoff=.5f;
  verify_prepared_avatar_refusal(std::move(scene),masked,"approaches its mask threshold",
      "A moving cutout crossing rejects portable export and preserves native scene and output");
}
void verify_bake_export(Document &document,const Scene &authored,const std::filesystem::path &path,
                        bool editable,bool prepared_colors=false,bool shared_shade_ldr=false) {
  document.export_asset(path,editable?AssetExportFormat::EditableGlb256:AssetExportFormat::Glb).get();
  std::ifstream file(path,std::ios::binary);
  const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(file),{}};
  const size_t bin=20+word(bytes,12);
  if(word(bytes,bin+4)!=0x004e4942)throw std::runtime_error("Editable GLB has no binary image chunk");
  const auto gltf=Json::parse(bytes.begin()+20,bytes.begin()+bin);
  const auto &extras=gltf.at("extras");
  size_t mesh=0,node=0;
  if(editable){
    const auto &map=extras.at("domeSculptAuthoring").at("objects").at(0);
    mesh=map.at("mesh").get<size_t>();
    node=map.at("node").get<size_t>();
    check(Scene::load(path).encode()==authored.encode()&&document.copy_scene().encode()==authored.encode(),
          "Editable GLB reopens the exact HDR Bake, pose, atlas and recipe");
    check(!extras.contains("domeSculptEmission")&&map.at("object")==std::to_string(authored.active().id),
          "Editable GLB owns one native project with an authenticated portable mesh");
  }else{
    const auto &field=extras.at("domeSculptEmission").at("images").at(0);
    node=field.at("node").get<size_t>();
    mesh=gltf.at("nodes").at(node).at("mesh").get<size_t>();
    const auto reopened=extract_native_emission(bytes);
    check(reopened&&reopened->encode()==authored.encode(),
          "Standard GLB restores the exact original scene through its emission package");
  }
  const auto &primitives=gltf.at("meshes").at(mesh).at("primitives");
  const auto &primitive=primitives.at(0);
  const auto &core=gltf.at("materials").at(primitive.at("material").get<size_t>());
  const auto variant_id=primitive.at("extensions").at("KHR_materials_variants").at("mappings").at(0).at("material").get<size_t>();
  const auto &toon=gltf.at("materials").at(variant_id);
  check(!core.value("extensions",Json::object()).contains("VRMC_materials_mtoon")&&
        toon.at("extensions").contains("VRMC_materials_mtoon")&&
        core.at("normalTexture").at("index")!=toon.at("normalTexture").at("index")&&
        core.at("pbrMetallicRoughness").contains("baseColorTexture")&&
        core.at("pbrMetallicRoughness").contains("metallicRoughnessTexture")&&core.contains("occlusionTexture"),
        "Portable glTF retains the baked color, ORM and independent Core and MToon normal images");
  const auto image=[&](const Json &slot) {
    const auto coordinate=slot.value("texCoord",0u);
    if(!primitive.at("attributes").contains("TEXCOORD_"+std::to_string(coordinate)))
      throw std::runtime_error("Portable baked material has no emitted coordinate accessor");
    const auto &texture=gltf.at("textures").at(slot.at("index").get<size_t>());
    const auto &view=gltf.at("bufferViews").at(gltf.at("images").at(texture.at("source").get<size_t>()).at("bufferView").get<size_t>());
    return decode_projection_png(std::span<const uint8_t>(bytes).subspan(bin+8+view.value("byteOffset",size_t{}),
        view.at("byteLength").get<size_t>()));
  };
  const auto normals=image(core.at("normalTexture")),mtoon=image(toon.at("normalTexture"));
  check(normals.width==64&&mtoon.width==64&&normals.rgba!=mtoon.rgba,
        "The portable normal textures contain visibly distinct baked directions on the authored grid");
  const auto &painted=*authored.active().painted;
  const auto srgb=[](double value){return value<=.04045?value/12.92:std::pow((value+.055)/1.055,2.4);};
  if(prepared_colors){
    const auto &attributes=primitive.at("attributes");
    const auto pbr=image(core.at("pbrMetallicRoughness").at("baseColorTexture"));
    const auto common=image(toon.at("pbrMetallicRoughness").at("baseColorTexture"));
    check(pbr.rgba!=common.rgba&&!attributes.contains("COLOR_0")&&attributes.contains("TANGENT")&&
          attributes.contains("JOINTS_0")&&attributes.contains("WEIGHTS_0")&&
          primitive.at("targets").at(0).contains("POSITION"),
          "Portable materials keep resolved PBR and common MToon colors while retaining tangents, skin and morphs");
    const auto portable=import_glb(bytes);
    const auto imported=std::ranges::find(portable.primitives,int(mesh),&ImportedPrimitive::source_mesh);
    check(imported!=portable.primitives.end()&&!portable.skins.empty()&&!imported->morph_targets.empty()&&
          !imported->influences.empty()&&!imported->tangents.empty()&&imported->colors.empty(),
          "The glTF consumer decodes the emitted rig, morphs and tangent stream without native extras");
    verify_portable_pose(portable,*imported,node,authored);
    const bool two_sided=painted.baked()->maps.mtoon_back_normal&&authored.active().material.double_sided;
    check(primitives.size()==1+size_t(two_sided),"Only a visible independent MToon back face adds a portable primitive");
    if(two_sided){
      const auto &back=primitives.at(1);
      const auto &default_back=gltf.at("materials").at(back.at("material").get<size_t>());
      const auto &mapping=back.at("extensions").at("KHR_materials_variants").at("mappings").at(0);
      const auto &back_material=gltf.at("materials").at(mapping.at("material").get<size_t>());
      const auto back_image=image(back_material.at("normalTexture"));
      check(core.at("doubleSided")==true&&default_back.at("alphaMode")=="MASK"&&
            default_back.at("alphaCutoff").get<float>()>0&&
            default_back.at("pbrMetallicRoughness").at("baseColorFactor").at(3)==0&&mapping.at("variants")==Json::array({0})&&
            toon.at("doubleSided")==false&&back_material.at("doubleSided")==false&&
            back_material.at("emissiveTexture")==toon.at("emissiveTexture")&&back_image.rgba!=mtoon.rgba,
            "The variant draws separately culled MToon sides with distinct normal atlases and shared radiance");
      const auto reversed=std::ranges::find_if(portable.primitives,[&](const ImportedPrimitive &part){
        return part.source_mesh==int(mesh)&&part.source_primitive==1;
      });
      check(reversed!=portable.primitives.end()&&reversed->tangents==imported->tangents,
            "An independent glTF decode shares the exact tangent stream between sides");
      auto winding=imported->mesh.indices;
      for(size_t at=0;at<winding.size();at+=3)std::swap(winding[at+1],winding[at+2]);
      const auto opposite=[](Vec3 a,Vec3 b){return a.x==-b.x&&a.y==-b.y&&a.z==-b.z;};
      check(reversed->mesh.indices==winding&&std::ranges::equal(reversed->mesh.normals,imported->mesh.normals,opposite)&&
            reversed->morph_targets.size()==imported->morph_targets.size()&&
            !imported->morph_targets.front().normals.empty(),
            "The portable back face reverses winding and geometric normals with actual morph normal deltas");
      for(size_t target=0;target<reversed->morph_targets.size();++target)
        check(std::ranges::equal(reversed->morph_targets[target].normals,imported->morph_targets[target].normals,opposite),
              "Back-face morph normal deltas are the exact opposites of the front-face deltas");
      verify_portable_pose(portable,*reversed,node,authored,true);
    }
    check(core.at("emissiveTexture")!=toon.at("emissiveTexture"),
          "Core and MToon each receive their own emission raster");
    if(shared_shade_ldr){
      const auto &typed=toon.at("extensions").at("VRMC_materials_mtoon");
      const auto shade=image(typed.at("shadeMultiplyTexture"));
      check(typed.at("shadeColorFactor")==Json::array({1,1,1})&&
            shade.rgba!=common.rgba,
            "The painted shared shade exports its own composite with the shade color applied once");
      const auto factor=authored.active().material_bindings->material.parameters.shade_color;
      const std::array shade_factor{factor.x,factor.y,factor.z};
      PaintSourceTexture base;
      base.image=std::make_shared<const Image>(common);
      base.wrap_s=base.wrap_t=33071;
      base.min_filter=base.mag_filter=9729;
      double shade_error=0;
      for(size_t i=0;i<painted.baked()->coverage.size();++i){
        if(painted.baked()->coverage[i]!=255||!shade.rgba.at(4*i+3))continue;
        const auto rgb=sample_source_texture(base,(float(i%shade.width)+.5f)/shade.width,
            (float(i/shade.width)+.5f)/shade.height,true);
        for(size_t k=0;k<3;++k){
          const double linear=double(rgb[k])*shade_factor[k]/authored.active().material.color[k];
          const double encoded=linear<=.0031308?linear*12.92:1.055*std::pow(linear,1/2.4)-.055;
          shade_error=std::max(shade_error,std::abs(encoded*255-shade.rgba.at(4*i+k)));
        }
      }
      std::cout<<"LINKED_SHARED_SHADE_MAX_CODE_ERROR "<<shade_error<<std::endl;
      check(shade_error<2,"Shared shade uses the untinted common Bake on covered image samples");
    }
  }
  double error=0;
  for(const auto *material:{&core,&toon}){
    const auto emission=image(material->at("emissiveTexture"));
    const auto &extensions=material->value("extensions",Json::object());
    const auto strength=extensions.contains("KHR_materials_emissive_strength")?
        extensions.at("KHR_materials_emissive_strength").at("emissiveStrength").get<double>():1.;
    const auto factor=material->at("emissiveFactor").get<std::array<double,3>>();
    for(size_t i=0;i<painted.baked()->coverage.size();++i)if(painted.baked()->coverage[i]){
      for(size_t k=0;k<3;++k){
        const double x=emission.rgba.at(4*i+k)/255.;
        const auto value=srgb(x)*factor[k]*strength;
        const double source=shared_shade_ldr?srgb(painted.baked()->maps.emission.rgba.at(4*i+k)/255.):
            painted.baked()->emission_field->texel(i).absolute[k];
        error=std::max(error,std::abs(value-source));
      }
    }
  }
  if(!prepared_colors)check(core.at("emissiveTexture")==toon.at("emissiveTexture"),
        "The existing source material retains its shared portable emission binding");
  std::cout<<"LINKED_HDR_EXPORT prepared_colors="<<prepared_colors<<" maximum_emission_error="<<error<<std::endl;
  check(error<.04,
        "Independent sRGB decoding verifies unclipped radiance in both portable materials");
}
Mesh visible_mesh(const Scene &scene) {
  Document document;
  document.replace(scene);
  settled(document);
  const auto snapshot=document.frame().surface;
  const auto &rest=scene.active().painted->mesh();
  Mesh visible=rest;
  size_t visited=0;
  for(const auto &range:snapshot->ranges)if(range.object==scene.active().id){
    if(range.paint_winding_reversed)
      throw std::runtime_error("Expected a forward visible range for this fixture");
    const auto faces=scene.active().texture_sets?texture_set_view(scene.active(),range.texture_set).domain->triangles():
        std::span<const uint32_t>{};
    for(size_t c=0;c<range.count;++c){
      const auto corner=faces.empty()?c:size_t(faces[c/3])*3+c%3;
      const auto v=rest.indices.at(corner),current=snapshot->mesh.indices.at(range.first+c);
      visible.positions[v]=snapshot->mesh.positions.at(current);
      visible.normals[v]=snapshot->mesh.normals.at(current);
    }
    visited+=range.count;
  }
  if(visited!=rest.indices.size())throw std::runtime_error("The viewport omitted the fixture's authored triangles");
  return visible;
}
uint64_t donor(Scene &scene,Mesh visible,bool paired,bool ldr=false) {
  const auto id=scene.add("Posed projection donor",Volume{});
  auto &object=scene.object(id);
  object.visible=false;object.mesh_active=true;
  for(auto &p:visible.positions)p.z+=.00125f;
  object.painted=std::make_shared<PaintedMesh>(visible,64);
  object.material.color={.24f,.63f,.33f,1};
  if(paired){
    auto binding=std::make_shared<SourceMaterialBindings>();
    binding->has_mtoon=true;
    object.material_bindings=binding;
    const auto image=[](const std::array<uint8_t,4> &bytes){
      Image result{64,64,std::vector<uint8_t>(64*64*4)};
      for(size_t i=0;i<result.rgba.size();i+=4)
        std::copy(bytes.begin(),bytes.end(),result.rgba.begin()+i);
      return result;
    };
    BakedTextures bake;
    bake.maps.color=image({96,182,130,255});
    bake.maps.metal_rough=image({255,147,30,255});
    bake.maps.normal=image({168,113,247,255});
    bake.maps.mtoon_normal=image({83,163,241,255});
    bake.coverage.assign(64*64,255);
    if(ldr)bake.maps.emission=image({83,37,25,255});
    else bake.emission_field=BakedEmissionField::generate_compact(64,[](size_t) {
      return BakedEmissionSample{{},{8.f,2.5f,.375f},1};
    });
    bake.resolved_normal_override=true;
    object.painted->install_bake(std::move(bake));
  }
  return id;
}
uint64_t linked_cage(Scene &scene,uint64_t target) {
  const auto cage=scene.duplicate(target);
  auto &object=scene.object(cage);
  auto shift=AffineTransform{}.matrix();shift[14]=.004;
  const auto parent=scene.parent_matrix(cage);
  object.affine_edit=std::make_shared<NativeAffineEdit>(parent.inverse()*AffineTransform(shift)*parent*
      (object.affine_edit?object.affine_edit->matrix():AffineTransform{}));
  object.visible=false;object.name="Linked original rig cage";
  scene.select(target);
  return cage;
}
void verify_partial_color_rebake(Scene scene,Mesh visible,const std::filesystem::path &out) {
  const auto target=scene.active().id;
  const auto previous=scene.active().painted->baked();
  Vec3 center{};
  for(const auto p:visible.positions)center+=p;
  center=center/float(visible.positions.size());
  for(auto &p:visible.positions)p=center+(p-center)*.68f;
  const auto source=donor(scene,std::move(visible),false);
  scene.select(target);
  const auto before=scene.encode();
  ObjectBakeSettings settings;
  settings.front_mm=settings.back_mm=4;
  settings.ao_samples=settings.padding=0;
  settings.allow_partial=true;
  settings.prepare_colors=true;
  auto expected=scene.snapshot();
  const auto report=bake_object(expected,source,settings);
  std::cout<<"PRIOR_COLOR_REBAKE projected="<<report.projected
           <<" inherited_misses="<<report.preserved_misses<<std::endl;
  const auto &after=expected.active();
  const auto &bake=*after.painted->baked();
  const auto &origin=*after.material_bindings->color_preparation;
  check(report.color_prepared&&report.projected>100&&report.preserved_misses>100&&
        origin.original_paint->baked()==previous&&
        origin.original_paint->layers().front().tiles==scene.active().painted->layers().front().tiles,
        "Partial posed rebake prepares colors and keeps the exact prior Bake and sparse paint as its before-state");
  size_t inherited=0;
  const auto same_pixel=[](const Image &a,const Image &b,size_t texel){
    return std::equal(a.rgba.data()+4*texel,a.rgba.data()+4*texel+4,b.rgba.data()+4*texel);
  };
  for(size_t i=0;i<previous->coverage.size();++i){
    if(!previous->coverage[i]||!same_pixel(bake.maps.color,previous->maps.color,i))continue;
    const auto a=bake.emission_field->texel(i),b=previous->emission_field->texel(i);
    if(bake.coverage[i]==previous->coverage[i]&&same_pixel(bake.maps.normal,previous->maps.normal,i)&&
       same_pixel(bake.maps.mtoon_normal,previous->maps.mtoon_normal,i)&&
       same_pixel(bake.maps.metal_rough,previous->maps.metal_rough,i)&&
       a.absolute==b.absolute&&a.legacy==b.legacy&&a.coverage==b.coverage)
      ++inherited;
  }
  check(inherited>=report.preserved_misses,
        "Prior misses keep their original coverage, PBR and MToon normals, ORM and FLOAT emission");
  Document document;document.replace(scene);settled(document);
  document.bake_from_object(source,settings);
  const auto path=out/"linked-rig-color-rebake.dsculpt";
  document.save_async(path).get();settled(document);
  const auto encoded=expected.encode();
  check(document.copy_scene().encode()==encoded&&Scene::load(path).encode()==encoded,
        "Ordered Save reopens both the prepared rebake and its exact prior field");
  auto missing_origin=encoded;
  auto &scene_fields=missing_origin.contains("payload")?missing_origin.at("payload"):missing_origin;
  scene_fields.at("source_materials").at("color_preparations").at(0).at("appearance")=nullptr;
  bool rejected=false;
  try{(void)Scene::decode(missing_origin);}catch(const std::invalid_argument &){rejected=true;}
  check(rejected,"An archive cannot use the retained paired Bake as a color origin without its source appearance");
  const auto asset=out/"linked-rig-color-rebake-editable.glb";
  document.export_asset(asset,AssetExportFormat::EditableGlb256).get();
  check(Scene::load(asset).encode()==encoded,
        "Editable GLB restores the partial rebake and its original material and Bake history");
  check(document.undo()&&document.copy_scene().encode()==before&&
        document.redo()&&document.copy_scene().encode()==encoded,
        "One Undo restores the prior independent-sampling Bake and Redo restores the prepared rebake");
}
void verify_bake(Scene scene,const std::filesystem::path &out,bool imported) {
  const auto target=scene.active().id;
  const auto before_pose=visible_mesh(scene);
  const auto joint=scene.active().deformation->humanoid->joints.at("head");
  RigEdit pose;
  pose.joint=JointAdjustment{joint,{0,12,0},{.032f,0,.07f}};
  if(imported)pose.morph=MorphWeightEdit{0,.55f};
  edit_rig(scene,target,pose);
  const auto visible=visible_mesh(scene);
  check(length(visible.positions[0]-before_pose.positions[0])>.035f,
        "The genuine imported rig moves the visible recipient well outside a 4 mm rest-pose projection");
  const auto source=donor(scene,visible,imported);
  scene.select(target);
  ObjectBakeSettings settings;
  settings.front_mm=settings.back_mm=4;
  settings.ao_samples=settings.padding=0;
  settings.supersample=true;
  settings.allow_partial=true;
  if(imported)settings.cage_object=linked_cage(scene,target);
  const auto base=scene.encode();
  const auto &before=scene.active();
  const auto previous=before.painted->layers().front().tiles;
  auto interrupted=scene.snapshot();
  bool cancel=false;
  try {
    bake_object(interrupted,source,settings,[&]{return cancel;},[&](float n){cancel=n>=.9f;});
    throw std::logic_error("Cancelled Bake unexpectedly returned");
  } catch(const std::runtime_error &) {
    check(cancel&&interrupted.encode()==base,"Late Bake cancellation preserves the complete posed scene and original rig");
  }
  auto expected=scene.snapshot();
  const auto report=bake_object(expected,source,settings);
  const auto result=active_texture_set(expected.active()).painted->baked();
  std::cout<<"LINKED_RIG_BAKE imported="<<imported<<" projected="<<report.projected
           <<" missed="<<report.missed<<" rays="<<report.rays<<std::endl;
  check(report.projected>600&&report.rays>report.projected&&
        report.projected>report.missed*4&&result,
        "Projection rays Bake the actual displaced pose with substantial coverage");
  if(imported)
    check(!result->maps.mtoon_normal.rgba.empty()&&result->maps.normal.rgba!=result->maps.mtoon_normal.rgba&&
          expected.active().bake_recipe->cage->object==settings.cage_object,
          "The imported target keeps separate PBR and MToon normal images and restores its linked cage recipe");
  check(expected.active().deformation==before.deformation&&expected.active().appearance==before.appearance&&
        expected.active().painted->mesh_owner()==before.painted->mesh_owner()&&
        expected.active().painted->layers().front().tiles==previous,
        "Bake preserves the immutable rest mesh, skin, authoring paint and original model owner");
  if(imported)check(expected.active().painted->source_sampling_original()==before.painted->source_sampling_original(),
        "The imported target retains its original UV and image sampling owner");
  else check(texture_set_view(expected.active(),1).painted==texture_set_view(before,1).painted&&
        texture_set_view(expected.active(),1).domain==texture_set_view(before,1).domain,
        "Baking the active texture set preserves the other set's paint and face membership");
  auto interactive=scene.snapshot();
  if(imported){
    interactive.active().bake_recipe=capture_bake_recipe(interactive,source,settings);
    interactive.save(out/"linked-rig-interactive.dsculpt");
    auto interactive_result=interactive.snapshot();
    bake_object(interactive_result,source,settings);
    interactive_result.save(out/"linked-rig-interactive-result.dsculpt");
  }
  Document document;document.replace(scene);settled(document);
  document.bake_from_object(source,settings);
  const auto path=out/(imported?"linked-rig-imported.dsculpt":"linked-rig-accessory.dsculpt");
  document.save_async(path).get();settled(document);
  check(document.copy_scene().encode()==expected.encode()&&Scene::load(path).encode()==expected.encode(),
        "The ordinary Bake command and ordered Save reopen the exact posed result");
  if(imported)verify_bake_export(document,expected,out/"linked-rig-imported-editable.glb",true);
  check(document.undo()&&document.copy_scene().encode()==base&&
        document.redo()&&document.copy_scene().encode()==expected.encode(),
        "One Undo and Redo restores the complete Bake and rig endpoints");
  if(imported)verify_partial_color_rebake(std::move(expected),visible,out);
}
void verify_color_bake(Scene scene,const std::filesystem::path &out,bool shared_shade_ldr=false,
                      bool has_legacy_bake=false,bool intrinsic_normal=false,bool avatar_bake=false,
                      AvatarExpression expression=AvatarExpression::None) {
  const auto target=scene.active().id;
  const auto before_pose=visible_mesh(scene);
  const auto joint=scene.active().deformation->humanoid->joints.at("head");
  RigEdit pose;
  pose.joint=JointAdjustment{joint,{0,12,0},{.032f,0,.07f}};
  pose.morph=MorphWeightEdit{0,.55f};
  edit_rig(scene,target,pose);
  const auto visible=visible_mesh(scene);
  check(length(visible.positions[0]-before_pose.positions[0])>.035f,
        "The colored source has an actual pose and morph outside the projection distance");
  auto source=donor(scene,visible,true,shared_shade_ldr);
  scene.select(target);
  std::shared_ptr<const PaintedMesh> converted_history;
  if(has_legacy_bake){
    // Load the native event shape that predates explicit PBR color baking.
    auto event=*scene.object(source).painted->baked();
    event.resolved_normal_override=false;
    if(intrinsic_normal){
      // Some texels are fully protected or only partly covered by the old
      // Bake. The neighboring authored normal image must still contribute.
      const auto width=event.maps.normal.width;
      for(size_t i=0;i<event.coverage.size();++i){
        const auto x=i%width;
        if(x<8)event.coverage[i]=0;
        else if(x<24)event.coverage[i]=156;
      }
    }
    scene.active().painted=detail::install_source_bake(*scene.active().painted,std::move(event),{});
    scene=Scene::decode(scene.encode());
    const auto &object=scene.active();
    const auto prior=object.painted->baked();
    const auto prepared=prepare_source_colors({
        object.painted,object.appearance,object.material_bindings,object.deformation,object.material});
    const auto result=prepared.paint->baked();
    check(prepared.converted&&result&&result->maps.pbr_color.rgba!=prior->maps.color.rgba&&
          result->maps.color.rgba==prior->maps.color.rgba&&result->coverage==prior->coverage&&
          result->maps.normal.rgba==prior->maps.normal.rgba&&
          result->maps.mtoon_normal.rgba==prior->maps.mtoon_normal.rgba&&
          result->emission_field==prior->emission_field,
          "A reopened legacy colored Bake gains PBR tint while its common color and other channels stay exact");
    if(intrinsic_normal){
      const ColorPreparationInput normal_input{prepared.paint,object.appearance,
          prepared.material_bindings,object.deformation,object.material,{}};
      const auto normal=prepare_source_normals(normal_input);
      converted_history=normal.paint;
      const auto &converted=*converted_history->baked();
#ifdef DOME_TEST_DEVICE_BAKE
      auto prepared_object=object;
      prepared_object.material_bindings=normal.material_bindings;
      prepared_object.painted=normal.paint;
      verify_device_normal_sampling(prepared_object);
#endif
      check(normal.converted&&normal.material_bindings->normal_preparation->original_paint->baked()==result&&
            normal.material_bindings->normal_preparation->receipt.version==3&&
            converted.normal_interpretation==BakedNormalInterpretation::PreparedAttributes&&
            converted.maps.color.rgba==result->maps.color.rgba&&
            converted.maps.pbr_color.rgba==result->maps.pbr_color.rgba&&
            converted.maps.metal_rough.rgba==result->maps.metal_rough.rgba&&
            converted.maps.normal.rgba!=result->maps.normal.rgba&&
            converted.maps.mtoon_normal.rgba!=result->maps.mtoon_normal.rgba&&
            converted.maps.mtoon_back_normal&&converted.maps.mtoon_back_normal->rgba!=converted.maps.mtoon_normal.rgba&&
            converted.coverage==result->coverage&&converted.emission_field==result->emission_field&&
            converted_history->layers().front().tiles==object.painted->layers().front().tiles,
            "Converting historical normals leaves coverage, both color planes, ORM, FLOAT emission and editable tiles exact");
      NormalPreparationOptions limited;
      limited.max_samples=2*converted.coverage.size();
      bool refused=false;
      try{(void)prepare_source_normals(normal_input,limited);}
      catch(const std::length_error &error){
        refused=std::string_view(error.what()).find("normal filtering")!=std::string_view::npos;
      }
      check(refused&&normal_input.paint->baked()==result,
            "Filter sampling respects the declared work allowance and leaves the historical Bake intact on refusal");
      if(!uv_expression(expression)){
        NormalPreparationOptions tight;
        tight.max_angular_error=.01;
        bool filtered_error=false;
        try{(void)prepare_source_normals(normal_input,tight);}
        catch(const std::invalid_argument &error){
          filtered_error=std::string_view(error.what()).find("filtered normal exceeds tolerance")!=std::string_view::npos;
        }
        check(filtered_error&&normal_input.paint->baked()==result,
              "A tolerance that admits the texel-center conversion rejects an excessive filtered error without mutating paint");
      }
      auto partial=visible;
      Vec3 center{};
      for(const auto p:partial.positions)center+=p;
      center=center/float(partial.positions.size());
      for(auto &p:partial.positions)p=center+(p-center)*.68f;
      source=donor(scene,std::move(partial),false);
      scene.select(target);
    }
  }
  ObjectBakeSettings settings;
  settings.front_mm=settings.back_mm=4;
  settings.ao_samples=settings.padding=0;
  settings.supersample=true;
  settings.allow_partial=true;
  settings.prepare_colors=true;
  settings.prepare_normals=intrinsic_normal;
  if(!converted_history)settings.cage_object=linked_cage(scene,target);
  scene.active().bake_recipe=capture_bake_recipe(scene,source,settings);
  const auto &before=scene.active();
  const auto previous=before.painted->layers().front().tiles;
  const auto base=scene.encode();
  scene.save(out/"linked-rig-colored-input.dsculpt");
  auto interrupted=scene.snapshot();
  bool cancel=false;
  try {
    bake_object(interrupted,source,settings,[&]{return cancel;},[&](float n){cancel=n>=.9f;});
    throw std::logic_error("Cancelled color preparation and Bake unexpectedly returned");
  } catch(const std::runtime_error &) {
    check(cancel&&interrupted.encode()==base,"Late cancellation rolls back both source color preparation and the posed Bake");
  }
  auto expected=scene.snapshot();
  const auto report=bake_object(expected,source,settings);
  const auto &after=expected.active();
  const auto baked=after.painted->baked();
  const auto projection=after.painted->color_projection();
  if(converted_history){
    const auto &prior=*converted_history->baked();
    const auto same_pixel=[](const Image &a,const Image &b,size_t i){
      return std::equal(a.rgba.data()+4*i,a.rgba.data()+4*i+4,b.rgba.data()+4*i);
    };
    size_t preserved=0,updated=0;
    check(bool(baked->maps.mtoon_back_normal),"Partial Bake retains the separately resolved MToon back-face plane");
    for(size_t i=0;i<prior.coverage.size();++i){
      if(baked->coverage[i]==255&&!same_pixel(baked->maps.color,prior.maps.color,i)&&
         same_pixel(baked->maps.mtoon_normal,*baked->maps.mtoon_back_normal,i))++updated;
      if(!prior.coverage[i]||!same_pixel(baked->maps.color,prior.maps.color,i))continue;
      const auto a=baked->emission_field->texel(i),b=prior.emission_field->texel(i);
      if(baked->coverage[i]==prior.coverage[i]&&same_pixel(baked->maps.normal,prior.maps.normal,i)&&
         same_pixel(baked->maps.mtoon_normal,prior.maps.mtoon_normal,i)&&
         same_pixel(*baked->maps.mtoon_back_normal,*prior.maps.mtoon_back_normal,i)&&
         same_pixel(baked->maps.metal_rough,prior.maps.metal_rough,i)&&
         a.absolute==b.absolute&&a.legacy==b.legacy&&a.coverage==b.coverage)
        ++preserved;
    }
    std::cout<<"HISTORICAL_NORMAL_REBAKE projected="<<report.projected<<" inherited="<<report.preserved_misses<<std::endl;
    check(report.preserved_misses>500&&preserved>=report.preserved_misses,
          "Partial rebake preserves both converted historical normal roles and all other channels where projection misses");
    check(updated>=report.projected,"New Bake coverage writes the normal into both faces of all reached texels");
  }
  if(intrinsic_normal){
    const auto normal=after.painted->normal_projection();
    check(report.normal_prepared&&normal&&after.material_bindings->normal_preparation&&
          baked&&baked->normal_interpretation==BakedNormalInterpretation::PreparedAttributes&&
          std::ranges::any_of(normal->pbr->rgba,[](uint8_t value){return value>128&&value<255;}),
          "The posed Bake retains the independently prepared intrinsic normal image");
  }
  check(report.projected>600&&report.color_prepared&&projection&&
        std::ranges::any_of(projection->vertex_rgba->rgba,[](uint8_t value){return value>0&&value<255;})&&
        baked&&baked->color_interpretation==BakedColorInterpretation::ResolvedPbr&&!baked->maps.pbr_color.rgba.empty(),
        "One Bake prepares the imported accessor colors and projects the deformed surface");
  check(baked->maps.normal.rgba!=baked->maps.mtoon_normal.rgba&&!baked->maps.mtoon_normal.rgba.empty()&&
        bool(baked->emission_field)!=shared_shade_ldr&&after.deformation==before.deformation&&after.appearance==before.appearance&&
        after.material_bindings->uv_origin==before.material_bindings->uv_origin&&
        after.painted->mesh().indices==before.painted->mesh().indices&&after.painted->mesh().uv==before.painted->mesh().uv&&
        after.painted->layers().front().tiles==previous,
        "Color preparation keeps the independent normal roles, emission, rig, UVs and editable layer");
  auto repeat=expected.snapshot();
  settings.prepare_colors=false;
  settings.prepare_normals=false;
  const auto repeated=bake_object(repeat,source,settings);
  check(repeated.projected==report.projected&&!repeated.color_prepared&&
        repeat.active().painted->color_projection()==projection,
        "Rebake keeps the prepared color field and reuses the original posed projection");
  settings.prepare_colors=true;
  settings.prepare_normals=intrinsic_normal;
  Document document;document.replace(scene);settled(document);
  document.bake_from_object(source,settings);
  const auto path=out/"linked-rig-colored.dsculpt";
  document.save_async(path).get();settled(document);
  const auto encoded=expected.encode();
  check(document.copy_scene().encode()==encoded&&Scene::load(path).encode()==encoded,
        "Ordered Save reopens the complete original rig and prepared color Bake");
  if(converted_history){
    auto forged=encoded;
    auto &payload=forged.contains("payload")?forged.at("payload"):forged;
    payload.at("source_materials").at("normal_preparations").at(0).at("receipt").at("observed_initial_error")=0.;
    bool rejected=false;
    try{(void)Scene::decode(forged);}catch(const std::invalid_argument &){rejected=true;}
    check(rejected,"Reopen rejects a historical normal quality receipt that fails to replay");
  }
  verify_bake_export(document,expected,out/"linked-rig-colored-editable.glb",true,true,shared_shade_ldr);
  verify_bake_export(document,expected,out/"linked-rig-colored-standard.glb",false,true,shared_shade_ldr);
  if(expression==AvatarExpression::Emission)verify_prepared_avatar_emission(expected.snapshot(),out);
  else if(expression==AvatarExpression::Base)verify_prepared_avatar_base(expected.snapshot(),out);
  else if(expression==AvatarExpression::UvDifferent||expression==AvatarExpression::UvFolded)
    verify_prepared_avatar_refusal(expected.snapshot(),out.parent_path()/"prepared-bake-avatar-uv",
        expression==AvatarExpression::UvDifferent?"move a varying axis of the fixed atlas":"moves a source texture folded",
        "Unrepresentable UV motion preserves both the existing export and original project");
  else if(avatar_bake)verify_prepared_avatar(expected,out);
  if(converted_history){
    auto single_sided=expected.snapshot();
    single_sided.active().material.double_sided=false;
    Document culled;
    culled.replace(single_sided);
    settled(culled);
    verify_bake_export(culled,single_sided,out/"linked-rig-culled-standard.glb",false,true);
  }
  check(document.undo()&&document.copy_scene().encode()==base&&
        document.redo()&&document.copy_scene().encode()==encoded,
        "Prepared color Bake has one exact Undo and Redo");
  if(intrinsic_normal){
    const auto prepared_paint=document.copy_scene().active().painted;
    document.clear_bake();
    settled(document);
    const auto cleared=document.copy_scene();
    const auto &paint=*cleared.active().painted;
    check(!paint.baked()&&paint.normal_projection()==prepared_paint->normal_projection()&&
          paint.color_projection()==prepared_paint->color_projection()&&paint.layers().front().tiles==previous,
          "Clearing the Bake retains both intrinsic preparations and editable tiles");
    check(document.undo()&&document.copy_scene().encode()==encoded,
          "Undo after Clear restores the exact posed Bake and its intrinsic normals");
  }
  auto transfer=expected.snapshot();
  const auto receiver=transfer.duplicate(target);
  transfer.object(receiver).painted->clear_bake();
  transfer.select(receiver);
  settings.prepare_colors=false;
  settings.prepare_normals=false;
  settings.cage_object=0;
  settings.corresponding_topology=true;
  const auto forwarded=bake_object(transfer,target,settings);
  const auto copied=transfer.active().painted->baked();
  check(forwarded.projected>600&&copied&&!copied->maps.pbr_color.rgba.empty()&&
        copied->maps.normal.rgba!=copied->maps.mtoon_normal.rgba&&!copied->maps.mtoon_normal.rgba.empty(),
        "The colored, posed Bake can donate its own PBR and MToon roles to another writable mesh");
  if(!intrinsic_normal&&!has_legacy_bake&&!shared_shade_ldr){
    auto later=expected.snapshot();
    settings.prepare_normals=true;
    settings.corresponding_topology=false;
    const auto transitioned=bake_object(later,source,settings);
    check(transitioned.projected>600&&transitioned.normal_prepared&&!transitioned.color_prepared&&
          later.active().painted->color_projection()==projection&&
          later.active().material_bindings->normal_preparation->original_paint->baked()==baked,
          "Normal preparation can follow an ordinary posed color Bake and retain its original canonical event");
  }
}
}

int main(int argc,char **argv) try {
  if(argc!=3)return 2;
  const std::filesystem::path out=argv[2];
  std::filesystem::create_directories(out);
  const auto scene=import_bake_scene(argv[1],out);
  check(scene.active().painted->source_sampling_prepared()&&scene.active().appearance&&
        detail::source_rest_identity(scene,scene.active()),
        "The fixture is a genuinely imported source skin on its own writable atlas");
  verify_bake(scene.snapshot(),out,true);
  verify_color_bake(import_bake_scene(argv[1],out,true),out);
  const auto ldr=out/"shared-shade-ldr";
  std::filesystem::create_directories(ldr);
  verify_color_bake(import_bake_scene(argv[1],ldr,true,true),ldr,true);
  const auto legacy=out/"legacy-colored-bake";
  std::filesystem::create_directories(legacy);
  verify_color_bake(import_bake_scene(argv[1],legacy,true),legacy,false,true);
  const auto legacy_ldr=out/"legacy-shared-shade-ldr";
  std::filesystem::create_directories(legacy_ldr);
  verify_color_bake(import_bake_scene(argv[1],legacy_ldr,true,true),legacy_ldr,true,true);
  const auto intrinsic=out/"intrinsic-normal";
  std::filesystem::create_directories(intrinsic);
  verify_color_bake(import_bake_scene(argv[1],intrinsic,true,false,true),intrinsic,false,false,true);
  const auto historical=out/"historical-intrinsic-normal";
  std::filesystem::create_directories(historical);
  verify_color_bake(import_bake_scene(argv[1],historical,true,false,true),historical,false,true,true);
  const auto avatar=out/"prepared-bake-avatar";
  std::filesystem::create_directories(avatar);
  verify_color_bake(import_bake_scene(argv[1],avatar,true,false,true,true),avatar,false,true,true,true);
  const auto shade=out/"prepared-bake-avatar-shade";
  std::filesystem::create_directories(shade);
  verify_color_bake(import_bake_scene(argv[1],shade,true,false,true,true,AvatarExpression::Shade),shade,false,true,true,true);
  const auto glow=out/"prepared-bake-avatar-emission";
  std::filesystem::create_directories(glow);
  verify_color_bake(import_bake_scene(argv[1],glow,true,false,true,true,AvatarExpression::Emission),glow,false,true,true,true,AvatarExpression::Emission);
  const auto color=out/"prepared-bake-avatar-base";
  std::filesystem::create_directories(color);
  verify_color_bake(import_bake_scene(argv[1],color,true,false,true,true,AvatarExpression::Base),color,false,true,true,true,AvatarExpression::Base);
  const std::array uv_cases{std::pair{"prepared-bake-avatar-uv",AvatarExpression::Uv},
      std::pair{"prepared-bake-avatar-uv0",AvatarExpression::UvIdentity},
      std::pair{"prepared-bake-avatar-uv-varied-targets",AvatarExpression::UvDifferent},
      std::pair{"prepared-bake-avatar-uv-folded-source",AvatarExpression::UvFolded}};
  for(const auto &[name,expression]:uv_cases){
    const auto uv=out/name;
    std::filesystem::create_directories(uv);
    verify_color_bake(import_bake_scene(argv[1],uv,true,false,true,true,expression),uv,false,true,true,true,expression);
  }
  auto accessory=scene.snapshot();
  const auto rig=accessory.active().id;
  const auto id=accessory.add("Native linked texture set",Volume{});
  auto rest=visible_mesh(scene);
  const std::array fields{TextureSetInitialField{Material{},64},TextureSetInitialField{Material{},64}};
  std::vector<TextureSetId> memberships(rest.indices.size()/3,0);
  memberships.back()=1;
  initialize_texture_sets(accessory,id,rest,fields,memberships);
  SkinAuthoringOptions bind;bind.mode=SkinAuthoringMode::Transfer;bind.reference=rig;bind.seed_distance=1;
  check(author_skin(accessory,id,bind)&&!accessory.active().deformation->source_skin_joints.empty(),
        "The ordinary binding worker links the native texture set to the same original avatar rig");
  verify_bake(std::move(accessory),out,false);
  std::cout<<"PASS "<<checks<<" linked rig Bake checks\n";
} catch(const std::exception &error) {
  std::cerr<<"FAIL "<<error.what()<<'\n';
  return 1;
}
