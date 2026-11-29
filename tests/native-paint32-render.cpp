// SPDX-License-Identifier: GPL-3.0-or-later
#define DOME_NORMAL_COLOR_RENDER_NO_MAIN
#include "normal-color-uv-render.cpp"
#undef DOME_NORMAL_COLOR_RENDER_NO_MAIN
#include "native-paint-sampling.hpp"
#include "dome/scene-file.hpp"
#include "native-paint32-fixture.hpp"
#include <cstdlib>

#ifndef DOME_NATIVE_PAINT32_RENDER_NO_MAIN
namespace {
int retained_paired_render(const std::filesystem::path &original,const std::filesystem::path &edited){
 NativeGraphics graphics;
 const std::string device=reinterpret_cast<const char*>(glGetString(GL_RENDERER));
 const auto *expected=std::getenv("DOME_TEST_GL_RENDERER");
 std::cout<<"GPU "<<device<<'\n';
 check(device.find("llvmpipe")==std::string::npos&&device.find("softpipe")==std::string::npos&&
       (!expected||device.find(expected)!=std::string::npos),"Paired UV render uses the requested GPU");
 const auto before=Scene::load(original);
 const auto after=Scene::load(edited);
 check(before.active().painted->mesh().uv!=after.active().painted->mesh().uv&&
       detail::retains_mtoon_sampling(after.active().material_bindings.get()),
       "The fixture has a genuinely changed authored layout and retained MToon sampling");
 Fbo fbo;
 SurfaceRenderer renderer;
 std::array<std::vector<uint8_t>,2> baked_baselines;
 for(bool baked:{true,false}){
  auto a=before.snapshot(),b=after.snapshot();
  if(!baked){
   a.active().painted->clear_bake();
   b.active().painted->clear_bake();
  }
  Document source,current;
  source.replace(std::move(a));current.replace(std::move(b));
  for(bool pbr:{false,true}){
   source.shading(pbr);current.shading(pbr);settled(source);settled(current);
   fbo.bind();const auto baseline=draw(renderer,source.frame().surface);
   fbo.bind();const auto result=draw(renderer,current.frame().surface);
   if(baked)baked_baselines[pbr]=baseline;
   else check(delta(baseline,baked_baselines[pbr])>4,"Clear Bake visibly restores the intrinsic material");
   size_t covered=0;
   for(size_t at=3;at<baseline.size();at+=4)covered+=baseline[at]!=0;
   std::cout<<"PAIRED_UV_PIXELS baked="<<baked<<" pbr="<<pbr
            <<" covered="<<covered<<" max_delta="<<delta(baseline,result)<<'\n';
   check(covered>100&&baseline==result,"Changing the authored atlas leaves the actual posed material pixels exact");
  }
 }
 std::cout<<"PASS "<<checks<<" retained paired UV pixel controls\n";
 return 0;
}
}

