// SPDX-License-Identifier: GPL-3.0-or-later
#include "sculpt-surface-chunks.hpp"
#include "sculpt-surface-tile.hpp"
#include "sculpt-chunk-index.hpp"
#include <bit>
#include <exception>
#include <limits>
#include <map>
#include <queue>
#include <set>
#include <string>

namespace dome::detail {
bool SculptChunkBounds::empty() const { return minimum.x > maximum.x; }
void SculptChunkBounds::include(Vec3 p) {
  if (!finite(p)) throw std::invalid_argument("Nonfinite sculpt chunk bounds");
  minimum = {std::min(minimum.x,p.x),std::min(minimum.y,p.y),std::min(minimum.z,p.z)};
  maximum = {std::max(maximum.x,p.x),std::max(maximum.y,p.y),std::max(maximum.z,p.z)};
}
void SculptChunkBounds::include(const SculptChunkBounds &b) {
  if (!b.empty()) { include(b.minimum); include(b.maximum); }
}
namespace {
using Chunk = SculptSurfaceChunks::Chunk;
using Tile = std::shared_ptr<const SurfaceTile>;
using Position = std::array<float,3>;
Position position(Vec3 p) { return {p.x,p.y,p.z}; }
bool same_vector(Vec3 a,Vec3 b) {
  return std::bit_cast<std::array<uint32_t,3>>(a)==std::bit_cast<std::array<uint32_t,3>>(b);
}
struct Request {
  Int3 cell;
  uint32_t ordinal = 0;
  auto operator<=>(const Request &) const = default;
};
struct EdgeRecord {
  Request request;
  SurfaceEdgeVertex vertex;
};
struct PositionRequest {
  Position point;
  Request request;
  SurfaceEdge edge;
  auto operator<=>(const PositionRequest &) const = default;
};
PositionRequest key(const EdgeRecord &r) {
  return {position(r.vertex.position),r.request,r.vertex.edge};
}
struct Work {
  const SculptChunkLimits &limits;
  SculptSurfaceChunks::Cancel cancel;
  size_t bytes = 0, steps = 0, peak = 0;
  const char *phase="initial extraction";
  struct Phase {
    Work &work;const char *previous;
    Phase(Work &w,const char *next):work(w),previous(w.phase){w.phase=next;}
    ~Phase(){work.phase=previous;}
  };
  // Only lexical transient storage may be released. Persistent packet/index
  // charges deliberately remain conservative through the complete operation.
  struct Scratch {
    Work &work;size_t bytes;
    Scratch(Work &w,size_t n,size_t width=1):work(w),bytes(0){add(n,width);}
    void add(size_t n,size_t width) {work.charge(n,width);bytes+=n*width;}
    Scratch(const Scratch &)=delete;
    Scratch &operator=(const Scratch &)=delete;
    ~Scratch(){if(work.bytes<bytes)std::terminate();work.bytes-=bytes;}
  };
  void validate() const {
    const auto &e=limits.extraction;
    if(!limits.working_bytes||!limits.retained_bytes||!limits.dependency_edges||
        !limits.dependency_chunks||!limits.steps||!e.samples||!e.tiles||!e.dirty_tiles||
        !e.evaluated_cells||!e.bytes||!e.vertices||e.vertices>UINT32_MAX||!e.indices||!e.regions)
      throw std::invalid_argument("Invalid sculpt chunk operation limits");
  }
  [[noreturn]] void work_limit() const {
    throw std::length_error(std::string("Sculpt chunk work limit exceeded during ")+phase+
                            " (limit="+std::to_string(limits.steps)+")");
  }
  void tick() {
    if (steps >= limits.steps) work_limit();
    ++steps;
    if ((steps & 63) == 0) stop();
  }
  void advance(size_t n) {
    if(steps>limits.steps||n>limits.steps-steps)work_limit();
    steps+=n;stop();
  }
  void stop() const {
    if (cancel && cancel()) throw std::runtime_error("Sculpt chunk operation cancelled");
  }
  void charge(size_t n, size_t width = 1) {
    if (bytes > limits.working_bytes ||
        (width && n > (limits.working_bytes-bytes)/width))
      throw std::length_error(std::string("Sculpt chunk working byte limit exceeded during ")+phase+
          " (charged="+std::to_string(bytes)+", count="+std::to_string(n)+
          ", width="+std::to_string(width)+", limit="+std::to_string(limits.working_bytes)+")");
    bytes += n*width;peak=std::max(peak,bytes);
  }
};
template<class T> SculptChunkBounds value_bounds(const T &) { return {}; }
SculptChunkBounds value_bounds(const Chunk &c) { return c ? c->bounds : SculptChunkBounds{}; }
SculptChunkBounds value_bounds(const SculptSurfaceRun &run) {return run.bounds;}
template<class T> size_t value_bytes(const T &) { return 0; }
size_t value_bytes(const Chunk &c) { return c?c->bytes:0; }
size_t value_bytes(const Tile &t) { return t?t->bytes:0; }
size_t sum(size_t a,size_t b) {
  if(b>std::numeric_limits<size_t>::max()-a)throw std::length_error("Sculpt chunk accounting overflow");
  return a+b;
}

struct KernelIndexTraits {
  template<class V> static SculptChunkBounds bounds(const V &value) {return value_bounds(value);}
  template<class V> static size_t bytes(const V &value) {return value_bytes(value);}
};
template<class K,class V> using Directory=PersistentSculptIndex<K,V,KernelIndexTraits>;
using Edges=Directory<SurfaceEdge,EdgeRecord>;
using Positions=Directory<PositionRequest,EdgeRecord>;
using Chunks=Directory<Int3,Chunk>;
using Runs=Directory<Int3,SculptSurfaceRun>;
using Tiles=Directory<Int3,Tile>;
template<class T> void scratch_insert(std::set<T> &,const T &,size_t,Work &);

bool same_tile(const SurfaceTile &a,const SurfaceTile &b,Work &w) {
  if(a.coordinate!=b.coordinate||a.support_halo!=b.support_halo||a.cells.size()!=b.cells.size())return false;
  for(size_t i=0;i<a.cells.size();++i) {
    w.tick();
    const auto &x=a.cells[i],&y=b.cells[i];
    if(x.coordinate!=y.coordinate||x.indices!=y.indices||x.vertices.size()!=y.vertices.size()||
        x.outward.size()!=y.outward.size()||!std::equal(x.outward.begin(),x.outward.end(),y.outward.begin(),same_vector))
      return false;
    for(size_t v=0;v<x.vertices.size();++v) {
      w.tick();
      if(x.vertices[v].edge!=y.vertices[v].edge||!same_vector(x.vertices[v].position,y.vertices[v].position)||
          !same_vector(x.vertices[v].normal,y.vertices[v].normal))return false;
    }
  }
  return true;
}

// Geometry-only persistent extraction owner. It never copies the complete
// legacy std::map on a local update. The initial/replacement factory may use
// the legacy extractor, then shares its actual immutable tile packets.
struct TilePackets {
  using Ptr=std::shared_ptr<const TilePackets>;
  LocalSurfaceCache::Owner source;
  Tiles tiles;
  LocalSurfaceStats metrics;
  int support_halo=1;
  const LocalSurfaceStats &stats() const {return metrics;}
  const LocalSurfaceCache::Owner &source_owner() const {return source;}
  const Tile *find(Int3 p) const {return tiles.find(p);}
  size_t size() const {return Tiles::n(tiles.root);}
  size_t retained_bytes() const {
    size_t total=sum(sizeof(TilePackets)+sizeof(SurfaceGeometry)+256,metrics.source_bytes);
    const auto nodes=Tiles::n(tiles.root);
    if(nodes>SIZE_MAX/(sizeof(Tiles::Node)+128))throw std::length_error("Tile directory byte overflow");
    total=sum(total,nodes*(sizeof(Tiles::Node)+128));
    return sum(total,tiles.root?tiles.root->payload_bytes:0);
  }
  static Ptr capture(const LocalSurfaceCache &legacy,Work &w) {
    Work::Phase phase(w,"initial tile directory");
    w.charge(sizeof(TilePackets)+128);
    auto out=std::make_shared<TilePackets>();out->source=legacy.source_owner();out->metrics=legacy.stats();
    out->tiles.assign_sorted(legacy.tiles().begin(),legacy.tiles().end(),w);
    for(const auto &[key,tile]:legacy.tiles()){(void)key;w.tick();out->support_halo=std::max(out->support_halo,tile->support_halo);}
    out->metrics.bytes=out->retained_bytes();
    if(out->metrics.bytes>w.limits.extraction.bytes)throw std::length_error("Persistent extraction byte limit exceeded");
    return out;
  }
  static int bounded(int64_t n) {
    if(n<int64_t(INT32_MIN)+16||n>int64_t(INT32_MAX)-16)
      throw std::invalid_argument("Local surface region coordinate overflow");
    return int(n);
  }
  Ptr local_update(const Volume &field,std::span<const SurfaceSampleRegion> regions,
                   std::vector<Int3> &changed,Work &w) const {
    const auto &limits=w.limits.extraction;
    if(field.voxels().size()>limits.samples)throw std::length_error("Local surface sample limit exceeded");
    if(regions.empty()||regions.size()>limits.regions)throw std::length_error("Invalid local surface region count");
    std::set<Int3> dirty;
    for(auto r:regions) {
      w.tick();
      if(r.minimum.x>r.maximum.x||r.minimum.y>r.maximum.y||r.minimum.z>r.maximum.z)
        throw std::invalid_argument("Invalid local surface dirty region");
      const auto low=LocalSurfaceCache::tile_coordinate({bounded(int64_t(r.minimum.x)-support_halo),
          bounded(int64_t(r.minimum.y)-support_halo),bounded(int64_t(r.minimum.z)-support_halo)});
      const auto high=LocalSurfaceCache::tile_coordinate({bounded(int64_t(r.maximum.x)+support_halo),
          bounded(int64_t(r.maximum.y)+support_halo),bounded(int64_t(r.maximum.z)+support_halo)});
      const uint64_t nx=uint64_t(int64_t(high.x)-low.x+1),ny=uint64_t(int64_t(high.y)-low.y+1),nz=uint64_t(int64_t(high.z)-low.z+1);
      if(nx>limits.dirty_tiles||ny>limits.dirty_tiles/nx||nz>limits.dirty_tiles/(nx*ny))
        throw std::length_error("Persistent extraction dirty tile limit exceeded");
      for(int64_t x=low.x;x<=high.x;++x)for(int64_t y=low.y;y<=high.y;++y)for(int64_t z=low.z;z<=high.z;++z)
        scratch_insert(dirty,Int3{int(x),int(y),int(z)},limits.dirty_tiles,w);
    }
    w.charge(sizeof(TilePackets)+sizeof(SurfaceGeometry)+256);
    w.charge(field.geometry_owner()->retained_bytes());
    auto out=std::make_shared<TilePackets>();out->source=std::make_shared<const SurfaceGeometry>(field);
    out->tiles=tiles;out->support_halo=support_halo;out->metrics.source_bytes=out->source->geometry_owner()->retained_bytes();
    out->metrics.tiles_reused=size();
    w.charge(dirty.size(),sizeof(Int3));changed.reserve(dirty.size());
    for(auto key:dirty) {
      Work::Phase phase(w,"local tile extraction");
      w.tick();
      const auto old=out->tiles.find(key);
      const auto replacing=old?(*old)->bytes+sizeof(Tiles::Node)+128:0;
      const auto retained=out->retained_bytes()-replacing;
      if(retained>limits.bytes)throw std::length_error("Persistent extraction byte limit exceeded");
      // The exact maximum is shared with legacy make_tile. Charge before
      // extraction, even for a packet which ultimately contains no crossing.
      Work::Scratch scratch(w,sculpt_surface_tile_working_bytes);w.advance(512);
      if(out->metrics.cells_evaluated>limits.evaluated_cells||512>limits.evaluated_cells-out->metrics.cells_evaluated)
        throw std::length_error("Local surface cell evaluation limit exceeded");
      const auto extracted=extract_sculpt_surface_tile(*out->source,key,limits,limits.bytes-retained,w.cancel);
      out->metrics.cells_evaluated+=extracted.stats.cells_evaluated;
      out->metrics.tiles_built+=extracted.stats.tiles_built;
      if(old&&extracted.tile&&same_tile(**old,*extracted.tile,w)) {
        if(out->retained_bytes()>limits.bytes)throw std::length_error("Persistent extraction byte limit exceeded");
        continue;
      }
      if(!old&&!extracted.tile)continue;
      if(old)--out->metrics.tiles_reused;
      if(extracted.tile) {
        if(!old&&out->size()>=limits.tiles)throw std::length_error("Local surface tile limit exceeded");
        // The returned immutable tile survives the scratch scope through the
        // next directory. Charge its full retained payload before publishing
        // that pointer; the transient maximum remains charged simultaneously.
        w.charge(extracted.tile->bytes);
        out->tiles.put(key,extracted.tile,w);
        out->support_halo=std::max(out->support_halo,extracted.tile->support_halo);
      }else out->tiles.erase(key,w);
      changed.push_back(key);
      if(out->retained_bytes()>limits.bytes)throw std::length_error("Persistent extraction byte limit exceeded");
    }
    out->metrics.bytes=out->retained_bytes();w.stop();return out;
  }
};
TilePackets::Ptr full_packets(const Volume &field,Work &w) {
  w.stop();
  // Legacy initial/replacement extraction has its own prospective envelope.
  // Check it before entry while prior immutable owners are still charged.
  if(w.bytes>w.limits.working_bytes||w.limits.extraction.bytes>w.limits.working_bytes-w.bytes)
    throw std::length_error("Initial extraction working byte limit exceeded");
  // During this sequential factory no other Work allocation runs. Its own
  // extraction cap bounds all simultaneous legacy temporaries; after return
  // stats.bytes owns the retained source/packets while the directory is cloned.
  w.peak=std::max(w.peak,w.bytes+w.limits.extraction.bytes);
  const auto remaining=w.limits.steps-w.steps;
  if(w.limits.extraction.evaluated_cells>remaining||
      field.voxels().size()>remaining-w.limits.extraction.evaluated_cells)
    throw std::length_error("Initial extraction work limit exceeded");
  auto legacy=LocalSurfaceCache::build(field,w.limits.extraction,w.cancel);
  w.charge(legacy->stats().bytes);
  w.advance(legacy->stats().samples_scanned);w.advance(legacy->stats().cells_evaluated);
  return TilePackets::capture(*legacy,w);
}

const SurfaceCell *cell_at(const TilePackets &cache,Int3 p) {
  auto tile=cache.find(LocalSurfaceCache::tile_coordinate(p));
  if(!tile)return nullptr;
  const auto &cells=(*tile)->cells;
  auto i=std::lower_bound(cells.begin(),cells.end(),p,
                         [](const auto &c,Int3 q){return c.coordinate<q;});
  return i!=cells.end()&&i->coordinate==p?&*i:nullptr;
}
template<class F> void edge_cells(SurfaceEdge edge,F fn,Work &w) {
  const int av[]={edge.a.x,edge.a.y,edge.a.z},bv[]={edge.b.x,edge.b.y,edge.b.z};
  int64_t low[3],high[3];
  for(int i=0;i<3;++i) {
    if(std::abs(int64_t(av[i])-bv[i])>1)throw std::logic_error("Nonlocal extraction edge");
    low[i]=std::max(int64_t(av[i]),int64_t(bv[i]))-1;
    high[i]=std::min(av[i],bv[i]);
  }
  for(auto x=low[0];x<=high[0];++x)
    for(auto y=low[1];y<=high[1];++y)
      for(auto z=low[2];z<=high[2];++z) {
        w.tick();
        if(x<INT32_MIN||y<INT32_MIN||z<INT32_MIN||x>INT32_MAX||y>INT32_MAX||z>INT32_MAX)continue;
        fn(Int3{int(x),int(y),int(z)});
      }
}
std::optional<EdgeRecord> first_request(const TilePackets &cache,
                                       SurfaceEdge edge,Work &w) {
  std::optional<EdgeRecord> result;
  edge_cells(edge,[&](Int3 p){
    if(auto cell=cell_at(cache,p))
      for(size_t i=0;i<cell->vertices.size();++i) {
        w.tick();const auto &v=cell->vertices[i];
        if(v.edge==edge) {
          EdgeRecord r{{p,uint32_t(i)},v};
          if(!result||r.request<result->request)result=r;
          break;
        }
      }
  },w);
  return result;
}
const EdgeRecord &first_position(const Positions &positions,Position point) {
  const Positions::Node *best=nullptr;
  auto p=positions.root.get();
  while(p) {
    if(p->key.point<point)p=p->right.get();
    else { if(!(point<p->key.point))best=p;p=p->left.get(); }
  }
  if(!best)throw std::logic_error("Missing exact sculpt position owner");
  return best->value;
}
template<class F> void position_members(const Positions::Ptr &p,Position point,F &fn,Work &w) {
  if(!p)return;
  w.tick();
  if(!(p->key.point<point))position_members(p->left,point,fn,w);
  if(!(p->key.point<point)&&!(point<p->key.point))fn(p->value);
  if(!(point<p->key.point))position_members(p->right,point,fn,w);
}
template<class T> void scratch_insert(std::set<T> &values,const T &v,size_t maximum,Work &w) {
  w.tick();if(values.contains(v))return;
  if(values.size()>=maximum)throw std::length_error("Sculpt chunk dependency limit exceeded");
  w.charge(sizeof(T)+128);values.insert(v);
}
std::array<double,3> cross(Vec3 a,Vec3 b,Vec3 c) {
  double x=double(b.x)-a.x,y=double(b.y)-a.y,z=double(b.z)-a.z;
  double u=double(c.x)-a.x,v=double(c.y)-a.y,t=double(c.z)-a.z;
  return {y*t-z*v,z*u-x*t,x*v-y*u};
}
struct ExactRepair {};
bool same_chunk(const SculptSurfaceChunk &a,const SculptSurfaceChunk &b,Work &w) {
  if(a.coordinate!=b.coordinate||a.mesh.indices.size()!=b.mesh.indices.size()||
      a.triangles.size()!=b.triangles.size()||a.mesh.positions.size()!=b.mesh.positions.size()||
      a.mesh.normals.size()!=b.mesh.normals.size())return false;
  for(size_t i=0;i<a.mesh.indices.size();++i) {w.tick();if(a.mesh.indices[i]!=b.mesh.indices[i])return false;}
  for(size_t i=0;i<a.triangles.size();++i) {w.tick();if(a.triangles[i]!=b.triangles[i])return false;}
  for(size_t i=0;i<a.mesh.positions.size();++i) {
    w.tick();if(!same_vector(a.mesh.positions[i],b.mesh.positions[i])||!same_vector(a.mesh.normals[i],b.mesh.normals[i]))return false;
  }
  return true;
}
struct CellRun {
  Int3 cell;
  size_t first,count;
  SculptChunkBounds bounds;
};
Chunk assemble(const SurfaceTile &tile,const Edges &edges,const Positions &positions,
               std::vector<CellRun> &runs,Work &w) {
  size_t maximum=0;
  for(const auto &cell:tile.cells) {
    w.tick();
    if(cell.indices.size()>w.limits.extraction.indices-maximum)
      throw std::length_error("Sculpt chunk index limit exceeded");
    maximum+=cell.indices.size();
  }
  if(maximum>UINT32_MAX)throw std::length_error("Sculpt chunk vertex index overflow");
  w.charge(sizeof(SculptSurfaceChunk)+128);
  w.charge(maximum,2*sizeof(Vec3)+sizeof(uint32_t));
  w.charge(maximum/3,sizeof(SculptTriangleOrigin));
  // The deduplication map is local to this one assemble() call. Reserve its
  // worst case before any output allocation; the output arrays remain charged
  // permanently, while map nodes die before this lexical lease is released.
  Work::Scratch vertex_map(w,maximum,sizeof(std::pair<const Position,uint32_t>)+128);
  auto out=std::make_shared<SculptSurfaceChunk>();out->coordinate=tile.coordinate;
  out->mesh.positions.reserve(maximum);out->mesh.normals.reserve(maximum);
  out->mesh.indices.reserve(maximum);out->triangles.reserve(maximum/3);
  std::map<Position,uint32_t> vertices;
  for(const auto &cell:tile.cells) {
    const auto first=out->mesh.indices.size();
    SculptChunkBounds bounds;
    for(size_t triangle=0;triangle<cell.indices.size()/3;++triangle) {
      w.tick();std::array<const EdgeRecord *,3> records;
      for(size_t c=0;c<3;++c) {
        const auto &request=cell.vertices.at(cell.indices.at(3*triangle+c));
        auto edge=edges.find(request.edge);
        if(!edge)throw std::logic_error("Missing sculpt edge owner");
        records[c]=&first_position(positions,position(edge->vertex.position));
      }
      const auto a=records[0]->vertex.position,b=records[1]->vertex.position,c=records[2]->vertex.position;
      if(position(a)==position(b)||position(b)==position(c)||position(c)==position(a))continue;
      const auto n=cross(a,b,c);
      if(n==std::array<double,3>{})throw ExactRepair{};
      const auto outward=cell.outward.at(triangle);
      if(n[0]*outward.x+n[1]*outward.y+n[2]*outward.z<0)std::swap(records[1],records[2]);
      for(const auto *record:records) {
        auto p=position(record->vertex.position);auto i=vertices.find(p);
        if(i==vertices.end()) {
          const auto id=uint32_t(out->mesh.positions.size());
          i=vertices.emplace(p,id).first;
          out->mesh.positions.push_back(record->vertex.position);
          out->mesh.normals.push_back(record->vertex.normal);
          out->bounds.include(record->vertex.position);
        }
        out->mesh.indices.push_back(i->second);
        bounds.include(record->vertex.position);
      }
      out->triangles.push_back({cell.coordinate,uint32_t(triangle)});
    }
    if(first!=out->mesh.indices.size())
      runs.push_back({cell.coordinate,first,out->mesh.indices.size()-first,bounds});
  }
  out->bytes=sizeof(SculptSurfaceChunk)+128+
      out->mesh.positions.capacity()*sizeof(Vec3)+out->mesh.normals.capacity()*sizeof(Vec3)+
      out->mesh.indices.capacity()*sizeof(uint32_t)+out->triangles.capacity()*sizeof(SculptTriangleOrigin);
  return out;
}
} // namespace

struct SculptSurfaceChunks::State {
  SculptChunkLimits limits;
  TilePackets::Ptr cache;
  Edges edges;
  Positions positions;
  Chunks chunks;
  Runs runs;
  SculptChunkReport report;
  SculptChunkBounds bounds;
  std::weak_ptr<const State> base;
  std::vector<std::pair<Int3,Chunk>> changes;
  Representation representation=Representation::Chunks;
  static std::shared_ptr<const State> compile(TilePackets::Ptr cache,
      SculptChunkLimits limits,std::shared_ptr<const State> before,const std::vector<Int3> &changed,
      Work &w) {
    w.stop();
    w.charge(sizeof(State)+sizeof(SculptSurfaceChunks)+256);
    auto out=std::make_shared<State>();out->cache=std::move(cache);out->limits=limits;
    out->base=before;
    out->report.kind=before?SculptChunkReport::Kind::Local:SculptChunkReport::Kind::Rebuild;
    out->report.extraction_directory_copy=false;
    std::set<Position> dirty_positions;
    std::set<Int3> dirty_chunks;
    if(before) {
      out->edges=before->edges;out->positions=before->positions;out->chunks=before->chunks;out->runs=before->runs;
      out->report.vertices=before->report.vertices;out->report.indices=before->report.indices;
      for(auto tile:changed)scratch_insert(dirty_chunks,tile,limits.dependency_chunks,w);
    }
    out->report.extracted_tiles=out->cache->stats().tiles_built;
    {
      Work::Phase phase(w,"representative indexes");
      if(before) {
        Work::Scratch edge_scratch(w,0);
        std::map<SurfaceEdge,std::optional<EdgeRecord>> dirty_edges;
        auto collect=[&](const TilePackets &source,Int3 coordinate,bool current) {
          const auto tile=source.find(coordinate);
          if(!tile)return;
          for(const auto &cell:(*tile)->cells)for(size_t i=0;i<cell.vertices.size();++i) {
            w.tick();
            const auto &vertex=cell.vertices[i];auto entry=dirty_edges.lower_bound(vertex.edge);
            if(entry==dirty_edges.end()||vertex.edge<entry->first) {
              if(dirty_edges.size()>=limits.dependency_edges)
                throw std::length_error("Sculpt chunk dependency limit exceeded");
              edge_scratch.add(1,sizeof(decltype(dirty_edges)::value_type)+128);
              entry=dirty_edges.emplace_hint(entry,vertex.edge,std::nullopt);
            }
            const Request request{cell.coordinate,uint32_t(i)};
            if(current&&(!entry->second||request<entry->second->request))entry->second=EdgeRecord{request,vertex};
          }
        };
        for(auto tile:changed) {
          collect(*before->cache,tile,false);
          collect(*out->cache,tile,true);
        }
        for(auto &[edge,next]:dirty_edges) {
          w.tick();
          const auto old=before->edges.find(edge);
          if(old&&(!next||old->request<next->request)) {
            // Unchanged tiles cannot introduce an earlier request. Search
            // adjacent cells only if the previous winner might have gone away.
            if(!std::binary_search(changed.begin(),changed.end(),LocalSurfaceCache::tile_coordinate(old->request.cell)))continue;
            next=first_request(*out->cache,edge,w);
          }
          if(next&&(!finite(next->vertex.position)||!finite(next->vertex.normal)))
            throw std::invalid_argument("Nonfinite sculpt representative");
          if(old&&next&&old->request==next->request&&same_vector(old->vertex.position,next->vertex.position)&&
              same_vector(old->vertex.normal,next->vertex.normal))continue;
          if(old) {
            const auto old_key=key(*old);
            scratch_insert(dirty_positions,old_key.point,limits.dependency_edges,w);
            if(!next||old_key!=key(*next))out->positions.erase(old_key,w);
            if(!next)out->edges.erase(edge,w);
          }
          if(next) {
            scratch_insert(dirty_positions,position(next->vertex.position),limits.dependency_edges,w);
            out->edges.put(edge,*next,w);out->positions.put(key(*next),*next,w);
          }
        }
        out->report.dependency_edges=dirty_edges.size();
      }else {
        // Every request is already available on a cold build. Pick the same
        // minimum cell/ordinal as first_request without rescanning neighboring
        // cells once per distinct edge. Local edits keep the sparse query.
        Work::Scratch edge_nodes(w,0);
        std::map<SurfaceEdge,EdgeRecord> edges;
        out->cache->tiles.visit([&](Int3 tile,const Tile &packet){
          scratch_insert(dirty_chunks,tile,limits.extraction.tiles,w);
          for(const auto &cell:packet->cells)for(size_t i=0;i<cell.vertices.size();++i) {
            w.tick();
            const auto &vertex=cell.vertices[i];
            const Request request{cell.coordinate,uint32_t(i)};
            auto entry=edges.lower_bound(vertex.edge);
            if(entry==edges.end()||vertex.edge<entry->first) {
              if(edges.size()>=limits.dependency_edges)
                throw std::length_error("Sculpt chunk dependency limit exceeded");
              edge_nodes.add(1,sizeof(decltype(edges)::value_type)+128);
              edges.emplace_hint(entry,vertex.edge,EdgeRecord{request,vertex});
            }else if(request<entry->second.request) {
              entry->second={request,vertex};
            }
          }
        },w);
        out->report.dependency_edges=edges.size();
        using P=std::pair<PositionRequest,EdgeRecord>;
        Work::Scratch position_array(w,edges.size(),sizeof(P));
        std::vector<P> positions;
        positions.reserve(edges.size());
        for(const auto &[edge,record]:edges) {
          w.tick();
          if(!finite(record.vertex.position)||!finite(record.vertex.normal))
            throw std::invalid_argument("Nonfinite sculpt representative");
          positions.emplace_back(key(record),record);
        }
        out->edges.assign_sorted(edges.begin(),edges.end(),w);
        std::sort(positions.begin(),positions.end(),[&](const auto &a,const auto &b){w.tick();return a.first<b.first;});
        out->positions.assign_sorted(positions.begin(),positions.end(),w);
      }
    }
    if(before) {
      // Exact-position aliases need not be spatially adjacent at large float
      // coordinates. Revisit actual members in both owners, including an old
      // representative which disappeared, instead of assuming one tile halo.
      auto affected=[&](const EdgeRecord &record){
        edge_cells(record.vertex.edge,[&](Int3 cell){
          auto add=[&](const TilePackets &source){
            if(auto packet=cell_at(source,cell))
              for(const auto &v:packet->vertices)if(v.edge==record.vertex.edge) {
                scratch_insert(dirty_chunks,LocalSurfaceCache::tile_coordinate(cell),limits.dependency_chunks,w);break;
              }
          };
          add(*before->cache);add(*out->cache);
        },w);
      };
      for(auto p:dirty_positions) {
        position_members(before->positions.root,p,affected,w);
        position_members(out->positions.root,p,affected,w);
      }
    }
    if(before) {
      w.charge(dirty_chunks.size(),sizeof(std::pair<Int3,Chunk>));
      out->changes.reserve(dirty_chunks.size());
    }
    Work::Phase assembly_phase(w,"chunk assembly and ordered runs");
    using C=std::pair<Int3,Chunk>;
    using R=std::pair<Int3,SculptSurfaceRun>;
    std::optional<Work::Scratch> chunk_array,run_array;
    size_t run_capacity=0;
    if(!before){
      out->cache->tiles.visit([&](Int3,const Tile &tile){
        if(tile->cells.size()>limits.extraction.evaluated_cells-run_capacity)
          throw std::length_error("Sculpt initial run scratch limit exceeded");
        run_capacity+=tile->cells.size();
      },w);
      chunk_array.emplace(w,dirty_chunks.size(),sizeof(C));
      run_array.emplace(w,run_capacity,sizeof(R));
    }
    // Constructed after their reservations, so vectors and all element owners
    // die before the lexical scratch leases release on success or exception.
    std::vector<C> initial_chunks;std::vector<R> initial_runs;
    if(!before){initial_chunks.reserve(dirty_chunks.size());initial_runs.reserve(run_capacity);}
    auto erase_runs=[&](const Chunk &chunk){
      if(!chunk)return;
      for(size_t t=0;t<chunk->triangles.size();) {
        w.tick();const auto cell=chunk->triangles[t].cell;out->runs.erase(cell,w);
        do {w.tick();++t;}while(t<chunk->triangles.size()&&chunk->triangles[t].cell==cell);
      }
    };
    auto add_runs=[&](const Chunk &chunk,const std::vector<CellRun> &runs){
      for(const auto &record:runs) {
        w.tick();
        const SculptSurfaceRun run{chunk,record.first,record.count,record.bounds};
        if(before)out->runs.put(record.cell,run,w);
        else {
          if(initial_runs.size()>=run_capacity)throw std::length_error("Sculpt initial run scratch capacity exceeded");
          initial_runs.emplace_back(record.cell,run);
        }
      }
    };
    auto remove_totals=[&](const Chunk &chunk) {
      out->report.vertices-=chunk->mesh.positions.size();
      out->report.indices-=chunk->mesh.indices.size();
    };
    auto remove_chunk=[&](Int3 tile,const Chunk &chunk) {
      if(!chunk)return;
      erase_runs(chunk);remove_totals(chunk);out->chunks.erase(tile,w);
      out->changes.push_back({tile,{}});
    };
    try {
      for(auto tile:dirty_chunks) {
        w.tick();
        Chunk old_chunk;
        if(auto old=out->chunks.find(tile))old_chunk=*old;
        auto i=out->cache->find(tile);
        if(!i) {
          remove_chunk(tile,old_chunk);
          continue;
        }
        // Capture ordered cell runs while their final corners are already
        // assembled. The metadata owns no pointer until the chunk is complete.
        Work::Scratch run_scratch(w,(*i)->cells.size(),sizeof(CellRun));
        std::vector<CellRun> runs;
        runs.reserve((*i)->cells.size());
        auto chunk=assemble(**i,out->edges,out->positions,runs,w);
        if(chunk->mesh.indices.empty()) {
          remove_chunk(tile,old_chunk);
          continue;
        }
        ++out->report.assembled_chunks;
        // Geometry-irrelevant source edits can still re-extract a halo. Keep
        // the exact prior owning packet when every corner/provenance bit is
        // unchanged, so GPU clients do not upload merely because Volume COW
        // ownership changed.
        if(old_chunk&&same_chunk(*old_chunk,*chunk,w))continue;
        if(old_chunk){erase_runs(old_chunk);remove_totals(old_chunk);}
        add_runs(chunk,runs);
        if(chunk->mesh.positions.size()>limits.extraction.vertices-out->report.vertices||
            chunk->mesh.indices.size()>limits.extraction.indices-out->report.indices)
          throw std::length_error("Sculpt manifest geometry limit exceeded");
        out->report.vertices+=chunk->mesh.positions.size();out->report.indices+=chunk->mesh.indices.size();
        if(before)out->chunks.put(tile,chunk,w);else initial_chunks.emplace_back(tile,chunk);
        if(before)out->changes.push_back({tile,chunk});
      }
      if(!before){
        Work::Phase phase(w,"initial chunk and ordered-run indexes");
        out->chunks.assign_sorted(initial_chunks.begin(),initial_chunks.end(),w);
        std::sort(initial_runs.begin(),initial_runs.end(),[&](const auto &a,const auto &b){w.tick();return a.first<b.first;});
        out->runs.assign_sorted(initial_runs.begin(),initial_runs.end(),w);
      }
    } catch(const ExactRepair &) {
      // No approximation, local orientation guess, or permanent guard lift.
      // The caller gets an explicit exact-legacy representation to flatten at
      // its cancellable operation/worker boundary. No partial chunk set leaks.
      out->representation=Representation::ExactLegacyRepair;
      out->edges={};out->positions={};out->chunks={};out->runs={};out->bounds={};
      out->changes.clear();out->base.reset();
      out->report.vertices=out->report.indices=0;
    }
    size_t retained=out->cache->stats().bytes;
    auto retain=[&](size_t n,size_t width){
      if(retained>limits.retained_bytes||n>(limits.retained_bytes-retained)/width)
        throw std::length_error("Sculpt manifest retained byte limit exceeded");
      retained+=n*width;
    };
    retain(1,sizeof(State)+sizeof(SculptSurfaceChunks)+256);
    retain(Edges::n(out->edges.root),sizeof(Edges::Node)+128);
    retain(Positions::n(out->positions.root),sizeof(Positions::Node)+128);
    retain(Chunks::n(out->chunks.root),sizeof(Chunks::Node)+128);
    retain(Runs::n(out->runs.root),sizeof(Runs::Node)+128);
    retain(out->changes.capacity(),sizeof(std::pair<Int3,Chunk>));
    if(out->chunks.root)retain(1,out->chunks.root->payload_bytes);
    if(out->chunks.root)out->bounds=out->chunks.root->bounds;
    out->report.retained_bytes=retained;out->report.working_bytes=w.peak;
    w.stop();return out;
  }
};

SculptSurfaceChunks::SculptSurfaceChunks(std::shared_ptr<const State> s):state_(std::move(s)) {}
SculptSurfaceChunks::Ptr SculptSurfaceChunks::build(const Volume &v,SculptChunkLimits limits,Cancel cancel) {
  Work work{limits,cancel};work.validate();work.stop();
  auto cache=full_packets(v,work);
  auto state=State::compile(std::move(cache),limits,{}, {},work);
  return Ptr(new SculptSurfaceChunks(std::move(state)));
}
SculptSurfaceChunks::Ptr SculptSurfaceChunks::update(const Volume &v,Cancel cancel) const {
  return update(v,state_->limits,std::move(cancel));
}
SculptSurfaceChunks::Ptr SculptSurfaceChunks::update(const Volume &v,SculptChunkLimits limits,Cancel cancel) const {
  Work work{limits,cancel};work.validate();work.stop();
  if(state_->report.retained_bytes>limits.retained_bytes||state_->cache->stats().bytes>limits.extraction.bytes||
      state_->report.retained_bytes>limits.working_bytes||
      state_->report.vertices>limits.extraction.vertices||state_->report.indices>limits.extraction.indices||
      state_->cache->size()>limits.extraction.tiles||v.voxels().size()>limits.extraction.samples)
    throw std::length_error("Current sculpt owner exceeds the requested operation limits");
  const auto &source=*state_->cache->source_owner();
  const auto change=v.geometry_change(source.geometry_owner());
  const bool context=v.voxel_size()==source.voxel_size()&&v.band()==source.band();
  if(context&&change.kind==Volume::GeometryChange::Kind::Unchanged)
    return shared_from_this();
  work.charge(state_->report.retained_bytes);
  std::vector<Int3> changed;
  const bool local=context&&change.kind==Volume::GeometryChange::Kind::Local;
  auto cache=local?state_->cache->local_update(v,change.regions(),changed,work):full_packets(v,work);
  auto before=local&&
      representation()==Representation::Chunks?state_:std::shared_ptr<const State>{};
  auto state=State::compile(std::move(cache),limits,before,changed,
                            work);
  return Ptr(new SculptSurfaceChunks(std::move(state)));
}
SculptSurfaceChunks::Representation SculptSurfaceChunks::representation() const {return state_->representation;}
const SculptChunkReport &SculptSurfaceChunks::report() const {return state_->report;}
const LocalSurfaceCache::Owner &SculptSurfaceChunks::source_owner() const {return state_->cache->source_owner();}
const SculptChunkBounds &SculptSurfaceChunks::bounds() const {return state_->bounds;}
bool SculptSurfaceChunks::owns(const Chunk &chunk) const {
  if(!chunk)return false;
  const auto actual=state_->chunks.find(chunk->coordinate);
  return actual&&actual->get()==chunk.get()&&!actual->owner_before(chunk)&&!chunk.owner_before(*actual);
}
void SculptSurfaceChunks::for_each_chunk(const std::function<void(const Chunk &)> &fn,Cancel cancel) const {
  if(representation()!=Representation::Chunks)throw std::logic_error("Exact repair requires legacy surface materialization");
  Work w{state_->limits,std::move(cancel)};w.stop();
  state_->chunks.visit([&](const Int3 &,const Chunk &c){fn(c);},w);w.stop();
}
void SculptSurfaceChunks::for_each_run(const std::function<void(const SculptSurfaceRun &)> &fn,Cancel cancel) const {
  if(representation()!=Representation::Chunks)throw std::logic_error("Exact repair requires legacy surface traversal");
  Work work{state_->limits,std::move(cancel)};work.stop();
  state_->runs.visit([&](Int3,const auto &run){fn(run);},work);work.stop();
}
bool SculptSurfaceChunks::for_each_change(const Ptr &base,
    const std::function<void(Int3,const Chunk &)> &fn,Cancel cancel) const {
  Work w{state_->limits,std::move(cancel)};w.stop();
  if(!base)return false;
  if(base->state_==state_)return true;
  const auto expected=state_->base.lock();
  if(!expected||base->state_!=expected||representation()!=Representation::Chunks)return false;
  for(const auto &[key,chunk]:state_->changes) {w.tick();fn(key,chunk);}
  w.stop();return true;
}
void SculptSurfaceChunks::for_each_triangle(
    const std::function<void(const Chunk &,size_t,const std::array<Vec3,3> &,const std::array<Vec3,3> &)> &fn,
    Cancel cancel) const {
  Work w{state_->limits,cancel};w.stop();
  for_each_chunk([&](const Chunk &chunk){
    for(size_t t=0;t<chunk->triangles.size();++t) {
      w.tick();std::array<Vec3,3> p,n;
      for(size_t k=0;k<3;++k) {auto v=chunk->mesh.indices.at(3*t+k);p[k]=chunk->mesh.positions.at(v);n[k]=chunk->mesh.normals.at(v);}
      fn(chunk,t,p,n);
    }
  },cancel);w.stop();
}
void SculptSurfaceChunks::for_each_ordered_triangle(
    const std::function<void(const Chunk &,size_t,const std::array<Vec3,3> &,const std::array<Vec3,3> &)> &fn,
    Cancel cancel) const {
  if(representation()!=Representation::Chunks)throw std::logic_error("Exact repair requires legacy surface traversal");
  Work w{state_->limits,cancel};w.stop();
  for_each_run([&](const auto &run){
    for(size_t first=run.first;first<run.first+run.count;first+=3) {
      w.tick();std::array<Vec3,3> points,normals;
      for(size_t k=0;k<3;++k) {
        const auto vertex=run.chunk->mesh.indices.at(first+k);
        points[k]=run.chunk->mesh.positions.at(vertex);normals[k]=run.chunk->mesh.normals.at(vertex);
      }
      fn(run.chunk,first/3,points,normals);
    }
  },cancel);
  w.stop();
}
Mesh SculptSurfaceChunks::materialize(Cancel cancel) const {
  return materialize(state_->limits.working_bytes,std::move(cancel));
}
Mesh SculptSurfaceChunks::materialize(size_t working_bytes,Cancel cancel) const {
  auto limits=state_->limits;limits.working_bytes=std::min(limits.working_bytes,working_bytes);
  Work w{limits,std::move(cancel)};w.validate();w.stop();w.charge(state_->report.retained_bytes);
  if(representation()==Representation::ExactLegacyRepair) {
    LocalSurfaceCache::Tiles packets;
    state_->cache->tiles.visit([&](Int3 coordinate,const Tile &tile){
      w.charge(sizeof(std::pair<const Int3,Tile>)+128);packets.emplace(coordinate,tile);
    },w);
    // Tighten the existing legacy materializer's actual prospective envelope,
    // rather than allowing the retained owner's older, larger cap to win.
    auto legacy_limits=state_->limits.extraction;
    legacy_limits.bytes=std::min(legacy_limits.bytes,w.limits.working_bytes-w.bytes);
    return LocalSurfaceCache::materialize_packets(state_->cache->source_owner(),
        std::move(packets),legacy_limits,w.cancel);
  }
  struct Cursor {Chunk chunk;size_t triangle;};
  auto later=[](const Cursor &a,const Cursor &b){return a.chunk->triangles[a.triangle]>b.chunk->triangles[b.triangle];};
  w.charge(Chunks::n(state_->chunks.root),sizeof(Cursor));
  std::vector<Cursor> storage;storage.reserve(Chunks::n(state_->chunks.root));
  std::priority_queue<Cursor,std::vector<Cursor>,decltype(later)> queue(later,std::move(storage));
  state_->chunks.visit([&](const Int3 &,const Chunk &c){queue.push({c,0});},w);
  w.charge(state_->report.vertices,2*sizeof(Vec3));w.charge(state_->report.indices,sizeof(uint32_t));
  Mesh out;out.positions.reserve(state_->report.vertices);out.normals.reserve(state_->report.vertices);out.indices.reserve(state_->report.indices);
  std::map<Position,uint32_t> vertices;
  while(!queue.empty()) {
    w.tick();auto cursor=queue.top();queue.pop();const auto &mesh=cursor.chunk->mesh;
    for(size_t k=0;k<3;++k) {
      const auto v=mesh.indices.at(3*cursor.triangle+k);auto p=position(mesh.positions.at(v));
      auto found=vertices.find(p);
      if(found==vertices.end()) {
        if(out.positions.size()>=UINT32_MAX)throw std::length_error("Flattened sculpt vertex index overflow");
        w.charge(sizeof(std::pair<const Position,uint32_t>)+128);
        found=vertices.emplace(p,uint32_t(out.positions.size())).first;
        out.positions.push_back(mesh.positions.at(v));out.normals.push_back(mesh.normals.at(v));
      }
      out.indices.push_back(found->second);
    }
    if(++cursor.triangle<cursor.chunk->triangles.size())queue.push(std::move(cursor));
  }
  w.stop();return out;
}
} // namespace dome::detail
