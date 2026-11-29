// SPDX-License-Identifier: GPL-3.0-or-later
#include "dome/normal-preparation.hpp"
#include "normal-key-derivation.hpp"
#include "dome/normal-sampling.hpp"
#include "dome/humanoid-creator.hpp"
#include "dome/scene.hpp"
#include "dome/tangents.hpp"
#include "normal-bake-frames.hpp"
#include "normal-frame-export.hpp"
#include "paint-normal-access.hpp"
#include "source-paint-pairing.hpp"
#include "normal-preparation-cache.hpp"
#include "canonical-normal-owner.hpp"
#include "emission-paint-access.hpp"
#include "native-paint-sampling.hpp"
#include "native-bake-conversion.hpp"
#include "normal-bake-encoding.hpp"
#include "normal-frame-runtime.hpp"
#include "source4-baked.hpp"
#include "source-bake-normal.hpp"
#include <mutex>
#include <numeric>
namespace dome {
namespace {
uint64_t integer(const nlohmann::json &j,uint64_t cap){
  if((!j.is_number_unsigned()&&(!j.is_number_integer()||j.get<int64_t>()<0))||j.get<uint64_t>()>cap)
    throw std::invalid_argument("Normal preparation integer is outside its declared range");
  return j.get<uint64_t>();
}
bool vector_equal(Vec3 a,Vec3 b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
template<class T>struct WeakOwner {
  std::weak_ptr<const T> owner;bool present=false;
  explicit WeakOwner(const std::shared_ptr<const T> &p):owner(p),present(bool(p)){}
  bool matches(const std::shared_ptr<const T> &p)const{
    return present==bool(p)&&(!present||(owner.lock()==p&&!owner.owner_before(p)&&!p.owner_before(owner)));
  }
};
struct InitialProof {
  WeakOwner<PaintedMesh> paint;
  WeakOwner<CreatorAppearance> appearance;
  WeakOwner<DeformationState> deformation;
  WeakOwner<SourceMaterialBindings> material;
  WeakOwner<NormalFrameSet> frames;
  WeakOwner<PaintNormalProjection> initial;
  nlohmann::json receipt;
};
std::mutex proof_mutex;std::deque<InitialProof> proofs;
detail::NormalPreparationCacheStats proof_stats;

bool converts_imported_bake(const ColorPreparationInput &input) {
  const auto *paint=input.paint.get();
  const auto *binding=input.material_bindings.get();
  return paint&&!paint->normal_projection()&&
      detail::prepared_original_bake(paint,binding,input.appearance.get())&&
      (!binding->has_mtoon||binding->material.version()==MToonVersion::V1)&&
      !binding->canonical_attributes&&paint->surface_diagnostics().policy==PaintUvPolicy::Strict;
}

detail::SourceBakeNormalResolver capture_historical_normal_filter(const ColorPreparationInput &input,
    size_t working_bytes,const NormalPreparationOptions &options) {
  using namespace detail;
  SculptObject source;
  source.mesh_active=true;
  source.painted=input.paint->snapshot();
  source.appearance=input.appearance;
  source.deformation=input.deformation;
  source.material_bindings=input.material_bindings;
  const auto legacy=source_bake_normals(source,{},
      {working_bytes,options.cancelled,nullptr,{},SourceBakeNormalPurpose::PortableExport});
  if(!legacy)throw std::invalid_argument("Normal filtering requires the original Bake resolver");
  return legacy;
}

void certify_filtered_bake_normals(const ColorPreparationInput &input,
    const detail::SourceBakeNormalResolver &legacy,const detail::PosedNormalFrames &authored,
    PaintNormalPreparationResult &prepared,uint64_t work,const NormalPreparationOptions &options) {
  using namespace detail;
  const auto resolved=SourceNormalPreparationAccess::resolved(*prepared.paint,options.cancelled);
  std::array<PaintSourceTexture,3> views;
  views[0].image=resolved->pbr;
  views[1].image=resolved->mtoon;
  views[2].image=SourceNormalPreparationAccess::resolved_mtoon_back(*prepared.paint,options.cancelled);
  for(auto &view:views){
    view.wrap_s=view.wrap_t=33071;
    view.min_filter=view.mag_filter=9729;
  }
  const auto &binding=*input.material_bindings;
  const auto charge=[&]{
    if(++work>options.max_samples)
      throw std::length_error("Historical Bake normal filtering exceeds its sampling budget");
    if((work&1023)==0&&options.cancelled&&options.cancelled())
      throw std::runtime_error("Historical Bake normal filtering cancelled");
  };
  std::array<NormalBakeVertex,3> pbr_columns,toon_columns;
  uint32_t previous_face=UINT32_MAX;
  sample_normal_filter_footprints(input.paint->mesh(),input.paint->resolution(),charge,
      [&](uint32_t face,std::array<double,3> bary,std::array<float,2> uv){
    if(face!=previous_face){
      for(size_t k=0;k<3;++k){
        const size_t c=size_t(face)*3+k;
        const auto t=authored.tangents[0][c];
        const Vec3 n=authored.normals[0][c],tangent{t[0],t[1],t[2]};
        pbr_columns[k]=normal_bake_vertex(n,tangent,t[3],NormalVertexBitangent::UnitCross);
        toon_columns[k]=normal_bake_vertex(n,tangent,t[3],NormalVertexBitangent::RawCross);
      }
      previous_face=face;
    }
    const std::array<float,3> weights{float(bary[0]),float(bary[1]),float(bary[2])};
    const auto previous=legacy(face,weights);
    const auto check=[&](size_t role,const NormalBakeBasis &basis,Vec3 desired){
      const auto encoded=sample_source_texture(views[role],uv[0],uv[1],false);
      const Vec3 direction{encoded[0]*2-1,encoded[1]*2-1,encoded[2]*2-1};
      const auto actual=normal_bake_math::unit(basis.t*direction.x+basis.b*direction.y+basis.n*direction.z);
      const auto error=std::atan2(double(length(cross(actual,desired))),double(dot(actual,desired)));
      if(!std::isfinite(error)||error>options.max_angular_error)
        throw std::invalid_argument(std::string("Historical Bake ")+(role?"MToon":"PBR")+
            (role==2?" back-face":" front-face")+" filtered normal exceeds tolerance at triangle "+
            std::to_string(face)+" and UV ("+std::to_string(uv[0])+", "+std::to_string(uv[1])+
            ") with angular error "+std::to_string(error)+" radians");
      prepared.receipt.observed_initial_error=std::max(prepared.receipt.observed_initial_error,error);
    };
    check(0,normal_bake_basis(pbr_columns,bary,NormalFragmentBasis::UnitColumns),previous[0]);
    if(binding.has_mtoon){
      auto toon=normal_bake_basis(toon_columns,bary,NormalFragmentBasis::UnitCross);
      check(1,toon,previous[1]);
      if(views[2].image){
        toon.b=toon.b*-1;toon.n=toon.n*-1;
        check(2,toon,legacy(face,weights,true)[1]);
      }
    }
  });
  prepared.receipt.version=views[2].image?3:2;
}

// Prepared normals blend in tangent space before filtering. For partial
// coverage, recover a detail direction that produces the desired composite
// with the retained intrinsic bytes and the same coverage coefficient.
std::optional<std::array<uint8_t,4>> compensate_normal_detail(
    const detail::NormalBakeBasis &basis,Vec3 desired,const uint8_t *intrinsic,float coverage) {
  using namespace detail;
  const auto target=encode_normal_bake(basis,desired);
  if(!target)return {};
  const Vec3 intrinsic_direction{intrinsic[0]*(2.f/255)-1,
      intrinsic[1]*(2.f/255)-1,intrinsic[2]*(2.f/255)-1};
  const auto base=intrinsic_direction*(1-coverage);
  const double along=dot(base,target->tangent);
  const double root=double(coverage)*coverage-dot(base,base)+along*along;
  if(root<0)return {};
  const double scale=along+std::sqrt(root);
  if(scale<=0)return {};
  const auto detail=(target->tangent*float(scale)-base)/coverage;
  const auto byte=[](float v){return uint8_t(std::lround(std::clamp((v+1)*127.5f,0.f,255.f)));};
  return std::array<uint8_t,4>{byte(detail.x),byte(detail.y),byte(detail.z),255};
}

PaintNormalPreparationResult prepare_normal_planes(const ColorPreparationInput &input,
    const NormalFrameSet &target,const NormalPreparationOptions &options,unsigned version) {
  using namespace detail;
  const auto &paint=*input.paint;
  const auto *binding=input.material_bindings.get();
  if(!converts_imported_bake(input))return SourceNormalPreparationAccess::prepare(paint,binding,options);
  const bool certify_filter=version>=2;
  const bool two_sided=version>=3&&binding->has_mtoon;

  const auto stop=[&]{if(options.cancelled&&options.cancelled())
    throw std::runtime_error("Historical normal conversion cancelled");};
  const auto &rest=paint.mesh();
  const auto &event=*paint.baked();
  const auto padding=EmissionExportAccess::writable_padding(paint);
  const size_t pixels=padding.size(),corners=rest.indices.size();
  const bool convert_intrinsic=certify_filter&&paint.source_maps()&&paint.source_maps()->normal.image;
  const size_t scratch=event.storage_bytes()+pixels*(certify_filter?12:4)+
      (convert_intrinsic?pixels*4:0)+(two_sided?pixels*8:0)+corners*192+rest.positions.size()*96;
  if(scratch>=options.max_working_bytes||pixels>=options.max_samples)
    throw std::length_error("Historical normal conversion exceeds its working budget");
  auto reduced=options;
  reduced.max_working_bytes-=scratch;
  reduced.max_samples-=pixels;
  auto before=paint.snapshot();
  before->clear_bake();
  auto prepared=SourceNormalPreparationAccess::prepare(*before,binding,reduced);
  stop();

  NormalFrameLayout layout;
  layout.vertices=rest.indices;
  layout.corners.resize(corners);
  std::iota(layout.corners.begin(),layout.corners.end(),0u);
  const auto *deformation=input.deformation.get();
  const auto authored=normal_frame_preview(target,layout,deformation,options.cancelled,1u);
  auto legacy=binding->normal_frames->canonical
      ?normal_frame_preview(*binding->normal_frames,layout,deformation,options.cancelled,4u)
      :PosedNormalFrames{};
  if(legacy.tangents[2].empty()){
    const auto posed=deformation?native_paint_pose(rest,*deformation,binding,{},options.cancelled):rest;
    legacy.tangents[2]=tangent_corners(posed,options.cancelled);
    legacy.normals[2].reserve(corners);
    for(size_t c=0;c<corners;++c){
      if((c&1023)==0)stop();
      legacy.normals[2].push_back(posed.normals[rest.indices[c]]);
    }
  }

  auto converted=event;
  if(converted.maps.mtoon_normal.rgba.empty())converted.maps.mtoon_normal=event.maps.normal;
  converted.normal_interpretation=BakedNormalInterpretation::PreparedAttributes;
  const auto &legacy_toon=event.maps.mtoon_normal.rgba.empty()?event.maps.normal:event.maps.mtoon_normal;
  auto back_normals=two_sided?std::make_shared<Image>(legacy_toon):nullptr;
  converted.maps.mtoon_back_normal=back_normals;
  const std::array source{&event.maps.normal,&legacy_toon};
  const std::array destination{&converted.maps.normal,&converted.maps.mtoon_normal};
  const auto history=certify_filter?capture_historical_normal_filter(input,reduced.max_working_bytes,options)
      :SourceBakeNormalResolver{};
  const auto &projection=*prepared.paint->normal_projection();
  auto pbr_intrinsic=convert_intrinsic?std::make_shared<Image>(*projection.pbr):nullptr;
  const std::array intrinsic{convert_intrinsic?pbr_intrinsic.get():projection.pbr.get(),projection.mtoon.get()};
  std::array<NormalBakeVertex,3> old_columns,pbr_columns,toon_columns;
  uint32_t prior_face=UINT32_MAX;
  size_t samples=0;
  for(size_t at=0;at<pixels;++at){
    if((at&1023)==0)stop();
    if(padding[at]!=int32_t(at)||(!convert_intrinsic&&!event.coverage[at]))continue;
    const auto [face,weights]=EmissionExportAccess::writable_sample(paint,at);
    if(face!=prior_face){
      for(size_t k=0;k<3;++k){
        const size_t c=size_t(face)*3+k;
        const auto old=legacy.tangents[2].at(c),next=authored.tangents[0].at(c);
        old_columns[k]=normal_bake_vertex(legacy.normals[2].at(c),{old[0],old[1],old[2]},old[3],NormalVertexBitangent::RawCross);
        pbr_columns[k]=normal_bake_vertex(authored.normals[0].at(c),{next[0],next[1],next[2]},next[3],NormalVertexBitangent::UnitCross);
        toon_columns[k]=normal_bake_vertex(authored.normals[0].at(c),{next[0],next[1],next[2]},next[3],NormalVertexBitangent::RawCross);
      }
      prior_face=face;
    }
    const std::array<double,3> bary{weights[0],weights[1],weights[2]};
    const auto old=normal_bake_basis(old_columns,bary,NormalFragmentBasis::RawColumns);
    const auto pbr=normal_bake_basis(pbr_columns,bary,NormalFragmentBasis::UnitColumns);
    const auto toon=binding->has_mtoon?normal_bake_basis(toon_columns,bary,NormalFragmentBasis::UnitCross):pbr;
    const std::array bases{pbr,toon};
    if(convert_intrinsic){
      const auto encoded=encode_normal_bake(pbr,history.intrinsic_pbr(face,weights));
      if(!encoded||encoded->quantized_angle_radians>options.max_angular_error)
        throw std::invalid_argument("Historical intrinsic PBR normal exceeds the posed texel tolerance");
      prepared.receipt.observed_initial_error=std::max(prepared.receipt.observed_initial_error,encoded->quantized_angle_radians);
      std::copy_n(encoded->rgba.begin(),4,pbr_intrinsic->rgba.begin()+at*4);
    }
    if(!event.coverage[at])continue;
    const bool partial=history&&event.coverage[at]<255;
    const auto original=partial?history(face,weights):std::array<Vec3,2>{};
    for(size_t role=0;role<source.size();++role){
      const auto *from=source[role]->rgba.data()+at*4;
      const auto direction=normal_bake_evaluate(old,{from[0],from[1],from[2],from[3]});
      const auto encoded=encode_normal_bake(bases[role],direction);
      if(!encoded||encoded->quantized_angle_radians>options.max_angular_error)
        throw std::invalid_argument("Historical Bake normal exceeds the posed texel conditioning or quantization tolerance");
      prepared.receipt.observed_initial_error=std::max(prepared.receipt.observed_initial_error,encoded->quantized_angle_radians);
      const auto adjusted=partial?compensate_normal_detail(bases[role],original[role],
          intrinsic[role]->rgba.data()+at*4,event.coverage[at]/255.f):std::nullopt;
      const auto &pixel=adjusted?*adjusted:encoded->rgba;
      std::copy_n(pixel.begin(),3,destination[role]->rgba.begin()+at*4);
    }
    if(back_normals){
      auto output=toon;
      output.b=output.b*-1;output.n=output.n*-1;
      auto historical=old;
      historical.b=historical.b*-1;historical.n=historical.n*-1;
      const auto *from=legacy_toon.rgba.data()+at*4;
      const auto direction=normal_bake_evaluate(historical,{from[0],from[1],from[2],from[3]});
      const auto encoded=encode_normal_bake(output,direction);
      if(!encoded||encoded->quantized_angle_radians>options.max_angular_error)
        throw std::invalid_argument("Historical MToon back-face normal exceeds the posed texel tolerance");
      prepared.receipt.observed_initial_error=std::max(prepared.receipt.observed_initial_error,encoded->quantized_angle_radians);
      const auto adjusted=partial?compensate_normal_detail(output,history(face,weights,true)[1],
          intrinsic[1]->rgba.data()+at*4,event.coverage[at]/255.f):std::nullopt;
      const auto &pixel=adjusted?*adjusted:encoded->rgba;
      std::copy_n(pixel.begin(),3,back_normals->rgba.begin()+at*4);
    }
    ++samples;
  }
  if(!samples)throw std::invalid_argument("Historical Bake has no covered normals on its writable atlas");
  for(size_t at=0;at<pixels;++at){
    if((at&1023)==0)stop();
    const auto owner=padding[at];
    if(owner<0||size_t(owner)==at)continue;
    if(convert_intrinsic)
      std::copy_n(pbr_intrinsic->rgba.data()+size_t(owner)*4,4,pbr_intrinsic->rgba.data()+at*4);
    if(event.coverage[size_t(owner)])
      for(auto *image:destination)
        std::copy_n(image->rgba.data()+size_t(owner)*4,3,image->rgba.data()+at*4);
    if(back_normals&&event.coverage[size_t(owner)])
      std::copy_n(back_normals->rgba.data()+size_t(owner)*4,3,back_normals->rgba.data()+at*4);
  }
  if(convert_intrinsic)SourceNormalPreparationAccess::replace_initial_pbr(*prepared.paint,std::move(pbr_intrinsic));
  // The strict writable grid associates padded cells with their surface
  // owners. Preserve coverage and all material roles exactly.
  install_native_bake(*prepared.paint,std::move(converted),BakedNormalWrite::Replace,options.cancelled);
  if(certify_filter)
    certify_filtered_bake_normals(input,history,authored,prepared,2*pixels,options);
  return prepared;
}
}
detail::NormalPreparationCacheStats detail::normal_preparation_cache_stats(){std::lock_guard lock(proof_mutex);return proof_stats;}
void NormalPreparationReceipt::validate() const {
  if(version<1||version>3||(version==3&&mtoon!=PreparedMToonNormalEvaluation::MToon1)||
     resolution<64||resolution>2048||(resolution&(resolution-1))||
     pbr!=PreparedPbrNormalEvaluation::SampleRenderer2026||size_t(mtoon)>2||
     !std::isfinite(accepted_angular_error)||accepted_angular_error<0||accepted_angular_error>.25||
     !std::isfinite(observed_initial_error)||observed_initial_error<0||observed_initial_error>accepted_angular_error||
     !sampled_texels||sampled_texels>size_t(resolution)*resolution)
    throw std::invalid_argument("Invalid normal preparation interpretation/quality receipt");
}
nlohmann::json NormalPreparationReceipt::encode() const {
  validate();return {{"version",version},{"resolution",resolution},{"pbr",int(pbr)},{"mtoon",int(mtoon)},
    {"authored_native_normals",authored_native_normals},{"authored_native_tangents",authored_native_tangents},
    {"accepted_angular_error",accepted_angular_error},{"observed_initial_error",observed_initial_error},{"sampled_texels",sampled_texels}};
}
NormalPreparationReceipt NormalPreparationReceipt::decode(const nlohmann::json &j){
  if(!j.is_object()||j.size()!=9)throw std::invalid_argument("Unsupported normal preparation receipt");
  NormalPreparationReceipt out;out.version=uint32_t(integer(j.at("version"),3));out.resolution=uint32_t(integer(j.at("resolution"),2048));out.pbr=PreparedPbrNormalEvaluation(integer(j.at("pbr"),1));out.mtoon=PreparedMToonNormalEvaluation(integer(j.at("mtoon"),2));
  out.authored_native_normals=j.at("authored_native_normals").get<bool>();out.authored_native_tangents=j.at("authored_native_tangents").get<bool>();
  out.accepted_angular_error=j.at("accepted_angular_error").get<double>();out.observed_initial_error=j.at("observed_initial_error").get<double>();out.sampled_texels=integer(j.at("sampled_texels"),4'194'304);out.validate();return out;
}
nlohmann::json encode_normal_projection(const PaintNormalProjection &p,PaintImageArchive &images){
  if(p.version!=1)throw std::invalid_argument("Retained normal projection requires an owning sampling archive context");
  if(!p.pbr)throw std::invalid_argument("Missing prepared PBR normal plane");
  p.validate(p.pbr->width);
  return {{"version",1},{"pbr",images.add(p.pbr)},{"mtoon",images.add(p.mtoon)}};
}
std::shared_ptr<const PaintNormalProjection> decode_normal_projection(const nlohmann::json &j,const PaintImageArchive &images){
  if(!j.is_object()||j.size()!=3||integer(j.at("version"),1)!=1)throw std::invalid_argument("Unsupported prepared normal projection");
  auto out=std::make_shared<PaintNormalProjection>();out->pbr=images.at(uint32_t(integer(j.at("pbr"),UINT32_MAX)));out->mtoon=images.at(uint32_t(integer(j.at("mtoon"),UINT32_MAX)));out->validate(out->pbr->width);return out;
}
nlohmann::json encode_normal_projection(const PaintNormalProjection &p,
    PaintImageArchive &images,NormalSamplingArchive *domains){
  if(p.version==1)return encode_normal_projection(p,images);
  if(!domains||!p.pbr)throw std::invalid_argument("Retained normal projection requires an owning sampling archive context");
  p.validate(p.pbr->width);
  const auto domain=domains->add(p.sampling_domain);
  return {{"version",2},{"pbr",images.add(p.pbr)},{"mtoon",images.add(p.mtoon)},{"domain",domain}};
}
std::shared_ptr<const PaintNormalProjection> decode_normal_projection(const nlohmann::json &j,
    const PaintImageArchive &images,const NormalSamplingArchive *domains){
  if(j.is_object()&&j.contains("version")&&integer(j.at("version"),2)==1)
    return decode_normal_projection(j,images);
  if(!domains||!j.is_object()||j.size()!=4||integer(j.at("version"),2)!=2)
    throw std::invalid_argument("Retained normal projection requires a complete owning sampling archive context");
  auto out=std::make_shared<PaintNormalProjection>();out->version=2;
  out->pbr=images.at(integer(j.at("pbr"),UINT32_MAX));
  out->mtoon=images.at(integer(j.at("mtoon"),UINT32_MAX));
  out->sampling_domain=domains->at(integer(j.at("domain"),UINT32_MAX));
  out->validate(out->pbr->width);return out;
}
void SourceNormalPreparation::validate(bool deep) const {
  receipt.validate();
  if(!projection||!initial_projection||!target_frames||!original_paint||original_paint->in_stroke()||original_paint->normal_projection())
    throw std::invalid_argument("Normal preparation requires immutable unprepared original authority");
  if(original_paint->surface_diagnostics().policy==PaintUvPolicy::PolygonAuthored)
    throw std::invalid_argument("Normal preparation original paint requires its own strict conversion, not an inferred polygon witness");
  if(original_material&&original_material->normal_preparation)
    throw std::invalid_argument("Normal preparation cannot recursively retain another normal interpretation");
  if(original_material)original_material->validate(deep);
  detail::source_paint_pairing(original_paint.get(),original_material.get(),original_appearance.get(),deep);
  if(original_paint->resolution()!=receipt.resolution)throw std::invalid_argument("Normal preparation original resolution differs");
  const ColorPreparationInput source{original_paint,original_appearance,original_material,original_deformation,{},{}};
  if(receipt.version>=2&&!converts_imported_bake(source))
    throw std::invalid_argument("Filtered normal preparation requires a supported historical Bake");
  if(original_paint->baked()&&!original_paint->baked()->maps.normal.rgba.empty()&&!canonical_conversion&&
     !converts_imported_bake(source))
    throw std::invalid_argument("Historical normal payload cannot be silently reinterpreted");
  if(canonical_conversion){
    const auto &c=*canonical_conversion;
    auto own=[](const auto &a,const auto &b){return a==b&&!a.owner_before(b)&&!b.owner_before(a);};
    if(!c.valid_owner(canonical_conversion)||original_appearance||!own(original_paint,c.before_paint())||
        !own(original_material,c.before_material())||!own(original_deformation,c.before_deformation())||
        receipt.encode()!=c.receipt().encode()||!detail::normal_projection_identity(*initial_projection,*c.projection())||
        (!key_derivation&&!own(target_frames,c.frames())))
      throw std::invalid_argument("Explicit canonical conversion lost its actual source/frame/normal lease");
    c.validate(deep);
  }
  projection->validate(receipt.resolution,deep);initial_projection->validate(receipt.resolution,deep);target_frames->validate(false);
  if(initial_projection->version!=1 || (sampling_domain?projection->version!=2:projection->version!=1) || (sampling_domain&&uv_reprojection))
    throw std::invalid_argument("Retained normal sampling requires its complete owning domain replay");
  bool derived_key=false;
  if(key_derivation){
    if(!key_derivation->valid_owner(key_derivation))throw std::invalid_argument("Prepared key derivation has no genuine owning node lease");
    key_derivation->validate(deep);
    if(target_frames!=key_derivation->frames()||target_frames.owner_before(key_derivation->frames())||key_derivation->frames().owner_before(target_frames)||target_frames->position_domain!=key_derivation->position_domain()||target_frames->position_domain.owner_before(key_derivation->position_domain())||key_derivation->position_domain().owner_before(target_frames->position_domain))throw std::invalid_argument("Prepared normal key frames differ from their own derived POSITION authority");
    derived_key=detail::key_recipe_sampling_matches(*this,*key_derivation->before_material()->normal_preparation);
  }
  if(derived_key){
    // The genuinely replayed key derivation changes attributes only. Exact
    // original planes/receipt/sampling owners were checked independently above.
  }else if(sampling_domain){
    sampling_domain->validate(deep);const auto &before=*sampling_domain->before_material->normal_preparation;
    if(!detail::normal_projection_identity(*projection,*sampling_domain->projection)||target_frames!=before.target_frames||key_derivation!=before.key_derivation||
       original_paint!=before.original_paint||original_appearance!=before.original_appearance||
       original_deformation!=before.original_deformation||original_material!=before.original_material||
       receipt.encode()!=before.receipt.encode()||!detail::normal_projection_identity(*initial_projection,*before.initial_projection))
      throw std::invalid_argument("Retained normal interpretation changed its original frame or source authority");
  }else if(uv_reprojection){
    uv_reprojection->validate(deep);const auto &before=*uv_reprojection->before_material->normal_preparation;
    if(!detail::normal_projection_identity(*projection,*uv_reprojection->projection)||target_frames!=before.target_frames||key_derivation!=before.key_derivation||original_paint!=before.original_paint||original_appearance!=before.original_appearance||original_deformation!=before.original_deformation||original_material!=before.original_material||receipt.encode()!=before.receipt.encode()||!detail::normal_projection_identity(*initial_projection,*before.initial_projection))
      throw std::invalid_argument("Normal UV interpretation changed original planes, attributes or owning source authority");
  }else if(!detail::normal_projection_identity(*projection,*initial_projection))
    throw std::invalid_argument("Derived prepared-normal UV planes require explicit source-aware reprojection authority");
  if(!target_frames->pbr||target_frames->pbr->tangents.empty()||target_frames->canonical||
     (receipt.mtoon!=PreparedMToonNormalEvaluation::Absent&&target_frames->mtoon!=target_frames->pbr))
    throw std::invalid_argument("Prepared normal target has no explicit compatible complete attribute model");
  if(original_appearance&&original_appearance->source_vertices.size()!=original_paint->mesh().positions.size())throw std::invalid_argument("Normal preparation original appearance remap differs");
  if(!deep||key_derivation||canonical_conversion)return;
  const auto receipt_data=receipt.encode();
  {
    std::lock_guard lock(proof_mutex);
    for(const auto &proof:proofs)if(proof.paint.matches(original_paint)&&proof.appearance.matches(original_appearance)&&proof.deformation.matches(original_deformation)&&proof.material.matches(original_material)&&proof.frames.matches(target_frames)&&proof.initial.matches(initial_projection)&&proof.receipt==receipt_data){++proof_stats.hits;return;}
  }
  if(original_material&&original_material->has_mtoon){const auto &b=*original_material;
    if((!b.normal_frames&&b.material.parameters.normal_enabled&&b.roles[size_t(MToonSlot::Normal)].image)||
       (b.normal_frames&&(!b.normal_frames->pbr||!b.normal_frames->mtoon||!detail::normal_frame_attribute_equal(*b.normal_frames->pbr,*b.normal_frames->mtoon,true))))
      throw std::invalid_argument("Retained normal conversion has no qualified shared PBR/MToon source attribute model");
  }
  if(original_deformation)original_deformation->validate(original_paint->mesh());
  detail::NormalBakeFrameOptions frame_options;
  auto expected=detail::normal_bake_frame_candidate(original_paint->mesh(),original_deformation.get(),original_material.get(),frame_options);
  NormalFrameArchive a,b;a.add(expected.frames);b.add(target_frames);
  if(a.encode()!=b.encode()||expected.authored_native_normals!=receipt.authored_native_normals||expected.authored_native_tangents!=receipt.authored_native_tangents)
    throw std::invalid_argument("Prepared normal target attributes differ from their retained native key authority");
  NormalPreparationOptions options;options.max_angular_error=receipt.accepted_angular_error;
  auto initial=prepare_normal_planes(source,*expected.frames,options,receipt.version);
  const auto &actual=*initial.paint->normal_projection();
  if(initial.receipt.version!=receipt.version||actual.pbr->rgba!=initial_projection->pbr->rgba||actual.mtoon->rgba!=initial_projection->mtoon->rgba||
     initial.receipt.observed_initial_error!=receipt.observed_initial_error||initial.receipt.sampled_texels!=receipt.sampled_texels||initial.receipt.mtoon!=receipt.mtoon)
    throw std::invalid_argument("Initial normal planes/receipt differ from retained original samples");
  // This is a weak immutable-owner cache, not a mesh/pixel hash. Pose/stereo
  // validation reuses proven original inputs instead of rerasterizing pixels.
  try {std::lock_guard lock(proof_mutex);++proof_stats.builds;
    if(proofs.size()>=64)proofs.pop_front();
    proofs.push_back({WeakOwner(original_paint),WeakOwner(original_appearance),WeakOwner(original_deformation),WeakOwner(original_material),WeakOwner(target_frames),WeakOwner(initial_projection),receipt_data});
  }catch(const std::bad_alloc&){/* Best-effort cache failure cannot fail a proven detached conversion. */}
}
void SourceNormalPreparation::validate_current(const Mesh &mesh,const CreatorAppearance *appearance,
    const std::function<bool()> &cancelled) const {
  if(sampling_domain){sampling_domain->validate_current(mesh,appearance,cancelled);return;}
  if(uv_reprojection){uv_reprojection->validate_current(mesh,appearance,cancelled);return;}
  const auto &original=original_paint->mesh();mesh.validate();
  if(mesh.indices.size()!=original.indices.size())throw std::invalid_argument("Prepared normal corner authority changed");
  if(bool(appearance)!=bool(original_appearance))throw std::invalid_argument("Prepared normal appearance authority changed");
  if(appearance&&(appearance->asset!=original_appearance->asset||appearance->source_mesh!=original_appearance->source_mesh||appearance->source_primitive!=original_appearance->source_primitive||appearance->source_vertices.size()!=mesh.positions.size()))
    throw std::invalid_argument("Prepared normal original primitive authority changed");
  for(size_t c=0;c<mesh.indices.size();++c){if((c&1023)==0&&cancelled&&cancelled())throw std::runtime_error("Normal preparation authority validation cancelled");
    const auto a=mesh.indices[c],b=original.indices[c];
    if(!vector_equal(mesh.positions[a],original.positions[b])||(appearance&&appearance->source_vertices[a]!=original_appearance->source_vertices[b]))
      throw std::invalid_argument("Prepared normal native rest/source corner identity changed");
    if(mesh.uv[a]!=original.uv[b])
      throw std::invalid_argument("Prepared normal sampling UV changed without explicit source-aware reprojection authority");
  }
}
NormalPreparationResult prepare_source_normals(const ColorPreparationInput &input,const NormalPreparationOptions &options){
  auto check=[&]{if(options.cancelled&&options.cancelled())throw std::runtime_error("Normal preparation cancelled");};check();
  if(!std::isfinite(options.max_angular_error)||options.max_angular_error<0||options.max_angular_error>.25||!options.max_samples||options.max_samples>64'000'000||!options.max_working_bytes||options.max_working_bytes>512*1024*1024)
    throw std::invalid_argument("Invalid explicit normal preparation quality/resource policy");
  if(!input.paint||input.paint->in_stroke())throw std::invalid_argument("Normal preparation requires a finished immutable paint input");
  if(input.material_bindings)input.material_bindings->validate();
  if(input.paint->normal_projection()){
    if(!input.material_bindings||!input.material_bindings->normal_preparation)throw std::invalid_argument("Prepared normal planes lost their owning recipe");
    input.material_bindings->normal_preparation->validate_current(input.paint->mesh(),input.appearance.get(),options.cancelled);
    return {input.paint->snapshot(),input.material_bindings,false};
  }
  if(input.appearance&&(!input.material_bindings||!input.material_bindings->normal_frames))
    throw std::invalid_argument("Imported normal preparation requires retained source attribute identities");
  if(input.paint->source_maps()&&input.paint->source_maps()->normal.image&&(!input.material_bindings||!input.material_bindings->normal_frames||!input.material_bindings->normal_frames->pbr||input.material_bindings->normal_frames->pbr->tangents.empty()))
    throw std::invalid_argument("Original normal mapped material needs a proven explicit source frame before preparation");
  if(input.material_bindings&&input.material_bindings->has_mtoon){const auto &b=*input.material_bindings;
    if(!b.normal_frames&&b.material.parameters.normal_enabled&&b.roles[size_t(MToonSlot::Normal)].image)
      throw std::invalid_argument("Original MToon normal map requires retained source attributes before preparation");
    if(b.normal_frames&&(!b.normal_frames->pbr||!b.normal_frames->mtoon||!detail::normal_frame_attribute_equal(*b.normal_frames->pbr,*b.normal_frames->mtoon,true,options.cancelled)))
      throw std::invalid_argument("Different original PBR/MToon attributes require pose-qualified explicit conversion before sharing a standard normal target");
  }
  detail::NormalBakeFrameOptions frame_options;frame_options.cancelled=options.cancelled;
  auto candidate=detail::normal_bake_frame_candidate(input.paint->mesh(),input.deformation.get(),input.material_bindings.get(),frame_options);
  auto prepared=prepare_normal_planes(input,*candidate.frames,options,3);
  prepared.receipt.authored_native_normals=candidate.authored_native_normals;prepared.receipt.authored_native_tangents=candidate.authored_native_tangents;
  auto recipe=std::make_shared<SourceNormalPreparation>();recipe->receipt=prepared.receipt;recipe->projection=recipe->initial_projection=prepared.paint->normal_projection();recipe->target_frames=candidate.frames;
  recipe->original_paint=input.paint->snapshot();recipe->original_appearance=input.appearance;recipe->original_deformation=input.deformation;recipe->original_material=input.material_bindings;
  auto binding=input.material_bindings?std::make_shared<SourceMaterialBindings>(*input.material_bindings):std::make_shared<SourceMaterialBindings>();
  if(!input.material_bindings)binding->has_mtoon=false;
  if(!binding->uv_origin){auto origin=std::make_shared<SourceUvOrigin>();origin->paint=recipe->original_paint;origin->appearance=input.appearance;origin->deformation=input.deformation;binding->uv_origin=std::move(origin);}
  binding->normal_frame=SourceMaterialNormalFrame::OriginalAttributes;binding->normal_frames=std::move(candidate.frames);binding->normal_preparation=std::move(recipe);
  if(binding->has_mtoon){auto &normal=binding->material.textures[size_t(MToonSlot::Normal)];normal.index=std::max(0,normal.index);normal.texcoord=0;normal.transform_texcoord=-1;normal.offset={};normal.scale={1,1};normal.rotation=0;
    binding->material.parameters.normal_enabled=true;binding->material.parameters.normal_scale=1;
    auto &role=binding->roles[size_t(MToonSlot::Normal)];role={};role.image=prepared.paint->normal_projection()->mtoon;role.wrap_s=role.wrap_t=33071;role.min_filter=role.mag_filter=9729;
  }
  binding->validate();check();return {std::move(prepared.paint),std::move(binding),true};
}
} // namespace dome
