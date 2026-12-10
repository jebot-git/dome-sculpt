// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "retopo.hpp"
#include "scene.hpp"
#include "topology-history.hpp"
namespace dome {
// Persistent editable topology. The source reference may outlive its object;
// exported display triangles do not replace these stable records.
struct RetopoPatch {
  uint64_t source = 0;
  RetopoMesh topology;
};
enum class RetopoAction {
  BeginGesture, Sample, EndGesture, CancelGesture,
  Mode, Face, Wire, Delete, Pin, Seam, Relax, Snap, Clear, Undo, Redo, PlaceMode, MoveMode,
  BridgeEdges, ExtrudeMode, SubdivideEdge
};
struct RetopoView {
  std::shared_ptr<const RetopoMesh> topology;
  std::shared_ptr<const SurfaceQuery> source;
  CanvasTransform transform{};
  std::vector<TopologyID> selected;
  TopologyID selected_edge_id = 0;
  uint64_t revision = 1;
  uint64_t session = 0;
  bool moving = false, can_undo = false, can_redo = false, changed = false;
  bool busy = false, committing = false;
  bool extruding = false;
  float snap_mm = 50;
  std::string error;
  std::string_view history_label = "Initial draft";
  std::shared_ptr<const TopologyHistory> history;
};
// Worker-owned workspace. Frontends publish only immutable views, enqueue
// bounded samples and never perform topology/projection/triangulation work.
class RetopoWorkspace {
public:
  explicit RetopoWorkspace(const Scene &, const std::function<bool()> & = {});
  const RetopoView &view() const { return view_; }
  TopologyHistory history() const;
  uint64_t source_object() const { return source_object_; }
  void edit(RetopoAction, Vec3 = {}, float snap_mm = 50,
            const std::function<bool()> & = {});
private:
  RetopoView view_;
  std::shared_ptr<detail::RetopoSurface> projection_;
  uint64_t source_object_ = 0;
  std::shared_ptr<const RetopoMesh> original_;
  std::vector<RetopoView> undo_, redo_;
  std::optional<RetopoView> gesture_;
  TopologyID moving_vertex_ = 0;
  bool sampled_ = false;
  Vec3 extrude_anchor_{};
  void remember(RetopoView);
  void finish_gesture(bool cancel);
};
// Creates a separate atlas/paint-ready object. Existing assets remain retained
// and hidden; each Apply is one document transaction, including reopen/edit.
uint64_t publish_retopology(Scene &, const RetopoMesh &, uint64_t source,
                            CanvasTransform, const std::function<bool()> & = {});
} // namespace dome
