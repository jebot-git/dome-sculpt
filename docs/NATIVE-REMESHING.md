# Native remeshing

## Voxel remeshing

The Mesh → Voxel remesh command evaluates signed-distance fields on the
configured GPU. It accepts closed, consistently wound manifold shells and
uses odd–even filling, including nested cavities. It takes the displayed
surface as input and creates a separate sculpt. The original editable mesh,
materials, paint and rig remain on the hidden source object. Undo restores
its visibility and selection as one transaction.

The worker validates topology and builds the immutable BVH. It uploads that
tree, indexed triangles and ray coefficients once. Each GPU batch takes a
range of lattice indices and walks the BVH for distance and parity. A bounded
ordered crossing buffer can resume deeper rays without changing the crossing
merge rule. The worker reads the resulting signed squared distances and
assembles the sparse sculpt. Cancellation discards the detached result.
CPU field evaluation is available in the headless reference build.

[GPU voxel remeshing evidence](validation/gpu-voxel-remeshing-20261129.json)

## Triangle remeshing

Mesh → Isotropic remesh opens the native FLTK or OpenXR options. The worker
applies adaptive edge splitting, manifold-link collapse, valence-improving
diagonal flips and surface-projected relaxation to the displayed source. It
publishes a separate editable polygon and hides the source in one Undo step.
The source retains its mesh, materials, layers, paint, rig and pose. Users can
save the polygon and source together in the normal project format.

One immutable source BVH, chart map and normal table stay resident on the
configured GPU. Split, collapse, flip, relaxation and output corner mapping
send batches of up to 4,096 projection points. Traversal checks for cancellation
between dispatches of up to 256 nodes per point. The worker applies topology
changes in sequence, checks folds and rejects candidates invalidated by earlier edits.
Only a headless reference build evaluates projection on the CPU.

[GPU triangle remeshing evidence](validation/gpu-triangle-remeshing-20261129.json)

## Source preservation and constraints

The function takes an immutable `Mesh`, optional per-triangle material indices,
optional per-source-vertex absolute target lengths and `RemeshOptions`. All work
occurs in owned draft data. Exceptions, cancellation and exhausted budgets return
no partial result and leave the source unchanged. Publish only after checking the
original document/source generation. Full before/after values provide the exact
undo basis; this component does not own history.

The source BVH is an immutable copy. Initial source charts connect triangles only
across indexed edges that have no explicit seam, material discontinuity, boundary
or sharp crease. Projection searches only the originating chart and requires a
compatible source geometric normal (dot product greater than .1), preventing
projection onto unrelated components, disconnected UV charts or back-facing thin
sheets. A maximum projection distance rejects excessive displacement.

Boundary, seam, material-border, crease and pinned vertices remain fixed during
collapse/relaxation. Protected edges may split, retaining their source polyline.
All attribute copies of an identical geometric boundary edge split together in
canonical endpoint order, preventing T junctions/cracks across duplicated UV
vertices. New cut-free internal edges can remesh normally. Explicit seams and
pins survive in output flags; material identities follow source charts.

Every output index has source triangle identity and barycentric coordinates in
`source_corners`. This supports transfer of additional UV sets, colors, tangents
or other imported attributes, using the original source snapshot. Existing UV0
and display normals are sampled/interpolated from that source; new protected-edge
vertices interpolate within their source boundary. Output triangles carry
material indices.

## Native paint reprojection

Isotropic remesh builds a new writable atlas at the source resolution for a
standalone native paint surface. It keeps the layer order, IDs, names, visibility,
opacity and active layer. Existing color, metallic, roughness, mask and FLOAT
emission planes travel independently, as do supported canonical Bake maps.

The source chart of every output face comes from its corner provenance. The
worker projects its covered texels through the selected GPU with the same
chart, facing and distance restrictions as the geometry. The sampler then
filters each source plane independently on the GPU. Reflected placement uses
world winding for projection and the original local corner order for sampling.
An unmatched covered texel aborts Apply before any object is published.

[Native remesh paint evidence](validation/triangle-remesh-native-paint-20261129.json)

## Imported Core PBR

For a standalone imported Core PBR primitive, Isotropic remesh samples the
original base color, metallic and roughness, occlusion, normal and emission roles
using each role's own UV set, transform and sampler. It resolves vertex tint,
alpha and any supported existing Bake at the same source coordinates. Normal
detail is encoded in the new atlas's tangent basis for the displayed pose.
The new editable layers remain independent of the resolved material atlas.

The working paint resolution determines the new atlas size. Standard GLB
exports its PBR images, alpha mode, cutoff, sidedness and HDR emissive strength.
Editable GLB saves the full scene, including the hidden original GLB and its
source frames. Rebinding existing Bake recipes remains open.

[Imported PBR remesh evidence](validation/triangle-remesh-imported-pbr-20261129.json)

## Typed MToon

