// SPDX-License-Identifier: GPL-3.0-or-later
#include "bake-save-gate.hpp"
#include "bake-mask.hpp"
#include "source-prepared-normal-oracle.hpp"
#include "affine-surface.hpp"
#include "emission-bake-source.hpp"
#include "dome/bake-recipe.hpp"
#include "dome/import-image.hpp"
#include "dome/mesh-authoring.hpp"
#include "dome/polygon-scene.hpp"
#include "dome/retopo-authoring.hpp"
#include "dome/shapekey-sculpt.hpp"
#include "dome/source-uv-bake.hpp"
#include "dome/texture-sets.hpp"
#include "emission-paint-access.hpp"
#include "texture-set-resample.hpp"
#include "retopo-transfer.hpp"
#include "refined-bake.hpp"
#include "native-paint-bake.hpp"
#include "source4-baked.hpp"
#include "native-paint-sampling.hpp"
using namespace source_artist_fixture;
using namespace source_prepared_oracle;
namespace {
void affine_prepared_source(Scene scene,uint64_t donor,bool legacy,ObjectBakeSettings settings){
 auto &source=scene.object(donor);
 const std::array<double,16> m{-1.4,.2,0,0, .22,.81,0,0, 0,0,1.3,0, .8,-.4,.2,1};
 source.affine_edit=std::make_shared<const NativeAffineEdit>(AffineTransform(m));
 source.visible=false;
 const auto frame=detail::placement_frame(scene,donor);
 detail::SourceBakeNormalOptions capture;capture.placement=&frame;
 const auto resolver=detail::source_bake_normals(source,{},capture);
 double maximum=0;
 auto low=source.painted->mesh();
 for(uint32_t tri=0;tri<low.indices.size()/3;++tri){
  const std::array<float,3> bary{.2f,.3f,.5f};
  const auto got=resolver(tri,bary);
  for(size_t role=0;role<2;++role)maximum=std::max(maximum,error(direction(source,tri,bary,role,frame.world()),got[role]));
 }
 check(maximum<3e-6,"The independent prepared-image decoder agrees under reflection and shear in both normal roles");
 const auto paint=source.painted;
 const auto binding=source.material_bindings;
 for(auto &p:low.positions){const auto q=frame.world().point({p.x,p.y,p.z});p={float(q[0]),float(q[1]),float(q[2])};}
 low.normals.assign(low.positions.size(),{0,0,1});
 target(scene,low,legacy);
 settings.front_mm=settings.back_mm=2;
 settings.corresponding_topology=true;
 const auto report=bake_object(scene,donor,settings);
 const auto baked=scene.active().painted->baked();
 check(report.projected>500&&baked&&baked->maps.normal.rgba!=baked->maps.mtoon_normal.rgba&&
       scene.object(donor).painted==paint&&scene.object(donor).material_bindings==binding,
       "The matching worker rebakes distinct affine prepared normal roles and retains their source owners");
}

void emission_guards(const Scene &baseline,uint64_t source,const ObjectBakeSettings &options,const std::filesystem::path &folder){
 for(bool hdr:{false,true})for(bool genuine:{false,true}){
  auto scene=baseline.snapshot();auto &o=scene.object(source);
  std::shared_ptr<PaintedMesh> input;
  auto image=std::make_shared<const Image>(Image{2,2,{255,0,0,255,0,0,255,255,255,0,0,255,0,0,255,255}});
  if(genuine){auto maps=std::make_shared<PaintSourceMaps>();maps->emission.image=image;maps->emission.texcoord=1;auto logical=o.painted->mesh().uv;for(auto &q:logical)q[0]=1-q[0];maps->uv1=std::make_shared<const std::vector<std::array<float,2>>>(std::move(logical));input=capture_source_sampling(o.painted->mesh(),maps,64);}
  else input=std::make_shared<PaintedMesh>(o.painted->mesh(),64);
  NormalPreparationOptions preparation;preparation.max_angular_error=.03;
  auto prepared=prepare_source_normals({input,{ },blank_typed(false),{},o.material},preparation);
  o.painted=std::move(prepared.paint);auto binding=std::make_shared<SourceMaterialBindings>(*prepared.material_bindings);
  o.material.emissive=hdr?std::array<float,3>{2,1,4}:std::array<float,3>{.5f,.25f,1};binding->native_reference.emission=o.material.emissive;
  binding->material.parameters.emission={.5f,.25f,1};binding->material.parameters.emission_strength=hdr?4:1;
  auto &slot=binding->material.textures[size_t(MToonSlot::Emission)];slot.index=0;slot.texcoord=1;slot.encoding=MToonEncoding::Srgb;
  auto &role=binding->roles[size_t(MToonSlot::Emission)];role.image=image;role.min_filter=role.mag_filter=9729;
  o.material_bindings=binding;scene.validate();const auto before=scene.encode();
  check(Scene::decode(before).encode()==before&&o.painted->normal_projection()&&!o.painted->source_sampling_prepared(),"Emission guard fixture owns genuine ordinary prepared normals and roundtrips its editable missing/present logical UV1 state");
  if(genuine){
   const std::array<float,3> bary{.2f,.3f,.5f};std::array<double,2> uv{};
   const auto &mesh=o.painted->mesh();for(size_t k=0;k<3;++k)for(size_t c=0;c<2;++c)uv[c]+=mesh.uv[mesh.indices[k]][c]*bary[k];
   if(!std::isfinite(uv[0])||!std::isfinite(uv[1]))throw std::runtime_error("Independent emission coordinates are nonfinite");
   const double weight=std::clamp(2*(1-uv[0])-.5,0.,1.);const double wrong_weight=std::clamp(2*uv[0]-.5,0.,1.);
   const D wanted{(hdr?2:.5)*(1-weight),0,(hdr?4:1)*weight};
   const D wrong{(hdr?2:.5)*(1-wrong_weight),0,(hdr?4:1)*wrong_weight};
   finite_sample(wanted);finite_sample(wrong);
   double gap=0;for(size_t c=0;c<3;++c)gap=std::max(gap,std::abs(wanted[c]-wrong[c]));
   check(gap>.1,"Independent emission UV1 positive differs visibly from current writable UV0");
   const auto callback=detail::emission_bake_source(o);
   if(hdr){check(bool(callback),"Prepared HDR genuine UV1 retains its actual FLOAT callback");const auto value=callback(0,bary);finite_sample({value[0],value[1],value[2]});double e=0;for(size_t c=0;c<3;++c)e=std::max(e,std::abs(wanted[c]-value[c]));check(e<3e-6,"Independent HDR emitter oracle proves original genuine UV1 rather than writable UV0 sampling");}
   const auto raw=detail::raw_bake_source(o);check(bool(raw),"Prepared normal source retains genuine authored emission UV1 in raw capture");
   if(!hdr){check(raw->source_only&&raw->normal_projection&&raw->overlay&&raw->source_maps&&raw->source_maps->emission.texcoord==1&&raw->source_maps->uv1,"Prepared LDR source retains actual independent raw material and normal owners");std::array<double,2> logical{};for(size_t k=0;k<3;++k)for(size_t c=0;c<2;++c)logical[c]+=raw->source_maps->uv1->at(mesh.indices[k])[c]*bary[k];auto value=sample(*raw->source_maps->emission.image,logical,true);for(size_t c=0;c<3;++c)value[c]*=o.material.emissive[c];finite_sample(value);double e=0;for(size_t c=0;c<3;++c)e=std::max(e,std::abs(wanted[c]-value[c]));check(e<3e-6,"Independent LDR raw-role decoder proves genuine UV1 transport before actual Bake");}
   check(bake_object(scene,source,options).projected>0,"Prepared normal source with genuine emission UV1 remains usable for actual Bake");
   const auto &baked=*scene.active().painted->baked();D actual{};
   if(hdr){check(bool(baked.emission_field),"Prepared HDR repeated Bake retains actual FLOAT radiance field");const auto radiance=baked.emission_field->sample(float(uv[0]),float(uv[1])).resolve({},1);actual={radiance[0],radiance[1],radiance[2]};}
   else actual=sample(baked.maps.emission,uv,true);
   finite_sample(actual);finite_sample(wanted);double e=0;for(size_t c=0;c<3;++c)e=std::max(e,std::abs(wanted[c]-actual[c]));
   check(e<(hdr?2e-5:.012),"Independent actual-Bake emission consumer preserves genuine original UV1 radiance for both LDR and HDR");continue;
  }
  check(refuses([&]{detail::emission_bake_source(o);}),"Prepared missing logical emission UV1 refuses emitter before HDR/LDR selection");
  check(refuses([&]{detail::raw_bake_source(o);}),"Prepared missing logical emission UV1 refuses raw capture before its normal-preview early return");
  check(refuses([&]{bake_object(scene,source,options);})&&scene.encode()==before,"Actual prepared-source Bake refuses missing logical emission UV1 without source/target mutation");
  const auto path=folder/(hdr?"prepared-hdr-prior.dsculpt":"prepared-ldr-prior.dsculpt");const std::string previous="Keep exact prior save bytes\n";{std::ofstream f(path,std::ios::binary);f<<previous;}
  Document doc;doc.replace(scene.snapshot());check(doc.wait_mesh(),"Prepared missing-UV1 Scene publishes before Bake");const auto initial=doc.frame().state;bool saved=true;
  auto result=bake_save_gate::queue(doc,source,options,path);try{result.get();}catch(const std::exception&){saved=false;}
  std::ifstream file(path,std::ios::binary);const std::string bytes{std::istreambuf_iterator<char>(file),{}};
  check(doc.wait_asset(std::chrono::seconds(120))&&doc.wait_mesh()&&!saved&&bytes==previous&&doc.copy_scene().encode()==before&&!doc.frame().state->can_undo&&!doc.frame().state->can_redo&&doc.frame().state->project_path==initial->project_path,"Prepared missing-UV1 worker and dependent Save preserve exact data, prior bytes, path and history in both LDR and HDR");
 }
}

void rebake_uv_edited_source(const Scene &baseline,uint64_t source,const ObjectBakeSettings &options){
 for(const auto method:{SourceNormalUvMethod::Rasterize,SourceNormalUvMethod::RetainSource}){
  auto scene=baseline.snapshot();const auto &o=scene.object(source);SourceUvBakeInput input;input.paint=o.painted;input.current_material=o.material_bindings;input.current_deformation=o.deformation;input.appearance=o.appearance;input.target=o.painted->mesh();input.source_vertices.resize(input.target.positions.size());std::iota(input.source_vertices.begin(),input.source_vertices.end(),0);
  for(auto &uv:input.target.uv)for(auto &v:uv)v=.5f+(v-.5f)*.95f;
  SourceUvBakeOptions settings;settings.normal_sampling=method;settings.max_normal_sample_error=.03;
  auto adopted=adopt_source_uv_bake(bake_source_uv(input,settings));auto &current=scene.object(source);current.painted=adopted.paint;current.material_bindings=adopted.material_bindings;current.deformation=adopted.deformation;current.appearance=adopted.appearance;scene.validate();const auto before=scene.encode();
  check(Scene::decode(before).encode()==before&&current.material_bindings->normal_preparation&&(current.material_bindings->normal_preparation->uv_reprojection||current.material_bindings->normal_preparation->sampling_domain),"Edited source owns a writable or retained normal UV recipe through native reopen");
  const auto paint=current.painted;
  const auto binding=current.material_bindings;
  const auto resolver=detail::source_bake_normals(current,{});
  const auto raw=detail::raw_bake_source(current);
  check(raw&&resolver.matches_prepared_source(*raw)&&bake_object(scene,source,options).projected&&
        scene.object(source).painted==paint&&scene.object(source).material_bindings==binding,
        "Bake uses the genuine UV-edited normal and material owners without changing the source");
 }
}

void backface_case(bool legacy,bool retained,const std::filesystem::path &folder){
 auto fixture_source=fixture(legacy,false);
 auto &scene=fixture_source.scene;
 const auto source_mesh=scene.object(fixture_source.source).painted->mesh();
 const auto donor=target(scene,source_mesh,legacy);
 ObjectBakeSettings settings;
 settings.prepare_normals=true;
 settings.normal_error=.03f;
 settings.front_mm=settings.back_mm=60;
 settings.ao_samples=settings.padding=0;
 check(bake_object(scene,fixture_source.source,settings).projected>500,
       "First real Bake authors a prepared donor with independent normal maps");
 if(retained){
  const auto &source=scene.object(donor);
  SourceUvBakeInput input;
  input.paint=source.painted;
  input.current_material=source.material_bindings;
  input.target=source.painted->mesh();
  input.source_vertices.resize(input.target.positions.size());
  std::iota(input.source_vertices.begin(),input.source_vertices.end(),0);
  for(auto &uv:input.target.uv){uv[0]=.08f+uv[0]*.83f;uv[1]=.06f+uv[1]*.87f;}
  SourceUvBakeOptions uv_settings;
  uv_settings.normal_sampling=SourceNormalUvMethod::RetainSource;
  uv_settings.max_normal_sample_error=.03;
  auto adopted=adopt_source_uv_bake(bake_source_uv(input,uv_settings));
  auto &edited=scene.object(donor);
  edited.painted=std::move(adopted.paint);
  edited.material_bindings=std::move(adopted.material_bindings);
  edited.deformation=std::move(adopted.deformation);
  const auto &domain=edited.painted->normal_projection()->sampling_domain;
  check(domain&&domain->coordinates!=edited.painted->mesh().uv,
        "UV editing retains an independent prepared normal sampling domain");
 }
 auto low=source_mesh;
 for(auto &p:low.positions)p.z-=.018f;
 low.normals.assign(low.positions.size(),{0,0,-1});
 for(size_t c=0;c<low.indices.size();c+=3)std::swap(low.indices[c+1],low.indices[c+2]);
 const auto receiver=target(scene,low,legacy);
 scene.select(receiver);
 scene.object(fixture_source.source).visible=false;
 scene.object(donor).visible=false;
 scene.object(donor).name="Prepared back-face donor";
 scene.validate();
 const auto before=scene.encode();
 check(refuses([&]{bake_object(scene,donor,settings);})&&scene.encode()==before,
       "Strict back-face refusal preserves both prepared endpoints");
 settings.allow_backfaces=true;
 Document document;
 document.replace(scene.snapshot());
 check(document.wait_mesh(),"Document exposes the prepared back-face donor");
 document.bake_from_object(donor,settings);
 const auto label=legacy?"legacy":retained?"retained":"prepared";
 const auto output=folder/(std::string(label)+".dsculpt");
 document.save_async(output).get();
 check(document.wait_asset(std::chrono::seconds(120))&&document.wait_mesh()&&document.frame().state->error.empty(),
       "Actual Document Bake and ordered Save accept the prepared back face");
 const auto after=document.copy_scene();
 const auto &bake=*after.active().painted->baked();
 const auto &source=after.object(donor);
 const auto &mesh=source.painted->mesh();
 std::array<double,2> maximum{};
 double role_gap=0;
 size_t inspected=0;
 for(size_t y=0;y<64;++y)for(size_t x=0;x<64;++x){
  const std::array<double,2> uv{(x+.5)/64.,(y+.5)/64.};
  for(size_t tri=0;tri<mesh.indices.size()/3;++tri){
   const auto a=source_mesh.uv[source_mesh.indices[tri*3]],b=source_mesh.uv[source_mesh.indices[tri*3+1]],
       c=source_mesh.uv[source_mesh.indices[tri*3+2]];
   const double det=(b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1]);
   const double u=((b[1]-c[1])*(uv[0]-c[0])+(c[0]-b[0])*(uv[1]-c[1]))/det;
   const double v=((c[1]-a[1])*(uv[0]-c[0])+(a[0]-c[0])*(uv[1]-c[1]))/det;
   if(std::min({u,v,1-u-v})<.08)continue;
   if(!bake.coverage[y*64+x])throw std::runtime_error("Prepared back-face Bake missed an interior texel");
   const std::array<float,3> from{float(u),float(v),float(1-u-v)},to{from[0],from[2],from[1]};
   const auto core=direction(source,tri,from,0,{},true),toon=direction(source,tri,from,1,{},true);
   for(size_t axis=0;axis<3;++axis)role_gap=std::max(role_gap,std::abs(core[axis]-toon[axis]));
   const std::array expected{core,toon};
   for(size_t role=0;role<expected.size();++role){
    const auto got=direction(after.active(),tri,to,role);
    maximum[role]=std::max(maximum[role],error(expected[role],{float(got[0]),float(got[1]),float(got[2])}));
   }
   ++inspected;
   break;
  }
 }
 std::cout<<"PREPARED_BACKFACE "<<label<<" inspected="<<inspected<<" errors="<<maximum[0]<<','<<maximum[1]
          <<" role_gap="<<role_gap<<'\n';
 check(inspected>500&&maximum[0]<.02&&maximum[1]<.02&&role_gap>.06,
       "Independent texel decoder verifies the back orientation of both normal roles");
 const auto exact=after.encode();
 check(after.active().bake_recipe&&after.active().bake_recipe->settings.allow_backfaces&&Scene::load(output).encode()==exact&&
       document.undo()&&document.copy_scene().encode()==before&&document.redo()&&document.copy_scene().encode()==exact,
       "Prepared back-face result reopens exactly with its Bake setting and one Undo/Redo");
 if(retained){
  auto interactive=scene.snapshot();
  interactive.active().bake_recipe=capture_bake_recipe(interactive,donor,settings);
  interactive.save(folder/"retained-interactive.dsculpt");
 }
 const auto editable=folder/(std::string(label)+".glb");
 document.export_asset(editable,AssetExportFormat::EditableGlb256).get();
 check(Scene::load(editable).encode()==exact,"Editable GLB preserves the exact prepared back-face result");
}