int main(int argc,char **argv)try{
 if(argc==4&&std::string_view(argv[1])=="--retained-paired")
  return retained_paired_render(argv[2],argv[3]);
 if(argc<2)return 2;const std::filesystem::path out=argv[1];std::filesystem::create_directories(out);NativeGraphics graphics;const std::string device=reinterpret_cast<const char*>(glGetString(GL_RENDERER));std::cout<<"GPU "<<device<<std::endl;const bool actual=device.find("Intel")!=std::string::npos&&device.find("Arc")!=std::string::npos&&device.find("A770")!=std::string::npos&&device.find("llvmpipe")==std::string::npos&&device.find("softpipe")==std::string::npos;check(argc<3||std::string_view(argv[2])!="--hardware"||actual,"Native32 strict device identity is actual Intel Arc A770");Fbo fbo;SurfaceRenderer renderer;unsigned number=0;
 for(auto alpha:{Material::AlphaMode::Opaque,Material::AlphaMode::Mask,Material::AlphaMode::Blend}){
  auto source=native_grid(alpha);const auto original=source.encode();auto changed=native_split(source);Document before,after;before.replace(source);after.replace(changed);before.shading(false);after.shading(false);settled(before);settled(after);fbo.bind();auto baseline=draw(renderer,before.frame().surface);fbo.bind();auto current=draw(renderer,after.frame().surface);joint::capture(out/(std::to_string(number)+"-before.png"),baseline);joint::capture(out/(std::to_string(number)+"-current.png"),current);std::cout<<"NATIVE32_PIXELS alpha="<<int(alpha)<<" max="<<delta(baseline,current)<<std::endl;check(current==baseline,"Source4/current6 native RGBA/F32/mask/alpha pixels are exactly unchanged");std::set<std::array<uint8_t,4>> values;size_t covered=0;for(size_t p=0;p<baseline.size();p+=4)if(baseline[p+3]){++covered;values.insert({baseline[p],baseline[p+1],baseline[p+2],baseline[p+3]});}check(covered>1000&&values.size()>8,"Unchanged native pixel oracle has substantial varying visible coverage");
  const auto textures=renderer.texture_stats();const auto buffers=renderer.buffer_stats();fbo.bind();check(draw(renderer,after.frame().surface)==current,"Actual second native eye has exact pixels");check(renderer.texture_stats().uploads==textures.uploads&&renderer.texture_stats().pack_builds==textures.pack_builds&&renderer.buffer_stats().geometry_uploads==buffers.geometry_uploads,"Actual second native eye reuses geometry and physical/paint packets");
  auto wrong_json=original;for(auto &o:wrong_json["objects"])if(o["id"]==source.active().id){auto &paint=o["painted"];auto &payload=paint.contains("payload")?paint["payload"]:paint;payload["mesh"]=PaintedMesh(changed.active().painted->mesh(),64).encode()["mesh"];}
  Document wrong;wrong.replace(Scene::decode(wrong_json));wrong.shading(false);settled(wrong);fbo.bind();auto wrong_pixels=draw(renderer,wrong.frame().surface);joint::capture(out/(std::to_string(number)+"-wrong-current-UV.png"),wrong_pixels);check(delta(current,wrong_pixels)>4,"Wrong authored-UV sampling is independently pixel-sensitive");
  after.begin_uv();check(after.wait_uv()&&after.frame().state->uv->paint_sampling_required,"Repeated actual native UV requires its own retained basis");after.edit_uv(UvAction::Pick,.5f,.5f);after.edit_uv(UvAction::Scale,.8f);check(after.wait_uv()&&after.frame().state->uv->valid,"Repeated current6 UV draft is genuinely valid");after.end_uv(true);settled(after);check(after.copy_scene().active().material_bindings->native_paint_sampling->history_depth()==2,"Actual repeated UV creates genuine owning native history");fbo.bind();check(draw(renderer,after.frame().surface)==baseline,"Actual repeated native UV preserves original float/RGBA pixels exactly");
  const auto file=out/(std::to_string(number)+".dsculpt");after.save_async(file).get();const auto saved=after.copy_scene().encode();Document reopen;reopen.replace(Scene::load(file));reopen.shading(false);settled(reopen);check(reopen.copy_scene().encode()==saved,"Actual native32 Save/reopen preserves complete owning graph");fbo.bind();check(draw(renderer,reopen.frame().surface)==baseline,"Restarted native32 pixels remain exact");reopen.begin_uv();check(reopen.wait_uv()&&reopen.frame().state->uv->can_restore_paint_source,"Actual source Restore remains available after pixel restart");reopen.edit_uv(UvAction::RestorePaintSource);settled(reopen);check(reopen.copy_scene().encode()==original,"Actual native source Restore returns every original float/material/source byte");fbo.bind();check(draw(renderer,reopen.frame().surface)==baseline,"Actual native source Restore returns exact original pixels");++number;
 }
 std::cout<<"PASS "<<checks<<" native32 source/current/repeat/restart/Restore pixel controls\n";return 0;
}catch(const std::exception &e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}

#endif
