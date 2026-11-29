// SPDX-License-Identifier: GPL-3.0-or-later

#include <sycl/sycl.hpp>
#include "emission-raster-upload.hpp"

namespace dome::detail::emission_raster {
void launch_bake(sycl::queue &,DeviceInput,size_t,size_t,uint32_t *);
void launch_bake_uv_filter(sycl::queue &,Bake,const EmissionRasterDevice::BakeUvSample *,size_t,uint32_t *);
void launch_bake_uv_maps(sycl::queue &,BakeUvMaps,Bake,BakeUvRequests,size_t,
                         EmissionRasterDevice::BakeUvMapsPixel *,uint32_t *);
void launch_retopo_bake(sycl::queue &,BakeUvMaps,Bake,BakeUvRequests,
    const EmissionRasterDevice::RetopoBakeTexel *,RetopoBakeFormat,size_t,EmissionRasterDevice::RetopoBakePixel *);
void launch_resident_uv_layer(sycl::queue &,UvLayer,BakeUvGeometry,const EmissionRasterDevice::BakeUvPoint *,
                              size_t,paint_grid::Pixel *);
void launch_typed(sycl::queue &,DeviceInput,size_t,size_t,uint32_t *);
void launch_finite(sycl::queue &,DeviceInput,FiniteGrid,size_t,size_t,uint32_t *);
void launch_mapped(sycl::queue &,DeviceInput,FiniteGrid,MappedSourceImage,
    const EmissionRasterDevice::MappedSample *,size_t,uint32_t *);
void launch_mapped_field(sycl::queue &,DeviceInput,MappedSourceImage,
    const EmissionRasterDevice::MappedSample *,size_t,uint32_t *);
void launch_bake_radiance(sycl::queue &,DeviceInput,MappedSourceImage,
    const EmissionRasterDevice::BakeRadianceSample *,size_t,uint32_t *,bool);
void launch_bake_radiance_summary(sycl::queue &,const uint32_t *,size_t,BakeRadianceSummary *);
void launch_material_sources(sycl::queue &,MappedSourceImage,const paint_compute::Quantization *,
    const SourceUvSampler::Coordinate *,size_t,uint32_t *);
void launch_material(sycl::queue &,DeviceInput,MaterialView,FiniteGrid,MaterialSources,
    const uint32_t *,size_t,paint_compute::Output *);
void launch_base_color(sycl::queue &,DeviceInput,MaterialView,MaterialSources,
    const uint32_t *,size_t,SourceMaterialRaster::ColorCoefficients *);
void launch_texture_set(sycl::queue &,DeviceInput,size_t,size_t,uint32_t *,bool coefficients);
void launch_texture_set_source(sycl::queue &,DeviceInput,size_t,size_t,uint32_t *,bool coefficients);

namespace {
class Device {
public:
  Device():queue_(sycl::gpu_selector_v,[](sycl::exception_list errors){
    for(auto error:errors)std::rethrow_exception(error);
  },sycl::property_list{sycl::property::queue::in_order{}}){memory_.reserve(16);}
  ~Device(){
    try{queue_.wait_and_throw();}catch(...){}
    for(auto *p:memory_)if(p)try{sycl::free(p,queue_);}catch(...){}
  }
  void *allocate(size_t bytes){
    memory_.push_back(nullptr);
    try{
      if(auto *pointer=sycl::malloc_device(bytes,queue_)){
        memory_.back()=pointer;
        return pointer;
      }
    }catch(const sycl::exception &error){
      if(error.code()!=sycl::errc::memory_allocation)throw;
    }
    throw std::bad_alloc();
  }
  void upload(void *device,const void *host,size_t bytes){queue_.memcpy(device,host,bytes).wait_and_throw();}
  void download(void *host,const void *device,size_t bytes){queue_.memcpy(host,device,bytes).wait_and_throw();}
  void render(DeviceInput input,size_t first,size_t count,uint32_t *out){
    if(input.source.typed_transform){
      launch_typed(queue_,input,first,count,out);
      return;
    }
    if(!input.layer_count&&!input.source.rgba){
      launch_bake(queue_,input,first,count,out);
      return;
    }
    queue_.parallel_for(sycl::range<1>{count},[=](sycl::id<1> id){
      emission_raster::render(input,first+id[0],out+10*id[0]);
    });
  }
  void render_finite(DeviceInput input,FiniteGrid grid,size_t first,size_t count,uint32_t *out){
    launch_finite(queue_,input,grid,first,count,out);
  }
  void render_mapped(DeviceInput input,FiniteGrid grid,MappedSourceImage image,
      const EmissionRasterDevice::MappedSample *samples,size_t count,uint32_t *out){
    launch_mapped(queue_,input,grid,image,samples,count,out);
  }
  void render_mapped_field(DeviceInput input,MappedSourceImage image,
      const EmissionRasterDevice::MappedSample *samples,size_t count,uint32_t *out){
    launch_mapped_field(queue_,input,image,samples,count,out);
  }
  void render_bake_radiance(DeviceInput input,MappedSourceImage image,
      const EmissionRasterDevice::BakeRadianceSample *samples,size_t count,uint32_t *out,bool filter_proof){
    launch_bake_radiance(queue_,input,image,samples,count,out,filter_proof);
  }
  void summarize_bake_radiance(const uint32_t *radiance,size_t count,BakeRadianceSummary *summary){
    launch_bake_radiance_summary(queue_,radiance,count,summary);
  }
  void filter_bake_uv(Bake bake,const EmissionRasterDevice::BakeUvSample *samples,size_t count,uint32_t *out){
    launch_bake_uv_filter(queue_,bake,samples,count,out);
  }
  void filter_bake_uv_maps(BakeUvMaps maps,Bake bake,BakeUvRequests requests,
      size_t count,EmissionRasterDevice::BakeUvMapsPixel *out,uint32_t *emission){
    launch_bake_uv_maps(queue_,maps,bake,requests,count,out,emission);
  }
  void filter_retopo_bake(BakeUvMaps maps,Bake bake,BakeUvRequests requests,
      const EmissionRasterDevice::RetopoBakeTexel *texels,RetopoBakeFormat format,size_t count,
      EmissionRasterDevice::RetopoBakePixel *out){
    launch_retopo_bake(queue_,maps,bake,requests,texels,format,count,out);
  }
  void filter_uv_layer(UvLayer layer,BakeUvGeometry geometry,const EmissionRasterDevice::BakeUvPoint *points,
                       size_t count,paint_grid::Pixel *out){
    launch_resident_uv_layer(queue_,layer,geometry,points,count,out);
  }
  void sample_material(MappedSourceImage image,const paint_compute::Quantization *q,
      const SourceUvSampler::Coordinate *uv,size_t count,uint32_t *out){
    launch_material_sources(queue_,image,q,uv,count,out);
  }
  void render_material(DeviceInput input,MaterialView material,FiniteGrid grid,MaterialSources source,
      const uint32_t *texels,size_t count,paint_compute::Output *out){
    launch_material(queue_,input,material,grid,source,texels,count,out);
  }
  void render_base_color(DeviceInput input,MaterialView material,MaterialSources source,
      const uint32_t *texels,size_t count,SourceMaterialRaster::ColorCoefficients *out){
    launch_base_color(queue_,input,material,source,texels,count,out);
  }
  void render_texture_set(DeviceInput input,size_t first,size_t count,uint32_t *out,bool coefficients){
    // Keep affine wrapping out of the first compilation for constant and
    // already aligned backdrops.
    if(input.source.coordinates.columns)
      launch_texture_set_source(queue_,input,first,count,out,coefficients);
    else launch_texture_set(queue_,input,first,count,out,coefficients);
  }
private:
  sycl::queue queue_;
  std::vector<void *> memory_;
};
}
std::unique_ptr<EmissionRasterDevice> upload(const Input &input,const std::function<bool()> &cancelled,
    const std::function<void(size_t)> &reserve){
  return std::make_unique<Raster<Device>>(input,cancelled,nullptr,reserve);
}
std::unique_ptr<SourceMaterialRaster> upload_material(const Input &input,const MaterialInput &material,
    const std::function<bool()> &cancelled){
  return std::make_unique<Raster<Device>>(input,cancelled,&material);
}
}
