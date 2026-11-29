// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm1-emission-base.hpp"
#include "dome/brush.hpp"
#include "dome/material-bindings.hpp"
#include "dome/scene.hpp"
#include "emission-paint-access.hpp"
#include "mtoon-role-sampling.hpp"
#include "source-uv-sampler.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace dome::detail {
namespace {
constexpr size_t base_role=size_t(MToonSlot::Base);
constexpr double color_budget=3./255.;
using UV=std::array<double,2>;
using RGBA=std::array<double,4>;
enum class Projection { CoverageRgb, ColorRgb, ColorRgba, MetallicRoughness };

void stop(const std::function<bool()> &cancelled){
  if(cancelled&&cancelled())throw std::runtime_error("VRM1 HDR base projection cancelled");
}

struct Point {UV paint,source;};
Point interpolate(const Point &a,const Point &b,double t){
  return {{std::lerp(a.paint[0],b.paint[0],t),std::lerp(a.paint[1],b.paint[1],t)},
          {std::lerp(a.source[0],b.source[0],t),std::lerp(a.source[1],b.source[1],t)}};
}

struct Polygon {
  std::array<Point,16> points{};
  size_t size=0;

  void clip(UV Point::*domain,size_t axis,int edge,bool lower){
    if(size==0)return;
    Polygon out;
    auto previous=points[size-1];
    auto distance=[&](const Point &point){
      const double delta=(point.*domain)[axis]-edge;
      return lower?delta:-delta;
    };
    double before=distance(previous);
    for(size_t i=0;i<size;++i){
      const auto current=points[i];
      const double after=distance(current);
      if((before<0)!=(after<0)&&before!=0&&after!=0)
        out.points.at(out.size++)=interpolate(previous,current,before/(before-after));
      if(after>=0)out.points.at(out.size++)=current;
      previous=current;
      before=after;
    }
    *this=out;
  }

  std::array<int,2> cells(UV Point::*domain,size_t axis,int extent,int wrap)const{
    double lo=(points[0].*domain)[axis],hi=lo;
    for(size_t i=1;i<size;++i){
      const double value=(points[i].*domain)[axis];
      lo=std::min(lo,value);hi=std::max(hi,value);
    }
    if(wrap==33071){
      lo=std::clamp(lo,-1.,double(extent-1));
      hi=std::clamp(hi,-1.,double(extent-1));
    }
    return {int(std::floor(lo)),int(std::floor(hi))};
  }
};

int address(int texel,int extent,int wrap){
  if(wrap==33071)return std::clamp(texel,0,extent-1);
  const int period=wrap==33648?2*extent:extent;
  int index=texel%period;
  if(index<0)index+=period;
  return index<extent?index:period-1-index;
}

struct Grid {
  const Image &image;
  int wrap_s=33071,wrap_t=33071;
  size_t texel(int x,int y)const{
    return size_t(address(y,int(image.height),wrap_t))*image.width+
           size_t(address(x,int(image.width),wrap_s));
  }
  std::array<size_t,4> corners(int x,int y)const{
    return {texel(x,y),texel(x+1,y),texel(x,y+1),texel(x+1,y+1)};
  }
  void clip_cell(Polygon &polygon,UV Point::*domain,int x,int y)const{
    auto clip_axis=[&](size_t axis,int cell,int extent,int wrap){
      if(wrap!=33071||cell>=0)polygon.clip(domain,axis,cell,true);
      if(wrap!=33071||cell+1<extent)polygon.clip(domain,axis,cell+1,false);
    };
    clip_axis(0,x,int(image.width),wrap_s);
    clip_axis(1,y,int(image.height),wrap_t);
  }
};

struct Cell {
  std::array<RGBA,4> values;
  int x,y;
  Cell(const Grid &grid,const std::array<size_t,4> &indices,int column,int row,bool srgb):x(column),y(row){
    static const auto linear=[]{
      std::array<double,256> table{};
      for(size_t i=0;i<table.size();++i){
        const double v=double(i)/255;
        table[i]=v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4);
      }
      return table;
    }();
    for(size_t i=0;i<4;++i)for(size_t k=0;k<4;++k){
      const auto byte=grid.image.rgba[4*indices[i]+k];
      values[i][k]=srgb&&k<3?linear[byte]:double(byte)/255;
    }
  }
  RGBA sample(const UV &q)const{
    RGBA value;
    const double u=std::clamp(q[0]-x,0.,1.),v=std::clamp(q[1]-y,0.,1.);
    for(size_t k=0;k<4;++k)value[k]=std::lerp(std::lerp(values[0][k],values[1][k],u),std::lerp(values[2][k],values[3][k],u),v);
    return value;
  }
};