uint64_t apply_prepared_geometry(Scene &scene,const RetopoMesh &patch,uint64_t guide,bool remesh,
                                 const std::function<bool()> &cancelled={}){
 return remesh?create_triangle_remesh(scene,220,cancelled):publish_retopology(scene,patch,guide,{},cancelled);
}

TangentFrame placed_remesh_frame(const Mesh &mesh,std::span<const Tangent> corners,uint32_t face,
    std::array<float,3> bary,const AffineTransform &world){
 if(world.matrix()==AffineTransform{}.matrix())return tangent_frame(mesh,corners,face,bary);
 const auto handedness=world.orientation()==AffineOrientation::Reversing?-1.f:1.f;
 const auto direction=[](const AffineVector &v){return normalized(Vec3{float(v[0]),float(v[1]),float(v[2])});};
 TangentFrame frame;
 for(size_t k=0;k<3;++k){
  const auto c=size_t(face)*3+k;
  const auto &normal=mesh.normals[mesh.indices[c]];
  const auto &tangent=corners[c];
  const auto n=direction(world.normal({normal.x,normal.y,normal.z}));
  const auto t=direction(world.direction({tangent[0],tangent[1],tangent[2]}));
  frame.normal+=n*bary[k];
  frame.tangent+=t*bary[k];
  frame.bitangent+=cross(n,t)*(bary[k]*handedness*tangent[3]);
 }
 return frame;
}

void verify_paired_remesh_glb(const std::filesystem::path &file,bool separate_back=false){
 cgltf_options options{};
 cgltf_data *data=nullptr;
 check(cgltf_parse_file(&options,file.c_str(),&data)==cgltf_result_success,
       "An independent GLB reader opens the paired remesh");
 const std::unique_ptr<cgltf_data,decltype(&cgltf_free)> owner(data,cgltf_free);
 check(cgltf_load_buffers(&options,data,file.c_str())==cgltf_result_success&&
       cgltf_validate(data)==cgltf_result_success&&data->meshes_count==1&&
       data->meshes[0].primitives_count==1+size_t(separate_back),
       "The paired remesh has a valid shared primitive");
 const auto &primitive=data->meshes[0].primitives[0];
 check(data->variants_count==1&&std::string_view(data->variants[0].name)=="MToon"&&
       primitive.mappings_count==1&&primitive.mappings[0].variant==0&&primitive.material&&primitive.mappings[0].material,
       "Portable remesh exposes the typed MToon variant alongside Core PBR");
 const auto *core=primitive.material->normal_texture.texture;
 const auto *toon=primitive.mappings[0].material->normal_texture.texture;
 check(core&&toon&&core!=toon&&core->image!=toon->image&&cgltf_find_accessor(&primitive,cgltf_attribute_type_tangent,0),
       "The two normal roles have independent images and share an explicit tangent frame");
 if(separate_back){
  const auto &back=data->meshes[0].primitives[1];
  check(back.material&&back.material->alpha_mode==cgltf_alpha_mode_mask&&
        back.material->pbr_metallic_roughness.base_color_factor[3]==0&&
        back.mappings_count==1&&back.mappings[0].variant==0&&back.mappings[0].material,
        "Core PBR clips the reversed companion and the MToon variant owns both sides");
  const auto *back_toon=back.mappings[0].material->normal_texture.texture;
  check(back_toon&&back_toon->image!=toon->image&&back_toon->image!=core->image&&
        !primitive.mappings[0].material->double_sided&&!back.mappings[0].material->double_sided&&
        cgltf_find_accessor(&primitive,cgltf_attribute_type_tangent,0)==cgltf_find_accessor(&back,cgltf_attribute_type_tangent,0),
        "Portable MToon uses separate normal images with one tangent stream");
  const auto *front_normal=cgltf_find_accessor(&primitive,cgltf_attribute_type_normal,0);
  const auto *back_normal=cgltf_find_accessor(&back,cgltf_attribute_type_normal,0);
  bool reversed=front_normal&&back_normal&&front_normal->count==back_normal->count&&
      primitive.indices->count==back.indices->count;
  for(size_t i=0;reversed&&i<front_normal->count;++i){
   std::array<float,3> a,b;
   reversed=cgltf_accessor_read_float(front_normal,i,a.data(),a.size())&&
       cgltf_accessor_read_float(back_normal,i,b.data(),b.size());
   for(size_t c=0;c<a.size()&&reversed;++c)reversed=a[c]==-b[c];
  }
  for(size_t i=0;reversed&&i<primitive.indices->count;i+=3)for(size_t c=0;c<3;++c)
   reversed&=cgltf_accessor_read_index(primitive.indices,i+c)==cgltf_accessor_read_index(back.indices,i+(c?3-c:0));
  check(reversed,"The companion reverses every face and normal and retains the front handedness");
 }
}