Isotropic remesh projects static standalone MToon onto the same chart-constrained
native geometry. Imported attributes retain their original UV selection, image
transform and sampler during transfer. The writable grid keeps the original
paint resolution. Projected role images can retain a higher resolution,
shared Base and Shade images stay linked, and MatCap keeps its view-space image.
Core PBR retains its own image roles and normal frame alongside MToon. The
original object retains the import and editable pose.

Supported standalone native fields retain editable paint and paired canonical
Bake normals. Standard GLB offers MToon as a material variant alongside Core
PBR when the tangent and image error bounds pass. For static remeshes with
affine shear or reflection, the portable mesh carries the placed directions
and winding and stays under the original group hierarchy. Editable GLB also
stores the complete native scene, including the exact object placement and the
original source. Native paint resolution can change independently of the
projected role images and polygon topology.

Prepared MToon guides can keep the intrinsic normals and the active Bake in
independent sampling domains. Remeshing uses the authentic coordinates for
each normal role, projects the writable paint and masks separately, and
encodes the result in the new mesh's tangent frame. Fractional material
coverage and FLOAT emission remain separate from a retained normal override.
Clear Bake reveals the transferred intrinsic normals. The hidden source keeps
its original preparation and remains available for exact restoration.
[Prepared MToon remesh evidence](validation/prepared-mtoon-remesh-20261129.json)

For a standalone double-sided MToon 1.0 surface, isotropic remesh transfers
the resolved back-face normal map into the destination tangent frame with
the bitangent and normal reversed. The result remains available to the
viewport and to later Bake operations. GLB uses a reversed companion
primitive with the back-face texture in the MToon variant. The default
Core PBR material clips the companion. Clear Bake removes the projected
detail on both sides and reveals the retained intrinsic normal maps.
[Two-sided MToon remesh evidence](validation/two-sided-mtoon-remesh-20261129.json)

Live animated roles and independent vertex tint with authored colour paint
or Bake remain open for isotropic transfer. This includes historical
two-sided guides whose separate PBR colour plane still needs transfer.

[Typed MToon remesh evidence](validation/triangle-remesh-mtoon-20261129.json)

## Texture sets

Isotropic remesh protects material boundaries before changing geometry. Each
output face keeps the slot reported by its source chart, and every paint
sample checks that it reached the same slot. The new collection uses the
polygon mesh's actual face and corner IDs. It keeps the active slot, slot names,
each slot's writable resolution, and independent paint layers and Bake maps.
The original object retains the source fields and their Bake provenance.

Native static MToon slots retain their own projected role images and MatCap.
Two-sided MToon 1.0 slots keep independent back-face normals through both
remesh and texture resolution changes. Standard and Editable GLB attach a
reversed companion to each visible two-sided slot in the MToon variant.
The Core PBR view clips those companions, and the original material slots
keep their identities. The FLOAT package validates emitted corners and UVs
in the actual affine geometry convention.
[Two-sided texture-set evidence](validation/two-sided-material-sets-20261129.json)

When the new chart orientation puts the intrinsic MToon back-face normal
outside the angular tolerance, native slots can use the projected source
UVs for a second atlas attempt. The packer preserves their axes, adds chart
padding and verifies winding and analytic non-overlap. Both painted and intrinsic
roles are projected again under the remaining work budget. Geometry and edge
length stay fixed across the two atlas attempts. Charts that still fail the
normal or atlas validation leave the original project intact.
[Default-edge MToon remesh evidence](validation/oriented-mtoon-remesh-20261129.json)

Prepared PBR slots can resolve their retained paint, normal and FLOAT fields
into writable grids. Editable GLB restores the entire material collection.
Standard GLB exports separate primitives for supported materials. Its affine
MToon path carries shear and reflection in the emitted geometry and retains
the scene hierarchy. Painted MToon fields whose alpha or normal behaviour
cannot meet the portable error bounds still require Editable GLB.

[Texture-set remesh evidence](validation/texture-set-remesh-20261129.json)

## Implemented operations

Each bounded iteration runs the enabled stages:

1. Split geometric edge groups above `4/3` of the mean endpoint target. A batch
   changes at most one original edge of any incident face and updates inherited
   protected/seam edges. Project free midpoints to the original source chart.
2. Collapse short interior edges below `4/5` of the mean endpoint target when
   neither endpoint is protected/pinned. Require the manifold link condition,
   distinct surviving faces, nonzero area, compatible face orientation and a
   common source chart. Conflicting neighboring operations wait for another
   iteration. Tetrahedron extinction and duplicate-face singularities reject.
3. Flip eligible internal diagonals only when squared valence deviation improves
   (target 6 for free interior vertices, 4 for protected vertices), there is no
   existing opposite edge, charts/materials agree and both replacement triangles
   retain compatible orientation. The new diagonal midpoint is checked against
   the original surface within the projection bound.
4. Relax free vertices toward a uniform neighbor average. Project the batch
   within each source chart and evaluate folds in vertex order. If the nearest
   triangle faces away from the updated vertex ring, repeat that query on the
   device with the current facing direction. Pins and protected boundaries
   stay fixed.

