// SPDX-License-Identifier: GPL-3.0-or-later
// Schedule, edge-length hysteresis and valence-improving swaps informed by
// VCGLib isotropic_remeshing.h, Copyright(C)2004-2017 Visual Computing Lab,
// ISTI-CNR, GPL-2.0-or-later. Native transactional/chart-preserving
// integration.
#include "dome/remesh.hpp"
#include "remesh-surface.hpp"
#include <algorithm>
#include <bit>
#include <limits>
#include <map>
#include <numeric>
#include <set>
namespace dome {
namespace {
using Edge = std::array<uint32_t, 2>;
Edge edge(uint32_t a, uint32_t b) { return {std::min(a, b), std::max(a, b)}; }
using Point = std::array<uint32_t, 3>;
Point point(Vec3 p) {
  return {p.x == 0 ? 0 : std::bit_cast<uint32_t>(p.x),
          p.y == 0 ? 0 : std::bit_cast<uint32_t>(p.y),
          p.z == 0 ? 0 : std::bit_cast<uint32_t>(p.z)};
}
using GeometricEdge = std::array<Point, 2>;
GeometricEdge geometric(Vec3 a, Vec3 b) {
  auto x = point(a), y = point(b);
  return {std::min(x, y), std::max(x, y)};
}
struct Vertex {
  Vec3 p{}, n{};
  std::array<float, 2> uv{};
  float target = 0;
  bool pinned = false;
  uint64_t identity = 0;
};
struct Face {
  std::array<uint32_t, 3> v{};
  uint32_t material = 0, chart = 0;
  bool live = true;
};
double parameter_area(std::span<const std::array<float,2>> uv,const Face &face){
  const auto a=uv[face.v[0]],b=uv[face.v[1]],c=uv[face.v[2]];
  return (double(b[0])-a[0])*(double(c[1])-a[1])-(double(b[1])-a[1])*(double(c[0])-a[0]);
}
bool parameter_break(const Mesh &mesh,std::span<const std::array<float,2>> uv,
                     const Edge &shared,const Face &first,const Face &second){
  if(uv.empty())return false;
  const auto a=parameter_area(uv,first),b=parameter_area(uv,second);
  if((a==0)!=(b==0)||(a!=0&&b!=0&&std::signbit(a)!=std::signbit(b)))return true;
  const auto other=[&](const Face &face){
    return *std::ranges::find_if(face.v,[&](auto v){return v!=shared[0]&&v!=shared[1];});
  };
  const auto origin=mesh.positions[shared[0]];
  const auto delta=[&](uint32_t v){
    const auto p=mesh.positions[v];
    return std::array{double(p.x)-origin.x,double(p.y)-origin.y,double(p.z)-origin.z};
  };
  const auto scalar=[](const auto &a,const auto &b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
  const auto c=other(first),d=other(second);
  const auto x=delta(shared[1]),y=delta(c),z=delta(d);
  const auto xx=scalar(x,x),xy=scalar(x,y),yy=scalar(y,y),xz=scalar(x,z),yz=scalar(y,z);
  const auto determinant=xx*yy-xy*xy;
  if(determinant<=1e-16*xx*yy)return true;
  const auto u=(yy*xz-xy*yz)/determinant,v=(xx*yz-xy*xz)/determinant;
  const auto residual=std::hypot(z[0]-u*x[0]-v*y[0],z[1]-u*x[1]-v*y[1],z[2]-u*x[2]-v*y[2]);
  // At a bend the remesher projects onto the actual curved source. The
  // planar case can retain the complete affine field by keeping this edge.
  if(residual>1e-5*std::sqrt(std::max({xx,yy,scalar(z,z)})))return false;
  for(size_t axis=0;axis<2;++axis){
    const double s=uv[shared[0]][axis],t=uv[shared[1]][axis],p=uv[c][axis],q=uv[d][axis];
    const double predicted=s+u*(t-s)+v*(p-s);
    if(std::abs(predicted-q)>2e-6*std::max({1.,std::abs(t-s),std::abs(p-s),std::abs(q-s)}))
      return true;
  }
  return false;
}
struct Use {
  uint32_t face = 0;
  uint8_t corner = 0;
};
struct Adjacency {
  std::map<Edge, std::vector<Use>> edges;
  std::vector<std::set<uint32_t>> neighbors;
  std::vector<std::vector<uint32_t>> faces;
};
struct Dsu {
  std::vector<uint32_t> p;
  explicit Dsu(size_t n) : p(n) { std::iota(p.begin(), p.end(), 0); }
  uint32_t root(uint32_t x) {
    while (p[x] != x) {
      p[x] = p[p[x]];
      x = p[x];
    }
    return x;
  }
  void join(uint32_t a, uint32_t b) { p[root(a)] = root(b); }
};
struct Worker {
  const Mesh &source;
  const RemeshOptions &o;
  SurfaceQuery query;
  std::optional<detail::RemeshSurface> projection;
  std::vector<detail::retopo_surface::ChartPoint> requests;
  std::vector<detail::RemeshProjection> replies;
  static constexpr size_t batch_capacity=detail::retopo_surface::chart_batch_capacity;
  std::vector<Vertex> vertices;
  std::vector<Face> faces;
  std::set<Edge> protected_edges, seams;
  std::vector<uint32_t> source_charts;
  std::vector<Vec3> source_normals;
  size_t operations = 0, edge_visits = 0, projection_tests = 0;
  uint64_t next_identity = 0;
  RemeshResult result;
  Worker(const Mesh &s, const RemeshOptions &options)
      : source(s), o(options), query(s, options.cancelled) {}
  void stop() const {
    if (o.cancelled && o.cancelled())
      throw std::runtime_error("Remeshing cancelled");
  }
  void visit() {
    if (++edge_visits > o.max_edge_visits)
      throw std::length_error("Remesh edge work budget exceeded");
    if (edge_visits % 128 == 0)
      stop();
  }
  void operation() {
    stop();
    if (++operations > o.max_operations)
      throw std::length_error("Remesh operation budget exceeded");
  }
  Vec3 normal(const Face &f) const {
    return cross(vertices[f.v[1]].p - vertices[f.v[0]].p,
                 vertices[f.v[2]].p - vertices[f.v[0]].p);
  }
  Adjacency adjacency() {
    stop();
    Adjacency out;
    out.neighbors.resize(vertices.size());
    out.faces.resize(vertices.size());
    for (uint32_t t = 0; t < faces.size(); t++)
      if (faces[t].live) {
        auto &f = faces[t];
        for (uint8_t k = 0; k < 3; k++) {
          visit();
          auto a = f.v[k], b = f.v[(k + 1) % 3];
          out.edges[edge(a, b)].push_back({t, k});
          out.neighbors[a].insert(b);
          out.neighbors[b].insert(a);
          out.faces[a].push_back(t);
        }
      }
    return out;
  }
  std::vector<bool> fixed(const Adjacency &a) const {
    std::vector<bool> out(vertices.size());
    for (size_t i = 0; i < vertices.size(); i++)
      out[i] = vertices[i].pinned;
    for (auto &[e, use] : a.edges)
      if (use.size() != 2 || protected_edges.contains(e)) {
        out[e[0]] = out[e[1]] = true;
      }
    return out;
  }
  void request(Vec3 p,uint32_t chart,Vec3 expected){
    requests.push_back({p,normalized(expected),chart,true});
  }
  uint32_t projection_budget()const{
    const auto remaining=std::max<size_t>(1,o.max_projection_triangle_tests-projection_tests);
    return uint32_t(std::min(remaining,source_charts.size()));
  }
  void dispatch(){
    stop();
    replies.resize(requests.size());
    projection->project(requests,replies,projection_budget(),o.cancelled);
    requests.clear();
  }
  const SurfaceHit &projected_hit(const detail::RemeshProjection &reply){
    stop();
    if(reply.visits>o.max_projection_triangle_tests-projection_tests)
      throw std::length_error("Remesh projection work budget exceeded");
    projection_tests+=reply.visits;
    if(!reply.hit)throw std::runtime_error("No eligible source surface triangle");
    if(reply.hit->distance>o.maximum_projection_distance)
      throw std::runtime_error("Remesh source projection exceeds distance bound");
    return *reply.hit;
  }
  Vertex projected(const detail::RemeshProjection &reply,float target){
    const auto &h=projected_hit(reply);
    Vertex v;
    v.p = h.position;
    v.n = h.normal;
    v.target = target;
    if (!source.uv.empty())
      for (size_t k = 0; k < 3; k++)
        for (size_t j = 0; j < 2; j++)
          v.uv[j] += source.uv[source.indices[h.triangle * 3 + k]][j] *
                     h.barycentric[k];
    return v;
  }
  bool shape_points(const std::array<Vec3, 3> &p, Vec3 old) const {
    const auto n = cross(p[1] - p[0], p[2] - p[0]);
    const double area2 = dot(n, n), old2 = dot(old, old);
    double magnitude = 0, edge_length = 0;
    for (size_t i = 0; i < 3; ++i) {
      magnitude = std::max({magnitude, std::abs(double(p[i].x)),
                            std::abs(double(p[i].y)), std::abs(double(p[i].z))});
      const auto &a = p[i], &b = p[(i + 1) % 3];
      edge_length = std::max(edge_length, std::hypot(double(b.x) - a.x,
                               double(b.y) - a.y, double(b.z) - a.z));
    }
    // A positive but extremely thin triangle can be dominated by coordinate
    // quantization after a translated/sheared projection. Its normal may turn
    // sideways despite a locally positive signed area. Keep the old topology
    // whenever the candidate's area is not resolvable in the actual F32 frame.
    const double epsilon = std::numeric_limits<float>::epsilon();
    const double rounding =
        8 * epsilon * (magnitude * edge_length + edge_length * edge_length) +
        8 * epsilon * epsilon * magnitude * magnitude;
    return area2 > std::max(1e-20, 16 * rounding * rounding) &&
           std::isfinite(area2) && dot(n, old) > std::sqrt(area2 * old2) * .1;
  }
  bool shape(std::array<uint32_t, 3> ids, Vec3 old,
             std::optional<std::pair<uint32_t, Vec3>> replacement = {}) const {
    std::array<Vec3, 3> p;
    for (size_t k = 0; k < 3; ++k)
      p[k] = replacement && replacement->first == ids[k]
                 ? replacement->second : vertices[ids[k]].p;
    return shape_points(p, old);
  }
  void validate(const Adjacency &a) {
    for (auto &[e, uses] : a.edges) {
      visit();
      if (uses.size() > 2)
        throw std::runtime_error("Remesh generated nonmanifold edge");
      if (uses.size() == 2) {
        auto u = uses[0], v = uses[1];
        if (faces[u.face].v[u.corner] != faces[v.face].v[(v.corner + 1) % 3])
          throw std::runtime_error("Remesh generated inconsistent winding");
      }
    }
    std::set<std::array<uint32_t, 3>> unique;
    for (auto &f : faces)
      if (f.live) {
        auto sorted = f.v;
        std::sort(sorted.begin(), sorted.end());
        if (sorted[0] == sorted[1] || sorted[1] == sorted[2] ||
            !unique.insert(sorted).second || dot(normal(f), normal(f)) < 1e-20f)
          throw std::runtime_error(
              "Remesh generated duplicate/degenerate faces");
      }
    for (uint32_t v = 0; v < vertices.size(); v++)
      if (!a.faces[v].empty()) {
        stop();
        std::set<uint32_t> pending = {a.faces[v][0]}, seen;
        while (!pending.empty()) {
          auto t = *pending.begin();
          pending.erase(pending.begin());
          if (!seen.insert(t).second)
            continue;
          auto &f = faces[t];
          for (size_t k = 0; k < 3; k++)
            if (f.v[k] == v || f.v[(k + 1) % 3] == v)
              for (auto use : a.edges.at(edge(f.v[k], f.v[(k + 1) % 3])))
                if (!seen.contains(use.face))
                  pending.insert(use.face);
        }
        if (seen.size() != a.faces[v].size())
          throw std::runtime_error(
              "Remesh input/result has disconnected vertex face fans");
      }
  }
  static Vec3 split_midpoint(const Vertex &a,const Vertex &b){
    return point(b.p)<point(a.p)?b.p+(a.p-b.p)*.5f:a.p+(b.p-a.p)*.5f;
  }
  void split_pass(){
    auto a=adjacency();
    std::map<std::pair<GeometricEdge,std::array<uint64_t,2>>,std::vector<Edge>> groups;
    for(const auto &[e,use]:a.edges) {
      const auto &x=vertices[e[0]], &y=vertices[e[1]];
      groups[{geometric(x.p,y.p),{std::min(x.identity,y.identity),std::max(x.identity,y.identity)}}].push_back(e);
    }
    std::set<uint32_t> busy;
    const auto available=[&](const std::vector<Edge> &group){
      return std::ranges::none_of(group,[&](Edge e){
        return std::ranges::any_of(a.edges.at(e),[&](Use u){return busy.contains(u.face);});
      });
    };
    const auto projects=[&](Edge e){return !protected_edges.contains(e)&&a.edges.at(e).size()==2;};
    struct Proposal {
      const std::vector<Edge> *group;
      size_t first_projection;
    };
    std::vector<Proposal> proposals;
    auto apply=[&]{
      dispatch();
      for(const auto &[group,first_projection]:proposals){
        if(!available(*group))continue;
        if(vertices.size()+group->size()>o.max_vertices||faces.size()+group->size()*2>o.max_triangles)
          throw std::length_error("Remesh split resource budget exceeded");
        size_t projected_index=first_projection;
        bool valid=true;
        // All attribute copies of one geometric boundary edge split together.
        std::vector<std::pair<Edge,Vertex>> additions;
        for(auto e:*group){
          const auto &x=vertices[e[0]],&y=vertices[e[1]];
          const float target=(x.target+y.target)*.5f;
          Vertex v;
          if(projects(e))v=projected(replies.at(projected_index++),target);
          else {
            v.p=split_midpoint(x,y);
            v.n=normalized(x.n+y.n);
            v.target=target;
            for(size_t axis=0;axis<2;++axis)v.uv[axis]=(x.uv[axis]+y.uv[axis])*.5f;
          }
          for(auto use:a.edges.at(e)){
            const auto &old=faces[use.face];
            const auto n=normal(old);
            const auto p0=vertices[old.v[use.corner]].p,p1=vertices[old.v[(use.corner+1)%3]].p,
                       pc=vertices[old.v[(use.corner+2)%3]].p;
            if(!shape_points({p0,v.p,pc},n)||!shape_points({v.p,p1,pc},n)){
              valid=false;
              break;
            }
          }
          additions.push_back({e,v});
        }
        if(!valid)continue;
        const auto identity=o.vertex_ids.empty()?0:++next_identity;
        for(auto &[e,v]:additions){
          operation();
          v.identity=identity;
          const auto middle=uint32_t(vertices.size());
          vertices.push_back(v);
          if(protected_edges.erase(e)){
            protected_edges.insert(edge(e[0],middle));
            protected_edges.insert(edge(middle,e[1]));
          }
          if(seams.erase(e)){
            seams.insert(edge(e[0],middle));
            seams.insert(edge(middle,e[1]));
          }
          for(auto use:a.edges.at(e)){
            auto old=faces[use.face];
            busy.insert(use.face);
            const auto first=old.v[use.corner],second=old.v[(use.corner+1)%3],third=old.v[(use.corner+2)%3];
            faces[use.face].v={first,middle,third};
            old.v={middle,second,third};
            faces.push_back(old);
          }
          ++result.splits;
        }
      }
      proposals.clear();
    };
    for(const auto &[key,group]:groups){
      visit();
      if(!available(group))continue;
      float target=INFINITY;
      for(auto e:group)
        target=std::min(target,(vertices[e[0]].target+vertices[e[1]].target)*.5f);
      const auto first=group.front();
      if(length(vertices[first[0]].p-vertices[first[1]].p)<=target*(4.f/3))continue;
      proposals.push_back({&group,requests.size()});
      for(auto e:group)if(projects(e)){
        const auto &face=faces[a.edges.at(e)[0].face];
        request(split_midpoint(vertices[e[0]],vertices[e[1]]),face.chart,normal(face));
      }
      if(proposals.size()==batch_capacity||requests.size()>=batch_capacity)apply();
    }
    apply();
  }
  void collapse_pass() {
    auto a = adjacency();
    auto locked = fixed(a);
    std::set<uint32_t> busy;
    const auto conflicts=[&](const std::set<uint32_t> &incident){
      return std::ranges::any_of(incident,[&](uint32_t face){
        return std::ranges::any_of(faces[face].v,[&](uint32_t v){return busy.contains(v);});
      });
    };
    struct Proposal {Edge edge;std::set<uint32_t> incident;};
    std::vector<Proposal> proposals;
    constexpr size_t max_pending_faces=32'768;
    size_t pending_faces=0;
    auto apply=[&]{
      dispatch();
      for(size_t index=0;index<proposals.size();++index){
        const auto &[edge,incident]=proposals[index];
        const auto [aa,bb]=edge;
        if(busy.contains(aa)||busy.contains(bb)||conflicts(incident))continue;
        auto p=projected(replies[index],(vertices[aa].target+vertices[bb].target)*.5f);
        p.identity=vertices[aa].identity;
        bool okay=true;
        std::set<std::array<uint32_t, 3>> candidate;
        for (auto t : incident) {
          auto f = faces[t];
          bool both = std::find(f.v.begin(), f.v.end(), aa) != f.v.end() &&
                      std::find(f.v.begin(), f.v.end(), bb) != f.v.end();
          if (both)
            continue;
          for (auto &v : f.v)
            if (v == bb)
              v = aa;
          if (!shape(f.v, normal(faces[t]), std::pair{aa, p.p})) {
            okay = false;
            break;
          }
          auto sorted = f.v;
          std::sort(sorted.begin(), sorted.end());
          if (!candidate.insert(sorted).second) {
            okay = false;
            break;
          }
        }
        if (!okay)
          continue;
        operation();
        vertices[aa] = p;
        for (auto t : incident) {
          auto &f = faces[t];
          bool both = std::find(f.v.begin(), f.v.end(), aa) != f.v.end() &&
                      std::find(f.v.begin(), f.v.end(), bb) != f.v.end();
          if (both)
            f.live = false;
          else
            for (auto &v : f.v)
              if (v == bb)
                v = aa;
          for (auto v : f.v)
            busy.insert(v);
        }
        busy.insert(bb);
        ++result.collapses;
      }
      proposals.clear();
      pending_faces=0;
    };
    for (auto &[e, use] : a.edges) {
      visit();
      auto aa = e[0], bb = e[1];
      if (use.size() != 2 || locked[aa] || locked[bb] || busy.contains(aa) ||
          busy.contains(bb))
        continue;
      if (length(vertices[aa].p - vertices[bb].p) >=
          (vertices[aa].target + vertices[bb].target) * .4f)
        continue;
      std::set<uint32_t> shared;
      std::set_intersection(a.neighbors[aa].begin(), a.neighbors[aa].end(),
                            a.neighbors[bb].begin(), a.neighbors[bb].end(),
                            std::inserter(shared, shared.end()));
      std::set<uint32_t> opposite;
      for (auto u : use)
        for (auto v : faces[u.face].v)
          if (v != aa && v != bb)
            opposite.insert(v);
      if (shared != opposite || opposite.size() != 2)
        continue; // Manifold link condition.
      uint32_t chart = faces[use[0].face].chart;
      std::set<uint32_t> incident(a.faces[aa].begin(), a.faces[aa].end());
      incident.insert(a.faces[bb].begin(), a.faces[bb].end());
      if(std::ranges::any_of(incident,[&](uint32_t face){return faces[face].chart!=chart;})||
          conflicts(incident))continue;
      request((vertices[aa].p+vertices[bb].p)*.5f,chart,
              normal(faces[use[0].face])+normal(faces[use[1].face]));
      pending_faces+=incident.size();
      proposals.push_back({e,std::move(incident)});
      if(proposals.size()==batch_capacity||pending_faces>=max_pending_faces)apply();
    }
    apply();
  }
  void flip_pass() {
    auto a = adjacency();
    auto locked = fixed(a);
    std::set<uint32_t> busy;
    struct Proposal {uint32_t first,second;std::array<uint32_t,3> a,b;};
    std::vector<Proposal> proposals;
    auto apply=[&]{
      dispatch();
      for(size_t index=0;index<proposals.size();++index){
        const auto &[first,second,a,b]=proposals[index];
        if(busy.contains(first)||busy.contains(second))continue;
        projected_hit(replies[index]);
        operation();
        faces[first].v=a;
        faces[second].v=b;
        busy.insert(first);
        busy.insert(second);
        ++result.flips;
      }
      proposals.clear();
    };
    for (auto &[e, use] : a.edges) {
      visit();
      if (use.size() != 2 || protected_edges.contains(e))
        continue;
      auto u = use[0], v = use[1];
      if (busy.contains(u.face) || busy.contains(v.face))
        continue;
      auto f = faces[u.face], g = faces[v.face];
      if (f.chart != g.chart || f.material != g.material)
        continue;
      uint32_t aa = f.v[u.corner], bb = f.v[(u.corner + 1) % 3],
               c = f.v[(u.corner + 2) % 3], d = g.v[(v.corner + 2) % 3];
      if (c == d || a.edges.contains(edge(c, d)))
        continue;
      auto ideal = [&](uint32_t i) { return locked[i] ? 4 : 6; };
      auto cost = [&](uint32_t i, int delta) {
        const auto x = int64_t(a.neighbors[i].size()) + delta - ideal(i);
        return x * x;
      };
      const auto before = cost(aa, 0) + cost(bb, 0) + cost(c, 0) + cost(d, 0),
                 after = cost(aa, -1) + cost(bb, -1) + cost(c, 1) + cost(d, 1);
      if (after >= before)
        continue;
      std::array<uint32_t, 3> nf = {c, d, bb}, ng = {d, c, aa};
      if (!shape(nf, normal(f)) || !shape(nf, normal(g)) ||
          !shape(ng, normal(f)) || !shape(ng, normal(g)))
        continue;
      auto midpoint = (vertices[c].p + vertices[d].p) * .5f;
      request(midpoint,f.chart,normal(f)+normal(g));
      proposals.push_back({u.face,v.face,nf,ng});
      if(proposals.size()==batch_capacity)apply();
    }
    apply();
  }
  void relax_pass(){
    auto a=adjacency();
    const auto locked=fixed(a);
    const auto previous=vertices;
    struct Move {uint32_t vertex;Vec3 position;uint32_t chart;};
    std::vector<Move> moves;
    auto apply=[&]{
      dispatch();
      for(size_t index=0;index<moves.size();++index){
        const auto &[i,p,chart]=moves[index];
        Vec3 expected{};
        for(auto face:a.faces[i])expected+=normal(faces[face]);
        expected=normalized(expected);
        const auto &first=replies[index];
        // If the closest point in the whole chart passes the current facing
        // test, the filtered search has the same winner (including ties).
        // Earlier accepted moves can turn the facing direction on a fold.
        // Search such exceptions on the same device with the actual direction.
        const auto *reply=&first;
        detail::RemeshProjection filtered;
        if(first.hit&&!(dot(source_normals[first.hit->triangle],expected)>.1f)){
          const detail::retopo_surface::ChartPoint point{p,expected,chart,true};
          projection->project(std::span(&point,1),std::span(&filtered,1),projection_budget(),o.cancelled);
          reply=&filtered;
        }
        auto v=projected(*reply,previous[i].target);
        v.identity=vertices[i].identity;
        const auto valid=[&](uint32_t f){return shape(faces[f].v,normal(faces[f]),std::pair{i,v.p});};
        if(std::ranges::all_of(a.faces[i],valid)&&length(v.p-vertices[i].p)>1e-10f){
          operation();
          vertices[i]=v;
          ++result.relaxed_vertices;
        }
      }
      moves.clear();
    };
    for(uint32_t i=0;i<vertices.size();++i){
      stop();
      if(locked[i]||a.faces[i].empty()||a.neighbors[i].empty())continue;
      const auto chart=faces[a.faces[i][0]].chart;
      if(std::ranges::any_of(a.faces[i],[&](uint32_t face){return faces[face].chart!=chart;}))continue;
      Vec3 average{};
      for(auto other:a.neighbors[i])average+=previous[other].p;
      const auto p=previous[i].p;
      const auto moved=p+(average/float(a.neighbors[i].size())-p)*o.relax_strength;
      moves.push_back({i,moved,chart});
      requests.push_back({moved,{},chart,false});
      if(moves.size()==batch_capacity)apply();
    }
    apply();
  }
};
} // namespace
RemeshResult remesh_triangles(const Mesh &source, const RemeshOptions &o,
                              std::span<const uint32_t> materials,
                              std::span<const float> targets) {
  if (o.cancelled && o.cancelled())
    throw std::runtime_error("Remeshing cancelled");
  if (!std::isfinite(o.target_length) || o.target_length < 1e-5f ||
      o.target_length > 100 || o.iterations > 50 ||
      !std::isfinite(o.adaptivity) || o.adaptivity < 0 || o.adaptivity > 16 ||
      !std::isfinite(o.feature_angle_degrees) || o.feature_angle_degrees < 0 ||
      o.feature_angle_degrees > 180 || !std::isfinite(o.relax_strength) ||
      o.relax_strength < 0 || o.relax_strength > 1 ||
      !std::isfinite(o.maximum_projection_distance) ||
      o.maximum_projection_distance < 0 ||
      o.maximum_projection_distance > 100 || !o.max_vertices ||
      o.max_vertices > 2'000'000 || !o.max_triangles ||
      o.max_triangles > 2'000'000 || !o.max_operations ||
      o.max_operations > 2'000'000 || !o.max_edge_visits ||
      o.max_edge_visits > 200'000'000 || !o.max_projection_triangle_tests ||
      o.max_projection_triangle_tests > 200'000'000)
    throw std::invalid_argument("Invalid remeshing options");
  source.validate();
  auto report = inspect_mesh(source, o.cancelled);
  if (report.degenerate_triangles || report.duplicate_triangles ||
      report.nonmanifold_edges || report.inconsistent_edges)
    throw std::runtime_error(
        "Remeshing requires consistently oriented manifold triangles");
  if (source.positions.size() > o.max_vertices ||
      source.indices.size() / 3 > o.max_triangles)
    throw std::length_error("Remesh input exceeds resource budget");
  if ((!materials.empty() && materials.size() != source.indices.size() / 3) ||
      (!targets.empty() && targets.size() != source.positions.size()) ||
      (!o.vertex_ids.empty() && o.vertex_ids.size() != source.positions.size()) ||
      (!o.parameter_uv.empty() && o.parameter_uv.size() != source.positions.size()))
    throw std::invalid_argument("Remesh material, target or vertex attribute count mismatch");
  Worker w(source, o);
  w.vertices.resize(source.positions.size());
  for (size_t i = 0; i < source.positions.size(); i++) {
    if((i&1023)==0)w.stop();
    if(!o.parameter_uv.empty()&&
       (!std::isfinite(o.parameter_uv[i][0])||!std::isfinite(o.parameter_uv[i][1])))
      throw std::invalid_argument("Nonfinite remesh parameter coordinate");
    auto &v = w.vertices[i];
    v.p = source.positions[i];
    v.n = source.normals[i];
    if (!o.vertex_ids.empty()) {
      v.identity=o.vertex_ids[i];
      if (!v.identity || v.identity>UINT64_MAX-o.max_operations)
        throw std::invalid_argument("Remesh vertex identity exceeds its allocation range");
      w.next_identity=std::max(w.next_identity,v.identity);
    }
    if (!source.uv.empty())
      v.uv = source.uv[i];
    v.pinned = !source.uv_pins.empty() && source.uv_pins[i];
    v.target = targets.empty() ? o.target_length : targets[i];
    if (!std::isfinite(v.target) || v.target < 1e-5f || v.target > 100)
      throw std::invalid_argument(
          "Remesh target field outside finite length bounds");
  }
  for (uint32_t t = 0; t < source.indices.size() / 3; t++) {
    Face f;
    for (size_t k = 0; k < 3; k++) {
      f.v[k] = source.indices[t * 3 + k];
      if (!source.uv_seams.empty() && source.uv_seams[t * 3 + k])
        w.seams.insert(edge(f.v[k], source.indices[t * 3 + (k + 1) % 3]));
    }
    f.material = materials.empty() ? 0 : materials[t];
    w.faces.push_back(f);
  }
  auto original = w.adjacency();
  w.validate(original);
  Dsu charts(w.faces.size());
  float cosine =
      std::cos(o.feature_angle_degrees * 3.14159265358979323846f / 180);
  std::vector<float> curvature(w.vertices.size());
  for (auto &[e, use] : original.edges) {
    w.visit();
    bool barrier = use.size() != 2 || w.seams.contains(e);
    if (use.size() == 2) {
      auto n = normalized(w.normal(w.faces[use[0].face])),
           m = normalized(w.normal(w.faces[use[1].face]));
      float alignment = std::clamp(dot(n, m), -1.f, 1.f);
      auto bend = std::acos(alignment) / 3.14159265358979323846f;
      curvature[e[0]] = std::max(curvature[e[0]], bend);
      curvature[e[1]] = std::max(curvature[e[1]], bend);
      const auto &first=w.faces[use[0].face],&second=w.faces[use[1].face];
      barrier |= alignment < cosine || first.material != second.material ||
                 parameter_break(source,o.parameter_uv,e,first,second);
    }
    if (barrier)
      w.protected_edges.insert(e);
    else
      charts.join(use[0].face, use[1].face);
  }
  w.source_charts.resize(w.faces.size());
  w.source_normals.resize(w.faces.size());
  for (uint32_t t = 0; t < w.faces.size(); t++) {
    w.faces[t].chart = charts.root(t);
    w.source_charts[t] = w.faces[t].chart;
    w.source_normals[t] = normalized(w.normal(w.faces[t]));
  }
  w.projection.emplace(w.query,w.source_charts,w.source_normals);
  if (targets.empty())
    for (size_t i = 0; i < w.vertices.size(); i++)
      w.vertices[i].target =
          o.target_length *
          std::max(.25f, 1 / (1 + o.adaptivity * curvature[i]));
  for (unsigned pass = 0; pass < o.iterations; pass++) {
    w.stop();
    if (o.split)
      w.split_pass();
    if (o.collapse)
      w.collapse_pass();
    if (o.flip)
      w.flip_pass();
    if (o.relax && o.relax_strength > 0)
      w.relax_pass();
    w.validate(w.adjacency());
  }
  std::map<uint32_t, uint32_t> packed;
  const auto write_provenance=[&]{
    w.dispatch();
    for(size_t index=0;index<w.replies.size();++index){
      const auto &hit=w.projected_hit(w.replies[index]);
      w.result.source_corners.push_back({hit.triangle,hit.barycentric});
    }
  };
  for (auto &f : w.faces)
    if (f.live) {
      w.stop();
      w.result.materials.push_back(f.material);
      const auto direction=w.normal(f);
      for (auto old : f.v) {
        auto [it, added] =
            packed.emplace(old, uint32_t(w.result.mesh.positions.size()));
        auto &v = w.vertices[old];
        if (added) {
          w.result.mesh.positions.push_back(v.p);
          w.result.mesh.normals.push_back(v.n);
          if (!o.vertex_ids.empty()) w.result.vertex_ids.push_back(v.identity);
          if (!source.uv.empty())
            w.result.mesh.uv.push_back(v.uv);
          w.result.mesh.uv_pins.push_back(v.pinned);
        }
        w.result.mesh.indices.push_back(it->second);
        w.request(v.p,f.chart,direction);
        if(w.requests.size()==Worker::batch_capacity)write_provenance();
      }
      for (size_t k = 0; k < 3; k++)
        w.result.mesh.uv_seams.push_back(
            w.seams.contains(edge(f.v[k], f.v[(k + 1) % 3])));
    }
  write_provenance();
  w.result.mesh.validate();
  auto final = inspect_mesh(w.result.mesh, o.cancelled);
  if (final.degenerate_triangles || final.duplicate_triangles ||
      final.nonmanifold_edges || final.inconsistent_edges ||
      final.components != report.components ||
      (report.closed_manifold() && !final.closed_manifold()))
    throw std::runtime_error(
        "Remesh result failed geometric topology preservation");
  w.stop();
  w.result.source_charts=std::move(w.source_charts);
  return std::move(w.result);
}
} // namespace dome