void prepared_retopology(const std::filesystem::path &folder,bool remesh=false,bool separate_back=false){
 auto f=fixture(false,false);
 auto &scene=f.scene;
 auto mesh=scene.object(f.source).painted->mesh();
 mesh.normals.assign(mesh.positions.size(),{0,0,1});
 const auto guide_id=target(scene,mesh,false);
 scene.select(guide_id);
 if(separate_back){
  auto binding=std::make_shared<SourceMaterialBindings>(*scene.active().material_bindings);
  binding->material.parameters.cull=MToonCull::Off;
  scene.active().material.double_sided=true;
  binding->native_reference.double_sided=true;
  scene.active().material_bindings=std::move(binding);
 }
 scene.object(f.source).visible=false;
 scene.object(f.source).material.emissive={3.f,.125f,2.f};
 ObjectBakeSettings settings;
 settings.prepare_normals=true;
 settings.normal_error=.03f;
 settings.ao_samples=0;
 check(bake_object(scene,f.source,settings).projected>500,
       "Real Bake prepares separate Core PBR and MToon directions on the guide");
 auto &guide=scene.object(guide_id);
 if(separate_back){
  check(bool(guide.painted->baked()->maps.mtoon_back_normal),
        "Prepared double-sided Bake owns a separate back-face normal plane");
  auto event=*guide.painted->baked();
  auto back=std::make_shared<Image>(*event.maps.mtoon_back_normal);
  // Use deliberately asymmetric authored directions to detect a fallback
  // to the front plane, which a freshly projected Bake alone cannot expose.
  for(size_t at=0;at<event.coverage.size();++at){
   auto *p=back->rgba.data()+4*at;
   p[0]=uint8_t(176+at%back->width/4);
   p[1]=92;
   p[2]=238;
   p[3]=255;
  }
  event.maps.mtoon_back_normal=std::move(back);
  guide.painted->clear_bake();
  detail::install_native_bake(*guide.painted,std::move(event),BakedNormalWrite::Replace,{});
 }
 check(guide.painted->normal_projection()&&guide.painted->baked()->emission_field&&
       guide.painted->baked()->maps.normal.rgba!=guide.painted->baked()->maps.mtoon_normal.rgba,
       "Prepared guide carries distinct baked normals and independent FLOAT radiance");
 guide.painted->add_layer("Paint above prepared Bake");
 Brush stroke;stroke.from=stroke.to={-.1f,-.3f,0};stroke.normal={0,0,1};stroke.radius=.45f;stroke.strength=.7f;
 PaintSettings ink;ink.color={.6f,.14f,.22f,.9f};
 guide.painted->begin_stroke();guide.painted->stamp(stroke,ink);
 check(guide.painted->end_stroke(),"Prepared guide has editable paint above its Bake");
 const auto baseline=scene.encode();
 scene.save(folder/"guide.dsculpt");
 auto interactive=scene.snapshot();
 interactive.active().transform.scale=4;
 interactive.save(folder/"guide-interactive.dsculpt");
 RetopoMesh patch;
 for(size_t face=0;face<mesh.indices.size()/3;++face){
  std::array<Vec3,3> points;
  for(size_t k=0;k<3;++k)points[k]=mesh.positions[mesh.indices[face*3+k]];
  const auto center=(points[0]+points[1]+points[2])/3;
  std::array<TopologyID,3> corners;
  for(size_t k=0;k<3;++k)corners[k]=patch.add_vertex({points[k]*.8f+center*.2f});
  patch.add_face(corners);
 }
 auto cleared=scene.snapshot();
 cleared.active().painted->clear_bake();
 auto retained=cleared.snapshot();
 SourceUvBakeInput input;
 input.paint=retained.active().painted;
 input.current_material=retained.active().material_bindings;
 input.target=input.paint->mesh();
 input.source_vertices.resize(input.target.positions.size());
 std::iota(input.source_vertices.begin(),input.source_vertices.end(),0);
 for(auto &uv:input.target.uv){uv[0]=.09f+uv[0]*.81f;uv[1]=.13f+uv[1]*.77f;}
 SourceUvBakeOptions uv;
 uv.normal_sampling=SourceNormalUvMethod::RetainSource;
 uv.max_normal_sample_error=.03;
 auto adopted=adopt_source_uv_bake(bake_source_uv(input,uv));
 retained.active().painted=std::move(adopted.paint);
 retained.active().material_bindings=std::move(adopted.material_bindings);
 check(retained.active().painted->normal_projection()->sampling_domain!=nullptr,
       "Unbaked alternative carries independent prepared UVs after a real atlas edit");
 apply_prepared_geometry(retained,patch,guide_id,remesh);
 apply_prepared_geometry(cleared,patch,guide_id,remesh);
 constexpr auto normal=size_t(MToonSlot::Normal);
 check(retained.active().painted->source_maps()->normal.image->rgba==cleared.active().painted->source_maps()->normal.image->rgba&&
       retained.active().material_bindings->roles[normal].image->rgba==cleared.active().material_bindings->roles[normal].image->rgba,
       "First patch produces both intrinsic maps independently of the writable atlas coordinates");
 auto cancelled=scene.snapshot();
 check(refuses([&]{apply_prepared_geometry(cancelled,patch,guide_id,remesh,[]{return true;});})&&cancelled.encode()==baseline,
       "Cancelled geometry transfer leaves the complete prepared guide unchanged");
 const auto patch_id=apply_prepared_geometry(scene,patch,guide_id,remesh);
 const auto &original=scene.object(guide_id);
 const auto &paint=*scene.active().painted;
 check(bool(paint.baked()),"The geometry derivative has its own retained Bake event");
 const auto &bake=*paint.baked();
 check(scene.active().id==patch_id&&scene.active().material_bindings&&scene.active().material_bindings->has_mtoon&&
       scene.active().bake_recipe==original.bake_recipe&&bake.emission_field&&
       bake.maps.normal.rgba!=bake.maps.mtoon_normal.rgba&&paint.layers().back().name=="Paint above prepared Bake",
       "Retopology keeps the Bake, both normals and the editable layer on the new patch");
 if(remesh)
  check(scene.active().polygon&&scene.active().polygon->origin->source_object==guide_id&&
        !original.visible&&!paint.normal_projection()&&paint.resolution()==original.painted->resolution()&&
        scene.active().polygon->origin->paint->baked()==original.painted->baked(),
        "Remeshing gives the derivative a writable atlas and retains the original prepared owner");
 const auto &new_mesh=paint.mesh();
 const auto new_tangents=tangent_corners(new_mesh);
 const auto writable=detail::EmissionExportAccess::writable_padding(paint);
 SurfaceQuery query(mesh);
 double maximum=0,maximum_emission=0,maximum_back=0,maximum_front_substitution=0;
 size_t count=0;
 for(size_t at=0;at<writable.size();++at){
  if(writable[at]!=int32_t(at)||bake.coverage[at]!=255)continue;
  const auto [face,weights]=detail::EmissionExportAccess::writable_sample(paint,at);
  if(std::ranges::min(weights)<.12f)continue;
  Vec3 position;
  for(size_t k=0;k<3;++k)position+=new_mesh.positions[new_mesh.indices[3*face+k]]*weights[k];
  const auto hit=query.closest(position);
  const auto frame=tangent_frame(new_mesh,new_tangents,face,weights);
  std::array<float,2> source_uv{};
  for(size_t k=0;k<3;++k)for(size_t axis=0;axis<2;++axis)
   source_uv[axis]+=mesh.uv[mesh.indices[3*hit.triangle+k]][axis]*hit.barycentric[k];
  const auto expected_light=original.painted->baked()->emission_field->sample(source_uv[0],source_uv[1]).resolve({},1);
  const auto actual_light=bake.emission_field->texel(at).resolve({},1);
  for(size_t axis=0;axis<3;++axis)maximum_emission=std::max(maximum_emission,double(std::abs(expected_light[axis]-actual_light[axis])));
  for(size_t role=0;role<2;++role){
   const auto expected=direction(original,hit.triangle,hit.barycentric,role);
   const auto &image=role?bake.maps.mtoon_normal:bake.maps.normal;
   const auto *p=image.rgba.data()+4*at;
   const auto actual=frame.to_world({p[0]/127.5f-1,p[1]/127.5f-1,p[2]/127.5f-1});
   maximum=std::max(maximum,error(expected,actual));
  }
  if(separate_back){
   const auto expected=direction(original,hit.triangle,hit.barycentric,1,{},true);
   const auto back_decode=[&](const Image &image){
    const auto *p=image.rgba.data()+4*at;
    return frame.to_world({p[0]/127.5f-1,1-p[1]/127.5f,1-p[2]/127.5f});
   };
   maximum_back=std::max(maximum_back,error(expected,back_decode(*bake.maps.mtoon_back_normal)));
   maximum_front_substitution=std::max(maximum_front_substitution,error(expected,back_decode(bake.maps.mtoon_normal)));
  }
  ++count;
 }
 std::cout<<"PREPARED_RETOPO texels="<<count<<" max_component_error="<<maximum
          <<" max_emission_error="<<maximum_emission<<'\n';
 check(count>400&&maximum<.025&&maximum_emission<2e-5,
       "Actual patch preserves both prepared normal directions and FLOAT radiance within their bounds");
 if(separate_back){
  std::cout<<"TWO_SIDED_REMESH texels="<<count<<" max_back_error="<<maximum_back
           <<" max_front_substitution_error="<<maximum_front_substitution<<'\n';
  check(bake.resolved_normal_override&&maximum_back<.025&&maximum_front_substitution>.20,
        "Back-face remesh has its own verified tangent-space direction");
  const auto maps=paint.preview(scene.active().material);
  check(maps->mtoon_back_normal==bake.maps.mtoon_back_normal,
        "Native viewport publishes the independently resolved back-face image");
  auto onward=scene.snapshot();
  auto receiver=new_mesh;
  for(auto &position:receiver.positions)position.z-=.018f;
  for(auto &normal:receiver.normals)normal=normal*-1;
  for(size_t at=0;at<receiver.indices.size();at+=3)std::swap(receiver.indices[at+1],receiver.indices[at+2]);
  const auto receiver_id=target(onward,receiver,false);
  onward.select(receiver_id);
  ObjectBakeSettings donor=settings;
  donor.allow_backfaces=true;
  donor.front_mm=donor.back_mm=60;
  donor.padding=0;
  check(bake_object(onward,patch_id,donor).projected>400,
        "The resolved remesh works as a back-face Bake donor");
  const auto &baked_receiver=*onward.active().painted;
  size_t checked=0;
  double donor_error=0;
  for(size_t at=0;at<writable.size();++at){
   if(writable[at]!=int32_t(at)||baked_receiver.baked()->coverage[at]!=255)continue;
   const auto [face,bary]=detail::EmissionExportAccess::writable_sample(paint,at);
   if(std::ranges::min(bary)<.12f)continue;
   const auto frame=tangent_frame(new_mesh,new_tangents,face,bary);
   const auto *p=bake.maps.mtoon_back_normal->rgba.data()+4*at;
   const auto expected=frame.to_world({p[0]/127.5f-1,1-p[1]/127.5f,1-p[2]/127.5f});
   const auto actual=direction(onward.active(),face,{bary[0],bary[2],bary[1]},1);
   donor_error=std::max(donor_error,error(actual,expected));
   ++checked;
  }
  std::cout<<"TWO_SIDED_DONOR texels="<<checked<<" max_back_error="<<donor_error<<'\n';
  check(checked>400&&donor_error<.025,"A later Bake samples the separate MToon back-face directions");
 }
 const auto exact=scene.encode();
 const auto native=folder/"patch.dsculpt";
 scene.save(native);
 auto reopened=Scene::load(native);
 check(reopened.encode()==exact,"Native reopen recovers the guide, paired Bake and patch exactly");
 auto subdivided=patch;
 subdivided.subdivide_edge(subdivided.edges().begin()->first);
 if(remesh)create_triangle_remesh(reopened,175);
 else publish_retopology(reopened,subdivided,guide_id,{});
 check(reopened.active().painted->baked()->emission_field&&
       !reopened.active().painted->baked()->maps.mtoon_normal.rgba.empty(),
       "A later topology edit continues to carry both Bake roles and FLOAT radiance");
 if(separate_back)check(reopened.active().painted->baked()->maps.mtoon_back_normal&&
     reopened.active().painted->baked()->maps.mtoon_back_normal->rgba!=reopened.active().painted->baked()->maps.mtoon_normal.rgba,
     "Repeating remesh keeps the resolved back face independent");
 Document document;
 document.replace(scene.snapshot());
 const auto editable=folder/"patch-editable.glb";
 document.export_asset(editable,AssetExportFormat::EditableGlb256).get();
 check(Scene::load(editable).encode()==exact,"Editable GLB recovers the complete prepared-source workflow");
 if(remesh){
  const auto standard=folder/"patch-standard.glb";
  document.export_asset(standard,AssetExportFormat::Glb).get();
  verify_paired_remesh_glb(standard,separate_back);
  verify_paired_remesh_glb(editable,separate_back);
 }
 document.clear_bake();
 check(document.wait_asset()&&document.wait_mesh()&&document.frame().state->error.empty(),"Clear Bake uses the real worker");
 const auto revealed=document.copy_scene();
 const auto &clear=revealed.active();
 check(!clear.painted->baked()&&clear.painted->source_maps()->normal.image->rgba==
       cleared.active().painted->source_maps()->normal.image->rgba&&clear.material_bindings->roles[normal].image->rgba==
       cleared.active().material_bindings->roles[normal].image->rgba&&
       clear.painted->layers().back().tiles==paint.layers().back().tiles&&
       document.undo()&&document.copy_scene().encode()==exact,"Clear Bake reveals both independently projected intrinsic maps and keeps editable paint");
}

void verify_prepared_retopology_ui(const std::filesystem::path &before_path,const std::filesystem::path &after_path){
 const auto before=Scene::load(before_path),after=Scene::load(after_path);
 const auto &guide=before.active(),&patch=after.active(),&retained=after.object(guide.id);
 check(patch.retopology&&patch.retopology->source==guide.id&&after.objects().size()==before.objects().size()+1&&
       !retained.visible&&retained.painted->normal_projection()->pbr->rgba==guide.painted->normal_projection()->pbr->rgba&&
       retained.painted->normal_projection()->mtoon->rgba==guide.painted->normal_projection()->mtoon->rgba&&
       retained.painted->baked()->maps.normal.rgba==guide.painted->baked()->maps.normal.rgba,
       "Interactive Apply keeps the original prepared guide and both prepared intrinsic maps");
 const auto &paint=*patch.painted;
 check(patch.material_bindings&&patch.material_bindings->has_mtoon&&paint.source_maps()->normal.image&&
       patch.material_bindings->roles[size_t(MToonSlot::Normal)].image&&paint.baked()&&
       bool(paint.baked()->emission_field)==bool(guide.painted->baked()->emission_field)&&
       paint.baked()->resolved_normal_override==bool(guide.painted->baked()->normal_authority)&&
       !paint.baked()->maps.mtoon_normal.rgba.empty()&&paint.baked()->maps.mtoon_normal.rgba!=paint.baked()->maps.normal.rgba&&
       paint.layers().back().name==guide.painted->layers().back().name,
       "Interactive patch retains both Bake roles, the original emission model and the editable paint layer");
}

void retained_bake_retopology(const std::filesystem::path &folder,bool remesh=false,bool affine=false){
 auto f=fixture(false,false);
 auto &scene=f.scene;
 auto mesh=scene.object(f.source).painted->mesh();
 mesh.normals.assign(mesh.positions.size(),{0,0,1});
 const auto guide_id=target(scene,mesh,false);
 scene.select(guide_id);
 scene.object(f.source).visible=false;
 scene.object(f.source).material.emissive={.8f,.125f,.2f};
 auto &guide=scene.active();
 NormalPreparationOptions preparation;preparation.max_angular_error=.03;
 auto prepared=prepare_source_normals({guide.painted,{},guide.material_bindings,{},guide.material},preparation);
 guide.painted=std::move(prepared.paint);
 guide.material_bindings=std::move(prepared.material_bindings);
 guide.painted->add_layer("Protected material area");
 const auto mask=guide.painted->layers().back().id;
 PaintSettings protect;protect.channel=PaintChannel::Mask;protect.mask=0;
 Brush stroke;stroke.from=stroke.to={-.27f,-.25f,0};stroke.normal={0,0,1};stroke.radius=.31f;stroke.strength=1;
 guide.painted->begin_stroke();guide.painted->stamp(stroke,protect);
 check(guide.painted->end_stroke(),"The prepared guide has a genuine Bake protection mask");
 ObjectBakeSettings settings;settings.normal_error=.03f;
 settings.ao_samples=settings.padding=0;settings.mask_layer=mask;
 const auto report=bake_object(scene,f.source,settings);
 check(report.projected>500,"Actual masked Bake writes the two prepared normal maps");
 SourceUvBakeInput input;
 input.paint=scene.active().painted;
 input.current_material=scene.active().material_bindings;
 input.target=input.paint->mesh();
 input.source_vertices.resize(input.target.positions.size());
 std::iota(input.source_vertices.begin(),input.source_vertices.end(),0);
 for(auto &uv:input.target.uv){uv[0]=.082f+uv[0]*.801f;uv[1]=.123f+uv[1]*.779f;}
 SourceUvBakeOptions options;options.normal_sampling=SourceNormalUvMethod::RetainSource;
 auto adopted=adopt_source_uv_bake(bake_source_uv(input,options));
 scene.active().painted=std::move(adopted.paint);
 scene.active().material_bindings=std::move(adopted.material_bindings);
 if(affine)scene.active().affine_edit=std::make_shared<const NativeAffineEdit>(AffineTransform(
     std::array<double,16>{-1.14,.12,0,0,.19,.91,0,0,.06,0,1.21,0,.17,-.25,.12,1}));
 const auto &before=scene.active();
 const auto &domain=before.painted->normal_projection()->sampling_domain;
 check(domain&&domain->detail==before.painted->baked()->normal_authority&&domain->coordinates!=before.painted->mesh().uv,
       "Atlas edit keeps an active independent retained normal detail owner");
 const auto guide_path=folder/"retained-guide.dsculpt";
 scene.save(guide_path);
 scene=Scene::load(guide_path);
 auto interactive=scene.snapshot();
 interactive.active().transform.scale=4;
 interactive.save(folder/"retained-interactive.dsculpt");
 RetopoMesh patch;
 for(size_t face=0;face<mesh.indices.size()/3;++face){
  std::array<Vec3,3> points;
  for(size_t k=0;k<3;++k)points[k]=mesh.positions[mesh.indices[face*3+k]];
  const auto center=(points[0]+points[1]+points[2])/3;
  std::array<TopologyID,3> corners;
  for(size_t k=0;k<3;++k)corners[k]=patch.add_vertex({points[k]*.85f+center*.15f});
  patch.add_face(corners);
 }
 auto unbaked=scene.snapshot();unbaked.active().painted->clear_bake();
 apply_prepared_geometry(unbaked,patch,guide_id,remesh);
 apply_prepared_geometry(scene,patch,guide_id,remesh);
 const auto &original=scene.object(guide_id);
 const auto &paint=*scene.active().painted;
 check(bool(paint.baked()),"The geometry derivative keeps the retained normal Bake event");
 const auto &bake=*paint.baked();
 check(bake.resolved_normal_override&&bake.maps.normal.rgba!=bake.maps.mtoon_normal.rgba&&
       original.painted->baked()->normal_authority&&paint.layers().back().name=="Protected material area",
       "Applied patch keeps independently resolved directions and the editable mask");
 const auto &new_mesh=paint.mesh();
 const auto target_world=scene.world_matrix(scene.active().id),source_world=scene.world_matrix(guide_id);
 const auto tangents=tangent_corners(new_mesh);
 const auto padding=detail::EmissionExportAccess::writable_padding(paint);
 SurfaceQuery query(mesh);
 size_t samples=0,partial=0,empty=0;
 double error_max=0;
 for(size_t at=0;at<padding.size();++at){
  if(padding[at]!=int32_t(at))continue;
  const auto [face,bary]=detail::EmissionExportAccess::writable_sample(paint,at);
  if(std::ranges::min(bary)<.12f)continue;
  Vec3 position;
  for(size_t k=0;k<3;++k)position+=new_mesh.positions[new_mesh.indices[3*face+k]]*bary[k];
  const auto hit=query.closest(position);
  const auto frame=placed_remesh_frame(new_mesh,tangents,face,bary,target_world);
  for(size_t role=0;role<2;++role){
   const auto expected=direction(original,hit.triangle,hit.barycentric,role,source_world);
   const auto &image=role?bake.maps.mtoon_normal:bake.maps.normal;
   const auto *p=image.rgba.data()+4*at;
   error_max=std::max(error_max,error(expected,frame.to_world({p[0]/127.5f-1,p[1]/127.5f-1,p[2]/127.5f-1})));
  }
  ++samples;
  partial+=bake.coverage[at]>0&&bake.coverage[at]<255;
  empty+=bake.coverage[at]==0;
 }
 std::cout<<"RETAINED_RETOPO texels="<<samples<<" partial="<<partial<<" empty="<<empty<<" max_component_error="<<error_max<<'\n';
 check(samples>400&&partial>0&&empty>0&&error_max<.023,
       "Independent normal oracle covers full, fractional and absent material Bake coverage");
 auto onward=scene.snapshot();
 const auto donor=onward.active().id;
 target(onward,new_mesh,false);
 if(affine)onward.active().affine_edit=onward.object(donor).affine_edit;
 ObjectBakeSettings donor_settings;
 donor_settings.prepare_normals=true;
 donor_settings.corresponding_topology=true;
 donor_settings.ao_samples=donor_settings.padding=0;
 check(bake_object(onward,donor,donor_settings).projected>500,
       "The resolved patch is eligible as a real paired Bake donor");
 size_t donor_samples=0;
 double donor_error=0;
 for(size_t at=0;at<padding.size();++at){
  if(padding[at]!=int32_t(at)||bake.coverage[at]==255)continue;
  const auto [face,bary]=detail::EmissionExportAccess::writable_sample(paint,at);
  if(std::ranges::min(bary)<.12f)continue;
  const auto frame=placed_remesh_frame(new_mesh,tangents,face,bary,target_world);
  for(size_t role=0;role<2;++role){
   const auto &image=role?bake.maps.mtoon_normal:bake.maps.normal;
   const auto *p=image.rgba.data()+4*at;
   const auto expected=frame.to_world({p[0]/127.5f-1,p[1]/127.5f-1,p[2]/127.5f-1});
   const auto actual=direction(onward.active(),face,bary,role,target_world);
   donor_error=std::max(donor_error,error(actual,expected));
  }
  ++donor_samples;
 }
 std::cout<<"RETAINED_RETOPO_DONOR texels="<<donor_samples<<" max_component_error="<<donor_error<<'\n';
 check(donor_samples>20&&donor_error<.023,"Paired Bake donor samples the full normal override independently of its material coverage");
 const auto exact=scene.encode();
 scene.save(folder/"retained-patch.dsculpt");
 auto reopened=Scene::load(folder/"retained-patch.dsculpt");
 check(reopened.encode()==exact,"Cold native reopen retains normal and material coverage interpretations exactly");
 auto next=patch;next.subdivide_edge(next.edges().begin()->first);
 if(remesh)create_triangle_remesh(reopened,175);
 else publish_retopology(reopened,next,guide_id,{});
 check(reopened.active().painted->baked()->resolved_normal_override,
       "A subsequent topology edit retains the complete normal override");
 Document document;document.replace(scene.snapshot());
 for(const auto format:{AssetExportFormat::Glb,AssetExportFormat::EditableGlb256}){
  const auto path=folder/(format==AssetExportFormat::Glb?"retained-standard.glb":"retained-editable.glb");
  document.export_asset(path,format).get();
  if(remesh)verify_paired_remesh_glb(path);
  if(format==AssetExportFormat::EditableGlb256)
   check(Scene::load(path).encode()==exact,"Editable GLB restores the complete retained workflow");
 }
 document.clear_bake();
 check(document.wait_asset()&&document.wait_mesh()&&document.frame().state->error.empty(),"Clear Bake completes through the worker");
 const auto cleared=document.copy_scene();
 const auto &roles=cleared.active().material_bindings->roles;
 constexpr auto normal=size_t(MToonSlot::Normal);
 check(!cleared.active().painted->baked()&&cleared.active().painted->source_maps()->normal.image->rgba==
       unbaked.active().painted->source_maps()->normal.image->rgba&&roles[normal].image->rgba==
       unbaked.active().material_bindings->roles[normal].image->rgba&&document.undo()&&document.copy_scene().encode()==exact,
       "Clear Bake reveals intrinsic normals and Undo restores the complete independently resolved event");
}