struct Surface {
  const Mesh &mesh;
  std::span<const std::array<float,2>> coordinates;
  std::array<double,6> matrix;
  const Image &image;
  uint32_t resolution;

  Polygon face(size_t at)const{
    Polygon result;
    for(size_t k=0;k<3;++k){
      const auto vertex=mesh.indices.at(at*3+k);
      const auto &p=mesh.uv.at(vertex);
      const auto &q=coordinates[vertex];
      const UV source{(matrix[0]*q[0]+matrix[1]*q[1]+matrix[4])*image.width-.5,
                      (matrix[2]*q[0]+matrix[3]*q[1]+matrix[5])*image.height-.5};
      if(std::ranges::any_of(source,[](double value){return !std::isfinite(value)||std::abs(value)>1e7;}))
        throw std::invalid_argument("VRM1 HDR base coordinates exceed the continuous proof domain");
      result.points[result.size++]={{double(p[0])*resolution-.5,double(p[1])*resolution-.5},source};
    }
    return result;
  }

  SourceUvSampler::Coordinate coordinate(size_t face_index,unsigned x,unsigned y)const{
    const auto triangle=face(face_index);
    const auto &a=triangle.points[0],&b=triangle.points[1],&c=triangle.points[2];
    const double bx=b.paint[0]-a.paint[0],by=b.paint[1]-a.paint[1];
    const double cx=c.paint[0]-a.paint[0],cy=c.paint[1]-a.paint[1];
    const double determinant=bx*cy-by*cx;
    if(determinant==0)throw std::invalid_argument("VRM1 HDR base projection needs an oriented writable triangle");
    const double dx=x-a.paint[0],dy=y-a.paint[1];
    const double beta=(dx*cy-dy*cx)/determinant,gamma=(bx*dy-by*dx)/determinant;
    UV q;
    for(size_t k=0;k<2;++k)q[k]=a.source[k]+beta*(b.source[k]-a.source[k])+gamma*(c.source[k]-a.source[k]);
    return {float((q[0]+.5)/image.width),float((q[1]+.5)/image.height)};
  }
};

