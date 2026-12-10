## XR implementation priority

Controller-mounted Tools, Functions and Selection and spatial node editing
and History are the immediate implementation milestone. Before live headset
testing, exercise the integrated Selection → Nodes → History → Save and
reopen workflow in native controller and hardware-rendered synthetic OpenXR
tests on the same GPU Release candidate. Include both hands, cancellation
and tracking loss. The live test then checks stereo, controller tracking,
reach, readability and task completion. Follow the
[XR acceptance steps](ADDITIONAL-REQUIREMENTS-2026-11-11.md).

**History** offers **Back to Selection** and **Back to Nodes** from their
respective workspaces. Back retains the Selection page and marker while
the source is unchanged. History changes update that marker to the current
editing mesh. Back to Nodes follows a restored active object. Both actions
require a press and release on the same button. The return route survives
a controller handoff and the held action clears.
[History return evidence](validation/spatial-history-return-20261210.json)

**Projects** keeps the folder, browsed page and selected archive across
Close or focused grip tracking loss. An unfinished review requires a fresh
confirmation after remount. A confirmed Open keeps its Cancel control on
the other hand and can finish while closed. The next remount shows the
loaded project in Nodes. Save current updates the parked file's identity,
and Back returns to the originating History branch and node editor context.
[Projects handoff evidence](validation/spatial-project-handoff-20261210.json)

**Export** keeps the chosen format, page and output folder when the tray
closes or loses its holder's tracking. The regular Export button queues
the worker on release over the same button. A named export requires a
fresh filename review after remount. A confirmed export can finish while
closed, and the other hand can recover its exact destination and cancel
it while the worker is preparing.
[Export handoff evidence](validation/spatial-export-handoff-20261210.json)

**Recovery** keeps the catalog page, selected checkpoint and Files return
path across controller handoffs. A refreshed catalog clears the old
selection, and a remount requires a fresh confirmation. A confirmed
restore can be cancelled from either controller during verification.
When it finishes while closed, the next mount opens the restored copy in
Nodes as an unsaved project.
[Recovery handoff evidence](validation/spatial-recovery-handoff-20261210.json)

Mounted **Rename** keeps the draft, caret and Unicode entry when the
tray closes or its holder loses tracking. The pointing hand can also
lose tracking without discarding the draft. **Use** commits on release
over the key. **Back** and Escape discard the draft. A change to the
source object or field invalidates its name draft.
[Name handoff evidence](validation/spatial-name-handoff-20261210.json)

**Selection** keeps its current hierarchy page, revealed row and
destination for **Nodes** across controller handoffs. A remount clears
any held Inspect or selection press. **Show active** sets Nodes to
open the current editing mesh and preserves the selected members.
A newer selection takes precedence over a parked destination.
[Selection handoff evidence](validation/spatial-selection-handoff-20261210.json)

**Set values** retains the transform mode, typed values and selected axis
when the Nodes tray closes or loses its holder's grip tracking. A held
Apply preview rolls back before the draft can remount. A fresh confirmation
is required on the tracked controller. A changed scene or selection
invalidates the original draft, and Escape discards it.
[Numeric node handoff evidence](validation/spatial-node-value-handoff-20261210.json)

A released texture or projection stroke can remount on either controller
from its original tray after Close, Escape or focused grip tracking loss.
**Cancel work** restores the prior paint and retires the dependent Save.
**Save when ready** writes the accepted stroke. If the worker finishes
while closed, the brush returns to the same field and layer on remount.
Projection also requires the same image and settings. Losing the tray
while the trigger is held cancels the draft and disarms that brush.
[Paint stroke handoff evidence](validation/spatial-contact-paint-handoff-20261210.json)

A released shape-key stroke keeps the original key and the **Cancel work**
and **Save when ready** controls across Close, Escape and focused grip
tracking loss. Cancel restores the accepted preview and rejects the queued
Save. A stroke can finish while the tray is closed, with Tools returning to
the same armed key on remount. A held stroke cancels on tracking loss.
Changing the active key while Tools is closed disarms the parked brush.
[Shape stroke handoff evidence](validation/spatial-shape-stroke-handoff-20261210.json)

A released weight stroke in mounted Tools keeps the original joint and its
Cancel work and Save when ready controls after Close, Escape or focused grip
tracking loss. Either controller can recover the same worker. If the stroke
finishes while closed, remounting restores the brush on the accepted joint.
A held stroke cancels on tracking loss. Changing the active joint while
Tools is closed disarms the old brush.
[Weight paint handoff evidence](validation/spatial-weight-handoff-20261210.json)

Texture-set layer edits from Tools use the same mounted progress controls as
sculpt masks. Add paint layer, Next paint layer and Layer visible keep the
same Cancel work and Save when ready when Tools moves to the other hand or
reopens after tracking loss. History names each operation and the material
field. On completion, the brush follows the visible layer in the same field.
Hiding that layer or changing fields while Tools is closed disarms the brush.
[Paint layer handoff evidence](validation/spatial-paint-layer-handoff-20261210.json)

Sculpt Tools retains an armed brush for the same object and layer across a
deliberate close or focused grip tracking loss. Fill, Clear and Invert mask
keep their Cancel work and Save when ready controls available on the other
hand. If work finishes while closed, the accepted result returns to the
original Tools context. Escape uses the same mounted-tray close behavior.
Remounting checks the active object and edit authority before restoring the
brush. A held press cannot cancel work or start a stroke on the new hand.
[Sculpt mask handoff evidence](validation/spatial-mask-handoff-20261210.json)

The Avatar tray can recover a confirmed metadata, first-person and look-at,
spring settings, springs and colliders, or constraints edit when either
controller loses tracking while the session is focused. **Cancel work**
and **Save when ready** operate on the original job. Closing its progress
tray keeps the job available on remount. A completed or cancelled job
returns to the original avatar part. Closing the editor before Apply
discards its draft.
[Avatar Apply handoff evidence](validation/spatial-avatar-apply-handoff-20261210.json)

Expressions can recover the same confirmed **Apply pose** job after the tray
closes or loses its controller while the session is focused. Either hand can
cancel the job or queue **Save when ready**. After completion, reopening
returns to the original Avatar part or Shape keys page. A closed or
interrupted preview discards its unconfirmed weights.
[Expressions Apply handoff evidence](validation/spatial-expression-apply-handoff-20261210.json)

Image Projection restores the folder and page through tray Close or focused
tracking loss. Either controller can recover and cancel the same directory
scan or PNG load. A finished load appears on the next mount. Losing either
controller during placement restores the previous pose and allows the
remaining controller to reopen the image controls. Reopening after an
interrupted paint stroke requires arming **Paint on mesh** again.
[Image Projection handoff evidence](validation/spatial-projection-handoff-20261210.json)

Texture Sets preserves a staged face selection and its destination when the
tray closes or the holding controller loses tracking while the session is
focused. It restores Cancel and Save when ready for the same accepted
assignment or new-set job. After completion, the tray returns to the
authored field in Materials or the originating Texture Sets tray.
[Texture Sets handoff evidence](validation/spatial-texture-set-handoff-20261210.json)

Layers, Materials, Shape Keys and Joints can recover their accepted edits
after Close or focused grip tracking loss. The remounted tray restores Cancel
and Save when ready for the same worker. When the edit finishes while closed,
remounting restores the browsing page and active target. Unfinished presses
and slider gestures require fresh input.
[Object editor remount evidence](validation/spatial-object-edit-remount-20261210.json)

A running mounted UV transfer stays recoverable after Close or focused
tracking loss. Either controller can reopen the originating tray with the
same worker's Cancel and Save when ready. Cancelling from the remounted
tray restores the exact UV draft and tool. A transfer that finishes
while closed keeps its node, group and transform mode for the next mount.
[UV transfer remount evidence](validation/spatial-uv-remount-20261210.json)

Mounted **Import** confirms on release with the captured folder, file,
settings and scene source. Closing the tray or losing its holder's tracking
while focused preserves the folder, page and active scan or import. Either
controller can reopen the same worker's Cancel and Save when ready. An
import that finishes while closed opens its result in Nodes on remount.
When Files stays mounted, **Show imported** opens that node directly and
History names the import.
[Files import handoff evidence](validation/spatial-files-import-handoff-20261210.json)

The mounted node actions retain the inspected object, group or selected
batch across Close or focused tracking loss. An unfinished confirmation
is discarded. Either controller can recover the same Delete, Ungroup or
Duplicate worker's Cancel and Save when ready. When an edit completes
with the tray closed, Nodes reveals the surviving or duplicated object
or the former group's parent. History restores the exact hierarchy,
selection and authored paint.
[Node actions handoff evidence](validation/spatial-node-actions-handoff-20261210.json)

**Add sculpt** keeps the chosen group or scene root when the tray closes or
the holder loses grip tracking while focused. Either controller can reopen the
same starter prompt or the same worker's Cancel and Save when ready buttons.
An unfinished press is cleared on remount. A completed starter becomes the
active object and opens its Nodes page inside the original group, including
if the tray was closed at completion. History preserves the original
selection on Undo and restores the new sculpt on Redo.
[Add sculpt handoff evidence](validation/spatial-sculpt-creation-handoff-20261210.json)

The mounted Creator confirms **Create** on release over the same button
with the captured avatar name and settings. Closing the tray or losing
the holder's grip tracking while focused preserves the draft and discards
any unfinished slider movement. Either controller can recover the same
worker's Cancel and Save when ready, or open the avatar after the worker
finishes with the tray closed. **Open Avatar** focuses the new group in
Nodes. **Copy style** keeps its originating avatar and parts page available
when the draft is discarded. History names the creation as a single edit.
[Creator handoff evidence](validation/spatial-creator-handoff-20261210.json)

Procedural Detail retains its staged grid, seed and pass settings across
Close or focused grip tracking loss. Interrupting a mounted parameter edit
rolls back its unconfirmed value and keeps the previous staging available.
Apply captures the settings and confirms on release over the same button.
Either controller can recover the same worker's Cancel and Save when ready.
A pass from Layers restores the generated layer and its actual page after
completion, including when the tray was closed. Reopening Detail preserves
the accepted parameters.
[Procedural Detail handoff evidence](validation/spatial-procedural-handoff-20261210.json)

Rig Fit restores the staged marker or settings page when the tray is
closed or its holder loses grip tracking while focused. An unfinished
placement rolls back before the draft can remount. Apply confirms on
trigger release over the same button with the same fitting draft. Either
controller can reopen the running worker's Cancel and Save when ready, or
the accepted result. Existing-rig fitting returns to the originating joint
branch. History names humanoid fitting, rest fitting and source restoration.
[Rig Fit handoff evidence](validation/spatial-rig-fit-handoff-20261210.json)

Mounted Bind, Transfer and Apply cleanup confirm on release over the held
button. They capture the recipient, skin settings, joint locks and any
explicit batch selection. The other controller can remount the same Skin
job after Close or grip tracking loss while focused. Cancel retires any
dependent Save. After publication, Rig joints returns to its originating
branch when the joint identities and parent links still match. History names
binding, weight transfer and cleanup.
[Skin tray handoff evidence](validation/spatial-skin-handoff-20261210.json)

Mounted Bake and Clear baked confirm on release over the held button.
Bake captures the recipient, material field, donors, cage and settings.
Closing the tray or losing the holder's grip tracking while focused lets
the other hand reopen the same worker's controls. Cancel retires dependent
saves. A successful Bake keeps its cage page and Materials return available
after remount. History names Bake surface and Clear baked surface and keeps
the affected texture field.
[Bake tray handoff evidence](validation/spatial-bake-handoff-20261210.json)

Edit UVs, Polygons, Retopo, Remesh and Plane cut are available on eligible
inspected meshes. Same-button release makes the captured mesh active and
hands its authenticated source to the editor. Locks, visibility and held-object
isolation still govern eligibility. Cancelling an opened draft keeps the new
active mesh and preserves the accepted geometry, paint and history.
[Inspected editor evidence](validation/spatial-inspected-editors-20261210.json)
Closing Remesh during Apply preserves its worker controls for a remount on
either controller. Cancellation preserves the staged settings and retires
the ordered Save. On completion, Nodes reveals the result in its group.
The Functions path keeps its result controls available if the job finishes
with the tray closed.
[Remesh remount evidence](validation/spatial-remesh-remount-20261210.json)
Either controller can remount Plane cut while Apply runs. The same draft
supplies Cancel work and Save when ready. Cancel restores the staged plane
and retires dependent saves. Functions returns to its document controls and
Nodes returns to the shell card in the cut group. The chosen return remains
available if the worker completes with the tray closed.
[Plane cut remount evidence](validation/spatial-cut-remount-20261210.json)
Plane Cut History offers named, paged checkpoints for the initial plane,
tracked placement, cap edits and confirmed parameter changes. Release on a
card to restore its staged settings. The preview worker publishes the chosen
plane. Closing and remounting keeps the browsed page on either controller.
Apply records the accepted cut in document History.
[Plane Cut draft History evidence](validation/spatial-cut-history-20261210.json)
If the tray holder loses grip tracking while the session stays focused,
the other hand can recover the browsing position or the active Polygon,
Retopo, Plane Cut or Remesh Apply controls. The tracked hand can remount
while the unavailable hand still reports a held trigger. A reacquired
hand must release before it can activate a tray command. Losing session
focus or changing reference space clears the remembered position.
[Controller tracking recovery evidence](validation/spatial-tray-tracking-recovery-20261210.json)
Sculpt, Paint, Edit UVs, Polygons, Retopo, Remesh and Plane cut from Nodes
use same-button release confirmation with the captured node and source.
The held button outlines on the tray. Off-target release and tracking loss
preserve the open graph and accepted scene when the owning controller remains
tracked.
[Editor shortcut evidence](validation/spatial-node-editor-release-20261210.json)
With **Select objects** active in Nodes, ray and touch picks toggle the shared
selection when the trigger releases over the same mesh. The active card is
revealed across pages. Tracking loss and releases over the panel preserve
membership. The selected meshes and transparent ghosts use the existing
scene selection presentation.
[Direct selection evidence](validation/spatial-node-scene-selection-20261210.json)
Polygon and retopology drafts expose paged History cards named for their
operations. A release on the same card jumps directly to its retained state
as one worker publication. Releasing away or changing the draft while the
card is held cancels the jump. The accepted project retains its own History.
[Draft History evidence](validation/spatial-topology-history-20261210.json)
Functions can close and reopen on either controller during a mounted polygon
or retopology Apply. The reopened tray verifies the same draft, document and
editing target. Cancel preserves the polygon draft and the open project file.
Save when ready queues a write of the accepted patch.
[Mounted topology remount evidence](validation/spatial-topology-remount-20261210.json)
The Selection tray's **Inspect** action opens an object or group node while
preserving selection membership, editing authority, and ghosting. It accepts
release on the same row's Inspect button with the same scene authority.
[Selection Inspect evidence](validation/spatial-selection-inspect-20261210.json)
Read-only Layers and Shape keys support local card focus. Their authored
values remain visible, and the graph keeps its focus across History return
and tray reopening while the accepted scene and material field still match.
[Read-only layer and key evidence](validation/spatial-readonly-nodes-20261210.json)
History provides a direct return to the originating Layers, Materials,
Shape keys, or Rig joints graph. Returning rebuilds the controls from the
live scene. Changing the active object or restoring an archived branch
clears the previous return action.
[History return evidence](validation/spatial-history-graph-return-20261210.json)
The mounted Rig Joints workflow includes selecting an influence, painting
with Tools open, cancelling incomplete work, saving the accepted weights
and returning to the joint graph.
From the mounted Skin tray or the FLTK Scene menu, **Clean skin weights**
prunes and normalizes the active mesh with the chosen influence limit and
threshold. The GPU worker preserves hard locks, rest and pose data, and
paint. Apply is one undoable edit with cancellation and ordered Save.
[Mounted and desktop cleanup evidence](validation/mounted-skin-cleanup-20261210.json)
Mounted Shape Keys can hand the selected key to Tools, save its accepted
stroke and return to the same graph page.
History keeps those brushes armed while Undo or Redo stays on the same shape
key or joint layout. Restoring a different key or rig layout disarms its
mounted brush. Restoring an archived branch disarms both.
[Shape and joint brushes after History evidence](validation/spatial-history-deformation-target-20261210.json)
[Mounted weight paint evidence](validation/spatial-mounted-weight-paint-20261209.json) · [Mounted shape sculpt evidence](validation/spatial-mounted-shape-sculpt-20261209.json)
Controller Undo and Redo remain available in mounted authoring trays.
Buttons follow the active document or topology draft and respect panel
gestures and the acceptance of background work.
[Mounted history button evidence](validation/spatial-history-buttons-20261209.json)
A mounted tray can move to the other controller with its active page,
graph operation and pending Save intact.
[Tray handoff evidence](validation/spatial-tray-handoff-20261209.json)
Closing and reopening an object graph preserves its browsed page, inspected
material field and joint scope for the same accepted scene. The reopened
tray derives edit permissions and gesture state from the live document.
[Object graph reopening evidence](validation/spatial-object-graph-reopen-20261210.json)
Mounted Tools opens the named layer stack for the active sculpt object or
painted field. A layer card can hand its exact target to the mounted brush.
Choosing a different layer in the graph disarms the previous layer's brush. Use
**Paint layer** or **Sculpt layer** to arm the new layer. The layer commands
inside Tools retarget the mounted brush after the edit succeeds.
[Layer-to-brush evidence](validation/spatial-layer-brush-20261209.json)
[Layer change and brush evidence](validation/spatial-brush-layer-authority-20261210.json)
Mounted History follows the active card across page boundaries. It can save
the current document while browsing archived states and hands the restored
active object and selection back to Nodes. Each card names its destination
object, and pointing at it shows the field and layer saved with that state.
[History review evidence](validation/spatial-history-review-20261209.json) · [History destination evidence](validation/spatial-history-targets-20261210.json)
Shape-key cards show the key at the reviewed endpoint. Joint pose and weight
stroke cards identify the joint used by the recorded edit. The timeline and
archived branches retain the recorded names when the live selection changes.
[History shape and joint evidence](validation/spatial-history-deformation-detail-20261210.json)
Live History cards preview how many objects each Undo or Redo jump will
select, including multi-object edits and empty selections.
[Live History selection evidence](validation/spatial-history-selection-preview-20261210.json)
Mounted single-object and batch Delete require a release over the confirmation.
The native worker preserves the scene on cancel. **Save when ready** writes
the accepted removal in queue order. Undo restores the removed objects and
prior selection.
[Mounted Delete evidence](validation/spatial-node-delete-20261210.json)
Selection reveals the focused graph node on its hierarchy page, expands
its ancestors, and marks the row while preserving native selection and
edit authority.
[Nodes to Selection evidence](validation/spatial-node-selection-return-20261210.json)
Selection opens on the active row from History and follows the restored row
when controller Undo or Redo runs with Selection mounted. **Show active**
reopens the row's ancestors and page after browsing elsewhere.
[History to Selection evidence](validation/spatial-history-selection-reveal-20261210.json)
Mounted Nodes marks the active editing object separately from the inspected
card. **Make active** accepts on release and keeps the graph page, branch,
and other native selection members.
[Mounted node activation evidence](validation/spatial-node-activation-20261210.json)
**Show active** reveals the editing card across graph pages or branches.
History Undo and Redo follow the focused active card even when the object
keeps its identity and an edit moves the card onto another page.
[Show active and History paging evidence](validation/spatial-show-active-20261210.json)
Undo and Redo also follow a visible inspected card to the restored page or
group while another tray is mounted or while the tray is closed. Restoring
an archived branch reveals the restored editing object.
[History graph focus evidence](validation/spatial-history-node-focus-20261210.json)
Mounted Tools retains the chosen mask brush across Fill, Clear and Invert.
It can cancel the detached job or save its accepted result in queue order,
and History records the specific mask operation.
[Mounted mask work evidence](validation/spatial-mask-work-20261210.json)
Mounted sculpt input is bound to the active object. An eligible Nodes
card opens Tools and arms its current layer while preserving the native
multi-selection. An ordinary active-object change disarms the previous
brush.
[Nodes to sculpt evidence](validation/spatial-node-sculpt-20261210.json)
Mounted **Paint** in Nodes opens Tools on the focused mesh's active material
field and visible paint layer while preserving the native multi-selection.
**Materials** in Tools opens the active field's graph. **Paint field**
returns to Tools on the committed field and its active layer. Tools names
the object, field and layer. Changing the active object or field disarms
the previous brush.
History disarms the mounted paint or sculpt brush when it restores a
different layer or switches between sculpting and masking. Restoring
across archived branches also disarms these brushes.
[Brush target after History evidence](validation/spatial-history-brush-target-20261210.json)
[Nodes and Materials to paint evidence](validation/spatial-node-paint-20261210.json) · [Mounted Materials round trip](validation/spatial-material-paint-return-20261210.json)
All other production requirements remain in scope.

## Required GPU acceleration — 2026-11-27

Production desktop authoring, OpenXR authoring and command-line export
require an available GPU for the build-selected oneAPI, ROCm or CUDA compute
backend. Desktop and OpenXR also require hardware-accelerated OpenGL. OneAPI
is the default. This requirement supersedes the CPU authoring option in the
original goal and historical checkpoints. CPU numerical and sanitizer
references remain opt-in headless test targets and refuse installation.
GPU coverage and data-transfer efficiency across the remaining workflows
still require qualification.

A bounded Arc A770 workload exercised GPU brush execution and offscreen stereo
rendering on four sculpt objects with 1,035,408 visible triangles. It also
verified masks, held placement, exact history and ordered Save. Stroke
publication took 47.6 ms at the median in this run. Continued production
qualification includes longer workloads and in-headset pacing. [Preflight and performance evidence](validation/live-workspace-preflight-20261209.json)

The host mesh worker now keeps bit-identical local extraction packets and
ordered seam representatives. In matched Arc A770 runs, fewer dirty chunks
reach assembly and stroke publication is faster. Independent whole-mesh,
normal, framebuffer and history checks still pass. [Local update evidence](validation/sculpt-local-update-20261209.json)

Local mask capture now retains immutable scalar packets wherever the source
pages or the resulting samples are unchanged. Matched Arc A770 runs on the
same million-triangle scene reduce local mask publication to a 1.5 ms median
and upload only changed scalar packets. Independent sample, renderer and
exact Undo checks pass. The arena still copies its previous GPU mask buffer
when adopting a change, and physical pacing remains open.
[Local mask evidence](validation/sculpt-local-mask-20261209.json)

Animated MToon freehand retopology bounds candidate coverage from seven
GPU-matched source points per patch triangle. Retopology Apply on Arc A770
took about half as long on generated guides with 8,192, 18,432 and 32,768
triangles, with byte-identical native output. Production guide performance,
competing-surface ownership and physical workflow validation remain open.
[Animated retopology scale evidence](validation/mtoon-retopo-scale-20261204.json)

`cpu-production-config-refused` exercises the production build gate in both
GPU and headless test builds. It independently rejects CPU configuration
without the reference opt-in or CTest, and with either desktop or XR enabled.
The reference build also tests rejection before staging any installation files.
Every desktop viewport requires hardware OpenGL. The native context-lifetime
fixture uses the same check for the first draw and after each hide/show cycle.

Native skin deformation evaluates ordered weighted positions and authored
inverse-transpose normals on the selected GPU. The worker uploads joint
palettes once per detached pose and checks cancellation between bounded
batches. The 32-influence limit, split UV topology and singular-normal
rejection still apply.
[GPU skin pose evidence](validation/gpu-skin-deformation-20261129.json)

Native morph geometry blends active shape keys in authored order and
calculates area-weighted geometric normals on the selected GPU. The worker
builds ordered face incidence from authenticated seam groups. Under the
canonical native preview, these groups follow the original topology through
editable UV seams. The device retains blended positions through the normal
passes, and a high-valence vertex sums its incidences in bounded continuations.
The host still resolves seam identity and original graph placement matrices.
[GPU morph geometry evidence](validation/gpu-morph-geometry-20261129.json)

Retained PBR, MToon and canonical corner frames now evaluate active normal and
tangent deltas and weighted skin transforms on the selected GPU. Only the
requested roles enter the device. Tangents use weighted joint directions and
normals use weighted joint inverse transposes. Each consumer retains its own
normalization and interpolation policy. Original corner identity, joint
palette construction and singularity checks remain on the host.
[GPU corner-frame evidence](validation/gpu-corner-frame-20261129.json)

Imported skin vertices now enter the requested world or centered metric on
the selected GPU. Integer arithmetic retains the original wide affine point
rounding and each ordered binary64 weight operation, including on GPUs without
native extended precision. Host graph authentication and matrix composition
still supply the exact original joint and inverse-bind identities. The worker
enforces the existing scratch budget before submitting bounded batches.
[GPU original rig placement evidence](validation/gpu-source-skin-world-20261129.json)

An imported linked rig on its writable atlas can prepare PBR vertex colors
and receive a projected Bake in the same operation. Explicit color
preparation samples the original image roles onto the existing paint UV
grid on the selected GPU. The project retains the original source
material and the existing editable tile owners. The posed Bake keeps
separate PBR and MToon normal images and supports FLOAT emission. A rebake
uses the same prepared color field. The result can serve as a Bake donor.
Standard and Editable GLB export the resolved Core PBR material and a
MToon 1.0 variant with its common color, normal and emission images. The
exporter encodes both normal images in the shared emitted rest tangent
frame and retains the skin and shape keys. The exact Dome Sculpt project
can be recovered from either package. Preparing colors on the existing
writable atlas keeps a prior independent-source Bake in the color receipt.
When the new projection misses, the old coverage, paired normals, ORM and
emission remain available. Undo restores the prior independent sampling
and Bake. On an imported rig with a compatible shared attribute frame,
one posed Bake can now prepare both colors and intrinsic normals. The
target evaluates actual skinned and morph-weighted corner directions on
the selected GPU. Clear Bake reveals the intrinsic planes and retains both
preparation receipts. The result can donate its two normal roles and export
through both GLB modes. On the same writable atlas, supported imported
canonical Bakes now convert both stored normal roles to the explicit basis
of the current object-local pose before a rebake. Coverage, sparse paint,
resolved color, ORM and emission are preserved during conversion. When a
new projection misses, the converted texels carry forward. The native
receipt retains the original canonical Bake and replays its sampled
conversion error on reopen. Current conversions preserve the prior PBR
background's derivative normal and compensate detail at partially covered
texels. The sampled check compares PBR front faces and both MToon sides
after bilinear filtering at vertices, edge midpoints and centers of
triangle footprints clipped to filter cells. The separate MToon back-face
normal plane survives native Save, Clear Bake Undo and GLB project recovery.
The viewport and GPU Bake donor use it on back faces. Earlier center-only
and front-face receipts still reopen. Standard and Editable GLB now emit
an independent normal map on a reversed primitive in the MToon variant
when the material is double-sided. Both primitives use the same joints,
tangents, UVs and position morphs. The back primitive reverses the base
normals and morph normal deltas and is alpha-masked in Core PBR. Standard
and Editable VRM 1.0 bind the two MToon materials directly on the shared
avatar mesh node and preserve the native project in the package. The
fixture verifies skin and morph positions, rim expression targets, and
first-person, look-at and spring metadata on the saved posed avatar. Both
export modes preserve the resolution of an existing Bake atlas.
Shared MToon shade expressions on that atlas apply to both sides, including
mixed preset and custom weights and a neutral zero channel. The portable
shade coefficient is quantized. The exact original project is embedded.
Emission expressions on the prepared atlas remain live when the fixed and
animated terms in each animated channel use the same spatial field.
Independent static HDR channels keep their own samples. A failed
representability check preserves the project and destination file.
Prepared base-color expressions preserve changing RGB and blend opacity
when the fixed paint and source response are proportional in each changing
channel. A stable mask is also supported when uniform source alpha and
the full weight range certify unchanged threshold membership. Standard and
Editable VRM preserve texture-transform expressions for retained source
roles alongside fixed Bake textures. Compiled roles use either a proven
inverse coordinate transform for a shared target or texels invariant along
the affected axis. The fallback texture coordinates sample the existing
Bake directly. Native Open restores the complete embedded project. The
generic Import Mesh route retains authored MToon UV0 through UV7 without
an embedded project. Native preview, alpha picking, independent paint-atlas
preparation and ordered Save preserve the authored selectors. Standard and
Editable VRM re-export the LDR fixture from either layout with the original
normal image, transform, authored corner tangent frame and morph directions.
The writer rejects replacement frames that do not replay the source
attributes and retains the prior destination on refusal. The same two
export modes preserve archive-free authored HDR emission when the visible
surface has its original emission source. They retain the encoded image,
sampler, UV transform, factors, strength and expression targets. Editable
also recovers hidden FLOAT paint exactly. On an existing writable atlas, the
selected GPU can also compose visible emission-only paint with the original
authored HDR source. Standard and Editable carry the composed emission in
its own UV channel and keep the authored normal frame and other material
roles. Editable keeps the native FLOAT layers exactly. An emission-color
binding is preserved when the painted and original contributions in that
channel share one spatial response. Texture-transform expressions survive
when the folded source emission is unchanged and the exported paint atlas
has an inverse coordinate set for each shared nonzero target or an invariant
axis where targets conflict. The source rim and normal retain their own
texture transforms and the relative UV motion. When one texture cannot
represent both contributions, an opaque, outline-free source with unit
vertex alpha can keep its animated original role and add
an independently blended HDR paint primitive. Both VRM export modes reuse
the exact geometry, skin and morph accessors. Compatible UV targets leave
only the paint textures fixed. The selected GPU resolves the native FLOAT
paint and coverage, and the compiler bounds continuous linear-radiance
error before export. For a stationary patterned base with linear sampling
and no mipmaps, the GPU projects base RGB onto the paint coverage image.
The continuous certificate covers the contribution of that RGB between the
atlas and source texel boundaries. The opaque primitive keeps its exact
source texture. Editable restores the original Scene. Both export modes can
also compose separate metallic and roughness strokes alongside FLOAT HDR
emission on that atlas. A varying original metallic/roughness image requires
stationary linear sampling without mipmaps. The GPU resolves coverage and
encodes the two linear glTF channels, and the exporter bounds interpolation
error between texels. Authored occlusion and normal retain their own sampling.
HDR paint on an originally blank emission role emits its own extension
declaration. Simultaneous base-colour strokes use the same fixed atlas. The
GPU composes RGB and applicable alpha from stationary linear source sampling.
Independent MToon shade retains its source map. Shade that shares the base
samples a painted shade atlas with its own factor and expression targets.
The compact path covers opaque, blended, and visibility-certified masked
materials. For independently blended HDR over an opaque surface, both
primitives share its painted RGB while the HDR primitive retains its own
coverage. Opaque, outline-free dielectric and pure-metal materials can
retain varying original base-colour expressions or mipmapped and moving
base sampling beneath an independent fixed paint primitive. Both primitives
share the same rest geometry, deformation, roughness, normal, occlusion,
and compiled HDR roles. The GPU resolves the paint coefficients and the
exporter certifies the filtered blend. Editable restores the exact underlying
single surface. With stationary source sampling, a bounded single-material
fit can preserve changing RGB and opacity with fixed colour paint and
intermediate metallicity. Both extremes across the expression weights and
the full texture filter footprint must meet the error bound. Masked materials
also require unchanged cutoff membership across that range. Either the
compact or separately blended HDR path can share this fitted base colour.
When both paint channels require independent coverage, eligible opaque,
outline-free dielectric and pure-metal materials export the original and
three ordered blend passes. Each source expression targets the passes that
retain its role. A continuous reconstruction bound covers overlap and filter
edges, and Editable restores both original native paint channels exactly.
The representation uses stationary linear base RGB and may retain varying
source emission UVs. It requires linear blending in the published order.
Competing earlier MToon transparency fails atomically. Independent colour
responses beyond the fit budget on intermediate metallic or blended
materials, moving or mipmapped base RGB under both independent paints,
moving or mipmapped varying ORM, interior mask crossings, other painted
roles, explicit HDR raster transfer, outline lighting, new topology,
arbitrary affine placement and later pose changes require further work.
[Posed color Bake evidence](validation/gpu-posed-color-bake-20261129.json)
[Portable GLB evidence](validation/posed-color-bake-glb-20261129.json)
[Existing Bake color preparation evidence](validation/existing-bake-color-preparation-20261129.json)
[Posed intrinsic normal Bake evidence](validation/posed-intrinsic-normal-bake-20261129.json)
[Historical normal Bake conversion evidence](validation/historical-intrinsic-normal-bake-20261129.json)
[Filtered historical normal Bake evidence](validation/filtered-historical-normal-bake-20261129.json)
[Two-sided historical normal Bake evidence](validation/two-sided-historical-normal-bake-20261129.json)
[Portable MToon back-face evidence](validation/portable-mtoon-back-faces-20261129.json)
[Direct VRM 1.0 prepared Bake evidence](validation/vrm1-prepared-bake-back-faces-20261129.json)
[Prepared VRM 1.0 shade expression evidence](validation/vrm1-prepared-bake-shade-expressions-20261129.json)
[Prepared VRM 1.0 emission expression evidence](validation/vrm1-prepared-bake-emission-expressions-20261129.json)
[Prepared VRM 1.0 base-color expression evidence](validation/vrm1-prepared-bake-base-color-expressions-20261129.json)
[Prepared VRM 1.0 texture-transform expression evidence](validation/vrm1-prepared-bake-uv-expressions-20261129.json)
[Archive-free VRM 1.0 texture coordinates evidence](validation/vrm1-import-extra-uv-20261129.json)
[VRM 1.0 transformed normal re-export evidence](validation/vrm1-transformed-normal-reexport-20261129.json)
[VRM 1.0 authored HDR re-export evidence](validation/vrm1-source-hdr-reexport-20261129.json)
[VRM 1.0 visible HDR paint re-export evidence](validation/vrm1-visible-hdr-reexport-20261129.json)
[VRM 1.0 painted HDR UV expression evidence](validation/vrm1-painted-hdr-uv-expressions-20261129.json)
[VRM 1.0 independent HDR paint evidence](validation/vrm1-independent-hdr-paint-20261129.json)
[VRM 1.0 patterned base and HDR paint evidence](validation/vrm1-patterned-base-hdr-paint-20261129.json)
[VRM 1.0 HDR, metallic and roughness paint evidence](validation/vrm1-mixed-channel-hdr-paint-20261129.json)
[VRM 1.0 base colour, shade and HDR paint evidence](validation/vrm1-painted-base-hdr-paint-20261129.json)
[VRM 1.0 independent base paint and changing source colour evidence](validation/vrm1-independent-base-hdr-paint-20261129.json)
[VRM 1.0 fitted base colour and opacity expressions evidence](validation/vrm1-fitted-base-hdr-paint-20261129.json)
[VRM 1.0 overlapping base colour and HDR paint evidence](validation/vrm1-joint-base-hdr-paint-20261129.json)

Vertex-position shapekey Mirror performs neighboring-cell search, exact
distance testing and seam agreement on the selected GPU. The device keeps
the donor index resident and returns ordered donor IDs. The worker preserves
the signed-zero displacement, logical work quota and owning rest-domain
transactions. Current evidence covers Arc desktop Wayland, synthetic OpenXR,
the headless numerical reference and scoped host sanitizers. Positive AMD and
NVIDIA execution and physical XR still require qualification.
[Vertex-position Mirror evidence](validation/key-mirror-gpu-20261128.json)

Exact authored and relative artist-frame Mirror use the selected GPU for
resident centroid queries and reversed-corner tests. The search retains
binary64 radius and rest error, ambiguity/refinement diagnostics, bounded
continuations and exact work accounting for successful operations. Ordered
host proof checks protect the vertex partition, involution and archive replay.
The two exact frame modes report when the rest mesh requires common
refinement. Native Wayland, synthetic OpenXR and the headless reference cover
the current authored workflows.
[Authored corner Mirror evidence](validation/key-mirror-authored-gpu-20261128.json)

The mesh worker performs deep keyed material preview validation with the
current cancellation token. Render and picking authenticate the exact
published owners. A view or placement change can reuse the proof within the
same generation, and new generations receive independent verification.
The prepared Mirror fixture records zero replays while consuming a worker
snapshot and pixel equality against the standalone range.
[Key material preview evidence](validation/key-material-preview-20261128.json)

The explicit Refined surface mode handles native meshes with strict
writable UV0 paint and representable native normal and tangent frames. A
resident BVH on the selected GPU enumerates overlapping reflected triangles.
The worker clips the paired triangles, proves coverage and correspondence,
and rebuilds the native mesh with the original and reflected piecewise
linear shapekey fields. UV pins and seams survive, and the editable paint
layers keep their exact texels and padding owners. The Arc fixture refines
10,000 input triangles to 60,000 with 1,045,824 logical work units.
[Refined surface Mirror evidence](validation/key-mirror-refinement-gpu-20261128.json)

Native rigged meshes keep their original skin rows at exact corners.
New rows interpolate the original triangle's joint weights without
pruning. Shared vertices remain indexed where both source fields agree.
Independent seams retain separate weights. The existing 32-influence
format limit rejects unrepresentable rows before publication. The native
rig hierarchy, bind matrices, pose, humanoid assignments, expressions and
first-source rig Restore survive. Save, re-edit after cold Open, Undo, Redo
and shapekey Restore preserve the verified endpoints. Imported and linked
source rigs and frame interpolation outside the native contract remain open.
[Native rigged Mirror evidence](validation/key-mirror-rigged-20261128.json)

Refined surface also retains native Bake maps on the strict writable UV0
grid, including masked coverage and separate FLOAT emission. For normal
maps, it retains a captured canonical frame with constant triangle
directions and zero keyed direction changes. The Bake data, donor, mask
and settings survive Save, Open, Undo, Redo and Restore. An ordinary
projection recipe can rebake on the refined topology. Standard GLB preserves
the demonstrated fully covered canonical normal map and tangents. Legacy
dynamic normal bakes and retained and texture-set material domains still
need their own adapters.
[Native baked Mirror evidence](validation/key-mirror-baked-20261128.json)

New refinements record the parameters and topology identities needed by
saved custom-cage and matching-source Bake recipes. On rebake, the worker
replays the selected GPU's refinement against the saved Shape Restore mesh
and verifies its indexed positions and triangles. Cage positions come from
the evaluated original cage. Matched donor samples retain their ordered
original triangle and use the existing projection distance checks. The
saved meshes stay editable and retain their original topology. A stale or
reordered dependency fails before modifying the target. Previously saved
refinements can obtain the record by restoring the original shape and
applying Refined surface again.
[Topology-dependent Bake evidence](validation/key-mirror-topology-bake-20261128.json)

Refined surface Mirror also supports unskinned imported PBR primitives with
representable normal and tangent frames. The original face drives each new
vertex's sampler coordinates. The writable atlas stays independent and keeps
its texel ownership and editable paint layers. Shape Restore keeps the exact
original import. Standard GLB preserves the original samplers for unpainted
surfaces. Editable GLB retains the full painted project and includes a portable
material preview. VRM and MToon bindings, and normal or tangent fields
outside the native frame contract remain open.
[Imported Mirror evidence](validation/key-mirror-imported-20261128.json)

Refined surface Mirror retains skinned glTF PBR primitives on their original
imported rig. The new skin rows follow the original weight field. Pose edits
and weight brushing follow the original source joint IDs across the refined
and untouched parts. The original instance identity survives native Save,
Open and project append. Standard GLB preserves the tested shared skin and
inverse binds. Refined VRM skins still need authoring support.
[Imported skin Mirror evidence](validation/key-mirror-imported-skin-20261128.json)

The original-node rest solver now accepts refined skinned glTF PBR meshes.
It preserves the current posed skin while moving or reparenting the rest rig.
Cross-skin reparenting retains the original weights and records the promoted
joint's source identity. Shape and Rig Restore preserve the other live domain.
Rig Restore refuses atomically if a removed palette entry still owns weights.
[Refined rest fitting evidence](validation/refined-source-rest-20261128.json)

Refined surface Mirror interpolates imported linear RGBA on the original
face of each new vertex. Coincident vertices keep their separate RGB and
alpha across seams. The native rest mesh owns the new samples, and Shape
Restore recovers the original import and its exact accessor identities.
The viewport and picking use the same samples. Standard GLB exports an
unpainted refined mesh with float `COLOR_0` and its material alpha mode.
Editable GLB restores the RGBA field and the independent paint layers on
cold Open. Native Wayland and synthetic OpenXR cover the authoring controls.
[Refined vertex color evidence](validation/refined-vertex-color-20261128.json)

Refined surface Mirror carries MToon 1.0 glTF material roles, artist frames,
original UV0 and UV1, animation and editable layers onto the refined mesh.
Standard GLB preserves the tested unpainted compatible shared roles.
Editable GLB preserves the exact painted native project. Refined VRM source
graphs and painted Standard MToon material baking remain open.
[Refined MToon evidence](validation/refined-mtoon-mirror-20261129.json)

Retopology Apply now projects a static, unbaked Refined Surface Mirror MToon
guide onto a separate editable patch. The selected GPU finds posed surface
correspondence and filters original Core PBR and MToon textures and paint.
The guide retains its original role transforms and typed-only UV1. The patch
owns separate UV0 role textures and editable visible and hidden paint layers.
Core vertex tint remains independent of MToon, and the guide keeps its
original materials, pose, and Shape Restore. Native Open and Editable GLB
restore both authoring endpoints. Standard GLB carries the tested unpainted
tinted patch as independent Core PBR and MToon materials. Live UV animation,
simultaneous vertex tint and color paint, and incompatible
front/back normal frames still need sampling adapters.
[Refined MToon retopology evidence](validation/refined-mtoon-retopology-20261129.json)

Static refined MToon guides with an unprepared canonical Bake and no vertex
tint can transfer both Bake normal planes. The selected GPU filters their
shared coverage and independent RGB8 or FLOAT radiance data. The patch owns
separate baked and intrinsic textures for each shading view. Clear Bake
reveals its intrinsic maps with the original editable paint intact. Undo,
retopology reapply, native Save/Open and Editable GLB preserve both normal
planes. Retopology adapters for tinted Bake and arbitrary back-face frame
conversion remain incomplete.
[Paired Bake retopology evidence](validation/refined-mtoon-baked-retopology-20261129.json)

Static standalone prepared MToon guides also preserve both intrinsic and
baked normal maps through Retopology, alongside editable paint and FLOAT
radiance. The selected GPU filters the normal samples. The worker evaluates
the actual prepared columns before encoding them in the patch's frames.
Unbaked guides with independently retained normal UVs keep both intrinsic
roles after a writable atlas edit. Earlier validation covers prepared Bake
on its current normal grid.
[Prepared MToon retopology evidence](validation/prepared-mtoon-retopology-20261129.json)

Retopology transfers an active retained normal domain as two complete
resolved normal maps. Material Bake coverage and paint stay independent,
including fractional and protected samples. Clear Bake reveals both original
intrinsic roles on the patch. A later topology edit and use as a paired Bake
donor preserve the two resolved maps. Standard GLB exports both normal
roles, and native Save/Open and Editable GLB preserve the complete project.
The tested retained input uses RGB8 baked emission. Mixed prepared typed
collections and incompatible two-sided normal frames still need adapters.
[Retained Bake retopology evidence](validation/retained-bake-retopology-20261129.json)

An active resolved patch supports masked Bake and paint resolution changes.
Bake replaces both directions on writable texels and preserves both on
protected texels, including where material coverage is zero. Resize filters
the resolved normal maps independently of material coverage in the same
GPU pass. The fixture preserves the recipe and exact native history across
64-to-128-to-64 resize. Editable GLB retains the enlarged project. Standard
GLB refuses the fixture because its Core normal grid exceeds the portable
error bound.
[Resolved Bake editing evidence](validation/resolved-bake-editing-20261129.json)

The native UV workspace can edit a standalone static atlas with an active
resolved normal pair. The transfer uses the original triangle and corner
correspondence. The selected GPU filters both complete normal maps, intrinsic
textures, material Bake and the editable paint layers. The worker encodes
directions in the new tangent basis and retains the separate normal coverage.
Pin-only edits keep the original Bake owner. Native Save/Open, Undo/Redo and
Editable GLB preserve the resolved project. The fixture exercises RGB8
emission. Prepared typed texture-set collections remain open.
[Paired Bake UV evidence](validation/paired-bake-uv-20261129.json)

A standalone skinned or morphed atlas with an active canonical paired Bake
can translate charts with aligned intrinsic normal UV0. Mouse, ray and stick
motion snap to the paint grid. Apply certifies exact triangle UV derivatives
and the global UV equality partition so the renderer can recompute the same
tangent frame in each pose. The GPU transfers both normal components and the
editable paint. Native Save/Open and Editable GLB retain the skin, pose and
shape keys.
[Deformable paired Bake UV evidence](validation/deformable-paired-bake-uv-20261129.json)

A standalone MToon 1.0 patch with a skinned or morphed paired RGB8 Bake can
also scale, rotate and repack its authored UVs. Apply retains the original
writable paint grid and its ordered corners for the two normal maps and the
intrinsic material. The renderer and Bake donor use this grid with the
evaluated pose. Clear Bake reveals the original textures through the same
coordinates. Native Save/Open and Editable GLB preserve both layouts, and
Undo restores each edit.
[Retained paired Bake UV evidence](validation/frame-changing-paired-bake-uv-20261129.json)

Standard GLB preserves both coordinate streams, the rig, active shape keys,
and independent Core PBR and MToon normal images when the deformation
preserves the tangent frame. Each triangle can follow one rigid or uniformly
scaled joint. The shape-key check covers simultaneous weights across the
native range, including the risk of a handedness reversal. Export validates
the texture binding and normal-map error over the original UV triangles.
Multi-joint blending, nonuniform joint transforms, frame-changing shape keys,
prepared typed collections and physical FLOAT UV transfer remain open for
this portable material path.
[Portable deformable paired Bake evidence](validation/portable-deformable-paired-bake-20261129.json)

An edited retained MToon atlas supports Bake in its active local skin and
shape-key pose. Matching source triangles and custom cages can use the
original ordered topology even after an authored UV seam duplicates vertices.
Projection evaluates the visible target geometry and writes PBR and MToon
normals on the retained atlas. Four-sample Bake, protection masks, resolution
changes, native Save/Open and Editable GLB retain the project and Bake recipe.
[Posed retained Bake evidence](validation/posed-retained-rebake-20261129.json)

Posed Bake supports an original imported skin with a writable source atlas
and native texture sets linked to an imported rig. Ray and cage projection
use the evaluated pose. Original graph positions enter the centered Bake
space before float rounding, while tangent and normal frames follow the
viewport. Independent paint layers, skin, morphs, source images, sibling
material sets and the saved recipe persist. Posed projection with concurrent
vertex-color or frame preparation on a source-owned atlas remains open.
The linked native texture-set result round-trips through Editable GLB.
[Linked source-rig Bake evidence](validation/linked-rig-bake-20261129.json)

Editable GLB now emits a finite portable view of an imported HDR Bake on its
original writable atlas. Core PBR and the MToon variant own separate normal
textures. Both point to the same measured finite emissive image and strength.
The native package reopens the exact source scene, including hidden donors,
the Bake recipe, skin, shape keys, and FLOAT emission.
[Imported HDR Editable GLB evidence](validation/linked-hdr-editable-20261129.json)

The native shape preview preserves continuous normals and tangents across
retained MToon UV seams, including with curved shape keys and blended skin.
The original vertex IDs determine the smoothing groups. Differences in
evaluated position or active skin weights keep edited branches separate.
Paint queries and Bake project against the same evaluated surface as the
viewport. Standard GLB still requires a frame-preserving deformation for
these paired materials. Editable GLB retains the complete native project.
[Curved retained UV seam evidence](validation/smooth-uv-seam-20261129.json)

Standalone retained MToon patches now support shape-key authoring and live
sculpt preview after cutting UV seams. The retained owner keeps the exact
paint and Bake roles through edits, ordered Save, Undo, Redo and Restore.
Smooth shares neighbors across copies that still represent a continuous
surface. Vertex-position Mirror uses the selected GPU to resolve the reflected
displacements. Refined Surface Mirror for a retained atlas remains open.
[Retained MToon shape authoring evidence](validation/retained-mtoon-shapes-20261129.json)

Paint resolution supports both canonical Bake normals on a native patch and
on editable native material texture sets. Enlarging replicates whole cells
exactly. Reduction filters both tangent-space fields together on the selected
GPU with shared coverage and independent RGB8 or FLOAT emission. A separate
RMS limit for each normal map catches loss that the aggregate error can hide.
Resize preserves the Bake recipe, guide, underlying paint and native history.
Resizing the original authored-source Bake grid and prepared paired-normal
reprojection still require their own adapters.
[Paired Bake resize evidence](validation/paired-mtoon-resize-20261129.json)

A standalone native patch with static MToon 1.0 and a canonical paired
Bake can serve as an ordinary Bake donor. The selected GPU samples both
intrinsic normal images and filters both baked directions with shared
coverage. The worker blends each pair in the donor's placed frame and
encodes the result in the recipient's frame. Ordered multi-donor projection
keeps each hit bound to its own material. A single-role recipient refuses
the edit if the normal directions differ. Native Save/Open, Editable GLB,
Undo, Redo and cancellation preserve the donor and its editable paint.
[Paired Bake donor evidence](validation/native-paired-bake-donor-20261129.json)

Paired native Bake projects both normal roles across material collections.
The selected GPU filters the owning donor member's Bake and intrinsic maps.
The primary and additional native MToon recipients retain both planes under
their own writable paint. Ordinary sibling members preserve their single-role
path. The full native scene retains face membership and authored layers across
Save/Open and Undo/Redo. Cancellation and a refused single-role target leave
the original project intact. Prepared typed members in retained polygon
collections still need a paired adapter.
[Paired material-set Bake evidence](validation/paired-member-bake-20261129.json)

The paired native donor path honors Core PBR and MToon 1.0 normal orientation
for permitted back-face hits. The actual cage ray determines sidedness when
it differs from the target normal. Reflected placement, rotated intrinsic
UVs, partial donor coverage, and exact transactional acceptance are covered.
Standalone native Bakes without an intrinsic PBR image retain both roles in
Standard GLB whenever the shared-frame proof passes. Editable GLB retains the
project and its preview tangent stream when the normal proof refuses.
[Paired back-face Bake evidence](validation/paired-backface-bake-20261129.json)

Back-face Bake also supports prepared standalone Core PBR and MToon donors
and the retained Core PBR polygon source model. The GPU filters both prepared
normal maps through their own UVs, including independent retained normal
coordinates after an atlas edit. The worker applies the appropriate Core PBR,
MToon 1.0 or legacy MToon orientation. Reflected retained polygon fixtures
verify both material members, including a prepared donor with FLOAT emission.
Strict refusal, ordered Save, Undo/Redo and Editable GLB preserve exact state.
[Prepared and retained back-face evidence](validation/prepared-backface-bake-20261129.json)

Standard GLB now preserves both normal roles and separate FLOAT emission from
a painted standalone native paired Bake. The selected GPU composes the two
normal maps from independent intrinsic sources and the shared Bake coverage.
The exporter assigns the Core PBR and MToon 1.0 maps to separate materials on
the same tangent frame and certifies the sampled output domain. The fixture
covers aligned and independently sized clamp-linear grids and exact native
recovery through Editable GLB. Standard export refuses unrepresentable
directions atomically. Animated or deformed sources and arbitrary frames
remain open.
[Paired Bake Standard GLB evidence](validation/paired-mtoon-standard-glb-20261129.json)

For eligible native material collections, Standard GLB carries each paired
Bake as a Core PBR default and an independent MToon variant on the same
primitive. Both materials retain their own normal and FLOAT radiance data.
GPU composition supports independently sized clamp-linear intrinsic normals
with a common tangent basis. Error checks follow the member's actual
triangles. Ordinary siblings, ordered membership, and exact authoring data
are preserved. Prepared imported material-set exporters, arbitrary tangent
frames and live UV animation still need adapters.
[Paired material-set GLB evidence](validation/paired-member-standard-glb-20261129.json)

New imported paint atlases separate discontinuous RGBA edges, including
seams with an endpoint inside a connected region. Bake's Prepare source
colors action now resolves the original texture roles on the selected GPU
into the refined writable atlas. Native preparation retains the visible
and hidden paint tiles and derives a separate PBR color field. The receipt
binds that field to the exact refined rest corners. It certifies the
vertex RGBA projection and carries the original source sampler data in
the project. The source texture resampling has its own filtering limits.
A UV edit and indexed split regenerate the field from the same rest
authority. Standard GLB exports the prepared masked atlas, and a Bake
with Author portable normal targets also round-trips through Editable GLB.
Previously combined charts need enough atlas separation to pass the
same error proof.
[Refined writable color evidence](validation/refined-color-bake-20261128.json)

Explicit polygon conversion of unbaked refined glTF core PBR keeps both
RGBA seam sides, the editable paint grid and a restorable copy of the
original source. The visible pose becomes editable polygon geometry.
Apply resamples the texture roles on the selected GPU and re-encodes the
posed normal field against the polygon UV0 derivatives. Native history,
standard GLB, nested Wayland and synthetic OpenXR cover the conversion.
[Refined polygon evidence](validation/refined-polygon-color-20261128.json)

Unbaked prepared refined PBR also enters this workflow. Conversion uses the
resolved base color and each layer's prepared PBR plane and retains the
original two-plane material and paint in Restore. Posed normals can come
from an unbaked version 1 portable normal preparation on the same UV0 atlas.
[Prepared polygon evidence](validation/prepared-refined-polygon-20261128.json)

Conversion also preserves active core PBR Bake contributions on the
refined prepared atlas. Conventional Mikk and version 1 portable normal
detail stay separate from intrinsic normals and editable paint below
polygon editing. Clear Bake, native history, Restore and Editable GLB keep
their distinct endpoints.
[Baked polygon evidence](validation/baked-refined-polygon-20261128.json)

Refined core PBR polygon edits preserve visible and hidden FLOAT emission
paint, the explicit absolute material background and the independent FLOAT
Bake field on the same writable UV0 grid. The resulting polygons remain
editable. Clear Bake removes the Bake contribution, and Restore recovers
the original source. Standard and Editable GLB preserve native FLOAT
records on reopen. UV layout changes that need FLOAT resampling, independent
normal domains and refined MToon remain open.
[FLOAT polygon evidence](validation/hdr-refined-polygon-20261128.json)

Retopology creates a separate editable patch from unbaked or prepared
refined core PBR guides. Projection uses the visible guide pose and
samples the genuine base texture and vertex color field directly.
The patch retains its mapped intrinsic material, editable paint and
independent FLOAT Bake. The hidden guide retains the original rig, morphs
and material. Native history and Standard and Editable GLB preserve the
tested endpoints. Refined MToon, independent normal domains and a general
source-seam quality proof on arbitrary patches remain open.
[Refined retopology evidence](validation/refined-retopology-20261129.json)

Bake traces ambient occlusion on the selected GPU through the native
source BVH. It preserves the original biased cosine hemisphere, inclusive
ray distance and ordered native output. Continuation batches poll for
cancellation and read back blocked-ray counts.
[GPU ambient occlusion evidence](validation/bake-ambient-gpu-20261128.json)

Ordinary and cage-based Bake projection use the same device-resident index.
The watertight ray and edge recovery preserve native triangle order, finite
front and back bounds, their shared per-ray budget and the original tie
rules. Projection returns bounded hit batches for the Bake material stages.
[GPU Bake projection evidence](validation/bake-projection-gpu-20261128.json)

Bake's target atlas uses the selected GPU for pixel-centre coverage,
writable-mask admission, deterministic first-face ownership and overlap
counting. It preserves native top-left boundaries and the rectangle sample
budget. GPU batches read back only winning barycentrics and ordered block
ranges for the existing target-frame and material stages.
[GPU Bake target raster evidence](validation/bake-raster-gpu-20261128.json)

For ray-based Bake, compacted target samples feed cage-ray preparation and
source projection on one device queue. Per-span corner data replaces the
host upload of one ray per target texel. Destination samples, hit records
and ordered block ranges are read after tracing. Cage bounds, overlap,
protection, cancellation and both work budgets retain their native rules.
[Resident cage-ray evidence](validation/bake-resident-cage-20261128.json)

Bake samples original material role images and precomposited maps in
bounded GPU batches. The device preserves independent UV sets, glTF affine
sampling, legacy wrapped and clamped texel centres, and one application of
material factors. The worker keeps original atlas order through normal-frame
evaluation, FLOAT emission authority and publication.
[GPU Bake material evidence](validation/bake-material-gpu-20261128.json)

Raw Bake material sampling now composites immutable sparse paint on the same
device queue. It uses the original clamped FLOAT bilinear taps, padding owners,
per-channel coverage and layer order, with distinct common/PBR color and
independent baked AO. Explicit FLOAT radiance resolvers keep their existing
authorship.
[GPU sparse Bake evidence](validation/bake-overlay-gpu-20261128.json)

Original and canonical baked normal-map samples use the selected GPU.
The original sampler retains independent coordinates and affine addressing.
Canonical detail reads the current UV0, the baked coverage and its padding
owners. Raw tangent-frame evaluation and explicit prepared normal resolvers
remain on the worker.
[GPU Bake normal evidence](validation/bake-normal-gpu-20261128.json)

Native and typed HDR Bake sources use GPU radiance resolution. The GPU
filters the original image and sparse legacy and absolute coefficients in
their independent coordinate domains, then preserves the native FLOAT
rounding and overflow rules. Explicit physical backgrounds and sources without
images use the same path. Caller-provided source resolvers run on the worker.
[GPU HDR Bake evidence](validation/bake-radiance-gpu-20261128.json)

Retained polygon Bake also filters FLOAT emission and authored normal texture
samples on the GPU. The prepared and native normal roles use their own retained
coordinates. Normal-frame transport and logical triangle validation stay with
the existing field owner.
[Retained GPU Bake evidence](validation/retained-bake-gpu-20261128.json)

Bake compiles eligible retained polygon PBR donor atlases on the selected
GPU before sampling the donor. The same material grid compositor serves
the viewport, export and Bake. Legacy fields keep exact color, ORM, emission
and coverage. FLOAT fields keep their original sparse radiance and omit the
intermediate byte emission image. The compiled atlas still passes through
the worker before the device samples it. Other retained material models
still use their existing atlas preparation.
[Retained Bake atlas evidence](validation/retained-bake-atlas-gpu-20261128.json)

Bake now samples eligible retained PBR donor color, ORM and legacy emission
directly from the allocations written by the device compositor. The donor
shares the existing 256 MiB texture-set allowance for those allocations.
Later fields beyond that allowance still use GPU compositing and sampling
through host staging. Bake samples independent normal and FLOAT emission
inputs in their authored coordinate domains.
[Resident donor atlas evidence](validation/retained-bake-atlas-residency-20261128.json)

Batched Bake reuses the device material and FLOAT radiance samplers for
recently sampled donors. Each cache accounts for actual buffer allocation
sizes and evicts before exceeding its 32 MiB shared allowance. A larger
sampler can use the original single-field workspace. Allocation failure
releases cached buffers and retries on the selected GPU. The Bake keeps
native result order and cancellation behavior across material switches.
[Bake sampler reuse evidence](validation/bake-sampler-reuse-20261128.json)

GPU Bake material batches send each distinct UV domain once per texel.
Texture roles sharing a domain still apply their own affine transform,
wrap and filter. The device returns color and ORM plus the emission,
separate PBR and normal channels the worker needs. The material and sparse
paint kernels use the same packed record, including the invalid-coordinate
flag and normal alpha coverage. FLOAT radiance has its own sampling path.
[Bake material transfer evidence](validation/bake-material-transfer-20261128.json)

Bake resolves seam padding on the selected GPU. An eight-neighbor frontier
visits fillable texels in shortest-path order. Ties select the earliest
projected seed in row order, matching the original FIFO. Protected texels,
misses and other projected texels are barriers. The device returns padded
texel pairs, and the worker copies the original RGB8 and FLOAT channels
from the projected seed into the detached result.
[GPU Bake padding evidence](validation/bake-padding-gpu-20261128.json)

Compact HDR Bake now derives the varying-channel mask from exact device
summaries of resolved radiance. Each GPU batch reports 24 bytes of bitwise
intersection and union. Gutters inherit projected samples, and unfilled
texels contribute zero radiance. The worker validates and writes the native
field in one atlas pass. Dense and compact archive choices follow the
existing paint budget, with binary coverage, signed zero and subnormal
coefficients preserved.
[GPU HDR Bake storage evidence](validation/bake-hdr-storage-20261128.json)

Eligible 512–2048 current-grid RGB8 Bake materials now composite color, ORM
and legacy emission on the selected GPU. Their ordered paint, coverage,
native normal-map output, and GLB export match the preceding implementation.
Independent source-coordinate and prepared material adapters and further
GPU baking work remain open. [Arc Bake evidence](validation/native-bake-composite-gpu-20261127.json)

The same pass now resolves native tangent normals with the original byte
rounding and padded coverage. Arc Release and the 2048-pixel GLB fixture
confirm exact output. The CUDA and ROCm paths built and rejected missing
devices. [Native Bake normal evidence](validation/native-bake-normal-gpu-20261128.json)

Native prepared `COLOR_0` materials without original texture samplers now
use the same device compositor for separate common and PBR outputs. Arc
validation confirms exact layered and baked color, alpha, native project
reopen, and standard GLB export. Original texture samplers and retained
paint coordinates still need GPU coverage.
[Prepared color evidence](validation/prepared-color-gpu-20261128.json)

Original UV0 base color, ORM, occlusion and legacy emission now sample on
the device for axis-aligned transforms and source images that fit the paint
grid. Exact Arc tests cover nearest and linear filtering, clamp, repeat,
mirrored repeat, paint and Bake coverage, and prepared PBR alpha. Larger
original images, coupled UV axes and retained-coordinate sampling still
need GPU coverage. [Original texture evidence](validation/source-texture-gpu-20261128.json)

Rotated and sheared UV0 source textures that fit the native grid now use the
selected GPU. It resolves coupled taps in bounded batches and preserves the
original nearest and bilinear rounding. Arc validation covers mixed and fully
coupled material roles, native Bake and prepared alpha.
[Coupled UV0 texture evidence](validation/coupled-source-texture-gpu-20261128.json)

The selected GPU also composites original UV0 textures larger than the paint
grid. Color and prepared PBR, ORM with separate occlusion, and emission keep
their respective output dimensions within the existing limits of 8,192 texels
per side and 16,777,216 pixels per image. Paint, padding and Bake sample the original
native grid. Device readback is bounded and carries the requested planes for
each output size. Independent retained paint coordinates and other source-aware
baking still need GPU coverage.
[Larger source texture evidence](validation/large-source-texture-gpu-20261128.json)

Native HDR package export and exact replay now compose FLOAT emission
scanlines on the selected GPU for eligible writable rasters. The device reads
legacy Bake bytes and dense or compact FLOAT Bake, applies masked layers in
order and resolves the original UV0 background. Legacy and physical Bake
retain their binary32 and binary64 rounding rules. The host reads bounded
chunks for OpenEXR and portable GLB encoding.
[FLOAT emission raster evidence](validation/float-emission-raster-gpu-20261128.json)

The same native HDR package path samples eligible authored MToon UV0
emission textures on the selected GPU. It preserves VRM 0.0 shared UV
rules and the FLOAT boundary between the VRM 1.0 emission role transform
and the retained image sampler. Original sampler wrapping, nearest and
bilinear filtering, and material-relative versus absolute energy remain
independent. Animated and alternate-coordinate roles still require their
own export preparation.
[Typed emission raster evidence](validation/typed-emission-raster-gpu-20261128.json)

Editable GLB now resamples native FLOAT emission on the selected device in
admitted writable paint domains. It composites the native coefficients in
layer order, filters them independently, samples an eligible original UV0
background and returns bounded RGB radiance for the existing PNG encoder.
The authored FLOAT project stays embedded in the file. Arc validates exact
radiance across six raster cases and exact worker output at the 256, 512 and
1024 controller policies.
[Editable emission evidence](validation/editable-emission-gpu-20261128.json)

Native and authenticated retained texture sets now use the selected GPU
for FLOAT emission rasterization in Editable GLB and for Standard GLB's
exact FLOAT resource and replay. The current texture-set coordinates and
the existing precision bounds govern PBR and admitted static MToon 1.0
emission. The portable encoder reads RGB and coverage. Exact package replay
reads radiance and all seven authored coefficients. Alternate-coordinate
and arbitrary typed source resampling still require their own adapters.
[Texture-set emission evidence](validation/texture-set-emission-gpu-20261128.json)

The selected GPU also composites color, opacity, ORM, and legacy emission
on admitted native and retained texture-set grids. Native Bake tangent
normals use the existing normalization kernel. Typed MToon keeps its raw
padded Bake normal and coverage, which its separate material evaluator uses.
The compositor borrows the authenticated raster and uploads shared paint
tiles once per field in bounded batches. Independent normal transport and
portable reparameterization still have their own work paths.
[Texture-set material evidence](validation/texture-set-material-gpu-20261128.json)

Portable normal reprojection for retained texture sets now uses the selected
GPU to sample the before normal image, apply the placed before and current
frames, and encode the destination tangent-space texel. This covers both
native Bake detail and prepared normal roles. Chart layout and exact
evaluation for numerically sensitive samples retain their native C++
paths. The source normal owners remain part of the actual export decision.
[Retained normal raster evidence](validation/retained-normal-raster-gpu-20261128.json)

The portable normal certificate now tests the same atlas, edge, shape and
posed-skin probes on the selected GPU. Rounded intervals enclose the
source and reconstructed directions. A definite verdict must lie wholly
on one side of the 0.02-radian limit. Ambiguous probes are evaluated by the
existing full-precision check. The worker retains the original traversal
and charges the same work through the first failing probe.
[Retained normal certificate evidence](validation/retained-normal-certificate-gpu-20261128.json)

Prepared-source HDR Editable GLB now resolves original emissive textures and
layered FLOAT emission together on the selected GPU. Original UV sampling and
the writable atlas retain their independent coordinates and filters. The
worker reads final RGB radiance in budgeted batches for portable encoding.
[Mapped source HDR evidence](validation/mapped-source-emission-gpu-20261128.json)

The same prepared-source Editable GLB compiler now runs its Core PBR
color, alpha, occlusion, roughness, metallic, and legacy emission overlay
on the selected GPU. Original role samples stay on the device while the
compositor resolves the sparse authored and baked layers. The work limit
can stage a single original image without changing the compiled output.
[Mapped source material evidence](validation/mapped-source-material-gpu-20261128.json)

Standard GLB can emit spatially varying paint in its own texture
coordinate set when the affected role's original contribution is
constant or fully covered across the sampled surface. Untouched roles
preserve their original sampling. The selected GPU encodes the native
atlas and the exporter verifies masked alpha before changing its
binding. General mixed independent sampling and physical headset
qualification remain open.
[Spatial Standard GLB evidence](validation/spatial-source-paint-glb-20261128.json)

A uniform partial coat over a varying source map now stays on its
original UVs in Standard GLB. The selected GPU transforms source texels
in linear light for color, metallic-roughness and emission. The export
keeps the sampler, original image size, and untouched packed channels.
[Uniform source coat evidence](validation/uniform-source-coat-20261128.json)

Uniform-coat Standard GLB supports varying texture alpha with a
transported cutoff when vertex alpha is constant. When vertex alpha
varies, a proved all-pass or all-discard mask preserves exact visibility.
Both paths keep the original alpha texture bytes and sampling.
[Uniform mask cutoff evidence](validation/uniform-mask-cutoff-20261128.json)

Standard GLB applies the same prepared-source paint compiler in scenes with
a separate physical light. It retains visible HDR fields as FLOAT32 and
recovers the full native project, including hidden physical owners.
[Mixed Standard GLB evidence](validation/mixed-source-hdr-20261128.json)

Prepared-source Core PBR objects can also carry their own HDR paint in
Standard GLB with constant or varying original emission.
The native package verifies retained triangle and writable UV ownership,
replays FLOAT32 rows and preserves the original texture sampling for other
roles. The GPU resolves varying original emission on the writable atlas
using the original transform, wrap and level-zero filter. The static GLB
fallback is bounded by the atlas resolution.
[Same-surface Standard HDR evidence](validation/single-surface-hdr-20261128.json)
[Varying source HDR evidence](validation/varying-source-hdr-20261128.json)

Prepared Core PBR HDR bakes compile color and ORM with GPU compositing
and emit a rest-pose normal map in their retained tangent frame. The
native package preserves the donor, exact FLOAT Bake and editable layers.
[Prepared source Bake HDR evidence](validation/baked-source-hdr-20261128.json)

For prepared HDR bakes without tangents, the exporter generates an outbound
MikkTSpace frame and tangent morph deltas from the writable atlas. Imported
normal and POSITION targets remain intact.
[Generated Bake tangent evidence](validation/baked-generated-tangents-20261128.json)

Prepared Core PBR HDR Bake preserves varying MASK alpha where the compiler
can bound native and emitted visibility over each entire triangle. The
export can keep distinct visible and hidden triangles in a single material.
Cutout edges within a triangle remain open.
[Baked MASK evidence](validation/baked-mask-20261128.json)

Static imported MToon 1.0 with a prepared atlas now exports physical and
relative emission paint to Standard GLB. The selected GPU resolves the
original UV0 or UV1 emission role with the existing source sampler. The GLB
retains the typed shading and normal roles and displays the compiled atlas
after a portable re-import. General portable painted color and animated
emission transport remain open.
[Prepared MToon emission evidence](validation/prepared-mtoon-hdr-20261128.json)

Static prepared MToon1 HDR Bake supports a shared glTF base color role with
independent or linked shade. It emits the baked color, authored normal, ORM
and emission atlas in Standard GLB, with exact native Save, Undo/Redo and
recovery. The GPU compiles linked shade to its own atlas. Shade beyond the
portable range retains its native authoring data. Standalone imported MToon
also projects both normal roles from a typed donor into separate native
planes. A partial rebake keeps both directions on misses. Standard GLB
displays the authored MToon normal and stores both planes for native recovery.
UV Apply on existing geometry now transports both normal planes and FLOAT
Bake and paint while preserving the original image samplers. The selected
compute GPU filters Bake color, alpha, ORM, coverage, legacy emission and
both tangent normal planes. It also filters baked FLOAT emission from
native dense and compact storage, preserving subnormal coefficients and
the full finite Bake radiance range. The same dispatch converts and encodes
both normal planes in the new Mikk frame and enforces the 0.02-radian error
limit. Arc matches the reference normal bytes and refuses singular frames,
mixed handedness within a triangle, and excessive quantization error.
The selected GPU also filters editable layers for this UV Apply path,
including channel-specific coverage, masks, legacy and FLOAT emission.
For Bake maps, the device resolves the source correspondence and padding
ownership from the destination triangle and its barycentric coordinates.
Editable layers can also resolve that correspondence on the device and
sample native sparse tiles directly. The bounded GPU staging path handles
layers that exceed the residency budget.
Topology-changing transfer, broader deformation and physical headset
workflows remain open.
[Prepared MToon1 Bake evidence](validation/prepared-mtoon-bake-20261128.json)
[Linked MToon shade evidence](validation/prepared-mtoon-shared-shade-20261128.json)
[Paired Bake evidence](validation/prepared-mtoon-paired-bake-20261128.json)
[Paired Bake UV evidence](validation/prepared-mtoon-uv-bake-20261128.json)
[GPU Bake UV evidence](validation/prepared-mtoon-uv-gpu-20261128.json)
[Fused GPU Bake UV evidence](validation/prepared-mtoon-uv-map-gpu-20261128.json)
[GPU Bake tangent conversion evidence](validation/prepared-mtoon-uv-normal-gpu-20261128.json)
[GPU editable paint UV evidence](validation/prepared-mtoon-uv-layer-gpu-20261128.json)
[GPU Bake UV correspondence evidence](validation/prepared-mtoon-uv-points-gpu-20261128.json)
[GPU resident editable-layer evidence](validation/prepared-mtoon-uv-resident-gpu-20261128.json)

## Current validation — 2026-11-27

The [current handoff](HANDOFF.md) records the exact combined Release, Arc,
Wayland and synthetic OpenXR checkpoints, focused sanitizer results and
remaining regression work. The dormant-paint fix on main has a fresh
Release build and three focused native results. The full production goal
remains active.

Authenticated retained PBR texture-set meshes now support native shapekey
authoring, posed material picking and desktop shape sculpt. Per-triangle
geometric frames follow the pose while source imagery, channels and
coordinates keep their original owners. The current Scene40 format
preserves the shape, retained paint and Restore capsule together.
Standard and Editable GLB carry vertex displacement and the per-corner
normal and tangent endpoints required by the qualified materials. Release,
ASan/UBSan, nested DomeD Wayland, independent OpenGL on software and Arc,
and synthetic OpenXR cover the reported workflows. Typed MToon for retained
sets, nonlinear mixed-weight portable lighting,
and physical headset acceptance remain open.
[Retained texture-set shapekey evidence](validation/retained-texture-set-shapekeys-20261127.json)

New and replaced shapekey endpoints preserve artist normal and tangent
offsets after UV edits, including when the edited positions return to rest.
The original paint and sampling replay remain exact through Undo, Redo and
Cold Open. Historical independent-corner projects replay their saved frame
calculation exactly, and new edits preserve their existing endpoints and
Restore capsule. The `9db1ed93` full Release failure reproduced on the
previous product code and passes the focused check on `2d171233`.
[Artist-normal evidence](validation/post-uv-artist-normal-20261127.json)

Retained PBR sets now donate and receive editable Bake data with active
shapekey weights. Authenticated posed triangles drive ray and matching
projection, conditional AO and custom cage placement. Normal detail is
encoded in the original material basis so it continues to follow the shape.
Native and independently prepared normal targets preserve editable layers,
separate grids, and FLOAT emission. The Bake recipe restores settings
and uses the scene's current poses when reapplied. Native project and
GLB round trips preserve the baked results and the original source history.
[Posed texture-set Bake evidence](validation/retained-texture-set-posed-bake-20261127.json)

Retained PBR polygon texture sets now support native Surface Heat, weight
painting, combined skin and shapekey preview, picking and Bake. The bounded
admission counts original and current material owners before allocating a
request. The native worker, DomeD Wayland and synthetic OpenXR bind paths
produce byte-identical projects at the same radius. Wayland also covers
Cancel, Undo and Redo. Synthetic OpenXR exercises posed reopen and
custom-cage Bake on software GL and Intel Arc. Linked VRM 1.0 accessories
retain their original joint identities in Standard and Editable export.
Portable GLB and VRM export explicitly refuses active normal frames beyond
the angular limit.
Physical device tests and production scenes remain open.
[Retained texture-set skin evidence](validation/retained-texture-set-skin-20261127.json)

Selected-mesh Surface Heat now handles retained avatar parts and independent
native accessories in one transaction. The complete source instance remains
the authority for retained anatomy. Each native accessory uses its own rest
geometry under the shared reference rig. Both CC0 VRoid fixtures verify
selection-order independence, exact cancellation and persistence, and one
Undo/Redo. A linked VRM 1.0 texture-set fixture also verifies first binding
of the reference and its accessory in the same operation.
[Mixed-target binding evidence](validation/surface-heat-mixed-targets-20261128.json)

The native Scene selection dialog provides desktop multi-selection in the
same hierarchy as XR. It preserves the active mesh when still selected and
commits selection independently of authoring history. The native Wayland
workflow verifies keyboard and pointer confirmation. In synthetic OpenXR,
additive contact selection and controller binding reproduce the corresponding
expected saved project for each CC0 base. Physical headset verification
remains open.
[Mixed-target frontend evidence](validation/surface-heat-mixed-frontends-20261128.json)

Surface Heat resolves missing component seeds by ranking visible, eligible
handles within the configured radius before solving. The native folded-panel
fixture verifies occlusion, exact distance ties, a farther visible candidate,
nondeforming bones, and atomic refusal with an insufficient radius. A native
Wayland bind, Save and Undo/Redo reproduce the expected weights. The retained
and native CC0 VRoid articulation cases pass with exact prior project output.
[Visible seed evidence](validation/surface-heat-visible-seeds-20261128.json)

Surface Heat now keeps its screened matrix, incomplete Cholesky factor and
iterative weight fields on the selected GPU. The background worker still
prepares geometry, visibility, and the factor. Each joint uploads its seed
field and reads back the certified solution. The original residual,
maximum-principle and partition checks still apply.
[GPU Surface Heat evidence](validation/gpu-surface-heat-20261128.json)

Surface Heat now keeps its iteration coefficients and convergence check on
the GPU through bounded batches. The worker polls batch status and still
requires original-residual replay before field adoption. Tests cover a field
that stops after one iteration and cancellation followed by exact retry.
[Batched Surface Heat evidence](validation/gpu-surface-heat-batches-20261128.json)

Surface Heat now groups disconnected positive-diffusion components by their
admitted joint set. Single-joint components receive exact unit weight before
GPU allocation. Every coupled block retains its original matrix entries and
solves only the fields for its supported joints. The residual and pre-prune
partition bounds apply to each block.
[Compact Surface Heat evidence](validation/gpu-surface-heat-domains-20261128.json)

Volume Geodesic binds consistently oriented closed meshes to internal
deforming bones. It checks topology and seeds on the worker and propagates
through the certified material on the selected GPU. The Arc A770 results
preserve independent weights for disconnected solids and reproduce the native
Save across FLTK Wayland and synthetic OpenXR. Open avatar parts still need
surface binding or transfer. Positive CUDA and ROCm execution, production-size
avatar assemblies and physical headset verification remain open.
[GPU volume binding evidence](validation/gpu-volume-binding-20261128.json)

Surface Heat now covers independent native paint frames, authored POSITION
domains and prepared normal and corner-color recipes. Binding after key
creation and rebinding after Mirror keep the original role coordinates,
paint and normal detail, active morphs and rig history. The retained
memory cap, Cancel, Undo/Redo and a cold Save round trip are checked on all
four authored fixture cases. The native worker, DomeD Wayland and synthetic
OpenXR match exactly for the first-bind case.
[Authored frame binding evidence](validation/surface-heat-authored-frames-20261127.json)

Surface Heat supports editable retopology after Apply and explicit Bake.
The patch's topology records, atlas, hidden painted source and its rig
survive bind, weight painting, Save, Undo/Redo and rig Restore. Plain and
reflected/sheared source cases retain their stable quad, pin and seam.
Both GLB modes preserve the weighted pose in an independent geometry
consumer. Khronos still reports implicit tangent generation and skinned
node hierarchy advisories for these fixtures.
[Retopology skin evidence](validation/retopology-surface-heat-20261127.json)

Applying changed native retopology now carries editable layers, masks,
canonical Bake and independent FLOAT emission to the replacement. The
worker projects mesh attributes onto the previous rest surface, preserving
the native rig, pose and shapekey POSITION data under affine placement.
Native geometric key frames follow the replacement atlas. Save, cancellation
and one Undo/Redo retain both patch generations. Wire-only edits keep the
existing raster and deformation owners.
[Retopology reapply evidence](validation/retopology-reapply-20261127.json)

Rig and Shapekey Restore keep changed native retopology and the current
placement. Each rebased checkpoint keeps its own painted fields, Bake,
resolution, deformation and earlier history. The original edit order and
cross-references survive cold Open, and Apply, Restore and their Undo/Redo
remain transactional. The native Shapekey Restore confirmation defaults to
Cancel in nested DomeD Wayland.
[Retopology Restore evidence](validation/retopology-restore-20261127.json)

First retopology Apply projects the existing material slots of an
undeformed native reference. Paint layers, Bake and supported static
MToon roles follow the patch on their own grids. Interior raster samples
check that each destination triangle belongs to its chosen source material.
The original source becomes the hidden guide, and subsequent Apply uses
the patch's material ancestry.
[First material transfer evidence](validation/retopology-first-material-20261127.json)

First material transfer supports native guides with active morphs and skin
poses. The evaluated surface supplies ray and nearest-hit geometry. The
original triangle and UV order stays authoritative for paint. Canonical
Bake normals use the placed posed tangent frame and the quantized output
is checked against the patch frame. Supported static MToon texture roles
also use the posed surface. The original rig and morphs stay editable on
the hidden guide.
[Posed material transfer evidence](validation/retopology-first-material-pose-20261127.json)

First retopology Apply also converts prepared PBR material sets to editable
patch rasters, including a Bake from an imported GLB and a reflected, sheared
case with partial material Bake coverage and FLOAT emission. Paint and normal
coordinates come from the original per-slot owners. The hidden guide retains
its original data. Release, ASan/UBSan, nested DomeD Wayland, synthetic stereo
and Khronos GLB checks cover this path. Prepared MToon and physical headset
qualification remain open.
[Prepared PBR transfer evidence](validation/retopology-first-retained-20261127.json)

Direct first transfer of an imported PBR guide now resolves source role UVs,
vertex RGBA, normal frames and physical emission across both source triangles
in a reflected, sheared morph fixture. The published quad keeps separate
editable layers. Native persistence and Editable GLB retain the original
GLB and its pose. Focused Release and ASan/UBSan, nested DomeD Wayland,
synthetic OpenXR and GLB validation cover the original pre-Bake case.
[Imported PBR retopology evidence](validation/retopology-first-imported-20261127.json)

Single-material native Mikk Bake now emits explicit tangents in Standard and
Editable GLB. Geometry splits follow the complete ordered corner frames,
preserving skin influence and morph POSITION identity. Portable morph
NORMAL and TANGENT deltas reconstruct actual native endpoint frames. The
test fixtures cover the imported PBR patch and native mirrored charts with
two morph endpoints. Nonlinear intermediate poses and physical headset
qualification remain required.
[Native Bake tangent evidence](validation/native-bake-tangents-20261127.json)

Imported PBR guides with a prior authenticated Source8 Bake can now donate
their evaluated material to a first retopology patch. The two normal frames,
fractional common coverage and independent FLOAT emission resolve into a new
native Bake. Editable layers transfer separately. Ordered Save and cold Open
preserve the original guide's Paint8 bytes and donor recipe. Release,
ASan/UBSan, nested DomeD Wayland, synthetic OpenXR on Intel Arc and llvmpipe,
and Khronos GLB validation cover this canonical Mikk and vertex-component
case. Imported MToon, other independently prepared imported fields and
physical headset acceptance remain required.
[Prior imported Bake evidence](validation/retopology-imported-prior-bake-20261127.json)

Native MToon retopology preserves a shared Base/Shade image through Apply,
Save and cold Open when both roles use the same sampling. Independent
wrapping, filtering and transforms keep their own projected images. Native
paint continues to contribute to shadow shading on the shared role. This
passes MToon 0 and 1 worker controls, with a painted MToon 0 comparison on
Intel Arc and llvmpipe and synthetic OpenXR replay. The original imported
MToon 1 probe is retained as the failing baseline for first Apply.
[Shared MToon shading evidence](validation/retopology-mtoon-shared-shade-20261127.json)

Static imported MToon 1 now transfers on first Apply with original per-role
UV sampling, posed imported normals, shared Shade and view-space MatCap.
Separate Core PBR texture roles remain available and editable paint layers
survive Apply, changed-topology reapply, Undo, Save and Editable GLB. Actual
DomeD Wayland and synthetic OpenXR cover the admitted case. Animated roles,
prior imported Bake fields, combined tint and colour
paint, incompatible two-sided normals and physical XR remain required.
[Imported MToon retopology evidence](validation/retopology-imported-mtoon-20261127.json)

Static standalone imported retopology patches with a shared atlas normal basis
now export Core PBR and a selectable typed MToon 1 GLB material. Explicit
derivative tangents serve both independent normal images. Metallic and
roughness paint stay on the Core PBR material. Independent re-import and
stereo replay verify the two material interpretations, and Editable GLB keeps
the original native data.
[Portable MToon retopology evidence](validation/retopology-portable-mtoon-20261127.json)

Visible colour and material-relative emission now reach that GLB variant on
aligned static grids. The portable texture compiler resolves paint separately
for Base, shared Shade and emission and checks the filtered result against the
native shader. Independent Shade maps retain their original owner. Both HDR
and lower-strength authored emitters preserve their original multiplier.
[Painted portable MToon evidence](validation/retopology-portable-paint-20261127.json)

Static projected MToon and independent paint emission grids now also support
mixed resolutions in the portable variant. The compiler checks the union of
source, coverage and output filter cells, including the clamped boundary. The
qualified 64/128 imports preserve both native emission paths, shared Shade
where applicable, exact Editable persistence and the Core preview. Wider atlas
and resource-bound production coverage, cutoff-crossing paint, animated
sampling, absolute emission, physically baked and deformed variants, and typed
VRM remain required.
[Mixed-resolution portable MToon evidence](validation/retopology-portable-mixed-20261127.json)

Standalone retopology patches with native writable paint now expose the
desktop and XR paint resolution controls. The worker changes only the raster
and preserves the mesh, projected roles, hidden guide and layer metadata.
Budget refusal, cancellation, exact Undo and Redo, ordered Save and Editable
GLB are covered on a 64-to-256-to-512 painted MToon patch with 128-pixel
projected images. Portable GLB qualifies larger writable grids by checking
every filter cell intersecting the actual mesh UV triangles.
[Retopology paint resolution evidence](validation/retopology-paint-resize-20261127.json)

Native canonical Bakes now resize with standalone writable grids. Enlarging an
imported PBR retopology Bake retains exact normal, colour, ORM, common coverage,
FLOAT emission and authored layers. The tested reducing path uses coverage-
weighted material and normal samples, preserves sub-byte emission coverage and
measures reconstruction against the original grid. Ordered Save, exact history,
Standard and Editable GLB, prepared guide retention and controller workflows
are checked on the accepted patch.
[Canonical Bake resize evidence](validation/retopology-bake-resize-20261127.json)

Each native PBR material slot can now resize its own canonical Bake with the
paint grid while keeping its face domain, Bake recipe, sibling slots and hidden
Bake source. The second slot's enlargement preserves every original baked and
authored paint cell. The tested inverse reduction restores the original baked
data. Save, cold Open and history are covered through the native worker, nested
DomeD Wayland and synthetic OpenXR. Standard and Editable GLB preserve both
materials and their explicit normal-map tangents.
[Per-material Bake resize evidence](validation/texture-set-bake-resize-20261127.json)

Native MToon slots resize layered paint and canonical Bakes while preserving
the original typed roles and independent UV0 images. The tested MToon 1.0
fixtures cover varying shared shade, masked color, FLOAT emission, canonical
normals, exact history, and Standard and Editable GLB. Real DomeD Wayland and
synthetic OpenXR cover ordered publication. Original-source material grids,
wider portable export, larger assets, acceleration, and physical device
verification remain open.
[Native MToon grid resize evidence](validation/texture-set-mtoon-resize-20261127.json)

Standalone native meshes with a **Keep Paint** UV history can resize the
original writable atlas while keeping the authored display UVs and normal
frame authority. The tested workflows cover canonical and authored-normal
Bakes, hidden FLOAT paint, cold Open, a second UV edit, Restore, and baking
again at the new size. Both GLB modes carry the two UV streams and explicit
tangents.
[Retained native UV grid resize evidence](validation/native-uv-grid-resize-20261127.json)

Retained prepared PBR polygon material slots now resize the writable paint
and material Bake while preserving the exact independent normal field and
neighboring slots. The fixtures cover independent UV streams, hidden
physical paint and masks, dual-grid rebaking and Clear Bake, cold Open,
desktop and synthetic XR history, Standard GLB texture dimensions and
tangents, and exact Editable GLB replay. A 1024-pixel Document resize
retains the original 64-pixel normal field after cold Open.
[Prepared polygon grid resize evidence](validation/prepared-grid-resize-20261127.json)

Native polygon material slots with inherited vertex normals resize writable
paint before or after a Bake. Their existing normal maps keep the original
resolution and binary coverage through resize, partial rebake, cold Save
and Open, Undo and Redo, and append with donor remapping. Clear Bake restores
the inherited normals and material coefficients at the new size. The
validated Standard and Editable GLB exports preserve exact normal image
bytes and a separate material texture resolution.
[Native polygon grid resize evidence](validation/native-polygon-grid-resize-20261127.json)

Selected oneAPI, CUDA, and ROCm builds now dispatch the actual layer and
Bake filtering stages to their device runtimes. The CPU reference and Arc
A770 match for identical authored projects, including mask rounding and
FLOAT emission below byte coverage. Native Wayland and synthetic OpenXR
drive the Arc worker with exact Save and history. Both CUDA and ROCm
compile and link the current native app and refuse work with all devices
masked. Positive AMD and NVIDIA execution, larger production geometry
within the normal worker budget, and physical headset checks remain open.
[Paint grid compute validation](validation/paint-grid-compute-20261127.json)

The retained native polygon fixture now reduces from 1024 to 512 within the
unchanged default editor budget. Raw-identical source and destination paint
cells contribute zero error and retain their full RMS weight. Differing
cells still undergo the original per-component quality checks. A varying
native paint control retains the exact error measurements, including on a
hidden masked layer and visible FLOAT emission. CPU and Arc produce
byte-identical projects with the separate 64-pixel normal Bake. Native
Wayland and synthetic OpenXR verify the large reduction through Apply,
Save, Undo and Redo on Arc. Broader large or densely painted reductions and
physical-device acceptance remain required.
[Native paint reduction validation](validation/paint-grid-production-budget-20261127.json)

A genuinely varying 1024-pixel native paint atlas now reduces to 512 with
the default work and reconstruction limits. The fixture covers dense
visible FLOAT emission and a separate hidden mask. Reconstruction composes
each sampled texel using its actual contributing channel groups and
keeps the same measured error limits for hidden and visible paint. The
native worker, DomeD Wayland and synthetic OpenXR save the same project.
At this checkpoint two fully dense layers exceeded the normal work
budget on the tested fixture.
[Dense paint reduction validation](validation/paint-grid-dense-20261127.json)

The same default worker now accepts two fully authored 1024-pixel layers
reducing to 512, with the second layer either hidden or visible. The
reduction proves absent common channels from the stored data, including
raw paint with zero coverage. The reconstruction limits, RMS sample
counts, masks and independent FLOAT emission stay intact. CPU and Arc
save identical projects and match the previous exact error measurements.
Wayland and synthetic OpenXR pass the fully visible case. Broader dense
layer stacks, additional material channels and physical-device acceptance
remain required.
[Two dense paint layers validation](validation/paint-grid-channel-filter-20261127.json)

Native FLOAT paint now packs constant channels by tile and keeps all
varying values and coverage bit for bit. The shared storage supports a
fully authored 2048-pixel layer under the original paint retention
limit. The full-size fixture covers a native brush stroke, exact history,
ordered Save, cold Open, raw wire replay and GPU preview on software and
Intel Arc. The original on-disk format and FLOAT fallback validation are
preserved.
[Full-size FLOAT paint validation](validation/paint-emission-fullsize-20261127.json)

One densely authored 2048-pixel FLOAT layer now reduces to 512 under the
editor's existing 128-million-work and 256 MiB peak budgets. The filter proves
constant radiance from immutable tile values and still measures every varying
coverage footprint. CPU and Intel Arc produce the same project and exact
reconstruction errors as the previous high-budget run. Ordered Save, cold
Open, Undo and Redo retain the accepted project and the original paint.
[Default full-size reduction validation](validation/paint-grid-fullsize-reduce-20261127.json)

A present common paint tile with untouched bytes can now share an immutable
owner while retaining independently authored FLOAT coverage and radiance.
Local color edits detach that owner, and cancel and history restore it. Legacy
project bytes and the physical-emission fallback remain exact. The full 2048
case also reduces to 1024 within the standard limits and the GPU preview
uploads its common tile once. Mixed dense color and FLOAT workloads, larger
layer stacks and physical-input qualification remain required.
[Shared common paint validation](validation/paint-grid-fullsize-half-20261127.json)

Native multi-material retopology preserves independently painted and baked
grids and original VRM 1.0 joint links when Apply changes the patch.
Linked Shape Restore uses the current pose of the original imported rig.
Standard and Editable VRM reference the original humanoid joints. The
Editable package includes genuine hidden retopology guides required by
the exported parts and their history. Source-authored materials, prepared
texture sets, mixed-material face subdivision and
physical-device workflow acceptance remain open.
[Linked retopology evidence](validation/retopology-linked-skin-20261127.json)

Affine wire edits now retain the actual local transform, original prepared
normal field, and exact face coordinates. Native Save and Undo/Redo keep
the retained source owners. Material slots within a quad follow surviving
triangles by stable corner IDs across movements that cross the old material
boundary.
[Affine and material-corner evidence](validation/retopology-prepared-affine-20261127.json)

The native and controller-shared Seam Edge action can split a quad along its
existing triangulation diagonal. Each new face preserves its old material
slot and editable ink. The native archive, cancel, Undo/Redo and ordered Save
retain the split and its provenance. General subdivision across unresolved
material boundaries remains required.
[Material seam evidence](validation/retopology-material-seam-20261127.json)

Retopology edge subdivision is available from the DomeD universal menu and
the existing XR edge sector. It inserts an editable midpoint, carries seam
flags onto both halves, and splits incident triangles or triangulated quads.
Material and paint ownership follow stable triangle ancestry through
repeated subdivision, Move, Save/Open, and Undo/Redo. The native archive
keeps subdivision provenance and reads earlier patch archives. A new
boundary cutting across unrelated material triangles still requires explicit
material assignment or boundary resolution.
[Edge subdivision evidence](validation/retopology-subdivision-20261127.json)

If the spatial query misses during retopology Apply, the worker can use
verified stable triangle correspondence. It carries editable paint, normal
and typed material samples, skin weights, and shapekey deltas across a
large move and a new subdivision midpoint. Admission checks the current
rest-corner order, facing and material slot. Evidence covers prepared
single-material patches and native MToon texture sets.
[Retained correspondence evidence](validation/retopology-retained-fallback-20261127.json)

Changed retopology faces can now carry native single-material prepared
normal maps under reflected and sheared placements and after independent
retained UV editing. The two normal roles keep their own sampling and
coverage. Ordinary material Bake and sparse editable layers remain separate.
Save, Undo/Redo and Editable GLB retain the prepared role owners. Prepared
per-material sets, imported source textures and physical XR
production workflows remain required.
[Prepared geometry evidence](validation/retopology-prepared-reproject-20261127.json)

Retopology Apply preserves separate common and resolved PBR Bake and paint
for single-material native patches with an identity vertex-colour field.
The new field has its own certified atlas, while the hidden original keeps
its previous preparation and Bake. Standard GLB carries the resolved
texture and Editable GLB reopens the paint layers and their preparation.
Imported prepared material sets and physical headset acceptance remain open.
[Prepared colour evidence](validation/retopology-prepared-color-20261127.json)

Changed retopology now carries separate prepared colour and normal fields
together on native single-material patches. The ordinary portable-normal
command preserves existing resolved colour, and the reverse preparation
order also works. Apply, Clear Bake, Save/Open and Undo/Redo preserve the
two owners. Standard and Editable GLB carry the resolved texture and
portable normal frame. Non-identity colour fields remain open.
[Combined-field evidence](validation/retopology-color-normal-20261127.json)

The native identity-colour and portable-normal workflow now retains its
independent grids through repeated UV edits, ordered Save/Open, Restore,
rebaking and subsequent changed-topology Apply. GLB keeps the two sampling
roles alongside the edited layout. Native non-identity fields, imported
material sets and physical headset acceptance remain open.
[Combined retained UV evidence](validation/retopology-color-normal-uv-20261127.json)

Native identity-colour patches can carry physical FLOAT Bake and paint
together with prepared PBR colour and portable normal maps through Standard
and Editable GLB. Standard retains the exact HDR payload alongside the
portable fallback. Both formats preserve the complete editable native
project, the original sampling coordinates, and the current UV layout.
Independent GLB reads, rehashed-package forgery controls, nested DomeD
Wayland export, controller export and cancel, and scoped Release and
ASan/UBSan runs cover this workflow. Imported sets and non-identity colour
fields need their own transfer paths.
[Retained HDR evidence](validation/retopology-color-normal-hdr-20261127.json)

Changed retopology now reprojects static native MToon texture sets using the
actual material slot of each triangle and independent role output grids.
Native MToon 0 shared transforms and MToon 1 per-role transforms both follow
the source surface. MatCap keeps its original view-space sampling. Typed
normals are reoriented in placed derivative frames and checked after
quantization. Native Save and Editable GLB retain independent paint and role
textures. MToon 1 Standard GLB passes for the qualified static texture export
control. Animated UV transport, incompatible two-sided normal frames,
imported prepared sets and broader painted portable export remain open.
[Typed MToon retopology evidence](validation/retopology-typed-material-20261127.json)

Static native MToon 1 texture-set exports can now carry explicit per-corner
tangents in Standard and Editable GLB. The compiler bounds the difference
between interpolated exported frames and the original viewport derivative
frame over the whole triangle. The typed normal image and scale stay exact.
Mirrored UVs keep the correct handedness and positive affine placements
retain their node transforms. Other material primitives retain their own
canonical, retained or implicit basis. Reflected node placement, rotated
normal UVs, more general smooth shading and deformation remain open for
explicit tangent transport.
[Portable MToon tangent evidence](validation/mtoon-portable-tangent-20261127.json)

Static MToon 1 texture-set normal transforms now export as explicit
post-transform coordinates with corresponding tangents. Rotation, offset,
non-uniform scaling and UV mirroring preserve the source image and sampler.
The normal role has its own accessor while other material roles keep their
original coordinates. Certification bounds coordinate precision and tangent
interpolation. The native GLB import worker restores independently transformed
material slots with their original texture bytes and frame owners. Animated
or reflected-node transport and more general deformation remain required.
[Static normal transform evidence](validation/mtoon-static-normal-uv-20261127.json)

Native MToon 1 painted materials now have a portable export path for
independent source and paint resolutions. Static clamp-linear base, shared
shade and emission use separate output dimensions and full filter-cell
quality certification. Masked source materials preserve their native alpha
curve when the background alpha agrees.
[Independent painted MToon evidence](validation/mtoon-independent-paint-20261127.json)

Static painted MToon 1 now also exports spatially varying mask and blend
alpha on matching or independent grids. Exact unpainted source taps
preserve cutout crossings. The compiler bounds alpha error in painted
cells and certifies mask and zero-alpha classification over each whole
filter cell. An uncertifiable crossing keeps the original authoring source
in Editable GLB. Live UV changes, other sampling modes, and general
cutoff crossings through painted cells still need portable representations.
[Varying MToon alpha evidence](validation/mtoon-varying-alpha-20261127.json)

For qualifying MToon mask and blend exports, a second bounded compiler
pass keeps the non-unit authored `baseColorFactor` alpha when folding it
into the PNG would shift the visibility boundary. The exported multiplier
and exact source taps preserve the unpainted transition. Painted cells
receive physical alpha and classification checks with the actual output
multiplier. This covers authored scalar opacity with static clamp-linear UV0
and remains bounded by worker admission.
[Scaled MToon alpha evidence](validation/mtoon-scaled-alpha-20261127.json)

The current combined atlas and HDR cache source passes all 153 checks
in both software Release and Intel Arc ASan/UBSan OpenXR replays. Its
export is byte-identical across both profiles and independently validates
without glTF errors or warnings. The exact combined application passes
14 nested native Wayland checks through current DomeD. Its 1,360-case
Release regression finished with 1,359 passes and one synthetic UV observer
failure. The corrected observer passed separately on the same executable.
The latest integrated product regression and production input-device gates
remain open. Main's rendered material controls replay independently passes
153 software checks.
[Combined OpenXR evidence](validation/combined-atlas-hdr-openxr-20261126.json)
[Full Release regression evidence](validation/combined-atlas-hdr-full-release-20261126.json)

Both failing fixtures and all 13 skipped dependents from the earlier
`ed491ddf` Release sweep pass in the 19-case focused rerun against the
retained HDR milestone core. The corrected retopology fixture verifies
ordered Save handling before and after an injected publication failure.
The layered-normal fixture now verifies authenticated donor Bake directions
and exact scene history. Both fixtures also pass ASan/UBSan. The broader
sanitizer group finished with 18 passes and a timeout on the rebaked
archive. The isolated replay of that archive passed all allocation and
cancellation checks. The `6b1d0c48` full Release sweep finished with
1,356 passes, three failures and zero skips. The three failed cases have
passing focused follow-ups. The subsequent combined sweep is separate.
[Focused regression evidence](validation/layered-normal-retopo-followup-20261127.json)
[Isolated archive replay](validation/native-mtoon-texture-sets-20261127.json)

The earlier full Release sweep exposed a scheduling assumption in the
retopology Save capacity fixture. The corrected fixture explicitly holds an
older Save in file sync, fills the pending queue behind it, and checks the
eighth dependent Save after Apply leaves the queue. It verifies exact pre-Apply
and accepted scenes, preservation of the overflow destination, and a successful
retry. It passes the single-CPU reproducer with both Release cores and the
current ASan/UBSan core. The combined build including current MToon changes
has a separate full Release run in progress.
[Retopology Save capacity evidence](validation/retopo-save-queue-20261127.json)

The native MToon and renderer-recovery GPU budget failures reproduce on
the earlier Release binary. Unbaked overlay preflight charged 699,104
bytes for 699,101 bytes of actual stores in the isolated fixture. The
corrected renderer derives preflight and allocation from the same plane
dimensions and formats, including the single-byte R8 placeholder. Both
affected suites pass with their original byte limits, and the corrected
renderer still rejects a byte-short cold allocation and staging work
while previous stores are pending. The full combined run remains a
separate qualification gate.
[Exact GPU overlay budget evidence](validation/exact-overlay-gpu-budget-20261127.json)

Main supports VRM0 export of shaped CC0 VRoid avatars, generated unlit
grooms, certified UV seam edits and refitted first-person and spring
metadata. Uniform shapes and avatars without spring geometry support a
common affine placement. Release, ASan/UBSan, Intel Arc, native Wayland
and independent format checks cover this path. Full rest-edit export,
affine nonlinear spring refitting, dynamic runtime spring validation
and physical headset acceptance remain open.
[Current creator VRM0 evidence](validation/creator-vrm0-current-20261126.json)
[Completed creator sanitizer and format evidence](validation/creator-vrm0-strict-closure-20261126.json)
[Earlier shared-placement candidate](validation/creator-vrm-placement-20261126.json)

Main now resizes original single-material paint grids through the shared
FLTK and XR worker. Enlargement preserves authored cells, including hidden
layers, and reduction checks both the authored layers and the composed
overlay before publication. The original mesh, images, rig and material keep
their owners. Both CC0 VRoid faces pass exact 128→256→128 painted recovery and
2048 empty-grid checks. A sparse painted face reaches 1024. A separate native
fixture preserves hidden FLOAT emission, including sub-byte coverage.
Release, ASan/UBSan with leak detection, nested DomeD Wayland and synthetic
OpenXR with software GL and Intel Arc all pass. Prepared and baked fields,
raw linked-source HDR authoring, accelerated painted resampling, physical XR
and the new full Release sweep remain open.
[Current receipt](validation/native-authored-grid-20261126.json)

The shared Bake workflow now supports matching ordered source triangles
within the configured projection bounds. It transfers normal, color,
material and FLOAT emission detail in the existing worker. AO retains its
surface query. The native recipe records the selected mode and restores it
through Recall. Both CC0 VRoid faces receive about 50,000 source samples
with zero projection rays and byte-identical Release and sanitizer
projects. DomeD Wayland and synthetic OpenXR on software GL and Intel Arc
save identical results. [Matching Bake evidence](validation/matching-bake-20261126.json)

Native Bake now accepts an affine-placed painted mesh or sculpt volume as a
hidden source. A reflected, posed retopology donor transfers sparse color and
FLOAT emission to the patch and retains its exact source scene. Native baked
normals keep their original Mikk tangents and reflected handedness. The worker
centers the shared projection space before narrowing transformed coordinates,
so a translated sculpt's tiny triangles remain distinct.
[Affine native Bake evidence](validation/affine-native-bake-20261126.json)

Affine Bake also uses the original authored normal and tangent corners of
imported VRM1 and tested VRM0 sources. It evaluates each material's normal
role at the original coordinates, transports the posed corner columns, and
retains reflected handedness. The same worker can rebake the initial prepared
normal planes. Authenticated imported skins evaluate directly into the
projection metric before float conversion. Prepared normal sources can keep
their original normal coordinates or use the edited atlas and still donate
both PBR and MToon normals. Bake replays the saved UV authority and pairs it
with the exact current material and paint. Converted native normal fields
now donate both resolved planes, including after a retained normal UV edit.
Clearing the field leaves the live intrinsic normal available as a donor.
Native and canonical sources with an independent writable UV grid can now
donate their material, normal and FLOAT emission detail. Prepared polygon
sources can also donate resolved PBR colour and normal detail from their
separate UV domains. Canonical targets with independent writable coordinates
now bake into their retained paint grid and keep both normals in their own
field. Partial HDR Bake preserves missed texels and exact editable history.
Plain native recipients now bake, retain their writable atlas through UV
edits, and export its normal map with the original paint tangents. Native
targets with authored shapekey frames can bake, rebake and export the same
normal field alongside their position, normal and tangent morph channels.
For retained native paint grids, the explicit portable-normal command now
converts a legacy Mikk bake after later shapekey authoring. It checks rest-space
shading through texture filtering and preserves bake coverage, paint layers,
the original key frame source and editable history. Conversion of affine-placed
targets, broader polygon source domains and physical headset qualification remain open.
[Affine artist Bake evidence](validation/affine-artist-bake-20261126.json)
[Prepared source UV evidence](validation/uv-edited-normal-bake-20261126.json)
[Converted native source evidence](validation/canonical-donor-current-20261126.json)
[Independent writable source evidence](validation/independent-writable-donor-20261126.json)
[Canonical writable recipient evidence](validation/canonical-writable-recipient-20261126.json)
[Plain native writable recipient evidence](validation/native-writable-recipient-20261126.json)
[Authored native writable recipient evidence](validation/native-key-writable-bake-20261126.json)
[Legacy Bake conversion evidence](validation/legacy-key-bake-conversion-20261126.json)

Native Keep paint detail now reuses its proven immutable raster across display
UV edits. The 2048-square Document workflow preserves sparse layers through UV
editing, Bake, Save, Undo/Redo and cold reopen. Both ordinary projection and
matching triangles execute all 16 default AO samples at 2048. The first
shapekey on a fully baked native LDR target can now save and reopen with the
exact original Bake available for Undo and Shape Restore. The reopened key
remains editable and supports portable normal conversion and Standard GLB.
Default Editable GLB also exports this project under the existing sample
budget. It recovers the exact native scene, including the original Bake and
Shape Restore data. Native 2048-square Bake now stores physical emission
losslessly using shared constants, varying FLOAT channels and exact binary
coverage where applicable. A native Scene44 archive shares the exact packed
Bake across the current paint, shapekey frame and Restore state. Constant and
spatially varying 2048-square Bakes now survive first-key creation, ordered
Save, Undo/Redo and exact Shape Restore after cold reopen. A subsequent key
edit and normal conversion retain the exact FLOAT field on the varying
fixture. Standard HDR GLB now exports this actual 2048-square project using
bounded FLOAT scanlines and restores its native authoring state byte for byte.
Editable HDR GLB also exports the actual varying 2048-square project at all
three portable texture presets. It restores the exact native HDR Bake,
edited shape, retained paint coordinates and Restore state. Both GLB
workers export independent HDR materials for plain and retained PBR
texture sets, preserving native membership and FLOAT layers. Standard GLB
also embeds a separate exact FLOAT OpenEXR resource for each material.
Plain writable HDR sets now pass cold Open, desktop painting and both GLB
workers with two 1024-square grids. Release and ASan/UBSan also pass both
exports and exact native reopen with 2048+1024 grids built using an explicit
fixture creation allowance. Nested DomeD Wayland and synthetic OpenXR
match the 1024+1024 Standard GLB. Two native HDR PBR Bake members now pass
1024+1024 preview, rebake, exact Undo/Redo, cold Open, Standard and Editable
GLB, with complete native recipes preserved. The producer retains the
smaller exact FLOAT layout when available under the existing archive
limits. The prepared retained-source route also passes cold Open,
desktop painting with exact Undo/Redo and both GLB formats at 1024+1024.
It preserves the original filtering raster, paint and normal coordinates
and exact FLOAT emission in Standard GLB. Larger retained fields,
production-size retained rebakes,
typed texture-set materials, alternate source emission coordinates,
texture-set HDR VRM and physical headset verification remain open.
[Full-resolution writable atlas evidence](validation/native-writable-raster-2048-20261126.json) · [Default AO evidence](validation/default-ao-bake-2048-20261126.json) · [First shapekey evidence](validation/native-writable-first-key-2048-20261126.json) · [Editable GLB evidence](validation/native-editable-glb-2048-20261126.json) · [Physical FLOAT Bake evidence](validation/native-hdr-compact-bake-2048-20261126.json)
[Shared full-resolution HDR Bake evidence](validation/native-shared-hdr-bake-20261127.json)
[Standard HDR GLB evidence](validation/native-hdr-standard-streaming-20261127.json)
[Editable HDR GLB evidence](validation/native-hdr-editable-2048-20261127.json)
[Texture-set Editable HDR evidence](validation/native-texture-set-hdr-editable-20261127.json)
[Texture-set Standard HDR evidence](validation/native-texture-set-hdr-standard-20261127.json)
[Production texture-set HDR evidence](validation/native-texture-set-hdr-production-20261127.json)
[Production baked texture-set HDR evidence](validation/native-texture-set-hdr-baked-production-20261127.json)
[Production retained texture-set HDR evidence](validation/native-texture-set-hdr-retained-production-20261127.json)

Two retained 1024-square LDR PBR members now publish an exact preview
and support a selected-field Bake, native reopen, Undo/Redo, and Standard
and Editable GLB within the existing work and byte limits. The original
material and coverage compositor is the byte reference. Release, ASan/UBSan, DomeD
Wayland, software and Arc synthetic OpenXR, and independent GLB checks pass
for this workflow. Larger fields and repeated multi-member rebaking remain
open. [Production LDR Bake evidence](validation/native-texture-set-ldr-production-bake-20261127.json)

Repeated production Bake now alternates between two retained 1024-square
PBR fields and preserves both independent editable histories. Equal
normal payloads share immutable storage. Earlier duplicate-plane archives
still round-trip byte for byte. A separate reflected and sheared test
bakes exact FLOAT emission across independent paint and normal grids
with the donor offset along the actual world-space normal.
[Repeated and reflected Bake evidence](validation/native-texture-set-repeated-bake-20261127.json)

Native texture sets now own resolved MToon materials alongside PBR
members. The FLTK texture-set dialog and XR View menu assign a MToon 1.0
material to the chosen field. Native preview, alpha-aware picking and
desktop painting use that field's UV0, role images and samplers. Scene40
reopen, Undo/Redo and Editable GLB preserve the exact authoring state.
The focused Release and ASan/UBSan suites, the Arc render fixture and an
actual FLTK dialog replay pass. Standard and Editable GLB now emit
unpainted UV0 MToon 1.0 fields directly, including original role images,
samplers, transforms, alpha and animation. Both formats also emit
layered native color and relative emission when the affected original
roles are uniform and static. The exporter bounds both filtered coverage
branches, preserves mask decisions, and retains separate shade and PBR
materials. Editable GLB retains exact painted authoring data. Standard
export refuses unsupported compositions before replacing the destination.
Static base and shade roles can share one original image. Portable
output gives painted shade its own texture and bounds interpolation
across the shader's positive paint clamp. Varying base, shade and
emission also export when the original images share the paint grid
and use level-zero clamp-linear UV0. The exporter measures the error
from filtering the source and paint coverage together. Tested 64 and
512 square fields preserve exact Editable GLB authoring state.
Native MToon UV0 sets now also accept Bake from supported donors. The
selected set preserves original material roles, canonical normals at
projected texels, the original normal at missed texels, editable layers,
and its own saved recipe. Absolute donor emission stays independent of
the target's relative emission strength. Native Save and Editable GLB
restore the exact LDR and FLOAT Bake. Editable GLB supplies a measured
core PBR fallback for the tested FLOAT fields. Release, ASan/UBSan and
Intel Arc cover 64- and 512-square fixtures. The native Wayland menu and
synthetic OpenXR also exercise the selected-field workflow. Standard and
Editable GLB now carry static LDR MToon 1.0 Bake with explicit canonical
tangents and a bounded linear normal texture. Partially covered fields
can retain uniform or aligned varying original normals. Complete filtered
coverage can replace an unrelated original normal raster. The standalone
files agree with native paint, normal and mask rendering through an
independent import. Standard GLB also exports static FLOAT Bake as
MToon 1.0 for certified canonical tangent frames and constant or aligned
clamp-linear UV0 emission sources. Its standard texture uses an explicit
radiance scale and bounds both byte quantization and filtering error.
The exact FLOAT32 OpenEXR and native scene retain separate legacy,
absolute and coverage channels for each physical partition, including
mixed MToon and PBR fields. Editable GLB also emits the certified typed
FLOAT preview. It retains the exact native Scene and can use a measured
PBR preview when a material cannot meet the certificate or the export
budget. Tests open the Editable file through Document and reproduce both
portable formats byte for byte. Standard VRM1 now carries native rigid
texture-set accessories under an imported avatar's instance root. Both
typed MToon and core PBR FLOAT partitions retain their exact per-material
OpenEXR resources without acquiring source expression or joint identities.
The selected nested accessory resolves the avatar from the desktop and XR
export commands. Editable VRM1 shares the certified portable accessory output
and restores the exact FLOAT Bake and editable texture sets from its native
Scene. Source expression targets remain bound to their original material
identities. The FLTK Scene menu can attach a rigid native texture-set mesh
to a genuine imported VRM1 bone. Linked posing and fitted-rest changes
preserve native attachment and paint authority. Both VRM1 modes use the
original bone as the portable parent. The XR controller picker now selects
the original avatar instance and bone and applies through the shared worker.
Actual-loader tests cover Apply and Cancel, focus and tracking loss, ordered
Save, and export of the selected avatar. Writable native texture sets now
support editing and mirroring shapekeys on their shared mesh. Rigid VRM1
accessories retain morph weights, geometric normal deltas and sampled baked
tangent deltas in both portable modes. Native reopen restores the complete
paint and shape history, including compatible older Archive8 layouts.
Surface Heat, weight transfer and legacy automatic binding now link writable native
texture-set accessories to one genuine original VRM 1.0 instance and its
original joints. Linked poses and authored rest changes preserve the accessory
paint and morphs. Both VRM 1.0 export modes carry the independent accessory
weights, inverse binds, material primitives and morphs while referencing the
actual original rig. The native payload reopens exactly. Nested Wayland and
synthetic OpenXR exercise weight transfer and Surface Heat with durable saves.
Weight transfer finds the nearest source triangle on the selected GPU in
bounded batches. It keeps the original world-distance test and selects the
lowest source triangle ID on equal distance. Native normalization, locked
influences and transactional publication use the returned barycentric hits.
[GPU weight transfer evidence](validation/gpu-weight-transfer-20261128.json)
Existing rigs can receive transferred weights under shared original joint
IDs, corresponding humanoid roles or hierarchy-compatible exact joint names.
The operation preserves the recipient rest rig, pose, inverse binds and joint
locks. An existing VRM attachment keeps its original avatar link when the
donor is independent. Unmatched nonzero contributions reject the entire
transfer. Manual correspondence for arbitrary unrelated rigs remains open.
[Joint correspondence evidence](validation/skin-joint-transfer-20261128.json)
Surface Heat accounts for native texture-set rasters, layers and canonical Bake
data, including FLOAT emission. It preserves shared owners and rejects stale
secondary paint edits, cancellation and insufficient memory before publication.
The desktop pointer and OpenXR controllers now paint weights on affine
placements in scene metres. Local-plane symmetry, per-skin joint remapping,
locks and isolation preserve the original avatar identity and native paint.
Retained-source preparation and qualification on physical input devices
remain open.
Larger typed Bake previews,
original authored and deforming frames, typed donor
partitions, retained-source skinned accessories, VRM0 texture-set
materials, alternate UVs, resampling, live
painted animation, other sampler modes and physical verification remain open.
[Native MToon texture-set evidence](validation/native-mtoon-texture-sets-20261127.json)
[Portable MToon texture-set evidence](validation/portable-mtoon-texture-sets-20261127.json)
[Painted MToon texture-set evidence](validation/painted-mtoon-texture-sets-20261127.json)
[Shared MToon shade evidence](validation/shared-shade-mtoon-20261127.json)
[Varying MToon source evidence](validation/varying-role-mtoon-20261127.json)
[Native MToon Bake evidence](validation/native-mtoon-bake-20261127.json)
[Portable MToon Bake evidence](validation/portable-mtoon-bake-20261127.json)
[Typed FLOAT MToon Bake export evidence](validation/portable-mtoon-float-20261127.json)
[Editable typed FLOAT preview evidence](validation/editable-mtoon-float-20261127.json)
[Standard VRM1 native texture-set accessory evidence](validation/vrm1-native-texture-set-20261127.json)
[Editable VRM1 native texture-set accessory evidence](validation/vrm1-editable-native-texture-set-20261127.json)
[VRM1 bone attachment evidence](validation/vrm1-bone-accessory-20261127.json)
[OpenXR bone attachment evidence](validation/vrm1-xr-attachment-20261127.json)
[Native texture-set shapekey evidence](validation/texture-set-shapekeys-20261127.json)
[Native accessory skin link evidence](validation/vrm1-skinned-accessory-20261127.json)
[Surface Heat texture-set evidence](validation/vrm1-surface-heat-20261127.json)
[Affine weight brush evidence](validation/affine-weight-brush-20261127.json)

Strict Bake rays now recover source-edge contacts affected by float staging.
An exact ray hit has priority. A missed ray can use an actual source edge
within a radius derived from float spacing and inside its original front/back
segment. The coincident imported VRM1 fixture now covers all 3,969 texels.
The tests also preserve genuine lateral misses, front/back cutoffs, and
partial-bake coverage. [Coincident ray evidence](validation/coincident-bake-ray-20261126.json)

Every route through retained project ownership now counts its longest
descendant path toward the depth limit, including routes that reuse shared
source history. Saving a cyclic project preserves the existing file.
Updated regressions verify rebaking a prepared normal donor and independent
rotated normal UV arithmetic on real authored VRM1 tangents.
[Archive and normal authoring evidence](validation/retained-depth-authoring-20261126.json)

Static VRM1 expression preview and Apply now cover original core PBR and
unlit materials, including independently writable paint and ordered native
Save. Unpainted PBR export preserves authored tangent frames and original
emission expression units. Live painted Core PBR expression export remains
open. See
[the validation receipt](validation/vrm1-core-pbr-expressions-20261126.json).

Core glTF/VRM1 import now supports generated normal tangents under rotated,
scaled or reflected source sampling. Static VRM1 expressions retain that
frame across editable paint and native reopen. Unpainted portable VRM1 output
replays and emits explicit base and morph tangents. See
[the validation receipt](validation/vrm1-generated-tangent-20261126.json).

Standard and Editable GLB export now preserve authored or generated normal
frames under transformed original core samplers, including UV1 and UV2.
The tested standalone outputs reimport with exact base and morph tangents.
See [the validation receipt](validation/core-gltf-normal-export-20261126.json).

Portable live colour and UV expressions now export over fixed native colour
paint on original opaque unlit VRM1 materials and on masked unlit materials
whose paint stays inside fragments retained throughout the expression range.
Both candidates have exact editable Save/reopen and independent software
and Arc coverage. The masked candidate also preserves authored signed UV
scales in live bindings. Live lit PBR, blended unlit, cutouts that intersect
paint, and additional painted channels remain open. See the
[opaque receipt](validation/vrm1-unlit-live-paint-20261126.json) and
[masked receipt](validation/vrm1-unlit-mask-paint-20261126.json).

The HDR provenance and retained-emission worker tests now consume their
own checked 2048 pre-Bake seed. Both pass in Release and ASan/UBSan.
The full 2048 bake, independent numerical sweep and history workflow
remain separately registered. They pass in Release with a full
sanitizer pass still required. Reusing the prepared-colour numerical bound
across immutable mesh jobs brings the focused Clear Bake/Undo sanitizer
preview below the original ten-second limit. The full ordered-history
sanitizer replay now passes its eight checks with the same saved bytes,
exact Undo/Redo and the original preview deadline. Main integrates that
fix after eight native and 153 synthetic OpenXR checks in each matched
software Release and Intel Arc sanitizer profile.
[HDR fixture validation](validation/hdr-closure-independent-seed-20261126.json)
[HDR preview evidence](validation/atlas-packing-and-hdr-redo-20261126.json)

The Scene40 texture-set candidate preserves distinct per-field Bake
recipes, including retained history and shared raster storage. The native
remapping candidate handles deletion and append for the tested plain
fields. Both initial candidates pass five native suites in Release and
ASan/UBSan. The prepared polygon and canonical UV continuation passes
75 checks per Release and ASan/UBSan profile for native and PBR reference remapping while
preserving exact source sampling and archive replay. Main now integrates
recipe persistence and reference remapping after ten native tests per
profile and 153 synthetic OpenXR checks each in software Release and on
Intel Arc with ASan/UBSan. A subsequent merge adds active-set Bake, Clear
and Recall for plain native texture sets, including per-hit source material
selection, exact Undo/Redo, ordered Save and full-cage projection. Eight
focused tests pass per native profile. The final app passes 15 nested DomeD
Wayland checks and 19 synthetic OpenXR checks each in software Release and
Arc with ASan/UBSan. Retained native and prepared Core PBR donor fields now
bake using their original coordinates, normal frames and FLOAT emission.
Mixed projects with retained fields and plain recipes reopen exactly.
Plain and retained donors now support reflected, sheared and nonuniform
placement, with preserved material corners and effective winding. Affine
native and prepared normal targets now use world-metric projection, AO and
cages while preserving their original tangent authority and local geometry.
Selected prepared retained targets now bake in their original paint and
normal domains, preserve inherited fields through ordered Save and reopen,
and restore those fields with Clear. Native retained targets without a
normal map now keep a separate channel on the original paint grid,
including partial replacement, authored smooth normals, FLOAT material
history and native reopen. Deformed retained donors and physical
controls remain open. The original software
sanitizer leak remains in the evidence.
[Texture-set recipe evidence](validation/texture-set-bake-recipe-20261126.json)
[Combined runtime evidence](validation/texture-set-recipe-runtime-20261126.json)
[Active-set Bake evidence](validation/active-texture-set-bake-20261126.json)
[Retained-source Bake evidence](validation/retained-texture-set-bake-source-20261126.json)
[Affine-source Bake evidence](validation/affine-texture-set-bake-source-20261126.json)
[Affine-target Bake evidence](validation/affine-target-bake-20261126.json)
[Prepared retained-target Bake evidence](validation/retained-target-bake-20261126.json)
Non-HDR retained projects now use the standard GLB worker. Headless
exports match byte for byte across Release and ASan/UBSan. Both GLB
workers now export the qualified plain and retained PBR HDR fields.
Typed texture-set materials and alternate emission coordinates remain open.
[Standard GLB and UV archive evidence](validation/retained-target-export-worker-20261126.json)
[Native retained-target Bake evidence](validation/retained-native-target-bake-20261126.json)


Static LDR retained normal bakes now export varying authored normals
to Standard and Editable GLB. Matching prepared tangent columns keep
the exact source normal image. Reprojected native fields preserve
editable UV0 and separate paint coordinates. Both GLB variants pass the
Khronos validator and Dome reimport matches the native silhouette and
shading within one RGB8 level on software GL and Intel Arc. The exact
product has focused Release, ASan/UBSan, nested Wayland and synthetic
OpenXR evidence. Cross-renderer reflection, per-field HDR, deformed
sources and physical headset verification remain open.
[Portable retained-normal evidence](validation/retained-smooth-glb-20261126.json)

The frozen plane-cut Release sweep on `fadacc00` finished with 1,318
passes, 18 failures and zero skips. The combined authored paint resolution
Release build on `d9ea0716` is running separately. The earlier `5ff0da2b`
sweep finished with 1,307 passes and 27 failures.
[Plane-cut regression](validation/full-release-fadacc00-20261126.json)
[Earlier regression results](validation/retained-smooth-glb-20261126.tar.gz)

The dense native sculpt preview now builds under the original work
quota with the same geometry, provenance and draw-run digest as the
larger-budget reference. All five previously reproduced sculpt and
scene failures pass in both Release and ASan/UBSan. The selected
16-case matrices also cover mask rendering, exact history, shared
multi-object state and native paged-ray cancellation. Arc confirms
the chunk and mask renderers. The current full regression and physical
input qualification remain open.
[Cold sculpt evidence](validation/sculpt-cold-chunks-20261126.json)

Native plane cuts resolve the editable paint field and retry from
the same draft after an ordered cancellation. Plain texture-set cuts
use the full material partition and preserve independent color,
roughness and FLOAT radiance, including reflected and sheared
sources. Exact native Scene and GLB payloads keep the hidden source.
The selected Release, ASan/UBSan, Intel Arc and synthetic OpenXR
checks pass. Incompatible material policies, retained source domains
and physical device acceptance remain open.
[Plane cut material and cancellation evidence](validation/cut-owning-materials-20261126.json)

Four controller regressions now exercise the current menu and two editable
GLB policies. Both CC0 VRoid bases pass the updated Anatomical and Surface
Heat selector, Bind, ordered Save and Undo checks. All six scoped cases
pass in Release and ASan/UBSan. The ongoing full Release run uses the
earlier fixtures.
[Controller fixture evidence](validation/controller-page-fixtures-20261126.json)

Main now retires completed OpenGL stores under steady and changing views,
with scoped sanitizer, Intel Arc and GL failure recovery evidence. Visible
Scene projection includes sculpt chunks and respects object visibility,
editor ghosts, material alpha and Target Only mode. The combined application
passes eight selected tests per Release and ASan/UBSan profile, 31 synthetic
OpenXR checks per software and Intel Arc profile, and 17 nested DomeD
Wayland checks. Full integrated regression and physical qualification remain
open.
[GPU retirement evidence](validation/steady-gpu-retirement-20261126.json)
[Projection and combined application evidence](validation/renderer-projection-combined-20261126.json)

Updated selection, isolation and modal fixtures now read the current
painted picking query and placed sculpt chunk. All three pass in Release
and ASan/UBSan, with 11 synthetic OpenXR checks each in software and on
Intel Arc. The existing physical selection acceptance applies to the
previous headset-tested build.
[Selection fixture evidence](validation/selection-fixtures-20261126.json)

The native paint composite now reuses validated source texture taps
and exact byte decoding. Independent sampling, Release and sanitizer
regressions, unchanged VRM bytes, native Wayland export and synthetic
OpenXR startup qualify this optimization. The sampled Arc sanitizer
avatar previews complete within the original readiness deadline.
[Source sampling validation](validation/paint-source-grid-20261126.json)

## Qualified integration — 2026-11-17

Main now integrates product `1bc13125` and public fixture `f1e193c7` after
Release90 and strict sanitizer90 runtime qualification, public desktop64 and
syntheticXR260 workflows, and native Wayland14 checks. Exact owning/test/runtime
roles are recorded in [the admission](NORMAL-RUNTIME-ADMISSION-20261117.md).
This does not complete the production matrix below or admit advanced `90fad800`.
The full goal remains active. Earlier checkpoint notes retain their dated scopes.

## Qualified baseline runtime integrated into main — 2026-11-15

Main now includes the source-aware baking/HDR-native-field/mapped-humanoid
integration from3d plus exercised reporter c54 and coordinator02d. All non-doc
source bytes exactly match02d; application production bytes remain exact3d.
Release native87/software994/actualArc994/publicGUI208/syntheticXR776 and strict
SAN native87/workspaces/raw/producers/font/software994 pass in their explicitly
recorded scopes. Read [the runtime admission](GUARD87-RUNTIME-ADMISSION-20261115.md)
and [machine record](validation/guard87-runtime-admission-20261115.json).
Original failures and source/module/build distinctions remain preserved.

This is an incremental FUNCTIONAL runtime milestone, not completion of the full
production objective or admission of the successor normal-source1bc/combined90.
That separate draft now has native plus software/Arc component proof; actual
public prepared-source UI tests and the matching combined build are next.
All unfinished requirements, later controller trays and spatial nodes remain
required. Goal active; no install, physical headset or session restart.

## Artist/prepared normal consumers qualify in software and Arc — 2026-11-15

Functional product1bc with fixture7fb now passes24 actual graphical cases and
318 full96x96 PNGs in EACH software and authenticated Arc profile, freshCPU44
first. Correct RGB error is at most1 under unchanged bound3, with required
wrong-world/omitted gap7 and disjoint intervals. Actual ArcPCI03:00.0/renderD129/
i915/liveFD and72 pinned mapped ELFs are authenticated. Root independently
rehashes all636 current PNGs; both runs terminate0/no signals/no input drift.
Read [the causal native/graphics seal](ARTIST-NORMAL-GRAPHICS-20261115.md).
All old failed selectors/projections/tint/probe runs remain preserved separately.

Actual PUBLIC desktop/XR selection of the prepared source, Bake, ordered Save
and history still need direct application evidence. New test-only fixture/UI
scenarios are being designed before final combined90 source freeze, including
wrong-original-source counterfactuals and exact source-ID/recipe checks. No new
frontend or production/schema change is intended. An additive fresh component
application link is being prepared for that test development; it does not replace
the held complete owning90 build. All original production requirements remain
active/incomplete. No install, physical headset or session restart occurred.

## Strict native87 passes; corrected normal software consumer passes — 2026-11-15

Current baseline strict ASan/UBSan/leak native87 completes87/87 actual CTests,
no skips, plus app-version/workspace27/workspace373/raw90159, all0. Complete
uncached post audit has zero drift; terminal unit success, no owned survivors
and exact lease release are independently verified. Actual CTest environment
contains only LIBGL_ALWAYS_SOFTWARE=1 and LP_NUM_THREADS=2 overrides, preserving
strict sanitizer settings. Read [the native seal](GUARD87-SANITIZER-NATIVE87-20261115.md).
The later reviewed v2 wrapper removes duplicate preflight hashing while retaining
all expected files/values in full before/after checks; currentbf1 was unchanged.

Separate normal-source fixture7fb now passes freshCPU44 and ALL24 software
render cases with318 actual96x96 PNGs, correctRGBerror<=1 under unchanged bound3,
and required negative gap7/disjoint predicates. Root independently rehashes every
PNG and verifies actual llvmpipe/source identity. Arc phase is running on the
same source/ELFs/bounds. Sanitizer producers/font/manual-software follow that slot.
Combined draft0ae remains unfrozen/unbuilt. All original requirements remain
active and incomplete; no physical-HMD or installation acceptance is claimed.

## Complete four-case stereo matrix passes — 2026-11-15

All four final-configuration real-loader synthetic XR cases pass194 checks each,
776 in total, within original240-second/6000-frame/3-12-7 bounds. Each case starts
with a separate empty shader-code cache and19 fresh application processes;
actual cold misses and later hits are recorded for every case. All2616 final
current pins rehash without drift or conflicts. Read
[the complete matrix proof](GUARD87-XR-COMPLETE-MATRIX-20261115.md).
This is explicit App3d/TestRuntimec54/coordinator02d evidence; it does not admit
the combined normal-source draft or physical headset use. Prior failed runs and
the unavailable PBR-quarter outer poll remain honestly separate observations.

Current baseline sanitizer native87 is now running in an explicitly coordinated
transient user service. Independent CC0 forecasts identify genuine female36 and
male56 body triangles with sensitivity under the unchanged source/pose/material/
light/camera recipe, and the new fixture7fb compiles/links; its software and Arc
qualification remains pending. All original production requirements stay active.

## Current sanitizer build sealed; combined draft configuration verified — 2026-11-15

The independent current-toolchain sanitizer completion is terminal0 with all
1032 actual dependency owners,1768 outputs, zero errors and zero input drift.
It retains538 proved current whole objects and compiles494 complete TUs freshly;
all733 archive/link actions and3 generators are fresh. Original143 remains a
separate failure. Actual transient-service terminal properties confirm success.
Read [the completion seal](GUARD87-SANITIZER-COMPLETION-SEALED-20261115.md).
Native sanitizer runtime gates are authorized after the stereo test lease slot;
this build admission alone does not establish their results.

Root configure-only review of unfrozen integration draft1d2b passes with actual
1036 configured TUs and all90 intended native registrations. Its prepared-result
graphics target remains manual. No object was compiled or staged in that review;
read [the exact configure record](validation/normal-integration-configure-review-20261115.json).
The final graphics fixture correction and combined build/runtime qualification
remain pending. All original production requirements remain active/incomplete.

## First cache-enabled MToon stereo case qualified — 2026-11-15

MToon-quarter now passes all194 actual stereo checks in175.953 seconds under
unchanged240-second/6000-frame/pixel bounds. Its first fresh app records27 cold
misses and cache creation;18 subsequent fresh app processes record443 disk hits.
Only compiled shader code is shared within that case. Original timeout and
cache-disabled PBR results remain separate. Read
[the first-case proof](GUARD87-XR-CODE-CACHE-FIRSTCASE-20261115.md).
The remaining three cases, current sanitizer acceptance, combined draft build
and all unfinished production requirements remain open. No physical-HMD or
installation acceptance follows from this synthetic-runtime milestone.

## Combined normal-source draft pushed — 2026-11-15

Integration draft `1d2b7c57` now preserves main039f, native component ea131,
graphical fixtures87c, runtime reporter c54 and stereo scenario02d through real
merges. Product bytes remain exact1bc; no combined build/freeze/runtime admission
is claimed. Read [the integration record](NORMAL-INTEGRATION-DRAFT-20261115.md).
The actual corrected software matrix passes manual6/imported2 and female-rest
PBR, then fails the MT0 negative-sensitivity requirement (correctRGBerror0,
wrong-normal gap1<7); prepared mode is not reached. All results stay preserved.
The stereo operational replay is running with actual initial cold misses and
later fresh-app shader-code cache hits, but has no terminal acceptance yet.
The same sanitizer completion has finished all494 fresh TUs and continues its
remaining links/final audits. Full production requirements stay active/incomplete.
No system install, physical headset test or session restart occurred.

## MToon XR timing and graphical fixture corrections — 2026-11-15

MToonquarter XR6524 reaches174 actual passing checks but hits the original
240-second wall limit before its last independent eye controls. This is an
actual timeout, preserved with zero drift/no survivors; no image predicate
failed and the budget is not raised. Read-only timings show few captured frames
and fast drain, but repeated cold context/shader setup. The frozen scenario
explicitly disables Mesa's shader cache and gives each app fresh cache storage.
A NEW operational child is being prepared with a case-scoped initially EMPTY
shared compiled-code cache/default enabled behavior, while each app still loads
fresh scene/config/state and keeps all240s/6000frame/12/3/7 checks. Actual
cold-miss/subsequent-hit and complete final-matrix evidence remain required;
old PBR194+194 passes are retained separately.

Independent artist graphics identifies real TEST-fixture defects. Corrected
depth1f80 uses clipZ=-dot(normal,p-center)/2 matching declared camera+normal*2
and productionGL_LESS, plus per-probe frontmost ray guards. Female/rest PBR then
matches all4 pixels EXACTLY instead of olderror61, confirming the projection
cause. Its nextMT0 case has correctRGB0 but no negative sensitivity. Actual VRM
material fields establish why: old neutral presentation multiplies gray twice,
putting litgray² below shade and flattening MToon0. New test-only causal commits
21cbd/87c preserve authentic assets/normalroles/UV/material transforms and all
numeric bounds, add an independently forecast fifth imported probe while
retaining the old4, and apply the existing reference-derived neutral tint
consistently. Full fixture compiles/links pass; CPU field/algebra diagnostics
and corrected software/Arc matrix still await actual qualification.

The functional normal-source product remains EXACT1bc13125; no production
renderer/header/wire changes were made for these fixture corrections. Initial
weakcontrast/projection/tint failures and every PNG/RGB witness stay preserved.
Main3d sanitizer completion is still active with current owner provenance and
no final/native acceptance. All original production requirements remain active
and incomplete. No installation, physicalHMD launch or session restart.

## Two PBR stereo cases pass; remaining graphical work coordinated — 2026-11-15

Explicit App3d/TestRuntimec54 replay now passes BOTH PBRquarter and PBRtiny
real-loader synthetic XR cases,194checks each (388actual). Both-eye independent
source/correct/wrong-normal controls, Save/history, actual Arc identity,
240-second/6000-frame bounds, zero drift and no owned survivors are retained.
Original null-report runtime failure remains preserved. Read the
[first overlay proof](GUARD87-XR-REPORTER-OVERLAY-20261115.md).
MToonquarter/tiny still await execution; this is not physical-HMD acceptance.

Separate artist graphical consumer software runs strongmanual6 successfully,
but actual importedMT1 has correctRGB0 and insufficient wrong-normal contrast
(max5 versus7). That failure is preserved with full PNG/RGB witnesses; neither
source nor thresholds change. A same-input independent forecast identifies an
additional interior probe while preserving all original4; a new diagnostic
fixture will require actual validation. Unchanged prepared8+CC0eight software
continuation currently runs separately before the next main XR case. No full
artist graphical/owning application acceptance is claimed.

The native-qualified normal-source integration draft a31461cb is pushed,
unfrozen and has no owning build; all original production requirements remain
active/incomplete. The current main sanitizer completion service is still
running with explicit current-owner provenance. No install, physical headset
launch or session restart occurred.

## Desktop public matrix passes; XR reporter repair isolated — 2026-11-15

All4 current-source desktop GUI cases pass52checks each (208actual), including
actual Bake/history/ordered Save/reopen and every independent geometry/correct/
wrong-normal pixel control at unchanged12/3/7 bounds. Private Xvfb dependency
closure and actual server/app ELF mappings are authenticated; zero drift and no
owned survivors. The old missing-library and teardown-race failures remain.
Read [private display and GUI proof](GUARD87-PRIVATE-DISPLAY-GUI-20261115.md).

First real-loader synthetic XR pbr-quarter reaches41checks then times out;
original failure is retained. Evidence locates a test-runtime JSON null-object
exception in xrReleaseSwapchainImage before both-eye source reporting. Isolated
c54f66f8 adds only per-eye Json::object initialization; App/core/producers remain
exact admitted3d. One whole changed test TU and fresh shared link have actual
379compiler/41link dependency proofs, unchanged headers/literal flags/186exports/
SONAME/NEEDED/current29loader providers. NEW overlay admission explicitly declares
App3d/TestRuntimec54 without replacing original1768 expected outputs. Replay is
starting under the same scenarios/pixel and240s/6000-frame limits; XR acceptance
is still pending, and no physical HMD is launched.

The normal-source integration draft remains separate and unfrozen. Its complete
nativeR/S milestone is recorded; graphical component consumers are prepared but
not yet executed. The full current-source sanitizer completion service remains
active with538 proved staged owners plus494 fresh TU targets/all733links/3gens;
its final audit and runtime gates remain required. No goal completion, runtime
admission to main, installation or session restart is inferred.

## Prepared-normal native milestone integrated as a draft — 2026-11-15

Functional product1bc13125 with finite-only fixture1740fb9d now passes current
Release and monitored strict ASan/UBSan component scopes91+62/19/139/9/856/32,
including both actual CC0 bases, source-role directions/radiance, native archive
and ordered Save/Undo/Redo. Prior allocation/argument/ownership/external143
failures remain unchanged. The strict run records no external signals, zero
input drift and actual owned RSS below8GiB (about3.04GB); its transient user
unit is finished/stopped. Read
[the native component seal](ARTIST-PREPARED-SOURCE-NATIVE-20261115.md).

Isolated draft branch `work/authoring-normal-integration-20261115` preserves
qualified component1740, main118e metadata and both histories. Its non-document
bytes remain EXACT1740:3 changed existing product TUs, one new private header,
three new native cases (prospective90), with existing headers/shaders/packets/wires
unchanged. It is UNFROZEN, not admitted to main runtime and has no owning build.
Actual graphical artist/prepared-result consumers and a matching combined
cohort remain required. Existing FLTK/XR Bake controls share the Document source
picker/worker route; this adds native backend behavior, not another frontend.

The separate frozen3d public GUI now launches after private test-display repair;
its matrix/XR and full sanitizer completion remain pending. No system install or
session restart. All original production requirements remain active/incomplete.

## Current Release native and hardware gates pass; public display repair — 2026-11-15

Frozen source3d finishes all1032 compiler/733 archive-link/3 generator steps;
the driver seals and prints terminal0 with zero drift in3108.27s. Outer tool
12734 nevertheless reports143. Both results remain recorded, cause unknown.
Independent short auditor returns0 after verifying all30961 current inputs,
1768 outputs and1032 actual compiler dependency files (433074 incidences,0errors),
source clean and every archive member payload. This separate closed-artifact
admission is the runtime authority; the outer143 is never relabeled as0.

The admitted current source now passes actual native87/87/noSkip, app version,
workspace27/373, raw90159, all6 source/producer/font steps, manual software994
and authenticated Intel Arc994 (A770/03:00.0/renderD129/i915/liveFD). All phases
return0 with zero drift and lease-before-products. Read
[admitted Release gates](GUARD87-ADMITTED-RELEASE-GATES-20261115.md) and the
[closed artifact admission](validation/guard87-release-admission-milestone-20261115.json).
Independent component archives have identical ordered object/symbol payloads to
the later owning archives; whole archive SHAs differ in mtime/permission headers.
They are not described as byte-identical whole archives.

The first public GUI attempt fails before ANY application/check because its
private Xvfb dependency libselinux.so.1 disappeared from the system. A cached
package is being verified/extracted into a NEW private test-display closure;
source, scenarios, assertions, contrast bounds and V3 witness monitor remain
unchanged. Original failure is preserved. No GUI/XR qualification is claimed.

SAN original68704 remains actual143 with missing driver. Its separate reviewed
completion runs in transient user service
`dome-sculpt-sanitize-completion-20261115-v1.service`, invocation9ff470aeee854a2cb5ca8fe967ed1963,
using538 proved complete CURRENT owners plus494 fresh TUs/all733 links/3generators.
Original143, uncertain partial outputs and all prior toolchain failures stay
untouched. Full1032 current dependency/owner provenance and runtime gates remain
required; this is not a fresh single invocation or completed SAN acceptance.

Separate prepared-normal source work now has Release91 new functional controls
plus62/19/139/9/856/32 retained scopes passing across explicit continuations,
including genuine mixedUV1 emission, both MToon modes/rest+posed, independent
normal consumers and ordered Save/Undo/Redo. Its initial allocation/argument and
external143 failures remain; finite-only fixture strengthening and properly
monitored strictSAN gates are next. It remains OUTSIDE frozen3d/main runtime.

The full original authoring/interoperability/device/backend goal remains active
and incomplete. Controller trays and spatial nodes remain later required phases.
No installation, physical-HMD launch or active-session restart occurred.

## Independent native components ready; sanitizer whole-job interrupted — 2026-11-15

The goal remains active and incomplete. The Release whole-job12734/driver2212298
continues unchanged. SAN68704 exited143 unexpectedly after its last538 completed
TUs/one link/one generator. Its driver2214518, parent shell and both recorded
compiler groups are confirmed missing. Preserve the stale running JSON as
historical; it is neither a live job nor a pass. No coordinated cancellation,
runner deadline or OOM cause was established. A new isolated bounded completion
plan is being derived from only genuinely completed current-toolchain outputs;
no uncertain or partial TU may be reused, and original143 is not relabeled.

To unblock component behavior checks, separate archive producers copied only
complete whole current objects into independent read-only inodes, audited their
actual compiler dependency records/current source/tool/header/SDK inputs and ran
the actual relative archive commands in new stage directories. Release215owners
produce14 archives; SAN214owners produce13 native archives, explicitly excluding
XR. All ordered member payloads match and drift is zero. These are separate
component consumers, not the original owning archive actions, zero-reuse whole
application success or runtime acceptance. The running application tree is
untouched. See the [component/interruption receipt](validation/guard87-component-and-interruption-20261115.json).

Prepared-normal work has its first actual MT1/rest repeated-Bake positive,
independent normal decoding and native ordered Save/Undo/Redo pass. The overall
first run still fails at a genuineUV1 material preview refusal; its next draft
fails at the unchanged actual raw-map pointer guard. Both failures are retained.
The implementation is correcting real normal-only/material-source authority
paths; no positive is removed and no guard is weakened. Remaining MT0/posed,
UV1, native/history, existing62+19 and strict sanitizer behavior gates remain
required before admitting that component. Full candidate GUI/XR/device/backend
qualification and all broader production requirements remain unfinished.
No system installation, physical headset launch or session restart occurred.

## Fresh current-toolchain builds running — 2026-11-15

The goal remains active and incomplete. The subsequent compiler audit proved
that `/usr/bin/c++` changed despite reporting the same GCC16.2.1 version. The
old-object reuse route was therefore rejected. Its owned Release driver was
interrupted safely after123 complete compilations, with no links, no survivors
and no input drift; exit1 and all partial outputs remain preserved under an
explicit execution hold. That run is not acceptance.

Both replacement plans build frozen source `3d164382` from zero:1032 complete
TUs,733 archives/links and3 real generators, retaining exact87 native cases.
No object or whole-product provider is staged. Release plan `0d03a29a` uses
optimized C and C++ flags; sanitizer plan `a02ea7b2` explicitly instruments both
C and C++ with ASan/UBSan, leak detection and halt-on-error. Historical CFLAGS
and earlier timeouts remain unchanged in their own receipts. New full builds
have18000-second materialization bounds,2 active tasks/8GiB each, and unchanged
runtime test timeouts. Actual compiler commands emit genuine dependency files;
all actual dependencies must match prebuild current pins or the3 owned generator
outputs. The separate partial Release109-owner and SAN46-owner dependency
preflights pass; neither substitutes for final1032-owner audit/build success.

Current canonical bitmap bytes are selected explicitly from `/opt/fltk-vr`.
Fresh headers/tools/library input boundaries replace historical reuse claims;
current Mesa/runtime closure will be sealed independently after coherent build0.
No candidate native/GUI/graphics/XR program has run in this new round. The fresh
validation scripts retain native87/helpers/producers/font/manual software/Arc
and public GUI/real-loader XR gates and the existing pixel/error/time limits.
Main runtime remains the earlier admitted integration.

Separate artist-normal work has a compile-only repeated-Bake draft and an
independent direction fixture; it remains outside frozen3d until real component
and consumer qualification. Its prepared source authority and emissionUV1 guard
are under review. Controller trays/spatial nodes, broader authoring/interop,
physical-device acceptance and accelerator requirements remain unfinished.
No system installation, physical-HMD launch or active-session restart occurred.
Read the [current fresh plan receipt](validation/guard87-current-fresh-round-20261115.json)
and [strict sanitizer plan](GUARD87-SANITIZER-FRESH-PLAN-20261115.md).

## Goal resumed; final combined candidate qualification — 2026-11-15

The user resumed the full production goal. The earlier pause is superseded;
all original requirements and later controller trays/spatial nodes remain required.
Frozen checkpoint `3d164382` remains the current combined source, with prospective
87 native cases. Main runtime has not admitted it. Release and strict sanitizer
whole-owner plans are being rederived in new `guard87-final-owning-*-20261115`
artifact directories; no final87 application acceptance is claimed.

The first unchanged Release audit correctly refused stale historical SDK paths.
Project source2881, saved1117 owned products and708 whole link products remain
byte-identical. Thirteen system font DSOs changed and three old Cairo paths are
missing. All16 canonical counterparts under `/opt/fltk-vr/bdf-runtime/lib`
match the original expected hashes exactly, and the canonical runtime checker
passes there. New plans explicitly record the exact16 provider relocation,
configure against the canonical prefix and rederive actual compiler/header/link
closure; historical receipts and the failed audit remain unchanged. Default
system font-runtime acceptance is not inferred. No system installation or
active-session restart is needed for this private build.

Next: finish coherent matching Release/SAN builds, exact87 native and all extra
helper/producer/font/manual gates, then public GUI/real-loader XR before any
runtime admission. Component62+19 R/S proof is retained; it does not substitute
for the combined candidate. The full authoring/interoperability/device/backend
objective remains incomplete. Read the [resume drift receipt](validation/RESUME-SYSTEM-PROVIDER-DRIFT-20261115.json).

## Current round closed; user-requested pause — 2026-11-12

The user requested “Pause after this round.” The running jobs have finished;
all three delegated agents are stopped, with no owned active handles or graphics
lease. The full production goal is incomplete and paused. Do not start another
build, test, feature or installation round until the user resumes it. This
entry supersedes older active/pending entries below, which remain historical.

The preserved source checkpoint is commit `3d164382` on branch
`work/authoring-paused-uv-domain-20261112`, worktree
`artifacts/authoring-paused-uv-domain-20261112`. It combines frozen application
ad99ff8b, qualified missing-logical-UV1 source e10b2456/product41ac6f7b and latest
main metadata/history. Relative to ad99, only CMake, the complete emission source
TU and the new missing-UV1 test change outside documentation. Artist-normal WIP
is excluded. This final combined source has NOT been whole-built or admitted to
main. Its prospective native selection is87, retaining every prior86 case.

The guard passes62 new controls plus19 retained regressions in both Release and
strict ASan/UBSan. Original old-core counterfactuals fail in both profiles; all
source/provider drift is zero. Actual LDR/HDR Bake and dependent Save refuse a
missing authored emission UV1 instead of using the generated PBR carrier, while
valid prepared/unprepared UV1 and unused-image physical-background paths pass.
Exact cancellation, Scene/history/path and prior-file preservation are covered.
See [missing-UV1 proof](SOURCE-ROLE-MISSING-UV1-20261112.md).

Pre-guard ad99 Release build64944 completed3 generators/264 complete TUs/686
archive-links with zero drift. Exact86 native tests, workspace27/373/raw90159,
source producers, four-case fixture/font checks and manual source rendering
passed, including authenticated Intel Arc hardware. These are scoped ad99
results, not final87 or physical-headset acceptance. Public desktop stopped
following39 passing checks because the monitor read mountinfo while its owned
process retired. Ten CPU controls qualify the v2 witness rollback; no repaired
application/GL replay ran. Preserve the failure and read
[monitor witness proof](PUBLIC-PROC-MOUNTINFO-WITNESS-V2-20261112.md).

The already-running frozen5c strict sanitizer baseline15864 completed terminal0:
3 generators,265 whole TUs,685 archive-links,1764 outputs,4606.786 seconds and
zero final input drift. No product runtime/tests ran. Its known sampling defect
prevents admission; it does not qualify ad99 or the final guard checkpoint.
See [baseline-only seal](5C-SANITIZER-BASELINE-BUILD-20261112.md).

On resume, inspect processes and immutable source/providers before deriving new
matching whole-owner Release and strict sanitizer plans for the final87 source.
Then qualify its exact native/helper/producer/font/manual consumers and public
GUI/real-loader XR under unchanged assertions and limits. Retain all original
timeouts, contrast failures, monitor failures and counterfactuals. Preserve the
separate artist-normal branches and their outstanding consumer/graphics work.
Main runtime remains the earlier qualified integration; this round publishes
metadata only there. DomeD source/SDK used at the ad99 freeze was acc2b70a.
No installation, physical-HMD launch or session restart occurred in this round.

All original authoring, interoperation, device and accelerator requirements
remain required. Later controller trays and spatial node editing/history remain
queued; ArmorPaint remains a source/component assessment, not full integration.
[Pinned pause receipt](validation/AUTHORING-PAUSE-20261112.json).
## New role-domain candidate frozen; combined Release compilation running — 2026-11-12

New sourcead99ff8ba005c6cc4a22dfe5fcd6d1e2e4dec3e7 is FROZEN/CLEAN/PUSHED at
`artifacts/authoring-role-domain-integration-20261112/`, branch
`work/authoring-role-domain-integration-20261112`. It preserves main39b, all5c
features and evidence, then combines qualified emission-domain repaira8 and the
unchanged-corpus public oraclef9. Main runtime remains the earlier qualified
integration; metadata here does not admit the new runtime.

A real mixed-coordinate defect was reproduced on frozen5c: resolvedPBRcarrier1
incorrectly preferred separately retained logicalUV1. The one-product-TU repair
passes Release19 and strictSAN19 plus historical worker/source/producer scopes;
callback/Bake errors fall from3.2/3.875 to4.47e-8/2.38419e-7. All source guards,
headers, shaders, packets and wire remain unchanged. Read
[SOURCE-ROLE-DOMAIN-REPAIR-20261112.md](SOURCE-ROLE-DOMAIN-REPAIR-20261112.md).

The old public tiny-case wait was separately a contrast-witness ambiguity: the
actual oldpoint equals its independent correct control and differs81 from the
wrong-normal control, but only5 from background. Test-onlyf9 moves one declared
point within the same triangle/coverage region and preserves all41 corpus bytes,
all4cases/botheyes and contrast12/correct3/wrong7 bounds. Read
[SOURCE8-PUBLIC-PROBE-CONTRAST-20261112.md](SOURCE8-PUBLIC-PROBE-CONTRAST-20261112.md).
Both original failures remain preserved; neither is reclassified as a pass.

New Release audit61476 and final8963-pin audit88592 are terminal0. Exact plan
759b79ca2329b92113b690db94e3670fb6a23e58070592f84828af1b0b62d920 owns
1031 TUs:264 fresh/767 authenticated whole reuses,686 fresh/46 exact links and
3 genuine generators. Native86 retains every old85 case and adds the role-domain
regression; manual source rendering remains extra. Actual compile64944,
PID622619, has begun under the reviewed7200s/2jobs/8GiB execution bounds.
Current86/helpers/raw/freshproducers/font/manual/public qualification is pending.

The separate5c SAN15864 build continues unchanged as a known-defective immutable
baseline only; no runtime/admission is inferred. Artist-normal WIP remains
separate. DomeD actual remoteHEAD/current source/SDK remainacc2b70a, verified at
this freeze. Full original authoring/interoperability/device/accelerator goals
and later controller trays/spatial nodes/history remain active/incomplete.
No installation, physical-headset launch or active-session restart.

## Repaired85-test application source frozen; new owning audit live — 2026-11-12

Frozen source5c820f342f16d8544158410c2125372811c152f3 is in
`artifacts/authoring-source8-visible-float32-repaired-20261112/`. It preserves
main5169 and combines parameter retention870, actual packed-original UV repair4f,
typed nested reader context5d in jointd07, full-FLOAT target2bf, fitting9ce and
qualified mapped-leg supportd756. Old9b and all component sources remain intact.

The NEW whole-owning Release configure/dependency/provider audit46170 is live
under `artifacts/source8-final-owning-plan-20261112/release-5c820f-v1-*`.
The planner must rederive all changed owners, literal flags/assets and consumers
from this exact source. Complete-TU compilation/linking follows audit0 under the
existing authorization. Exact selected native manifest is85; helpers/raw/manual
source rendering and fresh current producers/font precede any public GUI/XR.
No public execution or full-cohort pass is claimed yet.

Joint critical969 controls pass R/S and all Release historical consumers pass;
remaining strict sanitizer historical cases continue under original limits.
The separate cc5 ALL sanitizer timeout remains a genuine original failure;
its isolated100-link remainder completion is being reviewed independently.
Main runtime stays e993 until coherent application qualification. The full goal
remains active/incomplete; no install or active-session restart.

## Sanitizer baseline deadline retained; repaired Source8 joint qualification — 2026-11-12

The actual cc5 strict sanitizer ALL driver38512 is now terminal1: its build hit
the original7200-second limit (child exit124) after1642 of1742 actions. Source
and SDK drift are zero. The selected82 tests had not begun. This is an actual
build timeout, not an observation timeout or sanitizer test failure. Preserve
the failed tree, partial outputs, logs and status; do not restart or relabel it.
An agent is preparing a NEW isolated bounded remaining-action completion using
explicitly authenticated complete objects and unchanged source/flags. Its plan
must be reviewed before execution. The successful Release baseline is unchanged.

The joint Source8 component d07cefaf combines genuine original-UV packing and
typed nested reader-context propagation. Its Release and strict sanitizer969
visible/native/history controls pass, including the original shared4 cases and
real Polygon Save/Open, with exact counterfactual failures retained. All Release
historical consumers pass; final strict sanitizer historical consumer cases are
still running. This is component evidence, not new app/public acceptance.

Root's UNFROZEN new assembly c91256fe also includes scoped R/S-qualified humanoid
component support d7565e69. Main admits its evidence only, in
[HUMANOID-POSE-QUALITY-20261112.md](HUMANOID-POSE-QUALITY-20261112.md).
A final85-test source freeze and whole-owning Release compilation follow actual
joint completion; failed/older9b and all component source/providers stay intact.
Goal remains active/incomplete. No system install or active session restart.

## Shared-vertex publication repair also required — 2026-11-12

The actual shared-four-vertex Source8 Polygon regression exposed a separate
visible-publication failure before its Save/Open check: canonical Mikk packing
expands four authored vertices into six corners, but the empty-image-role path
leaves the genuine original UV0 field unremapped for packed consumers. The
worker reports “Visibility original UV0 index is outside its sealed domain”.
The older isolated-six-vertex424 fixture does not cover this case.

Product4f5a78fd routes overlays carrying authentic original UV0 through the
existing render-only `pack_source_maps` path and its actual collected vertex
map, even without UV1 image carriers. Original native UV domains/proofs remain
unchanged; packet/header/shader/wire ABI is unchanged. Its shared-quad and varied
shared-vertex native/rendering tests are running on a separate870 descendant.
This is a genuine repair gate, not permission to substitute an isolated mesh or
expand source coordinates without their actual authoring correspondence.

The independent Polygon reader-context fix has passed actual old/new shared4
Apply/Save/Open comparisons in Release and strict sanitizer: old reader fails,
new reader reopens exactly, while both explicitly record the unrelated display
error. All21 affected full TUs and9 core replacements build in each profile;
remaining historical consumer fixture generation/validation is still running.
Root assembly fb069 remains UNFROZEN and uncompiled until these compatible
repairs are qualified and merged. Existing9b source/plan stays frozen and held.
Full original goal remains active/incomplete; no installation or session change.

## Parameter repair qualified; Polygon reader context repair in progress — 2026-11-12

Source87095a5b/product3f9c03c8 passes Release and strict sanitizer424 visible
controls plus all worker/source/original/producer scopes with zero drift. It
retains the exact current bake across parameter edits, cancellation, history,
Save/reopen and independent original-normal affine changes. Read
[SOURCE8-PARAMETER-PRESERVATION-20261112.md](SOURCE8-PARAMETER-PRESERVATION-20261112.md).
The unfrozen new root assembly currently fb069d91 includes this repair and all
main353 checkpoints; old9b1 remains frozen and held, with no app compilation.

A focused adjacent audit reproduced another real Save/Open defect: RGB8 Source8
with empty image roles accepts actual Polygon Extrude/Apply and writes a file,
but fresh Open fails. Top Scene version is already42 and retained original
Paint8 is present. The actual PolygonSceneArchive preflight discards the owning
SourcePaintDecodeContext capability via its hardcoded compatibility context.
Private fix5d4ce4dc forwards the authentic typed context while preserving old
no-cap overload behavior; it does not scan opaque JSON or invent permission.
Its full21-TU component Release closure is running, followed by matching strict
sanitizer/native/history/negative-capability qualification. This remains a known
integration gate; do not replace genuine preservation with disabling the path.

Root will merge qualified fixes into a NEW final candidate and re-audit the
whole owning closure before application/public execution. Existing cc5 sanitizer
ALL build38512 remains live. Full production objective stays active/incomplete;
no installation, physical-headset launch or session restart.

## Source-parameter preservation defect; next compilation held — 2026-11-12

Before the new9b1 compile runner launched, a broader source audit found
`SourcePaintAccess::parameters` recreates the source/current trace and copies
layers but omits the accepted `baked_` owner. The newly admitted Source8 path
therefore risks silently losing current RGB8/normal/FLOAT content during source
UV parameter edits. The old function path previously could not own such a bake.
This is a product-preservation defect, not a test-oracle adjustment.

No9b1 project compilation/linking or app/public execution has started. Its frozen
source and completed250-TU/683-link dependency audit remain preserved. The raw
source agent is implementing genuine owner retention with prospective budget,
cancellation, native roundtrip/history and visible parameter-edit coverage.
Root will create and freeze a NEW repaired child and recompute the owning plan;
do not edit9b1 or lift guards/discard data to manufacture acceptance. Existing
cc5 sanitizer build continues and its Release82 result remains scoped as below.
The goal is active; this is ongoing repair, not an external blocker or pause.

## Combined Release baseline complete; next source frozen — 2026-11-12

Fresh cc5e6aed Release ALL1742, app version, exact82 native/software tests,
workspace27/373 and rawUV1worker90159 complete with exit0 and zero source/SDK
drift. Complete post-terminal linkage evidence pins708 built products and the
original1117 owning artifacts. Read
[AUTHORING-CC5-RELEASE-OWNING-20261112.md](AUTHORING-CC5-RELEASE-OWNING-20261112.md).
Its separate strict sanitizer ALL build remains live; inspect its actual handle.

New source9b1f7508 is now FROZEN in
`artifacts/authoring-source8-visible-float32-integration-20261112/`: visible
Source8 productf678, strongalpha/normal fixturea5cf, disjoint public controlsbba5,
qualified full-FLOAT target2bf and fitting9ce coexist. New Release affected-owner
and consumer compilation is authorized after its exact dependency/flag/provider
audit. Public execution waits for the coherent app/runtime/producers/font and
84 required native/software plus explicit helper/raw/manual source-render gates.
No provider/source tree may be mutated to manufacture that qualification.

The original goal remains active and incomplete. Main runtime is still the prior
qualified e993 integration, with metadata-only milestones. No install, physical
headset launch or active-session restart. Earlier source/build-running entries
below are historical snapshots; this checkpoint takes precedence.

## Resumed combined application integration — 2026-11-12

The user reactivated the full goal. The previous turn made concrete progress:
finite validation closures finished, future spatial nodes/history were recorded,
and the pause checkpoint was committed. That pause is now superseded.
The full objective remains active and incomplete.

New frozen candidate `cc5e6aed` preserves main through `b8ce8296` and combines
owning FLOAT baseline `4977fb32`, Source8/UV1 Bake ownership `3e523e34`, fitting
`9cebf6ab` and HDR preview `291d1ca7`. Its fresh optimized Release ALL build is
running from zero project objects, with UI/OpenXR enabled, explicit CPU backend
and the verified current DomeD toolkit. The configured build has 1,742 actions;
82 exact selected native/software tests, explicit excluded workspace helpers
and the raw UV1 worker follow only after successful compilation. It is not yet
a qualified combined application and has not been admitted as main runtime.

Live owner: `artifacts/authoring-source8-hdr-fit-owning-build-20261112/`, unified
session56318, driver PID2688834. Inspect the live handle/process and exact logs
before acting; an observation timeout does not authorize restarting the build.
Frozen component sources, providers and failed evidence remain unchanged.

The repaired copied Xvfb fixture now closes its owned Xserver correctly.
Original4977 Release public Bake passes actual GUI10 and real-loader XR33,
including authenticated Arc and both-eye history/source-font checks. Prior
coordinator failures remain preserved. These results do not qualify the new
combined candidate or establish physical-headset/performance acceptance.

Actual Arc execution of291's unchanged HDR alpha regression fails: the HALF
scene target clips100000 to65504 before alpha blending, unlike the software
path. A new full-FLOAT target correction, accurate resource accounting and
matched renderer qualification are underway separately. The current frozen
combined build includes291 and must retain this known unresolved limitation.
No weaker alpha expectation or blanket hardware success is substituted.

A second fresh owning build of the same cc5e6aed source is now running in
`artifacts/authoring-source8-hdr-fit-owning-sanitize-20261112/` (session38512,
driver PID2712363). It uses the sanitizer toolkit and strict ASan/UBSan with leak
detection enabled and no suppressions. Its outputs are separate from Release;
zero initial project objects and the exact same82 selected cases are required.
Read-only CTest registration confirms all82 expected names in the configured
Release tree; this is registration evidence, not completed test execution.

Private full-FLOAT target2bf63267 now has nine software suites/profile and
18 actual Arc runs passing with strict sanitizer/device/resource evidence in
[HDR-SCENE-FLOAT32-20261112.md](HDR-SCENE-FLOAT32-20261112.md). Its manifest
explicitly distinguishes missing optional live hashes from actual live mapped
file identities and matching pre/post payload hashes. This does not qualify the
new application or establish physical-headset/performance acceptance.

Second assembly `1af33317` in
`artifacts/authoring-source8-visible-float32-integration-20261112/` preserves main
and cc5, adds that full-FLOAT fix, genuine visible Source8 publication and new
public UV1/FLOAT fixtures. A single CMake test-registration conflict was resolved
by retaining both new test blocks. This assembly remains unfrozen/uncompiled:
Source8 strict sanitizer and stronger fractional-alpha coverage are underway;
the additive public fixture/scenario C++ has not yet compiled or executed.
Parallel work also investigates native posed humanoid quality using genuine
source identities. No installation or active session restart.

Independent native weight-quality measurement now compares Legacy, Surface
Heat and Anatomical methods on genuine complete retained-source VRoid groups,
with artist influences physically removed before solving. Surface Heat shows
83.66%/81.84% mean shared mapped influence mass and strong head support; actual
posed/silhouette quality and weaker hips/chest/palm regions remain to investigate.
Read [the scoped native comparison](HUMANOID-NATIVE-WEIGHT-QUALITY-20261112.md).
These are descriptive measurements, not full automatic-weight acceptance.

Controller trays and spatial node-based editing/history remain required later
work after basic targets. ArmorPaint remains a painting integration candidate
under the existing native FLTK/OpenXR and source/document authority constraints.

## Current build checkpoint and requested pause — 2026-11-12

The current finite build/validation milestone is finalised and the overall goal
is paused at the user’s request. No implementation, integration or test campaign
continues while paused. The full objective remains incomplete. This status supersedes older active-goal
and build-running entries below.

Main runtime remains the qualified e993 integration (`0d3965ff`). The frozen
combined candidate `4977fb32` completed its fresh Release ALL build from zero
project objects (1,738 actions), app version and all 68 selected native/software
tests. The original coordinator retains exit 1 because two excluded workspace
helpers had not been built. A separate explicit helper build and native 27/373
checks completed with exit 0 and all 1,111 prior owned artifacts unchanged.
This is composite qualification; the original failure is preserved.

Actual Release Bake producer and font gates pass. Public desktop Bake completes
all ten application checks, but its coordinator correctly fails because the
sandbox wrapper leaves its owned Xvfb process alive. A separate instrumented
run identifies that exact process and parent transition. It was interrupted
for the user pause after 271 seconds of passive observation; original failure
and zero input drift are retained, all owned live processes are cleaned up and
the graphics lock is free. Fixture repair and the subsequent XR gate remain
unstarted. No public-sequence pass or physical-headset acceptance
is claimed.

Private fitting improvements have Release and strict sanitizer evidence in
[HUMANOID-FIT-CONTINUATIONS-20261112.md](HUMANOID-FIT-CONTINUATIONS-20261112.md).
The FLOAT Bake baseline likewise has a sealed strict sanitizer closure. Later
private Source4/Paint8 ownership and HDR preview fixes have separate scoped
qualification; they are not integrated into main or qualified as a complete
new application. Private Source8 candidate `3e523e34` completed its Release
owning closure and full UV1/FLOAT worker checks; its strict sanitizer, visible
source preview and broader typed-normal/pose/public/device requirements remain
open. The separate HDR preview candidate `291d1ca7` completes its matched
Release and strict sanitizer software closure (281 new controls plus seven
existing renderer suites); actual Arc qualification of this final candidate
remains unrun. Preserve frozen sources, providers and failed runs.

Spatial node-based editing and inspectable editing history are required future
work alongside controller-mounted tool/function/selection trays, after basic
authoring targets. Their controller interaction, clear active state, shared
commands, history/persistence and physical-headset acceptance remain open. Read
[the additional specification](ADDITIONAL-REQUIREMENTS-2026-11-11.md).

ArmorPaint remains a painting integration option to evaluate, with native
FLTK/OpenXR interaction and document authority preserved; see
[the source-based assessment](ARMORPAINT-ASSESSMENT-20261111.md).
No system installation or desktop/headset session change is part of this pause.

## Integrated authoring and large-mesh query milestone — 2026-11-11

Main now contains the qualified `e9931f72` product source, preserving all prior
main commits and qualification metadata through `4d19efa7`. Product,
public/private headers, tests, assets, third-party and CMake/build-source bytes
remain identical to `e9931f72`. Frozen qualification sources and providers are
unchanged. No new compilation or test run is claimed for this metadata-only
merge of the qualified product tree.

Both Release and strict sanitizer profiles completed the audited incremental
65-target closure: 63 fresh links and two byte-identical qualified consumers,
using 307 authenticated whole-object providers and a 192-member core with 190
unchanged members. This is not a fresh whole build. Each actual current run
passes all 56 selected native/software tests, app version, workspace27 and
workspace373, with no provider/source drift. Read
[AUTHORING-ELIGIBLE-OWNERSHIP-20261111.md](AUTHORING-ELIGIBLE-OWNERSHIP-20261111.md).

The original and separate large capacity cases pass on authenticated Arc A770 in
both profiles: four runs, 64/63 controls per profile, including actual picking,
global/material/logical IDs, barycentrics, images, unchanged-eye transfers and
failure recovery. Standalone query caps and shared work limits remain unchanged;
small exclusion behavior is preserved. The flat geometry ledger defaults to
1 GiB, the separate sculpt arena retains its 512 MiB bound, and the capacity
test's 512 MiB endpoint envelope is not a product cap.

All eight current source/plain normal desktop GUI10 and actual-loader XR39 cases
pass: 196 public checks, strict unsuppressed ASan/UBSan with leak detection 1,
exact native Save/Undo/Redo/reopen endpoints and R/S canvases. Desktop uses private
Xvfb; actual EGL work and synthetic real-loader stereo authenticate Arc. This is
not native-Wayland shell or physical-headset usability acceptance.

The unchanged original full four-object P1 passes correctness, resource and
timer gates: 900 strokes, 360 masks, 6000 view pairs, 360 held pairs, three
repetitions, 42 independent checkpoints and 6000/6000 valid timer samples.
Sampled peak RSS is 4,431,769,600 B, below the original 5 GiB bound. **Performance
is not accepted:** observed total is 300.18 s versus b6's 273.16 s, with slower
view/GPU tails. These running-desktop offscreen measurements do not establish
90 Hz or physical-HMD pacing. Read
[CURRENT-ELIGIBLE-P1-PUBLIC-20261111.md](CURRENT-ELIGIBLE-P1-PUBLIC-20261111.md)
for exact scope, limits, conditions, timings and retained evidence.

All earlier source/build/audit/forecast/capacity/policy failures remain preserved;
none is relabelled by this candidate. No default, installation, desktop session
or physical-headset session changes. The full original authoring, painting,
material/baking, UV, rigging/avatar, interoperability, accelerator and performance
goals remain active and incomplete. Required later controller-mounted
tool/function/selection trays and spatial node-based editing/history remain
required, as recorded in
[ADDITIONAL-REQUIREMENTS-2026-11-11.md](ADDITIONAL-REQUIREMENTS-2026-11-11.md).
This checkpoint does not narrow the objective or mark the full goal complete.

Earlier checkpoint and pause/pending wording below is historical; this active
candidate status takes precedence. Root admission remains separate.

## Private large-mesh query repair qualified; owning integration pending — 2026-11-11

Private runtime source `2ef16028` passes matching Release/strict sanitizer controls:
61 native queries, 64 original 4.8M-vertex/indexed-6.48M controls and 63 separate
9.6M-vertex controls in each profile. Actual VBO stores include canonical tangents:
230,400,576 B and 460,801,152 B respectively. Read
[PACKED-MATERIAL-QUERY-20261111.md](PACKED-MATERIAL-QUERY-20261111.md).

The fix preserves standalone limits, the shared 65536 triangle budget, exact global
IDs and original small behavior. Independent root probes confirm old small API
success, intermediate metadata-budget rejection, then final success on identical
65000-triangle/eight-exclusion inputs; old/fixed logs match byte-for-byte. Read
[the counterfactual receipt](validation/SMALL-QUERY-POLICY-20261111.json).

Earlier combined `44be6d0d` built all 65 consumers in each profile; a linker-option
classification error in the driver is preserved separately from the verified
remaining-link completion. Its actual native/software run remains 54/56 per
profile, with both original upload-forecast failures intact; workspace27/373 pass.
The later 48-byte trace and real indexed traversal failures are preserved too.
None of those raw statuses is relabelled as a pass.

Canonical candidate `e9931f72` in `artifacts/authoring-eligible-integration-20261111`
has the exact qualified product bytes, with new complete owning/application
integration being prepared. Appropriate current regression/GUI/XR/hardware/P1
qualification and main product admission remain required. The full original goal,
remaining painting/baking/avatar/interoperability/accelerator requirements and
later controller trays/spatial node editing/history remain active and incomplete.
No installation or physical session change is claimed.

## Combined owning build complete; large-scene query repair pending — 2026-11-11

Frozen private source `a904a2d6` completed fresh Release and strict sanitizer
builds of all 63 selected owning targets from zero project objects. Each selected
CTest run passed 48/53; the original five failures remain preserved. Supplemental
workspace checks pass 27 chunk and 373 placed-owner controls in each profile.
Read [OWNING-BUILD-OBSERVER-20261111.md](OWNING-BUILD-OBSERVER-20261111.md).

The native color test-only correction passes 96 controls in both profiles against
those exact owning providers. Other private fixture corrections preserve genuine
images/native scenes, zero unchanged transfers and original capacity inputs.
**Capacity is a real product blocker:** the single global material query rejects
valid combined meshes above standalone SurfaceQuery limits. A bounded private
partitioned query is being implemented with original global primitive/attribute
identity, shared work budgets and full validation. No cap increase, disabled
picking or capacity pass is claimed. The frozen source/providers stay unchanged
while current application proofs finish.

Current owning software and authenticated Arc graphics pass in both profiles;
all 98 image/native pairs match exactly across Release/sanitizer, with maximum
software/Arc RGB difference 2 within bound 6 and exact alpha/native scenes. Read
[CURRENT-OWNING-GRAPHICS-20261111.md](CURRENT-OWNING-GRAPHICS-20261111.md).
All eight current public source/plain desktop and real-loader XR workflows now
pass in Release and strict sanitizer builds (196 public controls). Exact native
history/reopen endpoints and complete model canvases match across profiles. Read
[AUTHORING-PUBLIC-WORKFLOWS-20261111.md](AUTHORING-PUBLIC-WORKFLOWS-20261111.md).
Desktop uses private Xvfb; XR uses the real loader with synthetic controls. These
are not native-Wayland shell or physical-headset usability acceptance. Final
query integration and current production workload acceptance remain required;
the combined product is not admitted to main.

The complete original objective and later controller trays/spatial node editing
and history remain active and incomplete. No installation or headset/session
restart occurs. The earlier build-running checkpoint below is historical.

## Historical combined owning build launch — 2026-11-11

Private combined source `a904a2d6` is frozen in
`artifacts/authoring-production-union-20261111`. Fresh Release and strict-SAN
owning builds are running from zero project objects, with 63 targets/profile,
current canonical DomeD `acc2b70` SDKs and all 418 SDK pins verified. Read
`artifacts/authoring-production-build-20261111/freeze.json` for exact targets.
Current build processes must be inspected before any restart. This is not yet
combined application admission or full-goal completion.

Native sharing and actual production-file reopening pass matching native scopes;
responsive native read cancellation passes 92 controls plus 17 scope controls
per profile. Actual old-reader counterfactual failure is retained. Read
[NATIVE-READ-CANCEL-20261111.md](NATIVE-READ-CANCEL-20261111.md).
Renderer recovery passes 656 software and 659 authenticated Arc checks in each
profile, including strict sanitizer checks; its coherent owning application and
actual public desktop/XR workflows remain required.

The more compact renderer layout exposes stale byte forecasts in legacy tests.
Test-only follow-ups preserve original inputs, image/native oracles and zero
unchanged-view transfers. The original 4.8M-vertex capacity input remains; a
separate explicit case will preserve real above-256MiB buffer coverage. Keep the
initial frozen build and any original fixture failures intact. Product code and
resource caps are unchanged by these fixture repairs.

The complete original objective and later controller trays/spatial node phase
remain active and incomplete. No installation or headset session restart occurs.

## Goal resumed; combined GPU preview integration — 2026-11-11

The user explicitly reactivated the complete production goal after the prior
milestone pause. All original and additional requirements remain required and
incomplete; no smaller checkpoint redefines completion. The pause records below
are historical.

Read [RESUMED-PROGRESS-20261111.md](RESUMED-PROGRESS-20261111.md) for the
current renderer recovery findings, original four-object failure and private
fix/qualification boundaries.

The private COW candidate now passes the full original four-object workload;
the separate fresh nativeDocument reopening failure is now repaired and
qualified privately in Release/SAN. Read
[SCULPT-FOUR-OBJECT-P1-20261111.md](SCULPT-FOUR-OBJECT-P1-20261111.md) for exact
proof and the unqualified follow-on reader candidate.

Main `3eb77a8a` retains qualified native GPU painting and ordered sculpt batching.
Private preview `f47348eb` now composes with it at `ccb2b7b5` in
`artifacts/preview-arena-integration-20261111`. Fresh coherent Release/SAN owning
builds and combined native/render/public desktop/XR qualification are next.
The new TextureMaps layout forbids borrowing old project objects as ABI proof.
Current DomeD and freshly fetched origin/main remain `acc2b70`; canonical SDKs
are unchanged. No new source admission, installation or headset acceptance is
claimed for this candidate.

Parallel reviews cover real preview resource/source authority, remaining
painting adapters and a genuine plain-grid public application fixture. The old
source-backed blur fixture is retained and does not prove the new preview route.
Controller trays and spatial node-based editing/history stay required later
phases after basic targets. Do not mark the full goal complete from build or
selected-test success.

## Current milestone complete; goal paused — 2026-11-11

The qualified native GPU painting and ordered sculpt arena composition is now
admitted to main. Read
[PAINT-ARENA-MAIN-ADMISSION-20261111.md](PAINT-ARENA-MAIN-ADMISSION-20261111.md)
for exact source, build, native/software/Arc, public desktop/XR and original full
P1 evidence. The full original production objective remains incomplete.

Honor the user’s request to pause after finalising the current build. No further
implementation, builds or tests start until explicit resumption. The separate
plain GPU preview candidate remains private for later combined qualification.
No system installation or physical-headset acceptance is claimed.

Controller-mounted tool/function/selection trays and spatial node-based
editing/history are required later goals after the basic authoring targets.
Their specification is recorded in
[ADDITIONAL-REQUIREMENTS-2026-11-11.md](ADDITIONAL-REQUIREMENTS-2026-11-11.md).
Adding a requirement does not resume the paused goal. Preserve all unfinished
original and additional requirements, exact history/source safeguards and
DomeD design conventions.

## Historical checkpoint records

The records below describe earlier states. Current admission and pause status
above take precedence over their active, pending and separate-branch wording.

## Integrated authoring milestone — 2026-11-11

Main now includes the qualified source-preserving texture fields/sets, resolution
and history/export work, local sculpt chunks and current inherited VRM material
adapters, together with current DomeD bitmap-cache integration. Read
[INTEGRATED-AUTHORING-20261111.md](INTEGRATED-AUTHORING-20261111.md) for exact
source composition and proof. The original full goal remains active/incomplete.

Matched native/software/Arc, actual-loader XR, stronger ordinary GUI and current
inherited-role sanitizer scopes are closed. Original full P1 correctness also
passes all three repetitions; its observed frame costs do not qualify XR
performance. Per-object shader/default-attribute repairs retain exact images;
optimized full workload, broader production/interoperability/accelerator and
physical acceptance remain required. Driver cleanup failures and earlier test
failures are retained. Fresh whole-main Release/SAN 32-target closures now pass
at `82074315`, with 22 native suites and 27/373 workspace controls per profile. Read
[MAIN-WHOLE-BUILD-20261111.md](MAIN-WHOLE-BUILD-20261111.md) for exact scope.

The separate GPU painting candidate `775f92b8` passes matched Release/SAN
39-target closures and 29 selected suites plus 27/373 workspaces in each profile.
Read [GPU-PAINT-COMBINED-BUILDS-20261111.md](GPU-PAINT-COMBINED-BUILDS-20261111.md).
New public desktop/OpenXR command scenarios and current device controls remain
in qualification. This candidate is not yet main product admission or full
painting completion.

Real GPU layer authoring/shared-EGL lifetime and ordered GPU draw batching remain
separate implementation branches. Their earlier prototypes do not complete the
full layered painting/material/baking objective. Controller trays and spatial
node-based editing/history remain later requirements after basic targets.
Earlier checkpoint/pause records below are historical; they do not revoke the
user's resumption or redefine the complete requirements.

## Goal resumed with restored sources — 2026-11-11

The user reactivated the full original goal. Read
[RESUMED-20261111.md](RESUMED-20261111.md). Candidate03f8 is restored in
artifacts/resume-integration-20261111; old temporary builds/worktree are gone.
Persistent historical receipts remain; fresh runtime evidence is required.
Latest DomeD is acc2b70, compatible canonical SDKs are rebuilt and the exact
current bitmap-cache helper is adopted. Sanitized XR saved-Redo investigation
continues without weakened endpoints. ArmorPaint GPU-painting integration is
being assessed from current native-C source. All original requirements remain
incomplete; earlier pause entries below are historical.

## Requested pause after current build — 2026-11-06

Current03f8edf1 is pushed on work/authoring-final-integration. Fresh Release and
SAN32 builds/native22/workspace2 pass; software graphics1727/profile and both
GUI81+81/profile pass. Release also passes fullXR99, strictArc1727, inherited35
logical role cases, originalP1 and export controls. SanitizedXR extra256 fails
its saved-Redo gate73 after accepted/Undo; no sanitizer diagnostic, internalRedo
outcome unproven. R/Scomparison and separate11-target roleSAN remain unrun.
Read [PAUSE-CHECKPOINT-03F8-20261106.md](PAUSE-CHECKPOINT-03F8-20261106.md).
User requested pause after finalising this build. Preserve all failures and the
complete original objective; main product admission/full-goal completion remain
pending. No further build, tests or features start without resumption.

## Final integration candidate frozen for matched builds — 2026-11-06

Ready product milestones and repaired test drivers are now composed with main
a1f99757. Production files remain unchanged from qualified Release83805b87.
The corrected whole runtime from a9457dc9 passes all eight actual-loader cases,
99 original checks, against that frozen application; both real GUI profiles pass
81 checks each with the canonical row28. Original failures remain preserved.
Read TEXTURE-RESOLUTION-LOADER-WORKFLOWS-838.md and
SCULPT-INTEGRATION-RELEASE-83805.md for exact scopes.

Fresh whole32-target Release and matching ASan/UBSan on this committed union are
next, with current native/graphics/GUI/loader/P1 and inherited-role regressions.
Latest fetched DomeD and clean canonical toolkit source are still341152b; SDKs
stay frozen. The complete original goal is resumed and incomplete. Main product
admission, broader production/interoperability/accelerator and controller-drawer
requirements remain required. No install or physical-headset acceptance.

## Combined Release, Arc and P1 milestone — 2026-11-06

Private83805b87 now passes the fresh32-target build, selected native22+workspace2,
current inherited35 logical role cases,1727 software+1727 strictArc GL checks,
56 cross-device image pairs, ten Khronos exports and original P1 inventory with
warm stroke/exactUndo. Both normal and clamped GUI profiles pass81 each.
Read [SCULPT-INTEGRATION-RELEASE-83805.md](SCULPT-INTEGRATION-RELEASE-83805.md).
The first XR fixture has a confirmed menu-reopen timing defect and is being
repaired without changing product code or expected native endpoints. Corrected
XR and matching sanitizer union remain pending. Main product admission and the
complete original goal remain unfinished; work is resumed, not paused.

## Resumed combined candidate: source frozen for fresh verification — 2026-11-06

The complete original goal is resumed, with current milestone integration first.
The native paint adapter repair ccdf59e1 passes eight focused native routes and
655 export controls; root additionally validates all five sourceful GLBs with
the pinned Khronos validator: zero errors and warnings, two infos per file.
Main62981755 status/remesh records are now composed with the current product
candidate. A fresh whole32-target Release/native/graphics/GUI/loader/P1 cycle is
next; focused component evidence does not qualify that full union. Matching SAN,
current inherited role readers and appropriate device evidence remain required.
Earlier paused and pending status entries below are historical. All original
requirements remain incomplete; no installation or new headset acceptance.

## Goal resumed: current component integration — 2026-11-06

The user has resumed the full goal and prioritized milestone integration and a
combined build. Read [INTEGRATION-RESUME-20261106.md](INTEGRATION-RESUME-20261106.md).
Fresh private2228 Release builds all32 selected targets; native21/22 and both
independent workspace gates pass. Source-export failure is retained and a focused
adapter repair is under verification. No main product admission or complete goal
claim. The earlier pause instruction is superseded; historical notes follow.

## User-requested pause — 2026-11-06

The original objective and every unfinished row remain required. The goal is
paused after the source/resize/cold-publication milestone, not completed. Read
[PAUSE-CHECKPOINT-20261106.md](PAUSE-CHECKPOINT-20261106.md) for exact source and
verification scopes, outstanding failures and guarded process resumption. The
old c618 remesh SAN sweep now has complete final coverage; this does not admit
the changed later authoring candidates or complete broader production work.

## Private matched sculpt/material evidence — 2026-11-06

Private `d1f40159` has matching Release/SAN qualification for 15 selected native
suites, 733 software graphics, 70 ordinary FLTK and 103 actual-loader synthetic
OpenXR checks per profile, with 564 current binary inputs unchanged. Read
[SCULPT-AUTHORING-MATCHED.md](SCULPT-AUTHORING-MATCHED.md) for exact comparisons,
preserved original failures and limits. Current independently inherited VRM1
normal/Shift/masked-Rim routes still require union regression before main product
admission. Production P1 sculpt inventory fails the working-byte guard before
accepted publication; a genuine bounded construction repair is in progress.
New sourceful texture/resolution branches, broader production, interoperability,
backend/device and controller-drawer requirements remain required. Full goal active.

## Historical private combined sculpt/material Release evidence — 2026-11-06

Private `d1f40159` now has fresh reachable Release application/core/render/XR
providers, 15 selected native suites, 733 software and 733 authenticated Arc GL
controls, 70 ordinary FLTK workflows and five actual Khronos GLB exports with
zero errors. Read [SCULPT-AUTHORING-RELEASE.md](SCULPT-AUTHORING-RELEASE.md) for
exact scope, retained warnings and original failures. Matching ASan/UBSan is
running. This does not admit the source into main or complete current combined
XR/Wayland/physical, production performance, sourceful texture sets, resolution,
broader authoring/interoperability/accelerator or controller-drawer requirements.
The full objective remains active and incomplete.

Historical private-branch notes follow. Their original scope is retained;
the matched current qualification above supersedes their runtime status.

## Private coherent polygon/texture Release candidate — 2026-11-06

Current qualified sourceee557 composes the existing main44fe foundation with
owning polygon fields39, plain native texture sets40 and shared-geometry export.
Fresh reachable app/core/support/render/XR,8native modes577, actual FLTK70,
software+authenticatedArc existingGL51 and independentappearance537 perdevice,
and5Khronos outputs0errors pass. Read
[COHERENT-POLYGON-TEXTURE-RELEASE.md](COHERENT-POLYGON-TEXTURE-RELEASE.md).
This is a private Release checkpoint: new-layout sanitizer, broader compositor,
XR/interoperability/accelerator/physical verification, source-backed fields,
retained set history, all-channel resolution editing and the full remaining
requirements are still required. Main admission and local-coordinate chunk
composition are separate; no complete production or ALL claim.

## Current isotropic remeshing integration — 2026-11-06

The source-retaining native desktop/XR isotropic-remesh workflow is now
integrated from c618c828. Matched complete reachable Release/SAN providers,
native authoring, 42 desktop and 103 synthetic-controller actual-loader checks
per profile, 43 exact output pairs and authenticated Arc GL24 pass. The complete
current Release allocation-failure map116337 plus endpoint closes; current SAN
exhaustive coverage remains incomplete and resumes from24 verified receipts.
See [TRIANGLE-REMESH-INTEGRATION.md](TRIANGLE-REMESH-INTEGRATION.md). This updates
the remesh row only within that scope; all production quality, full regression,
physical-device, remaining authoring/interoperability/accelerator and drawer
requirements remain required. No installation or goal completion.

## Private current remesh Release composition (historical) — 2026-11-06

Privatec618c82 combines isotropic remeshing with current mainf907. Its fresh235-step
optimized Release build owns233 project objects/archives/ELFs and all reachable
app/core/render/XR providers. Full remesh authoring now passes the original affine
gate;248 polygon/retopo,13442 input,108 query families and73 direct-upload controls
pass. Its measured allocation map is116337;32 prefix+32 tail denials and endpoint
pass. Fresh whole-owned sanitizer and a new complete current Release sweep remain
live. See validation/TRIANGLE-REMESH-CURRENT-RELEASE.json. Separately, original
kernela7ec25b closes116325 persistent denials+endpoint in both profiles, all128
partitions/profile and2288 protected inputs unchanged. That historical proof does
not qualify the changed current map or relabel original native failures. Remesh
is still private; full production, interoperability, acceleration and drawers
remain required. No installation/headset/session restart; full goal active.

## Direct immutable geometry uploads admitted — 2026-11-06

Main integrates qualified9f89fce on537c98b. The renderer uploads immutable arrays
without full interleaved CPU geometry copies; plain GPU geometry stores24 rather
than56 bytes per vertex. Fresh whole renderer/reference, XR and ordinary app
consumers pass matched R/S73 direct controls, existing renderer suites and13442
current input checks. Ordinary desktop/software-loader58 per profile pass;
58 corresponding frame/native pairs are exact. Root independently verifies501
unique files,98 headers and the current complete nine input/query providers.
Read RENDER-DIRECT-UPLOAD-INTEGRATION.md and its receipt. This is component/app
qualification, not fresh ALL, new hardware/HMD or a frame-time benchmark. Full
geometry uploads/derived-coordinate work, bounded local extraction, polygon
fields, texture sets, avatar/interoperability/accelerator and drawers remain
required. No installation or session restart. Full goal active and incomplete.

## Caller and real XR input admission — 2026-11-06

Main integrates qualified0cbc089 on5b02bfc: atomic caller/frame retopology
admission, no retired-workspace revival, actual XR button levels and history
consumption across focus/reference changes. Each R/S profile passes native13442
with710 persistent boundaries, distinct current worker/held/composed/authority
controls, actual-loader161Apply+156Cancel and ordinary app58.44 native/sentinel
pairs are exact. Root source parity and receipt/archive/file rehash review pass.
Read RETOPO-CALLER-INTEGRATION.md and the original admission receipt for scope.
This is a matched component/application qualification, not fresh ALL or physical
headset/accelerator completion. Full goal, polygon fields, texture sets, remaining
geometry/rig/avatar/interoperability and controller drawers remain required.

## Private retopology caller/input qualification — 2026-11-05

A matched current-main5b02 candidate repairs queued edits surviving caller
publication refusal and retired-workspace view revival. R/S13442 native checks,
710 caller denial boundaries, separately measured worker251/4308+42+97,
held73/1419, composed1541, actual raw-Boolean XR317 and ordinary desktop/loader58
per profile pass with exact source/history/Save controls. See
RETOPO-CALLER-ADMISSION.md. This is private qualified integration, not main
admission or completion of broader retopology/remeshing, authoring, interoperability,
GPU/performance and physical-workflow requirements. Existing limits and default
policies are unchanged.

## Owning37 continuation with current main — 2026-11-05

This private tree now combines owning37 candidate c6e6cd5 with admitted main
c53e0b6 (explicit SurfaceHeat5, Automatic0 default unchanged). This merge has
not yet been compiled or qualified. The earlier c6 cohort has a fresh optimized
Release application and selected native/key/codec/package checks, not full-suite
or sanitizer qualification. All 244 actual own objects, archives and executables
are preserved in verified separate-inode copy-on-write snapshots before this
source merge. Existing component results retain their exact original scope.

A genuine manifold affine/reflected source now proves retained-domain polygon
refusal, Save/history/cancellation/retry and before-only37 persistence/Restore.
The required changed-polygon positive after canonical-paint Restore still fails:
"Baked normal field lost its actual separate attribute origin". The conversion
keeps the baked field but drops its material origin; new geometry also needs
real current normal/paint correspondence. This is an unimplemented adapter,
not a reason to discard fields, counterfeit owners or bypass validation.
All production, caller-input, remesh, interoperability, accelerator, device and
controller-drawer requirements remain active. Entries below retain checkpoint
history; this source merge is not main admission or a completed release.

## Private owning37 source continuation — 2026-11-05

Current main9dd63f9 and private admission candidate93c1fad are composed by real
merge history in this branch. This is source integration only: no new build or
runtime/GUI/device qualification. A changed SourceMaterialBindings owner requires
fresh owning consumers. Keep older component proofs scoped to their original
bytes. Current polygon/weights/caller repairs and every unfinished requirement
remain required before production admission. Read HANDOFF.md.

## Explicit surface-heat binding admission — 2026-11-05

Main admits exact6bcc91b/runtimebef5876 through9c72cc2: explicit SurfaceHeat5,
Automatic0 default preserved, reference/selection controls and source/paint/morph/
pose-preserving worker publication. Fresh current R/S native,152 ordinary FLTK,
56 actual software OpenXR and regular373+longtail5 worker cases pass. Historical
full solver/caller/long/mixed evidence remains separately scoped. Retopology251
cases are one-shot; no unexecuted reporter/acceptance modes are claimed. Read
SURFACE-HEAT-ADMISSION.md and its receipt. Complex/prepared37/38, remaining weights,
interoperability/device/accelerator and full-goal requirements remain incomplete.

## Affine polygon and retopology admission — 2026-11-05

Main admits exact qualified8750f20/runtime0567 via37c46b9: true-affine polygon
editing and source restoration with the current transactional retopology worker.
Native248/profile,16 byte-identical native pairs, ordinary FLTK77normal+77compact
per profile and actual Arc stereo workflows pass. Private polygon payload sizes
are handled by their complete matched providers; outer public sizes and scene
format remain unchanged. Read POLYGON-AFFINE-ADMISSION.md and its receipt for the
component scope. Full-project, caller/weights/remesh integration, physical-device,
interoperability and accelerator requirements remain open; full goal active.

## Worker publication admission — 2026-11-05

Main admits the exact68daffe worker product body: detached retopology geometry
and history, rollback on view publication failure, file handoff only after
successful publication, exact event retirement and reporter-exhaustion recovery.
Release/sanitizer native fault and legacy consumers plus58 matched ordinary
Release FLTK/software OpenXR checks pass. Read RETOPO-WORKER-PUBLICATION.md and
its receipts. A separate pre-existing caller post-enqueue publication failure is
now reproduced and remains open. This is scoped admission; all unfinished
production, interoperability, physical-device, accelerator and drawer rows remain
required. No new installation/headset/session restart is claimed.

## Production integration update — 2026-11-05

Main now adds the qualified affine retopology/ordered-save/held-admission and
visible-marker composition71270a9 to the native36/c179 base. Read
[RETOPO-INTEGRATION.md](RETOPO-INTEGRATION.md) for exact native, normal/compact
FLTK, software-loader and actual-Arc evidence and remaining limits. The full
objective remains active. Weights, owning37, other material/remesh candidates,
broader authoring/interoperability/device/accelerator work and controller drawers
remain separate. Historical qualification notes below retain their original
version and scope claims; this current admission record takes precedence.

## Private marker device closure — 2026-11-05

Exacted5renderer andwhole55scenario consumer nowpass observedPCI03ArcA770 with
actualEGLdevice/renderD129/rdev226:129/sysfs8086:56a0/i915/openFDs andimmutableDSO
maps; samebinaryforcedllvmpipe refuses1 afteractualrenderer observation. All30
hardwarePPMs retained, no limits/source/tolerance changes. Finite7491closed0 and
GPUlease explicitlyreleased; noSANhardwaredup/compute/HMD claim. See
RETOPO-SCREEN-MARKERS.md/JSON. Rootheld-gesture repair/integration remainsrequired
beforemainretopo admission; fullgoal staysactive.

## Private default-view retopology marker repair — 2026-11-05

Shader-only screen floor fixes the preserved unzoomed compact marker failure.
Whole renderTU/consumer R/S pass55new scenarios plus every original cache/state/
occlusion/linear/BDF/PBR assertion; actualnormal15+unzoomedcompact16 eachprofile
pass cleanly,30renderer+2native pairs exact. Release isordinaryapp; SANexplicitly
composes actualappmain andwhole renderer-test entry intooneELF undera mainwrapper,
not anordinaryproductELF. No headers/layout/schema/archive change. Read
RETOPO-SCREEN-MARKERS.md/receipt. Mainretopo stillrequiresroot's newlyidentified
held-gesture admission/OOMrepair; earlier63prefixes covercompleted drafts only.
No GPU/HMD/fullsuite/fullgoal claim.

## Private matching affine retopology clients — 2026-11-05

The fd66 production bytes now pass actual matched FLTK normal/compact and
real-loader software clients: Release76/SAN59 UI/controller assertions, corrected
whole cancellation-boundaries each0, six native pairs byte-identical, clean close
and fresh-process reopen. Explicit canonical SDK/driver mappings and all inputs
are pinned. No fresh whole-app build/main/GPU/HMD claim. Initial compact subpixel
marker feedback remains an unresolved usability gap; positive compact editing
uses real existing wheel zoom with all pixel/Cancel/history assertions retained.
The first stale-/opt-Cairo800B setup failure is preserved; samebytes canonical
runs are clean. Read RETOPO-AFFINE-UI.md/receipt. Full goal remains active.

## Private immediate retopology Save repair — 2026-11-05

The real affine-checkpoint Apply-to-Save gap now has an explicit independent-
queue handoff:1445Release/1445ownedSAN including63persistent admission denials
each,21native+5sentinel pairs exact and actual public layout equality. Read
RETOPO-SAVE-HANDOFF.md/receipt. Original failures remain; no app/UI/main/fullgoal
admission follows. Downstream fault/device/production and remesh/CATS/texture-set
requirements remain open.

## Private affine retopology component — 2026-11-05

Exact main10944 child now qualifies full-affine manual retopo geometry/native
controls:587Release/587ownedSAN, eight native pairs byte-identical, no layout/
format or archive change. Read RETOPO-AFFINE.md/receipt for scope and preserved
failed originals. Immediate accepted-input-to-Save still has a genuine gap;
the positive gated Save covers only later accepted AssetWork. No app/frontend/
main admission or full-goal claim; other production rows remain required.

## Exhaustive private physical-package fault closure — 2026-11-05

Private frozen1f9fd48/owning5df now closes all128 partitions/profile:90,261
persistent allocation denials plus1successful endpoint each Release/SAN, exact
rollback/recovery and mapped/input hashes. Independent aggregate replays pass0;
originalf365 whole-test SAN timeout3600.04 remains failed. Read
PHYSICAL-PACKAGE-FAULT-CLOSURE.md and its receipt. The integrated93c candidate
has separate40-point smoke evidence only. Main runtime remainsc179/615/native36;
37, physical4, broader integration, weights/Mirror/material/device/accelerator
requirements and later controller drawers remain open. Full goal active;
no installation or headset launch.

# Full objective and completion evidence

## Current production state — 2026-11-05

Main combines qualified native36 cohort881021c/a0b8a37 and current keyed-HDR,
MatCap/Rim0b6b59f with strict preflight repair62ec13e/sealc17945d. Compared with
0b6, only one complete Layer TU and two regression cases in the existing registered
target consumer change. All headers, layouts, formats, shaders and original
bounds remain unchanged. All six actual fault/worker domains pass per Release/
sanitizer profile, plus1857 final registered controls and actual relinked native
22normal+22compact menu/export/Open/Save checks/profile. Core159-member audits
change only Layer. Read VRM1-EXPRESSION-PREFLIGHT.md for exact scope and retained
original failures. No Scene37/public canonical-owner append is admitted. FLTK
remains the default with canonical DomeD bitmap/menu conventions.

Official texture-schema validation now dispatches each pinned resource to its
actual Draft4/2020 dialect. The old recipe demonstrably accepts missing-index
and wrong-coordinate negatives. The same20 admitted Rim/cutout files pass168
corrected instances;24 private Normal files pass186, with actual resolver negative
controls and unchanged bytes. Read VRM-SCHEMA-DIALECT-AUDIT.md. This44-file scope
does not retroactively qualify every historical official report or add runtime
Python. Original Khronos and legacy-tool results remain preserved.

The native36 ABI foundation completes Release ALL and owning sanitizer builds
and125/125 selected tests per profile, including all four actual frame allocation/
codec fault phases. Its actual native/Wayland/synthetic-XR workflows pass200UI
checks per profile; eight GUI GLBs have zero Khronos errors. Same-own Arc passes
1129 component+19 application synthetic-XR checks plus six software refusals.
Original failed/cancelled invocations and explicit same-object continuation remain
recorded. Read COHERENT-NATIVE36-AUTHORING.md;766registered is not allruntime.

Three complete product TUs extend that matching own cohort without header/layout
or schema changes: genuine current-key FLOAT HDR package3, painted MatCap and
Rim expressions. Targeted current-core Release/sanitizer2326 controls pass;
actual Arc1067 and six software refusals pass. Same-own current application/
inspector relinks pass22normal+22compact actual HDR/editable512/Open/Save checks
per profile. All28 new-role source/output/GUI files have zero Khronos errors;
20VRM source/output files pass official schemas. Read CURRENT-RIM-INTEGRATION.md
and NATIVE-KEY-MATCAP-INTEGRATION.md for source/byte/owner/Cancel/budget proof.
The original sanitizer chooser observer timeout is retained; the corrected
observer checks visible modal closure, no default output and exact native data.
Rare CPU-versus-Arc colour deltas also occur in pristine Rim lookup; eachdevice
native/independent maximum1 stays within fixed4. Exact cross-device pixel
equivalence and the old timeout's precise cause are not claimed. Four pristine
CMake targets now declare their required private includes. No current782 whole
runtime, physical HMD, new compute, installation or session-restart claim follows.

An isolated owning37/physical4/Rim candidate5414621 composes sealedbf174c3 and
correctedcdbd7ea with the current native/HDR/Rim lineage. It appends the genuine
public canonical owner and private physical-image owner, so all users rebuild
together. InitialSAN stops on a private cgltf test include; ReleaseALL is then
explicitly interrupted for that confirmed error. After that boundary, corrected
includes and visible-chooser observer continue the same owning objects asf95c87d;
production/header/C++ test bytes stay exact541. Whole Release ALL and owning
sanitizer builds now complete. Their first20 gate passes11, then correctly
refuses a hidden-active-layer stroke in the new fixture; eight dependents do not
run. The original exit8 results remain. Test-only14c3 uses real Paint/Add layer
before its native FLOAT gesture; that complete producer and all nine previously
dependent pipeline tests now pass per profile. Together20 actual first-stage
tests pass per profile on product-exact541 support, with no fixture guard lifted.
Currentf36570c also passes actual whole-app ordinary package4/Open/Save GUI12normal
+12compact/profile and scoped Arc1506 with six software controls. The initial Arc
manifest omits one native36 input; a separate protected same-binary115 follow-up
closes that input scope. Release remaining140 closes134passed/6failed: five
expression fault tests report late preflight refusal, and mixed native/normal
authoring stops at its old33/34-only format assertion after the first two
converted-source export orders pass. These failures remain recorded; the latter
requires genuine owner/format consumer migration, not a version-only exemption.
Together154/160 selected Release tests pass. The same owning sanitizer remainder
is still running.798registered is not a full runtime result;37 and physical4
remain outside main until the regressions and remaining admission controls close.

Private test-only mixed-consumer migration81c2e30 now checks genuine conversion,
normal-UV and writable-paint owners, derives the format from those owners, and
rejects five additional missing/downgraded/foreign-owner cases per retained state
and append order. It passes229 controls/eight comparisons each Release, actual
same-profile sanitizer worker inputs and strict Arc, maximum1 within unchanged4;
32 validated GLBs have zero errors and corresponding bytes are exact. Read
MIXED-NORMAL-PAINT37-CONSUMER.md. Original failed tests remain recorded. A separate
normal-expression compositiond6d40ca/seal4c9f321 retains the current native/HDR/
paint export paths and sealed typed normal proof. Fresh owning442-task app/core/
render/support/XR/inspector and110 explicit targets complete per profile. Its
10 normal commands,104 actual FLTK/synthetic-XR checks per profile and271 strict
Arc checks pass, with two software/two UHD refusals.24VRMs have zero Khronos errors
and186 pinned official-schema instances pass;12 corresponding files are exact
between profiles. Read COHERENT-NORMAL-AUTHORING-WIP.md in that private branch.
That source still needs the separately qualified preflight repair and broader
integration; neither larger candidate is admitted and807registration is not runtime.

Automatic weights remain experimental. Source-aware heat/role helpers now pass
874 original+local avatar comparisons, but general closed-affine/edited domains
and actual native publication/default integration remain open. The fresh owning
sanitizer four-consumer build completes; its actual runtime suite remains live.
Default weights are unchanged. Normal milestone6826452 is sealed separately with real worker,
Apply/history, factory, independent and hardware proof; it is not yet integrated
with the current source/paint37 cohort. Full regression, remaining authoring/
interoperability, physical devices and accelerator evidence remain required.
Older full689 failures remain preserved; converter-consumer migration is in the
separate37 candidate. Accepted XR selection remains; controller drawers follow
the basic targets. Separately, actual new-key editing after canonical paint passes
19 native and26 owner/cancel checks per Release/sanitizer profile, actual FLTK
34normal/36compact checks, and226 strict Arc checks across63 image cases with
actual software/UHD refusals. That candidate and its remaining fault/command-path
qualification are outside main. The original source-world sanitizer process now
finishes successfully after43,388seconds, including66,187 persistent denial
prefixes and908 cancellation points; its closure is preserved separately.
The full objective remains active and incomplete.

## Matching component-client closure — 2026-11-05

Same private material runtimeeacfba7/seal227c11c closes all four factory domains
per profile (10,198checks/6,150Cpp/3,988Cancel each) and matching actual native
clients198/profile (132FLTK+66syntheticXR), with exact source/artifact/module
hashes. Read MATERIAL-SHIFT-RIM-COMPOSITION.md/qualifiedJSON. Initial observation
failures remain preserved. This does not admit larger37 or full837regression.
Package/key sanitizer partitions stillrun; mode5 genericnative19 head/eye quality
and allother remaining production/device/accelerator rows remain unresolved.

## Latest qualification boundary — 2026-11-05

The private physical-package Release sweep now closes all90,262points and its
128-part aggregate0; full sanitizer43091 remains live. Originalf365 timeout is
not relabeled. Read PHYSICAL-ALLOCATION-PARTITIONS.md. Separately, private
Shift/Rim-MASK union eacfba7 passes27actual commands each profile,1765strictArc
checks with actual software/UHD negatives,737byteexact R/S data/PNG pairs,
84containers0KHRerrors and684declared official instances. Full Release factories
pass; full sanitizer60702 remains live. Read MATERIAL-SHIFT-RIM-COMPOSITION.md.
These do not admit the larger37 cohort to main or finish the production matrix.

## Exhaustive allocation coverage in progress — 2026-11-05

Private test-only branch1f9fd48 adds deterministic partitions for the actual
physical-package denial loop, not sampled allocation points. Both consumers
compile and measure successfully;28 synthetic verifier controls reject incomplete
or mixed evidence. The configured graph is944 entries, not a full runtime pass.
Both final32 pilots pass, including complete package recovery at the endpoint.
The longer output path measures90,261 allocations stably in both profiles, versus
90,257 with the same binary in the earlier path; path-dependent counts are now
explicit. Each partition recalibrates three times and asserts its frozen plan.
All90,262 points, exact source/prior-file/success recovery and the early/mid/final
retry checks remain required. Actual exhaustive batches are running, one worker
per profile; no full-coverage/admission claim yet. Originalf365 timeout evidence
remains separate. Read the newest HANDOFF entry before changing live inputs.

The optional historical VRM schema tool now handles pinned VRM0 as well as VRM1.
240 actual unchanged files pass957 declared-dialect instances and real negative
controls, independently repeated by root with308 exact protected hashes. Read
VRM-HISTORICAL-DIALECT-AUDIT.md. Missing/unhashed historical paths remain outside
that evidence. Production runtime/layout/schema/asset bytes are unchanged.

## Current combined candidate closure — 2026-11-05

Private5df649d now passes33/33 selected commands per Release/sanitizer, actual
key UI70/profile andstrictArc226/63views with actualsoftware/UHD refusals. Source,
SDK and unchangedproduction objects remain exact; core164members changeonly4
expected TUs. Publicheaders/layouts are unchanged from the owningd6cohort. This
is not814runtime ormainadmission. Originalf365SAN has nowclosed153/160 after
9302.676s: its sixoriginalfailures plus the actualpackage4 allocation test's
3600.04s timeout (baseline90259, lastcompletedprefix11750). Fullcoverage remains
open. Deterministic exhaustive partitions with coverage aggregation must retain
every prefix/exactsource/priorfile/recovery check; no sample or blindtimeoutraise
counts as closing it. Original failed logs andseparateliveagent sweeps remain.

## Qualified PBR renderer specialization — 2026-11-05

Runtime79abe8e keeps authored sampling/math unchanged while specializing actual
PBR-only frames; mixed/typed frames retain the complete MToon shader. Unchanged
full72 sampler cases pass cold16.61s Release/21.96s sanitizer,289checks/max0,
original bound2/180s. Six graphics consumers pass456checks per profile and actual
PCI03Arc, plus6samebinarysoftware refusals. Newly relinked matching-owning main
applications pass native/compact/Wayland/syntheticXR65 each; no public/schema/ABI
change or physicalHMD/compute/full740 claim. Read PBR-SURFACE-SPECIALIZATION.md
and receipt. Original full689timeout and failed fixture/orchestration invocations
remain recorded. Native36 candidate105/107 has a separately qualified test-only
MatCap diagnostic correction3065889 (762authoring+22render eachR/S); originalSAN
continues. Full goal and later drawers remain unfinished.

## Main physical authoring milestone — 2026-11-05

Main now integrates qualified runtimeab37175/seal79e288d. Its complete tracked
runtime/build/test/asset tree matches that qualified source exactly. Fresh owning
application/core/render/support/runtime337 tasks and92/92 selected commands pass
each Release/sanitizer. Actual native/compact/Wayland/syntheticXR65 plus posed
physical-paint nativeGUI80 pass each profile;8GUI GLBs0KHR errors. Same owning
binaries pass632 actualArc checks and3strictsoftware refusals. Read
COHERENT-PHYSICAL-AUTHORING.md and receipt. Registered739 is not full-suite runtime.
Original failures stay recorded. Native36/keyUV/MASK296/newframe budgets and37
remain in separately validated or building candidates. Canonical-keyUV and all
remaining production/device/accelerator requirements and later drawers remain
unfinished; no installation orphysicalHMD/session change is included.

## Native key export and current combined UI evidence — 2026-11-05

Private key export7c9c476/runtime97f on genuine frame36 now passes151 each
Release/sanitizer/strictArc,36KHR0errors and exact native/container triples;
actual complete-stream omission was reproduced and fixed. This is matched
three-TU/whole-consumer evidence, not new owning36/main admission. Combinedab37175
passes fresh Release337 +92/92; ownSAN337 finishes and92runtime remains live.
Actual own normal/compact/Wayland/syntheticXR65 and physical-skin nativeGUI80 pass
each profile,8actualGUI GLBs0KHRerrors. Originalb37 remains83/84 each on old probe.
Olderf2 continuation closes with two stale canonical consumers and one dependent
not run; originals retained, strict test migration underway. Read the current
PRIVATE-AUTHORING-PROGRESS.md for limits and new agent seals. Full production,
coherent36/37 integration, device/accelerator work and later drawers remain open.

## Current physical-skin and expression integration work — 2026-11-05

Main runtime f9da354 includes the qualified 1f foundation (52 selected tests
per Release/sanitizer profile). Physical skin export c1354a6, wider shade
expressions e84d919 and canonical paint/UV foundation d9163a8 are separately
sealed/pushed with scoped evidence. New isolated ab37175 composes the first two
with the full b37 adapter source; fresh own 337-task application/core/render/
support/consumer builds and 92 selected commands per profile are running.
Registered739 is not a full runtime result. Original b37 Release83/84 and frozen
SAN84 remain separate; corrected paired-helper interception passes1797/profile.
Native key/UV owners, transparency/cutoff repairs and canonical paint-domain
ownership are still active. Read PRIVATE-AUTHORING-PROGRESS.md for actual scopes.
The complete production goal, physical devices, accelerators and later controller
drawers remain unfinished. No installation or physical HMD/session action.
## Qualified coherent physical authoring source — 2026-11-05

Runtimeab37175 now completes fresh owning337 tasks and92/92 selected registered
commands each Release/sanitizer. Actual native/compact/Wayland/syntheticXR65 and
posed public-bound physical-paint nativeGUI80 pass each profile;8GUI GLBs0KHR.
Same own binaries pass632 strictArc checks total and3forcedsoftware refusals,
with actualPCI03 descriptors/maps and exactinputs. This is not full739 runtime,
newnative36/37/MASK admission, compute orphysicalHMD. Read
COHERENT-PHYSICAL-AUTHORING.md/receipt for scope and preserved original failures.
Fullproduction/canonical-keyUV/newframe/domain/roles/device work and later
controller drawers remain incomplete. Main integration is the next milestone.

## Combined physical skin and wider expression candidate — 2026-11-05

This isolated candidate merges qualified physical skin export c1354a6 and wider
VRM1 shade expressions e84d919 into b37f360. Main remains f9da354. Fresh whole
owning application/core/render/support and selected consumer builds are pending
in both Release and sanitizer, including all direct private expression-header
dependencies. The older b37 Release selected run closes 83/84 with an obsolete
publication interception hook; its corrected real paired-helper probe separately
passes 1,797 checks per profile. Its original sanitizer run remains frozen/live.
No original failed result is relabeled. The physical skin positive consumer and
five wider-coefficient tests enter this candidate's selected integration scope.
Full regressions, complete authoring/device/accelerator requirements and later
controller drawers remain required; no main admission or installation is claimed.

## Current combined adapter qualification candidate — 2026-11-05

This isolated candidate composes the qualified1f/aca/ccc authoring source,
SKIN ee5, first-source Restore3ec, pure-skin UV d3, owned EXR e29/package3 and
VRM invariant upper roles196, retaining current genuine canonical/native guards.
Fresh whole-owned R/S application/core/render/support/consumer qualification is
starting. The actual native32 skinned ordinary HDR refusal is captured explicitly
before its adapter; no positive claim for that registered test or full734 suite.
No new public layout/Scene version or main admission is included. Original full
production, device/accelerator requirements and controller drawers remain open.


## Qualified combined authoring foundation — 2026-11-05

Foundation4b37f11 completes fresh Release ALL1397 and owning SAN276 builds;
selected32 and actual native/compact/Wayland/syntheticXR65 pass each profile.
Current full689 regression remains running. Current1f completes fresh owning294
builds and52/52 tests each Release/SAN, including real repository anatomical17. Skin export
117R/S/Arc, first-rig Restore3ec and owned EXR e29 are separately qualified and
queued for combined integration. Read PRIVATE-AUTHORING-PROGRESS.md for exact
scopes, retained failures, ongoing VRM/HDR/rig adapters and original f2 continuation.
Full production and controller drawers remain incomplete; no install/HMD/session
action is included.

## Repaired mixed workflows and new coherent build — 2026-11-04

Private44b actual mixed scene/export/recovery/history passes152 each R/S/Arc;
48KHR files0errors,33R/S exact pairs,17native/container device triples,PNGmax1.
Original270-task owning builds0 but27each23/27; preserved follow-up30each28/30
has two corrected fixture setups (actual mesh owner and camera-framed palette83).
New1d573f2 includes VRM5310 and bounded rig319/current44; actual freshRALL1397
and owningSAN276 are running,689registered/32selected, not passed. HDR66e remains
separate on genuine OpenEXR constructor OOM leaks; proper owning codec work is
active. Original f2 full630 actually ended143 after131Pass; exact-source132..630
continuation is separate and live. See PRIVATE-AUTHORING-PROGRESS.md for honest
scopes. No new main runtime, full-production completion, install or HMD claim;
all unfinished requirements and deferred drawers remain.

The dated private notes below retain historical observations and restrictions.
The current qualification and main admission described above supersede their
stale pending-build or private-only language; full production remains incomplete.

## Current coherent authoring foundation — 2026-11-04

This candidate combines real normalUV34/native32 ownership (Scene35/material17),
repaired export normal-frame metadata and complete normal codec context, actual
palette31 controller coexistence, colour-only VRM1 layers5310 and bounded native
anatomical packing319. Main documentation history is preserved. No HDR package3
admission: its functional66e2 milestone has a real OpenEXR C++ OOM leak; owning
Core C codec work remains required and active.

Original44 fresh owning R/S app/core/render/support270-task builds pass, but
original selected27 each finish23Pass/4Fail; retain those negatives. Matched f7
three-TU repairs plus whole consumers repair the actual crash/orphan/context
failures. Original follow-up30 each finish28Pass/2fixtureFail; corrected actual
mesh-owner workflow then passes152 each R/S and strict Arc, and camera-corrected
palette83 each R/S.48 Khronos files0errors/30warnings/150infos;33 exact R/S artifact
pairs and17 exact R/S/Arc native/container triples. Cross-device PNGmax1; no
false byte-identical image claim. Mixed archive R all12,149 decoder/24,003encoder
prefixes+84Cancel pass; same S sweep remains live, not passed. Default-cache/C/
caller/IO/physical headset/compute scope remains separate.

Current319 port has real current-layout female/male public19, locks/Save/history,
linked poses, worker Cancel and independent export evidence; full registered
fixture integration and broader authoring/interop/device work remain. Next fresh
optimized ALL and selected owning SAN qualification must use this actual combined
source. A component pass does not qualify the whole candidate or complete the
original/additional goal. Controller drawers remain required after basic targets.

## Explicit portable normal model controls — 2026-11-04

Universal/native/XR controls now describe portable normal/tangent target authoring,
retained source and rest-space quality. Matched changed-TU R/S plus actual
normal/compact12+12, Wayland11 and actual-loader syntheticXR30 each pass. Final
compact rest label repair is screenshot-verified. No math/layout/schema change;
original different-model measurements and unchanged within-model4 bound remain.
Read PORTABLE-NORMAL-MODEL-UI.md and receipt. Full630 remains separate/live;
coherent integration, full production and later drawers remain incomplete.

## Native source pose basis and conversion contract — 2026-11-04

New authentic source-pose producer matches original native geometry/N/Mikk exactly across18 UV/skin/morph states,108corners eachR/S;44checks,161C++ allocation prefixes and16Cancel pass,2,157inputs exact. Read CANONICAL-NATIVE-POSE.md and receipt. Predating conversion contract explicitly authors a new portable target model, so prior9>4 different-model audit is not a within-model regression gate; measurements remain preserved. Actual same-model bound4 stays unchanged. Make authoring/model/rest-quality controls explicit next; no renderer/schema/main admission or whole RGB repair claim. Full630 f2 remains frozen; full goal and later drawers remain incomplete.

## Private original-source deformation audit — 2026-11-04

Actual raw legacy canonical versus converted native shading fails4/9 curved skin/morph states eachR/S, maximum9>unchanged4;9repeated unskinned rest controls remain0. Eight failed PNG pairs are R/S bit-exact,2,152 inputs each unchanged. Read CANONICAL-DEFORMED-SOURCE-AUDIT.md and receipt. This is separate from passed UV34 comparisons against pre-UV converted shading; root cause/native morph normals/pose-frame transport remains open. Keep main admission withheld and preserve frozen f2 fresh ALL/full630. Full goal and later drawers remain incomplete.

## Private actual converted-normal UV editing — 2026-11-04

Scene34/material16 now retains real root UV correspondence through Apply/Cancel/Undo/queued Save/restart, renderer/export, Clear and root-domain rebake. R/S each225 new views/workflow assertions,160 existing export,21kernel/11worker pass; actualArc226+161 and324KHR0errors/108exacttriples. Native normal/compact15each/profile and actual-loader syntheticXR20each pass. Real archive5,439decoder+8,959encoder C++ denial prefixes and24Cancel each pass; defaultcache/C/caller/IO separate. Original fresh224-task R/S builds0 but6/7runs/export8>4 negative preserved; complete matching-TU repair passes, no finalALL/full630/main claim. Read LAYERED-NORMAL-UV-NATIVE.md and receipt for actual artifact/observer negatives and remaining typed/key/corner/native32/device/composition work. Full goal and deferred controller drawers remain incomplete.

## Private normal-field UV safety and actual UI — 2026-11-04

Real silent UV loss is preserved as a negative; actual producer/adopter now refuse atomically and untouched UV Done is NoOp. R/S10 safety +62 native +10 normal/10 compact/11 Wayland/30 syntheticXR checks pass each. Every run ends with zero drift; later test-only changes are explicit and final UI inputs remain exact. SAN privateMesa maps verified. Read LAYERED-NORMAL-UV-SAFETY-UI.md and receipt. Genuine changed-UV normal retention remains required; no full regression/main/physicalHMD claim. Full goal and later drawers remain incomplete.

## Private layered normal runtime, persistence and exports — 2026-11-04

Actual worker Clear now has error0 instead of the preserved7/74, and partial
rebake including post-Clear agrees within1 under unchanged4. Fresh215-task
matching-layout app/core/render/support/XR R/S plus scoped bake-guard continuations
pass62 native checks each and63 strictArc; eight native triples are exact.
Scene33/material15 retains independent baked detail and durable attribute origin,
with actual Save/restart, original-source replay and explicit root31 upgrade.
Independent72-view glTF/PNG/skin/morph consumers eachR/S/Arc have image error0;
216 actual files have0 Khronos errors/108warnings/297infos and72exacttriples.
See LAYERED-NORMAL-NATIVE-CODEC.md and LAYERED-NORMAL-INDEPENDENT-EXPORT.md plus
receipts for exact fresh/component/fixture scopes and preserved negatives.
Configured624 is not a full-suite pass. Archive/caller faults, new UI/XR,
full typed/source/corner/UV/key/captured-frame adapters and coherent main/agent
integration remain; prepared Bake sources still require their real frame adapter.
This is private, not main admission, system/HMD action or full goal completion.
All unfinished original/additional requirements and later drawers remain required.


## Private owning canonical-normal conversion — 2026-11-04

Explicit universal-menu/XR conversion now retains the genuine historical source
through Scene31 replay, worker Cancel/Save/Undo/Redo, keys/Mirror and repeated UV
edits. Native191+independent images378 pass each Release/ownedSAN; Arc379 and
strict identity refusals pass. Public-factory411 persistent C++ allocation
prefixes/all35 cancellation polls pass each, with original kernel69/all32 also
retained. Actual FLTK normal/compact checks pass each profile.654 GLBs/VRMs have
zero Khronos errors, with all492warnings/920infos retained; cross-device PNGmax1
meets unchanged4, while the failed byte comparison stays recorded. Read
CANONICAL-NORMAL-OWNING.md and receipt for precise fresh-build/component scope.
This supersedes the kernel-only pending language below for this private branch;
fresh whole integration/Wayland/newXR-loader and broader adapters remain before
main admission. The complete original goal and later drawers remain unfinished.

## Combined authoring draft and qualified portable controls — 2026-11-04

Private e1ed525 portable-normal controls pass actual native normal/compact12+12,
nested Wayland11 and actual-loader syntheticXR30 each profile; final compact
quality label is screenshot-verified. Private c2f1705 dynamic VRM1 expressions
is sealed/pushed, including all15 actual writer files with0 Khronos errors;
five inherited raw controls retain20 errors. Anatomical GUI04e3268 is qualified;
full locked-weight continuation remains unsealed.

Combined44efeb7 now merges all those lanes and genuine native32/normal34 archive
ownership in Scene35/material17. Owning Release/sanitizer whole application/core/
render/support builds plus27 selected registered consumers are running, not
passed. Its new mixed scene/export/history test is not yet qualified. Frozen f2
full630 remains separately live (61 passed at the latest observation). See
PRIVATE-AUTHORING-PROGRESS.md. No new main runtime/device/install/session claim;
full production and deferred controller drawers remain unfinished.

## Current private authoring work — 2026-11-04

Read [PRIVATE-AUTHORING-PROGRESS.md](PRIVATE-AUTHORING-PROGRESS.md) for pushed normalUV34, native32 paint/export, anatomical linked-pose and VRM1 milestones. No new runtime code is admitted here. The measured9>4 legacy/portable pose difference compares deliberately different declared models; the predating conversion contract permits that transition. The actual within-model image bound4 stays unchanged. Controls are being clarified. Authentic source-pose directions now match exactly in scoped R/S tests. Fresh private f2 ALL1,243 tasks passes; full630 remains running, not passed. Every unfinished full-goal row and later controller drawers remains required.

## Coherent recipe regression and final fixture repairs — 2026-11-04

The original complete615 Release run finishes613Pass/2Fail. Complete test-only
repairs now pass eight affected commands each Release/ownedSAN, including73
post-UV graphical and10 zero-morph checks per profile. The fresh coherent app
passes actual native normal/compact and nested DomeD Wayland recipe controls;
168 emitted files have zero Khronos errors, with all messages retained. Read
COHERENT-RECIPE-FINAL-FIXTURES.md and its receipt for exact scopes and preserved
failures. This is composed follow-up evidence, not a green original615 or full
sanitizer invocation. Scene31 conversion/agent work and the full production goal
remain separate and incomplete; controller drawers remain required after basics.

## Private explicit canonical-normal conversion kernel — 2026-11-04

A detached native source-retaining conversion now passes210 Release/210 ownedSAN
checks over16 flat/curved/skin/morph/protected/fractional-coverage models. Each
profile checks10,400 independent interior centers and417,312 bilinear/boundary
samples (max0.0111073<unchanged0.02). All32 image/frame pairs are bit-exact;
69persistent C++ allocation prefixes and all32 cancellation polls pass each.
The original center-only0.0705364 boundary failure and harness negatives remain.
Read CANONICAL-NORMAL-CONVERSION.md and receipt. This is not in the default build
and does not create persisted authority or enable worker/UI/export conversion.
The original curved native morph13>4 remains; an explicit replayable owning
format, actual native transactions/history/Save/shared controls and independent
export images are next. No guard/schema/default/frontend/system/HMD/session
change; every unfinished original/additional row and later drawers remains.




## Private bake-recipe regression follow-up — 2026-11-04

The preserved original612 run is578Passed/31Failed/1Timeout/2dependencyNotRun.
Actual Scene30 recipe plus independently encoded older-capability fixtures now
pass4+8 native commands eachR/S, three loader/client commands Release and two
loader commands SAN; last16 Release and both Mirror writer/renderer pairs eachR/S
also pass. Independent252 emittedGLBs have0 Khronos errors with retained271warnings/
148infos; five original input controls and two exact cancellation sentinels are
separate. Fresh1212-task optimized ALL passes; test-only46-task continuation
preserves all12 application/archive hashes. Full615 Release and last16 sanitizer
are still running; neither is declared passed. Read BAKE-RECIPE-REGRESSION-FOLLOWUP.md
and receipt for original negatives, sampler-cache controls and exact scope.
No main recipe admission or system/headset/session changes. Every unfinished
original/additional requirement and later controller drawers remains required.


## Private coherent saved-recipe and authored-normal candidate — 2026-11-04

This unqualified union preserves published809 authored-normal/zero-morph fixes,
qualified176 Scene30 recipes and actual recipe-aware workflow/XR fixture repairs.
It excludes tangent/HDR/weights/V1 WIP. Fresh optimized own ALL build is next;
no new whole-build/full615/physical-device/main-admission claim is made. Original
frozen176 full612 regression remains distinct and its failures are preserved.
Every unfinished full-goal requirement and later controller tray phase remains.

## Preserve authored split normals through skinning — 2026-11-04

Ordinary native skinning now transports authored normals with the existing Dome
weighted joint inverse-transpose convention instead of rebuilding triangle
normals. Nine native commands eachR/S include77 independent/rigBake checks;
PBR127+preparedShape51 each also pass. Actual worker GLB images max0 across
Release/SAN/Arc; old core fails59>unchanged4. Eighteen GLBs0KHRerrors/18warnings,
12 exact profile/device pairs; current-layout application relinks pass. Read
AUTHORED-SKIN-NORMALS.md and receipt for complete changed-TU scope. No freshwhole
build/full612/newUI/HMD/compute claim. Active curved native morph export remains
a real separate gap; all unfinished original/additional requirements remain.

## Preserve authored rest shading at zero morph weights — 2026-11-04

The native evaluator now retains exact artist normals with zero/signed-zero
weights instead of recomputing them and falsely refusing a legitimate rest Bake.
Eight Release/eight owned sanitizer native commands pass, including actual
Bake/Undo/Redo/Save/editable-GLB recovery; strengthened signed-zero persistence
passes separately. Eleven output pairs are exact; six GLBs have zero Khronos
errors and six retained warnings. Read ZERO-MORPH-REST.md and its receipt for
complete changed-TU scope, old-core negatives and compiler-fixture corrections.
No header/schema/default frontend changes, fresh whole-build/full610/device
claim, system/headset/session action. General normal-map portability and all
unfinished original/additional requirements, including later trays, remain.
## Private saved bake recipes — 2026-11-04

Last-successful target recipes now persist exact source/cage provenance and all
projection/preparation settings through Scene30/history7, deletion/group deletion,
append/subsets and native packages. Existing desktop/XR draft Recall preserves
Cancel/Done/history and never implicitly Bakes. Matched owning R/S each pass39
native recipe checks, nine selected consumers,161 new persistent allocation
prefixes, normal/compact/wide46 GUI, Wayland9 and actual-loader44 checks. Shared
zero-capable distance controls preserve0..100000mm, and unit conversion fixes
the genuine maximum-bound float rounding refusal without changing kernel limits. Existing
caller127 and source-confirm47 prefixes remain. Read BAKE-RECIPES.md and its
receipt for original failures, own fresh-parent/completed-TU build scope and four
retained Khronos tangent warnings. This is not fresh ALL/full612, main admission,
physical headset, GPU baking or full production completion. Broader bake recipes,
resource/consumer/device work and deferred drawers remain required.
## Private wider VRM1 shade targets — 2026-11-05

Runtime86ea09e follows196 with actual target>1 and simultaneous shade deltas,
coefficient-aware continuous reconstruction, bounded compensation/padding and
complete prospective work forecast. No public/schema/UI change; all3 directTUs
and whole focused consumers rebuilt on matching196 support. R165.909s/S817.662s
all0/1880exact: workers49+49, independent515/108pairs max1 at unchanged4, NEW
full1874 (964persistent+903Cancel+7controls), legacy8/5/5 and coupled18. Strict
PCI03 Arc517/108pairs0 plusactualsoftware1,9.351s/1894exact; lease released.
90official instances0errors/KHR0errors47warnings173infos36hints;216PNG+20native/
container/control R/S pairs exact;29oldwriter files/profile byte-identical.
Configure656/5new is registration only. Initial-factor/MASK/BLEND/other owning
roles/root composition/external/fullVRM remain open; SAME original64560 unfinished.
Read VRM1-WIDE-SHADE-EXPRESSIONS.md/JSON; counterad0 and draft negatives retained.

## Private invariant-role VRM1 UV targets — 2026-11-05

Runtime7e5f869 supports differing/zero targets only when actual upper roles are
proved invariant from shared paint shade, all future coefficients, absent
images or complete active-RGB image scans. Original lower sampling/targets stay
exact; genuinely coupled/hidden-future roles still refuse. R/S five realworker
cases, three coupled18-check failures with exact Save/history,324 independent
pairs each max1 at unchanged4,940persistent/907Cancel (1853) and oldshared smoke
pass. StrictPCI03 Arc1531/324pairs +actualsoftware refusal closed; lease released.
Twenty writers:180official instances/KHR0errors128warnings336infos.648PNG+65native/
container/control pairs exact;29current old-domain files/profile byte-identical
ccc. Three complete directTUs/private product on matchingccc support, public/
layout/schema/UI/freshapp/main unchanged. Configure651/14new is registrationonly.
Full MASK/BLEND/widercoefficients/remainingroles/derived/native/physical/external
consumer/currentrootunion and fullgoal remain open. SAME longSAN64560 remains
unfinished. Read VRM1-INVARIANT-UV-EXPRESSIONS.md/JSON.

## Private shared base/shade VRM1 expressions — 2026-11-04

Runtime f8f295e adds genuine shared-role independent colour paint using one
actual image and exact native shade-factor/target division, including zero
native-factor fallback. R/S worker48, newfactory1567 (all912persistent/all647
Cancel), independent115/36pairs max1 at unchanged4 and legacy81/762/22 pass.
StrictArc116/36pairs plus actual software-refusal closed; lease released.
Current old colour/UV outputs remain byte-identical to5310. Twelve actualwriter
containers:108officialinstances and KHR0errors/48warnings/208infos;216PNG+29native/
container profile pairs exact. Three complete directTUs/private-layer struct on
matching5310support only; public/layout/schema/UI/freshapp/main unchanged.
Configure637 is registration only. Original selector failures remain preserved;
current unit quotient limits are staged, not a general VRM targetValue bound.
MASK/BLEND/differingzeroUV/remainingrole/derived/native/physical/currentrootunion
and all full-goal work stay open. SAME long SAN64560 remains unfinished.
Read VRM1-SHARED-SHADE-EXPRESSIONS.md/JSON.

## Private colour-only VRM1 paint expressions — 2026-11-04

Runtime fa4f1fd extends the genuine independent-paint adapter to base-colour
expressions without UV binds; original source factors/roles remain separate and
no UV expression is invented. R/S actual worker44 per colour/UV case, full
886/908 persistent factory prefixes and all647 Cancel each, render112/36pairs
per case max1 at unchanged4, legacy81/762/22 pass. Strict PCI03 Arc226/72pairs
and actual llvmpipe refusal closed, lease released. Eight writer containers:
72 official instances and Khronos0errors/32warnings/144infos; 144PNG+19native/
container profile pairs exact. Two complete runtime TUs on matching copied c2/8f
owned support only, no public/layout/schema/UI/fresh-app/main claim. Configure634
is registration only. Original same long SAN64560 remains unfinished; remaining
role/prepared/native/physical/plainPBR/external-consumer/full-integration work and
all goal rows stay required. Read VRM1-COLOUR-EXPRESSION-LAYERS.md/JSON.

## Private VRM1 dynamic paint layers — 2026-11-04

Runtime8fce073 adds actual expression-preserving independent colour paint for the
bounded opaque/common-UV-target MToon1 domain. Current R/S worker44 includes all
256/512/1024 policies, one real paint Undo/Redo, running+queued Cancel, ordered
Save, Open/retry/second cycle; independently parsed renderer112 covers36 pairs
at unchanged4, max1. All905 factory allocation prefixes/all647 Cancel and three
unrepresentable-target controls pass each; current legacy81/762/22 also pass.
StrictArc113/36pairs +actualsoftware-refusal closed; lease released. Component
six-complete-TU scope only, public95 headers unchanged; configure631 is not a
freshapp/fullsuite/main claim. All154 official schema instances pass; all15 actual
writer containers have0KHRerrors (114warnings/248infos). Combined20 validation
retains20errors exclusively in five inherited raw empty-child-array fixtures.
Exact R/S20 container and72 PNG pairs match. Read VRM1-DYNAMIC-PAINT-LAYERS.md/JSON
for scope, preserved negatives and guarded MASK/shared-shade/normal/physical/
prepared/plainPBR/other-target work. Original unoptimized SAN64560 remains
live/unfinished; all full-goal requirements and coherent main admission remain.

## Private source skin world precision — 2026-11-04

Code 28f27b3 closes the preserved source-eye 7>4 case: actual source-backed native
worker and untouched independent original-input consumer give 24 pairs max1 at
unchanged 4, exact original camera/samplers/materials. No native-position
substitution in the positive. Authenticated model/instance/placement/joint/rest/
IBM authority drives shared mesh/native-paint/pick positions; no public layout,
Scene schema or generic matrix-authority change. Current R/S rendering 103,
ordinary 944, ancestry 529 and full 2,208-prefix/908-Cancel (5,360 checks) pass; actual both 19-part
CC0 bases 24/profile and seven affected regressions each pass. Strict Arc104 plus
actual software-refusal closed; lease released. Source validation uses bounded
local ancestry bits and prospective whole-source metadata scratch accounting;
legacy 33,152→256 validation allocations and real 6,000-node low-budget refusal
are independently controlled. Component-only complete three-TU +matched 6a support;
configure628 is not an all-suite/freshapp/main/Scene31/32/33 claim. Original
unoptimized 66,187-prefix Release133316 passed; SAME SAN64560 remains live and
unfinished, not relabelled. Read VRM1-SOURCE-SKIN-PRECISION.md/JSON. Dynamic
expression-preserving painted export and remaining prepared/normal/plainPBR/
absolute adapters, full semantic union and every other goal row stay required.


## Private native VRM1 expression preview — 2026-11-04

Codeff13b33 adds immutable source-backed preview with actual universal-menu
normal/compact controls and shared controller page29. Explicit static Apply uses
one ordered native operation; Cancel/lateCancel/focus and source/history/save
ownership are qualified. Current R/S native81, actual cached/fresh palette15,
GUI22 eachnormal/compact, loader22/profile,1,161 persistent caller admission
prefixes/profile and finalregistered7/profile pass; strictA77022 and real
software-refusal are closed. No source-default rewrite: only expression-bound
morphs reset; unbound.3/.6 stayexact. New EditorState/MeshJob view pointers require
coherent ABI consumers; no Scene schema change. Fresh own234-task profiles plus
exact complete-TU continuations are scoped in VRM1-EXPRESSION-PREVIEW.md/JSON.
Configuration624 is not an all-suite result. Exact-camera sourcePBR eye7>4 stays
an unresolved pre-existing counterexample, not a consumer-only/pass relabel.
Private only; current-main/Scene31/native-float semantic union, prepared/normal/
plainPBR/absolute authoring and expression-preserving painted export remain
required. All other unfinished goal rows remain active.

## Private static V1 CorePBR view checkpoint — 2026-11-04

Actual Source4 original background/alpha follows static V1 color/UV bindings,
without tinting/moving paint or scaling absolute physical contribution. Qualified
component R/S eight-command scopes,97 PBR checks/twelve max1 pairs and strict
A77099 are recorded in VRM1-PBR-EXPRESSION-BACKGROUND.md. The old74 pixel and
46/72 visibility negatives stay explicit. No new schema/layout/UI/main claim;
interactive state, normal/prepared/derived/plainPBR authoring, real native-float
union and expression-preserving painted export remain open, along with all other
unfinished requirements. Static baking never replaces the full VRM objective.


## Private authored-view static VRM1 expression graphics — 2026-11-04

Test-only662descendant now qualifies Source4 realpaint +static color/UV/morph
parameters against an original-input independent GL consumer. Valid-inputR7+94,
S7+94,strictA77094 and actualregistered2/profile pass; all27viewpairs max1 at
unchanged4, native restarts0, no-eye reuploads,54R/SpNGs+11native/inputfiles exact.
ValidinputKHR0errors/5warnings andsixofficialinstances0; oldinvalid-input and
CPU-prematrix33controls stay separate. No runtime/layout/frontend/main/full617
claim. Interactive/PBR-background/normal/prepared/absolute-emission and dynamic
painted-export adapters remain required. Read VRM1-STATIC-EXPRESSION-RENDERING.md
and its exact receipt; all other unfinished goal requirements remain active.


## Private static VRM1 expression authoring — 2026-11-04

A3 descendant now qualifies pure version-aware weights/binary/override evaluation
and genuine typed/Source4 static authoring through the existing native worker.
R/S each81checks +57persistent allocations/all18parameter Cancel boundaries,
five affected consumers/profile,44actual pinned third-party color/UV checks and
12official input-schema instances pass. Paint/source/normal/rig/shape owners,
oneUndo, orderedSave, lateCancel/priorfile/retry and sixprofilepairs stayexact.
No layout/schema/frontend/GPU/full615 claim. Interactive preview, normal/prepared/
plainPBR/absolute-emission adapters and dynamic painted expression export remain
required; no guard lifted or original goal narrowed. Read VRM1-STATIC-EXPRESSIONS.md
and its exact receipt.


## Private editable VRM1 FLTK / shared Files controls — 2026-11-04

The sealed5f worker now has actual existing-dialog/native-menu and page28
exposure with explicit selected-avatar/approximate-portable policy. No new
fields/pages/schema. FinalR/S each38 FLTKnormal+compact,53 actualsoftwareloader
checks,15 ordinaryGLBGUI and69 unchangednativecontrollerchecks pass; source,
Cancel/orderedSave/recovery and23R/Spairs stayexact.28 emittedfiles have0KHRerrors;
12V1outputs pass96officialinstances. Read VRM1-EDITABLE-UI.md/receipt for matching
component scope, old missedSave/staging negatives and privateMesa qualification.
Not main/full613/HMD admission; every unfinished VRM1/full-goal row remains.


## Private typed painted VRM1 package — 2026-11-04

The isolated a2e-based Scene-owner compiler and explicit Avatar FileJob route now
pass762 native data/worker +22 independent image checks eachRelease/SAN, strict
A77022/threeimages, legacyV1 consumers3/profile, exact native recovery and
running+queued Cancel. Portable max1<=4/native pixels0;25 emitted containers have
0KHRerrors and236 official schema instances pass including original controls.
This is a matched component milestone, not main/full application/UI admission.
Animated material expressions, typedHDR, remaining physics/REST/all-role/external
coverage stay required. Read VRM1-PAINTED-AUTHORING.md and its exact receipt.


## Qualified FBX generated-normal current-layout continuation — 2026-11-04

On published coherentcage2f6, sealedCFBX imported-morph normal generation now
passes1158 independent checks andfive existingFBX consumers eachR/S, actual
chooser68assertions,20KHR0errors/0warnings and10R/SexactGLB pairs. Onecomplete
productTU andwholeconsumerTUs are rebuilt/relinked against exactcurrent-layout
ownedCage support; no newheader/schema andno609/fullvendor/device claim. Read
FBX-CURRENT-CAGE-INTEGRATION.md andreceipt. All unfinished original/additional
goal requirements remain; Scene30recipes/HDR/weights/paintedV1WIP stay separate.


## Private generated FBX morph normals — 2026-11-04

Explicit Generate flat/smooth now imports genuine morph-bearing FBX files through
the existing options and native worker, preserving original data and a distinct
conversion receipt. Exact matching-component Release/SAN each pass1158 endpoint/
owning checks and four original FBX commands, including75 unit/axis rows. Real
FLTK chooser17 checks per mode/profile,20 Khronos files with0 errors/0 warnings,
and10 byte-identical profile pairs pass. Read FBX-MORPH-GENERATED-NORMALS.md and
its receipt for the retained old rejection, test-only mesh/node oracle failure,
resource guards and exact source scopes. No public layout/native schema changes;
this private milestone awaits coherent main admission. Every unfinished original
and additional requirement remains active, including controller drawers after
basic targets. No system, headset or active-session action occurred.



## Qualified coherent editable-cage milestone — 2026-11-04

Fresh new-layout application/core/render/support builds and all608 Release
commands pass; owned assertedSAN27/27 includes the full139 combined workflow.
Actual native normal/compact/Wayland66R+66SAN, patched-softwareSAN XR42 and strict
PCI03A770 GL/controller42 pass; all recorded sources/artifacts remain exact.
Four actual UI GLBs have zero Khronos errors/warnings and native R/S files are
bit-exact. Read COHERENT-CAGE-INTEGRATION.md and its receipt for precise scopes,
setup negatives and stockMesa112B limitation. This supersedes historical pending
coherent-cage language below. Geometry persists; durable recipes remain required.
No FBX/recipe/HDR/weights/V1 WIP or system/HMD/session changes are included.
Every unfinished original/additional requirement and deferred drawer phase remains.


## Private editable bake cages — 2026-11-04

The existing native desktop/XR baker now supports an explicitly selected editable
mesh cage, with exact topology/corner mapping, displayed deformation/full affine
placement, hidden/locked source retention, outward bounds, Cancel and one Undo.
Source / cage is a shared two-row panel; no menu page or prior action is removed.
Fresh owned parent Release/SAN app/core/support/render/UI builds pass9 selected
commands each; final complete Document/palette TUs and consumers are qualified
separately on that same new-layout closure, followed by the complete bake TU
for retained polygon-corner mapping. Final R/S includes32 cage checks,29 real
polygon Move/Apply/Save/rollback checks,
49 real confirmation faults and127 actual Bake caller faults each, real loader
XR21 each, native normal/compact28 each and native Wayland8 Release; these final
application gates also pass using an actual polygon-applied cage. The initial
packed-corner rejection is retained alongside the fixed adapter proof. Read
BAKE-CAGES.md and validation/BAKE-CAGES.json for scoped proof/negatives. C++
layouts change; native archive formats do not. Full coherent ABI integration,
production/device/GPU baking and every other unfinished full-goal row remain.
No system install, headset launch or active-session restart occurred.


## Qualified coherent Source4/Mirror milestone — 2026-11-04

Fresh own optimized application/core/render/support builds; the complete602
run records601Pass/1Fail, followed by the real corrected source-uv68R/S and
registered1/1. Final ALL followup is0, with unchanged application/archive hashes.
Complete owned Source4 sanitizer51+139 and separate strictA770 key images45
pass. Read COHERENT-SOURCE4-MIRROR-INTEGRATION.md and its exact receipt. This
current status supersedes pending language in the historical checkpoints below;
original failed runs remain preserved. Cage/newABI and paintedV1 WIP stay separate.
All unfinished original/additional requirements and deferred drawers remain active.


## Original source UV editing admission regression — 2026-11-04

The preserved coherent602 run has601Pass/1Fail. Its sole zero-area source stroke
no-op expectation is corrected with exact refusal and actual source→strict atlas
preparation, changed paint, UndoRedo and native Save/restart. Full changed test
passes68 Release/68 ownedSAN, all19+19 real avatar tails retained; native files
byte-identical. No runtime/guard/limit change. See SOURCE-UV-EDITABLE-ADMISSION.md;
this is composed targeted coverage, not a relabeled green602 invocation.


## Fresh coherent application build — 2026-11-04

Own source916 builds all1,189 optimized tasks/application/core/render/support and
601 registered consumers with1,758 inputs exact. This is build evidence, not a
601-test pass. Current test-only graphics/workflow leaves need followup to602;
full139 SAN repeat remains pending after a preserved observer failure. Read
COHERENT-APPLICATION-BUILD.md and its receipt. No new cage ABI/main/physical-
headset admission is implied; all unfinished goal requirements remain required.


## Private XR Files policy fixture — 2026-11-04

The complete actual synthetic-loader suite passes152 checks after the test
selects the real Export policy with release/re-arm and valid tracking/focus.
Only the fake-runtime TU changes; coherent product bytes are unchanged. Native
Save and GLB export complete; the emitted GLB has zero Khronos errors/warnings.
Read XR-FILES-POLICY.md and its exact scoped receipt. This is not full coherent,
sanitizer/device/main admission; the two Source4 downstream workflow migrations
and every unfinished original/additional requirement remain active.
## Private Source4 UV2 key export images — 2026-11-04

Actual native geometric Replace/queuedSave/restart/UndoRedo/Restore and nine
mixed-pose/morph independent GLB images pass45 checks each Release, owned SAN
and strict PCI03 A770. All image errors0, wrong-UV92 and real-key255 sensitivity;
27 native GLBs have zero Khronos errors and all11 R/S/Arc file triples are exact.
This is a new test-TU consumer over matched owned archives, with pristine paint
contributions, not a new whole app/VRM/painted-export/main claim. Read
SOURCE4-KEY-EXPORT-PIXELS.md and its receipt. Broader coherent qualification and
every unfinished original/additional goal row remain required.
## Qualified private Source4 key/workflow checkpoint — 2026-11-04

Two test-only native consumers now authenticate separate writable/original UV2
sampling owners and pass51+139 Release checks, complete23part REST/key/paint/Save/
Cancel/restart and44,484 independent GLB corners/pixels0. Complete ownedSAN51+139 and focused actual lateCancel5 pass, with the original
120s test-gate failure preserved. No runtime/guard/resource change.
Read SOURCE4-KEY-WORKFLOW.md and receipt; full coherent/main admission and all
unfinished original/additional requirements remain required.


## Private coherent application qualification candidate — 2026-11-04

This private union composes current public Restore/IO/final27 SDK with qualified
source-aware Bake/cut, geometry Mirror, extra-UV, native-cycle/graphics and
Source4 import/V1 test contracts. The fresh optimized ALL build at34b completed
through an audited same-source continuation after one wrapper143 interruption;
its final continuation returned0 with1,730inputs exact. Followup35da has all518
product/header/asset/third-party files byte-identical; only tests/docs/CMake
metadata follow. Actual coherent XR/menu/consumer regressions are next, not yet
qualification or main admission. Original589 ended537pass/50fail/2dependency-
NotRun and remains recorded, rather than relabeled as a new full-suite pass.
All original/additional unfinished requirements and deferred drawers remain.

The import fault sweeps explicitly deny C++operator new. They do not establish
cgltf malloc/custom-allocator-null partial-parse cleanup; that separate genuine
robustness audit remains required. Ordinary V1 cgltf validation is not that proof.
## Private XR Mirror hardware follow-up — 2026-11-04

Exact private Mirror runtime now passes40 actual-loader1024px stereo workflow
checks on explicit Intel Arc A770; forced software correctly refuses the
hardware gate. CPU compute is unchanged. The unchanged sanitizer Mirror app
also passes all five cases40checks with the staged optional Mesa patch8878;
stock-stack112B remains recorded. No HMD/system installation/main admission
is implied. Read XR-MIRROR-CONTROLS.md and validation/XR-MIRROR-HARDWARE.json.


## Private XR shapekey Mirror controls — 2026-11-04

XR Mirror now exposes method, local-X plane and tolerance through the shared
joystick/ray panel, with explicit Apply and exact Cancel/focus/source leases.
Private native Release/SAN59+48 persistent-fault checks each, six legacy commands
each and actual loader/software stereo40 checks at320px and1024px pass. The
standalone SAN XR Mesa112-byte report remains unresolved; these checks do not
qualify a physical headset, complete suite or main admission. Read
[XR-MIRROR-CONTROLS.md](XR-MIRROR-CONTROLS.md) and its receipt for exact component
scope and preserved failures. Every unfinished original/additional requirement,
including controller drawers after basic targets, remains required.
## Optional Mesa standalone-XR allocator fix — 2026-11-04

The installed standalone software-XR112-byte report is traced to Mesa26.2.5
rtasm pool ownership. A separate dependency source patch and native reproducer
now pass241 allocator checks plus2000 concurrent cycles each Release/SAN, and
all five actual loader/software stereo Mirror cases40checks under the unchanged
private sanitizer app. Exact matching unpatched driver reproduces the leak;
no suppression or system installation occurred. Public app/core/API/formats
are unchanged. Read [MESA-XR-RTASM-LIFETIME.md](MESA-XR-RTASM-LIFETIME.md) and its
receipt for source pinning, component scope and original failures. The installed
stack remains unchanged; all unfinished full-goal requirements remain required.


## Complete originally unskinned source Restore — 2026-11-04

The public9987 continuation now restores the complete genuine first source when
its original mesh had no skeleton, preserving paint/material/shapes/masks and
original rig absence. No public layout/schema/private-authoring runtime is added.
Ten affected native commands pass each Release/SAN, including37 complete native/
controller checks and134 persistent fault prefixes each; actual normal/compact
FLTK62 and nativeWayland18 assertions pass on current27/POLL SDK. These are
scoped matching-component/application gates, not a fresh whole build/full suite
or physical-headset qualification. Read PUBLIC-UNSKINNED-RESTORE.md and its receipt.
All unfinished full-goal requirements and post-basic controller drawers remain
active; no installation/session action occurred.


## Private native vertex-position Mirror milestone — 2026-11-04

Private runtimeaf79fdf and GUI endpoint e6cf4c3 restore ordinary vertex Mirror
without weakening exact/relative authored-frame modes. All13 matching Release
and owned-sanitizer workflows pass; actual FLTK normal+640/font32 default Mirror,
Cancel/UndoRedo/clean exit pass9 assertions per layout/profile. Native first-source
Restore and independent named checkpoints retain their original semantics.
Read VERTEX-MIRROR-WORKFLOWS.md and its receipt for component scope, preserved
failures and genuine independent-seam fixture migration. This is not main/latest27
SDK/full-regression/physical-device admission. The original frozen589 regression
has537Passed/50Failed/2dependencyNotRun, with2177source and451artifact hashes exact.
All unfinished original/additional requirements and post-basic drawers remain
active; no installation or physical session changed.

## Private Source4 import regression contract — 2026-11-04

The four actual native import suites now authenticate independent writable and
original sampling owners instead of expecting their old flattening representation.
No runtime/API/schema/asset change: Release 8 passes; owned sanitizer 6 CTest plus
2 unchanged-binary complete fault sweeps pass, each 10,771 persistent + 128 cancel.
Original 1,500s sanitizer CTest timeouts remain recorded; actual completion 2433s
justifies only a conditional 5,400s instrumented test observer. All 38 emitted
R/S pairs are byte-identical/Khronos 0 errors; native Save/history and strict source
negatives remain. Read SOURCE4-IMPORT-CONTRACT.md and its receipt for exact
scopes. This is not coherent application/UI/device/full 594/main qualification;
all original/additional unfinished production requirements remain required.

## Private VRM1 Source4 export regression — 2026-11-04

The existing source-version consumer now proves authenticated pristine Source4
export through the actual native worker, ordered Save/restart/history and original
UV/reference transport. Matched Release/sanitizer each pass 5,232 checks plus
unchanged worker 14/replay 16; five output pairs are byte-identical, Khronos has
zero errors and 36 official schema instances pass. Runtime/API/schema/guards are
unchanged. Read VRM1-SOURCE4-EXPORT-CONTRACT.md and receipt for original rejection-
predicate failure, strict real-paint negatives and component-only scope. Painted
V1, wider physics/assets, coherent app/device and allocator-null cleanup remain
required; no complete production/main/physical-device claim is made.

## Private source-aware mesh bake and cut milestone — 2026-11-04

Private14cc064 records runtime3fe61f7 and corrected fixtures16afb67, extending
qualified atlas8de with native mesh baking of explicit empty source bundles,
genuine sparse Source4 paint, per-role source coordinates and strict paint-owner
cut authentication. Release, owned sanitizer and actual Arc each pass85 new
graphical checks/24 exports; all72 files have zero Khronos errors and24 triples
are byte-identical. Existing Release authoring workflows and corrected legacy/
boundary fixtures pass in their explicit component scope. The wider
sanitizer cohort has closed7/9 with its two corrected fixture results recorded
separately; ten workflows/profile are qualified by composed evidence. Relinked
application Release synthetic-XR21 passes; sanitizer standalone XR retains the
unresolved Mesa112-byte report. This is not main admission, final27/poll SDK
application integration, a full589/590 regression or physical-device proof.
The full858 packed plus4397 precommit failure prefixes now pass in Release
and owned sanitizers (185.29s/1658.91s,2227 inputs exact/profile); all own finite
source-bake proof handles have closed.
Read SOURCE-AWARE-MESH-BAKE.md and validation/SOURCE-AWARE-MESH-BAKE.json.
The complete original objective and every unfinished additional row remain
active; no installation or physical session changed.

## Private painted native-project GLB producer — 2026-11-03

The native Scene-owned producer/Document worker and Cancel-default FLTK export
policy now pass131R/SAN/Arc,35selected regressions perCPU profile and15 actual
normal-layout native GUI checks perprofile. All78 emitted outputs have0Khronos
errors/warnings with exact cross-profile bytes. Read PAINTED-NATIVE-AUTHORING.md
for the finite-view minification limitation, matching-component build boundary,
retained failed input diagnostics and unresolved compact native chooser viewport.
XR policy and generic painted physical/HDR production remain separate required
work. This private scope is not main admission or full-goal completion; no system
or physical session changed. Every unfinished original/additional row remains.


## Qualified canonical bitmap SDK continuation — 2026-11-03

Private runtime592bc76 now has fresh native app/core/support/render and selected
consumer builds on canonical DomeD53b0fca,35 registered Release+35 sanitizer
passes and actual native package Open/Save/Close8+8 passes. The old bitmap SDK
is explicitly rejected. See [NATIVE-PACKAGE-SDK.md](NATIVE-PACKAGE-SDK.md) for
exact build/runtime scopes, uninstrumented external SDK boundary and retained
negative controls. This is not a full-suite/device or later painted-producer/
append qualification; every unfinished original and additional requirement stays
required. No system installation or session changed.


## Private original-coordinate/MToon paint integration — 2026-11-03

Private f040845/d1606ca preserves original logical UVs independently of writable
paint and supports actual typed MToon GPU overlays, alpha picking and physical
emission. Fresh coherent CPU/owned-sanitizer apps and shader continuations pass;
selected CTest18/18 each, actual FLTK13normal+13compact and separately scoped
strict A770141+44+21+72 pass. Read SOURCE-PAINT-LOGICAL-UV-INTEGRATION.md and its
receipt. Public main remains0b5ada0. Native source-aware import/adoption,
untextured/MatCap-only and MToon-only UV1 capture, repeated compound authoring,
standard export, HDR UI/interchange and all other unfinished requirements remain
required. The full goal stays active/incomplete, including later controller
drawers. No system installation, physical HMD or active session change occurred.


## Private original-source PBR/native paint integration — 2026-11-03

The isolated Source28/physical27 integration now has live sparse GPU PBR preview,
point-alpha picking, actual native worker/queued Save/history/Cancel/restart and
exact authenticated render-vertex packing. R16/SAN16 pass; SurfaceRenderer44,
native19 and72sampler/289checks also pass on strict actual A770, with paired
max1 and samplermax0. Packed metadata shares canonical contribution owners,
reusing all five GPU planes. Read SOURCE-PAINT-OVERLAY.md and its JSON receipt.
This private subset does not admit typed/original-UV MToon, new native import,
standard export or complete production. Later06816fe planner/empty/retention/
float-sourcepack changes still need semantic union. Every unfinished original
and additional requirement stays required; no system/session/HMD changed.


## Private independent-source paint data checkpoint — 2026-11-03

The isolated source-paint-owning continuation now owns real pristine original
sampling beside an independent writable grid through conditional Paint4/Scene28.
Owning26/Scene74/resource24 pass in Release and owned sanitizer profiles; twelve
selected runs each pass after preserved test-harness corrections. All643 actual
persistent allocation boundaries and nine cancellation points pass per profile.
The actual public app rejects eight new-format files; all outputs are byte-exact
between profiles. A real2048 producer/reader memory-budget mismatch and retained
source storage omission are fixed. Read SOURCE-PAINT-OWNERSHIP.md and its receipt.
This is data-layer evidence, not live paint preview, native import/UI, GPU/export
or whole-app admission. The shared GPU overlay integration and every unfinished
original/additional requirement remain required; no system/session changed.


## Private original-sampling transport prototype — 2026-11-03

Exact source image coordinates/samplers now transport independently of a new UV0
atlas. Release/SAN47,781 kernel checks and72 native GL cases each pass; actual
A77072 also has maximum image difference0. Actual72 GLBs are byte-identical across
profiles and validate with0errors/72unfilteredwarnings. This remains a private
kernel/graphics prototype: live paint, owning Scene/history/persistence and the
import/UV adapter are unfinished. See SOURCE-SAMPLING-TRANSPORT.md; existing
atlas workflow failures are not relabeled fixed. The full goal remains active.


## Private source-capture storage follow-up — 2026-11-03

Read-only original-coordinate captures no longer allocate dense writable grids.
Release/SAN each pass139 allocation/storage checks and six affected consumers,
including actual native import/history/Save and both CC0 bases. See
SOURCE-CAPTURE-STORAGE.md for exact matching-archive scopes. This branch remains
private; its original atlas render discrepancy and all full-goal requirements
remain open. No system or physical session changed.


## Private initial source-UV capture checkpoint

This branch additionally contains `128b0f7` original outside-tile textured UV0
capture plus published-main metadata merge `173ee52`. Final CPU10/10, actual
native UI13, owned-sanitizer123 controls and real Twist13-part CPU/SAN source/
atlas import/restart/export pass. Read INITIAL-SOURCE-UV-CAPTURE.md and its receipt.
A real original-to-atlas MASK/morph render error exceeds the fixed mean bound
at512 and1024; broader atlas fidelity is unqualified and this branch is not
admitted to main. Untextured capture, inactive grid memory and all unfinished
original/additional requirements remain active. No system/session changed.

## Portable atomic save and final canonical picker SDK — 2026-11-04

Published main1fc20c4 carries c13909f atomic-output resource
ordering plus canonical27/poll SDK guards and provenance. It adds no private
Source4/HDR/weights/schema runtime. Matching immutable8d app/core/support is
relinked with165 byte-identical SDK headers; normal+640/font32 native export
workflows pass8 each in Release/SAN, and native Wayland passes9 each. Exact
SDK-unlinked parent core20 proofs per profile are retained after binary/fixture/
dependency audit, not rerun or relabeled. Read ATOMIC-SAVE-SDK-INTEGRATION.md and
its receipt for source scopes, old missing-fixture/preload/readiness negatives
and actual clean-exit gates. The remote fast-forward from0b5ada0 is verified. The full goal and
every unfinished original/additional requirement remain active; no system or
physical session changed.


## Post-unlit vendor application integration — 2026-11-03

The exact published unlit runtime now has complete optimized coherent OneAPI/
CUDA/ROCm ALL-target continuations and selected vendor runtime checks. CUDA7/
ROCm6 missing-device, host and unlit tests pass; OneAPI9 plus strict A770 unlit28,
arithmetic/resample and actual rebuilt application GL+compute synthetic-XR7 pass.
Read validation/UNLIT-VENDOR-INTEGRATION.json. These extend the earlier unlit
component scope to current vendor applications; they are not fresh clean vendor
builds, full-suite passes, positive AMD/NVIDIA or physical-headset tests.
The fresh optimized CPU ALL-target build now passes in 1509.29 seconds;
all tracked inputs remain unchanged. See validation/UNLIT-CPU-BUILD.json. All540 registered CTest commands now have actual Passed results, zero failures,
in6185.97 seconds. The wrapper terminated143 after the complete result log;
an independent post-run audit confirms all1905 captured inputs unchanged. See
UNLIT-CPU-REGRESSION.md and its receipt for this recovered audit's exact scope.
The full production goal and all incomplete original/additional rows remain
required. No system installation or active session changed.


## Core-unlit correction and vendor runtime qualification — 2026-11-03

The qualified core-unlit fix b35b517 is integrated: ignored PBR fallback emission
no longer brightens unlit base color; typed MToon and retained fallback data keep
their existing semantics. Release/SAN each252 checks plus8 parsed-reader checks
and actual A77028 pass in the explicit matched-component scope. See
CORE-UNLIT-FALLBACK.md. No public layout or archive changed.

On the preceding identical VRM1 fc562 baseline, fresh full-build CUDA4/ROCm3
missing-device/host checks and OneAPI6 checks pass, followed by strict A770
arithmetic/resample and actual native application GL+compute synthetic-XR7.
See validation/VRM1-VENDOR-RUNTIME.json. These runs precede the unlit shader fix;
they are not a new post-fix whole-build, full-suite or physical-device claim.
The full goal and the initial-UV, weights, seam-key, HDR, physics, broader
authoring/interop/device and post-basic drawer requirements remain unfinished.
No system installation or active session changed.


## Published VRM1 source-export integration — 2026-11-03

Main `13f7e57` now includes the qualified first source-preserving VRM1 writer,
actual-metadata version dispatch, typed texture-transform/emissive descriptors
and coherent canonical FLTK/display integration. Fresh CPU ALL-target build,
affected Release28/SAN18, native FLTK7+7/Wayland11, actual A77016 and independent
schema/reimport checks pass. These are scoped gates, not an all535-test pass or
full VRM1/physics/HDR qualification. Read VRM1-COHERENT-INTEGRATION.md and its
receipt for exact boundaries. Fresh optimized OneAPI/CUDA/ROCm ALL-target
builds now pass on identical
`fc56265` runtime/API source, with all 1,476 tracked inputs unchanged per profile.
See validation/VRM1-VENDOR-BUILDS.json. This is build-only evidence; fresh vendor
runtime and positive AMD/NVIDIA device qualification are not claimed.
The independent initial outside-tile source UV, seam-key and automatic-weight
branches are not admitted. Every unfinished original requirement and the later
controller drawers remains required. No system or physical session changed.


## Native display lifetime integration — 2026-11-03

The next qualified integration extends published `bd2bcde` with explicit desktop
display ownership, exception-safe partial EGL cleanup and the matching canonical
DomeD `f797e0f` FLTK/Cairo stack. Affected Release10/10 and whole-owned sanitizer
10/10, actual native Wayland/universal-menu11+11 and launcher desktop2+2 pass.
Current OneAPI/CUDA/ROCm app component relinks and actual A770 GL/compute
synthetic-XR7 pass with their explicit matching-support scope. These are selected
checks, not a fresh full-regression/all-vendor-build or physical-device claim.
Read [NATIVE-DISPLAY-LIFETIME.md](NATIVE-DISPLAY-LIFETIME.md) and its receipt for
exact source boundaries, preserved initial capture/cache failures and source
hashes. The standalone-XR Mesa112-byte allocation report remains unresolved.
The full goal remains active and incomplete; robust weights, independent seam
keys, broader VRM1/FBX/interoperability, remaining GPU/production/device work and
post-basic controller drawers are still required. No system or session changed.


Published main `fd5ecc7` contains the combined retained source UV/paint/key and
source-rig/rest/length union, which now
has coherent runtimeeec7753 qualification: optimized all-target CPU/OneAPI/CUDA/
ROCm builds, affected CPU17/17 and whole-owned sanitizer14/14, native UI/
controller/compositor52, actual A770 guide13/selected21 and synthetic-XR7.
Read AUTHORING-UNION-COHERENT.md for exact scopes and the preserved earlier
full532/533 negative. This is a production milestone, not full-goal completion;
all unfinished original and additional rows below remain required.

The full goal resumed on 2026-11-02. Published main8d46dfb combines retained
Scene13 placements, Scene14 corner color, Scene15 explicit normal preparation,
Scene16 key tools/freehand editing and the physically accepted XR selection
interface. Final selection-source evidence is250 Release suites, nine selected
sanitizer suites,24 native menu checks and separate Arc/synthetic-XR checks in
validation/XR-OBJECT-SELECTION.json; physical UI acceptance is separately scoped
in validation/XR-SELECTION-HEADSET.json. This does not complete production or
qualify unsupported import, color cut/bake, normal/key or source-UV adapters.

Private affine-import milestone `b943927` qualifies exact original-node chain
admission, the tested reflected/nonuniform/current-pose and authored/implicit
bind subset, evaluated-world native pick/paint/history, valid GLB bind-space
factoring and actual FLTK/controller workflows on public `6b64e22`. Its fresh
Release17, native-menu22 and Arc48 assertions are scoped separately from the
earlier implementation and dependency sanitizer receipts. See
AFFINE-IMPORT-INTEGRATION.md. Default/no-material identity, native UV1 import,
broader glTF/VRM/FBX features and remaining affine metric authoring are still
required; the existing unsupported-case guards do not satisfy those goals.

Private Scene17 milestone `a40eea0` adds authenticated implicit/default glTF
material provenance on published78a1034. Native import/view/paint/history and
worker export, recursive retained-source persistence, actual native menus and
independent software/Arc consumers pass for its qualified subset; all24 raw
and emitted fixtures pass Khronos with0errors. See GLTF-IMPLICIT-MATERIAL.md.
This does not complete UV1/unmapped overlapping-UV authoring, broader glTF/VRM
or FBX coverage; their guards and full-production requirements remain.

Published combined source3520ba9 extends27aa478 with generic external VRM0/1
import, MatCap-only/typed-only UV1 handling, prepared artist-frame keys and
normal-only UV authoring through Scene19/material5. Full coherent Release298/298,
15 selected owned-core/support/renderer sanitizer suites, Arc542 and actual
FLTK36/Wayland8 pass; the new actual-loader VRoid import/Cancel fixture separately
passes1/1 with20 assertions. Khronos104-file and official27-VRM0 validation have
0errors. See NORMAL-VRM-ATLAS-INTEGRATION.md for exact scopes, source equality,
retained warnings and incomplete workflows. No new physical headset test,
system installation or full-production completion is implied.

The authoring adapter checkpoint adds post-UV prepared-key authoring, authenticated
current-corner RGBA source Bake, skinned original-node VRM0 export and atomic
native Bake admission. Full optimized Release316/317 initial plus corrected1/1,
owned sanitizer40native/5graphics/6fault suites plus corrected1/1, actualArc355,
FLTK/Wayland81 and independent emitted87/official53-file checks pass. This is
Scene19/material5; private Scene20 target/Scene21 sampling/rigid-source work is
not included. Read AUTHORING-ADAPTER-INTEGRATION.md for actual boundaries and
preserved initial failure. Arbitrary fractional avatar UV transforms, independent
seam-key expansion, normal-source Bake and the remaining matrix stay required.

The subsequent mixed rigid/source integration extends the same Scene19 application
without new archive/public layout fields. Fresh optimized alltargets and selected
Release67 pass; owned sanitizer45/46 initial (one240s timeout) plus corrected1/1,
6graphics and6fault suites pass. ActualArc404, nativeFLTK7/Wayland8 and independent
emitted105 Khronos 0 errors/1,130warnings +official71VRM0 files0errors pass. Read
RIGID-AUTHORING-INTEGRATION.md for scoped commands, preserved timeout/interruption
and remaining source-rig/VRM1/physics limitations. Private Scene20/21/23 work and
post-basic controller drawers are not implemented by this checkpoint.

The subsequent Scene20/material6/polygon5 integration adds actual current-field
target preparation/Bake, separate source/target authorities and one combined
avatar/normalUV/key/rigid/colour project workflow. Full Release368/368 plus
separate added2/2, initial ownedSAN51/52 (one timeout) plus corrected/added3/3,
separate graphics7/7, Arc761, FLTK/Wayland51 and synthetic-loader11 checks pass.
All51598 unique component allocation boundaries pass Release and ownedSAN via
42/44 original plus4 timeout-only samebinary finer ranges. Emitted170 Khronos
files have0errors/1194unfilteredwarnings; official71VRM0×15schemas have0errors.
Read SCENE20-AUTHORING-INTEGRATION.md for the exact scopes and initial negatives.
Private Scene21/22/23 and ordered generic Save work are excluded from that
Scene20 checkpoint. The subsequent IO/navigation integration adds common
accepted-authoring/UV Save and native six-axis navigation without a new Scene
schema. Fresh Release full373/375 plus corrected3/3, ownedSAN14/14 plus
corrected3/3 and desktop1/1, actualFLTK26Release+26SAN, Wayland11 and actual
Save/Close7Release+7SAN pass. Frozen common-Save component completes all9795
post-Bake publication denials in Release and ownedSAN with full-helper retries.
Read AUTHORING-IO-SPACENAV-INTEGRATION.md for preserved initial negatives and
exact scopes. Physical input acceptance and inherited Wayland/XR lifetime reports
remain open. All unfinished original rows and post-basic drawers remain required.

The composed authoring checkpoint now includes projection/stencils, actual PBR
view, initial landmark fitting, paint history repair and bounded native FBX
skin/morph import on the Scene20 application. Initial25fe fresh CPU/OneAPI builds,
selected ownedSAN21+separateavatar1, Arc254 and OneAPI9 pass. Its full395 run has
392passes/3preserved failures; production9684486 and test-onlycc3bf97 correct
them with fresh core/frontend builds,5/5 Release+5/5 SAN and150 actual-loader
assertions. Read BASIC-AUTHORING-INTEGRATION.md for exact split results. No
Scene21+ data or controller trays are admitted. Full FBX/material/attribute/
unit-axis semantics, existing-rig/source rest fitting and remaining painting/
texture-set work stay required. Per-mesh named-UV FBX binding is now integrated with current authoring after
16/16 Release+16/16 ownedSAN, actualArc37/maxpixelerror1,75genuine unit/axis
combinations and93KHR0error checks; both alltarget builds and current-source
OneAPI15 pass. Read CURRENT-FBX-BINDINGS-INTEGRATION.md for exact scopes and
preserved initial consumer failure. This does not complete broader FBX semantics. The full goal stays active.


The GPU-resolution checkpoint adds actual selected-backend forward layer/mask
interpolation with native double precision, explicit FMA contraction control,
ordered worker/history/Save and real native/controller/Arc rendering evidence.
Integration3ed95ad is runtime/test/source byte-identical to qualifiedade92df.
CPU7/OneAPI6/ownedSAN6, native15+compact4 and actual ArcGL+compute loader17 pass;
full backend/production rows remain incomplete. Read GPU-RESOLUTION-INTEGRATION.md
for the scoped gates, preserved manifest-script error and remaining work. No
Scene21+ format, new physical acceptance or system installation is implied.


The subsequent CUDA/HIP transfer checkpoint caps device brush chunks at2M,
reads back only4-byte distances and stages every result before caller mutation.
Shared brush arithmetic/public layouts are unchanged. The exact host helper's
130 Release+130 sanitizer shim checks and real missing-device/native-build
scopes are separate from unavailable positive NVIDIA/AMD numerical/device-loss
proof. Read GPU-BRUSH-INTEGRATION.md. This does not complete backend or full
production rows.

Pinned JSON binary/container allocation repairs have coherent primary Release
207-suite and standalone forced-assert sanitizer4 proof in
validation/JSON-ALLOCATION-INTEGRATION.json. That older receipt alone does not qualify later combined features or complete
the production goal; the published candidate evidence above is separate.

Input/file worker failure publication now retains the original exception and
source through persistent allocation denial; corrected Release14/SAN14 and
actual FLTK export7 proof is scoped in WORKER-PUBLICATION.md and its integration
receipt. Other worker failure paths and the complete production matrix remain.

Explicit snapshot-export cancellation extends the polygon/color milestone; see
EXPORT-CANCELLATION.md and its receipt for scoped Release14/SAN14/GUI7 proof.
The polygon/color integration extends published7152f5e; see
POLYGON-COLOR-INTEGRATION.md and its validation receipt for final combined scope.
The preceding import-safety/cancellable-authoring integration extends published8ad6d30.
See IMPORT-SAFETY-INTEGRATION.md for exact scope and qualification.
The preceding flat-normal/current-toolkit integration extends publishedb312b98.
Exact new scope and evidence are in GLTF-FLAT-NORMALS.md and its validation
receipt. The preceding holding/import integration extends published3a3d7a2. Exact scope and
qualification are in HOLDING-IMPORT-INTEGRATION.md and its validation receipt;
PRODUCTION-INTEGRATION.md preserves the preceding checkpoint. Individual hiding,
physical holding/ghost authority and shared desktop/XR import options are now
integrated. The shared native/controller polygon workspace and explicit source-color bake
preparation are integrated; richer polygon/color transport and general
curved/deforming normal baking remain incomplete. Every unfinished original and additional row stays required.

The goal is the complete native FLTK VR production workflow requested by the
user. An executable, a successful build, or the initial tests do not complete
this objective. Every row below must have matching implementation and evidence
before the thread goal can be marked complete. Animation and final scene
rendering are explicitly outside the required scope; interactive viewport
shading is inside it.

| Requirement | Current evidence / status | Required completion evidence |
| --- | --- | --- |
| Blender 5.4 Alpha basis | Pinned version header, native trackball and ray/triangle adaptations | Audit reused sculpt, geometry, rigging and weight algorithms against the pinned baseline; document deviations |
| Prior Gmsh basis | FLTK, appearance, trackball and XR integration inspected; shared UI helpers reused | Reuse appropriate native meshing/remeshing functionality with real mesh fixtures |
| Prior OpenBrush DomeD basis | Direct EGL/OpenXR transport, profiles, one/two-hand navigation and BDF palette adapted; synthetic runtime and installed simulated-HMD tests pass | Integrate native XR session lifecycle, spatial UI and shared editing, with input/render tests and headset verification |
| Wings 3D where beneficial | AutoUV UV-continuity chart partitioning and explicit-cut design adapted to native C++ disjoint sets; source pinned and licensed, no Erlang runtime | Incorporate suitable topology/workflow techniques and record actual reuse |
| Seamless3d where beneficial | MIT cross-platform source identified; not incorporated | Evaluate reusable surface/skinning algorithms and integrate where beneficial |
| OpenFX where beneficial | GPL native modeling/skinning source identified; not incorporated | Evaluate appropriate native geometry/weight functions and integrate where beneficial |
| MeshLab and related projects where beneficial | Native mesh-processing basis evaluated; not incorporated | Integrate appropriate cleanup, resampling and retopology algorithms without its Qt frontend |
| Native FLTK suite | Native C++20 FLTK desktop/OpenXR, canonical appearance/BDF/universal menus, modal history and actual DomeD Wayland routing implemented and tested. Native project Open/Save use the ordered worker with filesystem-barrier cancellation/history/path/recovery regressions; explicit GLB/VRM export Cancel now preserves old output, ordered saves and accepted close/drain semantics with actual native/controller/GUI and whole-core/support sanitizer proof; full production authoring controls remain incomplete | Complete all authoring controls in FLTK; verify palette/fonts, shortcuts and universal menus |
| Unicode | BDF-first XR UTF-8 layout, Fontconfig/FreeType fallback, HarfBuzz shaping, ICU bidi/graphemes and bounded clipping/cache implemented; native Latin/CJK clipboard/history/save3/3, renderer/layout fixtures and syntheticXR96/96 pass in exact private Unicode milestone; combined integration checks also pass. Physical IME/XR text-entry workflows remain part of full-device/workflow verification | Correct UTF-8 decoding/glyph loading, clipping and non-ASCII name/input fixtures in desktop/XR |
| No Python dependency | Runtime is native C++; Python only in optional test harness | Audit all shipped workflow/import/export paths for native implementations |
| Medium-like robust VR sculpting | Native masks/symmetry, authenticated local extraction and separate static/scalar GPU buffers coexist with cut authoring and worker predicate shutdown. Native FLTK/XR resolution now resamples independent layers/masks through guarded background publication, physical-band Volume4, topology/distance/normal/layer quality bounds, exact cancellation/history and legacy/default compatibility. Persistent adaptive pages preserve exact state through12,920 storage allocation-fault boundaries. Ordered seventh-worker desktop gestures, evaluated original-UV painting and immutable live previews now preserve one Undo/Cancel and accepted Save/Close ordering. Combined103 native and103 whole-core sanitizer suites, CPU/Arc150+17 syntheticXR and216 GUI assertions pass. Generic admission/history OOM hardening, bounded assembly/tile uploads and sustained production/device performance remain ongoing | Production-size multi-object/layer sculpting, masks, symmetry, resolution changes, performant local meshing, sustained VR strokes and recovery |
| Full VR-driven workflow | Shared persistent object/material scene; stereo sculpting, painting, editable UVs and joystick workflow pages connected; complete authoring workflow remains pending | Create, sculpt, texture, retopo, unwrap, rig, skin, save and export entirely in headset |
| VR controllers | Live native action mapping implemented; synthetic controller edits, ordered focus/shutdown boundaries, native stop/resume, tracking loss and reference-space changes tested | Live pose/action/haptic mapping; reconnect/focus/session-loss and frame timing verification |
| Spatial stylus | Native MX Ink calibrated-tip/middle-force/tip-force bindings implemented and exercised through the synthetic runtime; physical verification pending | Actual stylus OpenXR/driver bindings, tip calibration, pressure/buttons and physical stylus verification |
| Joystick-spawned/driven menus | BDF root/object/material/paint pages plus large ray-drag sliders, continuous thumbstick/fine-wheel adjustments, RGBA rows and transaction/cancellation tests | Render and navigate every required workflow menu using live joystick actions |
| Default trackball/3D mouse input | Native spacenav Unix six-axis camera navigation, View controls, ownership/release fences and real socket/FLTK/Wayland fixtures; see DESKTOP-SPACENAV.md | Physical 3D-mouse/spacenavd and physical trackball acceptance remain required. Shared-backend Wayland EGL and standalone XR allocation reports remain open; plain-mouse emulation is optional |
| Substance-like texturing | Partial: sparse COW paint layers, color/metal/rough/emission/mask channels, pressure capsules across UV seams, compositing, exact history, persistent normal/AO/PBR baked base, native FLTK/XR paint controls, stable editable UVs and embedded PNG exports tested. Native PNG projection/stencils now add bounded worker loading, shared controls, posed/grouped/full-affine/held world sampling, material-aware visibility, one Undo/Cancel and ordered Save; see IMAGE-PROJECTION.md for scoped evidence. Eligible plain writable paint compositing now runs on the selected GPU with CPU21/SAN21/Arc17, independent consumer85+85, FLTK6+6 and synthetic-XR7 integration proof (GPU-PAINT-INTEGRATION.md). Eligible native RGB8 Bake materials use GPU compositing with exact Arc image and GLB evidence. Mapped UV0 PBR slots support native layer controls and paint-grid resizing while retaining original images, samplers and face membership. Device filtering covers coarsening and exact replication covers enlargement. Mapped UV0 PBR slots also support Bake as donors and recipients, with separate normal, AO and HDR output beneath editable layers. Clear Bake restores the intrinsic material and keeps the recipe. Mapped UV0 slots can reassign faces with disjoint destination UVs and fork picked faces into an independent set with the original images, paint and Bake. Static mapped PBR triangle meshes automatically repack overlapping assignments and reproject intrinsic images, layers and Bake on the selected GPU. A hidden project object preserves the original atlas and fields. Ordinary native polygon paint can split and reassign logical faces, with UV repacking preserving N-gon topology, ordered corners, normals, paint and Bake. Static plain triangles also repack during reassignment. Static triangles and polygon boundaries preserve explicit UV cuts through assignment repacks, including cuts with coincident UVs and another route through the chart. Charts with pins retain exact coordinates while the UV editor’s rectangle packer fits movable charts around their padded bounds. Native skinned and shape-key meshes preserve authored deformation and smooth normals across UV-only vertex copies. Ordinary native PBR texture sets bound to imported VRM 1.0 rigs preserve that live link through material UV repacks and retain the original bind in their archival Rig Restore data. See [linked texture-set repack](validation/linked-texture-set-repack-20261204.json). Ordinary deformable PBR normal Bakes retain their original tangent-coordinate atlas through material repacks. The viewport and Bake donors and recipients evaluate it on the current pose. GLB carries rest and shape-key tangent data. See [deformable normal Bake repack](validation/dynamic-normal-repack-20261204.json). Ordinary native PBR polygons retain independent corner RGBA, alpha-mask picking, and separate editable materials through repacks. Standard and Editable GLB retain linear corner colour and per-material alpha. A repacked surface can donate tint to a Bake with colour preparation. See [corner colour repack](validation/corner-color-texture-set-repack-20261204.json). Static native MToon UV0 slots also repack overlapping assignments on the selected GPU. Independent typed slots, shared Base and Shade images, emission, and tested single-sided intrinsic normal directions survive the new atlas. See [MToon texture-set repack](validation/mtoon-texture-set-repack-20261204.json). Double-sided MToon 1.0 repacks static UV0 charts with separate rotated normal grids for each material. The worker checks both directions after quantization, and the tested GLBs retain the normal coordinate and tangent streams. See [double-sided MToon repack](validation/mtoon-backface-repack-20261204.json). A repacked native MToon 1.0 mesh can be a Bake donor before it has any Bake data. The selected GPU samples each field so a MToon recipient keeps separate PBR and MToon normals, including back-face hits. See [intrinsic MToon Bake donor](validation/mtoon-intrinsic-bake-donor-20261204.json). Uniform chart packing also preserves intrinsic MToon 1.0 UV0 normal directions for native skinned meshes and shape keys. The live preview and posed Bake use the current geometry. The tested GLBs retain transformed normal coordinates. Compatible rigid skinning and planar shape keys also retain explicit tangents, while the tested blended skin relies on the reader to generate tangents. See [deformable MToon repack](validation/mtoon-deformed-repack-20261204.json). Uniform chart packing also preserves Core PBR intrinsic UV0 normal directions on eligible native skinned and shape-key texture sets, including fields with an independent MToon 1.0 map. The tested posed Bake retains both roles. GLB keeps separate normal coordinates in the default Core PBR material and MToon variant and relies on reader-generated tangents. See [Core normal repack](validation/core-normal-repack-20261204.json). Native MToon 0 also preserves its shared material sampling axes on repacked skinned and shape-key texture sets, including posed Bake with the legacy view-facing normal. Native and Editable GLB retain the exact typed material. See [legacy MToon normal repack](validation/mtoon-legacy-normal-repack-20261204.json). Native MToon 0 and 1.0 repacks retain the ordered coordinates for rotation, scroll, and animation masks, with paint on a separate atlas. The unpainted MToon 1.0 fixture exports the animated roles through Standard GLB. Editable GLB preserves the exact painted project for both versions. See [animated MToon repack](validation/mtoon-animated-repack-20261204.json). Bake evaluates eligible native MToon 0 and 1.0 donors at the chosen time with GPU mask, base, normal and emission sampling. Desktop and XR controls persist the time in the Bake recipe. See [frozen MToon Bake](validation/mtoon-frozen-bake-20261204.json). Portable legacy export, combined portable live animation and static paint, replacement topology transfer, refined imported skins and animated prepared material owners are incomplete | Native layered channels, brush/stencil/projection painting, masks, texture sets, bake workflow and editable persistence |
| Humanoid rig fitting and rest authoring | Private actual FLTK/XR landmark/optional finger/body-frame authoring now fits and binds unskinned native/imported meshes in exact world/group/affine metric, with source/morph retention, oneUndo/workerCancel/orderedSave and independent consumer/GUI evidence; see RIG-FITTING.md. Private Scene25 now adds native/grouped existing-bone head/parent/length controls, exact current-pose/IBM transport, real19-part CC0 creator retention and complete first-rig Restore (RIG-REST-AUTHORING.md). Imported original-node multi-skin/rigid REST graph, cross-placement binds and bone-local VRM metadata transport remain required | Editable anatomical landmarks and bone placement, complete humanoid/finger validation, existing source-rig rest/reparent/bind transport, desktop/XR authoring and exact persistence |
| Skinning/weight painting | Native constrained normalization/prune/mirror/transfer, durable skin/morph state, live immutable desktop/XR pressure preview, influence locks/limits, symmetry, posed material-aware picking and transactional history implemented. The selected GPU computes the strongest direct or reflected pressure-capsule falloff at each posed vertex. Bounded batches return compact hits and the worker retains exact lock, normalization, smoothing and history semantics. Live feedback reuses the immutable posed source and a device query across gesture prefixes. The GPU keeps the posed vertices and per-vertex falloff resident and returns only improved winners. The preview batches linked parts that share direct and reflected joint eligibility and applies the winners in original part order. The bounded GPU staging route handles allocation shortages. The preview discards its cache on cancellation or source change. Commit still replays the complete stroke on the ordered asset worker. Native/XR automatic bind and transfer now support full affine placements, physical world distances and exact rest/pose/inverse-bind transport, including valid factored joint export; selected Release9/SAN9, GUI11+5, controller11, allocation733 and independent export162 checks pass (SKIN-AFFINE.md). Production automatic-weight/fitting and arbitrary existing-rig mapping coverage remain incomplete | Native weight painting, constrained normalization, lock/prune, symmetry and reliable transfer |
| Mesh baking | Native normal/AO/PBR baker, Mikk frames, persistent baked base, explicit dual PBR/common source-color preparation with retained quality receipts, witnessed same-mesh polygon Strict preparation, guarded original-source affine transfer and UV reorientation; desktop/XR source/bounds/quality/Bake/Clear controls, cancellation/progress and exact Undo integrated and tested. Immutable v7 source material bindings and SourceUV bake/adoption kernels are implemented; normal-only intrinsic sourceUV editing is now integrated through Scene19; broader original-frame cases remain guarded. Editable mesh cages now have coherent new-layout application, native/desktop/XR, affine/morph/normal-basis and exact fault/history proof (COHERENT-CAGE-INTEGRATION.md; BAKE-CAGES.md); per-target last-successful recipe persistence/Recall is privately qualified (BAKE-RECIPES.md). Arc qualification covers GPU projection, AO, material and normal sampling, seam owner selection and compact HDR layout summaries. Four GPU samples per texel are selectable on desktop and OpenXR and persist in native recipes. Paint-layer mask recipes keep protected channels, including independently mapped retained normal atlases. Ordered multi-source recipes project against one combined GPU surface per pass, use per-donor material and normal owners, and work with the native desktop and OpenXR source controls. Broader production deformation/consumer workflows remain incomplete | Normal/AO and required material-channel baking, cage/ray control, seam padding and error handling on real meshes |
| Remeshing | The selected GPU evaluates closed-shell signed distance and parity and projects constrained adaptive triangle remesh candidates and output corners. Both workflows retain the original paint, rig and pose. Isotropic remesh reprojects native paint and Bake, imported Core PBR, static and independently prepared MToon normals, and native or prepared material slots into editable output. Synthetic OpenXR and nested DomeD tests exercise Apply, Save and Undo. Native MToon 1.0 preserves separate front and back Bake normals through remesh, texture resolution changes and GLB export of standalone surfaces and material slots. Source-oriented atlas packing recovers supported intrinsic normals at the default edge length when the first chart orientation fails the back-face proof. Native polygons on a single nonoverlapping paint atlas retain independent corner RGBA, editable layers and Bake. The output preserves seam-side provenance from the selected GPU and exports linear COLOR_0 plus a separate texture. The same remesh applies to textured Core PBR polygons converted from glTF, with projected intrinsic material roles, independent editable paint and partial Bake. Paintable overlapping UVs on one native polygon atlas now transfer to independent writable regions via their source triangles, retaining shared strokes, Bake and face-specific normal frames. Textured and Bake-only polygons also transfer without a corner colour layer. Repeat remesh operates on compatible logical corners and preserves connected authoring edges across UV and colour seams. A second coarser pass reduces the painted grid while retaining exact original corner provenance and Undo. Eligible static OBJ and FBX texture sets retain their original assignments, layered paint and supported intrinsic UV0 images through repeat GPU remeshing. Animated native MToon 0 and 1.0 texture sets carry their authored UVs through repeat isotropic remesh using the GPU corner projection. Planar gradient boundaries and folds constrain the charts. Editable paint and Core PBR retain separate coordinates. Freehand Retopology Apply transfers eligible animated native material sets using GPU interior samples and keeps distinct display coordinates across aligned UV seams. Stable face subdivision inherits its previous UVs. Continuous coplanar intersection checks detect narrow animated UV discontinuities between GPU probes while preserving compatible strips. Tilted source facets add nearest-surface GPU probes inside clipped candidate regions and catch narrow bent UV mismatches, including under reflected affine placement. The coverage pass also clips nearest-edge and nearest-vertex regions and finds candidate witnesses for near-grazing facets. The GPU confirms nearest-source ownership. Overlapping curved regions and production-scale performance need broader validation. Remaining source adapters include textured slots with alternate UV or authored normal frames, separately prepared corner fields, and historical two-sided MToon with independent PBR colour preparation. Production latency, quad remeshing and physical-headset acceptance remain open. | Robust mesh-to-volume and topology-preserving/adaptive/isotropic/quad remeshing as appropriate |
| Robust automatic atlasing | xatlas source geometry mapping plus bounded padded-chart precision repair implemented;17 Release/sanitizer regressions preserve tiny-scale geometry, actual chart padding, strict paint and capacity diagnostics. Final64-suite integration passes. Explicit source-preserving import atlas choice now includes UV1 and untextured degenerate unused-UV sources, with bounded cancellation/quality/native painting and independent consumer evidence. Production-diverse fixtures, editable topology prescriptions and quality optimization remain incomplete | Diverse production fixtures, overlap/stretch/packing bounds, seam preservation, durable chart state |
| Compact human-editable UVs | Native desktop/XR cuts, islands, pins, transforms, relaxation, packing, conformal unwrap/stitch, complete skin/morph remaps and transactional paint transfer implemented. Topology initialization and UV solving run on bounded cancellable workers. Original all-role SourceUV bake/adoption and immutable v7 provenance are implemented as guarded kernels; explicit import atlases and normal-only intrinsic sourceUV editing are integrated; broader source-aware editing and tangent/curved cases remain guarded. Bounded padded-chart precision repair preserves exact geometry and strict painting; final64-suite integration passes | Seam marking, island selection, pin/relax, transforms and manual edits in desktop and VR |
| MToon shaders | Shared V0/V1 MToon dispatch, retained UV1/all roles, animation, inverse-hull outlines, explicit queues/depth/cull/alpha, exact painted coverage and linear GPU composition pass hardware/software54-check fixtures; retained original PBR/MToon/canonical normal/tangent preview transport is implemented and independently rendered. Advanced lighting/quality and remaining VRM integration are incomplete | Native preview and matching VRM material serialization, outlines, transparency, lighting and texture properties |
| PBR shaders | Shared GGX shader with editable values and painted color/ORM/emission textures; explicit authored/Core PBR views now use the correct retained normal/material roles without scene/history changes. Native FLTK/XR controls, independent cgltf/PNG and actual Arc image/guard checks pass for the implemented subset | Native PBR viewport/material editing and glTF material/texture round trips |
| Anime/toon humanoid creation (additional user requirement) | Only verified CC0 VRoid beta female/male bases are offered and bundled; MakeHuman default geometry/creation is removed while existing native projects retain saved data. Root grouping, source-image/model persistence and native controls are implemented; explicit source-authored linked UV painting, original source/image archives and guarded grouped desktop/joystick creation pass integration tests; full authoring/presentation/MToon/VRM and device/compute evidence remains incomplete | Coherent editable body/face proportions, anime/toon controls, eyes/mouth/hair, stable topology/UVs, humanoid rig/skin/morph outputs, useful desktop/XR authoring, persistence/export and deformation/quality fixtures; explicit source/asset licenses and no proprietary/Python runtime dependency |
| Humanoid rigging | Validated native skeleton/TRS/rest/inverse-bind, landmark fitting kernels, durable humanoid/skin metadata and desktop/controller pose controls; new desktop/XR binding and transfer consume existing/fitted skeletons. Imported linked poses now resolve original source joint IDs across distinct inverse-bind spaces and persist rigid descendants in the same transaction. Native new-rig and existing native/grouped bone-placement workflows are implemented privately with exact Scene25 pose/bind/source history. A further private original-node shared-pose REST adapter now fits actual multi-skin/rigid source instances through native/FLTK/controller history with exact paint/source retention and independent generic GLB consumer proof; A private typed VRM0 continuation covers tested fitted/posed current-IBM, true-head offset and preserved spring-topology cases with independent native/image/schema proof (VRM-REST-AUTHORING.md); A later private genuine-source reparent/joint-rigid continuation adds reflected/sheared native subgroup and native worker/consumer proof (VRM-SOURCE-REPARENT.md); distinct poses, general collider/spring/length metadata and broader versions remain required. Full original-node source-rest/reparent/metadata, direct bone rotation/role reassignment and broader finger/production workflows remain incomplete | Bone placement/fitting, fingers, skeleton validation, coordinate conventions and VR rig-edit workflow |
| Robust automatic weights | Bounded surface-graph binding, disconnected-component diagnostics, world-space BVH transfer, influence locks/limits/pruning and native/XR bind/transfer transactions implemented and tested. Production volume-aware solving, thin-limb/complex fitting and broad deformation coverage remain incomplete | Surface/volume-aware weighting with disconnected parts, thin limbs, topology stress tests and deformation fixtures |
| CATS basic functionality | Native unused-bone compaction and viseme/morph identities, scene persistence and application extras in GLB; interactive preparation and VRM workflow pending | Avatar cleanup, bone/material consolidation, pose conventions, shape/viseme tools and export preparation |
| Auto-Rig Pro basic functionality | Actual native/FLTK/XR landmark/finger/body-frame fit/bind workflow and private native Scene25 rest controls are implemented; full original-source rig fitting, production automatic weights and broader authoring remain required | Native humanoid auto-fit, editable rig controls and reliable automatic binding; no proprietary code dependency |
| Divine Cut basic functionality | Native desktop/XR active-object plane workspace with live retained-material clipping/cap preview, joystick/slider/hand placement, local/global history, independent cap material, mapped PBR paint transfer and guarded source-retaining shell/cap publication; group-wide repeated cuts and general Boolean/production workflow remain pending | Interactive cuts, group/multi-material repeated cuts, robust booleans/contours, cap/material handling and undo in VR |
| Retopo Flow basic functionality | Nearest-surface placement, moving, orientation, extrusion, Snap and Relax now use a resident source BVH on the selected GPU. First Apply transfers editable single-material native paint, hidden masks, FLOAT emission, Bake maps and saved recipes, including evaluated skin and morph poses on the guide. Apply and reapply run the closest-surface correspondence for material slots, texels, weights and shapekeys on the selected GPU, with material and facing tests under the authored affine metric. Editable paint layers use the selected GPU for bilinear filtering of color, coverage, masks, prepared PBR color and FLOAT emission. Sparse source tiles stay resident when they fit the working budget. The GPU filters Bake coverage, common and prepared PBR color, ORM, canonical tangent-space normal samples and FLOAT emission, including prior Bake on imported PBR. Original imported Core PBR maps and static MToon 0 and 1 roles also use the GPU filter with their own coordinate and sampler domains. Native static patches without a separate Core texture set export a typed MToon 1 variant in Standard and Editable GLB when the tangent and texture proofs pass. The selected GPU composites native color, material-relative emission and coverage for the painted standalone patch. The export worker resolves and certifies the independent typed maps over the emitted UV domain, and the Editable package retains its visible and hidden layers. A retained RGB8 Bake on this standalone path adds GPU-composited coverage and raw canonical normals. On the selected GPU, an aligned native raster merges raw normal detail, preserves Bake alpha, and reduces its continuous angular bound in bounded batches. The regular texture-set path uses the same raster, including constant and fully covered cases. The canonical Mikk and derivative frame admission keeps the Core PBR normal separate. Editable GLB restores the retained Bake and layers. A static standalone MToon 1 patch also exports independent Core and authored MToon physical-emission textures. The selected GPU resolves the legacy, absolute and coverage coefficients from paint and FLOAT Bake, and the export worker certifies continuous linear-radiance error over the emitted UV domain for constant or aligned clamp-linear sources. Both native packages restore the exact editable layers and Bake. For independent power-of-two emission and paint grids, the selected GPU samples both inputs on a shared output grid, and Standard and Editable GLB preserve the authored variant with an exact half-texel phase and a continuous radiance bound. The selected GPU still supplies the HDR values after a paint-grid resize. Static standalone MToon 1 exports also align independent power-of-two authored normal and Bake grids on the selected GPU. The device filters Bake RGB weighted by its coverage before normalization, blends and encodes each texel, and certifies the continuous angular error over the emitted triangle domain. Resident inputs share a bounded raster workspace and the worker reads final RGBA plus workgroup bounds. The exporter preserves the independent Core normal and carries the merged typed normal through Standard and Editable GLB and a retained Bake resize. The worker transports the sampled normals to the replacement tangent frame. Independent prepared PBR and MToon normal fields are filtered on the selected GPU through their retained UVs. First Apply transports the rendered morph and skin frames onto a static patch and preserves the original posed guide. The cleared historical Bake uses the matching pose across retained seam copies. Native desktop/controller manual patch workflow: stable-ID points/edges/triangle/quad faces, projected place/select/move, pins/seams, relax/snap/delete, draft/global undo and guarded source-retaining atlas publication with scene-v8 editable persistence and strict complete legacy-v7 compatibility; boundary/wire bridging and projected edge extrusion now have selected Release5/SAN5, native/controller130, allocation-denial2978 per build and FLTK15+compact6 proof (RETOPO-AUTHORING.md); affine placement, immediate ordered Save, held-admission rollback and compact GPU marker visibility now have the integrated scoped proof in RETOPO-INTEGRATION.md; advanced and production authoring remains partial | Surface-constrained retopology drawing/patches, bridging/extrusion and topology editing in VR, with production fixtures/performance and real device verification |
| Random Flow basic functionality | Native seeded axis-projected panels, recesses and mixed extrusions now connect FLTK universal-menu controls and XR joystick/ray panels to a cancellable worker, selected-backend rounded-box CSG, masks/symmetry and a new reversible sculpt layer. New native33/controller35, actual-Arc CSG12 and real-loader procedural11 checks pass;3 new complete-core sanitizer suites and FLTK/DomeD flows pass. General curved layouts, broader production fixtures and physical headset qualification remain pending | Seeded procedural panel/cut/extrusion/detail tools with usable parameters and undo |
| Shapekeys | Scene16 source-retaining New/Capture/Duplicate/Mirror/Rename/Restore tools and selected-target desktop/controller freehand editing are implemented, with fixed gesture basis, normal/tangent authoring, native history/cancellation/ordered Save and GUI evidence. The published13/14/15/16 union and accepted selection UI coexist. Prepared original artist-frame key authoring and retained normal-only UV editing now have Scene19 owning receipts and combined native/GUI/independent consumer proof. Post-UV prepared-key reauthoring now has native/controller/GUI and actual-avatar integer-UV consumer proof; independent seam expansion, arbitrary actual-avatar UV transforms, fuller authoring quality and VRM expression workflows remain incomplete. Refined surface now uses GPU overlap search to author a continuous mirrored field on eligible native meshes with different triangle splits, preserving editable paint and exact Restore. Native skin weights survive, with shared topology retained across continuous source fields and independent weights retained at seams. Native Bake channels and ordinary projection recipes survive refinement, with captured constant tangent directions for normal maps. Recorded refinements replay saved cage and matching-source Bake against the authored topology lineage. Imported glTF PBR retains source sampling, artist frames, vertex RGBA and linked original-graph skinning. Imported MToon 1.0 glTF materials retain their independent samplers, paint and native frames during refinement. Refined VRM graphs, additional retained material domains and legacy dynamic normal bakes remain open | Editable/mirrored morph targets, stable topology rules, preview, persistence and glTF/VRM expressions |
| Full glTF support | Source-retaining native GLB/glTF authoring handles the implemented hierarchy, static COLOR_0, PBR/MToon material/image/sampler and skin/position-normal-tangent morph subset. Scene11 represents exact authored/implicit inverse binds and source-format resource receipts; independent graphics/GLB/VRM consumers and strict unsupported-case guards are retained. Missing-normal base/key normal and ignored-tangent authoring now works for the documented UV0 material subset with independent/native/controller evidence. Published affine/source-pose admission and owned UV1 sampling/explicit editable atlas import cover their qualified subsets; broader transform/extension cases and actual COLOR/TEXCOORD morphs remain incomplete Standard and Editable GLB use identity scene roots for native skinned surfaces. Reflected rest geometry and inverse binds preserve winding, tangent handedness and posed placement under the unchanged joint hierarchy. Imported rig graphs retain their existing placement. See [native GLB skin placement](validation/native-glb-skin-roots-20261204.json). | Required scene, node, mesh, skin, morph, texture/material and extension features; independent validation and interoperability fixtures |
| Full VRM support | Generic native import now adopts actual external VRM0 and implemented VRM1 source graphs/typed MToon without bundled hash substitution, with raw source/metadata/skin/morph retention and native/controller/FLTK history/cancellation/Save checks. Generic import alone does not complete expression/physics evaluation or full re-export; see GENERIC-VRM-IMPORT.md. The qualified source-space VRM0 adapter now retains full skinned original nodes, authored inverse binds, current pose/morphs and authored bone/role metadata across its ordinary/reflected-mesh/positive-sheared source subset; the subsequent rigid-source integration now preserves real unskinned accessories, shared mesh instances, durable linked-pose attachment and independent rigid affine placement with coherent native/GUI/sanitizer/consumer proof (RIGID-AUTHORING-INTEGRATION.md). Fitted neutral VRM 1.0 rigs with TRS physics frames preserve springs and constraints through Standard and Editable export. Divergent skinned placement, static-only avatars and broader source transport still require adapters. Source-preserving and painted VRM0 export, immutable explicit-role bindings, source-ID material forks/dedup and representable expression remaps are connected to background native/controller export. Both actual CC0 avatars and16 emitted variants pass official schemas/Khronos with0errors; whole-core sanitizer coverage passes. Split VRM0 expressions now remap each emitted mesh from immutable original bind identities, including native-only target insertion (803479d regression). Scene9/material2 retains independent raw PBR/MToon/canonical frames, stable direction-target identities and remapped current skin/POSITION targets. Independent GLB/VRM graphical consumers pass the implemented subset. Live sourceUV, general partial/curved/deforming canonical preparation, nonlinear physics reauthoring, generated parts, separately posed fitted physics and full expressions remain incomplete | VRM humanoid, metadata, expressions, first-person/look-at, MToon, spring bones, constraints and all selected version features validated against official schemas and consumers |
| Build-time OneAPI | Pinned DPC++7.2 builds full native FLTK/OpenXR. Combined233e586 passes31 selected native suites,150+17 syntheticXR and11 actualArc render fixtures, including independent frame/UV/GLB/VRM consumers and Document/buffer/MToon/mask/visibility checks. Compute oracle retains184 analytic endpoints,224 reference batches/445088 samples, max8.9407e-08 and explicit no-GPU rejection. Forward independent layer/mask resolution interpolation now executes on Arc with exact binary64 results, bounded field/query transfers, CPU7/OneAPI6/ownedSAN6, native menu15+compact4 and actual Arc GL+compute loader17 proof; read GPU-RESOLUTION-INTEGRATION.md. Eligible large-coarsening reverse reconstruction maxima now execute on the selected GPU with native CPU/OneAPI app builds, selected R12/Arc9/SAN12, native GUI15+compact4 and actual application/synthetic-XR10 proof (GPU-QUALITY-INTEGRATION.md). Small/refinement tiers and geometry/topology/normal certification remain CPU. Eligible source brush/math executeArc; sample24 upload+distance4 readback remains28bytes. Eligible plain writable paint compositing additionally has fresh nativeCPU/OneAPI apps, selectedCPU21/SAN21/Arc17, independent images85+85, FLTK6+6 and actualArcGL+compute synthetic-XR7 proof (GPU-PAINT-INTEGRATION.md). GPU stroke mutation, complex paint/meshing/bake/rig acceleration, device-loss/performance and physical workflows remain incomplete | Compile, CPU-reference comparisons and hardware execution; integrate required accelerated workloads |
| Build-time ROCm | Current native FLTK/OpenXR application and selected resolution targets compile/link HIP7.1/gfx1030 after the mixed GCC/Clang default-PIC fix. Native CPU contract1/1 and actual missing-device sampler/Scene preserve exact source; read CURRENT-CUDA-ROCM-NATIVE.md. No eligible AMD device, so positive hardware execution and numerical/performance/loss behavior remain unverified | Compile, CPU-reference comparisons and hardware execution; integrate required accelerated workloads |
| Build-time CUDA | Full native FLTK/OpenXR/alltargets compile with checksum-pinned CUDA13.4.1,NVCC13.4.59,GCC16.2.1,C++20,compute86/sm86. A real nonempty missing-device dispatch fails explicitly with host samples byte-identical; positive oracle exits with insufficient-driver error. Current GPU-resolution native app and selected targets additionally compile13.4.59/sm86; missingGPU+nativeCPUcontract2/2 and direct missing sampler/Scene checks preserve exact source (CURRENT-CUDA-ROCM-NATIVE.md). No NVIDIA numerical/hardware execution or loss recovery yet | Compile, CPU-reference comparisons and hardware execution; integrate required accelerated workloads |
| User chooses GPU backend during build | CMake defaults to ONEAPI and accepts ROCM and CUDA. Startup verifies compute dispatch and hardware OpenGL. CPU is available only as an opt-in headless test reference. Intel Arc provides hardware evidence. Positive AMD and NVIDIA hardware coverage remains open. | Verified selection, hardware execution and failure behavior for every supported GPU backend |

Private bone-length continuation of b953e26 now qualifies actual source-local
length interchange and eight-state both-base fresh native persistence/re-edit
proof, with complete own-IBM/node/material preservation and independent
software/A770/schema evidence. See BONE-LENGTH-AUTHORING.md. It does not admit
all source-rig/VRM1/physics cases or imply Source24/25/26 main integration.

## Next integration work

Native VRoid creators evaluate authored legacy eye-bone gaze in desktop and
OpenXR. The geometry worker reuses the fitted source rig as the viewer moves
and publishes the resulting eye pose through the selected GPU. Save and Stop
preserve the accepted authoring state.
[Creator gaze evidence](validation/creator-vrm-gaze-20261208.json)

Native VRoid creators share the desktop and controller first-person editor.
The preview uses the creator's current rig, per-mesh visibility and fitted
camera anchor. Native Save and Editable VRM preserve the authored settings.
Standard VRM carries the supported visibility and gaze settings with the
camera offset refitted into the emitted avatar space.
[Creator view evidence](validation/creator-vrm-view-20261208.json)

Native VRoid meshes with a writable authored UV0 grid can preview physical
emission, publish it through Standard and Editable VRM 1.0, and reopen their
exact HDR paint. The portable material uses a measured sRGB texture with
glTF emissive strength in both variants. Each variant binds its own native
package to the final portable view.
[Creator HDR evidence](validation/creator-vrm1-emission-20261208.json)

Native VRoid creator avatars have separate VRM 0.0 and 1.0 publication
records. The universal Scene menu and OpenXR palette expose the modern
identity, credits, permissions, license fields and thumbnail. The native
project and Editable VRM 1.0 retain both records and the immutable creator
source. Standard VRM 1.0 uses the chosen modern record. Restoring legacy
defaults removes the override through the same Undo and Save transaction.
[Creator publication evidence](validation/creator-vrm1-metadata-20261205.json)

Native CC0 VRoid creator avatars export explicit Standard and Editable
VRM 1.0 views through the document worker. The exporter carries the
emitted geometry, rig, morphs, first-person policies, look-at limits and
supported spring structures into the modern format. Editable VRM retains
the exact native creator recipe and source. MToon 1.0 uses its own lighting
model and sample channels. Broader migration of author-defined legacy
materials, nonlinear look-at curves and inherited non-CC0 publication terms remains
open. [Creator VRM 1.0 evidence](validation/creator-vrm1-20261205.json)

The FLTK Scene menu edits VRM 0.0 and 1.0 identity, credits, permissions,
license fields and thumbnails for the current source avatar. Native VRoid
creator avatars also support the legacy metadata form. Choose an embedded
thumbnail or import a PNG or JPEG from disk. VRM 1.0 thumbnails must be
square. Each instance has its own immutable authored metadata and thumbnail
bytes alongside the original source and opaque fields. The edit participates
in Undo, native Save, Cold Open, native append, and Standard and Editable
VRM export. The OpenXR Avatar metadata page edits the same fields through a
ray and joystick keyboard, value selectors and an image path entry. Synthetic
controller evidence covers Unicode, ownership, cancellation and ordered Save.
Physical headset and stylus usability remain open.
[VRM 0.0 metadata evidence](validation/vrm0-meta-edit-20261205.json) · [VRM 1.0 metadata evidence](validation/vrm1-meta-edit-20261205.json)
[Imported thumbnail evidence](validation/vrm-thumbnail-20261205.json)
[OpenXR metadata evidence](validation/vrm-metadata-xr-20261205.json)

Standard and Editable VRM 1.0 carry spring chains and node constraints through
native source-rig rest edits. Consumers initialize segment lengths from the
exported fitted transforms and hierarchy. Local collider geometry, spring
centers, explicit endpoints and constraint parameters stay attached to their
source nodes. Portable export requires the fitted neutral physics frames and
valid ancestry. Sheared physics frames remain outside the supported export
path.
[Fitted VRM 1.0 physics evidence](validation/vrm1-physics-rest-20261205.json)

Native gaze preview and the mounted head camera now share the VRM 1.0
optical center with Standard and Editable export after head and eye rest
rotations. Look-at space is rebased to the fitted head. The portable files
retain the bone or expression ranges, and Editable VRM retains the original
authored view settings. Export needs neutral rotation axes for fitted gaze
chains. [Fitted gaze evidence](validation/vrm1-gaze-rest-20261205.json)

The OpenXR legacy gaze editor can select, insert and delete individual keys
in each of the four range curves, adjust time, value and both tangents with
coarse and fine steps, and restore linear gaze for an individual range. The
controller draft shares untouched source ranges. Apply expands the curve on
the worker and publishes one undoable edit. Save, Cancel and focus loss keep
the accepted project exact. Both VRM 0.0 export modes retain the authored
keys, and the worker uses them in the viewer-driven GPU-skinned preview.
Physical headset and stylus acceptance remain open.
[OpenXR legacy gaze curve evidence](validation/vrm0-curve-xr-20261205.json)

Imported VRM 0.0 avatars expose first-person and look-at authoring in the
DomeD universal menu and controller palette. The shared worker validates
mesh policy IDs, the camera bone, camera offset, gaze type and all four
ranges against the original instance. Desktop also edits the legacy curve
keys. The new native archive retains original data and supports ordered
Save, cold Open, exact Undo and Restore original. Standard VRM remaps mesh
and camera references. Editable VRM embeds the selected native Scene with
its original model and accepted settings. Broader legacy material
expressions and physical device checks remain open.
[Legacy avatar authoring evidence](validation/vrm0-view-edit-20261205.json)

Desktop and OpenXR preview legacy VRM 0.0 first-person and third-person
mesh policies, a mounted first-person camera and viewer-driven gaze.
Policies follow glTF mesh identities across node instances, including
mixed Auto ranges hidden by the erase bone. Legacy bone gaze evaluates
the source curve keys and their in/out tangents. Blend-shape gaze combines
source mesh percentage binds, binary directional groups and compatible
legacy MToon color and main texture bindings. Save and closing the preview
preserve the original source bytes, project pose and paint. Additional
material properties and physical headset checks remain open.
[Legacy avatar preview evidence](validation/vrm0-view-20261205.json)

Desktop VRM 1.0 first-person and look-at authoring supports inherited
and explicit mesh-node visibility, gaze type, head-local offset and all
four input/output range maps. Valid signed output scales survive import.
The native project preserves unrelated source fields, supports exact
Undo and composes with authored springs and constraints. Both export
modes preserve the accepted metadata and remap first-person node
identities. Desktop and OpenXR now preview both VRM 1.0 mesh policies
from the current viewport. Auto uses the actual current skin influences
and original head-node graph. The selected GPU draws visible spans while
keeping the authored mesh and material streams intact. Save and stopping
the preview restore the exact authoring project. The VRM 1.0 head camera
uses the accepted head-local offset in the evaluated source pose. Native
OpenXR applies the first-person policy and keeps compositor eye poses and
room-scale tracking live. The desktop and OpenXR gaze preview follows the
viewer in the evaluated head frame. It applies the accepted signed bone
ranges independently to each eye and composes directional expressions
through the existing source-expression adapter. Unrelated morph weights
and ordered native Save stay exact. OpenXR also authors the same VRM 1.0
mesh flags, gaze type, head-local offset and four range maps through one
controller-owned draft. Apply is one undoable worker operation. Saving
preserves the accepted scene while editing, and both export modes carry
the applied settings. Broader material-expression support and
physical-headset acceptance remain open.
[OpenXR view authoring evidence](validation/vrm1-view-xr-edit-20261205.json)
[VRM gaze preview evidence](validation/vrm1-gaze-preview-20261205.json)
[VRM head camera evidence](validation/vrm1-head-camera-20261205.json)
[VRM first-person and look-at evidence](validation/vrm1-view-edit-20261205.json)
[VRM visibility preview evidence](validation/vrm1-visibility-preview-20261205.json)

The native VRM 1.0 viewport evaluates imported roll, aim and rotation
constraints from the authenticated source instance. GPU skinning, picking,
texture paint and weight brushes use the resulting pose. The editable pose
and immutable original graph keep their authority through Save, Open and
Undo.
[Native VRM node constraint evidence](validation/vrm1-constraint-preview-20261204.json)

Desktop VRM 1.0 authoring creates, edits and removes roll, aim and rotation
constraints on retained source nodes, including source, axis and weight.
The worker checks the graph before accepting a single undoable edit.
Native persistence retains the source and compatible spring edits, and
both VRM export modes remap the accepted constraints onto emitted source
nodes. Authoring new endpoint nodes and broader asset and hardware
qualification remain open.
[VRM node constraint authoring evidence](validation/vrm1-constraint-edit-20261205.json)

OpenXR adds and removes constraints using original source and destination
nodes, edits type, axis and weight, rebinds sources and restores the
imported graph. Controller drafts are immutable from the renderer, consume
concurrent history actions and discard on focus or owner tracking loss.
Save keeps an open draft and serializes the accepted project. Apply yields
one undoable worker edit and passes the graph to both VRM export modes.
Physical headset and stylus acceptance remain open.
[OpenXR node constraint authoring evidence](validation/vrm1-constraint-xr-20261205.json)

Projected Bake uses evaluated constraint geometry for eligible donors,
recipients and explicit cages. Freehand retopology uses the evaluated
guide for contact, first publication and reopening. The ordered native
workflow preserves authored transforms and poses and restores the original
scene exactly on cancellation or Undo. Broader typed normal-frame transfer
and reapplying a linked patch after changing the guide pose remain open.
[Constrained Bake and retopology evidence](validation/vrm1-constraint-projection-20261204.json)

Standard and Editable VRM 1.0 now carry spring bones and node constraints
through positive uniform avatar resizing. The detached exporter changes
portable model units and retains the original authoring state. Independent
geometry, spring and collider playback, schema validation and both frontend
export paths pass. Reauthoring after rest changes and reflected or
nonuniform physics placement remain open.
[VRM physics scale evidence](validation/vrm1-physics-scale-20261204.json)

Native VRM 1.0 spring playback resolves imported joints, center frames,
sphere and capsule colliders alongside original node constraints. DomeD
universal-menu and spatial-palette controls preview the selected avatar
through the mesh worker. The same preview also plays imported VRM 0.0
bone groups with the original first child, implicit branch traversal,
virtual leaf tails, and center-relative or world-space history. It keeps
the native project and Standard VRM export exact during playback. Live rig
editing during playback and wider device qualification remain open.
[Native VRM spring playback evidence](validation/vrm1-spring-preview-20261205.json)
[Legacy VRM spring playback evidence](validation/vrm0-spring-preview-20261205.json)

Desktop and OpenXR spring settings edit existing VRM 0.0 bone-group stiffness,
drag, gravity and hit radius, and individual sphere offsets and radii. The
instance keeps its original source bytes and untouched metadata. One Undo
restores the previous settings. Ordered Save, reopen, detached playback and both
VRM export modes use the accepted values. Physical headset tests remain open.
[Legacy spring authoring evidence](validation/vrm0-spring-edit-20261205.json)

Desktop and OpenXR structure authoring create and edit VRM 0.0 bone groups
and collider groups using original node IDs. The editor can add and remove
roots and spheres, set the center and attachment, and link or remove groups.
New roots keep the original recursive child order and avoid overlaps with
existing branches. Collider-group deletion remaps surviving IDs. Native Save,
Undo, playback and both VRM export modes carry the accepted graph. Desktop
authoring also edits bone-group comments. New source nodes, nonuniform
physics placement and physical device validation remain open.
[Legacy spring structure evidence](validation/vrm0-spring-structure-20261205.json)

The desktop VRM 1.0 spring editor changes existing joint parameters and sphere
or capsule geometry. Ordered Save, reopen, Undo and Restore original preserve
the original instance, skin, mesh and paint. Both export modes remap the edited
records into the portable graph, and Editable VRM retains the original source
and exact authored subset.
[VRM spring editor evidence](validation/vrm1-spring-edit-20261205.json)

Desktop structure authoring builds VRM 1.0 chains from original node paths,
supports individual joint insertion and removal, and assigns the evaluation
center, collider attachments, groups and memberships. Authored groups leave no
dangling reference after deleting a collider or group. New graphs save and
export on avatars with no original spring extension. Cross-runtime behavior
for cyclic collider dependencies remains open.
[VRM spring structure evidence](validation/vrm1-spring-structure-20261205.json)

Desktop and OpenXR VRM 1.0 structure authoring add, move and remove an
endpoint in the original terminal joint's local frame. The native archive
retains the endpoint and the original source container. The detached solver
uses the extended chain, and spring settings include the newly simulated
joint. Both portable exports emit the endpoint as a meshless child and
apply the avatar's uniform model-unit scale to its translation. Physical
headset qualification remains open.
[VRM spring endpoint evidence](validation/vrm1-spring-endpoint-20261205.json)

Desktop and OpenXR VRM 0.0 structure authoring also extend existing
terminal leaves. The source-order traversal presents leaves under their
first owning group. The edited leaf follows the new child in preview and
both exports. The original bone roots, first-child choices of other joints
and implicit tips elsewhere in the group retain their provenance. Removing
a root retires its obsolete endpoint records. Native Save, reopen and Undo
retain the accepted endpoint per source instance. General-purpose source-node
authoring and physical device validation remain open.
[Legacy endpoint evidence](validation/vrm0-spring-endpoint-20261205.json)

OpenXR Spring structure uses the same source-node and geometry checks as
desktop. It creates chains, colliders and groups, edits joints and memberships,
rebinds nodes and removes records while preserving valid links. Saving during
the draft preserves the original accepted scene and leaves the draft visible.
Apply is undoable and both VRM export modes carry the new graph. XR record
renaming and physical headset qualification remain open.
[XR spring structure evidence](validation/vrm1-spring-structure-xr-20261205.json)

The native OpenXR palette now stages VRM 1.0 joint and collider parameter
edits on the original instance. The owner chooses a target and field,
changes collider shape, and adjusts values with coarse or fine steps.
Apply publishes one worker transaction. Cancel, stale source selection,
focus loss and tracking loss discard the draft. Native Save and both VRM
exports carry the accepted values. Physical headset qualification remains open.
[XR spring settings evidence](validation/vrm1-spring-settings-xr-20261205.json)

The VRoid creator uses its saved shaped skeleton and the same collider
refit in native playback and Standard VRM export. Hardware skinning
displays the solved pose from the shared desktop and XR command. Generated
grooms can select the avatar's preview. Embedded source data and the
authored pose survive Save and reopening. Physics reauthoring after
separate rest-skeleton edits and scale behavior across legacy consumers
remain open.
[Shaped VRoid spring playback evidence](validation/creator-spring-preview-20261205.json)

1. Integrate the existing import/retopology/rig/deformation kernels into complete
   desktop/XR workflows and continue remeshing/baking, masks/symmetry/resolution,
   local meshing and durable editable topology. Preserve the implemented sculpt
   layers, recovery and scene-v4 data rather than treating them as absent.
2. Extend spatial menus to the complete document and authoring workflows,
   including error/status feedback and recovery entirely in the headset.
3. Integrate native surface processing, remaining painting tools/baking, humanoid rigging
   and weight solving, then complete the named plugin-equivalent workflows.
4. Complete full glTF/VRM and real accelerator implementations/validation.
5. Verify sustained use on physical controllers, headset and spatial stylus,
   including device reconnect and runtime session-loss recovery.

These are sequencing notes, not reductions of the original goal.

Recovery milestone: native durable service and Document checkpoint/discovery/restore integration are implemented with immutable snapshots and save-boundary cleanup. Desktop/XR controls and transaction tests are under final validation; this does not complete the sculpt or full VR workflow requirements. Native static import, cleanup, BVH and closed-shell voxelization and avatar kernels are in the build; interactive import and rig authoring remain pending.

## Additional user specification — 2026-10-30

The full acceptance details are preserved in
[ADDITIONAL-REQUIREMENTS-2026-10-30.md](ADDITIONAL-REQUIREMENTS-2026-10-30.md).
These extend the original matrix; all unfinished original rows stay required.

| Additional requirement | Current status | Required completion evidence |
| --- | --- | --- |
| Wings3D-referenced polygonal edit mode | Shared native/controller vertex/edge/face workspace, stable N-gons, ordered worker acceptance, exact local/global history, and retained sculpt and evaluated source are integrated. Refined glTF core PBR converts with editable corner colors or prepared layers and conventional baked contributions that Clear Bake can remove. Independently sampled materials, richer primitives, nonplanar operations and physical production workflow remain incomplete | Editable vertex/edge/polygon topology, practical topology tools, persistence, exact history/data handling and FLTK/XR workflows |
| Individual mesh hiding and held-mesh ghosts | Native visibility, physical holding, GPU ghost transforms and exclusive edit authority are integrated. Direct touch/ray multiselection and an XR hierarchy retain18% unselected opacity;250 Release/nine selected sanitizer suites,24 native menu and separate Arc/loader checks pass. The user accepted the physical selection interface on2026-10-31; full holding/authoring production workflows and device evidence remain required | Correct translucent view plus mutation/input guards, preserved object visibility/material/locks, controller/desktop holding and cancellation/stale-job checks |
| VRoid-only humanoid bases | Only verified CC0 VRoid female/male bases are offered/shipped; compiled MakeHuman geometry/converter removed and legacy command disabled. Existing authored legacy projects retain load/export; native creator/compact GUI and legacy preservation fixtures pass in the integration candidate | Only VRoid base meshes shipped/offered, native creator workflows and independently verified legacy project load/export without the removed mesh data |
| Standard FBX and OBJ import options | Native ufbx static OBJ/FBX conversion and immutable original/resource capture are integrated with Scene11; supported textured OBJ worker transactions preserve exact source/pixels/history. Shared FLTK/XR options, large-mm metre conversion and atomic browser/chooser admission now integrated and tested. Prepare editable texture atlas adopts eligible static OBJ and FBX material assignments as independent paint fields on one mesh. Native projects and Editable GLB restore captured source resources, material membership and layers. Standard GLB exports separate material primitives. Private generated flat/smooth FBX morph-normal endpoints now have matching native/GUI/consumer proof (FBX-MORPH-GENERATED-NORMALS.md); broader affine/skin/morph/material cases remain required | Format-aware options, units/axes/materials/UV/deformation conversion, original-source provenance, undo/cancel and independent native/GUI/interoperability fixtures |

## Additional user specification — 2026-11-02: controller spatial drawers

Implement spatial **drawers** for tools, functions and selections as
interactive trays mounted on the controllers.
Streamline XR interaction so frequent operations can be accessed directly,
without repeatedly navigating multiple levels of menus in the existing native
C++20 FLTK/OpenXR application.

The accepted selection interface and current joystick menus are the interaction
baseline. Trays share the immediate implementation milestone with spatial node
editing and history, ahead of live headset tests.

| Additional requirement | Current status | Required completion evidence |
| --- | --- | --- |
| Controller-mounted spatial tool/function/selection drawers | Mounted Tools, Functions and Selection trays integrated. Tools exposes current sculpt, mask, texture-paint, weight-paint, polygon and retopology commands. The polygon and retopology trays preserve the draft and route History locally, with guarded Apply and Discard. Functions opens the existing native UV editor on eligible meshes. Native controller and hardware-rendered synthetic OpenXR tests exercise direct access and selection handoff. Physical usability is pending. [Tray evidence](validation/spatial-workspace-20261209.json) · [Context-aware tools](validation/spatial-tools-20261209.json) · [Topology trays](validation/spatial-topology-trays-20261209.json) | Interactive spatial trays on the controllers; discoverable opening/closing and direct tool, function and selection interactions; fewer nested-menu steps in representative XR workflows; visible active/selected state; no unintended scene stroke when entering/leaving a tray; preserved cancellation, focus/tracking-loss handling and edit authority; native/controller and physical-headset usability evidence |

The trays must use the existing shared document commands and respect DomeD
appearance, bitmap text, universal-menu and keybinding conventions where viable.
Specific tray layouts and controller bindings remain design work for that phase.
The mounted Selection tray now displays the shared hierarchy directly, with
paging, group expansion, active and partial selection, and hidden and locked
status. Trigger release over the same row commits the selection. Grip plus
trigger or the Multi-select toggle changes membership across pages. Select
visible, Clear selection and ghosting work without leaving the tray. The
floating hierarchy shares selection and expansion with the controller tray.
[Mounted selection evidence](validation/spatial-selection-drawer-20261209.json)

**Sculpt with tray** lets the same controller workflow change sculpt and
mask brushes, then use the pressure-sensitive controller tip past the panel.
The existing brush path uses the selected GPU while the tray remains mounted.
A tray press cannot start a brush stroke. Crossing the panel, losing tracking
or closing the tray rolls back an unaccepted stroke. A released stroke enters
document History and uses the ordinary Save queue.
[Mounted sculpt evidence](validation/spatial-mounted-sculpt-20261209.json)

**Paint with tray** keeps the texture Tools mounted through channel and layer
changes and pressure-sensitive contact strokes. The existing scene and texture
field leases protect the paint target. A panel press remains captured until
release. A held stroke cancels on panel crossing, focus or tracking loss, or
tray closure. The Save control queues behind an accepted worker stroke and
keeps its position when the worker finishes.
[Mounted texture paint evidence](validation/spatial-mounted-texture-paint-20261209.json)

**Direct select** keeps the Selection tray mounted while either controller
points at or touches a visible mesh. A scene pick previews on press and
commits on release over the same target. Crossing the panel, losing the ray
or invalidating selection authority cancels the gesture. Multi-select and
grip modifiers apply to both scene picks and hierarchy rows. Nodes opens the
matching mesh card even on another graph page.
[Mounted Direct Select evidence](validation/spatial-selection-direct-20261209.json)

**Isolate active** in the mounted Selection tray uses the native held-object
permissions to keep just the active mesh editable. Other visible meshes
remain partially transparent, including the rest of a multi-selection.
Isolation exits direct selection to prepare for editing, and **End isolation**
restores editing based on the current selection and ghosting setting. Both
use trigger-release confirmation against the same target and authority.
Isolation starts on a visible, unlocked, editable mesh and changes editing
permissions for the duration of the hold. [Mounted isolation evidence](validation/spatial-selection-isolation-20261209.json)

A confirmed Selection row opens the matching object or group when the user
switches to Nodes. The graph shows the card's page and keeps the existing
viewport selection. Locked references open in inspection mode. A newer
selection redirects the handoff to its active mesh. The hardware-rendered
OpenXR fixture selects across pages, edits only the chosen mesh, undoes and
redoes the move, groups the set and saves the authored result.
[Selection to Nodes evidence](validation/spatial-selection-node-handoff-20261209.json)

Nodes exposes document Undo, Redo and Save beside the graph. The controls
use trigger-release confirmation against the captured document state and
cancel on tracking loss or an intervening edit. Undo and Redo keep the tray
mounted and focus the restored mesh and group when the active card changes.
Save uses the existing ordered native queue and identifies the recovery
destination for an untitled project. History retains full state and branch
browsing.
[Nodes document controls evidence](validation/spatial-node-document-20261209.json)

History provides direct access to the native project browser through
**Projects**. Back keeps the current timeline or branch and the return to
its originating object graph. Closing the browser and remounting gives the
same return while the accepted content stays the same. A successful Open
rebuilds Nodes from the loaded project on the same controller.
[History Projects evidence](validation/spatial-history-projects-20261210.json)

For an untitled project, History indicates when its manual recovery Save
finishes. Projects opens the folder and selects the file from that completed
write. Review and confirmation keep the existing dirty-scene and file
identity checks. If the file is absent, the browser reports it and leaves
the other files unselected.
[Untitled project reopen evidence](validation/spatial-history-recovery-project-20261210.json)

**Save current** keeps the Projects listing and updates the saved file's
identity when the active browser still matches the save request. Open
reviews that committed file through the normal confirmation and rejects
subsequent replacements on disk.
[Save current and Open evidence](validation/spatial-save-review-20261210.json)

The layer, shape-key, joint and material graphs expose the same guarded
document commands. History restores the appropriate active card and page in
the current graph. When editing the active mesh, history that changes it
opens the restored scene card. If an inspected graph disappears, its mesh
opens as a scene card. Save from a read-only inspector
preserves the current edit target and uses the same native ordered writer.
[Object graph document controls evidence](validation/spatial-object-node-document-20261209.json)

Functions stays mounted for an accepted retopology Apply and can open
while a released weight-paint stroke prepares its result. Save when ready
uses the native ordered queue for that exact result. Cancelling retopology
preserves the mounted draft and accepted source. A completed Apply leaves
the document controls mounted and labels the edit in History, and accepted
weight strokes have their own History entry. The synthetic retopology fixture
waits for the rendered draft controls through Face, Undo, Redo and Apply,
then verifies the actual native patch and retained painted source on disk.
[Controller authoring and Save evidence](validation/spatial-ordered-authoring-20261209.json)

Functions also stays mounted while polygon Apply runs. Ordered Save binds
to that polygon worker's accepted result. Cancel work keeps the exact draft
and leaves its queued Save unwritten. Apply and Discard return directly to
the document controls. History names the accepted edit **Apply polygons**.
[Mounted polygon Apply and Save evidence](validation/spatial-polygon-apply-20261209.json)

**Nodes → Polygons** opens the native polygon draft for the active editable
mesh and keeps Tools mounted while it prepares and during scene picking. Aim
past the panel to select components and preview or commit moves on the mesh.
Tray presses stay captured until release. A move preview cancels when the ray
crosses the panel or tracking is lost. Apply and Discard return to the same
card, group and transform mode. Retained-source choices reuse the existing
confirmation and require both participating controllers through confirmation.
[Mounted picking and move evidence](validation/spatial-mounted-polygon-picking-20261209.json) · [Nodes polygon evidence](validation/spatial-node-polygons-20261209.json)

**Functions → Retopology** mounts Tools as the reference prepares. Off-panel
trigger presses use the controller tip and the existing snap distance to
place, move, or extrude on the guide. Panel presses stay captured. Crossing
the panel or losing tracking cancels the exact preview. Draft History keeps
the projected points and edges editable, and Apply or Discard restores the
ordinary Functions controls. [Mounted retopology evidence](validation/spatial-mounted-retopology-20261209.json)

**Nodes → Retopo** uses the same mounted draft for the active editable guide.
Apply brings the accepted patch into focus on its graph page. Discard restores
the originating guide, group scope, page and transform mode, including when a
suspended draft is discarded. Ordered Save and document Undo and Redo follow
the accepted patch. [Retopology node evidence](validation/spatial-node-retopology-20261209.json)

After **Functions → Edit UVs → Apply**, the mounted Functions tray offers
ordered Save and Cancel work during the UV paint transfer. Cancellation
returns the draft to its editor. A successful transfer updates the tray in
place and records **Edit UVs** for document Undo and Redo with the transferred
paint. The tray and editor require both participating controllers through
draft acceptance. [UV transfer and Save evidence](validation/spatial-uv-ordered-save-20261209.json)

**Nodes → Edit UVs** uses that same editor and worker for the active
editable mesh. It returns to the same group, card and transform controls,
and offers ordered Save and cancellation from the mounted Nodes tray during
transfer. A different or locked node remains available for inspection.
[Nodes UV evidence](validation/spatial-node-uv-20261209.json)

Mounted Files supports a named GLB or VRM export to the browsed folder.
The shared Unicode keyboard reviews the destination with the selected
format's suffix. Trigger release over the confirmation queues the accepted
scene on the native export worker. Atomic creation preserves occupied names
and verifies the scanned folder. The native project path and History stay
available for continued authoring and Save.
[Named export evidence](validation/spatial-named-export-20261209.json)

The Tools tray exposes the native logarithmic brush radius and the current
mode's mask strength, paint flow, or weight strength and target weight. A
tracked slider previews locally until release over the same control. Changes
to the source or the committed brush value discard a pending gesture. Mask
strength uses native sculpt history and project persistence. The other
sliders use shared tool settings.
[Mounted brush slider evidence](validation/spatial-brush-sliders-20261209.json)

The mounted Functions tray opens the remesh controls for in-place sculpt
resolution, voxel creation and isotropic remeshing. Source changes discard
staged dimensions and pressed Apply gestures. The existing GPU workers
preserve the source, publish a named history entry, and support cancellation
and ordered native Save. Accepted results can open directly in Nodes.
[Mounted remesh evidence](validation/spatial-remesh-tray-20261209.json)

**Nodes → Remesh** uses the same worker and settings for the active mesh.
Back restores the card and group scope. Apply keeps the card for in-place
resolution or focuses the derived mesh on its actual graph page. If the tray
was closed, only its own accepted worker result can change the return card.
Cancel leaves the staged dimension intact and retires its dependent Save.
[Nodes remesh evidence](validation/spatial-node-remesh-20261209.json)

Functions also mounts the native plane-cut draft. It exposes tracked hand
placement, side and cap options, the shared parameter editors, local
history, and guarded Apply and Discard. Cancelled work leaves the draft
editable. Ordered Save follows the accepted cut. The result retains the
original source and selects the derived shell for further work in Nodes.
[Mounted plane-cut evidence](validation/spatial-cut-tray-20261209.json)

**Nodes → Plane cut** binds that same draft to the active card. The cut
controls, parameter editors and local History keep the return point.
Apply focuses the shell inside the cut group, including after a closed tray
reopens. Discard restores the original card, group and transform mode.
Cancel work retains the staged preview and retires its dependent Save.
[Nodes plane-cut evidence](validation/spatial-node-cut-20261209.json)

The mounted Functions and sculpt-layer node trays expose the native
procedural detail tool. A source-scoped draft stages the projection face,
pattern, grid, coverage, world depth and seed. A guarded Apply generates a
new sculpt layer through the selected GPU backend. Cancellation leaves the
original sculpt intact, ordered Save follows the accepted result, and the
layer graph exposes the generated layer for ordinary edits. Apply from
Sculpt layers focuses the result on its actual page and retains the staged
settings for another pass on that source. If the tray was closed while
Apply finished, reopening restores the result card. Undo and Redo follow
the original and generated layers on their respective pages. Changing the
active mesh discards a pending Apply and returns to the original layers for
inspection.
[Mounted sculpt detail evidence](validation/spatial-detail-tray-20261209.json) · [Layer graph handoff evidence](validation/spatial-layer-detail-return-20261209.json)

The mounted Files tray opens the verified recovery catalog with paging,
selection, a separate confirmation, cancellation before publication, and
Save for the current project. Refresh invalidates any held confirmation.
Restores open as untitled projects with distinct quick-save paths. The
same controller shows fresh Nodes after the verified copy is published.
[Mounted recovery evidence](validation/spatial-recovery-tray-20261209.json)

The mounted Files tray can also open native projects. It uses the shared
bounded directory scanner and native scene worker, validates the selected
file and current scene through confirmation and loading, and requires Save
before opening another project over unsaved work. Successful opens adopt the
selected path for ordinary Save and reset document history for the newly
loaded scene. The controller holding the Projects tray continues in Nodes from
the accepted scene, with input armed after both hands release. Open and
Recovery return only to the tray that issued the worker request and stayed
mounted through publication.
[Mounted project open evidence](validation/spatial-project-tray-20261209.json) · [Open and Recovery handoff](validation/spatial-open-recovery-handoff-20261209.json)

The same Projects tray creates a fresh clay sphere or empty sculpt through
the native project worker. Creation requires a clean source document and a
trigger release over the chosen starter. Changes to source authority,
tracking loss during selection and worker cancellation preserve the
previous document. Each starter has fresh Nodes and history and a unique
native Save destination. Creation returns directly to a fresh Nodes view
whose inputs arm after both hands release. A closed or untracked tray stays
closed. The native and synthetic controller session can continue from project
creation through Selection, Nodes, History, and Save.
[Mounted project creation evidence](validation/spatial-new-project-20261209.json) · [Continuous controller session](validation/spatial-continuous-project-20261209.json)

The mounted Projects tray also saves the current native scene under a new
Unicode filename in the browsed folder. A separate destination review and
trigger release authenticate the current scene, tracked controller and
directory scan. The ordered file worker creates the archive atomically
without overwriting an existing entry. Success adopts the new path for
ordinary Save and retains scene history.
[Mounted named-save evidence](validation/spatial-project-save-as-20261209.json)

The image projection tray provides a direct PNG browser, stencil and image
controls, projection parameters and tracked placement using the native
projection tool. **Paint on mesh** arms the active editable object, material
field, paint layer and image settings. The controller can paint past the
panel while it stays mounted. Crossing the panel, closing the tray, losing
tracking or changing the target cancels a held stroke. A released stroke uses
the native paint worker. The tray exposes ordered Save and exact document
Undo and Redo for the accepted paint.
[Projection workflow](IMAGE-PROJECTION.md) · [Mounted paint evidence](validation/spatial-projection-paint-20261209.json)

Projection image filtering uses the selected device for color, scalar
paint and stencil coverage. One decoded image upload serves the gesture.
The host retains material visibility checks and the authoritative sparse
layer merge. Device failure rejects the edit without substituting a
host filter. [Projection device evidence](validation/projection-device-filter-20261209.json)

The texture-set tray offers direct paged field selection, native
material-visible face picking alongside the mounted controls, and field
creation and assignment. Selection captures the stable field ID and its
document revision until release. Membership commands also check the exact
picked faces, mesh and active field at trigger release. The tray can cancel
its own repack or queue a Save for its accepted result. Cancellation keeps
the staged faces and retires the dependent Save. From Materials the accepted
edit returns to the resulting field on its page. Named History entries and
the graph's Undo and Redo preserve native membership and editable paint.
[Texture-set tray evidence](validation/spatial-texture-set-tray-20261209.json) · [Material membership evidence](validation/spatial-material-membership-20261209.json)

## Private VRM1 first source/export route (2026-11-03)

The isolated eec7753 continuation implements and qualifies the guarded source-only
VRM1.0 route in VRM1-SOURCE-EXPORT.md. Its explicit painted/frame/HDR/initial-UV/
constraint/physics/fitted-version limitations remain required full-goal work.
This component and its appended parsed DTO ABI require coherent root integration;
none of its selected scopes are an all-suite or full VRM1 completion claim.

The subsequent private fc56265 integration now has fresh coherent CPU535-command
build, selected Release28/SAN18 and native/image/replay/schema evidence in
VRM1-COHERENT-INTEGRATION.md. Root vendor all-target builds now pass on a
frozen copy (build-only; see validation/VRM1-VENDOR-BUILDS.json). Full V1/physics/
HDR/painting and broader workflow requirements stay
open. This is not an all535-test or full-goal completion claim.

VRM1 expression preflight repair is independently qualified on public0b6 matching support: source-material Rim relevance is collected during existing scan, no-relevant rejection precedes role work, exact old poll/image/work bounds unchanged. Registered unused-material/foreign-Rim controls and complete affected fault/Cancel/native worker suites R/S pass, plus matching actual normal/compact FLTK smoke. One product TU, no new layout/schema/domain admission; current37/Normal and remaining full-VRM requirements stay separate. Evidence: VRM1-EXPRESSION-PREFLIGHT.md/JSON.

## Additional user specification — 2026-11-11: spatial nodes and history

Read [ADDITIONAL-REQUIREMENTS-2026-11-11.md](ADDITIONAL-REQUIREMENTS-2026-11-11.md).
Spatial editing and history share the immediate implementation milestone with
controller trays, ahead of live headset tests.

| Additional requirement | Current status | Required completion evidence |
| --- | --- | --- |
| Spatial node-based editing/history | The mounted Nodes tab creates native groups and shows real object and group cards with editable layout, translation, rotation, uniform scale and parent connections for eligible native nodes. Cards name off-page parent references and provide direct parent and child navigation. Parent picking works across the group pages while preserving the node's world placement. One- and two-controller gestures preview and apply transforms on objects or groups in one history entry. The History tab pages through retained document states and jumps to an earlier or later state in one transaction. Cards identify the edit, current state and saved state. Native and Editable GLB retain the accepted layout and transforms with geometry, paint and other authoring state. Physical usability is pending. [Graph evidence](validation/spatial-nodes-20261209.json) · [Transform controls](validation/spatial-node-transforms-20261209.json) | Interactive spatial editing nodes and history inspection/navigation using controllers; clear connections/parameters and active state; native persistence and exact Undo/Redo/cancel/save/source-authority safeguards; no unintended scene edits during graph focus; native/controller and physical-headset usability evidence |

The History tray retains the six newest alternate tips and their forks, and up to 128
intermediate checkpoints for the open document. A divergent edit moves the
discarded Redo path into **Branches**. **Browse** pages through its retained
states in edit order. A controller can restore any retained state as one
undoable edit. Partial Redo removes its accepted prefix from the discarded
path and advances the fork. **Fork** restores the shared scene and selection
from the last Undo or Redo before the divergence, including after the branch's
intermediate checkpoints expire. Branch tips retain the selection at the
point the path was abandoned.
Intermediate batch-edit checkpoints retain the selected endpoints recorded
by the edit. Restoration, Undo and Redo carry the active object and selection
for the chosen edit, including an explicitly cleared selection. Detached
sculpt and paint strokes use the same history transaction and archive Redo
when they diverge from an earlier state. Ordinary Save and recovery write
the accepted scene. Broader node
types and physical usability remain open.
[Branch browsing evidence](validation/spatial-history-branch-states-20261209.json) · [Fork restoration evidence](validation/spatial-history-forks-20261209.json) · [Selection restoration evidence](validation/spatial-history-selection-20261209.json) · [Native stroke history evidence](validation/spatial-native-history-20261209.json)

Nodes directly appends a native clay sphere or empty sculpt at the scene
root or inside an ordinary group. The chosen destination and scene
authority are checked on trigger release and worker publication. The
worker supports cancellation and ordered Save. Success opens the created
object in its graph scope and records an Add sculpt transaction with exact
Undo and Redo for the scene and shared selection.
[Mounted sculpt creation evidence](validation/spatial-add-sculpt-20261209.json)

A parent choice in Nodes takes effect on trigger release over the same
eligible destination card. Releasing away or losing the pointing controller
preserves the graph and its history. Changing edit authority cancels the link
request. This confirmation covers both individual nodes and selected batches.
Closing the tray or losing its holder's grip tracking preserves the
authenticated source and browsed destination page. A held destination is
cleared on remount and requires a fresh confirmation. Changing the scene or
batch selection invalidates the parked link. Escape returns to the
original graph view.
[Parent-link handoff evidence](validation/spatial-parent-link-handoff-20261210.json)

The mounted filename keyboard updates both eyes on repeated keypresses with
stationary aim.
[Parent confirmation and stationary keyboard evidence](validation/spatial-parent-release-20261209.json)

Mounted **Ungroup** dissolves one eligible native group and promotes its
direct children to the reviewed parent. It preserves nested groups, mesh
paint, card placement and exact affine world placement. Trigger-release
confirmation checks the scene and edit authority. The worker supports
cancellation and ordered Save, and successful publication records one
**Ungroup** transaction with exact Undo and Redo. [Mounted ungroup evidence](validation/spatial-node-ungroup-20261209.json)

An intentional close or brush handoff preserves tray navigation for the next
open. Either hand can mount the tray. Its graph and selection controls
rebuild from the current document. Opening History after editing follows the
accepted timeline. A changed active object drops the previous object editor.
Closing cancels pending gestures, and the original trigger remains captured
until release. Focus loss, reference-space reset and project replacement
invalidate the remembered location.
[Tray reopening evidence](validation/spatial-tray-location-20261209.json)

Nodes has a numeric keypad for Move, Rotate and Scale. An individual object
or group accepts local position, ordered rotation offsets and uniform scale.
Multi-selection accepts world-space offsets and uses the shared centre
for rotation and scaling. Holding Apply previews valid placements through
the existing GPU draw packets. A tracked release over the same button
commits one undoable transform transaction. Save during the preview
writes the last accepted scene. Invalid input,
off-target release, stale authority and tracking loss preserve the accepted
scene. Native and Editable GLB archives retain the committed transforms
and their paint.
[Numeric entry evidence](validation/spatial-node-values-20261209.json) · [Numeric preview evidence](validation/spatial-node-value-preview-20261209.json)

Object nodes open a scoped layer graph for sculpt and paint stacks, including
the active field of a texture-set mesh. Named cards expose stable layer
selection, visibility, opacity and sculpt locks through native commands.
Layer and field ownership, held isolation and tracking changes are checked
before edits. A named confirmation exposes deletion for eligible sculpt
and paint layers, including the active field of a texture-set mesh. The
worker supports cancellation and ordered Save. Undo and Redo restore the
exact layer data and active layer, and other material fields retain
their original paint.
[Layer graph evidence](validation/spatial-layer-nodes-20261209.json) · [Deletion evidence](validation/spatial-layer-delete-20261209.json)

Sculpt layer composition uses the build-selected GPU for visibility,
opacity, deletion and resolution changes. The device sums sparse terms in
layer order with binary64 rounding and returns the clamped field scalars.
The host retains archive validation and a headless reference path. A
cancelled or failed device edit keeps the prior field and layer state.
[Sculpt layer composition evidence](validation/sculpt-layer-composition-20261209.json)

Layer edits limit GPU composition to the edited layer's support, share
untouched voxel pages and preserve cached sample bits outside the change.
The authenticated geometry journal supplies changed regions to the local
surface extractor. Resolution changes still compose the complete field.
[Local composition evidence](validation/sculpt-layer-local-compose-20261209.json)

The oneAPI sculpt backend explicitly optimizes the GPU image in every host
build profile. On UHD 770 the host Debug object and the instrumented host
build execute bit-exact layer composition with that GPU image. The paged
fault test requires exact state after rejected edits and exact committed
geometry and history after recoverable optional allocations.
[Backend and allocation evidence](validation/uhd-sculpt-verification-20261209.json)

Visibility toggles, the strength shortcut and deletion queue a detached
sculpt field on the document worker. The mounted layer graph continues to
track the controller and offers cancellation and ordered Save. Successful
edits publish one named history entry.
[Layer worker evidence](validation/spatial-layer-worker-20261209.json)

Continuous sculpt opacity previews run on the mesh worker, with one pending
value per slider session and no change to the authoritative scene, revision or
Undo history while dragging. The viewport can reuse the most recent complete
preview from the current session. Cancel or tracking loss restores the
accepted geometry. Apply publishes the chosen strength as one transaction
and returns to the originating layer card. Physical pacing remains open.
[Live opacity evidence](validation/spatial-opacity-preview-20261209.json)

Shape-key nodes expose direct selection, signed weights, native weight and
Mirror controls, and tracked sculpting on the named target. Create,
Duplicate and Capture mix use the existing document worker. Inactive and
locked meshes remain inspectable through their object cards.
Shape-key creation, duplication, capture and Mirror keep worker cancellation
and ordered Save available on the mounted shape graph. Shape-key operations
use named History entries. For edits made from the mounted graph, Undo,
Redo and alternate branches restore the recorded active key with the chosen
authored state.
[Shape graph evidence](validation/spatial-shape-nodes-20261209.json) · [Shape key History and Save evidence](validation/spatial-shape-history-20261209.json)

The mounted Shape keys graph previews the selected key's signed weight on
the mesh worker during a slider drag. The preview keeps the accepted scene
and History intact and uses the same rig evaluation as the authored edit.
Release over the slider queues one weight transaction. An off-target release,
tracking loss or a changed key or source discards the draft. Ordinary Save
uses the accepted scene during the drag. Save when ready waits for the
released edit and Undo or Redo restores its exact key and weight.
[Mounted shape weight evidence](validation/spatial-shape-weight-20261209.json)

Controls opened from mounted trays retain both the mounting and pointing
controller's authority. Losing either controller cancels the unconfirmed
control and requires both hands to release. Work already accepted by Apply
continues on its existing worker.
[Modal tracking-loss evidence](validation/spatial-modal-tracking-loss-20261210.json)
Controls opened from mounted trays use the tray's bitmap filtering at a
distance. The synthetic Wrist rotation replay checks the title and X axis
value in both eyes on Intel Arc A770 and UHD 770.
[Mounted control text evidence](validation/spatial-modal-legibility-20261210.json)

Mounted parameter panels outline a held confirmation. The same hand must
release on the same button to apply or cancel. Moving away disarms the press.
The opening hand can also confirm by clicking and releasing its thumbstick.
The release that restores the tray stays with the modal. Shape Mirror and
UV transfer expose Cancel work and ordered Save on their returning trays.
[Mounted control release evidence](validation/spatial-modal-release-20261210.json)

A confirmed pose rotation returns to the originating Joints tray while its
worker is active. The progress panel names the joint. The pending edit,
Cancel work and ordered Save stay available when transferring the tray to
the other hand. Completion restores the same joint and page. Cancelling
the work preserves the accepted pose and disarms a queued Save.
[Mounted pose worker evidence](validation/spatial-pose-work-20261210.json)

Worker-backed controls on object node pages restore the originating page
and retain Cancel work and ordered Save. Materials names the edited field
in its progress panel. History records material properties, paint grid
resizes, layer opacity and order, and MToon conversion with their actual
field, including edits to an unselected field.
[Mounted material worker evidence](validation/spatial-material-work-20261210.json)

A mounted UV transfer follows the controller currently holding its progress
tray. Loss of the opening controller leaves the pending transfer and ordered
Save in reach on the surviving tray. A cancelled transfer restores the exact
UV draft and tool to the live holder. Abandoning the tray while cancelling
retires the detached draft when the worker finishes and preserves the file.
[Mounted UV handoff evidence](validation/spatial-uv-handoff-20261210.json)

The shape weight slider prepares a display-only preview while the tray
captures scene input. The accepted mesh keeps its picking index. Skipping
the per-preview index approximately halves the publication time for the
294,912-triangle native test on both Intel GPUs. Release during the drag
outside the slider restores the exact authored surface. Physical interaction
and end-to-end rendering latency remain open.
[Shape weight pacing evidence](validation/spatial-shape-weight-pacing-20261209.json)

Rig joint nodes expose the authored bone hierarchy, including direct parent
and child navigation across pages. Named targets drive pose rotation and
weight painting through the same workers as the other editors. Locked rigs can
be inspected without retargeting the editable mesh.
[Joint graph evidence](validation/spatial-joint-nodes-20261209.json)

Material nodes show the selected mesh's named fields, shader models,
resolution and selected face membership count. The field graph opens
material controls, the linked paint layers and native membership editing.
Locked and inactive fields and their layers remain inspectable with the
editable target intact. Material selection, numeric edits, MToon conversion
and membership actions use the existing document workers.
[Material graph evidence](validation/spatial-material-nodes-20261209.json)

Controller-mounted Bake controls use the active mesh or material field and
page through named donors and cages. The tray supports ordered source
groups, normal offset, the existing projection and quality settings, job
progress and cancellation, and Save ordered after acceptance. Numeric controls
return to the originating tray page. Completed baking and clearing the baked
base use native scene history and preserve editable paint and donor geometry.
[Bake tray evidence](validation/spatial-bake-tray-20261209.json)

Controller parameter editors return to the originating tray page and scope
after Apply or Cancel. Worker-backed edits and UV paint transfer resume the
tray only after the matching accepted transaction and both controllers'
release. Document, target, draft and edit-authority changes cancel stale
returns. Focus, controller tracking and reference-space changes use the
existing workspace cancellation path.
[Parameter return evidence](validation/spatial-tray-return-20261209.json)

The controller Skin tray binds the active mesh or an explicit eligible
selection, transfers weights from a named donor and links to the rig joint
graph. Its settings use the native parameter editors. A transfer preserves
accepted geometry, paint and the donor rig. The native worker publishes a
batch bind as one document edit.
[Skin tray evidence](validation/spatial-skin-tray-20261209.json)

The mounted Rig Fit tray provides named landmark and bone-head selection,
tracked placement, world-space adjustment and fitting settings. It opens
from Functions or the active joint graph. The native worker fits a new
humanoid rig or edits the existing rest skeleton while retaining paint and
morphs. Acceptance enters document history and supports ordered Save.
[Rig fitting tray evidence](validation/spatial-rig-fit-tray-20261209.json)

The mounted Files tray uses the native folder scanner, import settings and
worker. Standard OBJ and FBX import preserve the existing mesh and paint
and produce separate undoable edits. The tray shows the destination before
export and exposes the eligible standard and editable formats. Native Save
and the Editable GLB authoring package retain the accepted project.
[Files tray evidence](validation/spatial-files-tray-20261209.json)

The spatial Avatar tray resolves the selected mesh or root to its source
avatar and lists its own parts. It opens the native VRM editors with the
pointing controller as owner. Apply and Cancel return to the same avatar
and preserve transaction history. The standard and editable VRM export
paths use the same selected instance.
[Avatar tray evidence](validation/spatial-avatar-tray-20261209.json)

The mounted Expressions page exposes the original VRM 1.0 preset and
custom catalog as paged, named cards. Continuous and binary weights use
the existing expression evaluator. Off-target release and tracking loss
disarm a held Apply. The accepted static pose uses ordinary History with
exact Undo and Redo, and the mounted tray supports cancellation and
ordered Save during acceptance. This workflow previews and applies the
avatar's existing expressions.
[Mounted expression evidence](validation/spatial-expression-tray-20261209.json)

The mounted binding browser matches original VRM node and morph identities
to live keys within the authenticated avatar instance. It reuses the same
mapping as static expression evaluation, including retained normal-frame
identities. Following a binding opens its exact part and key without a
scene edit. Expressions can open from the Shape keys graph and return to it
after Cancel or confirmed Apply.
[Expression binding navigation evidence](validation/spatial-expression-bindings-20261209.json)

The controller Create avatar tray exposes the bundled VRoid bases, all three
style presets and the desktop creator's 26 shape and color fields. Draft
adjustments leave scene objects and history untouched until Create. The
native worker appends one rigged avatar as one undoable edit and preserves
existing paint. The result opens the new Avatar instance and supports an
ordered project save. Copy style stages another avatar using the selected
creator group's controls. Physical controller usability remains pending.
[Creator tray evidence](validation/spatial-creator-tray-20261209.json)

The spatial graph's Manage node action uses the same controller keyboard as
VRM metadata to rename editable object cards and native group cards. Object
visibility and locking act on the selected card while preserving the active
editing target. Editable native objects support worker-backed duplication
and confirmed deletion. Rename and Delete confirmation expire when the scene
or edit authority changes. The accepted operations use named history entries,
exact Undo and Redo, and the normal project save path.
[Node management evidence](validation/spatial-node-actions-20261209.json)

Layer, Material and Shape key nodes open the shared Unicode keyboard for the
active sculpt or paint layer, material field or shape key. The native worker
publishes each label edit as one named history entry. Changing the active
selection, material field or scene authority discards a pending rename.
Native persistence retains the selected field, face assignments, paint
layers, sculpt samples, shape deltas and weights.
[Node naming evidence](validation/spatial-node-names-20261209.json)

The spatial graph shares its selected objects with native viewport selection
and ghosting. Object and group cards use same-card trigger release, show
complete and partial membership, and retain selection across graph pages.
The graph groups and reparents editable selections without changing world
placements. World-space step and tracked transforms apply about the mean of
the selected object origins, including native affine placements. Each edit
publishes atomically as one history entry. A change of selection or edit
authority discards pending gestures and parent choices.
[Spatial selection evidence](validation/spatial-node-selection-20261209.json)

Manage selected changes visibility and locks for the complete selection,
including mixed states. Duplicate and confirmed Delete require every member
to be editable. The file worker accepts each as one edit, preserving the
copied paint and relative world placement or removing exactly the
confirmed set. A changed selection disarms the confirmation. Undo and
Redo restore selection membership and active focus for both operations.
[Batch object management evidence](validation/spatial-node-batch-actions-20261209.json)