void resolved_bake_editing(const std::filesystem::path &input,const std::filesystem::path &folder){
 auto scene=Scene::load(input);
 const auto patch=scene.active().id;
 const auto &paint=*scene.active().painted;
 const auto &original=*paint.baked();
 check(original.resolved_normal_override,"The fixture opens the actual retained-guide retopology result");
 const auto donor=scene.add("Resolved rebake donor",Volume{});
 auto &source=scene.active();
 source.mesh_active=true;source.visible=false;
 source.material_bindings=scene.object(patch).material_bindings;
 source.painted=std::make_shared<PaintedMesh>(paint.mesh(),64);
 BakedTextures incoming;
 const auto solid=[](std::array<uint8_t,4> value){
  Image image{64,64,std::vector<uint8_t>(64*64*4)};
  for(size_t i=0;i<image.rgba.size();i+=4)std::ranges::copy(value,image.rgba.begin()+i);
  return image;
 };
 incoming.maps.color=solid({62,140,191,255});
 incoming.maps.metal_rough=solid({255,99,33,255});
 incoming.maps.emission=solid({0,0,0,255});
 incoming.maps.normal=solid({181,104,239,255});
 incoming.maps.mtoon_normal=solid({76,171,241,255});
 incoming.coverage.assign(64*64,255);
 source.painted->install_bake(std::move(incoming));
 scene.select(patch);
 const auto mask=paint.layers().back().id;
 const auto writable=detail::bake_layer_writability(paint,mask,[]{});
 check(!writable.empty(),"The projected protection layer blocks an actual subset of the patch");
 const auto padding=detail::EmissionExportAccess::writable_padding(paint);
 ObjectBakeSettings settings;
 settings.corresponding_topology=true;
 settings.ao_samples=settings.padding=0;
 auto wholesale=scene.snapshot();
 check(bake_object(wholesale,donor,settings).projected>500,"Whole-field Bake supplies the unmasked two-role reference");
 settings.mask_layer=mask;
 scene.active().bake_recipe=capture_bake_recipe(scene,donor,settings);
 scene.save(folder/"rebake-interactive.dsculpt");
 const auto before=scene.encode();
 auto cancelled=scene.snapshot();
 bool cancelling=false;
 check(refuses([&]{bake_object(cancelled,donor,settings,[&]{return cancelling;},[&](float p){cancelling|=p>=.9f;});})&&
       cancelling&&cancelled.encode()==before,"A late cancellation preserves both maps, material coverage and the saved recipe");
 Document document;
 document.replace(scene.snapshot());
 check(document.wait_mesh(),"Native Document opens the masked rebake fixture");
 document.bake_from_object(donor,settings);
 const auto path=folder/"rebaked.dsculpt";
 document.save_async(path).get();
 check(document.wait_asset()&&document.wait_mesh()&&document.frame().state->error.empty(),
       "Masked Bake publishes through the real worker and ordered Save");
 const auto baked_scene=document.copy_scene();
 const auto &baked=*baked_scene.active().painted->baked();
 const auto &full=*wholesale.active().painted->baked();
 const auto equal_cell=[](const Image &a,const Image &b,size_t i){
  return std::equal(a.rgba.data()+4*i,a.rgba.data()+4*i+4,b.rgba.data()+4*i);
 };
 size_t edited=0,protected_cells=0,protected_uncovered=0;
 for(size_t i=0;i<padding.size();++i){
  if(padding[i]!=int32_t(i))continue;
  const auto &expected=writable[i]?full:original;
  if(!equal_cell(expected.maps.normal,baked.maps.normal,i)||!equal_cell(expected.maps.mtoon_normal,baked.maps.mtoon_normal,i)||
     !equal_cell(expected.maps.color,baked.maps.color,i)||expected.coverage[i]!=baked.coverage[i])
    throw std::runtime_error("Masked Bake differs from its authorized two-plane and material endpoint");
  edited+=writable[i]&&!equal_cell(original.maps.normal,baked.maps.normal,i);
  protected_cells+=!writable[i];
  protected_uncovered+=!writable[i]&&!original.coverage[i];
 }
 std::cout<<"RESOLVED_REBAKE edited="<<edited<<" protected="<<protected_cells<<" protected_uncovered="<<protected_uncovered<<'\n';
 check(baked.resolved_normal_override&&edited>500&&protected_cells>20&&protected_uncovered>0,
       "Masked Bake replaces both normal roles on writable texels and keeps the complete protected payload");
 const auto exact=baked_scene.encode();
 check(Scene::load(path).encode()==exact&&document.undo()&&document.copy_scene().encode()==before&&
       document.redo()&&document.copy_scene().encode()==exact,"Cold Open and one Undo/Redo reproduce both masked Bake endpoints");
 const auto resize=[&](uint32_t resolution){
  check(document.wait_mesh()&&document.can_resize_native_paint(),"The actual paint resolution control admits the resolved pair");
  TextureSetEdit edit;edit.action=TextureSetAction::Resolution;edit.resolution=resolution;
  document.edit_texture_set(edit);
  const auto file=folder/("resized-"+std::to_string(resolution)+".dsculpt");
  document.save_async(file).get();
  check(document.wait_asset()&&document.wait_mesh()&&document.frame().state->error.empty(),"Resize completes through the normal worker");
  const auto value=document.copy_scene();
  check(value.active().painted->resolution()==resolution&&value.active().painted->baked()->resolved_normal_override&&
        value.active().bake_recipe==baked_scene.active().bake_recipe&&Scene::load(file).encode()==value.encode(),
        "Resize preserves the independently resolved model, Bake recipe and exact native save");
  return value;
 };
 const auto enlarged=resize(128);
 const auto reduced=resize(64);
 const auto &small=*reduced.active().painted->baked();
 check(small.maps.normal.rgba==baked.maps.normal.rgba&&small.maps.mtoon_normal.rgba==baked.maps.mtoon_normal.rgba&&
       small.coverage==baked.coverage&&document.undo()&&document.copy_scene().encode()==enlarged.encode(),
       "Enlargement and GPU reduction preserve the complete pair and material coverage exactly");
 auto controlled=enlarged.snapshot();
 auto &edited_paint=*controlled.active().painted;
 auto mixed=*edited_paint.baked();
 const auto cell=size_t(std::ranges::find_if(padding,[n=size_t(0)](int32_t owner) mutable {return owner==int32_t(n++);})-padding.begin());
 check(cell<padding.size(),"The controlled reduction uses a real writable footprint");
 const auto first=(cell/64)*2*128+(cell%64)*2;
 const std::array<size_t,4> footprint{first,first+1,first+128,first+129};
 for(size_t k=0;k<footprint.size();++k){
  const auto i=footprint[k];mixed.coverage[i]=k?0:255;
  mixed.maps.normal.rgba[4*i]=uint8_t(100+20*k);
  mixed.maps.mtoon_normal.rgba[4*i]=uint8_t(180-20*k);
 }
 edited_paint.clear_bake();edited_paint.install_bake(std::move(mixed));
 TextureSetResolutionOptions reduction;
 reduction.resolution=64;reduction.maximum_component_error=reduction.maximum_rms_error=1;
 resample_native_texture_grid(controlled,patch,reduction);
 const auto &independent=*controlled.active().painted->baked();
 check(independent.resolved_normal_override&&independent.coverage[cell]==64&&independent.maps.normal.rgba[4*cell]==130&&
       independent.maps.mtoon_normal.rgba[4*cell]==150,
       "Reduction averages all four samples in both normal maps and applies material coverage independently");
 document.export_asset(folder/"rebake-resized.glb",AssetExportFormat::EditableGlb256).get();
 check(Scene::load(folder/"rebake-resized.glb").encode()==enlarged.encode(),"Editable GLB restores the enlarged rebaked patch exactly");
}