double certify(const Surface &surface,const Grid &authored,const Grid &atlas,Projection mode,
               const std::function<bool()> &cancelled){
  const bool srgb=mode!=Projection::MetallicRoughness,weighted=mode==Projection::CoverageRgb;
  const unsigned first=srgb?0:1,last=mode==Projection::ColorRgba?4:3;
  double bound=0;
  size_t remaining=32u*1024u*1024u;
  const auto charge=[&]{
    if(!remaining--)throw std::length_error("VRM1 HDR base projection exceeds its proof work budget");
  };
  for(size_t face=0;face<surface.mesh.indices.size()/3;++face){
    stop(cancelled);
    const auto triangle=surface.face(face);
    const auto [left,right]=triangle.cells(&Point::paint,0,int(atlas.image.width),atlas.wrap_s);
    const auto [top,bottom]=triangle.cells(&Point::paint,1,int(atlas.image.height),atlas.wrap_t);
    for(int y=top;y<=bottom;++y){
      stop(cancelled);
      for(int x=left;x<=right;++x){
        charge();
        const auto atlas_corners=atlas.corners(x,y);
        uint8_t alpha=weighted?0:255;
        if(weighted)for(auto at:atlas_corners)alpha=std::max(alpha,atlas.image.rgba[at*4+3]);
        if(alpha==0)continue;
        auto covered=triangle;
        atlas.clip_cell(covered,&Point::paint,x,y);
        if(covered.size<3)continue;
        const Cell compiled(atlas,atlas_corners,x,y,srgb);
        const auto [first_u,last_u]=covered.cells(&Point::source,0,int(authored.image.width),authored.wrap_s);
        const auto [first_v,last_v]=covered.cells(&Point::source,1,int(authored.image.height),authored.wrap_t);
        for(int v=first_v;v<=last_v;++v){
          stop(cancelled);
          for(int u=first_u;u<=last_u;++u){
            charge();
            auto overlap=covered;
            authored.clip_cell(overlap,&Point::source,u,v);
            if(overlap.size<3)continue;
            const Cell original(authored,authored.corners(u,v),u,v,srgb);
            const auto difference=[&](const Point &where){
              auto error=compiled.sample(where.paint);
              const auto rgb=original.sample(where.source);
              for(size_t k=first;k<last;++k)error[k]-=rgb[k];
              return error;
            };
            // Each clipped triangle lies within both bilinear cells. Their
            // difference is quadratic in barycentric coordinates, so its
            // six Bernstein coefficients enclose it over the whole triangle.
            for(size_t k=1;k+1<overlap.size;++k){
              const std::array corners{overlap.points[0],overlap.points[k],overlap.points[k+1]};
              const std::array values{difference(corners[0]),difference(corners[1]),difference(corners[2])};
              for(size_t i=0;i<3;++i){
                const size_t next=(i+1)%3;
                const auto mid=difference(interpolate(corners[i],corners[next],.5));
                for(size_t c=first;c<last;++c){
                  bound=std::max(bound,(alpha/255.)*std::abs(values[i][c]));
                  const double edge=2*mid[c]-.5*(values[i][c]+values[next][c]);
                  bound=std::max(bound,(alpha/255.)*std::abs(edge));
                }
              }
            }
            if(bound>color_budget)
              throw std::invalid_argument(weighted?"VRM1 separate HDR paint exceeds its continuous base RGB error budget":
                  "VRM1 painted material exceeds its source interpolation error budget");
          }
        }
      }
    }
  }
  return bound;
}
} // namespace

std::optional<Vrm1EmissionBase> vrm1_emission_layer_base(const SculptObject &object,
    const std::optional<PreparedVrm1Uv> &uv,const std::function<bool()> &cancelled){
  const auto &binding=*object.material_bindings;
  const auto &role=binding.roles[base_role];
  if(!role.image)return Vrm1EmissionBase{};
  const auto &rgba=role.image->rgba;
  const std::array constant{rgba[0],rgba[1],rgba[2]};
  for(size_t i=0;i<rgba.size();i+=4){
    if((i&16383)==0)stop(cancelled);
    if(std::equal(rgba.data()+i,rgba.data()+i+3,constant.begin()))continue;
    const auto &texture=binding.material.textures[base_role];
    if(role.min_filter!=9729||role.mag_filter!=9729||
       (uv&&(uv->scale!=texture.scale||uv->offset!=texture.offset)))return std::nullopt;
    return Vrm1EmissionBase{constant,true};
  }
  return Vrm1EmissionBase{constant,false};
}

