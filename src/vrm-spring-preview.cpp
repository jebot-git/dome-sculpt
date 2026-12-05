// SPDX-License-Identifier: GPL-3.0-or-later
#include "vrm-spring-preview.hpp"
#include "vrm-spring-data.hpp"

namespace dome {
size_t ImportedVrmSpringBone::storage_bytes() const {
  size_t bytes = sizeof(*this) + colliders.capacity() * sizeof(ImportedVrmSpringCollider)
      + collider_groups.capacity() * sizeof(std::vector<uint32_t>)
      + chains.capacity() * sizeof(ImportedVrmSpringChain);
  for (const auto &group : collider_groups) bytes += group.capacity() * sizeof(uint32_t);
  for (const auto &chain : chains)
    bytes += chain.segments.capacity() * sizeof(ImportedVrmSpringSegment)
        + chain.collider_groups.capacity() * sizeof(uint32_t);
  return bytes;
}

namespace detail {
namespace {
AffineVector operator+(AffineVector a, AffineVector b) { return {a[0]+b[0], a[1]+b[1], a[2]+b[2]}; }
AffineVector operator-(AffineVector a, AffineVector b) { return {a[0]-b[0], a[1]-b[1], a[2]-b[2]}; }
AffineVector operator*(AffineVector v, double s) { return {v[0]*s, v[1]*s, v[2]*s}; }
double dot3(AffineVector a, AffineVector b) { return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]; }
double norm(AffineVector v) { return std::hypot(v[0], v[1], v[2]); }
AffineVector direction(AffineVector v, AffineVector fallback = {}) {
  const auto magnitude = norm(v);
  return magnitude > 0 ? v * (1.0 / magnitude) : fallback;
}
AffineVector vector(Vec3 v) { return {v.x, v.y, v.z}; }
Vec3 narrow(AffineVector v) { return {float(v[0]), float(v[1]), float(v[2])}; }

double instance_scale(const AffineTransform &frame) {
  const auto x = frame.direction({1, 0, 0});
  const auto y = frame.direction({0, 1, 0});
  const auto z = frame.direction({0, 0, 1});
  const double scale = norm(x);
  const double tolerance = 3e-6 * scale;
  if (frame.orientation() != AffineOrientation::Preserving ||
      std::abs(norm(y) - scale) > tolerance || std::abs(norm(z) - scale) > tolerance ||
      std::abs(dot3(x,y)) > tolerance * scale || std::abs(dot3(x,z)) > tolerance * scale ||
      std::abs(dot3(y,z)) > tolerance * scale)
    throw std::invalid_argument("VRM spring preview requires a positive uniform avatar placement");
  return scale;
}

AffineVector project_tail(AffineVector head, AffineVector candidate, AffineVector axis, double length) {
  return head + direction(candidate - head, axis) * length;
}

AffineVector collide(AffineVector candidate, const ImportedVrmSpringCollider &collider,
                    const AffineTransform &world, double radius, AffineVector fallback) {
  const auto offset = world.point(vector(collider.offset));
  auto closest = offset;
  if (collider.tail) {
    const auto segment = world.point(vector(*collider.tail)) - offset;
    const auto squared = dot3(segment, segment);
    if (squared > 0)
      closest = closest + segment * std::clamp(dot3(candidate-offset, segment)/squared, 0., 1.);
  }
  const auto separation = candidate - closest;
  const auto distance = norm(separation);
  if (distance >= radius) return candidate;
  return closest + direction(separation, fallback) * radius;
}
}

SourceRestPose VrmSpringPreview::step(const SourceRestGraph &graph, SourceRestPose pose,
    const AffineTransform &placement, double seconds, const std::function<bool()> &cancelled,
    const ImportedVrmSpringBone *refitted) {
  const auto *spring = refitted ? refitted : graph.model->asset->vrm_spring_bone.get();
  if (!spring) return pose;
  if (!std::isfinite(seconds) || seconds < 0)
    throw std::invalid_argument("VRM spring preview needs a finite nonnegative step");
  if (seconds == 0) return pose;
  const auto count = graph.parents.size();
  if (graph.rest_local.size() != count || graph.rest_world.size() != count ||
      pose.local.size() != count || pose.world.size() != count)
    throw std::invalid_argument("VRM springs require complete original node poses");
  const double scale = instance_scale(placement);
  const auto placement_inverse = placement.inverse();
  const bool same_rig = graph.instance == instance_ && model_.lock() == graph.model &&
      parents_ == graph.parents && rest_local_ == graph.rest_local;
  auto next = same_rig ? tails_ : std::vector<Tail>(count);
  size_t work = 0;
  const auto tick = [&] {
    if (++work > 8000000) throw std::length_error("VRM spring step exceeds dependency work bound");
    if ((work & 255) == 1 && cancelled && cancelled())
      throw std::runtime_error("VRM spring preview cancelled");
  };

  struct Pair {
    const ImportedVrmSpringChain *chain = nullptr;
    const ImportedVrmSpringSegment *segment = nullptr;
  };
  std::vector<Pair> pairs(count);
  for (const auto &chain : spring->chains) {
    tick();
    for (const auto &segment : chain.segments) {
      tick();
      pairs.at(segment.head.node) = {&chain, &segment};
    }
  }

  enum class Stage : uint8_t { Pending, Parent, Solving, Ready };
  std::vector<Stage> stages(count);
  std::vector<AffineTransform> world(count);
  std::vector<uint8_t> moved(count);

  auto resolve = [&](auto &&self, size_t node, size_t depth) -> bool {
    tick();
    if (depth > 512) throw std::length_error("VRM spring dependencies exceed hierarchy depth");
    auto &stage = stages.at(node);
    if (stage == Stage::Ready) return true;
    if (stage != Stage::Pending) return false;
    stage = Stage::Parent;
    const int parent = graph.parents[node];
    if (parent >= 0 && !self(self, size_t(parent), depth+1)) {
      stage = Stage::Pending;
      return false;
    }
    const auto &parent_world = parent < 0 ? placement : world[size_t(parent)];
    moved[node] = parent >= 0 && moved[size_t(parent)];
    const auto local = AffineTransform(pose.local[node]);
    world[node] = moved[node] ? parent_world * local : placement * AffineTransform(pose.world[node]);
    stage = Stage::Solving;

    const auto &[chain, segment] = pairs[node];
    if (segment) {
      // Colliders may attach to a branch that depends on this joint. Read
      // that branch before applying the pending rotation to break the cycle.
      auto attachment = [&](auto &&current, size_t id, size_t distance) -> AffineTransform {
        tick();
        if (distance > 512) throw std::length_error("VRM spring attachment exceeds hierarchy depth");
        if (stages.at(id) == Stage::Solving || stages[id] == Stage::Ready) return world[id];
        const auto p = graph.parents[id];
        return p < 0 ? placement * AffineTransform(pose.local[id]) :
            current(current, size_t(p), distance+1) * AffineTransform(pose.local[id]);
      };
      auto frame = [&](size_t id) {
        return self(self, id, depth+1) ? world[id] : attachment(attachment, id, 0);
      };
      const auto center = chain->center ? frame(*chain->center) : AffineTransform{};
      const auto center_inverse = center.inverse();
      // The next listed joint can be a descendant through unsimulated nodes.
      // Measure the whole relative rest path and preserve their local matrices.
      const auto rest_head = AffineTransform(graph.rest_world[node]);
      AffineVector rest_tail;
      if (segment->tail) {
        rest_tail = AffineTransform(graph.rest_world.at(*segment->tail)).point({});
      } else {
        const auto origin = rest_head.point({});
        const auto previous = parent < 0 ? AffineVector{} : AffineTransform(graph.rest_world[size_t(parent)]).point({});
        rest_tail = origin + direction(origin-previous) * .07;
      }
      const auto local_tail = rest_head.inverse().point(rest_tail);
      const auto head_pos = world[node].point({});
      const auto rest_segment = world[node].direction(local_tail);
      const auto bone_length = norm(rest_segment);
      if (bone_length > 0) {
        const auto axis = direction(rest_segment);
        auto &history = next[node];
        if (!history.initialized) {
          const auto initial = segment->tail
              ? placement.point(AffineTransform(pose.world.at(*segment->tail)).point({}))
              : placement.point(AffineTransform(pose.world[node]).point(local_tail));
          history = {center_inverse.point(initial), center_inverse.point(initial), true};
        }
        const auto &joint = segment->head;
        const auto inertia = center.direction(history.current-history.previous) * (1.0-joint.drag);
        const auto force = axis * joint.stiffness + vector(joint.gravity) * joint.gravity_power;
        auto endpoint = project_tail(head_pos, center.point(history.current)+inertia+force*(scale*seconds),
                                     axis, bone_length);
        for (const auto group : chain->collider_groups) {
          tick();
          for (const auto id : spring->collider_groups.at(group)) {
            tick();
            const auto &collider = spring->colliders.at(id);
            const auto contact = collide(endpoint, collider, frame(collider.node),
                scale * (double(collider.radius) + joint.hit_radius), axis);
            if (contact != endpoint) endpoint = project_tail(head_pos, contact, axis, bone_length);
          }
        }
        const auto parent_inverse = parent_world.inverse();
        const auto from = direction(local.direction(local_tail));
        const auto to = direction(parent_inverse.direction(endpoint-head_pos), from);
        if (dot3(from-to, from-to) > 1e-24) {
          const auto rotation = arcball(narrow(from), narrow(to)).matrix();
          auto local_matrix = local.matrix();
          // Rotate the linear columns in parent space, preserving stretch,
          // handedness and the authored local translation exactly.
          for (size_t column = 0; column < 3; ++column) {
            const auto c = 4 * column;
            const auto value = AffineTransform(rotation).direction({local_matrix[c], local_matrix[c+1], local_matrix[c+2]});
            std::copy(value.begin(), value.end(), local_matrix.begin()+c);
          }
          pose.local[node] = AffineTransform(local_matrix).float_matrix();
          world[node] = parent_world * AffineTransform(pose.local[node]);
          moved[node] = true;
        }
        history = {history.current, center_inverse.point(endpoint), true};
      }
    }
    stage = Stage::Ready;
    return true;
  };
  for (size_t node = 0; node < count; ++node)
    if (!resolve(resolve, node, 0)) throw std::invalid_argument("VRM spring pose hierarchy contains a cycle");
  for (size_t node = 0; node < count; ++node) {
    tick();
    if (moved[node]) pose.world[node] = (placement_inverse * world[node]).float_matrix();
  }
  if (cancelled && cancelled()) throw std::runtime_error("VRM spring preview cancelled");
  if (!same_rig) {
    auto parents = graph.parents;
    auto rest = graph.rest_local;
    parents_.swap(parents);
    rest_local_.swap(rest);
    model_ = graph.model;
    instance_ = graph.instance;
  }
  tails_.swap(next);
  return pose;
}
} // namespace detail
} // namespace dome