void paired_bake_uv(const std::filesystem::path &input,const std::filesystem::path &folder){
 auto scene=Scene::load(input);
 const auto &object=scene.active();
 const auto &paint=*object.painted;
 const auto &before=*paint.baked();
 const auto &mesh=paint.mesh();
 const auto exact=scene.encode();
 const auto layer=paint.layers().back().id;
 const auto resolution=paint.resolution();
 const auto old_padding=detail::EmissionExportAccess::writable_padding(paint);
 check(before.resolved_normal_override,"The fixture starts with both independent resolved Bake maps");
 Document doc;
 doc.replace(scene.snapshot());
 const auto ready=[&]{check(doc.wait_asset()&&doc.wait_mesh()&&doc.frame().state->error.empty(),
                           "The UV worker and published mesh finish successfully");};
 const auto open=[&]{
  doc.begin_uv();
  check(doc.wait_uv()&&doc.frame().state->uv->valid,"The native UV workspace opens the actual baked patch");
 };
 ready();open();doc.end_uv(true);ready();
 check(doc.copy_scene().encode()==exact&&!doc.undo(),"Accepting an untouched draft keeps the exact native project and history");
 open();doc.edit_uv(UvAction::Pin);check(doc.wait_uv(),"A pin-only edit validates");doc.end_uv(true);ready();
 auto pinned=doc.copy_scene();
 check(pinned.active().painted->mesh().uv_pins!=mesh.uv_pins&&
       pinned.active().painted->baked()==object.painted->baked()&&doc.undo(),
       "Pin edits keep the exact Bake owner and create one Undo step");
 ready();open();
 doc.edit_uv(UvAction::Scale,.64f);
 doc.edit_uv(UvAction::Rotate,.24f);
 check(doc.wait_uv()&&doc.frame().state->uv->valid,"A scaled and rotated chart validates");
 const auto target=*doc.frame().state->uv->mesh;
 const auto source_vertices=doc.frame().state->uv->source_vertices;
 size_t checkpoints=0;
 const auto world=scene.world_matrix(object.id);
 const auto direct=detail::reparameterize_paired_bake(object,target,*source_vertices,world,[&]{++checkpoints;return false;});
 const auto total=checkpoints;
 size_t poll=0;
 check(total>1&&refuses([&]{detail::reparameterize_paired_bake(object,target,*source_vertices,world,[&]{return ++poll>=total/2;});})&&
       poll>=total/2&&scene.encode()==exact,"Mid-transfer cancellation preserves the source project and both original maps");
 doc.end_uv(true);
 const auto native=folder/"charted.dsculpt";
 doc.save_async(native).get();ready();
 const auto published=doc.copy_scene();
 const auto &next=*published.active().painted;
 const auto &after=*next.baked();
 check(next.mesh().uv==target.uv&&next.mesh().uv!=mesh.uv&&after.resolved_normal_override&&
       next.encode()==direct.paint->encode()&&Scene::load(native).encode()==published.encode(),
       "Ordered Save publishes the changed chart with both resolved maps and exact native reopen");
 check(next.layers().back().id==layer&&next.layers().back().name==paint.layers().back().name&&
       next.active_layer()==paint.active_layer()&&published.active().retopology==object.retopology&&
       published.active().bake_recipe==object.bake_recipe,
       "UV Apply keeps the editable layer IDs, active layer, retopology guide and Bake recipe");

 const auto old_tangents=tangent_corners(mesh),new_tangents=tangent_corners(next.mesh());
 const auto new_padding=detail::EmissionExportAccess::writable_padding(next);
 const auto weighted_bytes=[&](std::array<double,2> uv,const auto &read){
  const double x=uv[0]*resolution-.5,y=uv[1]*resolution-.5;
  const int ix=int(std::floor(x)),iy=int(std::floor(y));
  double value=0;
  for(int dy=0;dy<2;++dy)for(int dx=0;dx<2;++dx){
   const auto at=size_t(std::clamp(iy+dy,0,int(resolution)-1))*resolution+
                        std::clamp(ix+dx,0,int(resolution)-1);
   const auto owner=old_padding[at]<0?at:size_t(old_padding[at]);
   value+=(dx?x-ix:1-(x-ix))*(dy?y-iy:1-(y-iy))*read(owner);
  }
  return value;
 };
 size_t checked=0,edited=0,missing=0;
 double maximum=0;
 for(size_t at=0;at<new_padding.size();++at){
  if(new_padding[at]!=int32_t(at))continue;
  const auto [face,bary]=detail::EmissionExportAccess::writable_sample(next,at);
  if(std::ranges::min(bary)<.12f)continue;
  std::array<double,2> original_uv{};
  bool changed=false;
  for(size_t k=0;k<3;++k){
   const auto xy=mesh.uv[mesh.indices[3*face+k]];
   changed|=xy!=next.mesh().uv[next.mesh().indices[3*face+k]];
   for(size_t axis=0;axis<2;++axis)original_uv[axis]+=double(xy[axis])*bary[k];
  }
  const auto expected_coverage=weighted_bytes(original_uv,[&](size_t i){return before.coverage[i];});
  const auto expected_mask=weighted_bytes(original_uv,[&](size_t i){return paint.pixel(layer,i%resolution,i/resolution).data[13];});
  if(std::abs(expected_coverage-after.coverage[at])>.51||
     std::abs(expected_mask-next.pixel(layer,at%resolution,at/resolution).data[13])>.51)
    throw std::runtime_error("UV coverage and editable protection mask do not match the source footprint");
  const auto from=tangent_frame(mesh,old_tangents,face,bary),to=tangent_frame(next.mesh(),new_tangents,face,bary);
  const std::array old_images{&before.maps.normal,&before.maps.mtoon_normal};
  const std::array new_images{&after.maps.normal,&after.maps.mtoon_normal};
  for(size_t role=0;role<old_images.size();++role){
   const auto rgb=sample(*old_images[role],original_uv);
   const auto expected=from.to_world({float(rgb[0]*2-1),float(rgb[1]*2-1),float(rgb[2]*2-1)});
   const auto *rgba=new_images[role]->rgba.data()+4*at;
   const auto actual=to.to_world({rgba[0]/127.5f-1,rgba[1]/127.5f-1,rgba[2]/127.5f-1});
   maximum=std::max(maximum,error(vc(expected),actual));
  }
  ++checked;edited+=changed;missing+=after.coverage[at]==0;
 }
 std::cout<<"PAIRED_BAKE_UV samples="<<checked<<" changed_chart="<<edited<<" zero_material="<<missing
          <<" max_component_error="<<maximum<<'\n';
 check(checked>200&&edited>40&&missing>0&&maximum<.02,"Both normal directions match their ordered source chart, including zero material coverage");
 const auto exported=folder/"charted-editable.glb";
 doc.export_asset(exported,AssetExportFormat::EditableGlb256).get();
 check(Scene::load(exported).encode()==published.encode()&&doc.undo()&&doc.copy_scene().encode()==exact&&
       doc.redo()&&doc.copy_scene().encode()==published.encode(),"Editable GLB and Undo/Redo reproduce both exact UV endpoints");
}

void portable_deformable_paired_bake(Scene scene,const std::filesystem::path &folder){
 const auto &mesh=scene.active().painted->mesh();
 DeformationState model(mesh);
 model.skeleton=Skeleton{{{"Root",-1,{},1,true},{"Joint",0,{{0,.2f,0}},1,true}}};
 model.skin.emplace();
 model.skin->vertices.resize(mesh.positions.size());
 for(size_t c=0;c<mesh.indices.size();++c)
  model.skin->vertices[mesh.indices[c]]={{uint32_t(c/3),1}};
 model.pose={model.skeleton->bones[0].rest,model.skeleton->bones[1].rest};
 model.pose[1].rotation={std::cos(.18f),0,std::sin(.18f),0};
 model.pose[1].scale={.875f,.875f,.875f};
 model.morphs=MorphSet(mesh);
 MorphTarget stretch{"Planar stretch",{}},shift{"Patch offset",{}};
 for(size_t v=0;v<mesh.positions.size();++v){
  stretch.delta.push_back(mesh.positions[v]*(1.f/32));
  shift.delta.push_back({0,0,model.skin->vertices[v].front().joint?.0625f:-.03125f});
 }
 model.morphs->targets={std::move(stretch),std::move(shift)};
 model.morph_weights={.45f,.6f};
 scene.set_deformation(scene.active().id,model);
 Document doc;doc.replace(scene.snapshot());
 check(doc.wait_mesh()&&doc.frame().state->error.empty(),"A rigidly skinned patch with two active planar shape keys publishes");
 doc.export_asset(folder/"portable-paired-before.glb",AssetExportFormat::Glb).get();
 doc.begin_uv();
 check(doc.wait_uv()&&doc.frame().state->uv->valid,"The portable paired patch opens in the ordinary UV editor");
 doc.edit_uv(UvAction::Scale,.64f);
 doc.edit_uv(UvAction::Rotate,.24f);
 check(doc.wait_uv()&&doc.frame().state->uv->valid,"Scaling and rotating the portable patch produces an edited layout");
 doc.end_uv(true);
 const auto native=folder/"portable-paired-after.dsculpt";
 doc.save_async(native).get();
 check(doc.wait_asset()&&doc.wait_mesh()&&doc.frame().state->error.empty(),"The worker publishes a portable patch with separate authored and retained UVs");
 const auto edited=doc.copy_scene();
 const auto exact=edited.encode();
 const auto output=folder/"portable-paired-after.glb";
 doc.export_asset(output,AssetExportFormat::Glb).get();
 check(doc.copy_scene().encode()==exact&&Scene::load(native).encode()==exact,"Standard GLB export preserves the complete native project");

 ImportLimits policy;policy.mode=ImportMode::PreserveGltf;
 const auto exported=import_mesh(output,policy);
 check(exported.meshes.size()==1&&exported.primitives.size()==1&&exported.skins.size()==1&&
       exported.skins.front().inverse_bind_matrices==model.skeleton->inverse_bind(),
       "Reimport reads the actual native skin and original inverse bind matrices from Standard GLB");
 const auto &primitive=exported.primitives.front();
 const auto &authored=edited.active().painted->mesh();
 const auto &domain=*edited.active().painted->paint_sampling_domain();
 const auto sampling=domain.corner_coordinates(authored);
 const auto tangents=tangent_corners(mesh);
 check(primitive.influences.size()==1&&primitive.morph_targets.size()==2&&
       exported.meshes.front().weights==model.morph_weights&&primitive.uv1.size()==primitive.mesh.positions.size()&&
       exported.meshes.front().target_names==std::vector<std::string>{"Planar stretch","Patch offset"},
       "Standard GLB retains both shape keys, their weights, and two UV streams");
 bool exact_corners=authored.uv!=mesh.uv;
 for(size_t c=0;c<authored.indices.size();++c){
  const auto original=mesh.indices[c],v=authored.indices[c],i=primitive.mesh.indices.at(c);
  exact_corners&=primitive.mesh.uv.at(i)==authored.uv.at(v)&&primitive.uv1.at(i)==sampling[c]&&
      error(vc(authored.positions[v]),primitive.mesh.positions[i])==0&&primitive.tangents.at(i)==tangents[c]&&
      primitive.influences.front().joints.at(i)[0]==model.skin->vertices[original].front().joint&&
      primitive.influences.front().weights.at(i)[0]==1;
  for(size_t key=0;key<model.morphs->targets.size();++key)
   exact_corners&=error(vc(model.morphs->targets[key].delta[original]),primitive.morph_targets[key].positions.at(i))==0;
 }
 check(exact_corners,"The emitted corner attributes preserve authored UVs, retained UVs, skin, shape positions and canonical tangents");

 check(exported.materials.size()==3&&primitive.material==1&&
       std::ranges::find(exported.extensions_used,"KHR_materials_variants")!=exported.extensions_used.end(),
       "The GLB declares the PBR and MToon material pair as variants");
 const auto normal_image=[&](const ImportedMaterial &material){
  return decode_import_image(exported.images.at(exported.textures.at(material.normal_texture).image));
 };
 const auto &core=exported.materials.at(primitive.material);
 const auto &toon=exported.materials.at(2);
 const auto core_normal=normal_image(core),toon_normal=normal_image(toon);
 check(core.normal_texcoord==1&&toon.normal_texcoord==1&&core.color_texcoord==1&&toon.color_texcoord==1&&
       core_normal.rgba!=toon_normal.rgba,"The two exported normal images have independent contents and use the retained UV stream");

 const auto maps=edited.active().painted->composite(edited.active().material);
 const auto native_pose=detail::native_paint_bake_mesh(edited.active().deformation->preview(authored),domain,{});
 const auto native_tangents=tangent_corners(native_pose);
 const auto &skin=exported.skins.front();
 double maximum_error=0;
 for(size_t face=0;face<primitive.mesh.indices.size()/3;++face){
  const auto first=face*3;
  const auto i=primitive.mesh.indices[first];
  const auto joint=primitive.influences.front().joints[i][0];
  const auto pose=AffineTransform(exported.nodes.at(skin.joints[joint]).world)*AffineTransform(skin.inverse_bind_matrices[joint]);
  const auto normal=unit(pose.normal(vc(primitive.mesh.normals[i])));
  const auto tangent=primitive.tangents[i];
  const auto axis=unit(pose.direction({tangent[0],tangent[1],tangent[2]}));
  const auto side=mul(crossd(normal,axis),tangent[3]);
  for(const std::array<float,3> bary:std::array<std::array<float,3>,4>{{
      {.2f,.3f,.5f},{.7f,.15f,.15f},{.15f,.7f,.15f},{.15f,.15f,.7f}}}){
   std::array<double,2> uv{};
   for(size_t c=0;c<3;++c)for(size_t k=0;k<2;++k)
    uv[k]+=bary[c]*primitive.uv1[primitive.mesh.indices[first+c]][k];
   check(sample(maps->baked_coverage,uv)[0]>.999,"The directional sample is covered by the resolved Bake");
   const auto native_frame=tangent_frame(native_pose,native_tangents,face,bary);
   for(size_t role=0;role<2;++role){
    const auto &m=role?toon:core;
    auto view=uv;
    if(m.normal_transform.authored)for(size_t k=0;k<2;++k)
     view[k]=uv[k]*m.normal_transform.scale[k]+m.normal_transform.offset[k];
    const auto rgb=sample(role?toon_normal:core_normal,view);
    const auto direction=unit(add(add(mul(axis,rgb[0]*2-1),mul(side,rgb[1]*2-1)),mul(normal,rgb[2]*2-1)));
    const auto wanted=sample(role?maps->mtoon_normal:maps->baked_normal,uv);
    const auto expected=unit(vc(native_frame.to_world({float(wanted[0]*2-1),float(wanted[1]*2-1),float(wanted[2]*2-1)})));
    const auto cosine=std::inner_product(direction.begin(),direction.end(),expected.begin(),0.);
    maximum_error=std::max(maximum_error,std::acos(std::clamp(cosine,-1.,1.)));
   }
  }
 }
 std::cout<<"PORTABLE_DEFORMABLE_PAIR max_normal_radians="<<maximum_error<<'\n';
 check(maximum_error<.02,"The emitted PNGs and glTF skin produce both posed normals within the portable error bound");

 for(bool joint:{false,true}){
  auto blocked=edited.snapshot();
  auto changed=*blocked.active().deformation;
  if(joint)changed.pose[1].scale.y=.65f;
  else changed.morphs->targets[0].delta[1].z+=.2f;
  blocked.set_deformation(blocked.active().id,std::move(changed));
  const auto before=blocked.encode();
  Document guard;guard.replace(blocked);
  const auto refused=folder/(joint?"nonuniform-joint.glb":"frame-changing-shape.glb");
  {std::ofstream saved(refused);saved<<"keep existing export";}
  check(refuses([&]{guard.export_asset(refused,AssetExportFormat::Glb).get();})&&guard.copy_scene().encode()==before,
        "An incompatible pose or shape key rejects Standard GLB without altering the project");
  std::ifstream previous(refused);
  check(std::string(std::istreambuf_iterator<char>(previous),{})=="keep existing export",
        "A rejected deformation leaves the existing output file byte for byte");
 }
}