Default targets are uniform. With nonzero `adaptivity`, the maximum incident
source dihedral angle generates a target multiplier
`max(.25, 1/(1 + adaptivity*angle/pi))`. It refines bent regions more densely;
it does not claim VCGlib's curvature/radius quality estimator. Explicit absolute
per-source-vertex targets override this automatic field. Split/collapse vertices
inherit averaged targets; target recomputation from the evolving geometry is not
performed.

Each iteration verifies indexed edge orientation, duplicate/degenerate faces and
connected vertex fans. Final geometric topology validation also crosses attribute
seams, verifies component count and requires a closed result for a closed input.
Open manifold surfaces are supported. Nonmanifold or inconsistently wound inputs
fail; global self-intersections are neither detected nor repaired. A complicated
folded source can still need a stronger geodesic neighborhood or exact collision
kernel; source chart/normal/distance constraints are conservative local guards,
not a global embedding proof. No strict Hausdorff error or convergence guarantee
is claimed. Fixed corners, short feature segments and finite iterations can leave
edges outside the target hysteresis band. Invalid candidates may be skipped;
projection/topology/resource failure rejects the job transactionally.

## Limits and cancellation

Defaults cap input/output draft storage at 200,000 vertices and 400,000 triangle
records, 100,000 operations, 20 million edge visits and 20 million cumulative source
triangle predicate tests for candidates reached by the worker. Speculative device
queries are individually bounded and report exhaustion per candidate.
Triangle-record quotas include dead collapse records until the job ends.
Public options permit at most 2 million
vertices/triangle records/operations, 200 million visits/projection tests and 50
iterations; positions use the finite 100 metre workspace. Targets are finite and
between 10 micrometres and 100 metres. These are deterministic work/storage bounds,
not an exact resident-memory byte accounting or a wall-clock promise.

Cancellation is checked through adjacency construction, candidate batches,
validation, projection traversal, output transfer and immediately before return.
Source-query filters must be cheap, thread safe and nonblocking. The new
backward-compatible `SurfaceQuery::closest(Vec3, SurfaceQueryOptions)` overload
supports an optional triangle predicate, cancellation and a per-query triangle
budget; it throws if no eligible source triangle exists. The original
`closest(Vec3)` and raycast interfaces remain available unchanged.

## Actual inspected source reuse

- VCGlib commit `5cae2abc2f9056785b0537dcbe156c40da2aea20`,
  `vcg/complex/algorithms/isotropic_remeshing.h`, SHA-256
  `66c632d3018a6855acbeed0c4102c69b8608dadb2214f4503a51a6de19c3792c`.
  Copyright(C)2004–2017 Visual Computing Lab, ISTI-CNR; GPL-2.0-or-later.
  The inspected `Params::SetTargetLen`(105–108), iteration schedule(290–333),
  `ImproveValence`(679–724), split predicates/stage(728–795) and
  `CollapseShortEdges` link-condition gate(977–1018) inform the native schedule,
  hysteresis, midpoint splitting, link-check collapse and valence swaps.
  Our owned arrays/maps, transactional results, original chart filters, seam
  grouping, provenance and cancellation replace its containers/refinement and
  optimization infrastructure. No VCGlib header/library or MeshLab Qt frontend
  is linked. Source:
  <https://github.com/cnr-isti-vclab/vcglib/blob/5cae2abc2f9056785b0537dcbe156c40da2aea20/vcg/complex/algorithms/isotropic_remeshing.h>.
- Source-projected neighbor relaxation follows the native blended Laplacian
  foundation documented in `NATIVE-RETOPOLOGY.md`; immutable closest queries reuse
  the Blender-derived triangle routine/BVH documented in `IMPORT-AND-MESH.md`.
  New integration and filtered-query code is GPL-3.0-or-later. No new Python,
  Erlang, Qt or GTK runtime is introduced.

## Validation

Native fixtures exercise each of split/collapse/flip/relax independently, source
immutability, barycentric/UV reconstruction, fixed corners/pins, sharp closed
solids, duplicated discontinuous UV/material charts, thin parallel disconnected
sheets, extreme-aspect triangle strips, tetrahedron collapse rejection, curvature
and supplied target fields, malformed topology, quotas and early/late cancellation.
Filtered-query tests separately check restricted nearest surfaces, empty filters,
query work budgets and cancellation. The document fixture covers an affine,
painted and posed source, Apply, ordered Save and exact Undo. The nested
DomeD and synthetic OpenXR fixtures use the normal application entry points.

```sh
cmake --build build --target dome-sculpt-remesh-test dome-sculpt-triangle-remesh-test
ctest --test-dir build --output-on-failure -R '^(remesh|triangle-remesh)$'
```

Arc A770 and UHD 770 reproduce the preceding host implementation's output
geometry and corner mapping byte for byte on five fixtures. Larger batches
bring the median 3,844-triangle combined fixture to 1.65 seconds on Arc A770
and 2.14 seconds on UHD 770. The headless reference took 0.12 seconds.
Production latency, quad remeshing, global collision handling and physical
XR validation remain open.
[Triangle remeshing batch evidence](validation/gpu-triangle-remeshing-batches-20261129.json)