static double project(const SculptObject &object,PaintSourceTexture source,int coordinate,
    const std::array<double,6> &matrix,Image &output,Projection mode,
    const std::function<void(size_t)> &reserve,const std::function<bool()> &cancelled){
  const bool srgb=mode!=Projection::MetallicRoughness;
  const unsigned first=srgb?0:1,last=mode==Projection::ColorRgba?4:3;
  const auto &paint=*object.painted;
  const auto resolution=paint.resolution();
  const size_t capacity=std::min(size_t(resolution)*resolution,SourceUvSampler::max_batch);
  if(coordinate>=2)reserve(paint.mesh().positions.size()*sizeof(std::array<float,2>));
  reserve(source.image->rgba.size()+SourceUvSampler::table_bytes+
          capacity*(2*sizeof(SourceUvSampler::Coordinate)+3*sizeof(uint32_t)));
  const auto owned=EmissionExportAccess::prepared_role_uv(paint,coordinate,cancelled);
  const Surface surface{paint.mesh(),*owned,matrix,*source.image,resolution};
  source.texcoord=0;
  source.uv_transform={1,0,0,1,0,0};
  std::unique_ptr<SourceUvSampler> device;
  if(compute_backend()!="CPU")
    device=upload_source_uv_sampler(source,srgb,SourceUvSampler::Output::EncodedRgba,capacity);
  std::vector<SourceUvSampler::Coordinate> samples;
  std::vector<uint32_t> encoded(capacity),texels;
  samples.reserve(capacity);
  texels.reserve(capacity);
  const auto flush=[&]{
    if(samples.empty())return;
    stop(cancelled);
    if(device)device->read(samples,std::span(encoded).first(samples.size()));
    for(size_t i=0;i<samples.size();++i){
      if(device){
        for(size_t k=first;k<last;++k)output.rgba[4*texels[i]+k]=uint8_t(encoded[i]>>(8*k));
      }else{
        const auto rgba=sample_source_texture(source,samples[i].u,samples[i].v,srgb);
        for(size_t k=first;k<last;++k)
          output.rgba[4*texels[i]+k]=uint8_t(std::lround((srgb&&k<3?mtoon_linear_to_srgb(rgba[k]):rgba[k])*255));
      }
    }
    samples.clear();
    texels.clear();
  };
  const auto padding=EmissionExportAccess::writable_padding(paint);
  const auto active_at=[&](size_t at){return mode==Projection::CoverageRgb?output.rgba[4*at+3]!=0:padding[at]>=0;};
  for(unsigned y=0;y<resolution;++y){
    stop(cancelled);
    for(unsigned x=0;x<resolution;++x){
      const size_t at=size_t(y)*resolution+x;
      size_t owner=at;
      bool active=active_at(at);
      for(int dy=-1;dy<=1&&!active;++dy)for(int dx=-1;dx<=1&&!active;++dx){
        const int nx=int(x)+dx,ny=int(y)+dy;
        if(nx<0||ny<0||nx>=int(resolution)||ny>=int(resolution))continue;
        owner=size_t(ny)*resolution+size_t(nx);
        active=active_at(owner);
      }
      if(!active)continue;
      auto face=EmissionExportAccess::writable_sample(paint,at).face;
      if(face==UINT32_MAX)face=EmissionExportAccess::writable_sample(paint,owner).face;
      if(face==UINT32_MAX)throw std::invalid_argument("VRM1 HDR base projection lost its covered source triangle");
      samples.push_back(surface.coordinate(face,x,y));
      texels.push_back(uint32_t(at));
      if(samples.size()==capacity)flush();
    }
  }
  flush();
  device.reset();
  return certify(surface,Grid{*source.image,source.wrap_s,source.wrap_t},Grid{output},mode,cancelled);
}

double project_vrm1_emission_base(const SculptObject &object,Image &output,
    const std::function<void(size_t)> &reserve,const std::function<bool()> &cancelled){
  const auto &binding=*object.material_bindings;
  const auto &texture=binding.material.textures[base_role];
  const double cosine=std::cos(double(texture.rotation)),sine=std::sin(double(texture.rotation));
  const std::array<double,6> matrix{cosine*texture.scale[0],-sine*texture.scale[1],
      sine*texture.scale[0],cosine*texture.scale[1],texture.offset[0],texture.offset[1]};
  return project(object,binding.roles[base_role],mtoon_coordinate(texture,7),matrix,output,
                 Projection::CoverageRgb,reserve,cancelled);
}

double project_vrm1_orm_source(const SculptObject &object,const PaintSourceTexture &source,Image &output,
    const std::function<void(size_t)> &reserve,const std::function<bool()> &cancelled){
  std::array<double,6> matrix;
  std::ranges::copy(source.uv_transform,matrix.begin());
  return project(object,source,source.texcoord,matrix,output,Projection::MetallicRoughness,reserve,cancelled);
}

double project_vrm1_color_source(const SculptObject &object,const PaintSourceTexture &source,Image &output,bool opaque,
    const std::function<void(size_t)> &reserve,const std::function<bool()> &cancelled){
  std::array<double,6> matrix;
  std::ranges::copy(source.uv_transform,matrix.begin());
  return project(object,source,source.texcoord,matrix,output,
                 opaque?Projection::ColorRgb:Projection::ColorRgba,reserve,cancelled);
}
} // namespace dome::detail