void edit_retained_mtoon_shapes(Scene original,const Scene &unsplit,const std::filesystem::path &folder){
 const auto id=original.active().id;
 const auto &source=original.active();
 const auto &rest=source.painted->mesh();
 const auto binding=source.material_bindings;
 const auto &origin=*source.deformation;
 const RigMatrix world{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
 ShapeSculptDraft cut(source.painted,source.deformation,0,world,{}, {},binding.get());
 ShapeSculptDraft whole(unsplit.active().painted,unsplit.active().deformation,0,world);
 const auto origins=detail::native_paint_normal_origins(rest,binding.get(),source.painted->paint_sampling_attachment());
 auto same=[&](std::span<const Vec3> a,std::span<const Vec3> b,float tolerance=0.f){
  for(size_t v=0;v<origins.size();++v)if(length(a[v]-b[origins[v]])>tolerance)return false;
  return true;
 };
 const auto cut_pose=cut.preview(),whole_pose=whole.preview();
 check(same(cut_pose.positions,whole_pose.positions)&&same(cut_pose.normals,whole_pose.normals),
       "The live shape draft starts with the same smooth local frame as the unsplit sculpt");
 Brush smooth; smooth.from=smooth.to=whole_pose.positions[0];smooth.normal=whole_pose.normals[0];
 smooth.tool=Tool::Smooth;smooth.radius=.2f;
 check(cut.stamp(smooth)&&whole.stamp(smooth)&&same(cut.positions(),whole.positions(),1e-7f),
       "Smooth uses the full original one-ring across the retained cut");

 Scene scene=original.snapshot();
 auto edit=[&](ShapeKeyAction action,size_t slot,std::string name={}){
  ShapeKeyEdit command;command.action=action;command.target=slot;command.name=std::move(name);
  return author_shapekey(scene,id,command);
 };
 auto deltas=[&](size_t slot)->const auto &{return scene.active().deformation->morphs->targets[slot].delta;};
 const auto exact=[](std::span<const Vec3> a,std::span<const Vec3> b){
  return std::ranges::equal(a,b,[](Vec3 x,Vec3 y){return length(x-y)==0;});
 };
 const auto baseline=original.encode();
 check(edit(ShapeKeyAction::Create,0,"New shape").target==1&&edit(ShapeKeyAction::Rename,1,"Renamed shape").target==1&&
       scene.active().deformation->morphs->targets[1].name=="Renamed shape"&&edit(ShapeKeyAction::Duplicate,0,"Duplicate exact").target==2&&
       exact(deltas(0),deltas(2))&&edit(ShapeKeyAction::CaptureMix,0,"Current mix").target==3&&
       scene.active().deformation->morph_weights==std::vector<float>{1,0,0,0},
       "Create, Rename, exact Duplicate and Capture Mix edit the retained derivative shape targets");
 auto mix=scene.snapshot();
 auto mix_model=*mix.active().deformation;mix_model.morph_weights={0,0,0,1};
 mix.set_deformation(id,std::move(mix_model));
 check(exact(mix.preview_surfaces().front().preview_mesh().positions,cut_pose.positions),
       "Capture Mix reproduces the original evaluated shape");
 ShapeKeyEdit mirror;mirror.action=ShapeKeyAction::Mirror;mirror.mirror_frames=ShapeKeyMirrorFrames::VertexPositions;
 mirror.name="Mirror across retained cut";
 auto reflected=author_shapekey(scene,id,mirror);
 const auto &before_cut=unsplit.active().deformation->morphs->targets[0].delta;
 check(reflected.target==4&&same(deltas(4),std::array{before_cut[1],before_cut[0],before_cut[3],before_cut[2]}),
       "Vertex-position Mirror reflects the shape through unequal seam-copy counts");
 ShapeKeyEdit replace;replace.action=ShapeKeyAction::Replace;replace.target=1;
 replace.positions.assign(cut.positions().begin(),cut.positions().end());
 const auto duplicate=rest.indices[4],first=rest.indices[2];
 replace.positions[duplicate].z+=.06f;
 const auto before_replace=scene.encode();
 check(refuses([&]{author_shapekey(scene,id,replace,[]{return true;});})&&scene.encode()==before_replace,
       "Cancelled typed Replace leaves the entire Scene and retained owners exact");
 check(author_shapekey(scene,id,replace).changed&&length(deltas(1)[first]-deltas(1)[duplicate])>.05f&&
       scene.active().painted->mesh_owner()==source.painted->mesh_owner()&&
       scene.active().material_bindings==binding&&scene.active().painted->paint_sampling_attachment()==source.painted->paint_sampling_attachment()&&
       scene.active().painted->baked()->maps.normal.rgba==source.painted->baked()->maps.normal.rgba&&
       scene.active().painted->baked()->maps.mtoon_normal.rgba==source.painted->baked()->maps.mtoon_normal.rgba,
       "Typed Replace can intentionally separate a seam branch while retaining both Bake roles and their exact owner");
 const auto output=folder/"retained-mtoon-authored-keys.dsculpt";
 scene.save(output);
 auto saved=Scene::load(output);
 check(saved.encode()==scene.encode()&&author_shapekey(saved,id,{ShapeKeyAction::Restore}).changed&&saved.encode()==baseline,
       "Cold Open keeps the complete typed key edit and Restore capsule");
}

void posed_retained_rebake(const std::filesystem::path &folder){
 Mesh mesh;
 mesh.positions={{-.5f,-.5f,0},{.5f,-.5f,0},{.5f,.5f,0},{-.5f,.5f,0}};
 mesh.normals.assign(4,{0,0,1});
 mesh.uv={{.15f,.15f},{.85f,.15f},{.85f,.85f},{.15f,.85f}};
 mesh.indices={0,1,2,0,2,3};
 DeformationState model(mesh);
 model.skeleton=Skeleton{{{"Root",-1,{},1,true},{"Joint",0,{{0,.2f,0}},1,true}}};
 model.skin.emplace();
 for(auto weight:{.2f,.4f,.6f,.8f})model.skin->vertices.push_back({{0,1-weight},{1,weight}});
 model.pose={model.skeleton->bones[0].rest,model.skeleton->bones[1].rest};
 model.pose[1].rotation={std::cos(.18f),0,std::sin(.18f),0};
 model.pose[1].scale={1.31f,.74f,1.1f};
 model.morphs=MorphSet(mesh);
 model.morphs->targets={{"Lift and flex",{{0,0,.4f},{0,0,.48f},{0,0,.54f},{0,0,.42f}}}};
 model.morph_weights={1};

 const auto solid=[](const std::array<uint8_t,4> &rgba){
  Image image{64,64,std::vector<uint8_t>(64*64*4)};
  for(size_t i=0;i<image.rgba.size();i+=4)std::ranges::copy(rgba,image.rgba.begin()+i);
  return image;
 };
 const std::array<uint8_t,4> donor_core{181,104,239,255},donor_toon{76,171,241,255};
 BakedTextures base;
 base.maps.color=solid({205,92,35,255});
 base.maps.metal_rough=solid({255,179,34,255});
 base.maps.emission=solid({0,0,0,255});
 base.maps.normal=solid({128,128,255,255});
 base.maps.mtoon_normal=solid({150,111,251,255});
 base.coverage.assign(64*64,0);
 // Give Clear Bake a visible color control away from the protected region.
 for(size_t y=0;y<64;++y)
  std::fill_n(base.coverage.begin()+y*64,27,uint8_t(255));
 base.resolved_normal_override=true;
 auto incoming=base;
 incoming.maps.color=solid({62,140,191,255});
 incoming.maps.normal=solid(donor_core);
 incoming.maps.mtoon_normal=solid(donor_toon);
 incoming.coverage.assign(64*64,255);

 Scene scene;
 const auto target=scene.active().id;
 auto &recipient=scene.active();
 recipient.mesh_active=true;
 recipient.material_bindings=blank_typed(false);
 recipient.painted=std::make_shared<PaintedMesh>(mesh,64);
 recipient.painted->install_bake(std::move(base));
 recipient.painted->add_layer("Bake protection");
 const auto mask=recipient.painted->active_layer();
 PaintSettings paint_mask;paint_mask.channel=PaintChannel::Mask;paint_mask.mask=0;
 Brush stroke;stroke.from=stroke.to={.2f,-.2f,0};stroke.normal={0,0,1};stroke.radius=.25f;stroke.strength=1;
 recipient.painted->begin_stroke();recipient.painted->stamp(stroke,paint_mask);
 check(recipient.painted->end_stroke(),"The native posed fixture has an authored Bake protection mask");
 scene.set_deformation(target,model);
 const auto source=scene.add("Posed paired donor",Volume{});
 scene.active().mesh_active=true;
 scene.active().visible=false;
 scene.active().material_bindings=blank_typed(false);
 scene.active().painted=std::make_shared<PaintedMesh>(mesh,64);
 scene.active().painted->install_bake(std::move(incoming));
 scene.set_deformation(source,model);
 scene.select(target);
 const auto before_uv=folder/"smooth-seam-before.dsculpt";
 scene.save(before_uv);
 check(Scene::load(before_uv).encode()==scene.encode(),"A native paired Bake round-trips before UV retention adds a material history");

 Document document;
 document.replace(scene.snapshot());
 document.begin_uv();
 check(document.wait_uv()&&document.frame().state->uv->valid,"The matching quad opens in the native UV editor");
 document.edit_uv(UvAction::Pick,.5f,.5f);
 document.edit_uv(UvAction::Seam);
 check(document.wait_uv()&&document.frame().state->uv->mesh->positions.size()==6,"The UV worker splits both shared edge vertices");
 document.edit_uv(UvAction::Scale,.65f);
 document.edit_uv(UvAction::Rotate,.24f);
 document.edit_uv(UvAction::Pack);
 check(document.wait_uv()&&document.frame().state->uv->valid,"Separate, transformed UV charts fit the edited layout");
 document.end_uv(true);
 const auto fixture=folder/"posed-rebake-input.dsculpt";
 document.save_async(fixture).get();
 const auto ready=[&]{
  check(document.wait_asset()&&document.wait_mesh()&&document.frame().state->error.empty(),
        "The native authoring worker publishes the posed patch");
 };
 ready();
 const auto before=document.copy_scene();
 const auto &paint=*before.active().painted;
 const auto &original=*paint.baked();
 const auto &domain=paint.paint_sampling_domain();
 const auto expected=before.encode();
 check(domain&&domain->basis()->indices==mesh.indices&&paint.mesh().positions.size()==6&&
       !detail::same_bake_order(paint.mesh(),mesh)&&Scene::load(fixture).encode()==expected,
       "A cold Open retains the split layout and the original shared donor topology");
 const auto original_pose=model.preview(mesh);
 const auto split_pose=before.active().deformation->preview(paint.mesh());
 const auto pose=before.preview_surfaces().front().preview_mesh();
 const auto raster=detail::native_paint_bake_mesh(pose,*domain,{});
 const auto original_tangents=tangent_corners(original_pose);
 const auto raster_tangents=tangent_corners(raster);
 const auto snapshot=document.frame().surface;
 const auto range=std::ranges::find(snapshot->ranges,target,&SurfaceRange::object);
 check(range!=snapshot->ranges.end(),"The render worker publishes the authored seam range");
 double raw_error=0,normal_error=0;
 bool matching_frames=raster_tangents==original_tangents;
 for(size_t c=0;c<mesh.indices.size();++c){
  const auto original=mesh.indices[c],edited=pose.indices[c];
  const auto vertex=snapshot->mesh.indices.at(range->first+c);
  raw_error=std::max(raw_error,double(length(split_pose.normals[edited]-original_pose.normals[original])));
  normal_error=std::max(normal_error,double(length(pose.normals[edited]-original_pose.normals[original])));
  matching_frames&=length(pose.positions[edited]-original_pose.positions[original])==0&&
      length(snapshot->mesh.normals[vertex]-original_pose.normals[original])<1e-6f&&
      snapshot->tangents[vertex]==original_tangents[c];
 }
 std::cout<<"SMOOTH_UV_SEAM previous_component_delta="<<raw_error<<" current_component_delta="<<normal_error<<'\n';
 check(raw_error>.02&&normal_error<1e-6&&matching_frames,
       "Curved shape and blended skin retain the original smooth normal and tangent frame through the real render worker");
 edit_retained_mtoon_shapes(before.snapshot(),scene,folder);
 const auto duplicate=paint.mesh().indices[4],first_copy=paint.mesh().indices[2];
 check(first_copy!=duplicate,"The diagonal's copies have separate editable current vertices");
 for(bool weights:{false,true}){
  auto separate=before.snapshot();
  auto changed=*separate.active().deformation;
  if(weights)changed.skin->vertices[duplicate]={{1,1}};
  else changed.morphs->targets[0].delta[duplicate].z+=.06f;
  separate.set_deformation(target,std::move(changed));
  const auto fallback=separate.active().deformation->preview(paint.mesh());
  const auto retained=separate.preview_surfaces().front().preview_mesh();
  check(length(retained.positions[first_copy]-retained.positions[duplicate])>.01f&&
        length(retained.normals[first_copy]-fallback.normals[first_copy])==0&&
        length(retained.normals[duplicate]-fallback.normals[duplicate])==0,
        "Independently edited shape positions and skin weights keep the detached seam branches separate");
 }
 ObjectBakeSettings settings;
 settings.corresponding_topology=true;
 settings.supersample=true;
 settings.ao_samples=settings.padding=0;
 settings.front_mm=settings.back_mm=2;
 settings.mask_layer=mask;
 auto interactive=before.snapshot();
 interactive.active().bake_recipe=capture_bake_recipe(interactive,source,settings);
 interactive.save(folder/"posed-rebake-interactive.dsculpt");
 auto cancelled=before.snapshot();
 bool stop=false;
 check(refuses([&]{bake_object(cancelled,source,settings,[&]{return stop;},[&](float progress){stop|=progress>=.9f;});})&&
       stop&&cancelled.encode()==expected,"Late cancellation leaves the split layout, pose, mask and paired Bake exact");

 document.bake_from_object(source,settings);
 const auto baked_path=folder/"posed-rebake-result.dsculpt";
 document.save_async(baked_path).get();
 ready();
 const auto result=document.copy_scene();
 const auto after=result.encode();
 const auto &baked=*result.active().painted->baked();
 check(result.active().painted->mesh_owner()==paint.mesh_owner()&&
       result.active().painted->paint_sampling_domain()==domain&&result.active().deformation==before.active().deformation&&
       result.active().bake_recipe->source.object==source&&Scene::load(baked_path).encode()==after,
       "Masked Bake and ordered Save keep the posed rig, original sampling grid and recipe");
 const auto writable=detail::bake_layer_writability(paint,mask,[]{});
 const auto padding=detail::EmissionExportAccess::writable_padding(paint);
 const auto high_geometry=model.preview(mesh);
 const auto high_tangents=tangent_corners(high_geometry);
 const auto &low_geometry=raster;
 const auto low_tangents=tangent_corners(low_geometry);
 const auto decode_normal=[](const uint8_t *rgba){
  return Vec3{rgba[0]/127.5f-1,rgba[1]/127.5f-1,rgba[2]/127.5f-1};
 };
 size_t protected_cells=0,projected=0;
 double maximum_normal_error=0;
 for(size_t i=0;i<padding.size();++i){
  if(padding[i]!=int32_t(i))continue;
  if(!writable[i]){
   for(auto [old,current]:{std::pair{&original.maps.normal,&baked.maps.normal},
                           std::pair{&original.maps.mtoon_normal,&baked.maps.mtoon_normal}})
    if(!std::equal(old->rgba.begin()+4*i,old->rgba.begin()+4*i+4,current->rgba.begin()+4*i))
     throw std::runtime_error("Bake changed the normal payload beneath the protection mask");
   if(baked.coverage[i]!=0)throw std::runtime_error("Bake changed protected material coverage");
   ++protected_cells;
   continue;
  }
  const auto [face,bary]=detail::EmissionExportAccess::writable_sample(paint,i);
  if(std::ranges::min(bary)<.07f||!baked.coverage[i])continue;
  const auto high_frame=tangent_frame(high_geometry,high_tangents,face,bary);
  const auto low_frame=tangent_frame(low_geometry,low_tangents,face,bary);
  for(const auto [donor,image]:{std::pair{&donor_core,&baked.maps.normal},std::pair{&donor_toon,&baked.maps.mtoon_normal}}){
   const auto wanted=high_frame.to_world(decode_normal(donor->data()));
   const auto actual=low_frame.to_world(decode_normal(image->rgba.data()+4*i));
   maximum_normal_error=std::max(maximum_normal_error,2*std::asin(std::min(1.,double(length(wanted-actual))*.5)));
  }
  ++projected;
 }
 std::cout<<"POSED_REBAKE projected="<<projected<<" protected="<<protected_cells
          <<" max_normal_error_radians="<<maximum_normal_error<<'\n';
 check(projected>750&&protected_cells>50&&maximum_normal_error<.02&&baked.resolved_normal_override,
       "Both maps encode the projected pose while protected original texels keep their independent normal data");
 check(document.undo()&&document.copy_scene().encode()==expected&&document.redo()&&document.copy_scene().encode()==after,
       "One Undo or Redo restores the complete posed Bake transaction");

 for(auto resolution:{128u,64u}){
  check(document.can_resize_native_paint(),"The retained posed field enables the ordinary paint resolution control");
  TextureSetEdit edit;edit.action=TextureSetAction::Resolution;edit.resolution=resolution;
  document.edit_texture_set(edit);
  ready();
  const auto changed=document.copy_scene();
  check(changed.active().painted->resolution()==resolution&&changed.active().painted->paint_sampling_domain()==domain&&
        changed.active().deformation==result.active().deformation&&changed.active().bake_recipe==result.active().bake_recipe,
        "Resize keeps the retained layout, skin, shape key and saved Bake settings");
  if(resolution==128){
   const auto resized_path=folder/"posed-rebake-resized.dsculpt";
   document.save_async(resized_path).get();
   auto reopened=Scene::load(resized_path);
   const auto recipe=reopened.active().bake_recipe;
   const auto report=bake_object(reopened,recipe->source.object,recipe->settings);
   check(report.projected>3000&&report.protected_texels>300&&reopened.active().painted->baked()->resolved_normal_override,
         "The saved recipe rebakes both normal roles on the resized atlas after cold Open");
  }
 }
 const auto reduced=document.copy_scene();
 const auto &small=*reduced.active().painted->baked();
 check(small.maps.normal.rgba==baked.maps.normal.rgba&&small.maps.mtoon_normal.rgba==baked.maps.mtoon_normal.rgba&&
       small.coverage==baked.coverage,"GPU enlargement and reduction preserve both posed normal images and material coverage");
 const auto path=folder/"posed-rebake-resized-editable.glb";
 document.export_asset(path,AssetExportFormat::EditableGlb256).get();
 check(Scene::load(path).encode()==reduced.encode(),"Editable GLB restores the complete resized and rebaked pose");

 auto caged=before.snapshot();
 auto cage_mesh=model.preview(mesh);
 for(auto &p:cage_mesh.positions)p.z+=.025f;
 const auto cage=caged.add("Cage with original vertex IDs",Volume{});
 caged.active().mesh_active=true;
 caged.active().visible=false;
 caged.active().painted=std::make_shared<PaintedMesh>(std::move(cage_mesh),64);
 caged.select(target);
 settings.supersample=settings.corresponding_topology=false;
 settings.front_mm=30;
 settings.cage_object=cage;
 const auto cage_report=bake_object(caged,source,settings);
 check(cage_report.projected>750&&cage_report.rays>0&&caged.active().painted->paint_sampling_domain()==domain&&
       caged.active().bake_recipe->cage->object==cage,"Ray Bake uses the original cage vertices across the authored UV seam");
}

void deformable_paired_bake_uv(const std::filesystem::path &input,const std::filesystem::path &folder){
 auto scene=Scene::load(input);
 portable_deformable_paired_bake(scene.snapshot(),folder);
 const auto object=scene.active().id;
 const auto &paint=*scene.active().painted;
 const auto &mesh=paint.mesh();
 DeformationState model(mesh);
 model.skeleton=Skeleton{{{"Root",-1,{},1,true},{"Joint",0,{{0,.2f,0}},1,true}}};
 model.skin.emplace();
 auto shape=mesh.positions;
 for(size_t v=0;v<shape.size();++v){
  const float weight=.15f+.13f*float(v);
  model.skin->vertices.push_back({{0,1-weight},{1,weight}});
  shape[v].z+=.16f*float(v%3);
 }
 model.morphs=MorphSet(mesh);
 model.morphs->set_target(mesh,"Flex",shape);
 model.morph_weights={.45f};
 model.pose={model.skeleton->bones[0].rest,model.skeleton->bones[1].rest};
 model.pose[1].rotation={std::cos(.18f),0,std::sin(.18f),0};
 model.pose[1].scale={1.31f,.74f,1.1f};
 scene.set_deformation(object,model);
 scene.validate();
 const auto source_file=folder/"posed-paired-source.dsculpt";
 scene.save(source_file);
 const auto original=scene.encode();

 Document doc;
 doc.replace(scene.snapshot());
 check(doc.wait_mesh()&&doc.frame().state->error.empty(),"The native viewport accepts the active Bake on a posed and morphed patch");
 const auto begin=[&]{
  doc.begin_uv();
  check(doc.wait_uv()&&doc.frame().state->uv->valid,"The live skinned and morphed UV draft validates");
 };
 begin();
 doc.edit_uv(UvAction::Scale,.64f);
 doc.edit_uv(UvAction::Rotate,.24f);
 check(doc.wait_uv()&&doc.frame().state->uv->valid,"A scaled and rotated deformable chart passes layout validation");
 doc.end_uv(true);
 const auto rotated_file=folder/"posed-paired-rotated.dsculpt";
 doc.save_async(rotated_file).get();
 const bool ready=doc.wait_asset()&&doc.wait_mesh();
 if(!doc.frame().state->error.empty())throw std::runtime_error(doc.frame().state->error);
 check(ready,"The UV worker publishes the rotated layout and original paired atlas");
 const auto rotated=doc.copy_scene();
 const auto &rotated_object=rotated.active();
 const auto &rotated_paint=*rotated_object.painted;
 const auto &retained=rotated_paint.paint_sampling_domain();
 check(retained&&detail::retains_mtoon_sampling(rotated_object.material_bindings.get())&&
       rotated_paint.mesh().uv!=mesh.uv&&retained->basis()->uv==mesh.uv&&
       rotated_paint.baked()==paint.baked()&&rotated_paint.source_maps()==paint.source_maps()&&
       rotated_object.deformation==scene.active().deformation,
       "A frame-changing UV edit shares the immutable normal maps, material roles, paint grid and pose");
 check(Scene::load(rotated_file).encode()==rotated.encode(),"Cold Open restores the exact dual layout and MToon ownership");
 const auto frame=doc.frame().surface;
 const auto range=std::ranges::find_if(frame->ranges,[&](const auto &r){return r.object==object;});
 check(range!=frame->ranges.end()&&range->paint_sampling_attachment==rotated_paint.paint_sampling_attachment(),
       "The render worker publishes the exact retained material attachment");
 const auto posed=model.preview(mesh);
 const auto tangents=tangent_corners(posed);
 bool same=true;
 for(size_t c=0;c<mesh.indices.size();++c){
  const auto v=frame->mesh.indices.at(range->first+c);
  const auto actual=frame->tangents.at(v),wanted=tangents[c];
  same&=frame->paint_coordinates.at(v)==mesh.uv[mesh.indices[c]]&&actual==wanted;
 }
 check(same,"Actual render snapshot retains the original posed Mikk basis and UV coordinates at every corner");
 const auto bake_from=[&](Scene donor){
  const auto id=donor.active().id;
  target(donor,posed,false);
  ObjectBakeSettings settings;
  settings.corresponding_topology=true;
  settings.ao_samples=settings.padding=0;
  check(bake_object(donor,id,settings).projected>500,"The posed patch supplies both normal roles to the real Bake worker");
  return donor.active().painted->baked();
 };
 const auto before_projection=bake_from(scene.snapshot());
 const auto after_projection=bake_from(rotated.snapshot());
 check(before_projection->maps.normal.rgba==after_projection->maps.normal.rgba&&
       before_projection->maps.mtoon_normal.rgba==after_projection->maps.mtoon_normal.rgba&&
       before_projection->maps.color.rgba==after_projection->maps.color.rgba&&
       before_projection->coverage==after_projection->coverage,
       "A frame-changing UV edit preserves both baked donor roles and material projection exactly");
 const auto rotated_glb=folder/"posed-paired-rotated-editable.glb";
 doc.export_asset(rotated_glb,AssetExportFormat::EditableGlb256).get();
 check(Scene::load(rotated_glb).encode()==rotated.encode(),"Editable GLB reopens the rotated paired atlas byte for byte");
 const auto standard_glb=folder/"posed-paired-rotated-standard.glb";
 check(refuses([&]{doc.export_asset(standard_glb,AssetExportFormat::Glb).get();})&&
       !std::filesystem::exists(standard_glb)&&doc.copy_scene().encode()==rotated.encode(),
       "Standard GLB refuses before writing a portable paired atlas or changing the project");
 begin();
 doc.edit_uv(UvAction::Pack);
 check(doc.wait_uv()&&doc.frame().state->uv->valid,"The same retained patch admits a later atlas repack");
 doc.end_uv(true);
 const auto packed_file=folder/"posed-paired-packed.dsculpt";
 doc.save_async(packed_file).get();
 check(doc.wait_asset()&&doc.wait_mesh()&&doc.frame().state->error.empty(),"The repacked layout publishes through the native worker");
 const auto packed=doc.copy_scene();
 check(packed.active().painted->mesh().uv!=rotated_paint.mesh().uv&&
       packed.active().painted->baked()==paint.baked()&&packed.active().painted->paint_sampling_domain()->basis()==retained->basis()&&
       Scene::load(packed_file).encode()==packed.encode(),
       "Repacking keeps the same original sampling domain, atlas bytes and native history");
 doc.clear_bake();
 check(doc.wait_asset()&&doc.wait_mesh()&&doc.frame().state->error.empty()&&
       !doc.copy_scene().active().painted->baked()&&doc.copy_scene().active().painted->source_maps()==paint.source_maps(),
       "Clearing the active Bake keeps both intrinsic material roles in the original atlas");
 const auto cleared_glb=folder/"posed-paired-cleared-editable.glb";
 doc.export_asset(cleared_glb,AssetExportFormat::EditableGlb256).get();
 check(Scene::load(cleared_glb).encode()==doc.copy_scene().encode(),"Editable GLB reopens the intrinsic material and retained atlas after Clear Bake");
 check(doc.undo()&&doc.copy_scene().encode()==packed.encode()&&
       doc.undo()&&doc.copy_scene().encode()==rotated.encode()&&
       doc.undo()&&doc.copy_scene().encode()==original,
       "Undo independently restores Clear Bake, repack and the original layout");
 check(doc.wait_mesh(),"Original preview is ready before testing snapped translation");
 begin();
 constexpr int offset=2;
 const auto r=paint.resolution();
 doc.edit_uv(UvAction::Next);
 const auto unmoved=doc.frame().state->uv->mesh;
 check(doc.frame().state->uv->snap_translation&&doc.frame().state->uv->face==1,
       "The native workspace offers texel-aligned movement on the second posed chart");
 doc.edit_uv(UvAction::BeginGesture);
 doc.edit_uv(UvAction::Move,0,.005f);
 check(doc.frame().state->uv->mesh==unmoved,"Subpixel motion waits for a full snapped step");
 for(int sample=0;sample<3;++sample)doc.edit_uv(UvAction::Move,0,.01f);
 doc.edit_uv(UvAction::Move,0,-.035f);
 check(doc.wait_uv()&&doc.frame().state->uv->mesh->uv==unmoved->uv,"Returning to the start of a gesture restores exact UV values");
 doc.edit_uv(UvAction::CancelGesture);
 doc.edit_uv(UvAction::BeginGesture);
 for(int sample=0;sample<3;++sample)doc.edit_uv(UvAction::Move,0,.01f);
 doc.edit_uv(UvAction::EndGesture);
 check(doc.wait_uv()&&doc.frame().state->uv->valid,"A chart translation fits the original atlas while the pose is active");
 doc.end_uv(true);
 const auto output=folder/"posed-paired-uv.dsculpt";
 doc.save_async(output).get();
 check(doc.wait_asset()&&doc.wait_mesh()&&doc.frame().state->error.empty(),"The ordinary UV worker commits and saves the live skinned and morphed atlas");
 const auto published=doc.copy_scene();
 const auto &after=*published.active().painted;
 const auto &edited=after.mesh();
 check(published.active().deformation==scene.active().deformation&&edited.uv!=mesh.uv&&
       Scene::load(output).encode()==published.encode(),"Live deformation retains its exact owner through the UV edit and native restart");

 for(const float weight:{.45f,.87f}){
  auto pose=model;
  pose.morph_weights[0]=weight;
  pose.pose[1].rotation={std::cos(weight),std::sin(weight),0,0};
  if(weight==.45f)pose.pose=model.pose;
  const auto a=pose.preview(mesh),b=pose.preview(edited);
  check(a.uv!=b.uv&&tangent_corners(a)==tangent_corners(b),
        "Dynamic Mikk tangents and their handedness match bit for bit in a nonuniform pose");
 }
 const auto &prior=*paint.baked(),&next=*after.baked();
 check(next.resolved_normal_override,"The native transaction keeps complete normal coverage independent of material");
 const auto old_padding=detail::EmissionExportAccess::writable_padding(paint);
 const auto new_padding=detail::EmissionExportAccess::writable_padding(after);
 const auto layer=paint.layers().back().id;
 size_t changed=0,absent=0;
 for(size_t at=0;at<new_padding.size();++at){
  if(new_padding[at]!=int32_t(at))continue;
  const auto [face,bary]=detail::EmissionExportAccess::writable_sample(after,at);
  if(face!=1||std::ranges::min(bary)<.12f)continue;
  const auto before=at-size_t(offset)*r;
  if(old_padding[before]!=int32_t(before))throw std::runtime_error("The moved chart lost its source pixel owner");
  for(auto images:{std::pair{&prior.maps.normal,&next.maps.normal},
                   std::pair{&prior.maps.mtoon_normal,&next.maps.mtoon_normal}})
   if(!std::equal(images.first->rgba.begin()+4*before,images.first->rgba.begin()+4*before+4,
                  images.second->rgba.begin()+4*at))
    throw std::runtime_error("Changing only coordinates changed encoded normal bytes in a deformable chart");
  if(prior.coverage[before]!=next.coverage[at]||
     paint.pixel(layer,before%r,before/r)!=after.pixel(layer,at%r,at/r))
   throw std::runtime_error("Material coverage or editable paint did not follow the deformable chart exactly");
  ++changed;
  absent+=next.coverage[at]==0;
 }
 std::cout<<"DEFORMABLE_PAIRED_UV exact_texels="<<changed<<" zero_material="<<absent<<'\n';
 check(changed>200&&absent>0,"Both normal maps and editable paint follow the moved chart byte for byte, including zero material coverage");
 const auto glb=folder/"posed-paired-uv-editable.glb";
 doc.export_asset(glb,AssetExportFormat::EditableGlb256).get();
 check(Scene::load(glb).encode()==published.encode()&&doc.undo()&&doc.copy_scene().encode()==original&&
       doc.redo()&&doc.copy_scene().encode()==published.encode(),"Editable GLB and Undo/Redo preserve the pose and exact paired Bake atlas");
 posed_retained_rebake(folder);
}

void run_case(bool legacy,bool posed,const std::filesystem::path &folder){
 auto f=fixture(legacy,posed);auto mesh=f.scene.object(f.source).deformation->preview(f.scene.object(f.source).painted->mesh());
 const auto first=target(f.scene,mesh,legacy);ObjectBakeSettings options;options.prepare_normals=true;options.normal_error=.03f;options.front_mm=options.back_mm=300;options.ao_samples=0;options.padding=0;
 const auto initial=bake_object(f.scene,f.source,options);check(initial.projected&&f.scene.object(first).painted->normal_projection(),"First genuine artist Bake produces a prepared source with explicit current normal planes");
 const auto before=f.scene.encode();const auto prepared=f.scene.object(first).painted;const auto binding=f.scene.object(first).material_bindings;
 const auto resolver=detail::source_bake_normals(f.scene.object(first),{});check(bool(resolver),"Prepared source exposes its actual owned frame/coordinate resolver");
 {BakeSource raw;raw.mesh=mesh;raw.materials[0].maps=detail::raw_bake_source(f.scene.object(first));BakeOptions naked;naked.resolution=64;naked.ao_samples=0;naked.padding=0;check(refuses([&]{bake_mesh(mesh,raw,naked);})&&f.scene.encode()==before,"Public legacy Bake cannot consume prepared raw material without the authenticated separate normal resolver");}
 double maximum=0,wrong=0;for(size_t tri=0;tri<mesh.indices.size()/3;++tri)for(auto bary:std::array<std::array<float,3>,4>{{{.2f,.3f,.5f},{.7f,.1f,.2f},{.1f,.7f,.2f},{.33333334f,.33333334f,.33333334f}}}){const auto actual=resolver(uint32_t(tri),bary);for(size_t role=0;role<2;++role){const auto expected=direction(f.scene.object(first),tri,bary,role);maximum=std::max(maximum,error(expected,actual[role]));wrong=std::max(wrong,std::abs(expected[0]));}}
 check(maximum<3e-6&&wrong>.02,"Independent double-precision prepared-image consumer verifies both material normal roles and rejects a neutral-normal substitute");
 detail::SourceBakeNormalOptions limited;limited.max_working_bytes=1;check(refuses([&]{detail::source_bake_normals(f.scene.object(first),{},limited);})&&f.scene.encode()==before,"Prepared-source normal memory refusal preserves exact source and immutable maps");
 size_t polls=0;limited={};limited.cancelled=[&]{++polls;return false;};(void)detail::source_bake_normals(f.scene.object(first),{},limited);
 bool cancelled=true;for(size_t point=1;point<=polls;++point){size_t at=0;limited.cancelled=[&]{return ++at>=point;};cancelled&=refuses([&]{detail::source_bake_normals(f.scene.object(first),{},limited);})&&f.scene.encode()==before;}
 check(cancelled&&polls>1,"Every prepared-source capture cancellation boundary preserves source, recipe and history");
 const auto second=target(f.scene,mesh,legacy);f.scene.select(second);const auto original=f.scene.encode();const auto native_before=f.scene.snapshot();
 if(posed)affine_prepared_source(native_before,first,legacy,options);
 if(!legacy&&posed){emission_guards(native_before,first,options,folder);rebake_uv_edited_source(native_before,first,options);}
 const auto report=bake_object(f.scene,first,options);check(report.projected&&f.scene.object(second).painted->baked(),"A real prepared Bake result is reusable as the source of a second Bake");
 check(f.scene.object(first).painted==prepared&&f.scene.object(first).material_bindings==binding,"Second Bake retains the exact immutable prepared source owners");
 double baked_error=0,neutral_error=0,omitted_error=0,wrong_role_error=0;size_t interior=0;
 for(size_t y=0;y<64;++y)for(size_t x=0;x<64;++x){
  const std::array<double,2> q{(x+.5)/64.,(y+.5)/64.};
  for(size_t tri=0;tri<mesh.indices.size()/3;++tri){
   const auto a=mesh.uv[mesh.indices[tri*3]],b=mesh.uv[mesh.indices[tri*3+1]],c=mesh.uv[mesh.indices[tri*3+2]];
   const double d=(b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1]);
   const double u=((b[1]-c[1])*(q[0]-c[0])+(c[0]-b[0])*(q[1]-c[1]))/d;
   const double v=((c[1]-a[1])*(q[0]-c[0])+(a[0]-c[0])*(q[1]-c[1]))/d;
   if(std::min({u,v,1-u-v})<.06)continue;
   const std::array<float,3> bary{float(u),float(v),float(1-u-v)};
   const auto &source_object=f.scene.object(first);D geometric{};
   for(size_t k=0;k<3;++k)geometric=add(geometric,mul(vc(source_object.painted->mesh().normals[source_object.painted->mesh().indices[tri*3+k]]),bary[k]));
   geometric=unit(geometric);const std::array<D,2> wanted{direction(source_object,tri,bary,0),direction(source_object,tri,bary,1)};
   for(size_t role=0;role<2;++role){const auto actual=direction(f.scene.object(second),tri,bary,role);for(size_t k=0;k<3;++k){baked_error=std::max(baked_error,std::abs(wanted[role][k]-actual[k]));neutral_error=std::max(neutral_error,std::abs(wanted[role][k]-(k==2?1.:0.)));omitted_error=std::max(omitted_error,std::abs(wanted[role][k]-geometric[k]));wrong_role_error=std::max(wrong_role_error,std::abs(wanted[role][k]-wanted[1-role][k]));}}
   ++interior;break;
  }
 }
 check(neutral_error>.07&&omitted_error>.07&&wrong_role_error>.07,"Same actual interior texels independently reject neutral, omitted and swapped material-role source directions with margin above the unchanged 0.035 Bake tolerance");
 check(interior>500&&baked_error<.035,"Independent decoding of actual second-Bake texels preserves both source directions within declared quantization tolerance");

 const auto encoded=f.scene.encode();check(Scene::decode(encoded).encode()==encoded,"Repeated prepared-source Bake roundtrips through the native archive exactly");
 Document doc;doc.replace(native_before);check(doc.wait_mesh(),"Prepared-source Document reaches its genuine initial geometry");doc.bake_from_object(first,options);const auto out=folder/(std::to_string(legacy)+std::to_string(posed)+".dsculpt");auto saved=doc.save_async(out);saved.get();check(doc.wait_asset(std::chrono::seconds(120))&&doc.wait_mesh()&&doc.frame().state->error.empty()&&doc.copy_scene().encode()==encoded&&Scene::load(out).encode()==encoded,"Native prepared-source Bake worker and immediately ordered Save publish exact second-Bake data");
 check(doc.undo()&&doc.wait_mesh()&&doc.copy_scene().encode()==original,"Second prepared-source Bake Undo restores the complete prior Scene");check(doc.redo()&&doc.wait_mesh()&&doc.copy_scene().encode()==encoded,"Second prepared-source Bake Redo restores exact current role planes");
 std::cout<<"PREPARED legacy="<<legacy<<" posed="<<posed<<" max_direction_error="<<maximum<<" baked_error="<<baked_error<<" neutral_control_error="<<neutral_error<<" omitted_control_error="<<omitted_error<<" wrong_role_control_error="<<wrong_role_error<<" decoded_texels="<<interior<<" projected="<<report.projected<<" polls="<<polls<<'\n';
}
}
#include "source-prepared-normal-public.hpp"
int main(int argc,char **argv)try{
 if(argc==4&&std::string_view(argv[1])=="--deformable-paired-bake-uv"){
  std::filesystem::create_directories(argv[3]);
  deformable_paired_bake_uv(argv[2],argv[3]);
  std::cout<<"PASS "<<checks<<" deformable paired Bake UV controls\n";
  return 0;
 }
 if(argc==4&&std::string_view(argv[1])=="--paired-bake-uv"){
  std::filesystem::create_directories(argv[3]);
  paired_bake_uv(argv[2],argv[3]);
  std::cout<<"PASS "<<checks<<" paired Bake UV controls\n";
  return 0;
 }
 if(argc==4&&std::string_view(argv[1])=="--resolved-bake-editing"){
  std::filesystem::create_directories(argv[3]);
  resolved_bake_editing(argv[2],argv[3]);
  std::cout<<"PASS "<<checks<<" resolved Bake editing controls\n";
  return 0;
 }
 if(argc==3&&(std::string_view(argv[1])=="--retained-bake-retopology"||
             std::string_view(argv[1])=="--retained-bake-remesh"||std::string_view(argv[1])=="--retained-bake-remesh-affine")){
  std::filesystem::create_directories(argv[2]);
  const std::string_view mode=argv[1];
  retained_bake_retopology(argv[2],mode.starts_with("--retained-bake-remesh"),mode.ends_with("-affine"));
  std::cout<<"PASS "<<checks<<" retained Bake retopology controls\n";
  return 0;
 }
 if(argc==4&&std::string_view(argv[1])=="--verify-prepared-retopology-ui"){
  verify_prepared_retopology_ui(argv[2],argv[3]);
  return 0;
 }
 if(argc==3&&(std::string_view(argv[1])=="--retopology"||std::string_view(argv[1])=="--prepared-remesh"||
              std::string_view(argv[1])=="--two-sided-remesh")){
  std::filesystem::create_directories(argv[2]);
  const std::string_view mode=argv[1];
  prepared_retopology(argv[2],mode!="--retopology",mode=="--two-sided-remesh");
  std::cout<<"PASS "<<checks<<" prepared retopology controls\n";
  return 0;
 }
 if(argc==3&&std::string_view(argv[1])=="--backfaces"){
  std::filesystem::create_directories(argv[2]);
  backface_case(false,false,argv[2]);
  backface_case(true,false,argv[2]);
  backface_case(false,true,argv[2]);
  std::cout<<"PASS "<<checks<<" prepared back-face controls\n";
  return 0;
 }
 if(argc==3&&std::string_view(argv[1])=="--public-fixtures"){
  prepared_public::emit(argv[2]);
  std::cout<<"PASS "<<prepared_public::checks<<" public prepared-source capsule checks\n";
  return 0;
 }
 if(argc==3&&std::string_view(argv[1])=="--inspect"){
  std::cout<<Scene::load(argv[2]).encode().dump()<<'\n';
  return 0;
 }
 if(argc==6&&std::string_view(argv[1])=="--verify-public"){
  std::cout<<prepared_public::verify(argv[2],argv[3],argv[4],argv[5]).dump()<<'\n';
  return 0;
 }
 if(argc!=2)return 2;
 std::filesystem::create_directories(argv[1]);
 for(bool legacy:{false,true})for(bool posed:{false,true})run_case(legacy,posed,argv[1]);
 std::cout<<"PASS "<<checks<<" prepared source controls\n";
 return 0;
}catch(const std::exception &e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}
