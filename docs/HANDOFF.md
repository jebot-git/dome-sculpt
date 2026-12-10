# Dome Sculpt current handoff — 2026-12-10

The full production goal remains open. The Nov18
[assessment](PROGRESS-ASSESSMENT-20261118.md) preserves
the prior round's results and remaining goals. Earlier pause/resume records
below retain their dated scope.
Read [REQUIREMENTS.md](REQUIREMENTS.md) and the original
[HANDOFF-466ebd1.md](HANDOFF-466ebd1.md) for the complete scope. This concise file
replaces the accumulated checkpoint diary; all previous text is preserved,
byte-for-byte, in [the historical handoff](HANDOFF-HISTORY-20261117.md).
Update this current summary at milestones rather than prepending more history.

## Immediate milestone — controller trays and spatial nodes

Controller-mounted Tools, Functions and Selection, spatial node editing, and
History are the immediate implementation milestone.

1. Finish the mounted editing handoffs. Prioritize direct access to frequent
   actions and preserving the tray, node focus and editing target across hands,
   panels and history changes.
2. Qualify the integrated GPU Release build in native controller and
   hardware-rendered synthetic OpenXR tests. Exercise Selection → Nodes →
   History → Save and reopen, including cancellation and tracking loss.
3. Use that qualified build for the next live headset test. Check stereo,
   tracking, reach and text readability on both hands, then run the editing
   workflow. Follow the [XR acceptance steps](ADDITIONAL-REQUIREMENTS-2026-11-11.md).

**History** returns to the browsed Selection page or the originating Nodes
graph. An accepted restore can update the active target. A handoff keeps the
return route and clears the held Back action. On both Intel GPUs, the synthetic
replay lost tracking during Back, remounted the tray, recovered the Selection
page, undid and redid a node edit, returned to Nodes and cold reopened the
saved project byte for byte. All 53 native History selection checks passed
ten consecutive times. Scoped host sanitizers passed 261 checks across
History, Nodes navigation and joint editing. The Arc A770 oneAPI Release
passed all 28 focused tests, including 16 hardware-rendered synthetic OpenXR
cases. Physical headset acceptance remains pending.
[History return evidence](validation/spatial-history-return-20261210.json)

**Selection** keeps its browse page, revealed row and destination for
**Nodes** across Close and controller handoffs. A held Inspect or
selection press requires a fresh gesture. **Show active** sets Nodes to
open on the active mesh and keeps the selected members. A newer native
selection supersedes the destination. All 60 Selection checks and 46
Nodes selection checks passed ten consecutive Release runs and under
scoped host sanitizers alongside 68 tray-location and History checks.
The Arc A770 oneAPI Release passed all 181 selected tests, including
65 hardware-rendered synthetic OpenXR cases. Both Intel GPUs showed
the retained hidden-row marker in stereo and cold reopened the
unchanged project. Physical headset acceptance remains pending.
[Selection handoff evidence](validation/spatial-selection-handoff-20261210.json)

Mounted **Rename** retains its target, draft, caret and partial Unicode
entry across Close and controller tracking loss. **Use** commits only
on release over the key. **Back** and Escape discard the draft, and
changing the source invalidates it. The 21 node-name checks and 33
Manage node checks passed ten consecutive Release runs and under scoped
host sanitizers alongside 80 numeric node and History selection checks.
The Arc A770 oneAPI Release passed all 181 selected tests, including
65 hardware-rendered synthetic OpenXR cases. Both Intel GPUs drew the
remounted keyboard in stereo, kept the interrupted archive exact and
saved and cold reopened the same renamed project. Physical headset
acceptance remains pending.
[Name handoff evidence](validation/spatial-name-handoff-20261210.json)

**Recovery** keeps the catalog page, selected checkpoint and Files return
path across controller handoffs. A refreshed catalog invalidates the
previous row. Remount clears the unconfirmed review, and a confirmed
restore can be cancelled from the other hand. A restore that finishes
while closed opens in Nodes on remount as an unsaved project.
All 40 Recovery checks passed ten consecutive Release runs and under
scoped host sanitizers alongside 86 Projects, Save As and New Project
checks. The Arc A770 oneAPI Release passed all 181 selected tests, including
65 hardware-rendered synthetic OpenXR cases. Both Intel GPUs drew the fresh
review and saved and cold reopened the exact checkpoint bytes. Physical
headset acceptance remains pending.
[Recovery handoff evidence](validation/spatial-recovery-handoff-20261210.json)

**Export** keeps the format, format page and output folder when the tray
closes or the holder loses tracking. The regular Export button queues a
write on release over the button. An interrupted filename review requires
a fresh confirmation. A confirmed export shows its own destination and
cancellation state on the other controller. It can finish while closed.
Back from a VRM export returns to the originating avatar and part.
All 48 Files checks and 87 Avatar checks passed ten consecutive Release
runs and under scoped host sanitizers alongside 72 Import and History
selection checks. The Arc A770 oneAPI Release passed all 180 selected
tests, including 65 hardware-rendered synthetic OpenXR cases. Both Intel
GPUs showed the controller handoff in stereo, wrote byte-identical GLBs
and cold reopened the same project. Physical headset acceptance remains
pending.
[Export handoff evidence](validation/spatial-export-handoff-20261210.json)

**Projects** keeps the folder, page and selected file when the tray closes
or the holder loses tracking. The other hand can cancel a confirmed Open.
If Open finishes while the tray is closed, remount opens Nodes in the loaded
scene. Save current refreshes the selected file's identity while closed.
Back returns to the same History branch and originating node editor.
All 48 Projects checks passed ten consecutive Release runs and under scoped
host sanitizers alongside 38 Save As and New Project checks. The Arc A770
oneAPI Release passed all 177 selected tests, including 65 hardware-rendered
synthetic OpenXR cases. Both Intel GPUs showed the browser handoff in stereo
and cold reopened the same project byte for byte. Physical headset
acceptance remains pending.
[Projects handoff evidence](validation/spatial-project-handoff-20261210.json)

**Connect parent** retains the original node or selected batch and the
destination page when Nodes closes or its holder loses tracking. Remounting
requires a fresh destination press and release. A changed scene or batch
selection invalidates the choice, and Escape returns to the original branch.
The 44 navigation and 21 batch checks passed ten consecutive Release runs.
Both fixtures and 26 tray-location checks passed under scoped host
sanitizers. The Arc A770 oneAPI Release passed all 177 selected checks,
including 65 hardware-rendered synthetic OpenXR cases. Both Intel GPUs
showed the remounted parent picker in stereo and reopened the same
reparented project byte for byte. Physical headset acceptance remains
pending.
[Parent-link handoff evidence](validation/spatial-parent-link-handoff-20261210.json)

The Nodes keypad keeps the same target, transform values and selected axis
when the tray closes or its holder loses tracking. A held Apply preview
rolls back and a fresh press is required after remount. Escape discards the
draft. A changed scene or selection invalidates it. All 38 numeric editing
checks passed in ten consecutive Release runs and under scoped host
sanitizers alongside 81 History and node-navigation checks. The Arc A770
oneAPI Release passed all 177 selected checks, including 65
hardware-rendered synthetic OpenXR cases. Both Intel GPUs drew the retained
keypad on either hand and saved and reopened the same affine edit byte for
byte. Physical headset acceptance remains pending.
[Numeric node handoff evidence](validation/spatial-node-value-handoff-20261210.json)

Texture paint and Image Projection keep a released stroke in its
originating tray across Close, Escape and focused grip loss. The other
controller can cancel the work or save its accepted result. If it
finishes while closed, the brush returns to the same field and layer.
Projection also restores the same image and settings. The 125 mounted
texture and 37 mounted projection checks passed ten consecutive Release
runs. Both fixtures and 39 image-tray checks passed under scoped host
sanitizers. The Arc A770 oneAPI Release passed all 177 selected checks,
including 65 hardware-rendered synthetic OpenXR cases. Both Intel GPUs
showed the remounted Projection tray in stereo and saved and reopened the
same project byte for byte. Physical headset acceptance remains pending.
[Paint stroke handoff evidence](validation/spatial-contact-paint-handoff-20261210.json)

Shape-key Tools keeps the released stroke on the same named key when the
tray closes or the holding controller loses tracking. The other hand can
remount and choose **Cancel work** or **Save when ready**. Cancel rejects
the dependent Save and restores the accepted preview and History. Work
can finish while Tools is closed, and remount restores the armed brush on
the same key. Changing keys while closed disarms it. The Arc A770 and UHD
770 exercised this handoff in synthetic stereo and reopened byte-identical
projects. All 89 native shape checks passed in ten consecutive Release runs
and under scoped host sanitizers, alongside 150 weight, paint-layer and
sculpt-mask checks. The Arc A770 oneAPI Release passed all 177 selected
checks, including 65 hardware-rendered synthetic OpenXR cases. Live headset
acceptance remains pending.
[Shape stroke handoff evidence](validation/spatial-shape-stroke-handoff-20261210.json)

Weight Tools keeps the original joint and accepted stroke available across
Close, Escape and focused grip loss. The other hand can recover **Cancel work**
and **Save when ready**. Remounting after the stroke completes restores the
brush on the same joint. A held stroke cancels when tracking is lost, and a
joint change while Tools is closed disarms the previous brush. The Arc A770
and UHD 770 saved and reopened the same project byte for byte. All 92 joint
and weight checks passed in ten consecutive Release runs and under scoped
host sanitizers, alongside 58 paint-layer and sculpt-mask checks. The Arc
A770 oneAPI Release passed all 169 selected checks, including 65
hardware-rendered synthetic OpenXR cases.
[Weight paint handoff evidence](validation/spatial-weight-handoff-20261210.json)

Texture-set layer edits in Tools keep the same **Cancel work** and
**Save when ready** across Close, Escape and grip tracking loss. If Add or
Next completes while closed, remounting keeps the brush on the accepted
layer in the original field. Hiding that layer or changing fields while
closed requires arming the brush again. History names each layer edit. The
Arc A770 and UHD 770 stereo replays, plus the private native Wayland DomeD
universal-menu workflow, saved byte-identical projects. All 58 focused
native checks passed under scoped host sanitizers and in ten consecutive
Release runs of each fixture. The 72 History checks also passed under
scoped host sanitizers. The Arc A770 oneAPI Release passed all 169
selected checks, including 65 hardware-rendered synthetic OpenXR replays,
after updating and rerunning the History fixture for the new label.
[Paint layer handoff evidence](validation/spatial-paint-layer-handoff-20261210.json)

Sculpt Tools retains the current brush across Close, Escape or focused grip
tracking loss when the object and layer still match. The other hand can recover
the same Fill, Clear or Invert mask job and its **Cancel work** and
**Save when ready** controls. If the job finishes while closed, the tray returns
to the original brush. An active object change while closed disarms it. Both
Intel GPUs saved and reopened the same project after remount and History Undo.
All 63 focused native checks passed under scoped host sanitizers and in ten
consecutive Release runs of each fixture. Nine mask and universal-menu checks
passed in a private native Wayland DomeD session. The Arc A770 oneAPI Release
passed all 167 selected checks, including 64 hardware-rendered synthetic
OpenXR replays.
[Sculpt mask handoff evidence](validation/spatial-mask-handoff-20261210.json)

Confirmed metadata, first-person and look-at, spring settings, springs and
colliders, and constraint edits return to progress controls in Avatar.
Close or focused tracking loss lets the other hand recover the same job
and its **Cancel work** and **Save when ready** controls. Completion
returns to the same part and page even if the tray was closed. Closing
the editor before Apply discards its draft. The first-person handoff
produced byte-identical saved and reopened projects and VRM exports on
both Intel GPUs. All 85 focused native checks passed under scoped host
sanitizers and in ten consecutive Release runs. The Arc A770 oneAPI Release
passed all 167 selected checks, including 64 hardware-rendered synthetic
OpenXR replays.
[Avatar Apply handoff evidence](validation/spatial-avatar-apply-handoff-20261210.json)

Expressions can remount a confirmed Apply after Close or focused grip
tracking loss. **Cancel work** and **Save when ready** follow the same job.
When work finishes while closed, remounting returns to the originating
Avatar part or Shape keys page. Cancel requires a fresh press after tracking
recovery. The oneAPI Release passed 155 selected Arc A770 tests, including 59
hardware-rendered synthetic OpenXR cases. Both Intel GPUs saved and reopened
the same posed project byte for byte. All 75 native avatar checks passed
under scoped host sanitizers, and the fixture passed ten consecutive runs.
[Expressions Apply handoff evidence](validation/spatial-expression-apply-handoff-20261210.json)

Image Projection retains the folder, page and in-flight file request across
Close or focused tracking loss. Cancel image load keeps the previous PNG
and library page. A successful load can finish while the tray is closed.
Tracking loss on either side of projector placement restores the last
accepted pose, and the other hand can reopen the image controls. A held
stroke interrupted by wrist loss leaves the brush disarmed on remount. The
oneAPI Release passed 153 selected Arc A770 tests, including 59
hardware-rendered synthetic OpenXR cases. Both Intel GPUs saved and reopened
the projected paint byte for byte. All 117 focused native checks passed under
scoped host sanitizers, and the three native fixtures passed ten consecutive
runs each.
[Image Projection handoff evidence](validation/spatial-projection-handoff-20261210.json)

Texture Sets keeps the picked faces, destination field and browsed page
through Close or focused tracking loss. The other hand can recover the same
assignment or creation worker and its Cancel and Save when ready controls.
When the operation finishes while closed, remounting opens the authored
field in the originating Materials or Texture Sets tray. The oneAPI Release
passed 143 selected Arc A770 tests, including 56 hardware-rendered
synthetic OpenXR cases. Both Intel GPUs reopened the material assignment
and spatial History replay archives byte for byte. All 50 focused native
checks passed under scoped host sanitizers, and both native fixtures passed
ten consecutive runs.
[Texture Sets handoff evidence](validation/spatial-texture-set-handoff-20261210.json)

Layers, Materials, Shape Keys and Joints restore the same accepted work and
its Cancel and Save when ready controls after Close or focused grip tracking
loss. A job that finishes while closed keeps the browsed page and active
target available on remount. A recovered controller must release a held
trigger before it can act on the tray. The GPU Release passed 143 selected
Arc A770 tests, including 56 hardware-rendered synthetic OpenXR cases.
Both Intel GPUs saved and reopened the same material project byte for byte.
All 279 focused native checks also passed under scoped host sanitizers.
[Object editor remount evidence](validation/spatial-object-edit-remount-20261210.json)

The UV progress tray can close or lose its holder's tracking while a transfer
is running. Either hand can recover the same worker's Cancel and Save when
ready. Cancel returns to the exact draft and tool on the new holder.
When a transfer finishes while closed, Nodes restores the original scoped
mesh and transform mode, or Functions restores the original tray.
The GPU Release passed 143 selected Arc A770 tests, including 56
hardware-rendered synthetic OpenXR cases. Both Intel GPUs saved and
reopened the same atlas byte for byte. All 81 focused native checks passed
under scoped host sanitizers, and both native cases passed 20 consecutive
runs.
[UV transfer remount evidence](validation/spatial-uv-remount-20261210.json)

Files keeps the browsed folder, selected file and page across
Close or focused tracking loss. Import confirms on release. Either controller
can recover the same worker's Cancel and Save when ready. When Files stays
mounted, Show imported focuses the new object in Nodes. An import that
finishes while closed reveals its node on remount. History names each import.
The GPU Release passed 142 selected Arc A770 tests, including 55
hardware-rendered synthetic OpenXR cases. Both Intel GPUs saved
byte-identical OBJ replay projects. All 63 focused Files checks passed
under scoped host sanitizers, and the import handoff passed 20 consecutive
native runs.
[Files import handoff evidence](validation/spatial-files-import-handoff-20261210.json)

Manage node keeps the inspected target or selected batch across Close and
focused tracking loss. The remounted tray clears unfinished confirmation
and recovers the same pending Delete, Duplicate or Ungroup controls.
When work finishes while closed, Nodes reveals the surviving or copied
object, or the children of the former group's parent. Undo and Redo
preserve the exact hierarchy, selected objects, affine placement and paint.
The GPU Release passed 140 selected Arc A770 tests, including 54
hardware-rendered synthetic OpenXR cases. Both Intel GPUs saved
byte-identical Delete and Ungroup replay projects. All 75 native checks
passed under scoped host sanitizers, and each of the three native cases
passed 20 consecutive runs.
[Node actions handoff evidence](validation/spatial-node-actions-handoff-20261210.json)

Add Sculpt retains its group destination across Close and focused tracking
loss. Either controller can recover the same worker's Cancel and Save when
ready. If creation completes with the tray closed, remounting opens the
new sculpt's page inside its group in Nodes. History restores both the
grouped sculpt and the original selection at the appropriate endpoints.
The GPU Release passed 140 selected Arc A770 tests, including 54
hardware-rendered synthetic OpenXR cases. Both Intel GPUs saved
byte-identical projects. All 29 focused native checks passed under scoped
host sanitizers, and the native handoff passed 20 consecutive runs.
[Add sculpt handoff evidence](validation/spatial-sculpt-creation-handoff-20261210.json)

The mounted Creator restores its draft on either controller and rolls back
unfinished slider changes. Create confirms on release. The other hand can
cancel or save the same worker's result, even if the worker finishes with
the tray closed. Open Avatar focuses the new group in Nodes. Copy Style
can close and remount while keeping its settings and its return to the
original avatar's parts page. This GPU Release passed 139 selected Arc A770
tests, including 53 hardware-rendered synthetic OpenXR cases. Both Intel
GPUs saved byte-identical avatar projects. All 30 focused native checks
passed with and without scoped host sanitizers.
[Creator handoff evidence](validation/spatial-creator-handoff-20261210.json)

Procedural Detail can reopen on either controller with its staged settings
or the same worker's Cancel and Save when ready controls. Losing tracking
during a parameter edit discards the unconfirmed value and keeps the prior
staging. Apply confirms on release. If a Layers pass finishes while closed,
remounting reveals the new layer. Detail can reopen with the same settings
from that layer.
The GPU Release passed 134 selected Arc A770 tests, including 53
hardware-rendered synthetic OpenXR cases. Both Intel GPUs saved
byte-identical projects through Functions and Layers. The 90 focused checks
passed with scoped host sanitizers. The mounted texture-paint fixture now
delivers a neutral frame after paint-layer publication and passed 200
consecutive runs.
[Procedural Detail handoff evidence](validation/spatial-procedural-handoff-20261210.json)

Rig Fit keeps its staged landmarks, settings and page across a close or
focused grip tracking loss. An unfinished placement is rolled back. Apply
confirms on release, and either hand can reopen Cancel and Save when ready
for the same worker. An accepted fit remains available after completion
with the tray closed. Existing-rig results return to their joint branch.
The GPU Release passed 131 selected Arc A770 tests, including 52
hardware-rendered synthetic OpenXR cases. Both Intel GPUs saved the same
fitted project. The 35 mounted and 16 radial native fitting checks passed
with scoped host sanitizers.
[Rig Fit handoff evidence](validation/spatial-rig-fit-handoff-20261210.json)

Bind, Transfer and Apply cleanup confirm on trigger release. Close or grip
tracking loss lets the other hand recover the exact worker's Cancel and
Save when ready controls. A cleanup that completes with the tray closed
keeps its controls available on remount and returns to the originating
joint branch. History names both binding and weight transfer.
The GPU Release passed 128 selected Arc A770 tests, including 51
hardware-rendered synthetic OpenXR cases. Both Intel GPUs saved
byte-identical projects for Transfer and cleanup. The 52 focused native
checks passed with scoped host sanitizers.
[Skin tray handoff evidence](validation/spatial-skin-handoff-20261210.json)

The Bake tray confirms Bake and Clear baked on release. The other hand can
remount the same field and cage page after closing the tray or losing the
holder's grip tracking. Cancel and Save when ready follow the running job.
If the worker finishes with the tray closed, Back still reveals the baked
field in Materials. Document History names the action and its field.
This GPU Release passed 119 selected Arc A770 tests, including 51
hardware-rendered synthetic OpenXR cases. Both Intel GPUs saved the same
accepted bake after remount. The 43 native Bake checks also passed with
scoped host sanitizers.
[Bake tray handoff evidence](validation/spatial-bake-handoff-20261210.json)

When a tray holder loses grip tracking, the other hand can recover the
browsing position or the same Polygon, Retopo, Plane Cut or Remesh Apply
controls while the headset stays focused. A held trigger on the lost hand
leaves the tracked hand free to remount. The returning hand must release
before it can act. Focus loss and reference-space changes still reset the
tray location. The tracking recovery checkpoint passed all 118 selected checks,
including 51 hardware-rendered synthetic OpenXR cases. Both Intel GPUs drew
the recovered Functions tray in both eyes and saved the accepted shell.
Physical stereo, tracking, reach and text readability on both controllers
remain to be verified.
[Controller tracking recovery evidence](validation/spatial-tray-tracking-recovery-20261210.json)

Plane Cut History now shows named checkpoints for the initial plane, tracked
placement, cap changes and confirmed parameter edits. Release on a card to
preview that plane directly. The same draft page can reopen on either hand.
Releasing away, losing tracking or changing the draft during the press
preserves the current settings. Apply records the accepted cut in document
History as one edit. Arc A770 and UHD 770 show matching checkpoint
highlights in both eyes and preserve the previously accepted cut after
normalizing the fixture group name. The Plane Cut History checkpoint passed
118 selected Arc A770 checks, including 51 hardware-rendered synthetic
OpenXR cases.
[Plane Cut draft History evidence](validation/spatial-cut-history-20261210.json)

After **Apply cut**, either controller can reopen the same draft's progress
controls. Cancel work preserves the staged plane and retires its dependent
Save. An accepted cut restores the originating Functions tray or focuses
the shell beside the cap in Nodes, including after closing and reopening.
Native controller checks cover both handoff directions, tracking loss of
the previous hand, and reusing the same staged plane after cancellation.
The Arc A770 and UHD 770 replays verify the returned controls in both eyes
and write the accepted shell and cap through their originating trays. The
remount checkpoint passed 118 selected Arc A770 checks, including 51
hardware-rendered synthetic OpenXR cases.
[Plane cut remount evidence](validation/spatial-cut-remount-20261210.json)

After **Apply remesh**, either controller can reopen the tray while the
same worker runs. Closing and remounting keeps Cancel work and Save when
ready on that job. Cancel preserves the staged dimensions and leaves the
open file intact. An accepted Nodes remesh reveals the resulting mesh in
its group. If a Functions remesh completes while the tray is closed, the
remounted tray shows its accepted result and next actions. The native
controller tests cover both handoff directions and loss of the original
controller. Arc A770 and UHD 770 save the same painted remesh archive
through both Functions and Nodes in the synthetic OpenXR regressions. The
remesh checkpoint passed all 112 selected Arc A770 checks, including 51
hardware-rendered synthetic OpenXR cases.
[Remesh remount evidence](validation/spatial-remesh-remount-20261210.json)

Edit UVs, Polygons, Retopo, Remesh and Plane cut can open from an eligible
inspected node. Confirming the shortcut makes that mesh active and opens its
editor. Inspection and a held shortcut preserve the previous active object.
The shortcut keeps existing selection members. Cancelling a draft or backing
out of Remesh settings returns to the inspected node. Arc A770 and UHD 770
both saved and reopened the same UV project byte for byte after the tray
changed hands and the original hand lost tracking. Both GPUs also saved
the same archive after exercising Selection, Nodes, History and project
reopen. The Arc A770 Release passed all 112 selected checks, including 51
hardware-rendered synthetic OpenXR cases.
[Inspected editor evidence](validation/spatial-inspected-editors-20261210.json)

Nodes shortcuts for Sculpt, Paint, Edit UVs, Polygons, Retopo, Remesh and
Plane cut confirm on trigger release. The button outlines while held over
the same target. Releasing elsewhere, losing tracking or changing the
source cancels the launch before editing or changing the active mesh.
The Arc A770 Release passed 112 selected checks, including 51
hardware-rendered synthetic OpenXR cases. Both Intel GPUs drew the same
held outline and saved and reopened the same polygon project byte for byte.
[Editor shortcut evidence](validation/spatial-node-editor-release-20261210.json)

**Select objects** in Nodes now accepts direct controller picks from the
scene as well as card presses. Point at or touch a mesh, then release on the
same target to toggle it in the batch. The scene marker and card outline
show the target, and Nodes reveals the active mesh even across graph pages.
The Arc A770 Release passed all 112 selected checks, including 51
hardware-rendered synthetic OpenXR cases. Both Intel GPUs rendered matching
card outlines and saved and reopened the same project byte for byte.
[Direct selection evidence](validation/spatial-node-scene-selection-20261210.json)

Polygon and retopology drafts expose named, paged checkpoints in History.
Release on a checkpoint card to jump directly to it, then jump forward to
restore the authored draft. The worker publishes only the chosen endpoint.
Closing and remounting History preserves its browsed page on either hand.
The Arc A770 Release passed 112 selected checks, including 51
hardware-rendered synthetic OpenXR cases. Both Intel GPUs rendered the same
checkpoint highlights and saved and reopened byte-identical projects.
[Draft History evidence](validation/spatial-topology-history-20261210.json)

After **Apply polygons** or **Apply patch**, closing and remounting Functions
on either controller recovers the pending worker's progress and controls.
**Cancel work** keeps the polygon draft and disarms its queued Save. A patch
saved from the remounted tray returns to its accepted card in Nodes on that
controller. The Arc A770 Release passed all 103 selected checks, including
51 hardware-rendered synthetic OpenXR cases. Both Intel GPUs saved and
reopened byte-identical polygon and retopology projects.
[Mounted topology remount evidence](validation/spatial-topology-remount-20261210.json)

Mounted UV transfers follow the current tray holder when the tray changes
hands. Cancel work restores the draft and its tool to that hand. Tracking loss
of the old holder leaves the transfer and Save controls available. If the
current holder loses tracking during cancellation, the worker retires the
draft and preserves the open file. The Arc A770 Release passed all
103 selected checks, including 51 hardware-rendered synthetic OpenXR cases.
Both Intel GPUs saved and reopened the same painted UV archive.
[Mounted UV handoff evidence](validation/spatial-uv-handoff-20261210.json)

Materials returns to the edited field after Apply and offers Cancel work and
Save when ready during the worker operation. History names property edits,
paint resolution, layer opacity and order, and MToon conversion. The recorded
field follows the edit even when another field stays active. The Arc A770
Release passed 102 selected checks, including 48 hardware-rendered synthetic
OpenXR cases. Both Intel GPUs saved the same 128-pixel field archive.
[Mounted material worker evidence](validation/spatial-material-work-20261210.json)

The Joints tray keeps the named joint in view while its pose worker runs.
It exposes Cancel work and Save when ready, including after switching
controllers. Cancelling disarms the queued Save and preserves the open file.
The stereo replay applies a Wrist turn, uses Undo and Redo in History,
returns to the same joint graph, and saves and reopens the accepted pose.
Both Intel GPUs produce byte-identical archives. The Arc A770 Release passed
all 98 selected checks, including 47 hardware-rendered synthetic OpenXR cases.
[Mounted pose worker evidence](validation/spatial-pose-work-20261210.json)

Mounted parameter panels require trigger release over the same button
to apply or cancel. The button outlines while held, and an off-target release
keeps the staged values available. The pointing hand can also confirm by
clicking and releasing its thumbstick. Shape Mirror and UV transfer return
to the originating tray on release when both hands are neutral, with their
worker controls and ordered Save available. The Arc A770 Release passed all
103 selected checks after the UV and Detail rechecks, including 51
hardware-rendered synthetic OpenXR cases. Both Intel GPUs saved the same
project after the Wrist pose cancellation replay.
[Mounted control release evidence](validation/spatial-modal-release-20261210.json)

The preceding oneAPI Release candidate keeps fine bitmap strokes visible when
mounted controls replace their tray. Both eyes retain the Wrist rotation
title and axis value in the synthetic replay on Arc A770 and UHD 770. The
Arc A770 Release passed all 96 tray, node and persistence checks, including
46 hardware-rendered synthetic OpenXR cases. The bitmap layout test passed
separately. Readability at normal reach on both hands remains a headset check.
[Mounted control text evidence](validation/spatial-modal-legibility-20261210.json)

The preceding oneAPI Release candidate cancels unconfirmed tray controls when
either controller loses tracking. All 96 tray, node and persistence checks
passed on Arc A770, including 46 hardware-rendered synthetic OpenXR cases.
Arc A770 and UHD 770 kept the original pose and saved weight edit through
the interrupted Wrist Apply sequence. The native UV test verifies that a
transfer accepted before tracking loss finishes and saves its result.
Physical stereo, controller reach and readability remain to be verified.
[Tracking loss Release evidence](validation/spatial-modal-tracking-loss-20261210.json)

The preceding Release candidate keeps a Projects row selected and ready to
review after **Save current** rewrites it. It passed 96 tray, node and
persistence checks, including 46 hardware-rendered synthetic OpenXR cases.
Both Intel GPUs saved the same native archive after reopening and editing.
[Save current Release evidence](validation/spatial-save-review-20261210.json)

The preceding Release candidate added direct selection of an untitled
recovery copy in **History → Projects**. It passed 93 tray and node checks
on Arc A770, including 46 hardware-rendered synthetic OpenXR cases. The native
test covers selection past the first page, cancelled Open and a missing file.
[Untitled project release evidence](validation/spatial-history-recovery-project-20261210.json)

The preceding Release candidate added direct **Projects** access from
History and return to the same timeline on Back. It passed 93 tray and node
checks on Arc A770, including 46 hardware-rendered synthetic OpenXR cases.
The native test saved and reopened an edited, painted project exactly.
[History Projects Release evidence](validation/spatial-history-projects-20261210.json)

The previous candidate passed 93 tray and node checks on Arc A770,
including 46 hardware-rendered synthetic OpenXR cases. Both Intel GPUs
showed the focused read-only layer and shape key in both eyes and saved a
byte-identical copy of the input project.
[Read-only node Release evidence](validation/spatial-readonly-nodes-20261210.json)

The earlier oneAPI Release preflight passed 92 selected checks on Arc A770 across the
initial run and the rerun after fixing the synthetic remesh timing. These
include 46 hardware-rendered synthetic OpenXR cases. Both remesh routes now
wait for the rendered result controls with a limit based on elapsed time. The
project workflow and remesh saved byte-identical projects on Arc A770 and UHD
770. Physical stereo, controller reach and readability remain to be verified.
[Earlier Release preflight](validation/tray-node-release-preflight-20261209.json)

A continuous OpenXR test opens a painted project, uses Nodes and History,
and saves it from Nodes. It then creates a clay starter, adds an object, and
selects the sphere from Selection. Nodes edits its placement and checks Undo
and Redo. History saves the untitled project to recovery. Open and New both
continue in Nodes on the same controller. The test reopens the saved archive
and checks the active object and both placements.
[Continuous controller session](validation/spatial-continuous-project-20261209.json) · [Open and Recovery handoff](validation/spatial-open-recovery-handoff-20261209.json) · [Mounted History Save](validation/spatial-history-review-20261209.json)

Grip plus stick click or the radial menu's **Trays** button opens the
controller-mounted panel. **Tools** follows the current sculpt, mask, texture
paint or weight-paint mode. It gives direct access to brushes and symmetry,
mask operations and overlay, paint channels and layers, and weight brushes,
joint selection and locks. **Functions** provides brush size, Save, Undo and
Redo. **Selection** shows the scene hierarchy on the controller. Press and
release on an object or group row to select it. Grip plus trigger or
**Multi-select** toggles membership across pages. Expand and collapse groups
with the separate disclosure buttons. The tray marks complete and partial
group selection, the active object, and hidden and locked meshes. **Select
visible**, **Clear selection**, and ghosting use the native selection model.
**Floating hierarchy** opens the same hierarchy with the same expanded groups.
Turn **Direct select** on to point past the tray or touch a mesh with the
controller. The ray marks the surface, and release over the same mesh accepts
the choice. Grip plus trigger and **Multi-select** work for scene picks as well
as rows. A press that starts on the tray stays with the tray. Crossing onto it,
losing tracking, or changing the selection elsewhere cancels a pending pick.
Turn **Direct select** off from the same tray to stop scene picking.
[Mounted Direct Select evidence](validation/spatial-selection-direct-20261209.json)
Choose a row in **Selection**, then open **Nodes** to focus that mesh or group
on its graph page. A mesh picked in the scene opens its card in the same way.
This preserves the viewport selection and opens the card's
individual controls. Locked objects remain available for inspection. Use
**Select objects** in Nodes to enable edits across the selected set. If the
selection changes before Nodes opens, the handoff follows the current active
mesh.
Each hierarchy row has an **Inspect** button. Press and release on it to
open that object or group's card in Nodes. The inspected card can belong
to a locked, hidden, or unselected object. Selection membership, the active
editing mesh, and ghosting stay as they were. Releasing on the selection
area, losing aim, or changing the selection while holding Inspect cancels
the action.
[Selection Inspect evidence](validation/spatial-selection-inspect-20261210.json)
In a read-only Layers or Shape keys graph, press and release on a card to
highlight it and read its authored opacity or signed weight. This keeps the
editing object, active layer or key, and evaluated mesh intact. The tray
retains that focus when closing and reopening or returning from History with
the same accepted scene. A layer focus applies to its own material field.
[Read-only layer and key evidence](validation/spatial-readonly-nodes-20261210.json)
The **Active** label marks the editing object separately from the inspected
card. With **Select objects** off, focus a visible, unlocked object and
press and release over **Make active**. The graph stays on the same page and
branch, and native multi-selection keeps its other members. The active mesh
exposes its eligible editing tools on that card. A release away, tracking loss, or a
change in the active object or selection cancels a held activation.
[Mounted node activation evidence](validation/spatial-node-activation-20261210.json)
While inspecting another card or page, the Nodes tab reads **Show active**.
Choose it to reveal the current editing object's card. From a focused
branch it opens the object's own group, and from the full graph it opens
the corresponding page. This preserves the active object and selection.
[Show active and History paging evidence](validation/spatial-show-active-20261210.json)
Undo and Redo follow a visible inspected card to its restored group or page.
This also applies while Tools or Functions is mounted and when reopening a
closed tray. Restoring an archived branch reveals the restored active mesh.
The previous inspection can point to a different object or group when both
branches use the same ID. The first visit to Nodes opens on the active object
at the time of that visit.
[History graph focus evidence](validation/spatial-history-node-focus-20261210.json)
From Nodes or an object's Layers, Materials, Shape keys, or Rig joints, open
**Selection** to reveal the inspected row on its hierarchy page. Only the
row's ancestors expand, using the same expansion state as the floating
hierarchy. An accent bar marks the revealed row while viewport membership,
the active mesh, and edit permissions stay as they were. Returning to Nodes
without picking a different row keeps the graph's inspection target. When
Nodes is in multi-object selection mode, Selection reveals the active member.
[Nodes to Selection evidence](validation/spatial-node-selection-return-20261210.json)
From History, **Selection** reveals the current editing row, including when
an archived state restores an empty selection. Controller Undo and Redo with
Selection mounted reveal the restored row. **Show active** returns to that
row after paging away or collapsing its group. The marker stays visible on
both selected and unselected rows.
[History to Selection evidence](validation/spatial-history-selection-reveal-20261210.json)

Open **History** from Layers, Materials, Shape keys, or Rig joints to get a
direct return to that graph. Use it after inspecting states, saving, or
undoing and redoing a change on the same object. It returns to the browsed
page or joint branch when that context is still valid. The return is
available after closing and reopening History on either hand. Switching the
editing object or restoring an archived branch clears it.
[History return evidence](validation/spatial-history-graph-return-20261210.json)

**Projects** opens the native project browser directly from History. Use
**Back**, or close and remount the tray, to resume the same timeline or
branch while the accepted project stays the same. Successful Open starts
fresh in Nodes on the mounted controller.
[History Projects evidence](validation/spatial-history-projects-20261210.json)

For an untitled project, **Recovery saved** appears after the file writer
finishes. **Projects** then opens the recovery file's folder and selects
that copy on its page. Open uses the normal review and confirmation. If
the saved copy has been removed, the browser reports it and leaves the
other files unselected.
[Untitled project reopen evidence](validation/spatial-history-recovery-project-20261210.json)

When **Save current** rewrites a file in the open Projects listing, the tray
keeps its selection and updates that file's identity from the completed
write. Review and Open use the new file without a folder refresh. A file
replaced outside Dome Sculpt after review still requires a fresh review.
[Save current and Open evidence](validation/spatial-save-review-20261210.json)

Both hands can point. The workspace captures their scene input until
they release, and closes on focus, owner tracking or reference-space loss.
[Controller tray and history evidence](validation/spatial-workspace-20261209.json) · [Context-aware tool evidence](validation/spatial-tools-20261209.json) · [Mounted selection evidence](validation/spatial-selection-drawer-20261209.json) · [Selection to Nodes evidence](validation/spatial-selection-node-handoff-20261209.json)

A control opened from a tray stays bound to its mounting and pointing
controllers. Losing either controller cancels an unconfirmed control and
waits for both hands to release. Confirmed work continues on its worker.
[Modal tracking-loss evidence](validation/spatial-modal-tracking-loss-20261210.json)

With the tray open, grip plus stick click on the other controller moves
the tray to that hand. The current page, selection, and armed tool or
graph operation stay in place. Finish any held gesture before moving the
tray. Release both hands to use the controls at their new position.
[Tray handoff evidence](validation/spatial-tray-handoff-20261209.json)

**Selection → Isolate active** holds the active editable mesh and exits
direct selection so it is ready for editing. Other visible meshes stay
ghosted and read-only, including other members of the selection. The tray
marks the held mesh **Isolated**. Press and release over **End isolation** to
return to selection-based editing and the existing ghosting preference.
Isolation changes editing permissions for the duration of the hold.
Releasing away, losing tracking or changing the scene authority cancels a
pending choice. Choosing a different selection releases the held mesh.
[Mounted isolation evidence](validation/spatial-selection-isolation-20261209.json)

Closing a tray to edit keeps its browsing location for the next open on
either controller. Nodes remembers the focused branch, page and transform
mode. Selection keeps its page and multi-select preference. History follows
the current edit after an intervening change. A layer, material, shape or
joint graph remembers its browsed page, inspected field and joint branch
while the accepted scene stays the same. Reopening on either hand rebuilds
the controls from the live object. If an edit changed the scene while the
tray was closed, the graph starts from its current target. Choosing a brush
also records the tray location. Temporary panels return to a browsing tray.
Plane Cut reopens its live draft in Functions. Each open gets fresh trigger
state. Pending links, trigger confirmations and filename entries are
discarded. Focus loss, tracking-space reset and project replacement clear
the remembered location.
[Tray reopening evidence](validation/spatial-tray-location-20261209.json) · [Object graph reopening evidence](validation/spatial-object-graph-reopen-20261210.json)

**Tools** has direct sliders for brush radius, sculpt mask strength, paint
flow, weight strength, and target weight. The tray shows the controls for the
current brush mode. Hold and slide to preview a value. Release on the same
slider to apply it and keep Tools open. Losing tracking or releasing away
discards the preview. Radius, flow, and weight brush settings change the
current tool. Mask strength is saved with the sculpt object and uses its
ordinary Undo and Redo history.
[Mounted brush slider evidence](validation/spatial-brush-sliders-20261209.json)

Turn on **Sculpt with tray** in the Tools tray for an editable sculpt object.
Choose a sculpt or mask brush, aim past the panel and use the controller tip
with the ordinary pressure controls. Tools stays mounted. Pressing a tile
captures the trigger until release. Crossing the panel, losing tracking or
closing the tray cancels an unaccepted stroke. Release past the panel to
record one edit and save it from Tools. Use the controller buttons or
History to undo or redo.
Undo and Redo keep the brush armed while the same sculpt layer or mask
stays active. Changing the object, restoring a different layer, switching
between sculpt and mask through History, or reopening the tray disarms it.
**Next sculpt layer** and **Edit mask** in Tools retarget the armed brush.
Choose an eligible sculpt card in **Nodes**, then choose **Sculpt** to
open Tools with that object and its active layer armed. Other selected
objects remain selected. Tools names the sculpt object and layer, or
the object whose mask is active. Both hands release before the new
target accepts a stroke.
[Mounted sculpt evidence](validation/spatial-mounted-sculpt-20261209.json)
[Nodes to sculpt evidence](validation/spatial-node-sculpt-20261210.json)

**Fill mask**, **Clear mask**, and **Invert mask** keep Tools mounted while
the native worker prepares the edit. **Cancel work** keeps the original
mask and clears a queued Save. **Save when ready** writes the accepted mask.
The tray returns to the chosen brush after either outcome. Both hands
release before another stroke can start. History names each bulk mask edit.
[Mounted mask work evidence](validation/spatial-mask-work-20261210.json)

Turn on **Paint with tray** in the texture Tools tray. Change channels or
layers, point past the panel and paint with the controller tip. Release away
from the panel to keep the stroke. Pointing back through the panel, losing
tracking or closing the tray cancels a held stroke. Save stays in the same
place, and **Save when ready** queues a write for the released stroke while
the worker finishes. The stroke appears in History as one paint edit.
[Mounted texture paint evidence](validation/spatial-mounted-texture-paint-20261209.json)

Choose **Paint** on an eligible mesh in **Nodes** to open Tools with that
mesh's active material field and visible layer armed. Other selected
objects remain selected. **Materials** in Tools opens the graph at the
active field. Choose a field, wait for the selection to finish, then choose
**Paint field** to return to Tools on that field's active layer. Tools names
the paint target. Both hands release before the next stroke. Changing the
active object or field disarms the previous brush. Returning to a previous
field still requires arming the brush.
Undo and Redo also disarm the brush if they restore a different paint layer
within that field. Undo and Redo keep Shape sculpt armed on the same named key
and topology. Weight paint stays armed on the same ordered joint layout.
Restoring an archived branch disarms all four mounted brushes, as does undoing
or redoing that restore. Separate branches can reuse layer IDs, key names and
joint slots.
[Brush target after History evidence](validation/spatial-history-brush-target-20261210.json)
[Shape and joint brushes after History evidence](validation/spatial-history-deformation-target-20261210.json)
The oneAPI Release run passed 61 checks on Arc A770, including 30
hardware-rendered synthetic OpenXR cases. Eight additional projection and
texture-set checks passed on UHD 770. The Materials round trip and paint
replay saved identical archives on Arc and UHD 770.
[Nodes and Materials to paint evidence](validation/spatial-node-paint-20261210.json) · [Mounted Materials round trip](validation/spatial-material-paint-return-20261210.json)

**Tools → Layers** shows the current object's named layers. On a painted
mesh it opens the layer stack for the active material field. Choose a layer
card, then use **Paint layer**, **Sculpt layer**, or **Edit mask** to open
the corresponding brush with Tools still mounted. Choosing a different
layer in the graph disarms the previous layer's brush. The ordinary Tools
tab leaves it disarmed. **Add paint layer** and **Next paint layer** in Tools
retarget an armed brush once the edit is accepted. A hidden paint layer or
locked sculpt layer can be inspected from the same graph.
[Layer-to-brush evidence](validation/spatial-layer-brush-20261209.json)
[Layer change and brush evidence](validation/spatial-brush-layer-authority-20261210.json)

A parameter editor opened from a tray returns to that tray after Apply or
Cancel. It keeps the tab, page, selected target and graph scope. When Apply
queues an edit, the tray returns after the matching worker transaction.
Both controllers must release before the tray accepts another action.
Losing either the tray hand or the hand that opened the editor, or changing
document authority, clears the return point.
[Parameter return evidence](validation/spatial-tray-return-20261209.json)

**History** shows the current state, adjacent Undo and Redo, and pages of
retained states. The cards identify sculpt and paint strokes, node edits,
other scene edits, and the saved state. Each card names the object that
will be active after restoration. Point at a card to see its active material
field and layer, its destination shape key, or the joint used by a pose or
weight stroke. The timeline and archived branches retain the names from
their own states. The live timeline previews the selection count for each
jump, including destinations with no selected objects. Press a card and
release over it to jump
to that state. It publishes the destination as one transaction across
scene, sculpt and paint edits. Releasing off the card, tracking loss, or a scene
change cancels the pending choice. **Show current** returns to the page
with the active card. **Save current** writes the live project through the
ordered file worker even while browsing a branch. Press and release on Save
to confirm. When Undo, Redo or a branch restore changes the active object
or moves its focused card to another page, returning to Nodes reveals the
restored card and keeps its selection.
[History review evidence](validation/spatial-history-review-20261209.json) · [History destination evidence](validation/spatial-history-targets-20261210.json)
[History shape and joint evidence](validation/spatial-history-deformation-detail-20261210.json)
[Live History selection evidence](validation/spatial-history-selection-preview-20261210.json)

Editing from an earlier state clears the
adjacent Redo chain and adds the discarded path to **Branches**. Its card
identifies the tip, fork, last edit and saved status. Select the card to
restore the tip or choose **Browse** to page through the abandoned edits.
Choose **Fork** in Browse to restore the branch's shared starting point.
Its selection is the one at the end of the last Undo or Redo before the
branch diverged. The Fork card stays visible on every page.
Restore any retained state by pressing and releasing over its card. The
restore is one undoable edit. It restores the active object and archived
selection, including a cleared selection, while keeping the current
ghosting preference. Branch cards show the selection count when it differs
from one. Undo returns to the selection in use before the restore. Save
writes the accepted scene. The open
document keeps six alternate tips with their forks and up to 128 intermediate
checkpoints. Browse can restore both endpoints after intermediate states expire.
When the stroke memory budget evicts an edit, the states that require that
edit to undo expire from the accessible timeline.
Detached strokes now record their active object and sculpt or paint edit
through the same transaction. Repeated Undo can capture every reached
endpoint, and a new detached stroke from an earlier state archives the former
Redo path for browsing and exact restoration.
[History timeline evidence](validation/spatial-history-timeline-20261209.json) · [Branch browsing evidence](validation/spatial-history-branch-states-20261209.json) · [Fork restoration evidence](validation/spatial-history-forks-20261209.json) · [Selection restoration evidence](validation/spatial-history-selection-20261209.json) · [Native stroke history evidence](validation/spatial-native-history-20261209.json)

With the authoring tray mounted, the controller's Undo and Redo shortcuts
step the current document or topology draft once per press. On Touch, they
use A and B on the right controller. Undo during a held stroke, topology
gesture or node transform cancels the gesture and keeps the accepted edit
in History. Panel gestures keep their own release. A held button cannot
repeat after tracking returns or after a worker finishes.
[Mounted history button evidence](validation/spatial-history-buttons-20261209.json)

**Nodes** provides **Undo**, **Redo**, and **Save** just below the cards.
Release over the same button to run its document command. Undo and Redo
follow the restored active card and its group when the focused mesh changes.
Save uses the ordered project writer. It displays **Save recovery** until a
project has a named path. Opening the History tab still gives access to
earlier states and branches.
[Nodes document controls evidence](validation/spatial-node-document-20261209.json)

**Layers**, **Shape keys**, **Rig joints**, and **Materials** offer the same
document controls above their cards. Undo and Redo keep the corresponding
layer, key, joint, or field in view when the edited mesh stays active. When
editing the active mesh, restoring a different one opens its scene card. Undo
of a first bind also returns to the mesh card when its joint graph disappears.
Save works while inspecting a read-only mesh and keeps that inspector open.
[Object graph document controls evidence](validation/spatial-object-node-document-20261209.json)

**Functions** also opens polygon editing and retopology. While a draft is
open, the trays show its selection, topology operations, parameters and
Apply or Discard. History follows the active draft. Scene Selection and
Nodes become available again after the draft closes. Opening or dismissing
a tray preserves the draft. The panel draws above scene guides in XR, and
the pointing ray remains visible over the controls.
**Apply polygons** keeps Functions mounted while the worker accepts the
polygon draft. **Save when ready** queues a write for that exact result.
**Cancel work** keeps the draft open and cancels its pending Save. Apply
returns to the document controls and adds **Apply polygons** to History.
**Discard draft** also returns to Functions with the accepted scene intact.
[Mounted polygon Apply and Save evidence](validation/spatial-polygon-apply-20261209.json)

**Nodes → Polygons** opens the active editable mesh directly in the mounted
Tools tray. Choose **Vertices**, **Edges** or **Faces**, then aim past the tray
and press the trigger to select on the mesh. With **Move selection** active,
hold the trigger to preview a move and release away from the tray to commit it to
draft History. Crossing the tray, closing it, or losing tracking cancels the
preview. A press that starts on the panel stays with the panel until release.
Apply or Discard returns to the same mesh card, group and transform mode in
Nodes. If a retained source needs a choice first, the existing confirmation
opens with Cancel selected. The choice requires both participating controllers
to remain tracked. [Mounted picking and move evidence](validation/spatial-mounted-polygon-picking-20261209.json) · [Nodes polygon evidence](validation/spatial-node-polygons-20261209.json)

**Functions → Retopology** opens Tools on the controller while the guide
loads. Choose **Place points**, **Move points**, or **Extrude edge**, aim past
the tray, and work with the controller tip near the guide. The tray stays
open while you press to place or hold and drag to move or extrude. Crossing
the tray, closing it, or losing tracking cancels the gesture and restores
the draft. **Apply patch** keeps Functions mounted while the worker accepts
the retopology draft. **Save when ready** queues a native Save behind that
specific patch. **Cancel work** keeps the draft open with its topology intact.
Apply and Discard return to the ordinary Functions controls. The accepted
patch adds **Apply retopology** to document History.
[Mounted retopology evidence](validation/spatial-mounted-retopology-20261209.json) · [Ordered Save evidence](validation/spatial-ordered-authoring-20261209.json)

**Nodes → Retopo** opens the same Tools on the active editable guide. Apply
focuses the accepted patch on its graph page and keeps the chosen transform
mode. Discard restores the guide card and group scope. Closing the tray
preserves the draft return point. A reopened patch needs its retained guide.
[Retopology node evidence](validation/spatial-node-retopology-20261209.json)

**Functions → Edit UVs** opens the selected mesh in the existing XR UV
editor. The controller that chose the shortcut owns the editor's stick
controls. Both controllers can point at the UV canvas and its controls.
Apply, Cancel and draft Undo/Redo use the existing UV editor. Apply brings
back Functions while paint transfers in the background. **Save when ready**
writes the accepted result in queue order. **Cancel work** returns to the
same UV draft for retry or discard. A finished transfer enters document
History as **Edit UVs**, and Save stays in its usual place. Losing either
controller before Apply discards the draft.
[UV shortcut evidence](validation/spatial-uv-shortcut-20261209.json) · [UV transfer and Save evidence](validation/spatial-uv-ordered-save-20261209.json)

**Nodes → Edit UVs** opens the same editor directly from the active painted
mesh. The tray keeps the graph page, group scope, focused card and transform
mode. Apply shows **Save when ready** and **Cancel work** on the mounted tray
during the transfer. Acceptance restores the graph, and canceling a transfer
restores the same UV draft. A read-only or inactive card cannot start a UV
edit on another object. [Nodes UV evidence](validation/spatial-node-uv-20261209.json)

**Functions → Remesh** stages sculpt resolution, voxel remesh, or isotropic
remesh on the mounted controller. Set the world-space voxel size or edge
length with the logarithmic slider or the step buttons. Release over
**Apply** to start the native worker. Sculpt resolution updates the original
object. Voxel and isotropic remesh select a derived object and keep the
original hidden in the scene. The tray exposes **Cancel work** and
**Save when ready** during the operation. The result can open in Nodes, be
saved, or serve as the source for another remesh. Undo and Redo use the
normal document history and restore selection with each derived result.
[Mounted remesh evidence](validation/spatial-remesh-tray-20261209.json)

**Nodes → Remesh** opens those settings on the active editable mesh. Back
returns to the same card and group scope. In-place resolution keeps the
original card, and a derived remesh focuses its result on the correct page
in the group. If Apply finishes with the tray closed, reopening it focuses
the result.
Cancel work keeps the staged settings and cancels any Save queued for that job.
[Nodes remesh evidence](validation/spatial-node-remesh-20261209.json)

**Functions → Plane cut** opens the native cut draft. Choose **Place with
hand**, then point away from the tray and squeeze that hand's trigger to
set the plane from its grip pose. Offset, Direction and Cap color open the
shared parameter editor and return to the same draft. Flip and Cap update
the preview, and History follows the draft. Release over **Apply cut** to
start background work. While it runs, the tray offers **Cancel work** and
**Save when ready**. The cut retains the original object and selects its
derived shell. Functions returns to its document controls. Choose Nodes to
inspect the shell in the cut group.
Document History records the scene and selection as one Plane cut edit.
[Mounted plane-cut evidence](validation/spatial-cut-tray-20261209.json)

**Nodes → Plane cut** opens the same controls on the active editable card.
Apply returns to Nodes and focuses the shell beside its cap in the cut
group. Discard returns to the source card in its original group. If Apply
finishes with the tray closed, reopening focuses the shell. Cancel work
retains the cut draft and cancels any Save queued for it.
[Nodes plane-cut evidence](validation/spatial-node-cut-20261209.json)

**Functions → Sculpt detail** and **Sculpt layers → Detail** open the
procedural detail tray on the active sculpt object. Pattern, face, grid,
coverage, depth and seed use the shared controls. A confirmed value returns
to the tray for the same source. **Next seed** changes the staged seed
without editing the scene. Release over **Apply detail** to create a new
sculpt layer using the selected GPU. The tray offers cancellation and
ordered Save during work. When started from **Sculpt layers**, Apply returns
to the generated layer on its actual page. Reopening Detail on that result
keeps the staged settings. When started from **Functions**, choose
**Sculpt layers** to inspect the result. The source layers and masks stay
editable, and document History records one Sculpt detail edit.
[Mounted sculpt detail evidence](validation/spatial-detail-tray-20261209.json) · [Layer graph handoff evidence](validation/spatial-layer-detail-return-20261209.json)

**Tools → Image projection** opens a mounted projection tray on editable
painted meshes. Folder and PNG rows are directly selectable across pages.
The tray provides image and stencil modes, the guide and projection
parameters. **Place projector** uses the controller that chose it and
returns to the tray after release. **Paint on mesh** keeps the tray mounted.
Point past the panel, touch the mesh with the controller and squeeze the
trigger. Release away from the tray to keep the stroke. Pointing back through
the panel, losing tracking or closing the tray cancels a held stroke.
**Save when ready** queues a write for the released stroke. Undo, Redo and
Save stay in reach, and **Done painting** returns to the image controls.
[Projection tray evidence](validation/projection-tray-20261209.json) · [Mounted paint evidence](validation/spatial-projection-paint-20261209.json)

Projection and stencil strokes filter the decoded image on the selected
compute backend. A stroke uploads the source once and reuses it as the
projector moves. The paint worker retains world-space visibility, linked
UV ordering and exact sparse-layer rollback if a device batch fails.
[Projection device evidence](validation/projection-device-filter-20261209.json)

**Tools → Texture sets** lists named material fields and their resolutions.
Choose a field by pressing and releasing over its card. With **Pick faces**
active, point past the panel at the mesh and use the trigger to toggle a
face. The panel remains available to clear the selection, create a field
from picked faces, or assign them to the active field. Release over the
chosen command to confirm the same faces and active field. The tray offers
**Cancel work** and **Save when ready** during the repack. Cancelling keeps
the picked faces for retry and skips the queued Save. When editing from
**Materials → Edit faces**, a successful assignment or creation opens the
resulting field on its Materials page. Use that graph's Undo, Redo and Save
to continue. **Done picking** leaves the face picker. The tray also opens
the existing resolution control and offers MToon conversion where the
current field supports it.
[Texture-set tray evidence](validation/spatial-texture-set-tray-20261209.json) · [Material membership evidence](validation/spatial-material-membership-20261209.json)

**Functions → Bake surface** and **Materials → Bake surface** open the active
mesh or material field's controller tray. The named source and cage cards
include hidden objects and page through the scene. **Add or remove** stages
an ordered group of donors. **Normal offset** returns to cage-free projection.
Bounds, quality, projection, preparation and recipe controls use the shared
Bake editor and return to the same tray page after Apply or Cancel. The
background bake keeps editable paint above the baked color, normal and
material maps. The tray displays progress and exposes cancellation and
ordered Save during the job. Baking and clearing baked maps use document
Undo and Redo.
[Bake tray evidence](validation/spatial-bake-tray-20261209.json)

**Functions → Bind / transfer skin** and **Rig joints → Bind / transfer**
open the mounted Skin tray. Choose a method and a named reference, including
hidden source rigs. The active mesh is the default target. Anatomical,
surface-heat and volume-geodesic binding can explicitly use the current
multi-selection. Distances, falloff, influence limits, pruning and existing
weight locks use the same controls as the other editors. The tray exposes
progress, cancellation and ordered Save during work. An accepted rig opens
directly in the joint graph. Back returns to the originating joint branch.
[Skin tray evidence](validation/spatial-skin-tray-20261209.json)

**Skin → Clean weights** uses the Influence and Prune settings to clean the
active mesh's existing weights. Set the limit, then press and release over
**Apply cleanup**. The GPU keeps locked weights exactly, retains the strongest
eligible unlocked influences, and normalizes them into the remaining weight.
A locked cap conflict rejects the whole edit. The busy tray offers **Cancel
work** and **Save when ready**. **Rig joints** returns to the joint graph.
The FLTK Scene menu's **Clean skin weights** dialog runs the same worker.
[Mounted and desktop cleanup evidence](validation/mounted-skin-cleanup-20261210.json)

**Functions → Fit rig** opens the active mesh's fitting tray. The named cards
select landmarks on an unrigged mesh and bone heads on an existing rig.
**Rig joints → Fit rest** opens the same tray for rest editing. Both hands
can select cards. The controller that chooses **Place** owns the tracked
placement until trigger release. Stick click cancels the gesture and restores
the previous marker. Direct world-axis adjustments use the configured step.
The options pages expose the existing binding, body-frame and rest settings.
Apply is available when required landmarks are placed and affected linked
parts are editable. A completed fit opens directly in Rig Joints or can be
saved from the tray. Apply uses the native worker and ordinary document history.
[Rig fitting tray evidence](validation/spatial-rig-fit-tray-20261209.json)

**Functions → Files** opens the native import browser on the controller.
Choose a folder or file by name and use **Open folder** or **Import**.
The browser pages through entries and keeps the selected file in view when
returning from import options, including the shared custom unit scale editor.
A changed scene requires a refresh before import. After its own accepted
import, the tray stays in the same folder and binds the next request to the
new scene. Imports use ordinary document history.
**Export** shows the standard and editable GLB and VRM choices and the
destination derived from the native project path before the export button
commits the chosen format. Eligibility follows the active scene. The tray
also offers native Save, ordered Save behind an import, and cancellation of
its own export. [Files tray evidence](validation/spatial-files-tray-20261209.json)

**Export as new** opens the mounted Unicode keyboard for the selected
GLB or VRM format. Browse to the destination with **Import** or **Projects**,
then switch to Export. **Use** reviews the filename and folder. Press and
release over **Export new file** to queue the worker. The extension follows
the format. A file already using the name stays intact. If the browsed
folder changes identity, refresh it before retrying. **Save project** writes
to the native project path. Avatar export opens the same controls.
[Named export evidence](validation/spatial-named-export-20261209.json)

**Functions → Files → Projects** lists native .dsculpt files in the
mounted file browser. Choose a file, then use **Review open** and confirm
its path. **Save current** is available while the workspace has
unsaved edits. A changed file or scene invalidates the open request.
The loader uses the native worker and offers **Cancel open** before the new
document is published. A successful open adopts the selected path and shows
the loaded scene in a fresh **Nodes** view on the same controller. Both
hands release to enable input. Ordinary Save uses the selected path.
[Mounted project open evidence](validation/spatial-project-tray-20261209.json) · [Open and Recovery handoff](validation/spatial-open-recovery-handoff-20261209.json)

**Projects → New project** offers **Clay sphere** and **Empty sculpt**.
Choose a starter and release over it to create a clean untitled project.
**Save current** preserves any pending edits before the starter choices
become available. **Cancel** returns to the project list. **Cancel creation**
keeps the previous scene while the worker is preparing the starter. On
success, the same controller opens **Nodes** on the starter object. Both
hands must release before the new tray accepts input. Closing the tray or
losing the mounting controller during creation leaves the tray closed.
Use **Save project** to write the starter's own native file to the user
state directory.
[Mounted project creation evidence](validation/spatial-new-project-20261209.json) · [Continuous controller session](validation/spatial-continuous-project-20261209.json)

**Projects → Save as new** saves the current scene to the browsed folder.
Enter a filename with the mounted Unicode keyboard, choose **Use** to review
the destination, then press and release over **Save project**. Repeated taps
update the filename preview while the pointer stays on the same key. Choose
**Edit name** to return to the keyboard. The worker verifies the selected
folder and creates the native file only if the name is free. After success,
ordinary Save uses the new path and the scene retains its editing history.
Use **Refresh** to show the new file in the Projects list.
[Mounted named-save evidence](validation/spatial-project-save-as-20261209.json)

**Functions → Files → Recovery** pages through verified checkpoints. Press
and release over a card, then choose **Review restore** to confirm the copy.
The tray offers **Save current project** if it has unsaved edits. A catalog
refresh clears the prior selection and confirmation. A restore can be
canceled during verification before it replaces the document. Successful
restores open the untitled copy in **Nodes** on the same controller. Choose
**Functions → Save project** to keep it under its own name in the user
state directory. Closing the tray or losing its controller before the worker
finishes leaves the tray closed for Open, Recovery, and New.
[Mounted recovery evidence](validation/spatial-recovery-tray-20261209.json) · [Open and Recovery handoff](validation/spatial-open-recovery-handoff-20261209.json)

**Nodes → Avatar** opens the selected source avatar or creator group.
The mesh cards keep edits scoped to the owning avatar instance. Choose an
editable part to open its metadata, first-person and look-at, expressions,
spring settings and structure, or constraints. The controller that chose
the editor owns it. Cancel returns to the same part. Apply returns after
the accepted worker transaction and both controllers release. The modal
editors discard an unconfirmed draft when the tray or editor controller
loses tracking. Confirmed edits can recover through Avatar on remount.
Expressions that change texture transforms require a prepared paint atlas.
**Export avatar** opens Files on VRM for that part's avatar and returns
to the same tray. [Avatar tray evidence](validation/spatial-avatar-tray-20261209.json)

**Avatar → Expressions** keeps the original VRM 1.0 expression catalog on
the mounted controller. Page through the named presets and custom
expressions, then press and release on a card to select it. Binary
expressions have an On/Off control. For continuous weights, drag over the
slider and release to preview the chosen value. **Reset** clears the
preview mix. **Apply pose** requires release over the same button and
stores the evaluated static pose, including its material and texture
transforms, as one **Apply expressions** History entry. The tray offers
**Cancel work** and **Save when ready** until the worker returns to the
same Avatar page. Closing the tray while previewing or losing its
controller discards the preview.
[Mounted expression evidence](validation/spatial-expression-tray-20261209.json)

**Shape bindings** shows the selected expression's original morph bindings
with each live key, part, and binding weight. Press and release on a card
to open that key in the **Shape keys** graph, including keys on another
part of the same avatar. The transition discards the temporary expression
preview and preserves authored geometry, paint and History. The binding
cards distinguish read-only parts and missing original targets. **Expressions**
on the Shape keys graph opens the same avatar's catalog. Cancel or Apply
returns to the originating graph.
[Expression binding navigation evidence](validation/spatial-expression-bindings-20261209.json)

**Functions → Create avatar** stages a new humanoid using the bundled CC0
VRoid female or male base. Apply a Neutral, Toon or Anime preset, then page
through the same 26 shape and color fields as the FLTK dialog. Aim and hold
the trigger over the slider for a coarse change, or use the plus and minus
buttons for fine adjustments. Release over the slider to keep the value.
Create appends the avatar as `Humanoid` and preserves existing scene objects.
While the worker runs, the tray offers **Cancel work** and **Save when ready**.
From the result, **Open Avatar** brings up the new group's VRM editors and
exports. **Copy style** in an existing creator avatar's tray starts a separate
draft with its current settings and appends ` copy` to the group name.
[Creator tray evidence](validation/spatial-creator-tray-20261209.json)

The **Nodes** tab opens the scene graph on the controller. Drag object and
group cards to arrange the layout. **New group** creates a native group even
in a blank project. The tray exposes **Move**, **Rotate**, and **Scale**
directly. Move applies 5 cm steps, Rotate applies 15° steps, and Scale
multiplies or divides the uniform scale by 1.1. Rotation and scale use the
node's origin. Native affine placements retain their affine matrix and apply
these controls to the editable similarity transform. **Set values** opens a
numeric keypad for the current transform mode. An individual node accepts
its local position in metres, rotation offsets in degrees, or uniform scale.
A selection accepts a world-space move, rotation about the shared centre, or
a scale factor about that centre. Rotation offsets apply around X, then Y,
then Z. Hold **Apply** to see the proposed placement in the scene. The
preview includes affected descendants and selected objects. Release over
**Apply** to commit one history entry, or release away to restore the
accepted pose and keep the typed values. Save during the preview writes
the last accepted scene. Cancel, tracking loss and intervening edits
discard the draft.
[Numeric entry evidence](validation/spatial-node-values-20261209.json) · [Numeric preview evidence](validation/spatial-node-value-preview-20261209.json)

**Connect parent** attaches an eligible card to a group or the scene root
while preserving world placement. A card with an off-page parent shows
that parent's page, and **Go to parent** opens its card.
**Children** brings a group's direct
children into view with their parent at the top. **All nodes** returns to the
selected card's page in the full graph. Parent picking opens the groups at
the current parent's page and marks unavailable destinations. Cancelling
parent picking returns to the original branch and page. Press a destination
card and release over that same card to connect it. Releasing over another
card or losing the pointing controller clears the pending choice and leaves
the parent picker open.
History uses the same scene transactions for layout, transforms and
connections. Native projects and Editable GLB preserve the accepted layout
and transforms. Locked and source-owned graphs remain available for
inspection. Live headset usability remains to be tested.
[Spatial graph evidence](validation/spatial-nodes-20261209.json) · [Transform controls](validation/spatial-node-transforms-20261209.json) · [Graph navigation evidence](validation/spatial-node-navigation-20261209.json)
[Parent confirmation and stationary keyboard evidence](validation/spatial-parent-release-20261209.json)

**Nodes → Add sculpt** appends a clay sphere or empty sculpt to the scene
root or the open group's Children view. Release over the chosen starter
to begin background creation. The new object starts beside the active
mesh at the same sculpt resolution. **Cancel work** keeps the existing
scene. **Save when ready** saves the accepted result in queue order.
The tray returns to the new object's card. History records one **Add
sculpt** entry and restores the former active object and selection on Undo.
[Mounted sculpt creation evidence](validation/spatial-add-sculpt-20261209.json)

**Select objects** lets the same graph edit the viewport selection. Press and
release over an object or group card to toggle its membership. Group cards
show partial selections. The root card toggles visible objects, and
**Clear selection** clears the whole set. The marked active object and
ghosted viewport objects follow the existing selection controls.

**Group selected** makes a native group around the selected object origins.
**Connect parent** can reparent the entire selection, including across pages.
Both preserve world placement. Move, Rotate and Scale apply world-space edits
to the entire editable selection around its shared center. Steps and tracked
gestures each publish one document history entry. Changing the selection
cancels a pending link or transform, and an invalid placement rejects the
entire edit. The selection remains active when returning to other controller
tools.
[Spatial selection evidence](validation/spatial-node-selection-20261209.json)

**Nodes → Manage node** opens actions for the selected card. Rename an
editable object or native group using the shared XR keyboard, including
Unicode entry. Hide, show, lock, and unlock act on the card's object without
changing the active sculpt target. Duplicate runs on the document worker,
preserves the source paint and grouping, and selects the new copy.
Delete asks for confirmation with Cancel highlighted. Press and release on
the confirmation to start the background edit. Releasing elsewhere or losing
tracking preserves the scene. The scene and edit-authority stamps cancel an open
rename or confirmation when the target changes. During Delete, **Cancel work**
preserves the current scene and clears any queued Save for that edit.
**Save when ready** writes the accepted scene. Nodes returns to the surviving
active object. Undo restores the object and its prior selection.
[Node management evidence](validation/spatial-node-actions-20261209.json)
[Mounted Delete evidence](validation/spatial-node-delete-20261210.json)

**Manage node → Ungroup** reviews the parent of an editable native group.
Release over **Ungroup** to move its direct child groups and meshes to that
parent. Nested groups keep their contents, card positions and world placement,
including affine placements. **Cancel work** keeps the original hierarchy,
and **Save when ready** queues a native Save. On success, Nodes opens the
parent's children or the scene root, and History records one **Ungroup** edit.
Undo and Redo restore the exact hierarchy and selection. Native projects and
Editable GLB recover the accepted hierarchy with its affine placement and paint.
[Mounted ungroup evidence](validation/spatial-node-ungroup-20261209.json)

With **Select objects** on, **Manage selected** applies Hide, Show, Lock,
Unlock, Duplicate or Delete to the shared selection. Hide and Show remain
available for mixed visibility, and Lock and Unlock behave the same way for
mixed locks. Duplicate and Delete require the entire set to be editable and
held-object isolation to be off. Duplicate retains paint, grouping and bake
references and offsets the copies together by 0.6 m along scene X. Delete requires
the same release confirmation and leaves at least one object in the scene.
Undo and Redo restore the exact selection as well as the scene for Duplicate
and Delete.
[Batch object management evidence](validation/spatial-node-batch-actions-20261209.json)

Select an object card and choose **Layers** to open its sculpt or paint
layer graph. The selected object anchors named layer cards with visibility,
opacity and sculpt lock status. The panel pages through the native stack and
shows the active material field when the mesh has texture sets. **Make active**
gives an eligible object the editing role before a layer can be changed. Choose
a layer by pressing and releasing over its card. The panel also adds layers,
toggles visibility and sculpt locks, and opens the existing opacity and paint
order controls. **Rename layer** opens the shared Unicode keyboard for the
selected sculpt or paint layer, including layers on an individual material
field. **Delete layer** shows the target name and material field before
confirmation. Hold and release over **Delete layer** to start the worker.
The graph keeps at least one layer and protects locked sculpt layers.
**Cancel work** preserves the original state during preparation, and
**Save when ready** writes the accepted result. History records a single
Delete layer edit and can restore the deleted samples or paint and the
former active layer.
[Layer graph evidence](validation/spatial-layer-nodes-20261209.json) · [Naming evidence](validation/spatial-node-names-20261209.json) · [Deletion evidence](validation/spatial-layer-delete-20261209.json)

Sculpt layer visibility, opacity, deletion and resolution changes compose
the field on the selected GPU. The host groups up to 16,384 points per
batch and sends displacement terms in layer order. The GPU uses binary64
arithmetic and returns a single
binary32 field sample per point. OneAPI reuses the bounded device buffers
between edits on the same thread. Cancellation keeps the old field until
the full result is ready. Native archive validation runs on the host without
requiring a GPU to read or verify a file.
[Sculpt layer composition evidence](validation/sculpt-layer-composition-20261209.json)

Visibility, opacity and deletion recompose only coordinates from the edited
layer. Unaffected pages and stored sample bits are preserved, including
samples from older native archives. Actual sample changes supply the local
mesher with bounded regions. Large changes can exceed the existing region
budget and trigger a full surface extraction. Resolution changes compose
the complete resampled field.
[Local composition evidence](validation/sculpt-layer-local-compose-20261209.json)

The oneAPI sculpt backend now explicitly optimizes the GPU image at
`-O3` in host Debug builds. Its generated Debug object passes the layer
composition, sparse resampling and brush checks on UHD 770. The paged
allocation sweep verifies exact geometry and Undo/Redo after recoverable
`nothrow` faults and reports the number of faults it actually injects.
The CPU layer composer is built only by the headless reference profile.
[Backend and allocation evidence](validation/uhd-sculpt-verification-20261209.json)

**Hide layer**, **Show layer**, and the strength shortcut use the same
background scene worker as deletion. The layer tray stays mounted while the
GPU prepares the field and offers **Cancel work** or **Save when ready**.
The last accepted geometry stays visible during the operation. History gives
visibility and strength their own labels and restores their exact fields.
[Layer worker evidence](validation/spatial-layer-worker-20261209.json)

The sculpt opacity slider sends the newest pending value to the mesh worker.
The controller can keep moving while the GPU recomposes a detached field.
The viewport shows the newest completed preview for that slider session.
Cancel or tracking loss restores the accepted surface and retires outstanding
previews. **Apply** returns to the same layer card and queues one named
strength edit. **Save when ready** writes the accepted field.
[Live opacity evidence](validation/spatial-opacity-preview-20261209.json)

**Nodes → Materials** lists the selected mesh's native material fields with
shader model, texture resolution and the selected field's triangle count.
Press and release on a field to make it the paint target. **Paint layers**
opens that field's stack. **Edit faces** opens the texture-set face picker
and returns to Materials when picking ends. The selected field opens the
shared base color, metalness, roughness, emission and resolution controls.
Eligible sets can be converted to MToon from the graph. Locked and inactive
meshes support read-only field and layer inspection. The normal material
worker handles accepted changes, Undo and ordered Save.
[Material graph evidence](validation/spatial-material-nodes-20261209.json)

**Rename field** updates a material field's label, including the original
field of an unpartitioned mesh. The label edit retains face assignments,
material parameters, paint and the active field. The keyboard closes if
the field, object or scene authority changes during a draft.
[Naming evidence](validation/spatial-node-names-20261209.json)

**Nodes → Shape keys** shows the mesh's named keys and signed weights. Press
and release over a key card to make it the current editing target. The graph
has a signed weight slider and opens the existing Mirror controls. It can
create, duplicate or capture keys. While those workers run, the shape graph
offers **Cancel work** and **Save when ready**. **Sculpt key** opens mounted
Tools on the same controller with the selected key and object selection
intact. Choose a sculpt brush, adjust its radius and aim past the tray.
Crossing the tray, losing tracking or closing it cancels a held stroke.
Release away from the tray to record one **Sculpt shape key** edit. Save
stays in place while the worker finishes and queues the accepted result.
**Shape keys** returns to the same graph page. **Finish sculpting** restores
the regular mesh view.
**Rename key** keeps the chosen key's deltas, weight and card page intact.
Shape key names must be unique within the mesh.
History names the shape-key operation and restores the active key with its
scene on Undo, Redo and branch restoration for edits made from the mounted
graph. Losing either controller involved in the mounted Mirror or weight
controls cancels the draft.
[Shape graph evidence](validation/spatial-shape-nodes-20261209.json) · [Shape key History and Save evidence](validation/spatial-shape-history-20261209.json) · [Mounted shape sculpt evidence](validation/spatial-mounted-shape-sculpt-20261209.json)

Hold and drag on **Weight** to preview the named key over its signed range.
Release on the slider to accept one **Shape key weight** History entry.
Leaving the slider restores the accepted pose while the gesture is held.
Releasing away, losing tracking or selecting a different key discards the
draft. The mesh worker keeps the latest pending preview sample. Save during
the drag writes the accepted scene. After release, **Save when ready** waits
for the worker to publish the final pose.
[Mounted shape weight evidence](validation/spatial-shape-weight-20261209.json)

Shape weight drafts reuse the accepted surface for picking and skip building
a second picking index. A native controller test with 294,912 triangles and
12 shape keys measured median preview publication of 78 ms on Arc A770 and
81 ms on UHD 770, down from 165 ms and 168 ms. This measures the time until a
visual snapshot is ready for rendering. Dense-scene pacing in the headset
still needs verification.
[Shape weight pacing evidence](validation/spatial-shape-weight-pacing-20261209.json)

**Nodes → Joints** displays the mesh's skeleton. Cards name their actual
parents across pages. **Children**, **Parent** and **All joints** let the user
follow the hierarchy and keep the chosen joint in view. A locked rig remains
available for inspection. The active rig uses the named joint for pose rotation,
influence locks and the tracked weight brush. Brush strength, target weight and
linked-part painting use the existing controls. **Paint weights** opens Tools
on the same controller with the selected joint's brush and the object
selection intact. Adjust the brush, point past the panel and paint with the
controller tip. Crossing the panel, losing tracking or closing the tray
cancels a held stroke. After release, **Save when ready** and **Cancel
work** refer to that stroke. Save remains in the same position after the
worker publishes **Paint skin weights** in History. **Joints** returns to the
current influence and its page. To use the ordinary freehand workflow,
close Tools before starting a stroke.
[Joint graph evidence](validation/spatial-joint-nodes-20261209.json) · [Mounted weight paint evidence](validation/spatial-mounted-weight-paint-20261209.json)

For a tracked transform, choose **Move**, **Rotate**, or **Scale**, then hold
the corresponding button with the trigger. Move or turn the pointing
controller for translation or rotation. Start scale with both controllers
apart and change their separation. The preview moves the selected node and
its descendants through the existing GPU draw packets. Release the trigger
to apply one history entry. Close, tracking or reference-space loss, and a
change in edit authority discard the preview. Save during the gesture writes
the accepted scene. Tracked rotation of an affine placement turns the node
in world space while preserving its shear and reflection.
[Tracked transform evidence](validation/spatial-node-drags-20261209.json)

The live preflight connected to WiVRn and completed 240 OpenXR frames on the
Quest Pro. The runtime requested rendering on 239 frames and returned invalid
eye poses on all of them. The diagnostic build now reports render requests,
invalid eye poses and valid head poses separately. Usability still requires a
worn headset and active controllers. [Live preflight evidence](validation/live-workspace-preflight-20261209.json)

The current oneAPI Release also passed a bounded four-object sculpt workload
at 1,035,408 visible triangles on Arc A770. The median accepted geometry
snapshot arrived in 47.6 ms after a measured stroke. Cancel, Undo/Redo, ordered
Save and stale-generation rejection passed. [Production-size workload evidence](validation/live-workspace-preflight-20261209.json)

Local sculpt updates now keep bit-identical extraction tiles and canonical
edge representatives. The worker checks neighboring requests when the old
winner can disappear and keeps the existing exact-position alias rules.
Matched tests improve stroke publication on the same million-triangle scene
and produce identical native Save bytes. In two comparisons, median stroke
publication fell from 48.4 ms to 14.9–15.6 ms. [Local update evidence](validation/sculpt-local-update-20261209.json)

Local mask edits now retain scalar packets wherever their trilinear samples
remain bit-identical. On the same scene, median publication dropped from
20.1–20.2 ms to 1.5 ms, and the draw uploaded 19,296 scalar bytes across the
four measured edits, down from 2,367,488. Global Fill, local Undo and exact
Save still pass. The GPU arena still copies its existing mask buffer when
it prepares a changed snapshot. Physical-headset pacing remains open.
[Local mask evidence](validation/sculpt-local-mask-20261209.json)

## Current stage — November 27–December 8

Native VRoid creators can preview eye-bone gaze with **View → VRM look at
viewer** and the OpenXR material view palette. The fitted rig follows the
desktop camera or headset using the accepted legacy gaze curves and separate
inner and outer eye ranges. The preview retains native paint, saves the
accepted project, and restores the authored rig when stopped.
[Creator gaze evidence](validation/creator-vrm-gaze-20261208.json)

Native VRoid creators can edit first-person mesh visibility, camera anchor
and offset, and legacy gaze ranges in **Scene → VRM first-person and look-at**
or the existing OpenXR palette. The View menu previews first- and third-person
mesh policies and the mounted head camera. The camera follows the native
creator rig and the fitted shape. The same offset is refitted during export.
Standard VRM 0.0 carries the authored legacy settings. Standard and Editable
VRM 1.0 carry the fitted humanoid-head camera and compatible gaze ranges.
Editable preserves the exact original source and native view settings.
[Creator view evidence](validation/creator-vrm-view-20261208.json)

Native VRoid avatars with physical emission paint render their FLOAT
overlays in the viewport when the painted surface has a writable UV0 grid.
Standard and Editable creator VRM 1.0 export the painted radiance using
MToon emission textures and glTF emissive strength. Standard can recover the
exact native state and FLOAT32 fields from its HDR package. Editable keeps
the exact authoring project and source in its authoring package. Desktop
and synthetic OpenXR exports match byte for byte for the two painted parts
in the test avatar.
[Creator HDR evidence](validation/creator-vrm1-emission-20261208.json)

Native VRoid avatars can author a separate VRM 1.0 publication. Open
**Scene → Creator VRM 1.0 metadata** on desktop or **Materials → View
options → More views → Creator VRM 1.0 metadata** in OpenXR. Edit the
title, authors, credits, references and permissions, and select an embedded
thumbnail or import a square PNG or JPEG. The legacy publication and
original VRoid source remain available. Native Save and Editable VRM 1.0
retain both publication records. **Use legacy defaults** clears the modern
record in one undoable edit and restores inheritance.
[Creator publication evidence](validation/creator-vrm1-metadata-20261205.json)

Native VRoid creator avatars with CC0 metadata can export Standard and
Editable VRM 1.0. Use the creator VRM 1.0 commands in the universal **File**
menu. In OpenXR, use **Materials → View options → More views → Export VRM
1.0** or **Editable VRM 1.0**. Editable export retains the exact native
project and its original VRM 0.0 source. The portable view uses a +Z root,
VRM 1.0 humanoid roles, MToon 1.0 materials, expressions, look-at, and
spring chains with explicit tips. Legacy outline and UV masks are repacked
into the linear channels used by MToon 1.0. Creator projects with legacy
material expressions, nonlinear gaze curves, incompatible physics
topology, or inherited publication terms other than CC0 remain outside
this conversion path.
[Creator VRM 1.0 evidence](validation/creator-vrm1-20261205.json)

In OpenXR, **Materials → View options → More views → Avatar metadata**
opens the selected avatar's metadata. Use **Previous field** and **Next
field** to move between entries. **Edit text** opens a ray and joystick
keyboard with cursor movement, multiline entry and **U+** hexadecimal Unicode
input. Use **Previous value** and **Next value** for permissions, licenses,
and embedded thumbnails. **Image file** accepts an absolute path or a path
relative to the project directory. Unsaved projects use the home directory.
The same native worker validates and captures the image. **Save project**
writes accepted metadata while a draft is open. **Apply** records one undoable
edit. Cancel, focus loss, tracking loss or a change of selected object
discards the draft. Physical headset qualification remains open.
[OpenXR metadata evidence](validation/vrm-metadata-xr-20261205.json)

**Scene → VRM metadata** edits imported VRM 0.0 and 1.0 avatars and native
VRoid creator avatars. Each form presents its format's identity, credits,
license, and usage fields. Choose an embedded image or use **Browse** to
import a PNG or JPEG. VRM 1.0 requires a square thumbnail. VRM 0.0 accepts
rectangular images and retains the original sampler for embedded choices.
Apply records one undoable edit for the selected avatar instance. Native
projects retain imported thumbnail bytes independently of the external file.
Restore Source recovers the original metadata and thumbnail. Standard and
Editable VRM keep the accepted fields and thumbnail. Editable VRM also
retains the original source or creator recipe.
[VRM 0.0 metadata evidence](validation/vrm0-meta-edit-20261205.json) · [VRM 1.0 metadata evidence](validation/vrm1-meta-edit-20261205.json)
[Imported thumbnail evidence](validation/vrm-thumbnail-20261205.json)

VRM 1.0 gaze preview, the mounted head camera, and both export modes now
share the same gaze origin after head and eye rest edits. The view offset
stays authored in the original head frame. Preview and export convert it to
the fitted head frame, so the optical center stays in place and the neutral
gaze faces model +Z. Portable export retains the edited head and eye
transforms, bone ranges, expression ranges, and original view settings in
the editable project. If fitted gaze axes have a separate rotation pose,
reset that pose before exporting.
[Fitted gaze evidence](validation/vrm1-gaze-rest-20261205.json)

Standard and Editable VRM 1.0 now export fitted source rigs with springs
and node constraints. Export uses the fitted neutral graph and its local
collider offsets, spring centers and authored endpoints. Changed physics
frames retain the signed translation, rotation and scale used in native
preview. The emitted graph is checked for valid spring ancestry and
constraint dependencies. If an independent pose is active on the fitted
physics rig, use **Reset pose before Apply** in **Scene → Rig and shapekeys**
or **Reset pose** on the XR rig palette before exporting. Physics frames that
require shear remain open.
[Fitted VRM 1.0 physics evidence](validation/vrm1-physics-rest-20261205.json)

VRM 0.0 bone groups can author explicit endpoints on their original leaves.
In desktop **Scene → VRM spring structure**, choose a bone group and open
**Endpoints**. In OpenXR, choose **Spring structure → Edit roots → Endpoints**.
Choose a leaf, adjust its parent-local offset, and apply the structure draft.
The offset starts at the legacy seven-centimetre tip. Each leaf in a group
can have its own endpoint. Both VRM exports emit it as a meshless child and
preserve the existing bone roots and sibling order. Removing it restores
that leaf's implicit tip. [Legacy endpoint evidence](validation/vrm0-spring-endpoint-20261205.json)

VRM 1.0 spring chains can add an authored endpoint beyond the original
terminal joint. In desktop **Scene → VRM spring structure**, choose a
chain and open **Add endpoint**. In OpenXR, choose **Spring structure →
Edit joints → Add endpoint**. Adjust the parent-local X, Y and Z offset,
which starts at 7 cm along the terminal segment's direction, then apply
the structure draft. The previous terminal joint now has
editable spring parameters. The endpoint follows the authored rig in
preview and is emitted as a child node in Standard and Editable VRM.
Removing it leaves the original rig and joint settings intact.
[VRM spring endpoint evidence](validation/vrm1-spring-endpoint-20261205.json)

**Scene → VRM spring structure** and the OpenXR **Materials → View options →
Spring structure** palette now author VRM 0.0 bone groups and collider groups.
Choose original nodes as bone roots, centers and collider attachments. A root
includes its descendants in their original child order. Add or remove roots,
spheres, groups and links. Deleting a collider group remaps surviving links.
The same document transaction supplies Undo, detached preview, native Save,
and both VRM export modes. Edit bone-group comments in the desktop editor.
[Legacy spring structure evidence](validation/vrm0-spring-structure-20261205.json)

**Scene → VRM spring settings** and the OpenXR **Materials → View options →
Spring settings** palette edit imported VRM 0.0 bone groups and sphere colliders.
Select a group to adjust stiffness, drag, gravity or hit radius. Select a sphere
to adjust its local offset and radius. Apply records one undoable edit for the
selected instance. Playback and both VRM export modes use the accepted settings.
Native Save and Editable VRM preserve the authored values and the original source
container. Physical headset acceptance remains open.
[Legacy spring authoring evidence](validation/vrm0-spring-edit-20261205.json)

OpenXR now edits VRM 0.0 gaze curve keys. In **Materials → View options →
More views → First-person and look-at**, open a range and choose
**Curve keys**. Select a key and edit its time, value or either tangent.
Insert key uses an interpolated midpoint on an ordinary increasing segment.
Delete key removes the selected key. **Use linear** on the range page
removes the explicit curve. Save keeps edits in the controller draft until
Apply. One Undo restores the previous curve. The accepted keys drive gaze
preview and travel in Standard and Editable VRM 0.0. Physical headset and
stylus acceptance remain open.
[OpenXR legacy gaze curve evidence](validation/vrm0-curve-xr-20261205.json)

**Scene → VRM first-person and look-at** edits imported VRM 0.0 avatars.
Choose a source mesh policy, the original camera bone, the headset offset,
the gaze type and the four range maps. Each range can edit its legacy curve
keys. In OpenXR, **Materials → View options → More views → First-person and
look-at** edits the same policies, camera, gaze type and range values.
Apply records one undoable edit. Save during a
controller draft writes the accepted scene. The native project retains the
original container. Standard VRM 0.0 remaps the accepted camera and mesh IDs.
Editable VRM 0.0 also carries the exact selected native avatar subset.
[Legacy avatar authoring evidence](validation/vrm0-view-edit-20261205.json)

The existing desktop View menu and OpenXR Material View palette now preview
imported VRM 0.0 avatars. Explicit first- and third-person policies follow
each original mesh across all of its nodes. Auto uses the imported erase
bone and its descendants. Head camera mounts on that bone, applies the
legacy offset, and faces the avatar's forward direction. Look at viewer
evaluates the original gaze curves from the humanoid head and drives eye
bones or combines directional blend-shape percentages with supported
MToon colors and main texture offsets. Save and stopping preserve the
authored project. More material expressions
and physical headset usability remain open.
[Legacy avatar preview evidence](validation/vrm0-view-20261205.json)

In OpenXR, **Materials → View options → More views → First-person and
look-at** edits the selected VRM 1.0 avatar. Choose an original mesh node
and its visibility, select the gaze type, or adjust the head offset and
four range maps in coarse or fine steps. Apply records one undoable edit.
Save writes the accepted scene while the draft stays open. Cancel, losing
headset focus or controller tracking, and changing the source selection
discard the draft. Both VRM export modes carry the accepted settings.
[OpenXR view authoring evidence](validation/vrm1-view-xr-edit-20261205.json)

**View → VRM look at viewer** previews gaze on an imported VRM 1.0 avatar.
In OpenXR, use **Materials → View options → More views → Look at viewer**.
The same submenu contains **Toon preview**. The target follows the desktop
viewport camera or the tracked headset. The worker applies the accepted
inner, outer, up and down ranges in the evaluated head frame and drives
either the original eye bones or the directional expression presets.
The view is read-only. Save preserves the authored project and stopping
restores the original pose. The renderer retains evaluated rigid placements
and applies live object motion relative to each authored frame. Broader
material-expression coverage and physical-headset qualification remain open.
[VRM gaze preview evidence](validation/vrm1-gaze-preview-20261205.json)

**View → VRM head camera** and OpenXR **Materials → View options → Head camera**
mount the view on the selected VRM 1.0 avatar. The camera uses the
accepted head-local offset, current pose and node constraints. First-person
visibility rules apply. OpenXR anchors the camera to the headset at entry
and keeps its stereo poses and movement in tracking space. Close the preview
with Escape or select Head camera again. Save preserves the authored project.
The OpenXR **Use MToon 1.0 on set** action is now under
**Materials → Paint tools → Controls → Filters** and checks the active set.
Physical-headset checks remain open.
[VRM head camera evidence](validation/vrm1-head-camera-20261205.json)

The desktop View menu and OpenXR Material View palette preview VRM 1.0
first-person and third-person visibility on the selected avatar. Explicit
flags switch whole mesh ranges. Inherited Auto hides triangles with
head or descendant weights and hides rigid head attachments in first
person. The worker preserves material and mesh ownership, and the GPU
draws the selected spans of the existing index buffer. Editing pauses
while the preview is active. Save preserves the authored project.
These visibility-only modes use the current viewport camera.
[VRM visibility preview evidence](validation/vrm1-visibility-preview-20261205.json)

**Scene → VRM first-person and look-at** sets visibility on original
VRM 1.0 mesh nodes and edits the gaze type, head-local offset and four
range maps. Apply records one undoable edit for the selected avatar.
Both VRM export modes carry the accepted fields, including signed
output scales. Standard VRM remaps flags onto emitted mesh nodes, and
Editable VRM reopens the exact accepted project subset.
[VRM first-person and look-at evidence](validation/vrm1-view-edit-20261205.json)

The OpenXR Material View palette exposes **Node constraints**. Select
original source and destination nodes, set the constraint type and axis,
and adjust weight in coarse or fine steps. Apply uses the same validated
worker transaction as desktop. Cancel, losing focus, or losing the
owning controller discards the draft. Native Save writes the accepted
scene and keeps the draft open. Both VRM export modes carry the accepted
constraints. Physical headset validation remains open.
[OpenXR node constraint authoring evidence](validation/vrm1-constraint-xr-20261205.json)

**Scene → VRM node constraints** creates, edits and removes roll, aim and
rotation constraints on original nodes of the selected VRM 1.0 avatar.
Choose a destination and source, then set the type, axis and weight. Apply
validates the dependency graph on the document worker and records one
undoable edit. Preview and both VRM export modes use the accepted graph.
Native projects retain spring edits and the original source bytes.
[VRM node constraint authoring evidence](validation/vrm1-constraint-edit-20261205.json)

The OpenXR Material View palette exposes **Spring structure** for imported
VRM 1.0 avatars, including avatars without an original spring extension.
Pick source nodes to build a chain, insert or remove joints, choose its
center, reattach colliders, and edit collider groups and chain links.
Save writes the accepted scene while keeping the draft open. Apply
records a single undoable edit and carries the graph into both VRM export
modes. XR creates default names and retains imported names. The desktop
editor can rename records. Physical headset validation remains open.
[XR spring structure evidence](validation/vrm1-spring-structure-xr-20261205.json)

The OpenXR Material View palette exposes **Spring settings**. Use the
thumbstick to choose a joint or collider, step through its parameters,
change the collider shape, and adjust values in coarse or fine steps.
Apply publishes a single ordered edit through the same worker as the
desktop editor. Cancel, losing headset focus or controller tracking, and
changing the source selection discard the draft. The authored project stays
exact until Apply.
[XR spring settings evidence](validation/vrm1-spring-settings-xr-20261205.json)

**Scene → VRM spring structure** builds physics on an imported VRM 1.0
avatar, including a file with no spring extension. Pick a source head
and tail to fill their joint path, insert or remove individual joints,
and choose a center or world space. Add colliders to named source nodes,
assemble collider groups, and link them to chains. Removing a collider
keeps surviving bindings and clears groups left empty. Apply uses one
undoable native edit and carries the accepted graph into both VRM export
modes.
[VRM spring structure evidence](validation/vrm1-spring-structure-20261205.json)

The desktop universal menu exposes **Scene → VRM spring settings** for an
editable imported VRM 1.0 avatar. Adjust spring hit radius, stiffness, drag and
gravity, and change collider offsets, radius, capsule tail or shape. Apply
records one undoable edit for that avatar instance. Restore original recovers
the imported settings. The native project retains the original source bytes
and publishes the accepted settings to detached desktop and XR playback and
both VRM export modes. Editable VRM recovers the exact exported avatar subset.
Broader headset and accelerator checks remain open.
[VRM spring editor evidence](validation/vrm1-spring-edit-20261205.json)

The desktop View menu and XR Material View palette can play and stop
imported VRM 0.0 and 1.0 springs for the selected avatar. Legacy bone groups
follow the original child order and traverse every branch. Terminal joints
use a virtual 7 cm tail and collider offsets use the legacy Z convention.
The mesh worker resolves
the original constraint pose before stepping spring chains with world or
center-relative history and sphere or capsule contacts. The detached GPU
skin and rigid attachments move together. Save preserves the authored
project during playback, and stopping restores the authored view and
editing. Playback on creator rigs with separately edited rest skeletons and
broader avatar and headset qualification remain open.
[Native VRM spring playback evidence](validation/vrm1-spring-preview-20261205.json)
[Legacy VRM spring playback evidence](validation/vrm0-spring-preview-20261205.json)

Avatars made with the VRoid creator can play springs directly after
reshaping. The mesh worker uses the same collider refit as Standard VRM
export, verifies the saved licensed rig and keeps the refit for the
preview session. The source group is accessible from a skinned part or
generated groom. The native project saves exactly and restores the
authored pose when playback stops. Three-vrm matches the unit-scale
export. Its scaled comparison explicitly applies the native uniform
scale to legacy collider radii and forces.
[Shaped VRoid spring playback evidence](validation/creator-spring-preview-20261205.json)

Native VRM 1.0 preview now evaluates imported roll, aim and rotation
constraints in original-node dependency order. The shared mesh worker
uses the detached result for GPU skinning, rigid descendants, normals and
picking. Texture painting and skin weighting use the same evaluated contact
geometry. Ordered Save and Undo keep the authored transforms, original
bytes and paint exact. Three-vrm independently matches the driven node
matrices.
[Native VRM node constraint evidence](validation/vrm1-constraint-preview-20261204.json)

Bake donors, recipients and explicit cages now use the displayed VRM 1.0
constraint pose, including when a donor or cage is hidden. Freehand
retopology uses the same pose for placement, first material transfer, and
reopening a patch over its hidden guide. Save, Cancel and Undo preserve
the source rig and original graph. The typed MToon normal guard still
rejects patches whose frame exceeds its angular bound.
[Constrained Bake and retopology evidence](validation/vrm1-constraint-projection-20261204.json)

Standard and Editable VRM 1.0 now export existing avatars with spring bones
or node constraints after uniform resizing. Export converts the portable
mesh, morph deltas, node translations and inverse binds into the resized
model units. Spring radii, forces, collider endpoints and the head-local
look-at offset use those units. Draft and saved projects retain their original
authoring data, and Editable VRM reopens that data exactly. Three-vrm
reproduces spring, collider and all three constraint behaviors at both
tested sizes. Nested DomeD and synthetic OpenXR export the same files as
the Document worker. Reflected and nonuniform physics placement remain open.
[VRM physics scale evidence](validation/vrm1-physics-scale-20261204.json)

Dome Sculpt now requires hardware OpenGL and an available GPU for the
selected compute backend. ONEAPI is the default. CUDA and ROCm remain
explicit build choices. Desktop and OpenXR refuse software OpenGL or missing
compute hardware. Command-line export also requires the selected compute GPU.
CPU numerical and sanitizer references build as opt-in headless tests and
refuse installation. CTest verifies that the application refuses desktop,
OpenXR and both export entry points when the selected GPU is unavailable.
CTest now checks five refused CPU configurations in both the oneAPI Release
and headless reference build trees. The current Release binary on Arc A770
passes demo GLB export and three synthetic OpenXR frames, and refuses forced
llvmpipe for both FLTK and OpenXR. Every desktop viewport enforces hardware
OpenGL, including the native context-lifetime fixture. The Arc A770 Release
passed 18 lifecycle checks across three hide/show cycles, six selected CTest
checks for hardware rendering, software refusal and compute availability, and
both hardware and software-refusal cases under nested DomeD Wayland. The headless
reference passed both CPU configuration and installation refusal tests.
Voxel remeshing now evaluates closest distance and shell parity on the
selected GPU. The worker authenticates the closed source and uploads one
BVH. Lattice batches keep traversal and crossing state on the device.
Sorted crossing continuations retain nested cavities, including rays with
more crossings than the local buffer can hold. The worker publishes only
the complete sparse sculpt, and keeps the original mesh, paint, rig and
pose. An exterior point outside the source bounds stays exterior even
when very close crossings merge on a thin shell. Arc A770 and UHD 770
match the reference fields exactly across five fixtures. Native Wayland
and synthetic OpenXR exercise the normal remesh controls. Larger oneAPI
voxel jobs still need latency work.
[GPU voxel remeshing evidence](validation/gpu-voxel-remeshing-20261129.json)

Isotropic triangle remeshing now projects split, collapse, flip and relax
candidates and output corners on the selected GPU. The worker retains chart
and facing constraints, applies topology changes in order and rejects partial
hits when a query reaches its work limit. Arc A770 and UHD 770 reproduce five
archived host results byte for byte. Nested DomeD and synthetic OpenXR exercise
source retention and exact Undo through the native controls. Quad remeshing
remains open.
[GPU triangle remeshing evidence](validation/gpu-triangle-remeshing-20261129.json)

Triangle remeshing now submits up to 4,096 projections per batch. The median
3,844-triangle fixture fell from 12.28 to 1.65 seconds on Arc A770 and from
10.25 to 2.14 seconds on UHD 770. Geometry, UVs, material and corner provenance,
and native project saves matched the previous results. Larger fixtures still
need latency work.
[Triangle remeshing batch evidence](validation/gpu-triangle-remeshing-batches-20261129.json)

Isotropic remesh reprojects standalone native paint onto the new object. Source
chart constraints carry through texel matching, including UV seams and reflected
placement. The output keeps the editable layer stack, HDR emission and native
Bake maps at the source resolution.
[Native remesh paint evidence](validation/triangle-remesh-native-paint-20261129.json)

Isotropic remesh now also transfers standalone imported Core PBR. The source
sampler resolves independent UV streams, transforms, tint, alpha and prior Bake
coverage into a writable atlas with canonical normals and FLOAT emission.
Standard GLB carries the projected material and Editable GLB restores the whole
scene.
[Imported PBR remesh evidence](validation/triangle-remesh-imported-pbr-20261129.json)

Isotropic remesh also projects static standalone MToon and its independent
Core PBR roles. The output retains shared Base/Shade images, view-space MatCap,
hidden layers and supported paired Bake. The portable compiler carries shear
and reflection into mesh geometry and retains the parent hierarchy so both
GLB materials share an explicit tangent frame. Editable GLB preserves the
exact native project. Combined vertex tint with colour paint or Bake remains
open.
[Typed MToon remesh evidence](validation/triangle-remesh-mtoon-20261129.json)

Prepared MToon normal domains now transfer through isotropic remesh. The
worker keeps both intrinsic normal roles independent from the active Bake,
including retained normal overrides, partial material coverage, masks and
FLOAT emission. Clear Bake reveals the intrinsic detail on the new atlas.
Standard and Editable GLB expose the supported paired normals, and the native
project preserves the original preparation.
[Prepared MToon remesh evidence](validation/prepared-mtoon-remesh-20261129.json)

Standalone double-sided MToon 1.0 now keeps its separate back-face Bake
through isotropic remesh, preview, subsequent Bake, and both GLB exports.
Historical guides that also need an independent PBR colour projection remain
outside this transfer.
[Two-sided MToon remesh evidence](validation/two-sided-mtoon-remesh-20261129.json)

Isotropic remesh now retains native texture sets and prepared PBR fields.
Material seams constrain the GPU source charts, the new collection binds
to real polygon IDs, and each slot keeps its raster resolution, layers and
supported material/Bake data. Standard GLB emits supported PBR and MToon
sets as separate primitives, including reflected and sheared static MToon
meshes. Editable GLB also restores the source fields and original binding.
Two-sided native MToon 1.0 slots retain independent back-face normals through
remesh and texture resolution changes. Standard and Editable GLB can emit a
separate back-face primitive for each visible two-sided slot. The Standard
FLOAT package validates the material corners in the affine export frame.
The 50 mm default now works for the previously rejected two-sided fixture.
If normal validation detects an incompatible back-face direction, the
worker can pack the projected source UVs without rotation and validate both
sides again. It keeps the requested edge length and the original geometry
transfer work budget.
For eligible static OBJ and FBX meshes, **Prepare editable texture atlas**
now keeps the source material assignments on one mesh with independent paint
layers. Unit UV0 charts may overlap across materials. Meshes without textures
or authored UVs get a material-aware atlas. The original source and captured
resources stay with the imported group. Isotropic remesh carries the editable
layers and intrinsic PBR maps through subsequent passes. Standard GLB preserves
the separate materials. Editable GLB restores the native project. Textured
slots with normal maps, alternate UVs, or overlapping charts within a slot
still use the per-primitive import path.
The oneAPI Release fixtures verify a textured OBJ with two overlapping
UV0 charts and an FBX with generated UVs. They exercise source capture, native
painting and viewport publication, two remesh passes, and both GLB exports.
Arc A770 and UHD 770 each pass 81 import checks and produce byte-identical
GLBs. The Arc A770 also passes 2,158 triangle-remesh checks and 112 texture-set
controls. The Khronos validator reports zero errors and warnings across all
four exported GLBs.
[Texture-set remesh evidence](validation/texture-set-remesh-20261129.json)
[Two-sided texture-set evidence](validation/two-sided-material-sets-20261129.json)
[Default-edge MToon remesh evidence](validation/oriented-mtoon-remesh-20261129.json)

Mapped PBR slots expose the existing FLTK and OpenXR layer and paint-resolution
controls. Coarsening filters authored paint on the selected GPU. Enlarging
preserves each authored cell exactly. The worker checks the reconstructed
coverage and keeps the original images, sampler settings, UVs and assignments.
Arc A770 and UHD 770 saves agree byte for byte. The nested DomeD and synthetic
OpenXR controls also produce the same resized project after ordered Save.
[Mapped texture-set resize evidence](validation/mapped-texture-set-resize-20261204.json)

Native UV0 PBR slots can be Bake recipients and donors. The existing GPU
projection assigns donor hits to their material even when slots reuse UV0.
The selected recipient gets separate colour, ORM, emission and canonical
tangent-space normal maps beneath its paint. Clear Bake reveals its intrinsic
images and preserves the reusable recipe. The reflected and sheared fixture
also preserves HDR radiance in the FLOAT Bake and in both GLB exports.
Intel Arc A770 and UHD 770 produce identical native and GLB files. Nested
DomeD and synthetic OpenXR reproduce the same accepted Bake.
[Mapped texture-set Bake evidence](validation/mapped-texture-set-bake-20261204.json)

Mapped UV0 slots support face picking, reassignment, renaming and creating
a separate set from picked faces through the native material tools.
Reassignment uses the destination set's material and preserves each slot's
original image, paint and Bake owners. Creating a set copies those owners
into an independently editable field and keeps the original OBJ resource
capture. The transaction checks the destination UVs analytically, including
overlaps below a paint texel, before publishing. On static native triangle
meshes with ordinary UV0 PBR slots, assignment automatically packs conflicting
charts and reprojects editable layers, Bake and intrinsic images on the
selected GPU. Incoming faces use the destination's intrinsic material. Paint
and Bake stay with triangles that already belonged to each slot. Every slot
keeps intrinsic samples for the whole new atlas, including empty slots, so
another assignment can use them. The original mesh, images, paint and Bake
remain in a hidden, locked source object in the same project. Undo restores
the atlas, membership and source together. Native FLTK under nested DomeD
and synthetic OpenXR saved the same repacked scene byte for byte. The DomeD
run also checked closing the material editor and exact Undo.
[Mapped texture-set face editing evidence](validation/mapped-texture-set-membership-20261204.json)
[Mapped texture-set repack evidence](validation/mapped-texture-set-repack-20261204.json)

Static native polygons with plain PBR paint can create their first set
from picked faces. Picking uses the logical polygon ID, so a quad or N-gon
stays one face in the material editor. Reassigning overlapping UVs packs
the charts, reprojects paint and Bake, and preserves the ordered face and
corner IDs, edge topology, original positions and authored normals. The
worker checks that each assigned triangle has a paint texel at its slot's
resolution before publication.
[Polygon texture-set repack evidence](validation/polygon-texture-set-repack-20261204.json)

Material reassignment also repacks plain triangle meshes and honours
explicit UV seams on static triangles and polygon boundaries. It retains
the recorded seam flags and keeps the two sides separate when their
original UVs coincide. When a cut has another route around it, the packer
can introduce another chart boundary while keeping compatible neighbours
joined. Seams inside a single polygon or at nonmanifold edges and typed
materials still need their own repack adapters.
[Explicit UV seam repack evidence](validation/texture-set-seam-repack-20261204.json)

Native PBR polygons with independent corner RGBA can create texture sets
and repack overlapping UV charts. The authored colour field stays attached
to the stable polygon corners. The viewport and alpha-mask picking use
those same samples, including separate tints on either side of a shared
edge. Standard and Editable GLB emit linear `COLOR_0` with per-material
alpha policy. The repacked mesh can donate the authored colours to a Bake
with colour preparation enabled. Paint stays editable above the retained
Bake, and the original corner field remains in the hidden source.
Nested DomeD and synthetic OpenXR saved the same project as the
native worker.
[Corner colour texture-set repack evidence](validation/corner-color-texture-set-repack-20261204.json)

Material reassignment also repacks eligible native MToon UV0 texture sets.
The selected GPU resamples static texture roles into the new atlas. Primary,
secondary, and empty material slots keep independent bindings, and shared
Base and Shade maps remain shared. Intrinsic normals retain their directions
in the new sampling frame. Double-sided and deforming native MToon 1.0 use
uniform UV chart packing and a separate normal grid for each material. The
normal transform keeps its axes when the skin and shape keys change. The
worker checks both surface directions after quantization. Standard and
Editable GLB preserve the transformed normal coordinates on the tested
deforming meshes. Rigidly skinned faces with compatible planar shape keys
also export explicit tangents. The blended-skin fixture leaves tangent
generation to the GLB reader. Prepared source-coordinate domains still need
separate support.
[MToon texture-set repack evidence](validation/mtoon-texture-set-repack-20261204.json)
[Double-sided MToon texture-set repack evidence](validation/mtoon-backface-repack-20261204.json)
[Deformable MToon texture-set repack evidence](validation/mtoon-deformed-repack-20261204.json)

A material UV repack now preserves imported Core PBR UV0 normal maps on
eligible native texture sets, including skinned and shape-key geometry.
Uniform chart scaling preserves their sampling axes and handedness. Bake
keeps Core PBR and MToon 1.0 normal directions independent on the posed mesh.
Standard and Editable GLB place Core PBR on the default material and expose
MToon through a material variant when both intrinsic roles coexist. Each
material retains its own normal texture and UVs. Those GLBs depend on the
viewer to generate tangent frames.
[Core PBR normal repack evidence](validation/core-normal-repack-20261204.json)

Native MToon 0 texture sets with skinning and shape keys now preserve the
shared `_MainTex` axes during material UV repacks. The GPU resamples the legacy
surface roles together and keeps view-space MatCap, Core PBR maps, and writable
paint on their respective sampling domains. Posed Bake retains the legacy
view-facing normal on both sides. Native projects and Editable GLB retain
the exact typed material and paint. The portable preview in Editable GLB
uses Core PBR. Standard GLB export still requires a legacy material adapter.
[Legacy MToon normal repack evidence](validation/mtoon-legacy-normal-repack-20261204.json)

Native MToon 0 and 1.0 material repacks now keep the original ordered UVs for
scrolling, rotation, and animation masks. Rendering and alpha picking use
that stream. Paint and Core PBR stay on their separate coordinates.
Standard GLB transfers the original animated UVs and typed roles for the
unpainted MToon 1.0 fixture. Editable GLB retains the complete project with
independently painted MToon 0 or 1.0. Portable composition of live source
animation with static paint remains open.
[Animated MToon repack evidence](validation/mtoon-animated-repack-20261204.json)

Isotropic remesh now carries the authored animated MToon UVs into each new
polygon corner using the GPU's source triangle and barycentric weights.
Chart constraints preserve UV folds, seams, and UV gradient changes on a
planar source. Curved charts use projected corner samples. The editable
paint atlas and Core PBR maps transfer separately. Native MToon 0 and 1.0
retain their original images and continue animating after repeat remesh,
including under reflected placement. The project keeps the source rig and
pose.
[Animated MToon remesh evidence](validation/mtoon-animated-remesh-20261204.json)

Freehand Retopology Apply now transfers animated MToon 0 and 1.0 texture
sets from eligible posed triangle and polygon guides. The GPU matches
points just inside each patch corner. Edge and centre samples check that
the new triangle can carry the projected coordinates within a tolerance
based on the source texture sizes. A patch edge aligned to an authored UV
seam keeps separate display vertices and one connected editable edge.
Unresolved material or UV boundaries leave the draft and scene intact.
The original shader and images remain live, Core PBR and editable layers
use the new paint atlas, and subdivision inherits the previous patch's
corner weights. Controller pressure can place patch points on a texture-set
guide. Standard GLB preserves the animation mask and separate coordinates
for the unpainted MToon 1.0 seam fixture.
[Animated MToon freehand retopology evidence](validation/mtoon-animated-freehand-20261204.json)

Freehand Apply now clips each nearby coplanar guide triangle to the interior
of the new patch triangle and checks the UV error at every intersection
vertex. This detects strips that fall between the GPU projection samples.
Compatible strips still transfer. The host reuses the posed source BVH and
the worker's cancel and work budgets.
[Narrow animated UV boundaries evidence](validation/mtoon-planar-retopology-20261204.json)

Freehand Apply now finds where a tilted source facet could supply the
closest point. It clips that region to the new triangle in the same world
metric used by the GPU matcher. When its UVs disagree with the fitted UVs,
the worker places extra GPU queries inside the region to check the actual
nearest facet. A narrow bent strip with incompatible UVs is rejected, a
compatible strip transfers, and an incompatible surface behind the nearest
guide does not prevent Apply. The checks cover reflected and sheared
placement.
[Bent animated UV boundaries evidence](validation/mtoon-curved-retopology-20261204.json)

Freehand Apply now clips each triangle's nearest-edge and nearest-vertex
regions to the patch and looks for the closest potential UV mismatch
inside each region. GPU queries confirm the actual source geometry.
Source barycentric clipping also covers near-grazing facets without
dividing by the normals' dot product. Native fixtures verify
compatible and incompatible projections to source edges and vertices lying
outside the patch outline, and a mismatch on a nearly perpendicular facet.
The worker still samples ownership where several source regions compete.
[Nearest-feature animated UV evidence](validation/mtoon-feature-retopology-20261204.json)

Freehand Apply now narrows animated UV coverage checks using the seven
source points already matched by the selected GPU. Their nearest-point
cells bound the distance across each patch triangle. A guide triangle must
overlap the resulting search bounds, and a conflicting feature can be
skipped when one of the known source points is strictly closer throughout
its candidate region. Arc A770 took about half as long on three generated
guides from 8,192 to 32,768 triangles. The saved projects match the preceding
release byte for byte. Continuous ownership on competing curved surfaces
and representative production-mesh latency remain open.
[Animated retopology scale evidence](validation/mtoon-retopo-scale-20261204.json)

Native Bake now evaluates an animated MToon 0 or 1.0 donor at a chosen time.
The desktop dialog and XR projection controls set the time in seconds.
The recipe stores it for recall and rebaking. The selected GPU samples
the mask and material images at the retained coordinates, including
nonuniform mask values used to determine the normal-map frame. Bake stores
base color, alpha, linear emission, and separate Core PBR and MToon normals
on the posed target. This route covers eligible intrinsic native donors
with UV0 or the ordered coordinates retained by material repacking.
Animated prepared-source normal domains still need a separate adapter.
[Frozen MToon Bake evidence](validation/mtoon-frozen-bake-20261204.json)

Stationary native MToon 1.0 surfaces can now donate their intrinsic normals
before their first Bake, including the individual fields of a repacked
texture-set mesh. The GPU samples each normal texture at its own coordinates.
A MToon recipient records separate Core PBR and MToon directions, including
when the projection hits the donor from behind. A standalone donor with a
Core PBR normal map keeps it independent of its MToon normal. Bake uses the
typed base image when the donor has no Core base image and retains emission
as linear FLOAT data. The donor and its material fields remain unchanged.
[Intrinsic MToon Bake donor evidence](validation/mtoon-intrinsic-bake-donor-20261204.json)

When a chart contains an explicit UV pin, material reassignment now keeps
that chart's UVs fixed and reserves its padded bounds. Movable charts pack
around those bounds using the UV editor's rectangle packer. The worker
verifies triangle winding and overlap before transferring paint and Bake.
If two fixed charts overlap or their padded bounds leave too little room
for movable charts, the project and Undo history remain exact.
[Pinned UV chart repack evidence](validation/texture-set-pin-repack-20261204.json)

Material reassignment can repack ordinary native skinned meshes and meshes
with shape keys. A UV-only vertex copy keeps its skin weights and shape-key
deltas. Its saved normal origin keeps smoothing continuous across the new
UV split in the viewport, shape sculpting and portable GLB morph targets.
The project keeps the pre-repack rig, pose, layers and Bake in its hidden
source object.
[Deformed texture-set repack evidence](validation/deformed-texture-set-repack-20261204.json)

A deformable native PBR normal Bake now survives a material atlas repack that
changes its UV derivatives. The texture-set topology retains the original UVs
for MikkTSpace, and the Bake samples move to the new paint atlas. The viewport
rebuilds the tangent basis from the current posed mesh. Bake uses that basis
when the mesh donates normal detail or receives a new Bake in its current pose.
Standard and Editable GLB carry the original rest tangents and shape-key
tangent endpoints alongside the new texture coordinates. Nested DomeD and
synthetic OpenXR reproduced the native project exactly.
[Deformable normal Bake repack evidence](validation/dynamic-normal-repack-20261204.json)

Native PBR texture sets bound to an imported VRM 1.0 rig now repack both
material ranges without losing the live link. The worker verifies the
original skin before changing the atlas. The hidden, locked source keeps
its saved pose and stores the original link in its Rig Restore data. Later
avatar pose and rest edits update the repacked mesh. Explicit Rig Restore
can reconnect the archived atlas to the current source pose. Native Save,
Undo and Redo retain the packed mesh and archive together. Both GLB and
both VRM modes preserve the tested posed geometry and material ranges.
Refined imported skins and retained material frames still need adapters.
[Linked texture-set repack evidence](validation/linked-texture-set-repack-20261204.json)

Standard and Editable GLB place native skinned surfaces at scene roots while
keeping their joints under the original group and object transforms. For
reflected placement, the portable rest mesh and morph directions use a
reflected basis. The exporter adjusts triangle winding, tangent handedness
and inverse binds to preserve the posed surface. Both repacked GLBs and six
affine skin fixtures pass Khronos validation with zero errors and warnings.
Exports with original imported rig graphs retain their existing placement.
[Native GLB skin placement evidence](validation/native-glb-skin-roots-20261204.json)

Native polygons with a single nonoverlapping paint atlas retain their
independent corner RGBA, editable paint and Bake through isotropic remesh.
The ordered GPU hits compose weights through the original colour basis and
preserve both sides of a colour seam, including under reflected placement.
Standard GLB retains linear `COLOR_0` with alpha and a separate base texture.
Native projects and Editable GLB retain the original and derived colour
fields.
[Native corner colour remesh evidence](validation/triangle-remesh-corner-colours-20261203.json)

Isotropic remesh also supports corner RGBA on textured Core PBR polygons
produced by the glTF polygon conversion. The selected GPU samples the source
texture roles onto the new atlas, with the original corner tint kept separate
from the base texture and editable colour paint. Clear Bake exposes the
projected intrinsic material. Standard GLB preserves the alpha mask, separate
`COLOR_0` and explicit tangents for the projected UV0 normal map. Editable GLB
reopens with the original glTF retained in the polygon source chain.
[Imported polygon colour remesh evidence](validation/triangle-remesh-imported-polygon-colours-20261204.json)

Isotropic remesh now accepts paintable, overlapping UVs on a single native
polygon atlas. The GPU matches each destination sample to its original triangle
before it reads the shared pixels. The replacement atlas gives the former UV
recipients independent paint regions and preserves their own corner tint and
normal frames. A localized stroke and partial Bake survive on both recipients,
including under reflected placement. The same transfer works for uncoloured
polygons with Core PBR textures and for native Bake-only polygons. A painted
polygon with an unpaintable UV face refuses transfer before publication.
Separately prepared corner fields and texture sets with independent corner
colours still need adapters.
[Overlapping polygon remesh evidence](validation/triangle-remesh-overlapping-uvs-20261204.json)

Repeat isotropic remesh follows the authoring mesh's logical vertex identities.
It reconnects compatible corners for topology operations and keeps UV and
colour discontinuities constraining the GPU projection charts. The result
keeps connected editable edges across attribute seams. Attribute-only inputs
can reconnect copies along exact shared edges while keeping shells that meet
at just one point separate. In the repeated painted-grid fixture, a 38 mm
first pass produced 318 faces and a 50 mm second pass reduced it to 266.
The saved result retained editable paint, corner provenance and exact Undo
and Redo.
[Connected polygon remesh evidence](validation/triangle-remesh-connected-topology-20261204.json)

Volume Geodesic now propagates closed-mesh
bone fields on the selected GPU. The Arc A770 results differ from the headless
reference by at most `5.96e-8` in the two tested resolutions. Native FLTK and
synthetic OpenXR save the same project byte for byte. The native worker and
FLTK tests cover atomic Undo and Redo. CUDA and ROCm compile the shared kernel
and refuse missing devices.
Open avatar parts still use surface methods. Production-size assemblies,
positive AMD and NVIDIA runs, and physical headset testing remain open.
[GPU volume binding evidence](validation/gpu-volume-binding-20261128.json)

Surface Heat now solves on the selected GPU for open and closed surfaces.
The worker prepares the visibility and sparse factors. The GPU keeps the
matrix and all iterative vectors resident through the refined solve. Only
convergence scalars return during iteration. Twelve retained and native
VRoid archives match the preceding output byte for byte. Nested Wayland
and synthetic OpenXR pass on Arc A770. The larger owning cases took 12.7–14.8
seconds on Arc in the focused run. The preceding host-solver run took
4.3–7.0 seconds on the same fixtures. Dispatch and convergence latency still
need work. CUDA and ROCm kernels compile and refuse unavailable devices.
[GPU Surface Heat evidence](validation/gpu-surface-heat-20261128.json)

The GPU now calculates the Surface Heat step and direction coefficients and
checks the recursive residual itself. The worker checks one status record
per bounded batch and still replays the true residual before accepting a
field. The traced open-grid fixture issued 58 memory-copy calls, down from
629. Across three alternating runs on Arc, the median native male VRoid fixture
took 9.83 seconds with batching and 10.28 seconds with the preceding GPU solver.
The run-to-run times overlap. The saved project matched in all six runs.
[Batched Surface Heat evidence](validation/gpu-surface-heat-batches-20261128.json)

Surface Heat now allocates a separate solve for each distinct admitted joint
set. Components with one admitted joint receive exact unit weights without a
device field. The retained 19-part female and male VRoid cases submit 65,355
and 68,324 rows across all joint fields. The preceding whole-mesh solves
would submit 90,679 and 93,478. The median native male bind was 8.93 seconds
across three alternating Arc trials, down from 9.08 seconds. All six saves
match exactly, and the timing change is small.
[Compact Surface Heat evidence](validation/gpu-surface-heat-domains-20261128.json)

Weight transfer now traverses the source BVH on the selected GPU. The
worker uploads the index once, then receives each batch's triangle IDs,
barycentric weights and visit count. The original radius, triangle-ID tie
rule and native weight normalization still apply. On Arc, native Wayland
and synthetic OpenXR reproduce the preceding bind exactly. All 38 compared
native projects and exports match byte for byte. CUDA and ROCm compile the
new query and refuse unavailable devices.
[GPU weight transfer evidence](validation/gpu-weight-transfer-20261128.json)

Native skin pose evaluation now runs on the selected GPU. The worker
validates skin rows and computes the joint and inverse-transpose palettes.
The GPU reuses both palettes across bounded vertex batches and returns
weighted positions and normalized authored normals. Rig preview, posed
Bake and skinned shapekey sculpting share this path. Cancellation still
discards the detached pose. Native project and linked HDR Editable GLB
fixtures match the headless reference and the previous HDR checkpoint.
Original graph authentication and placement matrices remain host work.
Positive ROCm and CUDA device runs and physical headset checks are pending.
[GPU skin pose evidence](validation/gpu-skin-deformation-20261129.json)

Native weighted shape-key positions and geometric normals now run on the
selected GPU. The worker authenticates seam groups by their evaluated
positions, original vertex identities and skin rows. The GPU keeps the
blended positions resident through face normal calculation and sums each
group in original triangle order. High-valence groups continue in bounded
chunks. Zero weights and terms that cancel preserve the authored rest normals.
Canonical native preview uses the original topology's smoothing groups.
Imported graph placement asks only for the blended positions it consumes.
The qualified 70-target fixture preserves bit-exact positions at an
8,213-face seam and stays within `1.34e-7` of the normal reference on both
Arc A770 and UHD 770. Arc passes 106 Release tests, nested DomeD Wayland
and synthetic OpenXR. CUDA and ROCm compile and reject missing devices.
[GPU morph geometry evidence](validation/gpu-morph-geometry-20261129.json)

Retained artist corner frames now blend authored normal and tangent deltas
and apply ordered skin influences on the selected GPU. One joint palette
and each batch's influence rows serve the requested PBR, MToon and canonical
roles. The preview and Bake consumers receive raw directions and their
authored handedness. N-only roles carry only normals. The worker authenticates
the split layout, prepares the joint palette and rejects singular outputs.
The 17,013-corner fixture matches its independent oracle bit for bit on Arc
A770 and UHD 770 and covers masked roles and cancellation. Arc passes 115
Release tests, nested Wayland and synthetic OpenXR. All 23 saved projects
and exports match the preceding evaluator in the same Arc pipeline.
[GPU corner-frame evidence](validation/gpu-corner-frame-20261129.json)

Imported rig placement now evaluates weighted vertex positions on the
selected GPU after authenticating the original graph and preparing the
joint matrices on the worker. The device preserves the 64-bit-significand
affine point calculation, ordered binary64 weights and final binary32
conversion used by the viewport, Bake metrics and weight picking. The
17,019-vertex fixture matches the wide host oracle bit for bit on Arc A770
and UHD 770, including mixed weights, cancellation at large coordinates,
and overflow and underflow rejection. Arc passes 136 Release tests,
nested Wayland and synthetic OpenXR. All 24 tested projects and exports
match the scalar placement stage in the same Arc pipeline. The allocation
sweep covers 2,307 observed denials and 13 exact runtime recoveries.
[GPU original rig placement evidence](validation/gpu-source-skin-world-20261129.json)

Imported linked rigs can prepare PBR vertex colors and receive a posed
Bake in the same operation. The GPU samples the original material images
onto the existing paint atlas. The source material, editable tiles, skin,
and shape keys remain in the project. The same result now serves as a donor
and exports through Standard and Editable GLB. Both emit a Core PBR material
and a MToon 1.0 variant with separate color, normal, and emission images.
The normal images are encoded in the emitted rest tangent frame. Preparing
colors on an existing writable atlas retains the prior independent Bake
and sparse editable layers. A partial rebake keeps all prior channels
where its new projection misses. Native Save, Editable GLB and Undo
retain the exact before-state. A posed Bake can now prepare colors and
intrinsic normals together on a linked import with compatible shared
attributes. The worker evaluates the active corner directions on the
selected GPU and encodes projected normals against that posed frame.
The two intrinsic normal planes remain available after Clear Bake, and
the projected material serves as a donor and exports through both GLB
modes. After color preparation, a supported prior canonical Bake on the
same atlas now converts its PBR and MToon normal texels into the explicit
basis of the current object-local pose. The initial conversion preserves
coverage and all other channels. A partial rebake inherits converted
texels at projection misses. The original canonical Bake remains in the
normal receipt, and Save and Editable GLB reopen with its replayable
sampled error. The current receipt checks PBR front faces and both MToon
sides after bilinear filtering across clipped triangle footprints. It
reprojects the old derivative PBR background and compensates for partial
coverage while carrying the coverage bytes forward. A separate back-face
plane preserves different historical MToon directions where projection
misses. The viewport and GPU Bake donor sample that plane on back faces.
Earlier center-only and front-face receipts remain readable. Native
projects and the embedded GLB project preserve the extra plane. Standard
and Editable GLB now expose both normal maps through the MToon material
variant. The back primitive reverses winding and the base and morph normal
directions. It shares positions, tangents, UVs, skin weights and the other
material textures with the front. An alpha mask hides it in the default
Core PBR view. Standard and Editable VRM 1.0 export the two MToon materials
as the direct bindings on one original avatar mesh node. The node carries
the same skin, morphs and first-person annotation. The material remapper
forwards supported expression bindings to both sides, and the existing
graph path retains look-at and spring data. Paint, FLOAT Bake and its
history can be recovered from either package. Prepared materials retain
the existing Bake atlas resolution. Editable export resolution applies to
newly compiled source paint. The release passes 152 targeted regressions
on Arc A770, six checks under nested DomeD Wayland, and 23 OpenXR checks
with synthetic tracking and hardware stereo. Prepared VRM materials that
share their source base and shade image now keep the compiled shade atlas
separate from its expression factor. Both sides apply the same preset and
custom shade targets. Mixed weights match the native reference across
partial Bake coverage, including a shade channel with a neutral value of
zero. Earlier Standard and Editable packages still reopen. When the fixed
emission in an animated channel is proportional to the source response,
both VRM exports now preserve that response in the compiled emission atlas.
This includes neutral-zero channels, mixed weights, and independent static
HDR channels. The exact native FLOAT Bake remains embedded. The prepared
base-color atlas now preserves RGB and opacity expressions when the paint
and the source response are proportional in each changing channel. Both
VRM modes share the resulting factor and texture across the two sides.
Changing mask alpha requires uniform source alpha and a proof that the
entire expression weight range stays on one side of the cutoff. The
blended and stable-mask fixtures recover the exact project, including its
hidden editable paint layer. A failed proof preserves the prior file.
Prepared VRM 1.0 Bakes also preserve texture-transform expressions when the
compiled atlas can stay fixed. An axis with a shared, nonzero expression
scale and common offset uses inverse UV coordinates and a matching static
texture transform. An axis with differing targets or a zero scale requires
invariant baked texels. Retained MToon roles recover their original image,
sampler and UV transform. Core glTF texture coordinates still point directly
to the Bake atlas for viewers without the texture-transform extension.
The portable exports reject source motion that would change a varying
texture already folded into the Bake. The three-vrm 3.6.0 MToon shader uses
UV0. The split-coordinate exports require a renderer that honors the UV
selector for each texture. Native Open restores the embedded project exactly.
Import Mesh now retains authored MToon texture coordinates through UV7
when the embedded project is absent. Both the original layout and an
independent writable atlas preserve the live role coordinates, including
when generated Core PBR coordinates occupy the same index in native preview.
Arc A770 and UHD rendered identical pixels before and after atlas preparation.
Nested DomeD Wayland and OpenXR with synthetic tracking verify Import, Cancel
and ordered native Save. Standard and Editable VRM now retain the LDR
fixture's transformed UV3 normal, separate UV7 rim and authored corner
directions from either import layout. Standard output is byte-identical
across the two layouts. Both portable views match the original pixels on
Arc and UHD, and Editable preserves the exact native subset. DomeD's
universal menu exercises Standard export. The OpenXR loader with synthetic
tracking exercises Editable export and cancellation. Archive-free Standard
and Editable VRM re-export now retain the exact HDR emission image, sampler,
authored coordinates and transform, factor, strength and expression targets.
Both import layouts use the original emission source. Editable restores
hidden FLOAT paint from its native project. Visible emission-only paint
can also be exported from an existing writable atlas. The selected GPU
composes the source radiance and paint on that atlas. Standard and Editable
emit the resulting texture in an independent UV channel and keep the
original normal frame and other material roles. Editable restores the live
FLOAT paint exactly. An emission-color channel keeps its expression
bindings when its painted and original contributions share one spatial
response. The four tested portable outputs differed by at most `0.0302577`
linear radiance at the sampled atlas texels, with peak radiance 8.
Painted HDR now supports UV expressions that leave the folded source
emission unchanged. Shared nonzero targets use an inverse UV set to hold
the painted atlas fixed while other maps retain their original expression
motion. A moving source can qualify when its active emission channels are
uniform along the affected axes. Conflicting targets require an invariant
atlas along the affected axis. When the source actually moves or emission
colour and paint vary independently, Standard and Editable can now retain
the opaque original and add one blended paint primitive with the same
geometry, skin, morphs and lighting maps. Its alpha texture carries paint
coverage. Its separate emissive texture carries fixed HDR paint. The
selected GPU resolves the original editable layer coefficients. The
compiler bounds linear-radiance error between texels after alpha and RGB
filtering, and retains the original source texture and expression targets.
This representation requires an opaque, outline-free original with unit
vertex alpha and compatible UV expression targets. Patterned base colour can
now be projected onto the existing coverage atlas if the base sampling
stays fixed and uses linear filtering without mipmaps. The selected GPU
samples the original image, including its UV transform and wrap modes. The
exporter certifies coverage-weighted RGB error between texels while the
opaque primitive keeps its original image and transform. An excessively
fine source pattern preserves the previous destination on refusal.
Editable recovers the original single native mesh with exact layers.
Standard and Editable also export simultaneous FLOAT HDR emission,
metallic and roughness strokes on the existing writable atlas. The selected
GPU projects a stationary, linearly sampled source metallic/roughness image,
then resolves each channel with its own paint coverage. The published
linear G/B texture has a continuous interpolation error bound. Authored
occlusion and normal maps retain their own images and UV transforms. A
blank source emission role can acquire an HDR texture and the
`KHR_materials_emissive_strength` declaration from the paint alone. Both
export modes also resolve visible base-colour strokes alongside these
channels. The selected GPU projects the stationary source texture and
composes the paint. An independent MToon shade map retains its original
sampling. If shade shares the base texture, export writes its own painted
shade texture and rescales the shade factor and expression targets together.
Opaque and blended surfaces use the same compiler. For masked surfaces it
checks that filtering and encoding preserve each triangle's visibility at
the authored cutoff. An independently blended HDR primitive uses the same
painted RGB as its lower primitive and retains its separate coverage.
Editable recovers the original layers exactly. The exporter can also retain
changing base-colour factors, UV movement and mipmapped sampling beneath
fixed base paint. For opaque, outline-free dielectric and pure-metal
materials without metallic strokes, the original primitive keeps its image,
sampler and expression targets. A second primitive uses straight paint RGB
and coverage resolved from GPU layer coefficients, with a continuous blend
error bound. The two primitives share geometry, roughness, normal,
occlusion and compiled HDR emission. The paint primitive handles dependent
MToon shade and receives the correctly remapped HDR expression targets.
For stationary source sampling, intermediate metallic materials and
blended surfaces can retain changing base colour and applicable opacity in
one primitive when the continuous error can be bounded. The selected GPU
resolves source and paint coefficients for the existing atlas. The exporter
fits a stationary texture and a response for each changing channel, with
unit-range factors across simultaneous expression weights. It checks both
ends of that range against the quantized texture and bounds the error between
texels. Masked surfaces must also keep their visibility across the same
weight range. The independently layered HDR pass can share the fitted base
and its remapped colour targets. When both paint channels need independent
passes, the exporter can retain the opaque original and draw HDR, base
colour and their overlap in that order. The four primitives share geometry,
skin, morphs, roughness, normals and occlusion. The paint passes preserve
changing source colour, emissive factors and varying source emission UVs.
The exporter bounds reconstruction across the full bilinear atlas footprint
and keeps shared MToon shade expression targets with the appropriate
colour passes. Editable recovers the original mesh and both live layers.
This path covers dielectric and pure-metal surfaces with stationary linear
base RGB. It requires linear blending in the published order. Export
preserves the previous destination when the joint layers would interleave
with earlier MToon transparency. Consumers that ignore MToon queue offsets
may change the appearance. Cases beyond the single-material error budget
still need a representation for intermediate metallicity or blended surfaces.
Moving or mipmapped base RGB with joint paint, moving or mipmapped varying
ORM, interior mask crossings, paint of other roles, explicit HDR transfer
to a new atlas, moving cutouts, topology changes, arbitrary affine placements,
later poses and outline lighting remain open.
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

Weight transfer onto an existing different rig now preserves the recipient's
bind matrices, pose, joint slots and source attachment. It identifies joints by
shared source node IDs, declared humanoid roles or exact names. The matching
hierarchy is checked before the transfer. A sampled influence with no
compatible joint rejects the complete operation. Recipient-side locks,
native Restore, and Undo keep their existing semantics.
[Joint correspondence evidence](validation/skin-joint-transfer-20261128.json)

Weight painting now evaluates direct and reflected pressure capsules on the
selected GPU for the posed vertices of every linked part. Each edit uploads
its capsule list once and submits bounded vertex batches. The device returns
only affected vertex indices and their strongest falloff, with direct-side
priority on ties. The worker applies the existing locks, smooth-neighbor
reads, normalization and diagnostics in original vertex order. The work
budget still counts every vertex and logical capsule test. The numerical
corpus matches the previous scalar evaluator exactly across 49,173 queries.
Native Wayland and synthetic OpenXR saves match the preceding affine
weight-painting captures byte for byte.
All 19 selected Arc Release regressions and scoped sanitizer checks pass.
CUDA and ROCm compile the new capsule kernel. Direct brush probes reject
unavailable devices across all three backends. Sustained production-size
live stroke latency and physical headset testing remain open.
[GPU weight-brush evidence](validation/weight-brush-gpu-20261128.json)

Live weight-brush feedback now retains one immutable posed source per
gesture. The mesh worker reuses its device query and submits only capsules
added since the previous preview. The strongest signed falloff per vertex
preserves the direct-side tie rule and exact smoothing and lock behavior.
Shortened or changed prefixes rebuild their falloff, and an interrupted
update discards the cache. Generation, revision, view, expression and
gesture fences limit reuse. Release still computes and commits an
independent full stroke through the ordered asset worker.
On Arc A770, 96 successive prefixes on a linked 19-part CC0 VRoid fixture
with 9,851 vertices take a median of 0.952 seconds across three worker
trials, compared with 3.769 seconds for complete replays. All intermediate
skin weights match exactly. The longest incremental update in those
trials is 21.344 ms. These timings cover stroke evaluation and scene
assembly. End-to-end headset latency still requires qualification.
All 19 selected Arc regressions and the scoped ASan/UBSan runs pass.
Nested DomeD Wayland and synthetic OpenXR keep their preceding saves
byte for byte. CUDA and ROCm compile and reject unavailable devices.
[Incremental weight preview evidence](validation/weight-preview-prefix-20261128.json)

The live preview keeps posed vertices and their strongest signed falloff
in one bounded device allocation per array. A new capsule batch reads
only changed winners, with direct-side priority on ties. Replacing a
prefix clears its falloff and reuses the same posed vertices.
If the resident allocation is unavailable, the existing bounded GPU
batching path still evaluates the stroke. Cancellation drains uploads
and releases the unpublished preview state.
Arc traces over 96 prefixes of the 19-part CC0 VRoid fixture reduce posed
vertex uploads from 11,348,352 bytes to 118,212 bytes. Hit payload readback
falls from 381,232 to 170,184 bytes. An injected resident-allocation failure
takes the staged route and restores the same final project as full replay.
Every intermediate skin matches full replay in the timing runs. Median
worker time across 96 prefixes changes from 660 to 646 ms, with overlapping
trial timings. Physical headset latency still requires qualification.
All 19 selected Arc Release regressions and scoped sanitizer checks
pass. Nested DomeD Wayland and synthetic OpenXR reproduce their saved
projects byte for byte. CUDA and ROCm compile and reject missing devices.
[Resident weight-preview evidence](validation/weight-preview-resident-20261128.json)

Resident weight previews now batch linked parts by their available direct
and reflected joints. The worker maps compact results back to the original
part and vertex order. One range can cross multiple linked meshes and the
existing dispatch size limit. The 19-part VRoid fixture now submits one
brush dispatch per preview. Over 96 prefixes, Arc traces record 96
dispatches and 190 readback calls. The per-part path recorded 1,824
dispatches and 1,967 readback calls. The final project matches the full
replay on both the grouped route and the staged GPU allocation fallback.
Median worker time for 96 previews falls from 681 to 473 ms across three
trials, with identical intermediate skin weights. All 19 selected Arc
regressions and scoped ASan/UBSan runs pass. Nested DomeD Wayland and
synthetic OpenXR reproduce the saved projects byte for byte. The affected
host units compile under CUDA and ROCm configurations.
[Grouped weight-preview evidence](validation/weight-preview-linked-20261128.json)

Vertex-position shapekey Mirror now searches a resident spatial directory on the
selected GPU. Bounded continuation batches preserve exact binary64 radius,
ordered donor selection, coincident seam agreement and the candidate work
budget. The worker reuses the reflected field for classification and authoring
when they share the same rest domain. The prepared Wayland fixture now dispatches
two searches for its two rest domains, down from four. Nested FLTK passes
Apply, Cancel, Save, Undo and Redo. All six synthetic OpenXR project captures
match the earlier Release fixtures byte for byte. The warm matching stage
for 294,916 vertices takes a median 64 ms on Arc, down from 521 ms in the
preceding scalar implementation. The isolated cold 516-vertex run took 3.63
seconds including device startup. CUDA and ROCm compile and refuse missing
devices in direct probes. Actual positive vendor runs and physical XR remain
open.
[Vertex-position Mirror evidence](validation/key-mirror-gpu-20261128.json)

Exact authored and relative artist-frame Mirror now search triangle centroids
and test reversed corner order on the selected GPU. The device returns the
first source corner and squared rest error. The worker verifies unique vertex
partitions and complete corner and vertex involutions. One replay reuses the
map across preflight and artist roles that share the same rest basis, plane and
tolerance. Native DomeD Wayland passes Apply, Save, Cancel, Undo and Redo for an
independent seam. Six synthetic OpenXR projects and the native relative-frame
archive match the preceding scalar captures byte for byte. On Arc, the median
warm matching time for 180,000 triangles is 47 ms, down from 334 ms. CUDA and
ROCm compile and refuse absent devices in direct probes. Physical headset and
positive AMD and NVIDIA execution remain open.
[Authored corner Mirror evidence](validation/key-mirror-authored-gpu-20261128.json)

The mesh worker now verifies keyed material ranges before publishing their
immutable preview snapshot. It reuses verification for the same material and
texture owners within a document generation. Cold viewport drawing, picking,
and an actual object move perform zero Mirror replays on the consuming thread.
The standalone range replays the proof three times and renders identical
pixels. Render and picking reject borrowed verification on foreign owners.
Native Wayland and synthetic OpenXR reproduce their prior project bytes.
Arc shader and independent GLB checks pass for the prepared and retained
fixtures. Scoped ASan/UBSan covers the prepared fixture.
[Key material preview evidence](validation/key-material-preview-20261128.json)

Refined surface is available in the existing FLTK and OpenXR Mirror controls.
The selected GPU searches a resident reflected triangle BVH in bounded
batches. The worker clips the paired triangles and checks surface coverage
before publishing the new topology. Existing shapekey IDs and weights,
writable UV pins and seams, hidden and visible paint layers, and their
composited texels survive. Restore recovers the original mesh and fields
exactly. The native Save reopens with an editable mirrored key, and one
Undo or Redo moves between the original and refined projects. Native DomeD
Wayland and synthetic OpenXR pass on Arc A770. The 10,000-triangle fixture
matches the headless oracle at every ordered corner and barycentric record.
CUDA and ROCm compile the device code and refuse absent devices.
[Refined surface Mirror evidence](validation/key-mirror-refinement-gpu-20261128.json)

Refined surface also works on native rigged meshes with plain strict UV0
paint and representable native frames. The editor keeps exact joint rows at
old corners and interpolates new rows from the original face without
pruning. Shared vertices retain their indexed topology when both source
fields agree. Independently weighted seams remain split. A row requiring
more than 32 influences refuses atomically. Native rig and shapekey Restore
remain available after Save and Open. A posed Smooth stroke uses the shared
neighbors. The independent cgltf check reads the authored morphs, joint
weights, inverse binds and expression bindings. Its evaluated pose matches
the native mesh within 6.7e-8 metres for the test fixture. All 16 selected
Arc Release tests pass, including 52 synthetic OpenXR assertions. The
separate nested DomeD Wayland run passes. The native project and exported GLB
match the headless reference byte for byte. The focused ASan/UBSan runs pass.
Imported rigs, linked source rigs, retained material domains and varying
frames outside the native direction contract remain open. Positive AMD
and NVIDIA execution and physical headset testing are still pending.
[Native rigged Mirror evidence](validation/key-mirror-rigged-20261128.json)

Refined surface keeps ordinary native Bake maps and the saved projection
recipe on the same strict writable UV0 grid. The fixed canonical tangent
frame keeps its exact authored direction deltas through the subdivision.
Full normal and material Bake and masked FLOAT-emission Bake preserve their
stored bytes, and the saved projection recipe rebakes on the new topology.
The full-coverage GLB carries the original embedded normal texture, baked
tangents and both keys. All 17 selected Arc Release tests pass, including
58 synthetic OpenXR assertions. Nested DomeD Wayland and scoped ASan/UBSan
pass. The two native projects and full-coverage GLB match the headless
reference byte for byte. Retained materials and legacy dynamic normals
still need their own adapters.
[Native baked Mirror evidence](validation/key-mirror-baked-20261128.json)

Cage and matching-source recipes created before a new Refined surface
operation can rebake on its result. The recipe retains the plane,
tolerance, and before/after topology identities. Bake replays GPU
correspondence against the actual Shape Restore mesh and checks the
indexed result. The existing ordered cage is sampled at refined vertices.
Matching source triangles use their original face and barycentric
coordinates and keep the original world projection limits. Reordered
sources fail atomically. A fixture also reapplies Refined surface and
rebakes successfully. The exact corner proof retains an already paired
layout when the clipping path meets a numerically unresolved contact.
All 18 selected Arc Release tests and the focused ASan/UBSan tests pass.
Nested DomeD Wayland and synthetic OpenXR recall the cage and save the exact
native rebake. The matching-donor and cage projects agree byte for byte with
the headless reference. Older refinements predate the recipe record and
can acquire it by restoring the original shape and applying Refined surface
again.
[Topology-dependent Bake evidence](validation/key-mirror-topology-bake-20261128.json)

Refined surface Mirror now handles unskinned imported PBR primitives. A
pristine raw source gains a writable atlas. An existing writable atlas keeps
the exact editable layer tiles, visibility and padding ownership. Each new
vertex samples its own original face for wrapped UV0 and separate texture-role
coordinates. Representable artist normal and tangent fields follow the old
surface. The live result uses native vertex IDs, and Shape Restore keeps the
original GLB and imported accessor identities. Standard GLB passes for the
unpainted case. Editable GLB preserves the full painted project with a portable
material preview. Standard export still requires a portable bake for painted
materials that combine independent varying source and paint fields. VRM,
MToon materials, and interpolated frames outside the native format remain
open. Arc LeakSanitizer reports allocations in the
oneAPI Level Zero program creation path. Exporting the unrefined painted
input reproduces that allocation path.
[Imported Mirror evidence](validation/key-mirror-imported-20261128.json)

Refined surface Mirror also keeps a skinned glTF PBR primitive on its
original imported node and rig. New vertices inherit the original triangle's
weight field, while the Shape Restore record carries the original joint table.
Linked posing works from the original or refined part, including projects in
which both primitives were refined. Weight brushing uses the evaluated affine
skin of both parts. Shape Restore recovers the imported accessors and keeps
the live shared pose. Native project append remaps the rig instance along with
its history. An independent GLB evaluator matches the posed, morphed refined
surface and verifies the shared skin for primitives on the same mesh node.
Imported VRM and MToon bindings remain open.
[Imported skin Mirror evidence](validation/key-mirror-imported-skin-20261128.json)

Linked rest fitting now works before or after refining a skinned glTF PBR
part. Reparenting across two skin palettes adds the required original helper
joint and keeps the existing influence slots. The worker verifies the posed
world-space skin while publishing the rest edit. Shape Restore keeps the live
rig and pose. Rig Restore keeps refined mesh, paint and morphs, and refuses
before publication if its saved rig lacks a joint with live weights. A
standard GLB with representable materials retains the fitted hierarchy and
the original joint metadata.
[Refined rest fitting evidence](validation/refined-source-rest-20261128.json)

Refined surface Mirror interpolates imported linear RGBA on the original
face of each new vertex. Coincident vertices keep their separate RGB and
alpha across seams. The native rest mesh owns the new samples, and Shape
Restore recovers the original import and its exact accessor identities.
The viewport and picking use the same samples. Standard GLB exports an
unpainted refined mesh with float `COLOR_0` and its material alpha mode.
Editable GLB restores the RGBA field and the independent paint layers on
cold Open. All 18 selected Arc Release tests pass, including the missing-GPU
checks. Nested DomeD Wayland and synthetic OpenXR both author and save the
same color-seam fixture through their normal controls.
Scoped ASan and UBSan pass. The headless reference also passes LeakSanitizer.
On Arc, LeakSanitizer reports 1,664 bytes in the Level Zero program path.
[Refined vertex color evidence](validation/refined-vertex-color-20261128.json)

Refined surface Mirror now preserves MToon 1.0 glTF materials, including
typed-only UV1, the original samplers and transforms, and live UV animation.
The new vertices keep editable paint and the PBR fallback's linear RGBA at
seams. Authored MToon and Core PBR each use their own picking policy. The
native archive and Editable GLB retain the painted source and its exact
Shape Restore. Standard GLB preserves the unpainted typed material when
PBR and MToon share the emitted base, normal and emission textures and
normal frame. Divergent shared-role inputs fail before writing. Across
eight Arc render comparisons of painted and unpainted source and refined
meshes, alpha coverage agrees and RGB differs by at most one byte.
Native DomeD Wayland and synthetic OpenXR confirm refinement through their
usual controls. All 31 selected Arc regressions and the final shared-role
test pass. Scoped ASan and UBSan pass on Arc with leak detection disabled.
LeakSanitizer reports 1,664 bytes in the Level Zero adapter. The headless
instrumentation passes all three checks. VRM source graph refinement and
broadly portable painted MToon remain open.
[Refined MToon evidence](validation/refined-mtoon-mirror-20261129.json)

Retopology can use a static, unbaked refined MToon 1.0 glTF guide. The selected
GPU projects both material views and sparse paint through the guide's evaluated
pose. The replacement atlas carries the transformed typed-only UV1 shade and
separate normal roles. Core vertex tint projects separately from MToon and
can coexist with visible and hidden FLOAT emission paint. The original
refined guide, pose and Shape Restore remain in the project. Re-editing the
patch, native Save/Open and Editable GLB retain the typed roles. Standard GLB
exports the tested unpainted tinted patch with a MToon variant beside Core PBR.
Nested DomeD Wayland passed Apply and byte-identical Undo/Redo. Synthetic OpenXR
passed controller Apply and byte-identical save of the committed prefix
when closing an unconfirmed draft. All 24 selected Arc Release tests and four
headless reference tests passed. Scoped ASan and UBSan passed on Arc. The
instrumented headless reference also passed LeakSanitizer. The measured Core
alpha error stayed within half an 8-bit step. Live UV animation,
simultaneous vertex tint and color paint, incompatible front/back
normals and broader portable painted MToon exports remain open.
[Refined MToon retopology evidence](validation/refined-mtoon-retopology-20261129.json)

Retopology now carries a prior canonical Bake from a static refined MToon
glTF guide without vertex tint. The GPU filters both normal images with
their shared coverage and carries the independent FLOAT radiance field.
The worker re-encodes each direction in the patch's canonical frame and
checks back-facing normals when the material draws them. The patch keeps
the original projected normal textures beneath the Bake. Clear Bake reveals
those textures with the editable paint intact, and Undo restores both baked
normal planes. Native Save/Open, a subsequent topology edit and Editable
GLB retain the complete Bake. Nested DomeD Wayland exercised both shading
views and exact Clear Bake Undo. Synthetic OpenXR passed controller Apply
and exact unconfirmed-draft shutdown. The Arc sample had less than 0.35 degrees
maximum normal error across 708 interior texels. All 32 selected Arc tests
passed, including bitwise agreement for both GPU filtering paths. Scoped
ASan and UBSan passed. The headless reference also passed LeakSanitizer.
The shared kernel compiles for CUDA and ROCm.
[Paired Bake retopology evidence](validation/refined-mtoon-baked-retopology-20261129.json)

Retopology also accepts a static prepared standalone MToon guide. The worker
validates its retained normal recipe before allocating the patch raster and
reuses the placed prepared frames for both transfer passes. The GPU filters
the two intrinsic planes and the separate paired Bake payload, with independent
FLOAT radiance and editable paint. An unbaked guide with retained normal UVs
produces the same intrinsic maps after an atlas edit. Apply keeps the guide,
and a later topology edit and Clear Bake preserve the patch's independent
normal roles. The tested patch exports both normal maps in Standard GLB and
reopens its exact project from either GLB format. Native DomeD Wayland passed
Apply, Undo/Redo and Clear Bake. Synthetic OpenXR passed Apply and exact
unconfirmed-draft shutdown. All 32 selected Arc Release tests and six headless
reference tests pass. Scoped ASan/UBSan and both Khronos GLB validation runs
pass. The changed host units compile for CUDA and ROCm.
[Prepared MToon retopology evidence](validation/prepared-mtoon-retopology-20261129.json)

Retopology also handles a static prepared guide with active Bake detail on
independent normal UVs. The GPU filters the visible resolved normal maps in
their retained charts and uses the current paint atlas for material coverage.
The new patch keeps complete Core PBR and MToon normal overrides independent
of RGB8 material Bake. Clear Bake reveals both intrinsic projections. The
native mask fixture checks 600 interior texels, including 31 with fractional
or zero material coverage, and verifies the patch as a paired Bake donor.
Native and Editable GLB reopen exactly. Standard GLB exports distinct normal
textures for both material variants. DomeD Wayland and synthetic OpenXR drive
Apply through the actual editor. All 37 selected Arc Release tests pass, and
the headless reference reproduces all five artifacts byte for byte. Scoped
ASan/UBSan pass on both builds. Both GLBs pass Khronos validation. The affected
Bake kernel and host units compile for CUDA and ROCm. Prepared typed
collections and incompatible front/back frame pairs remain open.
Retained-guide RGB8 emission is covered here.
[Retained Bake retopology evidence](validation/retained-bake-retopology-20261129.json)

An active resolved patch can now be rebaked and resized. Masked Bake writes
both normals on 1,436 texels and preserves both on 85 protected texels,
including 49 with zero material coverage. GPU reduction uses independent
coverage for the normal maps and material channels in one pass. Exact
enlargement and reduction, ordered Save, Undo/Redo and Editable GLB preserve
the authored state. DomeD Wayland and synthetic OpenXR exercise the masked
Bake with real Arc rendering. All 39 selected Arc Release and 11 headless
reference tests pass. The same release refuses forced software OpenGL for
both frontends and refuses project export without a compute GPU while
preserving the existing file. Standard GLB refuses this fixture under the
portable normal error bound. CUDA and ROCm validation for this change is
compile-only. Physical headset validation remains open.
[Resolved Bake editing evidence](validation/resolved-bake-editing-20261129.json)

The UV editor now transfers an active resolved pair on a standalone static
patch using exact ordered source triangles. GPU filters transfer the normal
maps independently of material coverage. The normal oracle checks 425
interior texels after scaling and rotating one island, including 125 in the
edited island and five with zero material coverage. Maximum normal component
error is 0.00476. The same test checks material coverage and the editable
protection mask. Native Save/Open, Undo/Redo and Editable GLB retain the
complete endpoints. Nested DomeD Wayland and synthetic OpenXR exercise the
real Apply and Cancel controls on Arc A770. Standard GLB exports distinct
Core PBR and MToon normal textures for the charted fixture. Both GLBs pass
Khronos validation. The 50 selected Arc Release tests pass, and the focused
headless reference and scoped sanitizer builds reproduce both native and
Editable GLB artifacts byte for byte. Prepared typed collections remain open.
[Paired Bake UV evidence](validation/paired-bake-uv-20261129.json)

Deformable standalone patches with an active paired Bake now support chart
translations. Drag and stick movement accumulate and snap to paint texels.
Apply preserves both normal maps' encoded values on the moved chart when
the new layout preserves the exact tangent basis under deformation. The
fixture keeps the same tangent and handedness values in two different
nonuniform poses. It checks 300 translated texels, including five with zero
material coverage, and rejects a frame-changing UV edit atomically. Native
Open, Editable GLB and Undo/Redo keep the rig, current pose, shape key and
paint. Actual nested DomeD Wayland mouse drag snaps two texels and matches
the native reference project. Synthetic OpenXR stick input snaps one texel
and tests both Apply and Cancel. All 51 selected Arc Release tests pass.
Scoped sanitizers and the headless numerical reference reproduce the same
native and Editable GLB artifacts. Khronos reports zero errors and two
preview warnings for generated tangents and a non-root skinned node.
[Deformable paired Bake UV evidence](validation/deformable-paired-bake-uv-20261129.json)

Scale, Rotate and Pack now apply to a standalone deformable MToon 1.0
patch with an active paired RGB8 Bake. The edited layout retains the original
paint grid, texture roles, coverage, and the posed Mikk basis at its original
corners. Another UV edit reuses that original basis. Bake donor projection
produces identical normal and color texels and coverage at matching poses.
Clear Bake keeps intrinsic PBR and MToon sampling at the same coordinates.
Native and Editable GLB round-trips preserve the two layouts and the pose.
[Retained paired Bake UV evidence](validation/frame-changing-paired-bake-uv-20261129.json)

Standard GLB now carries both layouts, the skin and shape positions for
standalone paired Bake patches whose deformation preserves the tangent frame.
The file uses a PBR default and an MToon material variant. Each variant samples
its own normal image at the retained coordinates. The compiler checks that each
skinned triangle belongs to a single joint with a rigid or uniformly scaled
bind and current transform. It checks the combined native shape-key weight
range for unchanged normal and tangent directions and preserved handedness.
Visible paint and Bake samples are checked against the retained texture grid.
Blended skin weights and frame-changing shape keys retain their full source
in Editable GLB. Portable export for those deformations, prepared typed
collections, and physical FLOAT paired UV transfer remain open.
[Portable deformable paired Bake evidence](validation/portable-deformable-paired-bake-20261129.json)

Bake now accepts a retained MToon patch in its current local skin and shape
pose. It projects onto the evaluated surface and writes both normal roles
through the original writable UVs. Matching Face and custom cage projection
can use the ordered mesh from before an authored UV seam split. Supersampling
uses that same grid's chart borders. Protection masks keep both prior normal
maps and material coverage on the original cells. The saved recipe works
after resizing and reopening. The native material archive also reopens these
paired Bake histories when the project contains no prepared-normal records.
[Posed retained Bake evidence](validation/posed-retained-rebake-20261129.json)

Bake now accepts a posed original imported skin on its writable atlas and
native texture sets linked to an imported avatar rig. It evaluates original
joint and inverse-bind products in the centered Bake space before converting
positions to float. A custom cage on the original rig follows the same
evaluation. The worker preserves the original atlas, editable layers,
deformation and source identities. Baking an active native texture set keeps
its sibling field intact. The imported fixture keeps separate PBR and MToon
maps through Save/Open and reproduces the same result through the DomeD
desktop and synthetic OpenXR. Posed Bake with vertex-color preparation on a
source-owned atlas remains open. Editable GLB reopens the linked accessory
exactly.
[Linked source-rig Bake evidence](validation/linked-rig-bake-20261129.json)

Editable GLB now compiles an imported HDR Bake from its immutable source
atlas. The portable view uses the authored Bake resolution and carries a Core
PBR material and an MToon variant with separate normal images and shared
measured HDR emission. The complete project, including the original source
and exact FLOAT Bake, reopens without conversion. Desktop and synthetic
OpenXR write identical packages. For the fixed-radiance fixture, all tested
emission texels decode to the source at emissive strength 8.
[Imported HDR Editable GLB evidence](validation/linked-hdr-editable-20261129.json)

Curved shape keys now preserve the smooth frame across authored UV seams on
retained native MToon patches. Area-weighted face normals accumulate in
original corner order before skinning. Copies share the result when their
original vertex, evaluated position and active skin rows agree. Separate
original vertices and independently deformed copies retain their own normals.
The viewport, paint projection and Bake use the same posed evaluation. The
curved fixture compares original and split positions, normals and Mikk
tangents after a nonuniform blended skin pose and cold Open.
It also reopens the unsplit paired Bake archive without a retained material
history. Intel Arc rendered identical MToon and PBR pixels across the UV edit,
with and without the Bake. The optimized oneAPI build passed all 76 selected
tests. Nested DomeD and synthetic OpenXR reproduced the same saved result.
[Curved retained UV seam evidence](validation/smooth-uv-seam-20261129.json)

Shape-key authoring on a standalone retained MToon patch now supports Create,
Capture Mix, Duplicate, Rename, Replace, Mirror and Restore. Matching UV
copies share the original one-ring during Smooth. The live sculpt query and
the viewport use the same evaluated normals, and each refresh keeps the
original paint coordinates and both Bake normal fields. Native desktop and
controller gestures agree on the accepted project under ordinary placement
and reflected affine placement. Refined Surface Mirror still needs a
topology-changing adapter for the retained atlas.
[Retained MToon shape authoring evidence](validation/retained-mtoon-shapes-20261129.json)

Paint resolution now carries the two canonical Bake normals through native
patch and editable material-set resize. On reduction the selected GPU filters
both tangent vectors with shared coverage and independent RGB8 or FLOAT
emission. A per-normal error limit protects the weaker of the two results.
The tested native patch and material set return their original Bake cells
after 64-to-128-to-64 and 128-to-256-to-128 resize respectively. The patch
also retains its guide, topology, editable paint and Bake recipe. Synthetic
OpenXR exercises both resize directions and exact Save, Undo and Redo.
Nested DomeD Wayland verifies Ctrl+W cancellation and exact reduction with a
Level Zero dispatch trace on Arc A770. All 19 selected GPU Release tests and
13 headless reference tests pass. Scoped ASan and UBSan pass on both builds,
with LeakSanitizer enabled for the headless reference.
The authored-source grid and prepared paired-normal reprojection remain open.
[Paired Bake resize evidence](validation/paired-mtoon-resize-20261129.json)

Bake can use that native patch as a donor for both normal roles. The selected
GPU filters the donor's static Core PBR and MToon 1.0 intrinsic and baked
normals in the existing material batch. Both detail planes share coverage and
padding. The worker blends each role in the placed donor frame and preserves
the standalone recipient's independent normals and FLOAT radiance. The
Arc fixture checked 2,840 interior texels with zero, partial and full coverage
and a maximum normal error of 0.00655 radians. It also passed ordered
multi-donor projection and atomic refusal on a single-role recipient.
Native DomeD Wayland and synthetic OpenXR saved the same complete project.
[Paired Bake donor evidence](validation/native-paired-bake-donor-20261129.json)

Native material sets can now donate and receive paired Bake normals. The
projection resolves each hit against the actual donor's material member and
uses the selected GPU to sample each member's intrinsic normal, Bake planes
and radiance. The primary and additional recipients publish both normals only
in their own writable atlas, preserving sibling members and the donor.
Independent checks cover 16,448 texels with zero, partial and full donor
coverage, with a maximum error of 0.005546 radians (0.318 degrees). A mixed
donor with an ordinary PBR member still produces a single normal for that
member. Matching triangles, ray projection and ordered multiple donors pass.
The native worker, DomeD Wayland and synthetic OpenXR produce byte-identical
saved projects. The tests cover exact Undo, Redo, cancellation and atomic
refusal when divergent roles would reach a single-role recipient. All 20
selected Arc Release and 17 headless numerical tests pass, along with scoped
ASan and UBSan on both builds and LeakSanitizer on the headless reference.
The four changed Bake translation units compile for CUDA and ROCm. Prepared
source members remain open.
[Paired material-set Bake evidence](validation/paired-member-bake-20261129.json)

When back-face projection is enabled, a native paired donor now follows
each viewport material's normal convention. Core PBR reverses the complete
shaded direction. MToon 1.0 reverses its normal and bitangent and preserves
its tangent, for the intrinsic UV frame and the canonical Bake frame.
Cage projection uses the actual cage direction for face classification,
including when it approaches the donor from the opposite side from the
target's normal. Reflected placement retains the effective winding.
The worker's reflected material-set fixture checks 14,400 texels. A
standalone off-axis cage checks 3,136 texels and exercises a rotated
intrinsic MToon frame. Strict refusal, native Save/Open, Undo/Redo and
Editable GLB retain both planes. Standalone paired Bakes with a neutral
Core source now use the same Standard GLB proof as those with an intrinsic
image. A direction outside that proof keeps its native authoring data and
the Editable preview keeps its tangent stream. The selected Arc Release suite
passed 22 tests. DomeD Wayland and synthetic OpenXR reproduced the worker's
reflected project byte for byte. Khronos validation reported zero errors or
warnings across three GLBs. Three changed host units compile for CUDA and
ROCm.
[Paired back-face Bake evidence](validation/paired-backface-bake-20261129.json)

Ordinary prepared donors now reuse the GPU material sampler for both normal
maps, with distinct current or retained UVs supplied by their verified owner.
The Bake worker reconstructs the prepared source frame on the side hit by
the ray. Core PBR reverses the resolved normal. MToon 1.0 reverses the normal
and bitangent in its own frame. Legacy MToon orients the shaded normal toward
the projector on back-face hits. Retained Core PBR polygon members first
transport their normal through the current polygon frame, then orient it.
The checks include two reflected texture-set donors, one with prepared
normal maps and FLOAT radiance. Desktop and synthetic OpenXR reproduce the
ordered-save result for a prepared donor with retained UVs. The selected Arc
Release suite passes 21 tests, and the headless reference reproduces all seven
fixture outputs byte for byte. Scoped ASan/UBSan pass on both builds. Khronos
reports zero warnings and errors on all three Editable GLBs. CUDA and ROCm
host compilation passes. Typed prepared collections and general two-sided
retopology remain open.
[Prepared and retained back-face evidence](validation/prepared-backface-bake-20261129.json)

Standard GLB exports both normal maps from a static standalone native paired
Bake. The selected GPU combines each intrinsic and baked direction with the
shared coverage, and the exporter publishes independent Core PBR and MToon
materials through `KHR_materials_variants`. The materials share the certified
tangent frame and retain separate FLOAT emission. The tested writable grids
include the original 64 grid and a 128 grid with independently sized source
maps. Across 1,482 independent continuous UV samples per export, the maximum
normal error was 0.0057911 radians (0.332 degrees). The Khronos validator found
zero errors and warnings in both Standard packages and the Editable package.
The worker, CLI, DomeD Wayland universal menu and synthetic OpenXR controller
export produced the same Standard GLB byte for byte. Traces confirmed the
normal raster dispatches on Arc A770. The Wayland chooser passed Ctrl+W
cancellation. All 32 selected Arc Release and 19 headless numerical tests
passed. Scoped ASan and UBSan passed on both builds, with LeakSanitizer enabled
for the headless reference. Both changed exporter units compile for CUDA and
ROCm. Standard export refuses maps outside its error bound before replacing
an existing file. Editable GLB retains the original normal data and paint for
those projects. Animated samplers, arbitrary tangent frames, imported paired
variants, physical XR and positive vendor hardware runs remain open.
[Paired Bake Standard GLB evidence](validation/paired-mtoon-standard-glb-20261129.json)

Standard GLB now exports both material views for eligible native material
sets with a paired Bake. Each emitted primitive retains its own Core PBR
material, and each paired member points to a separate MToon material in
the shared `KHR_materials_variants` entry. Both views keep independent
normals and FLOAT emission on a shared tangent stream. The selected GPU
composes the normal fields, including independently sized intrinsic
images. The proof checks only the triangles belonging to that member.
Ordinary sibling materials keep their original export path. The embedded
native package retains the precise paired Bake, face assignments and
editable layers. A member outside the portable envelope causes atomic
refusal, and Editable GLB retains the native project. Typed VRM keeps its
existing authored material policy. Independent probing checked 2,964 UV
locations and found a maximum angular error of 0.006212 radians (0.356
degrees). Khronos reported zero errors and warnings on the Standard and
both Editable packages. Wayland, synthetic OpenXR and CLI each emitted
the same file as the Arc A770 worker. The two test builds each passed 26
selected tests and scoped sanitizers. The test-only headless normal raster
differs from Arc by one byte value in ten PNG components. CUDA and ROCm
compile the new sampler path. Physical headset and positive AMD and NVIDIA
hardware runs remain open.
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
The same 64² fixture has a maximum RGBA projection error bound below 0.008
at the default 0.04 tolerance. All 23 selected Arc Release tests and 15
headless reference tests pass. Nested Wayland and synthetic OpenXR produce
the expected saved project. Scoped Arc ASan and UBSan pass with leak
detection disabled. LeakSanitizer reports 2,496 bytes in the Level Zero
program path, and the headless reference passes all three sanitizers.
Previously combined charts need enough atlas separation to pass the
same error proof.
[Refined writable color evidence](validation/refined-color-bake-20261128.json)

Start polygon editing now converts the visible pose of an unbaked, refined
glTF core PBR mesh after explicit consent. Both sides of each RGB and alpha
seam seed the editable corner field. Edge subdivision and face extrusion
carry that field into new topology. Apply keeps the sparse paint tiles
unchanged and samples the original texture roles into the existing writable
UV0 atlas on the selected GPU. It encodes the posed artist normals in the
polygon's geometric UV frame. The captured source retains the original
rig, morphs, material samplers and paint for Restore. Standard GLB includes
`COLOR_0`, the rebased normal map and the original material alpha mode.
Nested DomeD Wayland and synthetic OpenXR cover the native controls and saved
endpoints. All 32 selected Arc Release tests and seven headless reference
tests pass. The largest of 1,030 sampled normal errors is 0.36°. Scoped Arc
ASan and UBSan pass with leak detection disabled. LeakSanitizer reports
832 bytes in the Level Zero adapter.
[Refined polygon evidence](validation/refined-polygon-color-20261128.json)

The same explicit conversion now accepts unbaked prepared RGBA, including
an optional portable normal projection in the current UV0 atlas. The GPU
samples the intrinsic base texture and prepared color factor. The new
polygon material uses the resolved base and each layer's prepared RGBA.
The layer's mask, channel coverage and other channels remain exact.
The source record retains both paint planes, the preparation receipts
and the original rig and morphs. Apply encodes posed normals for polygon
UV0. Standard GLB carries the prepared PBR result and alpha mask.
The 64² fixture differs by at most one byte per color channel at 1,030
interior sample points, with no alpha-mask disagreements in that sample.
All 34 selected Arc Release tests and eight headless reference tests pass.
Nested DomeD Wayland and synthetic OpenXR exercise the combined prepared
material. The instrumented headless paint path passes ASan, UBSan and
LeakSanitizer. Scoped Arc ASan and UBSan pass with leak detection disabled.
LeakSanitizer again reports 832 bytes in the Level Zero adapter.
[Prepared polygon evidence](validation/prepared-refined-polygon-20261128.json)

Refined core PBR with prepared color and an active Bake can use the same
polygon conversion. Both conventional Mikk and version 1 portable normal
bakes keep their color, metal/roughness, occlusion, emission and coverage
under the editable layers. The GPU samples intrinsic and baked normals
separately. The worker rebases the latter into the edited mesh's Mikk
frame and checks every face that shares a texel. A newly exposed padding
texel keeps its stored sample and uses the frame assigned by Bake's GPU
padding resolver. Clear baked surface removes only the Bake contribution.
Ordered Save, Undo, Redo and Polygon Restore preserve the appropriate
native endpoints. Standard and Editable GLB cover the converted Bake.
All 39 selected Arc Release and 12 headless reference tests pass. Native
Wayland confirms Clear Bake and its history. Synthetic OpenXR confirms
pressure selection, extrusion and Restore. The sampled color differs by
at most one byte per channel, with no alpha-mask disagreements before or
after Clear. The largest sampled baked-normal difference is 0.64°. Arc
ASan and UBSan pass with leak detection disabled. LeakSanitizer reports
2,496 bytes allocated in the Level Zero adapter.
[Baked polygon evidence](validation/baked-refined-polygon-20261128.json)

The same refined core PBR polygon workflow now retains editable FLOAT
emission paint and active FLOAT Bake on its existing writable UV0 grid.
Unbaked conversion samples the imported roles on the selected GPU and
keeps the sparse FLOAT tiles on that grid. Prepared color conversion
keeps the absolute material background and both visible and hidden
emission layers. Converting the prepared Bake keeps its immutable FLOAT
coefficients and coverage separate from intrinsic paint and rebased normal
detail. Clear Bake, Undo, Redo and Restore preserve their exact endpoints.
Successive polygon edits preserve the original Restore source. The native
FLOAT export path agrees across all ten channels at 1,832 shared texel
centers in each tested case, including low radiance and fractional Bake
coverage. Native DomeD Wayland confirms history and Clear Bake. Synthetic
OpenXR confirms pressure selection, joystick extrusion, Cancel and Restore.
Standard and Editable GLB reopen the active FLOAT result in Dome Sculpt.
All 48 selected Arc Release tests and 13 headless reference tests pass.
Both CPU production gates pass. Scoped ASan and UBSan pass on Arc, whose
Level Zero adapter reports 3,744 bytes under LeakSanitizer. The instrumented
headless paint path passes ASan, UBSan and LeakSanitizer.
True HDR UV layout changes, independent normal domains and refined MToon
polygon conversion remain open.
[FLOAT polygon evidence](validation/hdr-refined-polygon-20261128.json)

Retopology can now use an unbaked or prepared refined core PBR guide. The
worker reuses the source frame conversion and projects against the visible
guide pose. The selected GPU samples the original base sampler and either
the raw RGBA or the existing prepared color plane. The patch owns its UV0
source maps and editable layers. FLOAT material emission, hidden FLOAT
paint and the active Bake have separate owners. A second topology edit
keeps them editable after cold Open. The original rig, morphs and material
remain on the hidden guide. Standard and Editable GLB recover the tested
HDR scene exactly. The two tested chart interiors preserve the alpha mask
at all 1,424 sample points, with maximum intrinsic normal error of 0.405°.
All 29 selected Arc Release tests pass. Native Wayland confirms Apply,
Clear Bake and exact Undo/Redo. Synthetic OpenXR confirms tracked pressure,
joystick commands, Apply and exact cancellation. Scoped sanitizer checks
pass with leak detection disabled on Arc and enabled in the headless paint
test. LeakSanitizer reports 4,992 bytes from the Arc Level Zero adapter.
Refined MToon, independent normal domains and a quality proof across arbitrary
source seams remain open.
[Refined retopology evidence](validation/refined-retopology-20261129.json)

Ambient occlusion in Bake now traces the biased hemisphere on the selected
GPU against the existing immutable source BVH. The device returns one
blocked-ray count per projected texel. Long traversals resume on the device
between cancellation checks. The bake retains the original inclusive ray
distance, material occlusion, coverage and ray budget. Intel Arc uses integer
binary64 for the watertight test. Native Wayland and synthetic OpenXR qualify
Bake and Save on Arc. Three paired 512² runs saved identical projects and
reduced median Bake time from 7.10 to 5.51 seconds. The cold 128² fixture
took 2.57 seconds with device startup and 0.47 seconds on the preceding
revision.
[GPU ambient occlusion evidence](validation/bake-ambient-gpu-20261128.json)

Bake projection and its bounded edge recovery now share that resident source
BVH on the selected GPU. Exact hits keep the original depth and traversal
order. Only misses can recover an edge, within the same finite segment and
triangle-test budget. The device returns the source triangle, barycentrics,
hit position and distance for the existing native material resolver. The
oneAPI module for edge recovery compiles only when needed. An oblique
corpus matches 8,192 host results bit for bit after correcting the device
division, including 1,458 recovered edges. The byte-identical 1024² fixture
takes about 0.57 seconds after GPU startup and 4.96 seconds on its first Bake.
The preceding host projection takes about 0.56 seconds.
[GPU Bake projection evidence](validation/bake-projection-gpu-20261128.json)

Bake's target atlas now rasterizes on the selected GPU. It keeps ownership
and writability on the device, resolves overlapping coverage by original
face order, and returns compact winning samples in original face and pixel
order. Mirrored charts, protected texels, exact barycentrics, non-power-of-two
resolutions and the rectangle work budget follow the native rules. Arc
matches the host across 573,467 candidates and passes the 2048² retained
Bake. The 1024² projection fixture saves the same project. Median warm time
is 0.59 seconds with device rasterization and 0.58 seconds on the preceding
revision.
[GPU Bake target raster evidence](validation/bake-raster-gpu-20261128.json)

The compacted atlas now feeds automatic and explicit cage-ray preparation
and BVH projection on the same device queue. The worker uploads corner
data once per raster span. It receives ordered target samples and source
hits after projection. Source provenance and matching-topology bakes use
their existing direct mapping. Arc
matches 16,384 host-prepared ray records bit for bit. In the byte-identical
1024² fixture, 32 corner uploads carry 4 KiB in place of 256 ray uploads
carrying 40 MiB. Warm Bake stays near 0.64 seconds. The first Bake takes
7.27 seconds with resident preparation and 6.53 seconds on the preceding
revision.
[Resident cage-ray evidence](validation/bake-resident-cage-20261128.json)

Bake now samples original and precomposited texture maps on the selected GPU.
Original base color, metallic/roughness, separate occlusion and legacy emission
use each role's retained UV set, transform, wrapping and filter. Baked maps use
the original FLOAT texel-centre arithmetic. This also covers separate prepared
PBR color and standalone tangent-normal image filtering. The worker reads
bounded linear sample batches and shades in original atlas order. Arc matches
16,384 independent baked-map samples bit for bit. The byte-identical 1024²
original-material fixture drops
from 0.73 to 0.42 seconds warm and rises from 6.09 to 7.11 seconds cold.
[GPU Bake material evidence](validation/bake-material-gpu-20261128.json)

Raw Bake also uploads one material's immutable sparse paint tiles and existing
baked coverage at a time. The selected GPU applies masks and opacity in layer
order, resolves padding owners, and filters common color, separate PBR color,
ORM and legacy emission over the sampled source maps. This covers paint-only
materials without original role images. Arc matched 3,556 samples against the
native FLOAT reference. The five-layer 1024² fixture remained byte-identical.
On that fixture, the warm Bake fell from 0.68 to 0.46 seconds and the first
Bake rose from 7.23 to 9.76 seconds. The worker retains ordered publication.
[GPU sparse Bake evidence](validation/bake-overlay-gpu-20261128.json)

Bake also filters original tangent-normal images and canonical RGB8 baked
normal detail on the selected GPU. Original maps use their authored UV set,
affine transform, wrapping and filter. Canonical detail uses current UV0,
independent baked coverage and the immutable padding owner. The worker
uses the resulting samples with the original or supplied tangent basis and
the canonical Mikk frame. Explicit prepared and retained normal resolvers
still own their frame evaluation. The 1024² derivative-frame fixture and the
512² supplied-frame fixture both produced byte-identical native projects.
Warm Arc Bake took 0.54 and 0.13 seconds, down from 0.62 and 0.14 seconds.
[GPU Bake normal evidence](validation/bake-normal-gpu-20261128.json)

HDR Bake resolves captured native and typed emission sources on the selected
GPU. The same batch samples the original image, filters sparse legacy and
absolute FLOAT paint through the retained padding, and resolves the final
radiance using the original ordered binary64 arithmetic. The path also
covers constant sources and explicit physical backgrounds. The worker owns
ordered native publication. The
five-layer 1024² HDR fixture produced a byte-identical project. Its median
warm Arc Bake fell from 0.92 to 0.55 seconds. Its first Bake rose from 11.73
to 14.48 seconds. Synthetic OpenXR tracking exercised the public HDR Bake,
Save, Undo and Redo workflow on the ordinary app.
[GPU HDR Bake evidence](validation/bake-radiance-gpu-20261128.json)

Retained polygon Bake uses the same GPU radiance resolver with the original
paint UV coordinates for each material field. It also samples prepared PBR
normal maps in their independent UV domain and authored native normal maps in
the retained paint domain, including the alpha coverage used by native
detail. The worker validates logical triangle ownership and applies the
retained normal frames for skin, morph and affine placement. The 1024²
prepared HDR and 512² native-normal fixtures both produce byte-identical
projects. The prepared HDR Bake takes 0.47 seconds warm, down from 0.60,
and 6.41 seconds on the first run, up from 2.27. The ordinary app completes
retained Bake and exact Save/Undo through DomeD Wayland and synthetic OpenXR.
[Retained GPU Bake evidence](validation/retained-bake-gpu-20261128.json)

Bake now uses the GPU material grid compositor for eligible retained polygon
PBR donors. The color and ORM atlases, legacy emission and coverage match
the preceding output. HDR emission uses the original FLOAT field directly.
A 1024² Bake from two 512² retained HDR material grids produced the same
project bytes. The median repeat on Arc took 0.50 seconds, down from 0.54,
and the first Bake took 7.34 seconds, up from 6.64. The worker still carries
the compiled atlas between compositing and sampling. Desktop, OpenXR and
command-line export refused to start with GPU devices masked. DomeD Wayland
and synthetic OpenXR exercised the updated Bake path on Arc.
[Retained Bake atlas evidence](validation/retained-bake-atlas-gpu-20261128.json)

Eligible retained polygon PBR donor color, ORM and legacy emission now
stay on the selected GPU from composition through sampling. Bake keeps
those allocations within one donor-wide texture-set workspace allowance.
Arc removed 5 MiB of device-to-host copies and 8 MiB of host-to-device
copies in the two-field 512² HDR donor fixture. The 1024² result matched
the preceding save byte for byte. Runtime tracing found zero copies to or
from either resident atlas. Median repeat Bake time was 0.67 seconds,
compared with 0.64 seconds on the preceding build in that trial.
[Resident donor atlas evidence](validation/retained-bake-atlas-residency-20261128.json)

Bake now reuses material and FLOAT radiance samplers across donor switches.
In the same two-field 512² HDR fixture, Arc uploaded 12.15 MiB less and
created 51 device allocations, down from 81. Each sampler type allocated
two output buffers across the Bake, down from four. The 1024² project still
matches byte for byte. The median repeat was 0.53 seconds, down from 0.56
in that trial. The first runs took 8.27 and 8.21 seconds respectively.
Each cache evicts by recency before new allocations and retries on device
allocation pressure after releasing idle buffers.
[Bake sampler reuse evidence](validation/bake-sampler-reuse-20261128.json)

Bake now sends distinct coordinate domains once and returns only the
material channels needed for that source. For the two-field 512² HDR
donor, each material sample uploads 16 bytes of UVs, down from 64, and
reads 48 bytes of results, down from 92. The Arc trace of the 1024² Bake
shows 19.70 MiB less upload and 18.06 MiB less readback. The saved project
matches byte for byte. The paired median repeat was about 0.48 seconds
on both builds. Normal frames still use the retained field owner.
[Bake material transfer evidence](validation/bake-material-transfer-20261128.json)

The selected GPU now determines Bake gutter owners. The frontier respects
the requested radius, routes around protected texels and misses, and
preserves row-order ties. The 1024² HDR Bake padded 88,064 texels and saved
a byte-identical project. The Arc trace recorded a 1 MiB coverage upload and 688 KiB of
owner pairs, plus 128 bytes of frontier counts. Median repeat time was
0.49 seconds on both builds. The first Bake took 7.28 seconds with GPU
padding and 7.15 seconds with the preceding FIFO.
[GPU Bake padding evidence](validation/bake-padding-gpu-20261128.json)

Compact HDR Bake now reduces each resolved radiance batch to a 24-byte
summary on the selected GPU. The worker uses those summaries to choose the
native field layout and seals it in one atlas pass. The 2048² HDR fixture
saved a byte-identical 50,855,968-byte field with 131,072 binary coverage
words. The Arc trace records 106 summaries, totaling 2,544 bytes. Median
repeat time was 2.15 seconds with the summary and 2.14 seconds with the
preceding writer in one paired trial.
[GPU HDR Bake storage evidence](validation/bake-hdr-storage-20261128.json)

Bake now offers four GPU samples per texel in the desktop dialog and the XR
Bake quality panel. The worker filters linear channels and normal directions
within the same UV chart before encoding. Writability and padding use output
texels. Recipe Recall restores the saved sample mode.
One sample remains the default for older recipes. The 2048 × 2048 retained
HDR Bake saved and reopened a compact FLOAT field. The same fixture with
one sample matched the preceding release byte for byte. A separate warm
2048 × 2048 full-atlas four-sample projection took 3.31 seconds and peaked at
about 804 MiB of process memory on Arc. Wayland verified Recall, Bake, Save,
Undo and Redo. Synthetic OpenXR verified stereo controls, ordered Save,
Cancel and focus loss on the same hardware.
[Four-sample Bake controls](BAKE-RECIPES.md#four-samples-per-texel) ·
[Validation evidence](validation/bake-supersample-20261128.json)

Bake can now use a target paint-layer mask. The recipe recalls the layer by
ID and uses its current painted values. GPU projection and padding respect
the protected texels. The Arc cage fixture updated 14,504 texels and kept all
1,880 protected texels, including their exact FLOAT emission words. A separate
retained normal atlas was verified through an independent UV oracle for both
normal roles. Wayland and synthetic OpenXR selected the mask through the
actual controls and saved the expected native project.
[Paint-layer mask controls](BAKE-RECIPES.md#limit-bake-with-a-paint-layer-mask) ·
[Validation evidence](validation/bake-mask-20261128.json)

Bake now projects from an ordered group of source objects. Projection and AO
share a combined GPU intersection surface per pass, and material sampling
uses each donor's original UV and triangle identities. The Arc fixture
checks overlapping reflected geometry, separate UV1, cross-donor AO and
FLOAT emission. Nested DomeD Wayland covers group creation through the
object hierarchy, recipe recall, ordered Save and exact Undo/Redo. Synthetic
OpenXR covers choosing an individual donor and recalling the saved group.
Physical headset interaction and execution on AMD and NVIDIA hardware still
need qualification.
[Multi-source Bake controls](BAKE-RECIPES.md#project-from-several-source-objects) ·
[Validation evidence](validation/bake-group-20261128.json)

Retopology placement, moving, face orientation, edge extrusion, Snap and
Relax use the selected GPU for nearest-surface queries. The editing worker
uploads the immutable source BVH once per session and reuses it through
subsequent gestures. Snap and each Jacobi relaxation step submit batches.
The device keeps the original binary64 distance, segment and first-arrival
tie rules. Intel Arc uses integer binary64 arithmetic for this query. The
focused Arc run matched all 293 reference queries including position,
barycentrics, distance and normals bit for bit. It also covered a thin
triangle that required multiple device passes, cancellation and retry.
Nested DomeD Wayland and synthetic OpenXR exercised the regular Retopology
controls through Save and acceptance or cancellation.
[GPU Retopology projection evidence](validation/retopo-projection-gpu-20261128.json)

First Retopology Apply now transfers the single-material native guide's
editable paint, hidden masks, FLOAT emission, Bake maps and saved recipe to
the new atlas. The patch uses the source paint resolution and preserves layer
IDs, order, names, properties and active layer. The original guide keeps its
paint and any live rig or pose, and the patch captures the evaluated geometry.
Incomplete single-material correspondence fails before publication. Clearing
Bake before Apply keeps its pixels cleared and preserves the saved recipe.

The 64- and 1024-pixel tests cover editable FLOAT layers independently of
FLOAT Bake data. DomeD Wayland covers native pointer placement, Apply, Save,
Undo, Redo and standard GLB. Synthetic OpenXR verifies that the accepted
patch has writable FLOAT paint and a hidden mask after the first Apply from
a reflected, posed guide.
[Native first-patch material evidence](validation/retopo-native-material-20261128.json)

Retopology Apply and reapply now use the selected GPU to match source
triangles for material slots, texels, weights and shapekeys. The worker
uploads the immutable source BVH and facing normals once per transfer.
The device checks material membership and orientation and preserves the
existing affine radius, tie rules and clipped-triangle barycentrics.
Intel Arc supports the same arithmetic on hardware without native FP64.
[GPU Retopology Apply evidence](validation/retopo-apply-gpu-20261128.json)

Apply and reapply also sample editable paint layers on the selected GPU.
The resident path uses the matched triangle's three independently rounded
weights and the original grid's padding ownership. A bounded GPU batch
handles layers that exceed the available resident memory. Both paths
preserve coverage, hidden masks, prepared PBR color and FLOAT emission.
The worker seals the returned pixels into editable tiles before publication.
[GPU Retopology layer sampling evidence](validation/retopo-layer-gpu-20261128.json)

Apply and reapply now also filter Bake coverage, common and prepared PBR
color, ORM, tangent-space normal samples and emission on the selected GPU.
The worker keeps linear sample values through affine tangent transport and
native archive encoding. Imported PBR overlays use the same Bake filter
before resolving the original source images. Resident and bounded GPU paths
preserve FLOAT radiance above the editable brush limit.
[GPU Retopology Bake sampling evidence](validation/retopo-bake-gpu-20261128.json)

First Apply also captures prepared normal maps from a skinned or morphed
native guide in its current pose. Apply and reapply filter the independent
PBR and MToon maps on the selected GPU in batches using their retained UVs.
The worker transports the result through the same morph, skin and placement
rules as viewport shading and checks the angular encoding budget for the
new atlas. A cleared Bake retains its historical conversion lease through
matching UV seam copies of the posed source. Physical headset and positive
AMD and NVIDIA runs remain open.
[Posed prepared normals and GPU sampling evidence](validation/retopo-posed-prepared-20261128.json)

Retopology now filters original imported PBR textures and static MToon 0
and 1 texture roles on the selected GPU. Each role keeps its source UVs,
affine transform, encoding, wrap mode and filter. The worker resolves factors
and transports the sampled normal vectors through the authored tangent
frames. MatCap keeps its original view-space image. The source images stay
resident when the budget permits. Bounded batches reuse space for one image
at a time. The imported prior-Bake normal blend still uses the existing
worker path for the historical atlas.

Standard GLB now keeps the MToon material variant on a static unpainted
native patch whose typed roles have no separate Core PBR source maps. The
variant carries its own base color, shade, normal and emission maps and the
certified tangent stream.
[Original material GPU sampling and export evidence](validation/retopo-original-material-gpu-20261128.json)

Standard and Editable GLB also keep the MToon 1 variant on a standalone
static patch with native color and material-relative emission paint. The
selected GPU composites the writable paint and coverage over the material
factors, including at 64 texels, when the patch has no Core source atlas.
The export worker resolves the typed base, shared shade and emission over
that composite and certifies their filtering across the emitted UV triangles.
The variant carries its original typed normal map and the Editable package
restores the original visible and hidden layers.
[Painted standalone MToon export evidence](validation/retopo-painted-standalone-20261128.json)

The standalone MToon 1 variant can now carry a retained RGB8 Bake as well.
The GPU compositor reads the raw covered normal alongside the paint and
emission maps. The export worker verifies that the patch's Mikk tangents
agree with the material's derivative frame, then resolves and certifies a
separate normal map for the MToon variant. Both GLB formats retain the
independent Core PBR normal and Editable GLB restores the native Bake and
all layers. This path covers certified static frames. Separate Core source
atlases with retained Bakes and more general tangent frames still need their
export adapters.
[Retained MToon Bake export evidence](validation/retopo-baked-mtoon-20261128.json)

Standard and Editable GLB now export physical emission on a standalone
static MToon 1 retopology patch. The GPU resolves the patch's FLOAT Bake
and paint from separate legacy, absolute and coverage coefficients. The
MToon variant keeps its authored background and material-relative strength.
The Core material gets its own radiance map. The variant's PNG and emissive
strength carry a continuous error bound over the emitted UVs for a constant
or aligned clamp-linear source. Both native packages restore the exact paint
and Bake. Hidden FLOAT layers preserve the visible material's legacy
filtering when there is no active physical emission. Broader source sampler
domains and physical headset qualification remain open.
[Standalone MToon physical emission evidence](validation/retopo-float-mtoon-20261128.json)

Physical-emission export now also handles different source and paint
resolutions on the standalone static MToon 1 path. The GPU samples each
grid at the shared output coordinates and returns radiance, background and
coverage. A half-texel glTF texture transform puts both power-of-two grids'
filter boundaries on output texel centers. The worker checks the continuous
radiance error over the patch's UVs. Standard and Editable GLB preserve the
authored variant when the emission image is larger than the paint grid and
after enlarging the paint grid past the image resolution. The current proof
uses clamp-linear UV0 sampling. Other sampler domains still need adapters.
[Independent MToon emission grids evidence](validation/retopo-mixed-hdr-20261128.json)

Static standalone MToon 1 retopology also exports covered Bake normals
when the authored normal and Bake have different power-of-two resolutions.
The GPU filters the authored normal and the Bake's coverage-weighted RGB
on a shared half-texel lattice, so uncovered texels cannot bleed into
filtered detail. The export worker bounds angular error over the patch's
UV triangles and keeps the Core PBR normal independent. Standard and
Editable GLB carry the typed normal alongside independent HDR emission.
The fixture crosses from 64-pixel paint and a 128-pixel source to 256-pixel
paint while keeping the Bake and native layers. The normal proof covers
static clamp-linear UV0 sampling in the certified tangent frame.
The largest measured angle is 0.00573 radians. All 83 selected Arc
Release tests pass, and 101 prior project and GLB outputs match byte for
byte. Nested Wayland, synthetic OpenXR, the scoped Arc sanitizer run, and
six Khronos and MToon validations pass. CUDA and ROCm compile the changed
units. Positive execution on those vendors and physical XR remain open.
[Independent MToon normal grids evidence](validation/retopo-mixed-normal-20261128.json)

The mixed-resolution normal raster now constructs sample coordinates,
filters both images, blends and encodes the result, and certifies cells
on one device queue. Source images, coverage and the triangle-domain mask
upload once. Adjacent batches share a one-row sampling boundary. The worker
reads only final RGBA and one angular bound per workgroup. On Arc the
512-square fixture uses ten batch transfers totaling 1,056,768 bytes.
The preceding sampler path used 64 batch transfers totaling 12,582,912 bytes.
Resident uploads in those runs use 856,065 and 333,824 bytes respectively.
The portable GLB binary chunks and native project are exact. Angular proof
metadata gains a small binary32 margin, and its associated document digest
updates. This path retains the existing clamp-linear UV0 admission.
Arc passes all 83 selected regressions, nested DomeD Wayland and synthetic
OpenXR. The headless oracle matches the GLB binary chunks with a maximum
angular certificate difference below 0.00000005 radians. CUDA and ROCm
compile the device path. Physical XR and positive vendor hardware tests
remain open.
[Resident MToon normal raster evidence](validation/retopo-gpu-normal-20261128.json)

Aligned native MToon Bake normals now use the same device raster and
workgroup reduction in standalone retopology and regular texture-set
exports. The native-size branch preserves the raw tangent-space blend,
fully covered RGB, and original Bake alpha. Untextured and constant
backgrounds need no authored normal image upload. The same cell admission
preserves clamped edges and the mesh UV domain where applicable. The
export worker budgets each resident input and the bounded scratch before
dispatching. The 64² and 512² Arc texture-set cases include varying
normals, full coverage, and HDR. Reimported Standard GLB matches the
viewport within one RGB value with identical cutout alpha.
Arc passes 83 selected regressions and 189 hardware graphics assertions.
All 106 prior project and GLB binary payloads match. Six GLBs update their
angular proof and associated document digest. Nested DomeD, synthetic
OpenXR, aligned and independent sanitizer runs, and 14 Khronos and MToon
validations pass. CUDA and ROCm compile the changed path.
[Aligned MToon normal raster evidence](validation/retopo-native-normal-20261128.json)

The `7dd412a1` policy recheck refused all five CPU configurations outside that
test mode. Without a compute device, command-line export preserved an existing
GLB. The same command on Intel Arc reproduced the reference GLB byte for byte.
The frozen pre-policy `a2646a28` Release sweep completed with all 1,438 tests
passing. Its software application results apply to that older revision.

Dense mixed color and FLOAT paint can now be reduced from 2048 to 1024
through the native editor. The paint raster reconstructs rest-space samples
from retained geometry and packed barycentrics. The filter skips accumulation
for common values proved constant. The mixed fixture takes 213,920,060
work units and 183,486,100 bytes of tracked worker storage. Its saved output
and reconstruction measurements match the earlier run exactly. The 256 MiB
memory cap and quality thresholds remain in force. Only explicit standalone
2048 coarsening receives the larger work allowance. A packed tile accessor
also fixes the independent VRM paint oracle in `dcf2f0a0`.

On Intel Arc A770 the hardware-only Release application passes Apply, Save,
Undo and Redo through the native FLTK universal menu in nested DomeD Wayland
and through controller actions in synthetic OpenXR. Each path saves the same
project byte for byte. The compositor enables DMA-BUF on the Arc render
node. The oneAPI trace records the paint-grid kernel in both paths. All 46
selected Arc Release cases pass. The headless ASan/UBSan reference passes
the full-size mixed case through Save and Undo/Redo. CUDA and ROCm build
and refuse missing devices. Positive AMD and NVIDIA execution,
the new configuration's complete Release suite and physical XR qualification
remain open. [GPU-only paint validation](validation/gpu-only-paint-20261127.json)

The native OpenXR regression fixtures now enter the application directly
with hardware OpenGL. The initial Arc run and the completed VRM export-gate
retry cover all 42 focused cases. Four standalone UV and normal workflows
pass 90 additional checks, including accept, cancel and focus loss. They
verify preserved field ownership across current archive versions. Nested
DomeD confirms that the universal Import command opens the real Wayland
chooser and Ctrl+W cancels it without changing history. The X11 import
chooser also passes. Xvfb presentation still needs a DRI3-capable display.

GPU paint coarsening now packs adjacent authored tiles into one bounded
dispatch. The 2048-to-1024 mixed fixture goes from 1,024 to 64 dispatched
kernels and from 2,049 to 129 USM copies, including the table upload.
The transferred byte count is unchanged. The complete saved project and
reconstruction metrics match exactly. Tracked peak worker memory remains
183,486,100 bytes. In three alternating cold Open, reduction and Save runs
per build, the median is 17.09 seconds before batching and 16.82 seconds
afterward. The measured times overlap. All 46 focused paint cases pass on
Arc, including fourfold coarsening across an authored run, a gap and a new
row. Nested Wayland and synthetic OpenXR again save and replay the result
exactly.
[Batching and hardware regression evidence](validation/gpu-paint-batches-20261127.json)

Paint-grid uploads and readbacks now carry the original binary32 FLOAT
words. The device still accumulates and divides in binary64. Integer
conversion preserves subnormals and rounds once to binary32 at readback.
The mixed 2048-to-1024 project remains byte-identical with the same
reconstruction metrics and memory accounting. That Arc trace moves
293,609,456 bytes including tables, down from 461,381,616 bytes, with
32 MiB less readback. The median cold Open, reduction and Save time is
13.76 seconds across three runs per build, down from 15.35 seconds.
All 46 selected Arc cases pass, along with the nested Wayland and
synthetic OpenXR workflows. CUDA and ROCm compile and pass the scoped
missing-device checks.

The all-target oneAPI build completed after correcting the index type in
the Surface Heat stress fixture. All three affected fixture executables
passed. The first 1,443-case sweep was interrupted when its source mount
hid the Git metadata needed by the allocation-plan tests. The rerun
verified the frozen commit and all 4,945 tracked paths inside the sandbox.
The emission, key creation and key replacement plans passed and their
dependent tests are running. The sweep uses the compact transfer revision
and a fresh fixture directory.
[FLOAT transfer and Release recovery evidence](validation/gpu-paint-float-transfer-20261127.json)

Native Save and recovery stream canonical CBOR through the bounded atomic
writer. They still construct the Scene JSON. Recovery computes the same
checksum during writes and checks it during a single payload read when
restoring. An oversized checkpoint preserves the preceding valid record.
A 176 MB paint project's Save produced the original bytes with median peak
RSS falling from 635 to 412 MiB. A 51 MB multi-object recovery checkpoint
also reproduced the original bytes and checksum, with median peak RSS
falling from 1,756 to 1,655 MiB and overlapping elapsed times. The compact
source-paint fixture now verifies a successful default-budget adoption and
refusal under a 64 MiB cap. All ten focused Arc Release cases pass. Nested
DomeD Wayland and synthetic OpenXR each pass twelve checks including exact
Save and Undo/Redo. The headless sanitizer reference passes the atomic
writer, native scene and recovery suites. The Release application rejects
missing GPU compute and refuses llvmpipe in OpenXR with Arc compute present.
CPU application configuration was refused for both desktop and XR. The
full sweep still runs on the preceding source.
[Native Save and recovery evidence](validation/native-save-stream-20261127.json)

Native 512–2048 paint grids now composite RGB8 Bake color, occlusion,
roughness, metallic and legacy emission on the selected GPU. The same pass
applies ordered paint layers, fractional coverage and padding. The original
normal-map processing and editable Bake owner are preserved. On Intel Arc,
the 2048-pixel reference fixture produces identical material images and a
byte-identical GLB export. With the compositor and paint-grid resampling in
separate oneAPI device modules, median cold compositing time is 0.60 seconds
across three paired runs, down from 1.04 seconds on the previous revision.
All eight focused Arc Release tests and twenty synthetic OpenXR Bake policy
checks pass. The scoped sanitizer reference passes. Updated CUDA and ROCm
compositors compile and explicitly refuse missing hardware. The independent
source-coordinate and prepared paint adapters still need GPU coverage.
[Native Bake compositing evidence](validation/native-bake-composite-gpu-20261127.json)

The same selected-device pass now reconstructs tangent normals on eligible
native Bake grids. The raw padded normal and coverage stay byte-exact. The
round-to-nearest device math matches the historical binary32 normalization,
including two one-byte differences found during Arc testing. Six focused Arc
Release tests and twenty synthetic OpenXR Bake policy checks pass. The
2048-pixel varied-normal fixture reproduces all eight material images and its
complete GLB byte for byte. Across three paired fresh processes, median
compositing time was 0.76 seconds with GPU normals and 0.59 seconds in the
preceding revision. With the device program warm, the medians were 0.30 and
0.37 seconds respectively. CUDA and ROCm compile and refuse missing hardware.
[Native Bake normal evidence](validation/native-bake-normal-gpu-20261128.json)

Prepared native vertex color now composites on the selected GPU when the
material uses no original texture samplers. The pass resolves a separate PBR
color image and alpha while preserving the common color image, alternate
paint tiles and fractional Bake coverage. On the 1024-pixel imported
`COLOR_0` fixture, derived maps and the complete application GLB export
match byte for byte. Median compositing time across three paired Arc runs
fell from 256 to 78 milliseconds. Six focused Arc Release tests and the
headless sanitizer reference pass. Original texture samplers and retained
paint coordinates still need device adapters.

The full Arc sweep exposed an allocation test that measured 301 one-time
GPU runtime allocations. The fixture now measures the warmed operation used
by the retries. Three Arc runs pass all 91 failure probes and keep
the exact source sculpt and protection after each injected failure.
[Prepared color and allocation evidence](validation/prepared-color-gpu-20261128.json)

The selected compute backend now samples original UV0 base color, ORM,
occlusion and legacy emission for eligible native paint grids. It retains
the original image owners and combines nearest or linear filtering with
the existing paint, Bake and prepared PBR outputs. On the 1024-pixel textured
fixture, all map checksums and the application GLB match the previous revision.
Across three paired Arc runs the median compositing time fell from 265 to
56 milliseconds. The integrated producer also checks that original tangent
normal data and source ownership remain exact.
[Original texture evidence](validation/source-texture-gpu-20261128.json)

Rotated and sheared UV0 sampling now runs on the selected GPU for source
images that fit the native paint grid. The device generates the taps in
65,536-pixel batches. It preserves the original wrap, filtering and
rounding. An imported `KHR_texture_transform` fixture reproduces all nine
material image digests, transparency flags and the complete GLB. Median
compositing time was 50 milliseconds, down from 267, across three paired
fresh processes on Intel Arc A770. The same project opens in synthetic
OpenXR with hardware stereo and saves byte for byte. The Arc Release and
headless sanitizer suites pass. CUDA and ROCm compile and refuse missing
hardware.
[Coupled UV0 texture evidence](validation/coupled-source-texture-gpu-20261128.json)

Original UV0 textures can now exceed the paint-grid width or height. Each
material output preserves its own dimensions. The GPU shares the uploaded
native paint, padding and Bake data across output shapes and reads back the
requested planes in bounded chunks. Prepared vertex color uses the original
bilinear filter. A rotated 1601×569 source on a 1024² paint grid keeps 1601×1024
color and PBR outputs and 1024² ORM and emission. Its map digests, alpha and
application GLB match the preceding implementation. On Arc A770, median
compositing time across three paired fresh processes fell from 340 to 82 ms.
Nine focused Release cases pass. Nested DomeD Wayland and synthetic OpenXR
both save the expanded fixture byte for byte. The nested Xvfb presenter lacks
DRI3, so that run verifies the Wayland window and menu workflow. CUDA and
ROCm compile and refuse missing devices. Independent retained-coordinate
workflows remain open.
[Larger source texture evidence](validation/large-source-texture-gpu-20261128.json)

Native HDR package export and exact replay now compose ordered FLOAT emission
on the selected GPU. It uploads packed layer coefficients and legacy, dense
or compact Bake data once per raster, then reads detached scanlines. Arc
matches all ten FLOAT values per texel against the preceding host raster,
including subnormal Bake coverage, hidden layers, masked paint and rotated
source UV0. A separate oneAPI kernel for Bake without emission layers or a
sampled background keeps that first device compilation below one second in
the focused fixture. The general layered program still has a multi-second
first compilation. The 2048² Standard GLB matches byte for byte across the
previous build, the current file worker, nested DomeD Wayland and synthetic
OpenXR. Across three fresh process pairs, the median complete export took
13.95 seconds on the new path and 10.84 seconds on the preceding revision.
[FLOAT emission raster evidence](validation/float-emission-raster-gpu-20261128.json)

Typed native HDR export and replay now sample the original MToon emission
image on the selected GPU. VRM 1.0 rounds the authored role transform to
FLOAT before applying the retained image sampler. The device preserves
that boundary and handles repeat and mirrored repeat beyond the integer
coordinate range. Axis-aligned transforms precompute rounded row and column
terms and reuse the original GPU sampler. VRM 0.0 uses its existing admitted
shared UV rule. The rotated oneAPI program still takes several seconds to
compile on its first use. Twelve focused Arc Release tests pass. The native
VRM suite passes 163 checks, with all 26 generated projects and exports
matching the preceding revision. The trace records the rotated device
kernel on the actual VRM output. Source-aware animated and alternate-UV
authoring remain open.
[Typed emission raster evidence](validation/typed-emission-raster-gpu-20261128.json)

Editable GLB now resamples native FLOAT emission on the selected GPU in
eligible writable paint domains. It keeps the finite view's binary32 layer
over and texel-centre correction, independently filters legacy and absolute
coefficients and coverage, and samples the original coupled UV0 background
where the paint domain permits it. The host reads RGB in blocks of 65,536
pixels and determines the PNG strength and error measures. The existing
native project encoding, worker cancellation and file ordering still pass.
Arc matches 2,752,512 reference texels across six raster cases. Two
controller workflows at 256, 512 and 1024 plus the independent hardware
consumer reproduce 105 output files byte for byte. Twelve focused Arc
Release cases and the scoped headless sanitizer reference pass. The first
oneAPI launch took about 8.2 seconds in the focused trace, including device
compilation. The two subsequent 1024-pixel rasters including upload and
readback took 26–44 milliseconds. CUDA and ROCm compile and refuse missing
devices. Alternate-coordinate backgrounds and positive AMD/NVIDIA and
physical headset validation remain open.
[Editable emission evidence](validation/editable-emission-gpu-20261128.json)

Native and retained texture-set FLOAT emission now compose on the selected
GPU for Editable GLB, Standard GLB and exact package replay. Each set keeps
its own writable paint grid, independent material coordinates and saved
owner. The device applies binary32 paint over at the writable owner and
binary64 radiance resolve with the display texel's backdrop. It uses the
original static MToon 1.0 color conversion for aligned images. Portable
encoding reads four FLOAT words per texel, including coverage for the
filter-error bound. OpenEXR reads all ten words. Shared constant regions
keep their analytic fast path. On Arc, four direct raster cases match more
than one million reference texels. Eight focused regressions pass and the
retained PBR and hardware-rendered MToon suites reproduce all 45 previous
output files. Nested DomeD Wayland and the synthetic OpenXR loader both
produce the same 1024-pixel Standard GLB. Initial oneAPI dispatches took
1.37 seconds for a native backdrop and 6.95 seconds for coupled UV0 in
the direct trace. Scoped ASan/UBSan and missing-device checks pass.
Arbitrary typed backdrop resampling and alternate UVs remain open.
[Texture-set emission evidence](validation/texture-set-emission-gpu-20261128.json)

Native and retained texture-set grids now share the selected GPU paint
compositor for color, alpha, ORM and eligible legacy emission. It borrows
the writable owner indices, deduplicates shared tiles and uploads at most
sixteen 32×32 common tiles per staging batch. Only requested image planes
and compact coverage metadata return from the device. Canonical Bake
normals use the normalized GPU path. MToon uses raw Bake normal bytes and
coverage from the same owner. The worker reserves transient storage before
publishing a complete preview or compiling an export. Sixteen Arc Release
regressions pass. The PBR and MToon workers reproduce 47 files byte for byte,
and the 2048-pixel native Bake reproduces all three material maps. On that
fixture, warm compositing fell from 288 to 146 milliseconds across three
runs per build. Its first GPU run took 1.10 seconds including compilation.
Nested DomeD Wayland and synthetic OpenXR both reproduce the exact retained
Standard GLB. Scoped ASan/UBSan and CUDA, ROCm and oneAPI missing-device
checks pass. Independent normal reprojection and source-dependent material
proof are separate from this compositor.
[Texture-set material evidence](validation/texture-set-material-gpu-20261128.json)

Portable texture-set normal atlases now encode on the selected GPU. The
device samples the retained normal image, transports the placed direction,
and solves the destination tangent basis. A batch can cover up to 128
charts or 8,192 texels while keeping the original overlap, margin and
work-budget order. The existing full-precision path handles numerically
sensitive samples. The independent angular certificate still evaluates
every candidate atlas, including native or prepared source fields, atlas
edges, shaped endpoints and active skin poses as applicable. In the direct
Arc fixture, 16,163 of 16,384 texels encoded on the GPU and each matched
the full-precision reference. All 11 focused regressions pass. Seventeen
worker output files match byte for byte, and nested Wayland and synthetic
OpenXR produce the exact smooth retained normal package. Scoped sanitizer
and all three missing-device checks pass.
[Retained normal raster evidence](validation/retained-normal-raster-gpu-20261128.json)

The angular certificate now evaluates retained source and emitted atlas
probes in bounded device batches. It checks both normal directions with
outward-rounded intervals and applies the existing 0.02-radian limit.
Numerically ambiguous probes retain the full-precision check. The worker
still owns chart construction, ordered probe selection, cancellation and
work accounting. The source image stays on the device from encoding through
candidate certification. Shapekey and active skin export use the same
certificate with their actual posed frames. On Arc, 1,026 definite verdicts
match the reference and all four threshold probes use full precision.
All 11 focused regressions pass. Seventeen output files match byte for
byte, along with the isolated Wayland and synthetic OpenXR exports. Across
four repeat certifications of the 64-pixel atlas, median time fell from
9.8 to 1.2 milliseconds. Both builds reject the deliberately enlarged
512-pixel atlas at work unit 543,431. The tuned cold export fixture took
4.9 seconds with compilation, up from 2.3 for the previous build.
Alternate-coordinate material evaluation in direct retained export remains open.
[Retained normal certificate evidence](validation/retained-normal-certificate-gpu-20261128.json)

Source-aware UV bakes now sample resolved texture coordinates on the
selected GPU. The worker retains source triangle and coordinate ownership,
including UV1 and extra UV sets, source transforms, and the existing
padding and tangent-frame rules. The GPU writes ordinary material samples
as RGBA bytes and returns linear floats where the worker must convert
normal frames. It uploads one image per sampled role and batches at most
16,384 mapped coordinates within the job's working-memory budget.

On Intel Arc all 98,304 sampler checks reproduce the independent CPU
samples and encoded bytes. Four UV1 output maps have matching hashes at
64 and 1024 pixels with unchanged sampling counts. The 1024-pixel fixture
took 299 ms before and 212 ms after in the warm median. Cold time rose from
313 ms to 1.26 s including the first GPU dispatch. The 64-pixel fixture
also takes longer on the GPU. Six focused Release tests pass, including
41 synthetic OpenXR checks for adjacent alternate-UV import workflows.
Both headless sanitizer references pass. CUDA and ROCm compile, and all
three vendors reject a missing GPU for the sampler.
[Source UV sampler evidence](validation/source-uv-sampler-gpu-20261128.json)

Source-aware MToon UV baking now samples animation masks on the selected
GPU. MToon 0 samples its sRGB red channel, and MToon 1 samples the linear blue
channel through the role's authored UV set and transform. The worker
retains the double-precision UV transform and normal-frame conversion.
Only one float per mask probe returns from the GPU. The normal pass uses
the actual center and two shifted barycentric samples. It reuses the center
transform and removes four redundant mask lookups per normal texel.

All 28 output image comparisons match the preceding build byte for byte
across the 64- and 1024-pixel fixtures. The larger bake's median warm time
decreased from 6.76 to 3.83 seconds on Intel Arc. The cold run decreased
from 7.85 to 4.65 seconds. The 64-pixel case remained slower. All nine
focused Release tests and both sanitizer suites pass. Source UV Bake
covers all 38 parts of the two CC0 bases. The adjacent alternate-UV import
checks pass through the native OpenXR loader with synthetic tracking.
CUDA and ROCm compile, and all three backends reject an unavailable GPU.
[Animated mask evidence](validation/mtoon-animation-mask-gpu-20261128.json)

The initial HDR Bake stage sampled donor textures on the selected GPU from the actual
source triangle and barycentrics. The batch uses the transported PBR
carrier or the typed MToon role's original UV set. It preserves the
source sampler's binary64 affine evaluation, wrap, filtering and color
decoding. Up to 16,384 hits share a batch, with one source image resident
at a time. That checkpoint resolved overlay coverage and FLOAT coefficients
on the worker before publication.

The mixed PBR and MToon fixture reproduces all 65,536 FLOAT texels and
coverage exactly. A 512-pixel Bake with a 2×2 source image produces a
byte-identical native project on Arc. Its median warm Bake time is
191 ms, up from 183 ms, and its first dispatch takes the full cold Bake to
1.44 s, up from 0.19 s. The trace confirms dispatches in the Document
worker. Six focused Release tests and three sanitizer suites pass. The
synthetic OpenXR Bake policy fixture passes 16 checks. CUDA and ROCm
compile, and all three backends reject missing compute hardware. Direct
retained alternate-coordinate export remains a separate requirement.
[HDR Bake donor validation](validation/hdr-bake-source-gpu-20261128.json)

The prepared-source Editable GLB compiler now samples original PBR role
images on the selected GPU in both ordinary and HDR exports. The raster
keeps the authored triangle, barycentrics, source coordinate set and
sampler for each role. Roles with the same coordinate set share a batch of
UVs. The worker resolves the editable layer and Bake contributions and
copies finished texels into the existing chart padding. The original
editable scene stays in the package.

On Arc A770, 65 files match the preceding build byte for byte across the
ordinary and physical-emission suites. A three-role fixture reproduces
all five compiled maps and the work counts with a 5,734,400-byte working
budget by staging one source image at a time. Native DomeD Wayland export
matches the 512-pixel worker output and preserves the project when
cancelled. Synthetic controller commands exercise the 256, 512 and 1024
export choices and ordered Save. Eight focused Release tests and both
headless sanitizer suites pass. The small end-to-end Arc suites take
slightly longer after moving the image sampling to the device.
[Editable GLB role sampling evidence](validation/source-paint-export-gpu-20261128.json)

Standard GLB can now carry prepared-source paint when its contributions
reduce to constant Core PBR factors across the complete writable surface.
The file worker checks every reachable bilinear tap, including chart
padding. It keeps untouched images, transforms, and UV sets in the
original source coordinates. A shared metallic-roughness image can keep
every original roughness sample while a uniform metallic coat becomes a
material factor. Mask-only changes preserve the pristine GLB bytes.

The Arc export fixture and the headless ASan/UBSan reference each pass
404 checks, including uniform paint over an active morph, UV1 normals and
ORM, and partial coverage over a constant source image. Seven focused
Release tests pass. Nested DomeD Wayland and the native OpenXR loader with
synthetic input produce the same Standard GLB as the file worker.
The refusal controls preserve the previous file and execute the
following native Save when a mixed field requires portable baking.
[Standard GLB source paint evidence](validation/strict-source-paint-glb-20261128.json)

Prepared-source HDR Editable GLB now samples the original emissive role,
composites authored emission and Bake, and resolves final RGB radiance without
an intermediate download. The device filters after composing the writable
texels. The source texture keeps its own UV set, affine transform, wrapping
and nearest or linear filter. Each batch returns up to 16,384 RGB FLOAT
samples. The file worker still chooses the emissive strength and encodes the
portable image while keeping the exact native project in the package.

Intel Arc matches 81,920 independent RGB FLOAT reference samples exactly.
All 28 native and GLB fixture files match the preceding Release build byte for
byte. Eleven focused Release tests and the 128-check headless ASan/UBSan
reference pass. Native DomeD Wayland and the OpenXR loader with synthetic
tracking export the same 512-pixel UV1 HDR project as the worker and preserve
the native project. On that project, median repeat-export time fell from
665 to 586 milliseconds. Median first-export time rose from 2.86 to 8.90
seconds with the disk kernel cache disabled. CUDA and ROCm compile the new
kernel, and all three backends reject missing GPU hardware.
[Mapped source HDR evidence](validation/mapped-source-emission-gpu-20261128.json)

The selected GPU now also composites prepared-source Core PBR color, alpha,
occlusion, roughness, metallic, and legacy emission in Editable GLB. Each
source role keeps its own sampler. Roles sharing a UV set reuse the geometry
coordinate upload. Source samples stay on the GPU across the sample and
composite passes. When the budget is tight, one source image is staged at
a time. The worker reads encoded material bytes and coverage in batches.

On Arc, 16,384 packed results match the scalar reference across native and
resampled grids, visible and hidden layers, Bake, and bounded image staging.
All 65 ordinary and HDR fixture files match the previous build byte for
byte. Twelve focused Release tests and both headless sanitizer suites pass.
The independent Khronos validator reports zero errors or warnings for the
UV1 Editable GLB fixture. Nested DomeD Wayland and synthetic OpenXR produce
the same 512-pixel export as the worker. In that fixture the median repeat
export went from 379 to 311 milliseconds. The median first export rose
from 2.43 to 6.68 seconds with the disk kernel cache disabled. CUDA and
ROCm compile the kernels and refuse missing devices. Physical headset
qualification and general direct Standard GLB for varying independent-UV
paint remain open.
[Mapped source material evidence](validation/mapped-source-material-gpu-20261128.json)

Standard GLB can now carry spatially varying Core PBR paint when the
rewritten role's background is constant or proved fully covered. The
worker checks the reachable bilinear taps, including chart padding, and
uses the selected GPU to encode the writable atlas at its native
resolution. Color, metallic-roughness and emission can share the atlas.
Untouched images and their transforms use their original coordinates.
Masked color requires exact alpha at the source taps or a constant alpha
factor. Mixed independently varying backgrounds still require the
explicit portable export.

On Arc, the independent consumer matches all three new rendered cases
within one output byte. They cover color and emission with original
normal and ORM, painted metal and roughness with original color and
normal, and full coverage over a varying color texture with MASK alpha.
All three files pass Khronos validation with zero errors and warnings.
Twelve focused Release tests pass. The Arc and headless sanitizer runs
each pass 433 checks. The Standard GLB file worker, native menu, and
synthetic OpenXR controller selection preserve the exact editable project.
[Spatial Standard GLB evidence](validation/spatial-source-paint-glb-20261128.json)

A uniform partially opaque coat over a varying original texture can now
stay on that texture's own UVs in Standard GLB. The selected GPU applies
an affine transform in linear light to original texels for base color,
metallic-roughness, and emission. Pure scaling stays in material factors.
Original dimensions and sampler settings survive, along with normal and
occlusion roles and unpainted components of a shared packed image.
Constant mask alpha stays in an exact material factor. Independently
varying paint and background fields and varying mask alpha without a
cutoff proof still need the explicit portable export.

The two 193 × 89 fixtures pass Khronos validation, per-texel comparison
and independent rendering within one output byte on Arc. Twelve focused
Release tests pass. The Arc and headless sanitizer suites each pass 457
checks. Native DomeD Wayland and synthetic OpenXR emit the same coated
GLB as the file worker. CUDA and ROCm compile the texel rewrite and
refuse missing hardware.
[Uniform source coat evidence](validation/uniform-source-coat-20261128.json)

Uniform-coat Standard GLB can now keep the original alpha texture when
painting changes a cutout. With constant vertex alpha, the exporter moves
the cutoff into the unchanged texture and vertex alpha domain. It also
preserves full pass or full discard when the combined texture and vertex
alpha bounds lie on one side of the cutoff. The original alpha bytes and
samplers survive in each case. Crossing masks with varying vertex alpha
still require explicit portable export.

All four new fixtures pass Khronos validation with zero errors or warnings
and render within one output byte of the native preview on Intel Arc.
Twelve focused Release tests pass. The Arc and headless sanitizer runs
each pass 517 checks. Native DomeD Wayland and synthetic OpenXR produce
the same GLB as the file worker and the native project saves byte-exactly.
[Uniform mask cutoff evidence](validation/uniform-mask-cutoff-20261128.json)

Standard GLB now compiles supported prepared-source paint in scenes with a
separate HDR light. The visible-light fixture retains its exact FLOAT32
field alongside the standard emissive fallback. The hidden-light fixture
retains the light in the native project. The ordinary painted object keeps
its writable atlas, original normal and metallic-roughness sampling, and
morphs. The corresponding pixels match the ordinary GLB exactly. Both
fixtures reconstruct the entire native scene and re-export byte-identically.

All 15 focused Release tests pass. The Arc and opt-in headless sanitizer
suites each pass 533 checks. Both fixtures pass Khronos validation with zero
errors and warnings. Native DomeD Wayland and synthetic OpenXR produce the
same visible-light GLB as the file worker. A CPU application configuration
and a release CLI export with the GPU unavailable both fail explicitly.
[Mixed Standard GLB evidence](validation/mixed-source-hdr-20261128.json)

An imported Core PBR object with a constant original emitter can now
export HDR paint and other supported paint in the same Standard GLB
primitive. The HDR fallback uses the writable atlas while original normal
and metallic-roughness textures keep their sampling. Native package 7
replays exact FLOAT32 scanlines and checks the atlas binding against the
retained mesh, including splits for source tangent frames. The independent
consumer matches the native preview within one output byte on Arc A770.
[Same-surface Standard HDR evidence](validation/single-surface-hdr-20261128.json)

The same Standard GLB path now admits a varying original emissive texture.
The sealed writable atlas provides triangle samples in the source UV set.
One GPU pass applies the source transform, wrapping and level-zero filter
while composing the exact FLOAT paint planes. The exported PNG is a static
view at the authored atlas resolution. The editable project keeps the full
original texture and sampler. A mirrored UV1 fixture with rotation and
partial paint matches an independent FLOAT sampler and renders within one
output byte of the native preview on Arc.
[Varying source HDR evidence](validation/varying-source-hdr-20261128.json)

Standard GLB now supports prepared Core PBR HDR bakes with a retained
tangent frame. A partial donor bake with source UV1 normal and emissive
textures, baked PBR channels and a live physical touch-up exports through
the same writable atlas. The GPU resolves the FLOAT rows and composites
the other baked material maps. Rest-pose normal encoding uses the original
emitted tangent frame. The native package preserves its exact donor,
recipe, morph and layers. The independent consumer matches the native
preview within one output byte on Arc.
[Prepared source Bake HDR evidence](validation/baked-source-hdr-20261128.json)

Prepared HDR Bake export also generates an outbound MikkTSpace frame on
the writable atlas when the source has no tangents. Imported normals and
normal morph deltas remain intact. A prepared native mesh without an
attribute frame uses its actual rest geometry and shape targets. Both
cases emit tangent morph deltas and recover the editable project exactly.
The independent renderer matches both fixtures within one byte on Arc.
[Generated Bake tangent evidence](validation/baked-generated-tangents-20261128.json)

Prepared Core PBR HDR Bake now exports varying MASK alpha when the original
source and baked paint give a definite visibility verdict over each triangle.
The compiler bounds the actual atlas taps and texture alpha, including tighter
source bounds for clamped non-mipmapped roles. Arc fixtures cover whole
meshes that pass or fail and mixed geometry with both visible and hidden
triangles. A real interior cutout edge still requires a portable adapter.
[Baked MASK evidence](validation/baked-mask-20261128.json)

Static imported MToon1 with a prepared writable atlas now exports physical
and material-relative emission paint in Standard GLB. The GPU resolves
the original transformed UV0 or UV1 image with ordered FLOAT paint and the
original strength. The emitted material keeps its shade, rim, normal and
morph data. The OpenGL viewport displays the portable file using the
emission atlas on UV2. Animated emission and the legacy VRM0 shared-UV
adapter remain open.
[Prepared MToon emission evidence](validation/prepared-mtoon-hdr-20261128.json)

Static prepared MToon1 projection Bake now preserves imported normal frames,
the writable Bake and exact FLOAT donor emission through native Save and
Standard GLB. An ordinary donor keeps its absolute radiance when the receiving
material has its own gain. On projection misses the native scene preserves
the distinct Core PBR and authored MToon normals. The outbound atlas encodes
the authored MToon normal and retains independent shade and rim sampling.
The portable re-import matches the authored Arc A770 viewport within one
output byte. All 25 focused Arc Release tests pass. Native DomeD Wayland,
synthetic OpenXR and the release CLI export the same GLB byte for byte.
Physical headset acceptance remains open.
[Prepared MToon1 Bake evidence](validation/prepared-mtoon-bake-20261128.json)

Prepared MToon1 Bake also exports linked base and shade. The GPU samples the
original shared texture once and combines the shade contribution with the
same ordered paint coverage as the base. The exported shade uses its own
atlas and a neutral factor. When the resulting shade exceeds the standard
texture range, the file worker preserves the previous GLB and the next native
Save still includes the complete Bake. The Arc A770 re-import differs by at
most five channel values out of 255. Substituting the baked base texture for
shade increases the measured difference to 44. All 25 focused Release cases
pass. The headless sanitizer reference and the native Wayland export produce
the same GLB bytes as Arc.
[Linked MToon shade evidence](validation/prepared-mtoon-shared-shade-20261128.json)

Standalone imported MToon Bake now projects two normal directions when
the donor supplies distinct Core PBR and authored MToon frames. Each plane
is encoded in the target's writable Mikk frame and both share the same hit
coverage. The app displays the appropriate plane in each material view.
A partial rebake retains both previous directions wherever projection misses.
Standard GLB exposes the authored MToon normal and preserves both planes in
its native package. The Arc fixture resolves 767 distinct texels within
0.005 unit-vector distance of their respective donor directions. The 29
focused Release cases pass. The headless sanitizer reference passes 706
checks and produces the same native project and GLB bytes as Arc.
[Paired Bake evidence](validation/prepared-mtoon-paired-bake-20261128.json)

UV Apply now moves the writable atlas of a standalone prepared-source Bake
while retaining the original material samplers and logical UV sets. It
transports the two coverage-weighted normal images through the old and new
Mikk frames, filters linear FLOAT Bake emission, and keeps editable layer
identities and FLOAT paint. The scaled and rotated Arc fixture checks both
directions at 2,704 texels and matches the filtered energy at each sample.
Cancel, ordered Save, Undo/Redo and Standard GLB recovery pass. The portable
re-import differs by one channel value out of 255. All 31 focused Release
cases pass. Synthetic OpenXR controller Scale and Apply also save an edited
atlas with both normal maps, the FLOAT Bake and the original source sampling.
The selected compute GPU now filters baked FLOAT emission. Arc handles
dense and compact native storage, including subnormal values and radiance above
the brush limit. The original fixture produces byte-identical projects and GLBs.
All 31 focused Arc Release tests pass, along with native DomeD Wayland export
and synthetic OpenXR export and UV Apply. The CUDA and ROCm kernels compile.
UV Apply now shares one device dispatch per batch for Bake color, alpha, ORM,
legacy emission, coverage, both tangent normal planes and optional FLOAT emission.
The scoped Arc oracle compares 4,096 varied taps bit for bit for both the
paired legacy-emission and single-normal FLOAT cases. The paired import
fixture produces the existing native project and both GLBs byte for byte.
All 31 focused Arc tests, native DomeD Wayland export, synthetic OpenXR
export and controller UV Apply, and the headless sanitizer reference pass.
The updated CUDA and ROCm kernels compile.
The selected device now also converts and encodes both filtered normals in the
new tangent frame. Integer binary64 arithmetic works on devices without native
FP64. The device checks handedness, frame conditioning and the 0.02-radian
packing error limit before the worker publishes the maps. Arc matches the
previous native project and both GLBs byte for byte. For a warm 512-square
synthetic paired-normal conversion, three runs give medians of 39 ms on Arc
including transfers and 92 ms on the previous scalar host path. All 31 focused
Arc tests, native DomeD Wayland export, synthetic OpenXR controller Apply and
the headless sanitizer reference pass. CUDA and ROCm Release applications
link, and both compute fixtures refuse execution without a usable device.
Editable paint layers use GPU filtering in bounded batches
with deduplicated source texels. Layer identity, visibility, opacity, masks,
common paint and independent FLOAT emission remain editable. The worker packs
the detached result into the native sparse tiles before publishing it.
All 40 focused Arc tests pass, including full-size paint-grid reduction.
On a warm synthetic 512-square layer, three runs gave medians of 65 ms for
the GPU path including staging and 64 ms for the host reference. The
paired reference project and both GLBs are byte-identical.
Bake UV Apply now uploads the source triangles and padding owners once.
It sends 12 bytes per destination texel for its triangle ID and barycentric
coordinates, down from 44 bytes for the expanded taps and frame address.
The device resolves the source atlas correspondence inside the Bake filter,
including holes in padding and the separate FLOAT-only pass. The traced
64-square paired fixture uploads 114,640 fewer bytes after counting the
new source triangles and padding. Its native project and both GLBs match
byte for byte. All 40 focused Arc tests, native DomeD Wayland export,
synthetic OpenXR export and controller Apply, and the headless sanitizer
reference pass. CUDA and ROCm Release applications link, and both compute
fixtures refuse execution without a usable device. When the resident staging
fits the worker budget, editable layers now upload only authored common tiles,
prepared color tiles, and packed FLOAT coefficients. The GPU resolves their
footprints and samples those tiles directly. Layers that need smaller staging
use the bounded GPU batch path. The paired fixture's editable-layer uploads
fell from 466,928 to 147,696 bytes, including source tables. Its native project
and both GLBs match byte for byte. All 40 focused Arc tests, native Wayland
export, synthetic OpenXR controller Apply and the headless sanitizer
reference pass. CUDA and ROCm Release builds link and refuse missing devices.
Mikk tangent generation and native field packing still run on the host.
Topology-changing transfer remains open.
[Paired Bake UV evidence](validation/prepared-mtoon-uv-bake-20261128.json)
[GPU Bake UV evidence](validation/prepared-mtoon-uv-gpu-20261128.json)
[Fused GPU Bake UV evidence](validation/prepared-mtoon-uv-map-gpu-20261128.json)
[GPU Bake tangent conversion evidence](validation/prepared-mtoon-uv-normal-gpu-20261128.json)
[GPU editable paint UV evidence](validation/prepared-mtoon-uv-layer-gpu-20261128.json)
[GPU Bake UV correspondence evidence](validation/prepared-mtoon-uv-points-gpu-20261128.json)
[GPU resident editable-layer evidence](validation/prepared-mtoon-uv-resident-gpu-20261128.json)

The preceding Arc sweep reached 29 MiB of workspace space and was held after
1,096 cases. Completed artifacts were moved to the local Media drive with
their hashes verified and their workspace paths preserved. The same sweep
resumed and finished with 1,430 passes and 13 failures out of 1,443 tests.
All eleven storage and hold-related failures passed in a separate rerun of
the frozen executable, along with one dependency. The source-paint budget
and sculpt allocation fixture corrections pass on the current candidate.
[Release sweep and retry evidence](validation/coupled-source-texture-gpu-20261128.json)

Dome Sculpt is an integrated authoring candidate. The isolated software
Release run for `662d889d` passed all 1,366 registered tests. The newer
controller attachment revision `eea22499` passed all 1,367 registered tests
in its combined Release run. It also has focused sanitizer results,
nested DomeD Wayland coverage, and synthetic OpenXR coverage on software GL
and Intel Arc A770. [Controller attachment validation](validation/vrm1-xr-attachment-20261127.json)
The later frozen prepared-colour revision `48952391` passed all 1,399
registered tests with zero skips. Its terminal status and JUnit hash are
recorded with the native Bake tangent validation below.

The subsequent combined Release run of `931bbe44` passed 1,404 of 1,406
tests. The held-contact fixture pressed the trigger after a grab-mode change
without waiting for that revision's surface. The new fixture holds the mesh
worker at that boundary and verifies that stale contact is refused. It then
waits for the current surface, retries the physical grip workflow, and checks
worker allocation failure, dependent Save refusal, exact source and history,
and successful retry. It passed 64 consecutive Release runs and the scoped
ASan/UBSan check. The color-cut job reached allocation boundary 56,576 before
the previous monolithic run timed out. The test now splits the dynamically
measured boundaries into eight disjoint cases with the same exact rollback
and retry assertions at every boundary. All 16 focused Release cases pass,
including all 56,683 cut allocation boundaries. Six ASan/UBSan runs cover
native publication, ordinary cut and the first and last 128 cut faults.
Synthetic OpenXR covers affine contact and focus cancellation on Arc and
llvmpipe and checks held color-cut isolation and Save on llvmpipe. The
combined Release run of `9292dfe3` finished with 1,430 passes and one
`bake-polygon-cage` failure at dependent Save. Three isolated retries of
that binary and one retry of the current CPU build passed.
[Held and cut regression evidence](validation/held-cut-regression-20261127.json)

The current texture-set shapekey revision `17367cb0` adds mixed-material
shapekey authoring and portable rigid VRM 1.0 accessory morphs. It restores
texture-set history written by earlier Scene40 builds that omitted nullable
live rig fields. [Texture-set shapekey validation](validation/texture-set-shapekeys-20261127.json)

Retained PBR texture sets now support shapekey authoring and sculpting,
including independently prepared normal maps. Each material keeps its
original raster, sampling coordinates and artist attributes as its
triangles move. Scene40 reopens the editable shape and its original material
history. Standard and Editable GLB carry per-corner morph normals and
tangents where the material requires them. Release and ASan/UBSan pass the
focused worker suite. Eight OpenGL fixtures pass on llvmpipe and Intel Arc,
nested DomeD Wayland covers Create and Undo/Redo, and synthetic OpenXR
reopens and renders the saved pose in both eyes. A fresh combined Release
run for `9db1ed93` finished with 1,368 passes and one artist-normal failure.
[Retained texture-set shapekey validation](validation/retained-texture-set-shapekeys-20261127.json)

Shapekey authoring now uses a geometric reference even at zero displacement.
Creating a key after UV edits and returning a key to rest preserve the
artist's normal and tangent offsets. Projects saved with the affected
independent-corner calculation reopen and resave byte for byte. Their old
targets stay exact when a new key is edited. The focused Release suite, 77
independent graphical checks on Intel Arc A770, and the synthetic OpenXR
accept, cancel and focus workflows pass. All seven selected tests also passed
in the exact-source ASan/UBSan build. The full Release rerun of `2d171233`
finished with 1,369 passes, two failures and four skipped dependents. The
resolution host test passed its isolated retry. The canonical ownership
fixture was updated to check the actual ownership budget. All nine tests in
the later focused run passed, including both regressions and the skipped
archive dependents.
[Artist-normal validation](validation/post-uv-artist-normal-20261127.json)

Bake now projects between active shapekey poses on retained PBR material
sets. Ray projection with AO, matching triangles and custom cages use the
posed geometry. Color and FLOAT emission resolve on the selected member's
original paint grid. Normal detail stores in its original material basis and
follows subsequent shape edits. Clear and Recall preserve the authored
shapes. Cold Open shares the original paint seed between live material fields
and their history. [Posed texture-set Bake validation](validation/retained-texture-set-posed-bake-20261127.json)

Surface Heat can now bind the editable polygon meshes behind retained
PBR texture sets, including their separate writable and normal-map grids.
Admission follows the actual immutable owners and counts shared rasters,
polygon histories and normal fields once. The viewport, picking and Bake
use the same evaluated surface when skin weights and shapekeys are active.
Native Save and Undo preserve the skin and the original material history.
Standard and Editable GLB and VRM 1.0 carry the skin when the portable
normal frame meets the angular limit in the active pose. Other poses stay
editable in the native project and export reports the frame mismatch.
The native worker, DomeD Wayland dialog and synthetic OpenXR controller
produce byte-identical binds at the same radius. The 16 focused native cases
pass in both Release and ASan/UBSan. An independent reader reconstructs all
four GLB fixtures from their skin and morph accessors within 0.06 micrometres.
[Retained texture-set skin validation](validation/retained-texture-set-skin-20261127.json)

Surface Heat can bind retained avatar parts and native accessories to the
same reference rig in one selected-mesh operation. Retained parts still
authenticate against a complete source instance. Native objects use their
own rest geometry. The two CC0 VRoid fixtures reproduce their independent
bind results in either selection order. Cancellation, ordered Save, cold
reopen, and one-step Undo/Redo retain the full scene. A VRM 1.0 reference
receiving its first skin in the batch can also establish the accessory's
original-joint link regardless of selection order. Twenty-three focused
oneAPI Release cases pass. Both mixed CC0 fixtures pass the headless sanitizer
reference and save byte-identically to Release. Synthetic OpenXR covers the
existing linked-accessory bind on Intel Arc A770. Nested DomeD Wayland verifies
the universal menu and default Cancel. The nested Apply input check timed out.
[Mixed-target binding validation](validation/surface-heat-mixed-targets-20261128.json)

The DomeD universal Scene menu now opens a native multi-object chooser using
the same hierarchy and selection as XR. Confirming the chooser preserves the
current active mesh if it is still selected. The Skin dialog exposes the batch
checkbox above the influence locks. The compact chooser keeps its confirmation
above the DomeD tray. Nested hardware Wayland passes keyboard and pointer
confirmation with exact bind, Save and Undo/Redo. Ctrl+W discards the pending
selection. Synthetic OpenXR contact and additive grip/trigger select
the native accessory alongside the retained part on both CC0 VRoid bases.
Both controller binds match the independent worker output byte for byte.
[Mixed-target frontend evidence](validation/surface-heat-mixed-frontends-20261128.json)

Surface Heat now searches for the nearest visible bone when the first seed
pass leaves a component unsupported. It applies the same seed radius and
handle eligibility, preserves exact distance ties, and completes seeding
before the weight solve. A folded accessory with a blocked closest ray now
binds to the two equally close visible bones. A shorter radius that reaches
only the blocked bone refuses atomically. The nested Wayland bind, ordered
Save, Undo and Redo match the native fixture. Release, the headless sanitizer
reference and the existing VRoid articulation suites pass. Eight prior
VRoid worker and OpenXR projects reproduce byte for byte.
[Visible seed validation](validation/surface-heat-visible-seeds-20261128.json)

Surface Heat now accepts editable retopology patches and their retained rig
origins. Admission counts the stable topology records and shared patch
owner before allocating a request. Plain and reflected, sheared source
workflows run from retopology Apply through Bake, bind, weight painting,
pose, and GLB export. Cold Restore recovers the original unbound patch
and Bake. The first bind matches across the native worker, DomeD Wayland,
and synthetic OpenXR on software GL and Intel Arc. [Retopology skin validation](validation/retopology-surface-heat-20261127.json)

Reapplying a changed native retopology patch now reprojects its editable
paint and Bake from the previous patch's rest surface. It carries the active
layer, hidden masks, physical emission and sub-byte baked emission coverage,
and reorients canonical baked normals for the new atlas. Skin and shapekey
data use the same world-metric rest correspondence. The previous patch and
its history remain available as a hidden object. Wire-only edits share the
existing raster and deformation owners. Touching a visible point on a patch
offset for Bake works before projection of the drag. The Release fixtures
cover plain and reflected/sheared reference placements, ordered Save,
late cancellation, Undo/Redo, native frame replay and GLB skin/morph export.
All 15 selected Release and seven ASan/UBSan tests passed. Nested DomeD
Wayland covers reopen, Move, Cancel and exact Save. Synthetic OpenXR
renders the replacement in both eyes on software GL and Intel Arc A770.
[Retopology reapply validation](validation/retopology-reapply-20261127.json)

Rig Restore and Shapekey Restore now preserve the replacement topology after
reapply. Apply reprojects each native historical checkpoint on the new atlas
with the checkpoint's own paint resolution, Bake and deformation. The rig
and shape history keeps its original order and shared earlier checkpoints.
Restore uses that checkpoint while keeping the current placement and any
later wire-only edits. Both operation orders pass after cold Open, including
ordered Save and Undo/Redo. Nested DomeD Wayland verifies Cancel as the
default Shapekey Restore confirmation and matches the saved native worker
output for Restore, Undo and Redo.
[Retopology Restore validation](validation/retopology-restore-20261127.json)

First Apply now transfers editable material sets from an undeformed native
reference to the new retopology patch. Each slot keeps its own paint
resolution, layer settings and Bake recipe. Transfers include baked maps
and supported static MToon roles. The source becomes the hidden guide with
its original materials intact. Faces that cross a sampled source material
boundary require a split before Apply. The check also covers unpainted
material slots. Later Apply uses the patch's own triangle ancestry.

The 34 selected Release tests and six strict ASan/UBSan cases pass. Nine
project and GLB outputs match across profiles. Nested DomeD Wayland builds
the first two faces with pointer gestures and exports two material slots
through the universal menu. Synthetic OpenXR renders both material sets in
both eyes on Intel Arc A770 and llvmpipe. All four worker and Wayland exports
pass Khronos validation with zero errors and warnings.
[First material transfer validation](validation/retopology-first-material-20261127.json)

First Apply also accepts native guides with active shapekeys or skin
poses. Picking and material assignment use the evaluated surface, while
paint still samples its original ordered triangle UVs. Baked normal maps
are reoriented between the placed tangent frames of the posed mesh and the
new patch. Static MToon roles use the posed geometry for their derivative
frames. The new patch captures the visible geometry. Its hidden guide
keeps the original rig, shapekeys, materials and pose.

The two fixtures place the visible surface beyond rest projection reach.
The reflected and sheared case combines active skin and morphs with a typed
MToon material. The 36 selected Release tests and eight strict ASan/UBSan
cases pass. Nine native files and GLBs match across build profiles. Nested
DomeD Wayland traces, applies, saves and exports the morph-only patch.
Synthetic OpenXR renders both material slots in both eyes on Arc A770 and
llvmpipe. Four GLBs pass Khronos validation with zero errors and warnings.
[Posed material transfer validation](validation/retopology-first-material-pose-20261127.json)

First Apply also transfers prepared PBR material sets from authenticated
polygon guides. It reads editable paint and prepared normal data on their
original grids, projects each slot onto the new patch, and keeps the original
material and Bake history on the hidden guide. The fixtures cover a real GLB
donor used for Bake, and a reflected, sheared guide with partial material Bake
coverage and FLOAT emission. The conversion checks the quantized destination
normal and refuses atomically if its material coverage cannot reproduce the
prepared direction within 0.02 radians.

All 44 selected Release and 11 strict ASan/UBSan tests pass. The two fixtures
compare 148 resolved normals and yield nine byte-identical native and GLB
files across build profiles. Nested DomeD Wayland traces both materials, applies
and saves the patch, and exports both paint and normal maps. Five GLBs pass
Khronos validation with zero errors and warnings. Synthetic OpenXR reopens
and renders the guide and patch in both eyes on Intel Arc A770 and llvmpipe.
Prepared MToon transfer and physical headset acceptance remain open.
[Prepared PBR transfer validation](validation/retopology-first-retained-20261127.json)

First Apply also samples an imported PBR object's original images directly.
The worker resolves per-role UVs and transforms, vertex colour and alpha,
metallic/roughness, occlusion and authored normals at hits on the evaluated
source surface. It writes a native Bake beneath the reprojected editable
layers and stores HDR emission as FLOAT. The native project keeps the exact
GLB, pose, layer history and placement on the hidden guide. The new patch
captures the visible geometry with a new writable atlas.

The reflected and sheared fixture uses an active morph, alternate texture
coordinates and a quad spanning both source triangles. The previous product
reproduces the missing Bake. The 45 selected Release and 12 strict sanitizer
tests pass, and five native and GLB files match across profiles. Nested DomeD
Wayland traces, applies, saves and exports the quad. Synthetic OpenXR renders
the original and the patch on Intel Arc A770 and llvmpipe. Khronos reports no
errors and advises that each patch export relies on runtime tangent generation
at this checkpoint. The following milestones cover explicit tangents and
prior Bake data.
[Imported PBR retopology validation](validation/retopology-first-imported-20261127.json)

Native single-material PBR exports with canonical Bake now write the actual
UV0 Mikk tangent as a GLB attribute. Static exports preserve the original
vertex order where possible and split vertices when their ordered corners
need different tangents. Morph exports carry the native normal and tangent
changes at each endpoint. A split duplicates the skin influences and morph
positions of its original rest vertex. Editable GLB reopens the original
mesh, layers and Bake exactly. glTF encodes tangent handedness on the base
attribute, so a morph
endpoint that reverses that sign requires a different portable representation.
[glTF morph target specification](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html#_morph_targets)

An independent GLB reader reconstructs the tangent at every corner of the
imported PBR patch. Its five exported texture roles keep the same image bytes.
A second fixture shares a vertex across opposite-handed
charts, with skin weights and two morph endpoints. Native DomeD Wayland
exports the attributed patch from the universal menu, and synthetic OpenXR
renders on Intel Arc A770 and llvmpipe. Reimporting the portable GLB data
and replaying it in stereo differs from the native patch by at most two
RGB levels per component. A 405,000-triangle static Bake writes all 203,401
tangents without splitting its regular chart. All 58 selected Release and
11 strict sanitizer tests pass. Khronos reports zero runtime-tangent warnings.
The two skinned GLBs retain the existing skin-node advisory.
Nonlinear shading between morph endpoints and full physical headset
acceptance remain open.
[Native Bake tangent validation](validation/native-bake-tangents-20261127.json)

First Apply now also accepts an imported PBR guide with an authenticated
Source8 Bake in the canonical Mikk and vertex-component representation.
The worker evaluates the original normal map in its placed derivative frame
and the Bake in the guide's current posed tangent frame. It resolves common
material coverage and independent FLOAT emission coverage into a new patch
Bake beneath the reprojected editable layers. The hidden guide keeps its
original GLB, pose, Paint8 payload and Bake recipe. The public Bake worker
can reuse that guide as a donor while retaining its material and normal owners.

The reflected and sheared active-morph control checks 86 interior samples,
84 with partial Bake coverage. The 60 selected Release and 12 strict
ASan/UBSan tests pass and generate five byte-identical native and GLB files.
Nested DomeD Wayland exercises tracing, Apply, Save and export from the
universal menu. Synthetic OpenXR reopens both projects and renders stereo
on Intel Arc A770 and llvmpipe. Five GLBs pass Khronos validation with zero
errors and warnings. Imported MToon, other independently prepared imported
normal or colour variants, and physical headset qualification remain open.
[Prior imported Bake validation](validation/retopology-imported-prior-bake-20261127.json)

Native MToon retopology now keeps a single projected image when Base and
Shade actually share their source image, sampler and effective coordinates.
This preserves the paint contribution in shadow across Apply and cold Open.
Roles with different wrapping, filtering or UV transforms retain independent
images. MToon 0 uses its shared texture transform. The viewport and the
portable material compiler use the same sharing rule as the worker.

The 15 selected Release and 11 strict ASan/UBSan cases cover static V0 and
V1, reflected affine placement and edits that rely on saved correspondence.
Six native patch GLBs pass Khronos validation with zero errors and warnings.
On the painted V0 patch, independently splitting Shade into a byte-identical
image changes 290 shadow pixels on Arc and 294 on llvmpipe. The unpainted
controls match exactly. Synthetic OpenXR reopens and saves both variants
exactly on both renderers. The earlier imported MToon 1 probe reproduced first
Apply dropping the typed material and became the regression for the next change.
[Shared MToon shading validation](validation/retopology-mtoon-shared-shade-20261127.json)

First Apply now transfers static imported MToon 1 to an editable native patch.
The worker evaluates the posed guide in metres and resolves the original
coordinates and transform for each texture role. Base and Shade keep genuine
image sharing. MatCap keeps its view-space sampler. The patch stores separate
normal textures for the authored MToon and Core PBR views, plus the Core PBR
colour, AO, metallic/roughness and emission images. Existing layers transfer
on the writable atlas. The hidden guide keeps its original asset and pose.

Fixtures cover a reflected and sheared active morph, hidden editable paint,
source vertex tint and authored UV1 used only by MToon. A changed patch can
Apply again and Undo to the previous material state. Native Save and Editable
GLB restore both material views and the ink. Intel Arc and llvmpipe produce
the same viewport on cold Editable reopen and render the ink when enabled.
DomeD Wayland covers Apply, Save and portable preview export. Synthetic OpenXR
replays the original and patch in stereo. All 18 focused Release and 14 strict
ASan/UBSan cases pass. The portable preview uses Core PBR. Khronos reports zero
errors and advises that its exported normals rely on runtime tangent generation.

Animated sampling, imported prior Bakes, combined vertex tint and colour ink,
and incompatible two-sided normal frames still require dedicated transfer
paths. Physical headset qualification remains open.
[Imported MToon retopology validation](validation/retopology-imported-mtoon-20261127.json)

Standard and Editable GLB now export a selectable MToon 1 material for
standalone static imported retopology patches whose projected normals share
the atlas basis. Core PBR stays the default material. Both materials use an
explicit shared tangent stream and keep their separate normal textures.
The MToon variant preserves the projected roles, genuine Base and Shade
sharing, MatCap and original emissive strength. Roughness and metallic strokes
affect the default material and preserve the typed textures. Editable GLB
restores the full native project. All 18 selected Release, 14 ASan/UBSan and
eight nested Wayland checks pass. Khronos validates 13 files with zero errors
or warnings, and nine typed materials pass their MToon schema. The selectable
material reimports without embedded authoring data and matches native MToon
within one 8-bit value in each synthetic OpenXR eye on llvmpipe and Intel Arc.
[Portable MToon retopology validation](validation/retopology-portable-mtoon-20261127.json)

The portable variant now compiles visible colour and material-relative
emission for the static atlas cases in which the filter error can be bounded.
It replaces shared Base and Shade with separate resolved images where ink
changes those roles differently. The typed emissive image uses the actual
native emission path and retains the authored strength. Core PBR export uses
its original independent material and Editable GLB retains the layers. The
compiler checks the full bilinear cells, including the native branch at zero
coverage and the change in slope when the shared shade contribution reaches
zero. All 18 selected Release and 14 ASan/UBSan tests pass. Seven nested
Wayland checks cover reopening the painted patch and exporting through the
universal menu. Khronos validated 19 files without warnings, and ten materials
pass the MToon schema. Package-free MToon reimport stays within two 8-bit RGB
levels in independent OpenGL and synthetic stereo on Intel Arc and llvmpipe.
[Painted portable MToon evidence](validation/retopology-portable-paint-20261127.json)

Painted retopology can now export that variant when the writable grid and
projected images use different resolutions. The compiler checks each interval
between the texel centers of the current source, paint and exported images.
The HDR preview reads the native material-relative coefficients from the
writable grid, and the lower-strength preview keeps the native derived
emission and coverage images. Two actual imported patches use a 64-pixel
writable atlas and 128-pixel role textures. The independent reader checks
16,637 UV samples per file, including 4,080 painted samples. Standard GLB
preserves the default Core PBR image bytes. Editable GLB keeps the live
mixed-resolution project and layers. All 20 selected Release and 16 ASan/UBSan
tests pass, along with seven nested DomeD Wayland checks. Khronos validates 13
GLBs without warnings. Reimported MToon stays within two 8-bit levels of the
native view in independent OpenGL and synthetic stereo on Intel Arc and
llvmpipe. The twelve previously qualified aligned-grid GLBs are byte-identical.
Active deformations, animated sampling, cutoff-crossing alpha, absolute
emission, physical Bake, typed VRM and physical headset acceptance remain
required.
[Mixed-resolution portable MToon evidence](validation/retopology-portable-mixed-20261127.json)

Retopology patches with a native writable atlas now use the same resolution
dialog and XR controls as other native painting meshes. The tested patch
starts at 64, reaches 256 through the controller and 512 through the desktop
worker, and keeps its 128-pixel projected textures, topology, hidden guide,
and paint layer identities. Every authored texel, including hidden paint,
survives enlargement and the tested reduction back to 64. The previously
qualified mixed-resolution exporter now measures upsampled maps on the actual
mesh UV triangles, including cells intersecting chart edges. Unused atlas
texels no longer determine the error bound when the writable grid is larger
than the projected source. Standard GLB keeps the two independent materials.
Editable GLB retains the full 512-pixel project. All 23 selected Release and
17 ASan/UBSan tests pass. Twelve nested DomeD Wayland checks and twelve
synthetic controller checks on each renderer reproduce the exact 256-pixel
project through Apply, Save, Undo and Redo. The software controller run passes
with a pause after each durable Save. Six GLBs pass Khronos validation, and
512-pixel MToon reimports match native stereo within two 8-bit values on Arc
and llvmpipe. Painted resampling has been qualified on the CPU build.
[Retopology paint resolution evidence](validation/retopology-paint-resize-20261127.json)

The same worker now resizes native canonical Bakes on standalone meshes and
retopology patches. Enlargement copies every baked texel and independent FLOAT
coefficient. Reduction area-filters the common material and tangent-vector
values by coverage, and filters FLOAT legacy, absolute and coverage coefficients
separately. It checks the original cells and their composed paint overlay before
publishing. The reduction fixtures preserve RGB8 emission and FLOAT coverage
below one byte and reject a reduction that would lose sharp normal detail.
The imported PBR patch grows from 64 to 256 with exact baked normals, material
channels, FLOAT values, hidden paint and original guide. Standard GLB carries
its explicit tangents. Editable GLB restores the full resized project. All 25
selected Release and 19 ASan/UBSan workflows pass. The exact resized project
matches the desktop and controller saves through Apply, Undo and Redo. Six
GLBs pass Khronos validation. Package-free Core PBR reimport matches the native
stereo view within two 8-bit levels on Intel Arc and llvmpipe.
[Canonical Bake resize evidence](validation/retopology-bake-resize-20261127.json)

**Resize active set** now also resizes a canonical PBR Bake on one native
material slot. The selected slot keeps its face domain and Bake recipe. The
fixture enlarges the second slot from 128 to 256 and checks each baked and
authored paint cell, including hidden layers and FLOAT emission. Reducing the
fixture back to 128 restores the original baked texels and FLOAT coefficients.
The primary RGB8 Bake can also resize independently. Budget refusal and
Cancel preserve the original project. Ordered Save, cold Open, Undo and Redo
agree byte for byte across the native worker, DomeD Wayland and synthetic
OpenXR on Intel Arc A770 and llvmpipe.

All 27 focused Release and 20 strict ASan/UBSan cases pass. Standard and
Editable GLB carry each material's own faces, texture dimensions and explicit
tangents. Both exports and the package-free copy pass Khronos validation with
zero errors and warnings. The package-free reimport differs from the native
view by at most one 8-bit RGB level in both eyes.
[Per-material Bake resize evidence](validation/texture-set-bake-resize-20261127.json)

Native MToon material slots now resize their writable paint and canonical
Bake while their independent base, shade, normal and emission roles keep
their original image and sampler owners. The same applies to independent
Core PBR images on native UV0. Enlargement preserves whole authored paint
cells. Reduction checks the original hidden and visible layers, and the
worker checks the composed paint and coverage in both native color views
when the Bake or layers carry different PBR colors. The baked fixture grows
from 128 to 256 and reduces back to the original Bake coefficients. The
painted fixture grows from 64 to 128 while its varying shared shade, base and
emission sources stay at 64.

All 29 focused Release tests and three strict ASan/UBSan workflows pass.
Wayland and synthetic OpenXR produce byte-identical baked project saves after
Apply, Undo and Redo. The Standard and Editable GLB files pass Khronos and
pinned MToon 1.0 schema checks. Standard GLB and package-free imports match
the native rendered fixtures within one 8-bit component on Intel Arc A770
and llvmpipe. The painted export keeps identical cutout pixels and 35 picking
decisions on each renderer. Source-authority and independently prepared paint
grids, larger assets, GPU resampling and physical device acceptance remain
open. Standard export of other source-role combinations still needs its own
portable representation.
[Native MToon grid resize evidence](validation/texture-set-mtoon-resize-20261127.json)

**Paint resolution** now also resizes the original writable atlas of a native
mesh whose display UVs were edited with **Keep Paint**. The new raster uses
the retained corner coordinates, and the display mesh, UV history and Bake
recipe keep their owners. The fixture grows from 128 to 256 with exact hidden
paint, authored normal samples and FLOAT emission. A second display UV edit
captures the 256-pixel writable grid while Restore still recovers the original
128-pixel source. Both canonical and authored-normal Bakes are covered.
The authored-normal fixture cold-opens, reduces to the original normal
samples, and can Bake again on the new writable grid. A direct 128-to-1024
probe also succeeds under the normal desktop worker budget.

All 23 focused Release tests and three strict ASan/UBSan workflows pass.
The nested DomeD Wayland dialog and synthetic OpenXR on Intel Arc A770 and
llvmpipe save the same project after Apply, Undo and Redo. Standard and
Editable GLB carry distinct display and paint UVs with explicit tangents.
The native fixture and its package-free export match exactly in 10,368
visible framebuffer pixels on both renderers. The three GLBs pass Khronos
validation with zero errors and warnings.
[Retained native UV grid resize evidence](validation/native-uv-grid-resize-20261127.json)

**Paint resolution** also works on the active prepared PBR slot of a retained
polygon mesh. The writable raster and Bake material planes change size while
the independent normal field, sampling coordinates, and neighboring slot
keep their original owners. Bake projects material and normals on their own
grids. Clear Bake restores the inherited detail at the chosen paint size.
The two native fixtures cover matching and split UVs, hidden FLOAT paint and
masks, cancellation, ordered Save, cold Open, and exact Undo and Redo.
A separate Document probe resizes the split-UV slot to 1024 pixels and
cold-opens it with the original 64-pixel normal field intact.

All 21 focused Release tests and four scoped ASan/UBSan workflows passed.
The DomeD universal menu and synthetic OpenXR on Intel Arc A770 and llvmpipe
produce byte-identical project saves through Apply, Undo, and Redo. Standard
GLB exports the changed slot at 128 pixels for color and 64 for its normal
map, including explicit tangents and a separate normal UV stream in the split
case. Editable GLB restores the exact scene after resize and rebake. Khronos
reports zero errors and warnings on all ten exports.
[Prepared polygon grid resize evidence](validation/prepared-grid-resize-20261127.json)

Native polygon slots with inherited vertex normals now resize before or
after their first Bake. The first Bake uses the chosen material size.
Existing baked normal pixels and binary coverage keep their original raster,
including when the material returns to the same size. Partial rebake writes
each plane at its own resolution and keeps missed normal pixels. Clear Bake
restores vertex normals and any inherited color Bake at the chosen paint
size. Native Append keeps the normal image while updating the donor reference.
The worker refuses a reduction that would erase newly baked color edges.

All 24 focused Release tests and four scoped ASan/UBSan workflows passed.
The fixtures cover plain and reflected, sheared placements, exact cold Open
and history, and a 1024-pixel material grid with its original 64-pixel normal
image. Nested DomeD Wayland and synthetic OpenXR on Arc A770 and
llvmpipe match the native worker saves. Standard and Editable GLB keep
byte-identical normal PNGs through resize, with explicit tangents. Khronos
reports zero errors and warnings on six exports.
[Native polygon grid resize evidence](validation/native-polygon-grid-resize-20261127.json)

Paint resolution now runs authored layer filtering and Bake reduction on the
selected oneAPI, CUDA, or ROCm backend. Bounded GPU batches filter sRGB,
linear material and normal bytes, masks, secondary PBR color, and FLOAT
emission. Exact whole-cell enlargement copies authored data directly.
Host reconstruction checks, source identity, cancellation, and history
still decide whether the worker can publish the detached result.

The CPU Release suite passed 24 selected tests. Arc A770 passed those tests
and a missing-device refusal. Identical input projects yielded byte-identical
results across bilinear enlargement and area reduction. Real Level Zero
traces also record the kernel during Wayland and synthetic OpenXR edits
whose saved endpoints match the CPU reference. CUDA and ROCm built the
native app and both passed missing-device refusal. A 1024-to-512 diagnostic
matched across CPU and Arc using a 256-million-work allowance. The normal
128-million allowance refused that fixture. Broader source models, sustained
production performance, positive AMD and NVIDIA execution, and physical
headset qualification remain open.
[Paint grid compute validation](validation/paint-grid-compute-20261127.json)

The native worker now checks identical stored paint cells before decoding or
reconstructing their contributions. They still count toward the RMS sample
total. Different cells retain the full quality check, including hidden
values, masks, secondary PBR color and FLOAT coverage and radiance. The
1024-to-512 native polygon case now uses 98,408,870 work units within the
existing 128-million limit. CPU and Arc save the same project as the
previous higher-budget reference, including its separate 64-pixel normal
Bake. A varying control preserves every reported maximum and RMS error and
still refuses a zero-tolerance reduction.

The current Release builds pass 24 focused tests on CPU and 25 on Arc,
including the default worker's large reduction, cold Open and exact
Undo/Redo. Four scoped strict ASan/UBSan workflows pass. Nested DomeD
Wayland and synthetic OpenXR both apply the 1024-to-512 change through
the normal UI and save identical states after Apply, Undo and Redo. Level
Zero traces record 272 paint-grid kernel submissions in each workflow.
CUDA and ROCm both build and pass missing-device refusal. The initial full
CPU Release attempt for `b73fd2df` stopped in compilation. Physical headset
tests and GPU execution on AMD and NVIDIA hardware remain open.
[Native paint reduction validation](validation/paint-grid-production-budget-20261127.json)

Overlay reconstruction now resolves the raster owner once and blends only
channel groups that contribute at that texel. An absent Bake and empty
layer tiles no longer charge full composition work. A 1024-to-512 reduction
with varying FLOAT paint across the whole atlas and a localized hidden mask
now uses 119,555,523 work units, down from 168,052,163. CPU and Arc produce
the same saved project and exact error measurements as the previous
higher-budget run. Zero tolerance still refuses the genuinely varying
input and preserves both layers. This revision's two-dense-layer case requires
152,285,322 work units on the comparison fixture.

The focused Release runs pass 31 CPU and 32 oneAPI tests, including native
Bake, GPU paint-plane comparison and VRM expression rendering. Five strict
ASan/UBSan workflows pass. Direct comparisons against the previous overlay
sampler match over 43 million float coefficients bit for bit across dense
paint, legacy and FLOAT Bake, and independent PBR and MToon views. Native
Wayland and synthetic OpenXR apply, undo and redo the same dense reduction
on Arc with exact project saves. CUDA and ROCm build and refuse absent
devices.
[Dense paint reduction validation](validation/paint-grid-dense-20261127.json)

Native layer reduction now checks the stored bytes once per layer and
omits filtering for common channels that hold their default values
throughout. Raw values remain independent of coverage, including a
nonzero metallic value with zero coverage. Independent PBR color and
FLOAT emission retain their filtering and fallback rules. Default
channels contribute the original number of samples to the reconstruction
RMS. The selected CPU or GPU backend still performs the authored filtering.

The 1024-to-512 reduction of two fully dense layers now uses 110,482,752
work units with the second layer hidden and 127,523,392 with both visible.
Both are within the existing 128-million limit. CPU and Arc results
match the previous higher-budget projects and all error measurements.
Native Wayland and synthetic OpenXR confirm exact Apply, Save, Undo and
Redo with both layers visible. The focused Release runs pass 31 CPU and
32 oneAPI cases. Five strict ASan/UBSan workflows pass. CUDA and ROCm
build and retain their missing-device refusals.

The first frozen `b73fd2df` full Release attempt stopped because two
paint-sampling tests included a header that lacked the declaration of
`SourceMaterialBindings`. Commit `a2646a28` supplies it. Both affected
test sources compile and the resumed frozen all-target build completed.
Its harness looked for the app in the old compiler-cache directory after
the sandbox closed. The corrected harness runs all 1,438 registered tests
against the completed build under `ds-full-release-paint-ctest-20261127.service`.
[Two dense paint layers validation](validation/paint-grid-channel-filter-20261127.json)

FLOAT paint tiles now store each constant channel once and retain all bits
of varying channels. Coverage remains independent of legacy brightness
and physical radiance, including below one byte of coverage. Painting,
resampling, retopology, Bake, render staging and the native archive use
the same immutable tile values. The original FLOAT wire layout still
round trips byte for byte. Retention and archive preflights charge the
actual packed owners.

The native brush now authors all 4,096 tiles of a 2048-pixel FLOAT field
within the existing 128 MiB per-field limit. The fixture retains 75,694,080
bytes, compared with 176,160,768 bytes in the previous dense layout.
Undo and Redo restore the original tile owner. Ordered Save and cold Open
reproduce the project bytes on CPU and oneAPI. Native DomeD Wayland and
synthetic OpenXR save the same full-size project through the application.
After cold Open, a second stroke with different radiance changes four
tile owners. Undo and Redo restore the exact before and after owners.
Independent preview checks compare 16,777,216 physical radiance and coverage
values on llvmpipe and Intel Arc, with maximum relative error below
`6e-8`. The ordinary viewport draws without a production readback. The
focused Release runs pass 34 CPU and 35 oneAPI cases, and six strict
ASan/UBSan workflows pass.

[Full-size FLOAT paint validation](validation/paint-emission-fullsize-20261127.json)

The native texture-set editor now reduces the same 2048-pixel FLOAT layer to
512 within its default budgets. Immutable tiles prove which radiance lanes
are constant across the full source. The filter carries those values exactly
and still averages varying coverage. The resident raster uses one face word
per cell to represent both ownership and coverage. Admission charges the
resident source and the largest simultaneous filter or raster allocation.
Reconstruction still counts every sample and measures all changing values.
The one-visible-layer overlay associates emission directly when no Bake is
present.

CPU and Arc both use 110,111,176 work units, down from 241,958,472 on the
previous diagnostic. The charged peak is 260,438,756 bytes on CPU and
266,210,782 bytes with the Level Zero filter. Arc submits 256 kernel batches.
The complete native project and all reconstruction errors match the previous
high-budget run. At this checkpoint the 1024 result also matched exactly under
diagnostic limits, with 138,416,608 work units.

Nested DomeD Wayland uses the universal menu and FLTK dialog to verify Cancel,
Apply, Save, Undo and Redo. The synthetic runtime drives the normal OpenXR
controller palette through Apply, Save, Undo and Redo on Intel Arc and checks
rendered panels in both eyes. Both workflows reproduce the original and
resized native projects byte for byte.

The focused Release runs pass 34 CPU and 35 oneAPI tests. Six strict
ASan/UBSan workflows pass. The independent overlay comparison matches
189,584,160 FLOAT coefficients bit for bit across five fixtures. CUDA and
ROCm compile the updated filter kernel. Their full application builds were
in progress at capture. The all-target Release build for this exact product
revision started under `ds-fullsize-reduce-all-release-20261127.service`.
It will run the full suite after the earlier frozen sweep exits.
[Default full-size reduction validation](validation/paint-grid-fullsize-reduce-20261127.json)

Present common paint tiles with untouched bytes now share one immutable
owner. Archive presence, FLOAT coverage and the legacy fallback are preserved.
A local color stroke detaches the common tile only where its bytes change.
Cancel and Undo restore the original owner. Cold Open reuses the shared tile
and reproduces the original native wire bytes. The fixture's retained field
bytes fall from 75,694,080 to 16,973,824. The OpenGL preview uploads one common
tile for the 4,096 FLOAT tiles and uses 369,200,128 bytes, down from
436,243,456. The independent preview passes all 16,777,216 FLOAT comparisons
on llvmpipe and Intel Arc.

The 2048-to-1024 reduction of this layer fits the unchanged limits with
118,493,664 work units and a charged peak of 250,594,788 bytes on CPU and Arc.
The 512 result remains exact. Both destination projects and all reconstruction
errors match the historical diagnostic results. The mixed dense color/FLOAT
fixture still needs 272,639,306 work units and 309,315,036 bytes for 1024.
Its layer filtering and quality phase accounts for 134,222,082 work units.
The second dense layer reaches the field-retention guard. Mixed full-size
stacks and physical headset acceptance remain open.

The adjacent preview regression exposed a slot-retention bug after a GPU
fence finished. The fixture reproduces the failure on `ab918a1f` by completing
the first four resolves before adding a fifth object. The planner now keeps
native input owners for all selected objects while it stages a new resolve.
The real GL test verifies one GPU-side buffer copy, one upload for the new
slot, and exact later resolves for each old input without reuploads.

Nested DomeD Wayland and synthetic OpenXR complete Apply, Save, Undo and Redo
at 1024. Each runs the selected Arc kernel and writes the same native project.
The optimized builds pass 37 focused CPU tests and 38 oneAPI tests. Six native
ASan/UBSan workflows pass. The current CUDA and ROCm application builds both
pass the missing-device regression. Positive NVIDIA and AMD execution and
physical headset workflows remain open.
[Shared common paint validation](validation/paint-grid-fullsize-half-20261127.json)

Retopology reapply now works on native multi-material accessories attached
to original VRM 1.0 joints. The replacement keeps its avatar hierarchy and
the material of each surviving single-material face. Each paint and Bake
field samples its own material slot. Rig and Shape Restore preserve the
replacement patch, and a restored linked shape follows the avatar's live
pose. Both VRM output modes emit the original humanoid joints. Editable VRM
also keeps the hidden guide needed to reopen the retopology workspace.
Reapply with imported material grids and retained source adapters remains open.
The 21 selected Release tests cover the linked workflow and related
authoring, Bake recipe, and worker regressions. Three focused ASan/UBSan
tests pass, and both profiles produce the same six project and export files
byte for byte. Nested DomeD Wayland matches the linked Shape Restore and
Undo/Redo results exactly, and synthetic OpenXR renders the linked pose on
llvmpipe and Intel Arc A770. Both exports pass the official VRM schemas and
Khronos validation with zero errors. Khronos reports eight warnings per
export for combined material extensions and transformed skinned nodes.
The frozen `71e3e6df` Release suite completed with all 1,380 cases passing.
Its terminal status and JUnit hash are included with the later
[MToon UV milestone evidence](validation/mtoon-static-normal-uv-20261127.json).
[Linked retopology validation](validation/retopology-linked-skin-20261127.json)

Wire-only edits in the affine retopology workspace keep the original local
surface, placement, atlas, and prepared normal owners. Apply transforms only
new or moved wire points back into the local frame. This preserves authored
shading through reflection and shear. When a mixed-material quad changes
shape, surviving triangles keep their material slots by stable corner
identity even if their centres cross the previous seam. A changed diagonal
that crosses two existing slots requires an explicit material boundary.
All 13 focused Release tests and four ASan/UBSan workflows pass. The three
native verification files match across both profiles. Synthetic OpenXR
reopens the prepared project with identical before and after RGB in both
eyes on llvmpipe and Intel Arc A770.
[Affine and material-corner validation](validation/retopology-prepared-affine-20261127.json)

Retopology can turn a quad's existing triangulation diagonal into an
editable seam. In Place Points mode, select both endpoints and choose
**Seam edge**. The patch keeps the original vertices, pins and first face
ID. The second triangle receives its own stable ID and records which
quad it came from. A wire already on the diagonal keeps its edge ID.
Both triangles retain their material slots and editable paint after one
moves across the former boundary. The opposite diagonal still requires
the material boundary to be resolved first.

The plain and reflected, sheared fixtures cover the split, Move, draft and
document Undo/Redo, ordered Save, cold Open, and Standard and Editable GLB.
The native archive accepts both the original topology records and records
with split provenance. The nested DomeD Wayland test selects the diagonal
in the canvas and applies it through the universal menu. The saved file
matches the worker reference byte for byte. Synthetic OpenXR reopens the
plain and affine projects with both colours visible in each eye on Arc
A770 and llvmpipe. Both GLB modes in both fixtures pass Khronos validation
with zero errors or warnings. The 45 selected Release and seven ASan/UBSan
cases pass, with nine project and GLB files identical across both builds.
[Material seam validation](validation/retopology-material-seam-20261127.json)

**Subdivide edge** creates an editable midpoint on an existing retopology
edge. The original ID stays on one half and both halves keep the seam flag.
Incident triangles split in place. Incident quads use their existing
triangulation and keep connected faces on both sides of the new midpoint.
The DomeD universal menu enables the command for two connected points. In
XR, the edge sector shows **Subdivide edge** when those points share an edge.

Apply resolves new triangles to the prior material side
using their midpoint and corner ancestry. Both material slots and editable
paint survive repeated subdivision, moving the seam across its old location,
and subdividing again after a cold Open. The two native fixtures cover
plain and reflected/sheared placements, controller dispatch, desktop
editing, ordered Save, Undo/Redo, and Standard and Editable GLB. The
nested DomeD canvas and universal menu save the same result as the worker.
Synthetic OpenXR reopens and renders both colours in both eyes on Arc A770
and llvmpipe. Khronos reports zero errors and warnings for all four GLBs.
All 47 selected Release tests and nine ASan/UBSan tests pass. The 11 native
project and GLB outputs match byte for byte across both builds.
The new full Release run for `0432e1a3` is queued behind the earlier
integrated suite as `ds-retopology-subdivide-combined-release-20261127.service`.
[Edge subdivision validation](validation/retopology-subdivision-20261127.json)

Retopology Apply now retains paint, baked material roles and deformation
when a moved patch exceeds the ordinary 20 cm projection range. When the
spatial query misses, Apply uses the old triangle's stable corners and
the interpolated parents of any new subdivision midpoint. It checks the
actual rest-corner order, the source material slot and the placed facing
before using this correspondence.

The plain and reflected/sheared prepared fixtures move 72 cm and subdivide
a boundary. The independent consumer verifies 5,854 normal samples, with
2,990 at zero material coverage, and a maximum direction-vector difference
of 0.00504. The transported skin weights agree exactly in these fixtures,
and the largest world-space shapekey-delta error is under seven nanometres.
A separate two-slot MToon fixture exercises the same fallback for typed
base, shade, normal and other roles plus editable paint. Ordered Save,
cold Open, Undo/Redo and Editable GLB retain the native results.
Synthetic OpenXR reopens and saves the moved prepared patch in both eyes
on Arc A770 and llvmpipe. Khronos reports zero errors in all four outputs
and a skinned-node hierarchy warning in the two prepared GLBs. All 50
selected Release tests and seven ASan/UBSan workflows pass, with ten native
and GLB files identical across the two builds.
[Retained correspondence validation](validation/retopology-retained-fallback-20261127.json)

Geometry-changing retopology now transfers native single-material prepared
normal fields. The worker uses the original placed tangent frame and
rebuilds the frame on the replacement. It samples the PBR and toon normal
images in their original coordinates, including across a retained UV edit.
The normal transfer uses its own coverage. Colour, roughness, emission and
editable paint layers follow the writable grid. The old patch holds its
original authoring state and the replacement has a replayable prepared bake
on its new atlas. An already cleared Bake stays cleared after Apply.
Prepared imported material sets still need their own transfer adapter.
All 19 selected Release tests and four ASan/UBSan workflows pass. The six
native project and Editable GLB files match across both builds. The two
fixtures compare 5,651 placed
texels, including 2,739 where material coverage is zero. The maximum
direction-vector error is 0.00672. Both Editable GLBs pass Khronos validation
with zero errors and warnings. Synthetic OpenXR reopens and renders the
changed prepared patch on llvmpipe and Intel Arc A770.
[Prepared geometry validation](validation/retopology-prepared-reproject-20261127.json)

Changed native retopology preserves independently resolved PBR colour when
the patch has a single native material and an identity vertex-colour field.
Bake can create this state when the source has authored glTF `COLOR_0`.
Apply certifies the replacement atlas and then filters both the common and
resolved colour planes using the same rest correspondence and coverage.
Hidden colour layers stay editable with their original IDs, opacity and
visibility. The previous patch keeps its original prepared owner, and a
cleared Bake stays cleared.

The ordinary Move fixture and the reflected, sheared fixture with a 72 cm
move and an edge subdivision pass ordered Save, cold Open and Undo/Redo.
Standard GLB embeds the exact resolved PBR texture as its base colour.
Editable GLB restores the native editing state.
Khronos reports zero errors and one generated-tangent warning per export.
Nested DomeD Wayland verifies reopen, Move mode, Cancel and exact Save.
Synthetic OpenXR compares the resolved Bake with a common-colour control
in both eyes on llvmpipe and Intel Arc A770. All 52 selected Release tests
and five ASan/UBSan workflows pass. Ten native project and GLB files
match byte for byte across both builds. A full Release sweep of `48952391`
is queued behind the earlier edge-subdivision sweep. Prepared imported
material sets still need their transfer adapter.
[Prepared colour validation](validation/retopology-prepared-color-20261127.json)

Native retopology can now retain independently prepared colour and portable
baked normals together. **Convert to portable normals** is available when
the patch has a native identity colour field and a canonical Bake. The
conversion records the original canonical normals and their coverage and
leaves the live PBR and common colour planes, editable layers and colour
receipt intact. Preparing the normals first and then baking resolved colour
also produces an editable pair of fields.

Apply rebuilds both owners against the replacement geometry and samples
the old PBR and toon normals independently of material coverage. A cleared
Bake stays cleared, and its durable preparation owners reopen. Standard GLB
contains the exact resolved base colour with explicit tangents and a normal
map. Editable GLB restores the complete authoring state. All six GLBs pass
Khronos validation with zero errors and warnings. Nested DomeD Wayland
dispatches conversion through the universal menu and saves the same
project as the native worker. Synthetic OpenXR compares colour and normal
controls independently in both eyes on software GL and Intel Arc A770.
The 55 selected Release tests and six ASan/UBSan workflows pass with 25
native and GLB files matching across both builds. Non-identity colour
fields and imported material sets still need transfer support.
[Combined colour and normal validation](validation/retopology-color-normal-20261127.json)

The UV editor now keeps the original sampling grids for native patches
that combine identity-colour preparation and portable baked normals.
Repeated edits change the displayed UV layout while sharing the exact
original colour image, editable tiles, Bake and normal-frame owners.
Save/Open, Undo/Redo and Restore retain both fields. Rebake updates the
two roles through their retained coordinates. Retopology Apply after a
cold Open projects the retained fields onto the replacement atlas,
including after an out-of-range move and edge subdivision.

Standard GLB carries the edited UV layout alongside the original ordered
colour and normal coordinates. Synthetic OpenXR draws byte-identical RGB
in both eyes before and after the UV edits on software GL and Intel Arc.
The nested DomeD test used the universal menu and pointer, confirmed Apply
was visible at 1280×800, and reopened the saved edit. All six GLBs pass
Khronos validation with zero errors and warnings. The 61 selected Release
tests and eight ASan/UBSan tests pass. The two fixtures generate 24 matching
native and GLB files across both build profiles. Native non-identity fields
and imported material sets still need their own transfer paths.
[Combined retained UV validation](validation/retopology-color-normal-uv-20261127.json)

Native identity-colour retopology patches with portable baked normals can
now export physical emission in Standard and Editable GLB. An HDR Bake and
subsequent physical paint share the retained writable grid with prepared PBR
colour. The normal map keeps its separate sampling grid and the edited UV0
layout remains available. Standard GLB includes the exact FLOAT field and
native project with a portable emissive texture and strength. Editable GLB
preserves the same native authoring state and offers 256, 512 and 1024 pixel
portable emission. The Standard reader rejects a rehashed package that
substitutes the base-colour UV set or borrows the normal map as base colour.
Project Info can now read the native HDR scene and its Bake envelope.

All 18 selected Release cases pass, including 69 controller checks for
export, cancel, reopen and ordered Save. The focused strict ASan/UBSan run
passes with leak detection and produces three byte-identical files against
Release. Standard export bytes match between the native worker, nested
DomeD universal menu and synthetic controller. The Wayland and controller
512-pixel Editable outputs also match. All four worker and Wayland GLBs
pass Khronos validation with zero errors and warnings. The native project
renders in both eyes in synthetic OpenXR on Intel Arc A770 and llvmpipe.
The earlier `0432e1a3` Release sweep passed all 1,394 tests. The full sweep
of this milestone (`931bbe44`) is queued behind the still-running `48952391`
sweep. Imported prepared sets, non-identity colour fields and physical
headset acceptance remain open.
[Retained HDR validation](validation/retopology-color-normal-hdr-20261127.json)

Changed native retopology now transfers static MToon 0 and 1 images per
material slot. The worker samples each slot's previous rest surface with
the authored texture transform, wrapping and color encoding. The replacement
keeps editable paint and independently rasterized typed roles, with MatCap
preserving its original image and view coordinates. Typed normal detail
uses the placed source and replacement derivative frames. A material whose
front and back directions cannot share the same target map fails before
publication, as do animated roles that need a live sampling adapter.
Ordered Save, cold Open and Undo/Redo round-trip the native material fields.
Editable GLB retains the independent ink overlay. Standard GLB carries both
typed materials in the export control without that overlay, and an unsupported
painted Standard export preserves the existing output. All 36 selected
Release tests and five ASan/UBSan workflows pass. The ten new native and
GLB verification files match byte for byte across both builds. Official
MToon 1 schemas and Khronos report zero errors on all four GLBs. Khronos
reports generated tangent space on the normal-mapped primitive. Nested
DomeD Wayland covers reopening, Move,
Cancel and exact Save. Synthetic OpenXR reopens and renders the before and
after projects on Intel Arc A770 and llvmpipe. Imported prepared texture sets,
live UV animation transfer, and broader portable painted MToon remain open.
[Typed MToon retopology validation](validation/retopology-typed-material-20261127.json)

Standard and Editable GLB now carry explicit tangents for static native
MToon 1 normal maps when the placed vertex frames reproduce the viewport's UV
derivative frame throughout each triangle. The exporter checks interpolation
and handedness, including on mirrored UVs and under positive shear. It keeps
the original normal image and scale. Each material primitive only receives
its own tangent stream, so an adjacent canonical PBR Bake can coexist with
a toon material that still needs client-generated tangents. Reflected node
placement, transformed or rotating normal UVs, deformation, and incompatible
smooth frames retain the existing implicit export path. The native project
keeps the original material and geometry in either export mode.
All 41 distinct Release tests and four ASan/UBSan workflows pass, with
22 native and GLB artifacts byte-identical between builds. The independent
reader measured a maximum direction-vector error of 7.57e-7 over 6,120
front and back comparisons. Khronos and the official MToon schemas report
zero errors on 18 GLBs. The 14 explicit-tangent exports, including both
retopology placements from the preceding milestone, report zero warnings.
Synthetic OpenXR renders the native and Editable GLB reopen identically
on Intel Arc A770 and llvmpipe, with identical saved project bytes.
[Portable MToon tangent validation](validation/mtoon-portable-tangent-20261127.json)

Portable static MToon 1 normal maps now keep authored rotation, scale,
offset and mirroring through the Standard and Editable GLB writers. The
compiler places the post-transform coordinates in an independent glTF
accessor and derives the tangent frame from their actual Jacobian.
It preserves the normal image, sampler and strength and keeps other roles
on their existing domains. Different material transforms split shared
vertices when needed. The Standard file reimports through the native asset
worker with both original role images, tangent attributes and alternate
coordinates. A UV0 override with an identity transform uses the existing
UV0 accessor. Animated transforms, insufficient coordinate precision and
uncertifiable shading frames keep their existing implicit export path.
All 41 selected Release tests and four ASan/UBSan workflows pass. The 35
native and GLB outputs match byte for byte across both builds. All 28 GLBs
pass Khronos and the official MToon schemas with zero errors. The 22
explicit-tangent GLBs have zero Khronos warnings. Synthetic OpenXR compares
the native two-material project with its Standard GLB re-import on Arc A770
and llvmpipe. All four stereo images are within two 8-bit RGB levels. A
neutral-map control changes more than 112,000 RGB components in each eye.
The full Release regression for frozen product `8ba3c55d` finished with
1,387 passes and one host resolution-quality harness failure. The same
binary passed three isolated retries. The fixture now tracks release and
re-arm by generation, so arming the next request preserves a release the
old worker has yet to observe. Ten current Release runs pass a control
that forces this ordering and then exercises the real worker. The next
frozen combined Release build has started.
[Resolution quality gate evidence](validation/resolution-quality-gate-20261127.json)
The focused checks include the later color and normal-map witness fixture.
[Static normal transform validation](validation/mtoon-static-normal-uv-20261127.json)

Standard and Editable GLB now export painted native MToon 1 materials whose
static base, aliased shade and emission images use resolutions independent
of the editable paint. The compiler evaluates each original filter and
checks its output over the union of the source, paint and output filter
cells. It includes the source and coverage product and the shared-shade
clamp in the error bounds. Masked output preserves the native alpha grid
and its cutoff when the source alpha matches the native background.
The validated inputs use clamp-to-edge, linear level-zero sampling in UV0,
including rectangular source images and a 256-square paint field. A sharp
source or an incompatible independent alpha field can fail Standard export
without replacing the destination. Editable GLB keeps the original images,
native layers and masks in those cases.
The separate PNG consumer checked 119,262 UV samples and found a maximum
linear RGB error of 0.00359. Both masked exports retained the same cutoff
decision at every sampled point. The masked Standard GLB re-import renders
within three 8-bit RGB levels of the native project on Arc A770 and
llvmpipe in synthetic OpenXR. Hiding the source paint changes the image
substantially in both eyes, confirming that this comparison reads the paint.
The qualification includes 42 Release tests and five ASan/UBSan workflows,
with all ten native and GLB artifacts byte-identical between builds.
All seven GLBs report zero Khronos errors and a skinned-node hierarchy
warning. All six portable typed materials pass the official MToon schema.
[Independent MToon paint validation](validation/mtoon-independent-paint-20261127.json)

Painted MToon 1 Standard and Editable GLB now cover varying source alpha
on matching or independent base and paint grids. The portable base image
uses the source grid. Unpainted cutout transitions retain their original
filter taps, including a cutoff at a source texel value. In painted cells,
the compiler bounds alpha error and checks both sides of the mask cutoff
or the zero-alpha boundary of a blended material. Standard export preserves
the destination if a cutoff crossing cannot be certified. Editable GLB
reopens the original typed source and paint in that case.

All 43 selected Release cases and six ASan/UBSan workflows passed, with 13
project and GLB files byte-identical across both builds. A separate PNG
reader checked 119,262 samples across six exported materials. Maximum
measured alpha error was 0.001876 with all visibility decisions preserved.
Synthetic OpenXR re-imports were within three 8-bit RGB levels for the
cutout and four for the blended material in both eyes on Arc A770 and
llvmpipe. An opaque-alpha control changed both eyes for both materials.
Khronos reports zero errors in all seven files and a skinned hierarchy
warning in each. All six portable typed materials pass the MToon schema.
[Varying MToon alpha validation](validation/mtoon-varying-alpha-20261127.json)

Painted MToon can also preserve a non-unit source opacity multiplier in
glTF `baseColorFactor`. The worker uses this representation when baking the
multiplier into PNG alpha cannot certify the original visibility. Exact
unpainted source taps then keep the cutout edge and the blend's zero-alpha
boundary. The compiler rechecks the physical alpha after filtering and
applying the exported multiplier. A second cutoff edge through the brush
footprint still triggers atomic Standard export refusal and exact Editable
recovery.

The four new cutout and blend GLBs use an authored multiplier of 0.8. An
independent PNG reader checked 79,508 samples in those files. The largest
measured absolute alpha difference was 0.00150818, with identical sampled
visibility decisions. In synthetic OpenXR re-imports, 99% of components
in each eye were within two 8-bit RGB levels on Arc A770 and llvmpipe.
The llvmpipe linear swapchain had 81 dark components in one eye where
a single framebuffer code step expanded to six or nine levels in the
sRGB capture. With a native sRGB swapchain, the blended case matched within
one level at every component in both eyes. All 43 selected Release cases
and six ASan/UBSan workflows passed. The 23 project and GLB
outputs match byte for byte between both builds. Khronos found zero errors
and the skinned hierarchy warning in all 11 files. All ten typed materials
pass the MToon schema.
[Scaled MToon alpha validation](validation/mtoon-scaled-alpha-20261127.json)

Surface Heat also binds meshes after independent frame and shapekey
authoring. Retention accounts for the actual POSITION correspondences,
artist normals and tangents, writable paint, and prepared color and normal
recipes. First bind and rebind preserve the authored frame owners, active
morphs, mirrored endpoints, and original Restore capsules. The first-bind
project matches byte for byte across the native worker, DomeD Wayland and
controller-driven synthetic OpenXR. [Authored frame binding validation](validation/surface-heat-authored-frames-20261127.json)

Native texture-set accessories can now use Surface Heat, weight transfer, or
legacy automatic binding against an original VRM 1.0 avatar. Surface Heat keeps
editable layers and normal and FLOAT emission Bakes in each native material.
The accessory follows linked pose and rest edits and exports against the
avatar's original joints in both VRM 1.0 modes.
[Linked native skin validation](validation/vrm1-skinned-accessory-20261127.json)
[Surface Heat validation](validation/vrm1-surface-heat-20261127.json)

Desktop and controller weight brushes now work on affine-placed skins and
native accessories linked to an imported VRM 1.0 rig. The brush uses scene
metres under non-uniform scale, shear and reflection. Linked painting follows
original joint IDs across the visible parts of one imported instance.
[Affine weight brush validation](validation/affine-weight-brush-20261127.json)

The production acceptance milestone covers a complete headset workflow
from a production-size sculpt or imported model through topology, UVs,
paint, humanoid fitting and export. Sustained local meshing and recovery,
paint and baking on broader source and deformation cases, robust automatic
weights, and complete source-aware glTF/VRM interoperability still need work.
Physical headset, stylus, trackball and 3D-mouse checks and positive runnable
CUDA/ROCm workloads also remain open. The [immediate XR milestone](#immediate-milestone--controller-trays-and-spatial-nodes)
puts controller trays, spatial nodes and History before the next headset test.

## Nov26 resume: rebuild from committed sources

No Dome Sculpt build jobs were running at resume. The Nov18 temporary SDK,
source worktrees, executables and prepared runtime plans are absent; their Git
commits and committed evidence remain. Do not claim old executable reuse or
rewrite historical manifests to make missing paths appear current.

Canonical DomeD local and remote main remain `acc2b70ae61dedec2a23727f67c60c0303d0f76f`.
The installed Release toolkit `/opt/fltk-vr/toolkit` passes44 static checks of
canonical builder/27 patches, archive, generated poll configuration, library
digests and BDF helper. Receipt: `artifacts/sdk-20261126/installed-release-check.json`.
This permits fresh configuration; actual new loader/render/UI checks are separate.
The explicit bitmap prefix remains `/opt/fltk-vr/bdf-runtime`.

Fresh builds now pass for creator's current05 application, HDR provenance514,
sculpt independent6d3 and root's headless strict05 core/render/13 fixtures. The
strict parent audit verifies229 real whole compiler owners/197 core owners,
1224 dependency paths and actual archive payloads/13 sanitizer-linked consumers.
An additional sampler fixture TU/link is independently audited against unchanged
parent archives. No runtime acceptance follows from these builds. A supplemental
compiler-tool observation is not claimed prospectively for completed compiles.
The canonical full sanitizer FLTK SDK is also freshly rebuilt and checked;
read [the toolkit record](CURRENT-TOOLKIT-20261126.md).

Creator's fresh clock regression passes6014 checks. The current05 application's
actual Arc XR accept/cancel/focus workflows and ordinary fresh-App reopen now
pass58 checks. The [creator XR receipt](CREATOR-CURRENT-PUBLIC-XR-20261126.md)
records the six application processes and the matched sanitizer build. The strict
accept and desktop workflows passed 19 and 14 checks respectively. The accept
wrapper miscounted exit-time descendants after the actual checks passed. Both
strict cancel and focus-loss/regain passed their complete wrappers, with 19 and
20 checks. Read [public creator validation](CREATOR-CURRENT-PUBLIC-STRICT-20261126.md)
and [cancellation and focus validation](CREATOR-CURRENT-PUBLIC-STRICT-ROUTING-20261126.md).
The prior-authored stress fixture
moves the head joint5m, so its cropped screenshot does not establish ordinary
default-base presentation quality. A separate ordinary creation used the real
initial XR canvas placement and found that 80.85% of evaluated vertices fit
the synthetic vertical view. A normal rendered reopen confirmed cropping at
the head, hands and feet while preserving all native bytes. Keep that case
separate from the authored stress fixture when testing an initial view fit.
Read [the rendered observation](DEFAULT-CREATOR-RENDERED9E4-20261126.md)
and [the geometry observation](DEFAULT-CREATOR-FRAMING-GEOMETRY-20261126.md).

The HDR2048 path first reached a 128 MiB paint-channel allocation refusal
after the provenance fix. The isolated worker avoids the discarded 112 MiB
field with a certified retained source domain. The later combined qualification
is recorded below. Sculpt's new workflow first exposed
an invalid mask-brush fixture, then an inappropriate initial mesh wait after
file-only recovery catalogue refresh. Correct those fixtures without weakening
product guards. The corrected full-size native sculpt workflow now passes167
Release checks in49.304s, including cold reopening and durable recovery, with
peak owned RSS3847172096 below4GiB. Root independently rehashes all518 archived
and current authorities; read [the scoped proof](SCULPT-INDEPENDENT-NATIVE-20261126.md).
The production-size strict sculpt run exceeded 4 GiB after completing recovery
and fitting the exact cold-capture quota. Original sustained independent Arc
qualification and the new fixture lifetime comparison remain open.

Inspect live units before taking action. Graphics, display and loader validation
jobs take the common nonblocking lease, with no idle reservation. Confirmed
Headless CPU reference tests can run concurrently in memory-bounded units. Record
comparative timings in their own controlled runs. The timing fixture `91a90a67`
uses the same strict05 core, data, checks and resource limits.
The strict native/software cohort passed 88,724 checks across the first 11 cases.
Its first graphics case stopped with `Frame range is invalid` because the test
fixture left `SurfaceRange::first` uninitialized. The corrected fixture
`2e9f5873` rebuilds and links against the same strict core and renderer. All
three graphics cases then pass 176,543 checks, with exact retained HDR
coefficients and maximum RGB error 1. The HDR test exited successfully while
the original wrapper missed its aggregate count. Its captured logs support a
read-only correction. Both subsequent graphics tests passed in the next run.
Together the 14 selected cases pass 265,267 checks. The
[native receipt](validation/strict-native-runtime-11-20261126.json) and
[graphics receipt](validation/strict-graphics-tail-20261126.json) retain
the original invocations, results, terminal logs and live sanitizer witnesses.
The full-resolution advanced-normal baseline and experimental texel-reuse
variant each reached the 900-second deadline after seven of 17 families.
The [deadline receipt](validation/advanced-normal-full-deadline-20261126.json)
includes phase timings. The expensive intervals are the full Bake and ordered
Save, with runs overlapping other bounded CPU jobs. The texel-reuse change
remains experimental. The same 17 families and all original common checks
passed in six independently monitored groups on the unchanged strict core.
Group source `60b403e0` retains the ordinary full-workflow entry point. The
groups passed 645 native checks, and the runner separately verified complete
family and refusal coverage. Each group used the original 900-second and
3 GiB limits, including its fresh-process reopen. Read the
[six-group receipt](validation/advanced-normal-strict-groups-20261126.json).
The HDR877 isolated 2048 worker passes its 22 checks. Its complete 2048 joint
Bake reached a further `Baked maps exceed paint storage budget` refusal.
Component `725ea100` shares identical immutable intrinsic normal images and
retains recipes in the texture-set archive. Its Release cohort passes 111,306
checks, including the full 2048 and 512 inputs, export and historical replay.
Read [HDR source closure](HDR-SOURCE-CLOSURE-RELEASE-20261126.md) for the
component, source-projection fixture and independent exporter evidence.
The [strict HDR receipt](HDR-SOURCE-CLOSURE-STRICT-20261126.md) preserves
63,897 passing checks and the original full 2048 deadline. The full strict
case completed its first native Bake and Save, then exceeded 900 seconds
during the dense numerical oracle. The remaining original endpoint checks
need separate verification.
The new combined candidate `9e4f79f6` builds all 294 selected actions with
261 complete translation units, 14 verified archives and 16 outputs. The
eight native HDR and recipe tests passed in 229.77 seconds, including full
2048, export and historical replay. Read the
[combined native and loader receipt](validation/combined-native-and-open-20261126.json).
Whole Release build `c26a8573` includes the corrected projection fixture and
uses identical product source. It passed all 1,802 actions in 1,818.85
seconds, including both separately requested sculpt fixtures. Its full
1,349-test CTest suite finished in a private software-only environment.
It reports 1,284 passes, 52 failures and 13 cases that could not run because of
failed fixture dependencies. The raw JUnit and terminal status are under
`artifacts/production-full-regression-release-20261126/full-private-ctest/`.
Later focused fixes retain the original broad results in that directory.
The exact `9e4f79f6` combined candidate passes all 14 native
Wayland assertions and clean private teardown on Arc. The original wrapper
refused a deleted non-executable Mesa
shared mapping belonging to the compositor because private cleanup removed
its cache before stopping the compositor. The corrected private scenario kept
the observer and all checks. Read
[the clean Wayland report](COMBINED9E4-NATIVE-WAYLAND-CLEAN-20261126.md)
and [the original cleanup failure](COMBINED9E4-NATIVE-WAYLAND-FUNCTIONAL-20261126.md).
The isolated integration candidate
`5604ad54` combines current05, HDR877, sculpt6d/fe94 and corrected creator
fixtures550. The [fresh Release build](COMBINED-RELEASE-BUILD-20261126.md) for
the application and 13 selected fixtures passed all 290 actions in
`artifacts/production-combined-release-20261126`. The terminal unit was
`ds-production-combined-release-20261126.service`, invocation
`593996bfc65d47d0a641ffcb5e4769ef`. The combined application version check and
659 native sculpt and creator checks pass. Sculpt passes with the matched
allocator environment under its original 4 GiB limit. The build record links
the first memory refusal and the runtime observer correction. The combined
renderer passes 4,422 retained HDR checks each on software and Intel Arc with
the corrected fixture. This exact App also passed all
[14 nested DomeD native Wayland checks](COMBINED5604-NATIVE-WAYLAND-20261126.md)
on Intel Arc. The branch is
`work/production-resume-integration-20261126`.
The [streamed native Save experiment](validation/stream-native-save-experiment-20261126.json)
preserves atomic replacement, recovery and the exact 50,061,799-byte project.
The default-allocator sculpt workflow still exceeds 4 GiB. The matched
allocator run passes all 167 checks. The save-only probe measures similar
memory peaks for the original and streamed writers on this project, so the
change remains on its experimental branch.

Bounded native Open `9368689d` reads CBOR in 64 KiB chunks directly from
the project file and checks cancellation and the existing size cap on refill.
Editable GLB package loading retains random access. File and recovery tests
pass 20 and 21 checks against the combined Release core and an independently
linked strict component with equivalent loader bytes. The first build plan
used a colliding output basename. The successful build uses distinct core and
test output directories. Earlier count observers reported failures after
successful test exits. The corrected strict driver verifies every check.
Isolated Open lowers peak RSS from 1,268,932 to 1,220,144 KiB on the sculpt
project and from 1,041,932 to 921,436 KiB on the HDR project. Normal Save
reproduces both input files byte for byte. The same combined full-size sculpt
workflow still exceeds 4 GiB with the default allocator. The Open change is
on `work/stream-native-open-20261126`. Main runtime admission is unchanged.

Save candidate `07025cd3` releases each live object's volume JSON tree after
writing its CBOR fields. It retains the existing file format and atomic writer.
Isolated sculpt Save peak RSS fell from 786,304 to 347,400 KiB. The 2048 HDR
project fell from 1,071,712 to 1,034,300 KiB. Both saves match every source byte.
The fresh Release build passed all 234 actions. The candidate passes 23 scene
file, 21 recovery, 22 atomic allocation and 16,400 HDR export checks. On the
default allocator the original four-object sculpt suite now passes all 167
checks in 94.41 seconds at 3,553,742,848 bytes peak owned RSS, within the original
4 GiB limit. The earlier default-allocator failure with bounded Open alone
remains in the original receipt. Read
[the one-volume Save validation](validation/native-save-one-volume-20261126.json).
The full-App build completes all 40 additional actions. The exact App passes
[14 native Wayland checks](COMBINED07025-NATIVE-WAYLAND-20261126.md) and
[58 public creator synthetic OpenXR checks](COMBINED07025-PUBLIC-XR-20261126.md),
including three fresh ordinary reopens, with all complete wrappers exiting
successfully. The 12 native HDR and creator CTests also pass, including the
complete 2048 Bake and historical replay. The native file, recovery and
atomic-write sanitizer cases pass. The full strict sculpt workflow runs
separately. The source is pushed on `work/serialize-sculpt-objects-20261126`.

The corrected projection fixture `2472718c` passes 11 checks against the
same Save-qualified product core. The original fixture refuses an input
that omitted its authored normal frame. The broad regression exposed a
separate assertion in the layered-normal case that expected a genuine
prepared source to be refused. Fixture `c0a67586` verifies Bake success,
exact source preservation and native round trip, plus refusal when the
field's owner is removed. The corrected fixture and its seven dependent
cases pass. Product sources are unchanged in these fixture commits. Read
[the build and fixture receipt](validation/production-bounded-project-integration-20261126.json).

The original independent Arc sculpt run reached 300 strokes, 120 masks and
2,000 stereo pairs in its first repetition, including 13 independent exact
checkpoints. It then failed while charging new representative index paths
against its internal working quota. The first repetition did not finish all
post-edit checks. The original cap stays in force while live persistent index
and scratch ownership are investigated. Candidate `8c3b9aea` credits only
actual retirement of newly allocated persistent index nodes and retains the
original source and live scratch charges. It passes the 26 surface and 92
pipeline checks in Release and strict builds, including exact and one-byte
tight working limits. Full native Release passes 167 checks on the sculpt
component. The original Arc workload and strict sculpt are running on that
component. Integrated candidate `ec578e56` combines it with the Save-qualified
App and both fixture repairs. The integrated Release build completed seven
whole translation units and five links. Its core archive retains 194 exact
prior payloads and replaces the three translation units that include the
changed index header. The integrated Release native cohort passes all 285
checks with the default allocator. The full sculpt case peaks at 3,554,258,944
owned RSS bytes and produces the same native Save and two recovery files.
Read [the integrated native receipt](validation/production-sculpt-index-integration-20261126.json).
The component's [original sustained Arc workflow](SCULPT-INDEPENDENT-ARC-20261126.md)
now passes all three repetitions, 900 strokes, 360 masks, 6,000 stereo pairs
and 360 held pairs in 812.33 seconds. It completes three history and
stale-generation sequences and 42 independent checkpoints under the original
5 GiB cap. The `ec578e56` integrated App separately passes 14 native Wayland
checks and 58 public creator synthetic OpenXR checks on Arc. Its own full
sustained Arc run also completes all three repetitions in 1,036.979 seconds
within the original 5 GiB limit, with 42 independent checkpoints and three
exact history sequences. Both runs use the original matched allocator
controls. Read [the integrated Arc receipt](SCULPT-INTEGRATED-EC-P1-20261126.md).
The earlier `07025cd3` full
sanitizer sculpt case exceeded 4 GiB after writing the Save and two recovery
files. The exact integrated build passes five short sanitizer regressions.
Its full sculpt case reached the successful exact-quota check at 164, then
stopped at 4,295,278,592 owned RSS bytes in 791.01 seconds under the same
4 GiB guard.
Read [the integrated UI and source-regression receipt](validation/production-index-ui-and-source-regressions-20261126.json).

Source candidate `5735ab7f` moves persisted alternate-coordinate paint
validation ahead of baked-plane allocation. The unowned UV1 substitution
refuses at the decoder's ownership check, and the legitimate current-corner
UV Bake still succeeds. The original UV1 emission regression now exercises
its legacy raster policy explicitly, preserving the individual texel,
source, history and export checks. It separately verifies that default
continuous transport refuses the nearest-sampled discontinuity without
changing the Document. That source still needs multi-domain continuous
emission transport for an exact default Bake. The six current Release
regressions and original broad-suite failures are in the UI and source
receipt above.

Candidate `50f7abfa` reuses retained geometry charges only for an identical
immutable owner prefix in the same generation. Current limits, scalar owners
and placement owners still have their own checks. On the exact four-object
native project, the median warm mask capture fell from 170.57 ms to 1.33 ms
and the p95 fell from 217.56 ms to 1.66 ms across 32 samples per build.
The probes alternated build order and used the default allocator. The
candidate passes 94 pipeline checks, including exact-quota and one-byte-short
captures, and all 167 native sculpt checks with byte-identical Save and
recovery. The matching frontend, renderer and sustained fixture builds
pass. The App version check also passes. Read
[the warm-capture validation](validation/sculpt-scene-prefix-accounting-20261126.json).
Full scope in REQUIREMENTS is unchanged.

Candidate `0cdd1511` combines the warm-capture change with compact sculpt
index allocation. The Release build replaces one complete core translation
unit and links the app and four matching fixtures. Its app version check and
all 287 selected native checks pass with the default allocator. The complete
167-check sculpt workflow peaks at 3,414,052,864 owned RSS bytes within the
original 4 GiB cap. The saved project and both recovery files have the exact
expected SHA-256. Read
[the combined Release receipt](validation/production-compact-sculpt-release-20261126.json).
The same App passes the 14-check native Wayland scenario and all 58 synthetic
OpenXR creator checks on Arc. Seven matched ASan/UBSan native cases pass.
The full strict sculpt case wrote the expected project and two recovery files,
then reached the original 900-second deadline during the cold-capture quota
checks. Peak owned RSS was 4,078,325,760 bytes. Read
[the combined graphics and strict receipt](validation/production-compact-sculpt-ui-strict-20261126.json).

Candidate `f9c20398` narrows the immutable search roots during retained-byte
accounting for changed sculpt geometry. Every subtree credit still requires a
shared owner. Temporary search roots are charged against the existing working
limit. On the same four-object project, 32 changing captures per build reduced
the median from 375.93 ms to 315.97 ms and p95 from 428.53 ms to 355.34 ms.
Retained bytes matched at every revision. All four profile outputs had an
identical project hash. The 94 pipeline checks and the full 167-check native
workflow passed, with exact Save and recovery bytes. The matching optimized
frontend and renderer compiled and the app version check passed. Read
[the changing-capture receipt](validation/sculpt-sharing-range-search-20261126.json).
The benchmark measures native CPU snapshot capture. Seven focused ASan/UBSan
cases pass on this source. The full case reaches the original 900-second
deadline during cold-capture quota checks at 4,075,298,816 bytes of owned RSS.
The separate sustained Arc run passes all three repetitions in 843.133
seconds, with 900 strokes, 360 mask edits, 6,000 stereo pairs, 360 held pairs,
42 independent checkpoints and three exact history sequences. The fixed
input and all three native project outputs match the earlier integrated run.
Peak owned RSS was 3,949,670,400 bytes within the original 5 GiB limit. This
run used the original allocator controls. Read
[the Arc and fixture receipt](validation/sculpt-range-arc-and-combined-fixtures-20261126.json).

The broad regression found that command availability could throw when a
sculpt volume retained a dormant painting mesh. Candidate `c5fbb0bd` checks
the active mode before resolving the paint field for color blur. The
original source-mode adoption regression and all 73 sculpt Undo allocation
boundaries pass on the matching Release build. The software color-blur
controls also pass, including the active-paint and backend-refusal cases.
The same three cases pass on the matched ASan/UBSan core. Main carries the
scoped fix as `6a63f6fe`. Read
[the Release receipt](validation/dormant-paint-command-release-20261126.json)
and [the sanitizer receipt](validation/dormant-paint-command-strict-20261126.json).
The exact main source also completes a fresh 266-action Release build using
the canonical FLTK and BDF prefixes. The application version check and all
three focused native tests pass. Read
[the exact main and projection receipt](validation/dormant-main-and-sculpt-projection-20261126.json).

Candidate `2aff79f7` resolves a render-only current-grid paint field from its
owning scene on the plane-cut worker. It restores mapped baking of the plain
painted source. All 23 original desktop/controller cancel-and-retry checks
pass. The colored cut cohorts pass all 174 Apply admission fault boundaries
and 157 native/controller checks. Read
[the plane-cut receipt](validation/cut-current-paint-release-20261126.json).
The same 23 cancel-and-retry checks pass under ASan/UBSan. Read
[the range and cut strict receipt](validation/sculpt-range-and-cut-strict-20261126.json).

Four older sculpt fixtures now check the actual immutable chunk geometry,
scalar owners and current publication boundary. The corrected fixtures and
regular native strokes pass against the exact `f9c20398` core. Read
[the sculpt fixture assessment](SCULPT-PREVIEW-FIXTURES-20261126.md).
Combined candidate `c90c9fed` includes the dormant-paint and cut fixes and the
four fixture changes. All five focused cases also pass against its verified
`2aff79f7` product core.
The broad matrix and remaining failures are still under review.

Candidate `f5136b36` restores visible-scene image projection blocking by
sculpt volumes in the same immutable material query used for packed meshes.
The original failure is reproduced by an authenticated chunk hit in front
of a painted target. All 124 native checks pass in Release and ASan/UBSan,
including sculpt alpha, visibility, ghosting and target-only projection. The
matching Release App passes 10 software OpenXR loader checks covering the
original projection accept and focus-loss scenarios. Read
[the projection receipt](validation/dormant-main-and-sculpt-projection-20261126.json).

Candidate `7b009c92` builds the cold sculpt indexes directly from extracted
tile requests, keeping the same first edge representative and global cell
order. The former dense paged-ray case reached 16,000,000 work steps before
the render baseline was ready. The original case now passes all 90 native
cancel, replacement and shutdown checks with the same limit in Release and
ASan/UBSan. The strict surface and pipeline cases also pass.

Combined Release `e375b31d` passes all six focused cases and 524 checks,
including projection, cut retry, the paged-ray test and the four-object
sculpt workflow. Its accepted Save and two recovery files match the previous
native outputs byte for byte. All 22 SDF physical export controls pass in a
separate rerun against its core. The full strict cold-sculpt workflow reached
164 checks, including the exact retained quota, before exceeding its unchanged
4 GiB owned RSS limit at 710.886 seconds. The three smaller strict cases pass
90, 26 and 94 checks. The full run's status and log are under
`artifacts/sculpt-cold-representatives-strict-20261126/native/`. Read
[the combined authoring receipt](validation/cold-sculpt-and-combined-authoring-20261126.json).

Release candidate `460a30ee` retains a physical paint field across certified
affine bake UV layouts. The native test passes Bake, ordered Save, exact Undo
and Redo, native reopen and editable GLB replay. PBR and MToon pass on software
and Intel Arc with one RGB8 level of maximum error. A genuine earlier Scene43
file still reopens and saves byte for byte. The two original-image HDR failures
still reproduce and require separate image and paint sampling. Read
[the mapped emission result](MAPPED-EMISSION-20261126.md).

Combined candidate `25632dd3` adds that mapped bake to the separately
qualified HDR channel reuse, five sculpt regression fixtures and first-open
creator framing. Its fresh optimized App build and all 21 selected native
and software cases pass. A separate default-allocator run passes all 167
full sculpt checks in 83.91 seconds at 3,820,740,608 bytes peak owned RSS,
within the original 4 GiB limit. The smaller mapped candidate passes all
three selected strict sanitizer cases and reproduces the three original
identity-case GLBs byte for byte.

Candidate `08936bd8` retains original PBR and MToon emission images separately
from source paint. Both original-image regression cases now pass, including
missing-role refusals, native replay and ordered history. The separate image
and paint GLB passes the focused export and forged-map checks. Both renderers
pass linear, nearest and rotated MToon cases in software and on Intel Arc.
The strict native and corrected software renderer cases pass with leak detection.
The optimized build for the wider 86-case run on exact `08936bd8` passed.
The private software CTest run finished with 57 passes, 29 failures and
zero skips. It re-ran all 65 failures or dependency skips from the earlier
1,349-case run and cleared 36 of them. The other 21 selected cases all pass.
The full 1,349-case suite has yet to run on this newer source. Open areas
include joystick navigation, anatomical binding, source-native VRM export,
paint/archive ownership and GPU resource lifetime. The older joystick
fixture still drives the previous material page layout. Raw CTest and JUnit
results are under `artifacts/production-original-hdr-regressions-release-20261126/`.
Read [the original image result](ORIGINAL-IMAGE-EMISSION-20261126.md).

On candidate `367a4313`, replaced GL material and geometry stores retire
against completed GPU work even while more frames arrive or the active view
stays unchanged. The earlier ledger fails the isolated regression. The new
ledger passes 106 software controls with ASan/UBSan and leak detection, and
108 on authenticated Intel Arc A770. Actual renderer recovery passes 828
software and 831 Arc checks. Source GPU, packed MToon and native physical
MToon pass in both profiles. Each cold material budget probe rejects a limit
one byte below the measured requirement before material allocation. The
exact limit reproduces the original pixels.

The real-loader synthetic OpenXR client passes 150 checks with current
Base Color and weight-transfer controls. Affine retopology, import, groups,
emission and both editable XR export cases also pass. Both CC0 bases pass
the anatomical native worker tests, including controller method selection,
ordered Save and exact Undo. Creator VRM0 export now accepts changed UV
seams when each rest corner's original accessor, position and normal still
match. A 19-part avatar saves and reopens exactly, exports at three morph
weights, and passes 27 independent checks each in software and on Arc. A
forged source-corner remap leaves the existing export unchanged. Khronos
glTF validation reports zero errors on six exports, with the VRM0 naming
warning and 19 skinned-node hierarchy warnings per file. The focused logs
are under `artifacts/gpu-retirement-progress-release-20261126/`.
The same candidate passes all 828 software renderer recovery controls and
27 VRM export controls under ASan/UBSan with leak detection. The strict
build recompiled both changed production translation units, checked each
reused archive member and freshly linked both tests. The build and runtime
receipts are under `artifacts/gpu-creator-strict-20261126/`.
The same 86-case cohort on the frozen candidate completed with 71 passes,
15 failures and zero skips. Fourteen former failures now pass and all
57 earlier passes hold. The remaining failures involve VRM source metadata
and expressions, creator rest/placement export, normal-bake quality, paint
archive guards and one projection case. The exact case comparison is under
`artifacts/gpu-retirement-progress-release-20261126/combined-regression/`.
Product changes are on `work/gpu-retirement-progress-20261126`; main runtime
admission is unchanged.

Candidate `d39ebf8d` extends texture resolution authoring to untouched
source-authored meshes. The actual XR controller changes one FaceSkin
grid from 256 to 1024 on both CC0 VRoid bases. The mesh, image, rig and
material owners stay identical, and ordered Save/reopen and one-step
Undo/Redo preserve complete Scene data. Painted grids on this revision require
a paint-transfer adapter. The early 2048 FaceSkin probe explicitly used the
generic 64M work budget. Both bases reach 2048 under the editor's existing
128M budget, as verified by the later native grid probe.

The same candidate adds matching ordered source triangles to desktop
Bake and the XR Projection Policy panel. It transfers a displaced mesh
through corresponding corners within the world-space bounds. A changed
triangle order or excessive displacement refuses atomically. The new mode
uses recipe version 2. Older ray and cage recipes retain their encoding.
The original ray policy still refuses the male FaceSkin case at the
unchanged .02 radian bound. Matching triangles passes that bound at 256 px,
and both avatars pass independently rendered VRM0 and core-PBR GLB across
three poses and three morph weights. Software and authenticated Intel Arc
each pass 72 VRM0 and 92 GLB checks. The real-loader synthetic OpenXR
projection suite passes all 16 checks, including save and reload of the
actual selected policy and its baked output. The focused Release suite
passes 9 tests. The independent physical-emission transfer sample also
passes. Logs are under `artifacts/filtered-normal-authoring-release-20261126/`.
The 86-case Release replay finished with 74 passes, 12 failures and zero
skips. The two avatar normal-domain consumers and zero-morph rest check
recovered. All previous passes held. The fresh strict build passed all five
selected tests with ASan, UBSan and leak detection. The raw JUnit reports are
under the combined-regression subdirectory above and
`artifacts/filtered-normal-authoring-strict-20261126/`.
The candidate branch is `work/filtered-normal-authoring-20261126`.

### Shared affine placement in creator VRM0 export

Candidate `adb805a4` supports a complete creator avatar under one shared affine
placement when its creator shape is uniform or it has no active spring
geometry. Export preserves the placement in the glTF hierarchy and keeps
first-person and spring parameters in the same bone-local frames. Nonlinear
spring refitting remains supported under positive similarities. A divergent
part placement or nonlinear spring refit under a reflected, sheared or
non-uniform placement refuses atomically and preserves the existing output.
This qualification covers geometry, metadata and native reimport. Dynamic
spring simulation in an external runtime remains open.

All five selected Release tests pass on the fresh FLTK/OpenXR-capable build.
The two cases previously failing at the affine guard now complete. An
independent cgltf reader checks 268,704 corners over six direct exports
with a maximum world error of 0.431 µm. The native source-hint
workflow passes 80 checks across both CC0 bases in ordinary and reflected
sheared placements, including fit, ordered Save, Undo/Redo, pose, worker
re-export and fresh reimport. All three ordinary female VRM outputs are
byte-identical to `d39ebf8d`. Six direct exports and twelve source replay
exports pass the pinned VRM0 schemas and Khronos glTF validation with zero
errors. The existing VRM naming and skinned mesh hierarchy warnings remain.
Both placement regressions also pass the fresh headless ASan/UBSan build with
leak detection. All eighteen matching VRM outputs are byte-identical between
the Release and sanitizer runs.

The 86-case Release replay on exact `adb805a4` finished with 76 passes,
10 failures and zero skips. Both creator placement cases recovered and every
previous pass held. Logs and the case-by-case comparison are under
`artifacts/creator-vrm-placement-release-20261126/combined-regression/`.

Test-only follow-up `62e7b6ec` replaces the obsolete generated-part rejection
in `document-export` with a worker export of all 20 meshes on one skin. The
independent reader confirms the generated groom's textured unlit material.
An unsupported emissive groom still fails and leaves the previous VRM and
native scene byte-exact. The updated fixture passes 30 checks per Release and
strict run against the unchanged `adb805a4` archives. The original 86-case
result retains its `document-export` failure.
See [the validation receipt](validation/creator-vrm-placement-20261126.json).

### Resizing painted original grids

Candidate `07d70f24` enables the shared FLTK and XR resolution controls to
queue a detached operation
for painted single-mesh writable grids, including original VRoid FaceSkin
paint. Enlargement preserves every authored texel in the corresponding
destination cells. Reduction filters colour, opacity, masks, and emission
and checks every original authored cell against its result. The composed
paint overlays are compared over the same coarser texel footprints in
both directions. Rebuilding the writable raster retains the original
geometry, source images, material and rig owners. Prepared and baked fields
retain their separate adapter requirements. Painted resampling currently
requires the CPU backend and refuses explicitly on other build choices.

Both CC0 avatars pass exact 128→256→128 recovery of authored cells, including
hidden emission and fractional masks. The 128→256 controller operation adds
one undo step and survives ordered Save and fresh reopen. Separate Release
probes pass both default 256→512 workspaces and reduce the saved 256 grids
produced by the committed fixture. The maximum composed overlay component
errors in the reduction probe are 0.000588238 and 0.147059 under the existing
0.30 bound. Both empty FaceSkin grids also reach 2048 through the same
controller controls. The five selected Release tests and the same five
headless ASan/UBSan tests with leak detection all pass. Four saved native
projects are byte-identical between those profiles. Controller tests use
synthetic input. The 86-case combined Release replay on exact `07d70f24`
finished with 77 passes, nine failures and zero skips. The updated groom
worker fixture now passes in the combined build and every previous pass
held. See [the validation receipt](validation/source-authored-painted-grid-20261126.json).

### Static VRM1 expressions on core materials

Candidate `217b4ad2` evaluates base colour and texture transforms for plain
PBR and unlit VRM1 source materials. Lit PBR emission evaluates in the
original emissive-strength units. Each texture keeps its source image,
sampler, UV set and rotation. Native Preview and Apply retain both original
rasters and independently writable atlas paint, with one undo step and
ordered Save. Transformed PBR normals require a genuine fixed source tangent
frame. Existing MToon frame and paint guards still apply.

The six focused Release tests pass, including the existing software OpenGL
preview and a 326-check static expression suite. A separate Mesa llvmpipe
test renders the plain PBR and unlit original-source cases through Preview,
Cancel, Apply and native reopen. Reopening the exported PBR package reproduces
the applied native pixels through its embedded project. The standalone
portable payload is exercised separately below. An independent reader checks
144 exact corner tuples and 201 texture and factor values in the unpainted
portable PBR export. The export passes five pinned VRM1 extension checks and
Khronos glTF validation with four skinned-node placement warnings.
The fresh instrumented headless build passes five ASan/UBSan tests with leak
detection, and all four native projects and the exported VRM match Release
byte for byte. An earlier launch dropped the sanitizer flags and is recorded
as a repeated Release run.
The combined Release replay finishes with 78 passes, eight failures and zero
skips across the same 86 tests. The expression test recovers and all previous
passes hold. Generated tangent transport, live painted Core PBR expression
export and external HDR adapter composition remain open.
See [the validation receipt](validation/vrm1-core-pbr-expressions-20261126.json).

### Generated normal tangents for core source materials

Core glTF and VRM1 sources without authored tangents can generate their rest
and morph tangent frames from a rotated, scaled or reflected normal sampler.
Generation uses the effective KHR UV set and the sampler's linear transform.
Offsets affect texture lookup independently. VRM1 texture expressions edit
sampler scale and offset while keeping the imported vertex frame. Export
replays the original frame and writes explicit glTF base and morph tangents.
A singular sampler is rejected on import and a mismatched generated frame
cannot replace an existing portable file.

Candidate `fc528aca` passes seven focused Release tests and six headless
ASan/UBSan tests with leak detection. The expression fixture passes 492
checks in each profile. The focused tests exercise rotated and mirrored UV1 inputs, analytic tangent
directions and handedness, genuinely painted atlas inputs, native reopen and
standalone portable reimport. The portable tests strip the embedded project
from a copy before importing. The separate OpenGL check compares the actual
Preview, Cancel, Apply and native reopen pixels. Standalone portable reimport
matches exactly on llvmpipe and within one RGB8 level on Intel Arc A770.
That comparison also covers the earlier authored-tangent PBR fixture.
Independent schema and Khronos validation find zero errors in the checked
source and output files. Mixed MToon frame generation, portable live
expressions over paint, and other transformed-normal GLB material adapters
still require separate qualification.
The selected 86-case combined Release replay finished with 78 passes, eight
previous failures and zero skips. Every previous pass held.
See [the validation receipt](validation/vrm1-generated-tangent-20261126.json).

### Transformed core normal maps in GLB export

The standard GLB and Editable GLB file workers now export transformed core
normal maps when they can replay the actual source frame and verify the
original image, sampler, rest geometry, and emitted UV corners. The output
uses explicit base and morph tangents. Both authored and generated frames
work on original geometry and unpainted prepared atlases. Existing source
VRM1 frame replay shares the same verifier.

Tests exercise a skinned core glTF source, authored UV1, generated mirrored
UV2 and native atlas preparation. Standalone output reimports with exact base
and morph tangent streams. The editable output retains the native scene.
Altered source UVs and cancellation at commit preserve the existing GLB.
The headless software and Arc comparisons match the standalone reimport
exactly against native PBR pixels across both eye positions and all four input
cases. A separate editable export probe retains genuine authored atlas paint
for both authored and generated frames. Khronos reports zero errors across
the checked source and output files.

Core candidate `fed5cd80` passes nine Release and eight ASan/UBSan tests
with leak detection. Follow-up `2cbc1f1a` routes the headless
`--export-project` command through the standard file worker. The fresh
FLTK application exports the previously failing UV1 project and the sculpt
demo, and both files validate. The 86-case replay on `2cbc1f1a` finished with
78 passes, eight previous failures and zero skips.
See [the validation receipt](validation/core-gltf-normal-export-20261126.json).

### Bake, projection and archive regression integration

Candidate `9a2958a8` updates five regressions against the current authoring
paths. The retained-paint Bake matches a Bake from the restored original
pixel for pixel, with a spatially asymmetric colour witness and atomic late
cancellation. A second Bake from imported prepared normals checks 2,304
interior texels against the known source tangent basis. Its maximum direction
difference is 0.005282 against the 0.02 test bound. The actual Document worker,
immediate Save, reopen and Undo/Redo agree with the detached result.

The PBR projection fixture checks the current immutable query with and
without object grab, plus independent reconstruction from the captured
streams. Its delayed-publication gate now intercepts the current mesh
worker. All 134 checks pass on software and Intel Arc A770, including the
51 allocation-failure boundaries. Polygon archive checks distinguish an
owner cycle from excessive graph depth and retain the enclosing FLOAT
payload guard. Five focused Release and five ASan/UBSan suites pass with
leak detection. These tests use verified staged archives with a newly
compiled graph validator. The fresh FLTK Release build completed. The same
86-case replay passed 83 with no skips, improving on 78 on `2cbc1f1a`.
All five focused fixes passed in the combined run. The three remaining VRM
fixtures still report a creator-source SHA256 mismatch after modifying their
embedded source bytes.
See [the validation receipt](validation/authoring-regression-integration-20261126.json).

### VRM0 fixtures through normal import

Candidate `ccbbe020` authors the modified VRM0 inputs before import, so Dome
Sculpt constructs the original node graph, materials and deformation owners
through the normal import path. The broad suite exercises both verified CC0
VRoid bases. It retains an explicit negative test for altered embedded
creator bytes, checks exact material-expression forks, and verifies that an
unrepresentable painted colour expression leaves the old export byte-exact.

The two independent graphics consumers run using real imported skin and
morph data, with per-corner RGBA and UV checks, original and rebaked UVs,
texture role aliases, animated material factors and an opaque canonical atlas
fixture. All 61 assertions pass on software and Intel Arc A770, with a
maximum difference of one RGB8 step in both profiles under the original
four-step tolerance. Arc execution was witnessed on `/dev/dri/renderD129`.
The broad suite passes 167 checks under Release and ASan/UBSan. Both software
graphics consumers also pass under ASan/UBSan, with leak detection enabled
throughout that profile. The candidate changes test code. The fresh optimized
FLTK build and 86-case replay on the exact pushed source finished with 85
passes and no skips. All three VRM cases pass. The sole failure was a host
resolution fixture that rearmed a readback pause before the earlier worker
had exited its wait. See [the VRM receipt](validation/vrm-consumer-source-20261126.json).

The exact combined Release application passed 14 native Wayland checks through
canonical DomeD on Intel Arc, 14 public creator desktop checks, and 58 public
creator synthetic OpenXR checks on Intel Arc. XR covers accept, cancel, focus
loss/regain and three ordinary reopens. The wrappers verify input digests and
clean teardown. The native Wayland run uses a nested compositor with diagnostic
presentation. Physical headset and scanout acceptance remain open.

Fixture-only candidate `1ab9d535` deliberately queues a new resolution request
while the previous generation is still paused after readback. Ticketed release
keeps both waits valid and isolates the outgoing job from the new job's fault
injection. The exact old scene and file survive cancellation and the injected
failure, and the new transaction retries successfully. All 23 assertions pass
in 20 Release and eight ASan/UBSan repetitions with leak detection. The whole
Release build with all 1,360 registered CTests and the separately built 86-case
sanitizer candidate are active on `ccbbe020`, with the fixture correction
qualified separately. Read [the combined receipt](validation/vrm-consumer-combined-public-20261126.json).

### Portable live expressions on opaque unlit paint

Candidate `b2bfba2d` exports genuine source-atlas colour paint on an opaque
VRM1 unlit material. The lower primitive retains all original colour and
texture expression bindings and sampler transforms. A derived unlit blend
primitive carries the fixed paint. It reads the same vertex RGB but uses its
paint coverage for alpha. The native package retains the complete editable
source and paint. The worker refuses a live expression whose RGB range would
clip before the two draws are combined, preserving the previous export.
[glTF unlit specification](https://github.com/KhronosGroup/glTF/blob/main/extensions/2.0/Khronos/KHR_materials_unlit/README.md) · [VRM expression specification](https://github.com/vrm-c/vrm-specification/blob/master/specification/VRMC_vrm-1.0/expressions.md).

The focused suite passes 620 native checks and the existing MToon expression
worker passes 44 checks in both Release and ASan/UBSan with leak detection.
The source, exported VRM and saved native project match across profiles.
Independent glTF parsing and rendered comparison cover five expression states,
including a singular UV target and simultaneous expressions. On llvmpipe and
Intel Arc A770, the largest difference is one RGB8 step and alpha is exact.
Freezing the source UV or using source vertex alpha for paint yields differences
of 157 and 41 RGB8 steps. Khronos validation reports zero errors on the source
and exported VRM. Read [the validation receipt](validation/vrm1-unlit-live-paint-20261126.json).

### Portable live expressions on masked unlit paint

Candidate `e09f2f4b` extends the same native worker to original unlit
alpha-cutout materials when the source and native composite both retain
every fragment where fixed colour paint contributes. The original cutoff,
vertex alpha and expression bindings stay on the lower draw. The upper
draw uses paint coverage. A conservative proof evaluates the original
sampler and vertex alpha over the editable footprint and the full
expression weight range. The local proof requires an explicit nearest
or linear filter. It refuses with the previous export and native bytes
intact when a moved cutout reaches the paint, vertex alpha can put the
paint below the cutoff, or the portable viewer can choose an unspecified
minification filter. Live core materials keep the authored rotation
and signed scales because equivalent rest transforms can animate
differently. [glTF alpha and sampler specification](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html)

Release and ASan/UBSan each pass 641 native expression checks and 45
MToon worker checks. A startup preflight fix restores the failed MToon
control and preserves cancellation through large binding tables. Both
profiles finish the 2,180-check MToon sweep, including 827 persistent
allocation denial prefixes and 1,337 cancellation boundaries. The source,
exported VRM and editable project are byte-identical across profiles.
Independent OpenGL checks on llvmpipe and Intel Arc A770 cover five
expression states, including a rotated, repeating original sampler with
a negative scale and real cutouts. The largest RGB8 difference is one
and alpha matches exactly. Bad UV, vertex alpha and rotation-basis
controls change the visible result. Khronos reports zero errors, with
five warnings on input and four on output. All 25 instances checked by the
pinned VRM schemas pass, including the masked unlit and MToon inputs and outputs.
[Validation receipt](validation/vrm1-unlit-mask-paint-20261126.json)

Live lit PBR, blended unlit, cutouts that cross painted fragments and
additional paint channels remain open. The full Release and combined
sanitizer runs use `ccbbe020`. Its sanitizer run finished with 82 of 86
cases passing. Standalone XR and affine retopology report the same
112-byte software Mesa teardown leak. The original full-size HDR seed
timed out and its provenance dependent was skipped. The exact
`e09f2f4b` optimized application completes 275 build actions with the
canonical DomeD FLTK toolkit. Its real OpenXR loader passes all 53
controller-driven checks with synthetic input, including editable export
at 256, 512 and 1024 pixels, Cancel, retry and reopened project Save. An
independent reader renders each resolution across five expression states
on llvmpipe with one RGB8 step maximum and exact alpha. All exported files
in the workflow pass the pinned VRM schemas and Khronos validation with
zero errors. The same binary passes 14 native Wayland checks through
nested DomeD on Intel Arc, including menu, modal text and teardown.
Physical headset and direct scanout acceptance remain open.
[Mesa teardown evidence](MESA-XR-RTASM-LIFETIME.md)

### Independent HDR provenance fixture

Candidate `9a942772` gives the provenance and retained-emission worker tests
their own pre-Bake fixture. It uses the same real source construction and
native destination resize, ordered Save, reopen, Undo/Redo and stale
authority checks as the full 2048 workflow. The original 2048 Bake,
numerical sweep and file/history checks remain registered with their
900-second limit under `source-hdr-joint-full-size`.

The independent CTest suites finish 5/5 in Release and 4/4 in ASan/UBSan.
The seed passes 17 checks and both dependent tests pass 22 each in both
profiles. The two new seeds are byte-identical. A read-only comparison
with the old and new monolithic seeds finds only the generated fixture
group name differs. The full Release workflow passes 47,409 checks in
197.50 seconds and retains all 73,530,600 independent samples per role.
The original monolithic sanitizer timeout remains recorded and its full
workflow still needs a strict pass.
[Validation receipt](validation/hdr-closure-independent-seed-20261126.json)

### Strict HDR checkpoint and Arc regression follow-ups

Candidate `0833d18a` keeps the original monolithic HDR command and adds
independently bounded capture, numerical and history commands. The capture
writes the original native source and pre-Bake and baked native states.
The consumers reopen those files read-only, use the same numerical and
Undo/Redo checks, and verify the ordinary and ordered saves against the
captured Bake byte for byte. The first prototype's printable JSON
comparison failed on native source ownership. Reloading the original
native archive preserves the encoded data types and closes that setup
error. The final Release 512 checkpoint chain and original 47,409-check
workflow pass. Its parent `55e67401` also passes the full 2048 Release
checkpoint chain with all 73,530,600 samples per role. The 2048 sanitizer
capture passes on that parent. Its first strict dense oracle and history
jobs each reached the 900-second deadline. The ordered native file was
written before termination. The final `0833d18a` capture also passes with
43,293 checks. Its unpartitioned dense and history consumers also
reached the original deadline.

The exact `ccbbe020` ASan/UBSan application passes all 27 affine
retopology checks on Intel Arc through the real OpenXR loader with
synthetic input and leak detection. All four app processes were observed
on `/dev/dri/renderD129`. This covers projected points, preserved paint
and pose, focus loss, unconfirmed drafts and clean shutdown.
The broader Arc replay passes its first 58 checks, including
initialization and session restart, then the radial voxel-remesh Undo
case saves the same state as Accept. A separate delayed direct Undo action
restores the exact baseline. The original software and Arc failures
remain recorded.
[Follow-up validation](validation/strict-regression-followups-20261126.json)

### Rendered controller readiness and full-size dense rows

The Arc stereo trace shows the second voxel-Undo click opening the palette
with Clay selected. Candidate `5a89ea5a` checks the actual root and enabled
Undo highlight before activation. If remesh publication closes the palette,
the synthetic controller reopens it after the released images show it gone.
The focused Arc ASan/UBSan replay and complete software Release replay
restore the original native project byte for byte. The latter passes 151
checks.

The broader Arc replay on `5a89ea5a` stops earlier at an independent
material edit. Candidate `6f4743db` waits for the actual highlighted
Materials sector and three RGB tracks before the existing ray actions.
The focused Arc sanitizer replay reaches both acknowledgements and saves
the exact expected RGB fields. The full software Release replay passes 152
checks. Its Arc counterpart passes the two controller paths and stops after
135 checks when the initial `--paint` project reaches the 40-second deadline.
An isolated replay reaches the same deadline before an EGL log entry, an Arc
render-node open or a project save. The process continues to consume CPU time.
The exact startup stage still needs profiling.

Candidate `871513fa` adds four disjoint row ranges to the existing dense
HDR oracle. The complete 512-pixel Release reference and aggregate agree
on sample counts and maxima for PBR, MToon and HDR. All four 2048-pixel
ASan/UBSan ranges pass on one read-only native capture. They match the
unpartitioned Release reference's 73,530,600 samples per role and error
maxima. The slowest range takes 382.069 seconds and the largest sampled
owned RSS is 2,098,626,560 bytes. The 2048-pixel ordered Save, reopen and
Undo/Redo history consumer still needs a complete strict pass.
[Validation receipt](validation/controller-feedback-and-dense-rows-20261126.json)

### Atlas worker scheduling and strict history replay

Native stack samples identify the pre-EGL delay in the worker's xatlas
chart-generation phase. Two waiting threads also repeatedly yield while
the chart worker runs. Main `732780d3` sleeps those waiters until the last
task completes and publishes a queued task's count under its queue lock.
The patch preserves the atlas calculations. Matched Arc startup saves are
byte-identical across both profiles. Median pre-EGL CPU falls 64.8% across
two sanitizer pairs. The single Release pair uses 61.6% less pre-EGL CPU.
Time to EGL improves by 1–2 seconds in the sanitizer pairs and 0.24 seconds
in Release. Six focused cases pass on main Release and on combined Release
and ASan/UBSan. The combined software XR replay passes all 152 checks.
The combined Arc replay passes 140 checks, including paint startup and
the persistent stroke, then the UV edit saves the unchanged project.
Three focused traces on the parent and three on the patched build reproduce
the unchanged save from one prepared project. The stereo capture shows the
UV grid without published chart edges at the start of the fixture's edit.
Fixture `25a29897` waits for visible chart edges and an enabled Apply tile.
The focused Arc ASan/UBSan replay then changes the saved UVs while
preserving the source sculpt and paint hashes. The full software Release
and Arc ASan/UBSan replays both pass all 153 checks. The Arc UV fixture
observes the enabled panel after 23 rendered-wait steps. Forty application
processes witness the Arc render node during the full replay.

Main `c352cb72` adds cooperative cancellation inside connected chart growth.
A regression using the actual starter sculpt cancels before its first
chart group completes and verifies exact input geometry and authoring data.
The same test fails against the previous dependency. All six focused cases
pass on main Release and on the combined Release and ASan/UBSan builds.
The main Release Arc startup still saves the same native paint project.

The HDR replay `78e94585` keeps the original monolithic workflow and
separates the native Save/reopen proof from the real Document worker replay.
Bake, immediately ordered Save, Undo and Redo stay in a single worker
session. At 512 pixels both phases pass in Release and both files match the
captured native Bake. At 2048 pixels the independent strict Save/reopen
phase passes with the same byte identity. The isolated strict worker writes
the identical ordered Save and verifies the accepted and undone native
states. The combined Redo/preview/equality endpoint fails within the time
budget. Diagnostic `d257ea07` confirms Redo returns success and restores
the exact native state. The mesh publication exceeds the existing
10-second wait and the document reports an empty error during the wait.
A separate native 2048-pixel Open and Clear Bake/Undo/Redo control shows
that the restored baked preview can publish in 15.55 seconds under
ASan/UBSan. Its extended observation measures latency independently of
the original, unchanged history gate.

The broad combined Release run found two VRM1 fault suites expecting the
pre-refactor diagnostic for a foreign retained primitive. Candidate
`3130bc2b` updates that expectation to the shared guard and retains each
negative and the full original-state equality check. The original 1,360-case
Release run finishes with 1,358 passes and those two failures. Both fixed
suites pass their full Release and ASan/UBSan reruns, with 2,664 Normal and
2,736 Shift checks in each profile.
[Validation receipt](validation/atlas-worker-and-history-20261126.json)

### Baked preview work and combined build

Main's channel decoder `88f95028` reads only the selected baked plane and
uses the same sRGB conversion for byte samples. It keeps the original
sampler interpolation for source textures. The combined counterpart
`ff06dfb8` reproduces all ten 2048-pixel preview planes byte for byte
in Release and ASan/UBSan. The Release preview uses 0.983 seconds of CPU
versus 1.239 on its parent. The sanitizer pair uses 6.749 and 6.613 seconds
respectively. The existing strict history wait is being exercised on this
build. The main Release application links with the canonical DomeD toolkit
and passes five native bake, source UV and cache cases. The first combined
source UV test used a read-only scratch directory. The same binaries with
a writable scratch directory and both VRoid inputs pass in both profiles.
A separate candidate `8a4d7d35` extends the existing size-bounded
composite cache to authenticated HDR previews so editable history can
reuse them when the renderer releases its previous frame. Native Release
and ASan/UBSan cases pass for eviction, exact geometry ownership, explicit
physical emission keys and cancellation. The full-size worker is running.
The first full-size Clear Bake/Undo diagnostic with the cache still takes
15.49 seconds to restore the baked preview. The Release ownership probe
shows the 2048-pixel entry rebuilt after Undo. Its overlay already owns
275,696,172 bytes and the composed map separately owns a 104,857,600-byte
baked base. Candidate `feef71a8` completes the legacy preview in fresh
maps and attaches the exact immutable bake already owned by the HDR
packet. Its matched runs measure plane fidelity and history reuse under
the existing 512 MiB retention limit. Release reproduces all ten preview
planes byte for byte. The restored HDR frame and ordinary cleared frame
still require more than the cap together. Candidate `f9830df4` lets an HDR
entry survive one intervening ordinary cache insertion under pressure.
Additional pressure can evict it, and the foreground always receives its
composited frame. In the 2048-pixel Release Clear Bake/Undo control, the
same immutable preview survives and restores in 0.666 seconds. The
shared-owner build alone recomposes it in 1.601 seconds. The full-size
ASan/UBSan Clear Bake/Undo control also reuses that immutable preview,
publishing in 8.374 seconds without another build. Retention is
444,041,876 bytes against the 512 MiB cap. The same diagnostic needs
13.159 seconds to publish the ordinary cleared preview again on Redo.
The original full-size Bake, ordered Save, Undo and Redo test also passes
all eight ASan/UBSan checks with the cache candidate. It takes 633.363
seconds within the 900-second phase limit and peaks at 2,503,692,288
bytes under 4 GiB. The ordered file matches the observed second Bake
byte for byte. Redo publishes the baked preview within the existing wait
and restores the exact native state. The main-based port `ead80bb5`
passes the optimized link/version check and five focused bake, UV and
cache tests with the two CC0 VRoid inputs. Its fresh ASan/UBSan application
build, version check and the same five native CTests also pass. Main
includes this cache port.

Combined candidate `3cb2fe81` keeps the `ccbbe020` source baseline and adds
both atlas patches, the rendered XR readiness fixtures, and the two VRM1
diagnostic oracles. Six native cases pass in both profiles. Its full
software Release replay passes 153 checks. The matching full Arc replay
passes 146 checks including UV, then reaches the file workflow's 40-second
deadline after all 45 frames. The isolated replay reaches the same deadline.
Stacks show the ordered final Save waiting for the export worker's active
xatlas chart growth. The `b3b583b8` scheduler candidate
passes that full Arc replay through its existing background file checks.
An isolated pair with an extended observation limit terminates after
40.70 and 39.30 seconds respectively on the scheduler and combined
builds. Their native Save and glTF export finish, and the exported GLBs
match byte for byte. The full Arc rerun under the original limit again
passes 146 checks and times out in the same file workflow.

The sparse boundary grid candidates `24bd45a5` and `b949cfef` retain
cell order while resetting occupied cells only. Release and ASan/UBSan
analytic tests each check 574 intersections over 160 grids. Six native
cases pass per profile on the combined candidate. In four matched Arc
runs, both app versions save byte-identical native projects and GLBs.
The parent takes 44.57 and 44.16 seconds and the candidate takes 44.36
and 43.55 seconds. These observations used an extended diagnostic limit.
The original workflow budget is still 40 seconds. A separate candidate
`6cca3fc2` keeps each chart's ordered boundary across growth and merges
and uses it to refresh neighboring candidates. Six native tests pass in
each profile, along with the full 153-check software Release replay.
A test build compares its retained edge list to a full scan before every
intersection query. The four curved and perforated meshes produce
identical chart membership, topology and UV output in both profiles.
The matched Arc comparison retains byte-identical native Save and GLB
output. The parent takes 41.52 and 42.12 seconds and the candidate takes
40.73 and 39.52 seconds. Candidate `0fa8eaba` also visits grid cells
directly in traversal order. It passes the 574-check grid oracle and six
native cases in each profile. Two isolated Arc candidate runs complete
in 34.88 and 34.08 seconds. The matched parent takes 41.12 and 36.68
seconds. All four Save and GLB pairs are byte-identical. The original
software Release and Arc ASan/UBSan suites each pass all 153 checks
with unchanged file deadlines. The Arc suite attests 40 real device
witnesses, including the Files workflow on renderD129. Headless replay
of that workflow's recovered project finds 21.04 seconds in chart growth
and 11.04 seconds in placement search on the candidate. Experimental
packing-bounds patch `2d08e63e` preserves the exact output in both
profiles, including block-aligned packing. Its matched headless probe
changes placement search from 10.45 to 10.33 seconds, so it stays on
its own branch.

The main-based atlas port `66d31263` passes six native cases in both
profiles. Its software XR replay stops at the existing fixture's material
menu assertion after 48 checks. The prior main build fails the same
assertion with the same 48 passes and a byte-identical scene. Main
includes the atlas port. Its new replay `518a1d89` observes the rendered
Materials page and RGB sliders, uses separate ray gestures, and checks the
exact saved RGB values. The same main app binary now passes all 153
software checks and saves a second object with RGB `0.04, 0.12, 0.80`.
This changes only the test fixture and the exact skin Restore oracle.
The main Arc sanitizer replay passes the material and UV cases. It stops
after 146 checks at the Files deadline, after all 45 XR frames have rendered.
The main versus combined timing replay uses the same synthetic runtime and
produces four byte-identical native and GLB pairs. During the clean full
build, the combined binary takes 48.61 and 46.97 seconds and the main
binary takes 50.39 and 50.18 seconds in isolation. The diagnostic observes
completion after the 40-second test limit. The original passing combined
run and main timeout remain separate evidence.

Candidate `5c977be9` combines the exact qualified atlas source with the
matching full HDR preview cache source. Its full software Release and
Arc ASan/UBSan replays both pass 153 checks under the original deadlines.
Both produce the same GLB byte for byte. Khronos glTF Validator reports
zero errors and zero warnings on both files. The ordinary Document Import
worker imports the exported mesh and passes exact Undo/Redo. After a native
Save and re-export, the 20,320 triangles retain their positions, winding,
UVs, 60,960 corner normals and materials. The round-trip GLB also passes
Khronos validation with zero errors and warnings. Integration merge
`4f083e6e` preserves main's history, the later mapped-emission evidence
and the exact combined sources, assets, tooling and tests. The clean whole
Release build completed. The private suite recorded 1,359 passes, one
failure and zero skips across all 1,360 cases. Both previously failing
VRM1 allocation-fault cases passed. The one UV observer failure and its
corrected focused replay are recorded below. The full-size native HDR history passes eight Release
checks, with the ordered save matching the independent Bake capture.
The exact combined application
passes all 14 native Wayland checks through the nested canonical DomeD
compositor on Intel Arc, with no input drift or owned survivors.

The whole Release run exposed a synthetic UV readiness error in
`native-key-uv-openxr`. Three exact isolated replays reproduced the
unchanged Save. The observer counted 97 light pixels and missed selected
edges drawn in the DomeD accent. Fixture `f7877989` counts both colors
while requiring the enabled Apply indicator and completed controller
sequence. The corrected observer sees 212 chart pixels and passes all 26
checks on the frozen combined app and the current active-set app, including
a changed chart on Apply and exact native bytes after Cancel or focus loss.
The original full-suite result and the focused replay remain separate.
[Native XR UV observer evidence](validation/native-key-uv-rendered-atlas-20261126.json)
[Full Release regression evidence](validation/combined-atlas-hdr-full-release-20261126.json)

The combined ASan/UBSan history run accepts the original Bake, writes the
exact ordered Save and restores the exact native state through Undo/Redo.
Redo's preview misses the original ten-second wait. A separate sampled
Clear Bake/Undo run reaches the same publication boundary in 12.292 seconds
with the same texture-map owner and no additional composite build. Four
mesh-worker stacks show the prepared-color numerical validation under
`MaterialSurfaceQuery`. Candidate `b458d7bd` reuses numerical bounds across
jobs through exact weak owners and the existing image and field content
checks. It keeps all receipt and cancellation checks, and clears the cache
on a new document generation. Both profiles rebuild all 26 affected core
translation units and link the app and test targets. Release passes 3,471
memo checks and all eight 2048-pixel history checks. The ordered Save bytes
match the independent Bake capture. The focused ASan/UBSan Clear Bake/Undo
probe now restores the same texture-map owner in 9.485 seconds with the original
ten-second wait and no additional composite build. It also completes ordinary
Redo. This probe and the original history replay use the same captured project.
The full sanitizer history test retains its independent Bake, ordered Save and
Redo preview assertions and now passes all eight checks. The ordered native
Save matches the independent Bake capture byte for byte, including exact
Undo/Redo. The sanitizer run stays within the original 900-second and 4 GiB
limits.

Main merge `dd69136a` integrates the exact tested port `fa288931`.
Clean optimized and sanitizer application builds both pass all eight
native cases. The same applications pass all 153 checks in software
Release and on Intel Arc with ASan/UBSan through the real OpenXR loader
and a synthetic runtime. The Arc Files workflow attests renderD129.
The separate cache sanitizer run passes 3,471 controls, including 3,438
allocation-denial cases. Combined candidate `3e4f1756` has identical
application, build, test, asset and third-party inputs to `b458d7bd`.

The wordwise atlas candidate `19f125ae` checks clipped overlap without
splitting aligned chart words. A matched native export keeps the same
GLB and native file bytes while packing placement search drops from
14.01 to 3.07 seconds. Both profiles pass 734,580 independently evaluated
overlap cases and six native cases. The software Release replay passes
153 checks. The Arc run during the whole build stops after 135 checks
at paint startup. The main port `5c8c8fb1` passes six native cases in each
profile and the complete 153-check software Release and Arc ASan/UBSan
replays with the original Files deadline. Main includes this packing change.
In four matched Arc Files runs, the previous build takes 44.56 and 43.56
seconds and the new build takes 33.11 and 32.31 seconds. All four produce
byte-identical GLBs and native projects. Integration merge `5ae10f18`
preserves current main with identical combined sources, build inputs and
tests to `19f125ae`.
An experimental sorted-frontier child `4021dc13` keeps four mesh outputs
exact, including 57,311 comparisons of cost ties and candidate face order.
A matched headless run drops from 38.38 to 34.60 seconds overall.
[Atlas packing and HDR publication evidence](validation/atlas-packing-and-hdr-redo-20261126.json)

The headless `--export-project` port `7470d805` routes standard GLB export
through the same Document worker as the native application. Both Release
and ASan/UBSan produce the exact Files workflow GLB for the ordinary
sculpt. A separate native fixture with genuine physical emission paint
now exports and reopens to the exact original editable HDR scene. The
prior executable refused this fixture before writing. Both new builds
emit the same HDR GLB and pass Khronos validation without errors or
warnings. A truncated project leaves an existing GLB byte-identical.
[Preview and integration evidence](validation/hdr-preview-composite-20261126.json)
[Cache and Arc rerun evidence](validation/atlas-grid-hdr-history-20261126.json)
[Combined OpenXR and independent GLB evidence](validation/combined-atlas-hdr-openxr-20261126.json)

## Texture-set bake recipes

Candidate `fe16a684` persists individual Scene40 texture-field Bake recipes
while retaining shared raster storage. Plain Scene40 projects still encode
through the same legacy records. A saved project with three distinct
current, retained and additional-field source/cage contexts reopens and
saves byte for byte. Five suites pass in Release and ASan/UBSan, including
20 focused recipe checks and exact output parity between profiles.

Deleting a recipe source and appending the same project exposed an
additional-field reference bug. Candidate `273344dc` keeps original IDs
and marks deleted live references unavailable. Native append remaps current
and retained recipe sources and cages to the new object namespace. Both
profiles pass all five suites again, including 27 recipe checks across the
two paths and exact current and retained Scene replay.

The original prepared-polygon probe exposed an origin ownership mismatch.
Native prepared paint then passed deletion, append and byte-exact reopen
on `ef96e7c2`, while the prepared PBR path found a second retained recipe
in canonical UV history. Candidate `c0c1265c` rebases both kinds of
material owner and shares their authenticated sampling and preview data.
Archives explicitly identify shared sampling with earlier-node references,
checking the actual geometry and original Paint owners. Release and
ASan/UBSan each pass 75 prepared recipe controls across native paint and PBR, including
deleted-source persistence, append and forged archive refusals.

The unchanged Paint6 fixture expected older exception wording. Its
failure reproduces on main. Test-only `a3d59082` checks the exact missing
physical-context refusal and passes all 16,407 controls against both
existing Release cores and the canonical candidate's sanitizer core. The original failures and corrected results are
preserved. Combined application `b89b1f8c` pairs the recipe transport with
the admitted HDR fix. Its test-only companion `6b5d338e` passes all ten
native cases in optimized Release and ASan/UBSan. The matching applications
each pass all 153 synthetic OpenXR checks, with exact voxel Undo bytes.
The sanitizer XR process uses Intel Arc at `/dev/dri/renderD129`.
Main integrates the qualified recipe-persistence source as `06d1c5fe`.
[Texture-set recipe and reference evidence](validation/texture-set-bake-recipe-20261126.json)
[Combined runtime evidence](validation/texture-set-recipe-runtime-20261126.json)

Main merge `70e9855d` adds Bake, Clear and Recall for the selected plain
native texture set. Projection uses the selected triangles, their complete
mesh tangent frame and an optional full matched cage. A plain source with
several texture sets supplies each hit's own material and maps. The Release
and ASan/UBSan native cohorts each pass all eight tests, including ordinary
Bake and 22 active-set assertions. The finalized app passes 15 desktop checks
through nested canonical DomeD and 19 synthetic OpenXR checks per software
Release and Intel Arc sanitizer profile. Cancel and focus loss preserve
original project bytes. Accepted outputs match the independent recipe
replay and agree byte for byte across the XR profiles. The original
llvmpipe sanitizer run saved the exact accepted project and reported a
112-byte leak at teardown, with both allocation addresses in Mesa's
libgallium mapping. The Arc replay kept leak detection enabled and exited
cleanly. Retained prepared targets and physical-input verification remain open.
[Active-set acceptance and original leak evidence](validation/active-texture-set-bake-20261126.json)

Main merge `72155951` adds static retained texture sets as Bake sources for
ordinary and selected plain targets. Each hit uses its source field's actual
original paint coordinates and before/current normal frames, including
prepared Core PBR normal textures and absolute FLOAT emission. The worker
shares the authenticated corner streams and preserves the source project.
The mixed Scene40 preflight now opens the same saved bytes when retained
source fields and plain Bake recipes coexist. It rejects a plain recipe with
a forged set reference.

Release and ASan/UBSan each pass all ten focused tests and 569 retained-source
assertions. The exact app passes 15 native Wayland checks through nested
DomeD and 19 synthetic OpenXR checks per software Release and Intel Arc
sanitizer profile. Both XR profiles save identical bytes, including exact
Cancel and focus-loss results. The fresh Release build for this checkpoint
finished all 1,766 build steps. Its 1,334-test regression is running.
[Retained-source Bake evidence](validation/retained-texture-set-bake-source-20261126.json)

Main merge `7ae33ac1` adds affine placement for plain and retained
texture-set donors. Bake uses the viewport's placed normals and tangent
handedness for shear, reflection and nonuniform scale. Reflection changes
the front-face test while source triangle and corner identities stay
stable. The native tests include a rotated and scaled recipient, original
paint coordinates, prepared PBR normals, FLOAT emission and front-only
projection from a reflected plain donor.

All ten focused tests pass in both Release and ASan/UBSan, with 1,100
retained and affine assertions in each. The exact build passes 15 nested
DomeD Wayland checks and 19 synthetic OpenXR checks per software Release
and Intel Arc sanitizer profile. Both XR profiles produce identical
native projects.
[Affine-source Bake evidence](validation/affine-texture-set-bake-source-20261126.json)

Main merge `1afdbf95` adds world-metric Bake for affine native targets,
including prepared normal targets and selected plain texture sets. Rays, AO
and independently placed cages use physical distances. Normal encoding uses
the target's original corner tangents placed in the rendered frame, including
reflected handedness. Projected maps preserve local geometry and placement
and publish through the existing selected-field, history and Save paths.

Ten focused tests pass per Release and ASan/UBSan profile, with 1,146
source and target assertions each. The exact build passes 15 nested
DomeD Wayland checks and 19 synthetic OpenXR checks per software Release
and Intel Arc sanitizer profile. The two XR replays produce byte-identical
native projects. In the independent translation probe, moving all three
objects by several million metres preserves the raster bytes for 780
projected texels and 3,900 projection and AO rays. Retained writable
targets, deformed retained donors and physical-device acceptance remain open.
[Affine-target Bake evidence](validation/affine-target-bake-20261126.json)

Main merge `df636b4d` adds Bake, Clear and Recall for selected retained
Core PBR targets. The worker rasterizes material projection in the
retained paint grid and uses a separate pass when the original normal
coordinates differ. It encodes projected normals in the inverse of the
actual placed before-to-current frame and keeps the original normal
field in the new field's ancestry. Clear restores the inherited bake
while keeping the last recipe. Set selection uses the existing FLTK
dialog and XR set commands. Scene40 preserves both the authored member
and its original record, and the existing Scene41 envelope carries
retained FLOAT baked emission.

Eleven focused native tests pass in Release and ASan/UBSan, with 76
retained-target checks in each profile. Seventeen nested DomeD Wayland
checks cover selection, Bake, Clear, Undo and ordered Save. Nineteen
software and nineteen Intel Arc ASan/UBSan synthetic OpenXR checks
cover Recall, accepted Bake, cancellation and focus loss. The two XR
profiles produce byte-identical native endpoints. An independent
15-point reflected world-normal comparison measures a maximum vector
error of 0.000935. Portable LDR PBR output uses the exact normal image from
each field. The broader production gate still includes N-only retained
recipients, deformed retained sources and physical input.
[Prepared retained-target Bake evidence](validation/retained-target-bake-20261126.json)

The follow-up fixes a prepared retained project's standard GLB export.
A false HDR capability in its material archive had routed the project
through the physical-emission exporter. The normal GLB worker now
exports the actual active and neighboring material primitives. A cold
headless export of the accepted Wayland/XR scene is byte-identical in
Release and ASan/UBSan. The genuine HDR export worker also passes in
both profiles. Per-field portable HDR export remains open.

The broader 1,334-case run on the older retained-donor build exposed
a separate UV1 archive diagnostic. The reader now rejects writable
alternate-UV data before calling the native bake installer if the
input lacks its owning Paint4 context. The unchanged failing fixture,
its valid paired UV Bake and both retained bake roles pass in Release
and ASan/UBSan.
[GLB worker and UV archive evidence](validation/retained-target-export-worker-20261126.json)

Main merge `d88726a5` adds retained Bake for native authored normals
without an inherited normal map. The selected field owns a normal detail
image on the original paint grid. Its coverage keeps the inherited
smooth normal outside projection. Successive partial bakes keep the
earlier covered pixels. Clear restores the original field and leaves its
last recipe available. Scene40's source member owns the new normal
image in the existing archive. Scene41 also carries FLOAT emission.
That milestone exported constant-frame LDR GLB with the actual
field image and authenticated tangent basis.

The twelve focused tests pass in each Release and ASan/UBSan profile,
with 112 new native normal checks. A separate primary-field test passes
59 checks per profile, including repeated partial Bake and original-grid
FLOAT replay. The independent software and Intel Arc renderer matrices
each check 4,058 baked and 4,058 unchanged field pixels over four
reflection/winding cases. Maximum RGB8 error is one. Seventeen nested
DomeD Wayland checks and 19 synthetic OpenXR checks per renderer pass
with exact native Save, Cancel, Undo and focus-loss endpoints.
Physical input and deformed retained donors remain open.
[Native retained-target Bake evidence](validation/retained-native-target-bake-20261126.json)

### Portable retained normal bakes

Product `33bd2460` exports static LDR native normal bakes with varying
authored normals to Standard and Editable GLB. The exporter transports
the original corner normals and selects a normal texture with a matching
explicit tangent frame. Prepared Core PBR fields preserve their original
image bytes when the three emitted tangent columns agree. The fallback
can allocate separate per-triangle normal coordinates and preserves
source texel alignment where the chart fits. Editable UV0, paint
coordinates, geometry and the native Scene retain their original data.

Twelve focused tests pass in each Release and ASan/UBSan profile.
Each profile checks 6,500 directions with a maximum sampled error of
0.00556 radians. A separate alternate-atlas fixture checks 5,151
directions. Standard and Editable GLB bytes agree across profiles and
pass Khronos validation with zero errors and warnings. Dome reimport
preserves the full silhouette and differs by at most one RGB8 level in
two views on software GL and Intel Arc. The exact Release application
passes 17 nested DomeD Wayland and 19 synthetic OpenXR checks.

A varying field with opposing baked directions is rejected before
writing a destination file. Cross-renderer reflected tangent handling,
per-field portable HDR, deformed source fields and full physical input
qualification remain open.
[Portable retained-normal evidence](validation/retained-smooth-glb-20261126.json)

The historical `5ff0da2b` full Release run finished with 1,307 passes
and 27 failures. Five sculpt/scene failures reproduced on export
candidate `55a5bc69`, including the dense paged sculpt baseline
exceeding its work limit. The archive preserves the full failure list
and the scoped reproductions. A complete combined regression on the
latest product remains open.
[Raw validation and regression archive](validation/retained-smooth-glb-20261126.tar.gz)

### Cold sculpt chunk construction

Product `a2b46ea7` collects canonical edge representatives in a single
cold pass and records each cell's draw-run bounds while assembling its
final triangles. The 24,001-sample ray corridor builds within the
unchanged 16-million-step default and publishes its native preview.
The candidate and the earlier kernel run with a larger diagnostic
budget produce the same position, normal, index, origin and ordered
draw-run digest, with 306,020 chunk vertices and 96,008 draw runs.
The smaller 12-million-step diagnostic budget still refuses.

The existing native paged-ray test passes all 90 cancellation,
replacement and shutdown checks. The scene, held preview, mask scalar
and controller fixtures now exercise the actual chunk owners. Sixteen
selected tests pass in each Release and ASan/UBSan profile. The separate
Arc A770 render tests cover exact pixel parity, ordered draws, mask
values and GPU-state recovery. The combined app also passes 17 nested
DomeD Wayland checks in the Bake and universal-menu smoke workflow.
The earlier 27-case failure list remains historical. These results
close the five reproduced sculpt/scene failures for this candidate.
The full latest regression and physical device acceptance remain open.
[Cold sculpt build and runtime evidence](validation/sculpt-cold-chunks-20261126.json)

### Plane cut material and cancellation recovery

Product `fadacc00` resolves the actual editable paint field on the Cut
worker. Desktop and controller Cancel both acknowledge an ordered
asset request, preserve the exact draft and source, and allow the same
preview to be applied again. The protected sculpt fixture now reads
the actual chunk mask packets and confirms that the cap stays
unmasked.

Plain texture-set cuts use the complete authenticated face partition.
The shell Bake keeps each field's color, roughness and FLOAT radiance,
including spatial brush detail on a reflected and sheared source.
The new static affine outputs have world-oriented geometry and a group
pivot at the original object origin. The hidden source retains its exact
affine placement and editable fields. Standard GLB carries the visible
shell and cap, and its native payload restores the complete Scene
including hidden fields and FLOAT emission. Both native Undo/Redo
and cold reopen reproduce the original payloads.

Twelve registered tests pass in each Release and ASan/UBSan profile.
The test matrix covers the native Cut, exact cancel/retry, colored
source admission, ordered/held publication and rendered regressions.
Twenty-one synthetic OpenXR checks pass in each software Release and
Intel Arc ASan/UBSan profile. The relinked application passes the
separate 17-check nested DomeD Wayland Bake and universal-menu smoke
test. Texture sets with incompatible material policies and retained
source domains still need their own Cut representation. A clean
latest full regression and physical device acceptance remain open.
[Plane cut and FLOAT validation](validation/cut-owning-materials-20261126.json)

### Current controller regression fixtures

The import, emission and two editable-export fixtures now exercise the
33-page controller menu and the added texture and colour-blur actions.
The anatomical binding fixture selects Surface Heat at the upper Method
endpoint and Anatomical at the preceding detent. Method selection leaves
the Scene and history intact. The following Bind, ordered Save and Undo
operate on both bundled CC0 VRoid bases.

All four menu and export cases and both 35-check anatomical replays pass
in Release and ASan/UBSan. The frozen full Release run started before
these fixture changes and still uses the earlier test sources.
[Controller fixture evidence](validation/controller-page-fixtures-20261126.json)

### GPU store retirement and sculpt projection

The shared OpenGL store ledger retains the oldest pending completion point
alongside the latest submission. The renderer observes retirement on steady
views and through continuing edits. Stores remain charged until their fence
completes. Retiring an alias can release backing storage at the same proven
epoch, while an independently used backing store keeps its later epoch. The
baseline fails the same real-buffer regression. The new ledger passes 106
software and 108 authenticated Intel Arc checks. The renderer recovery suite
passes 828 software and 831 Arc checks with actual GL faults, bounds and retry
controls. The production path uses zero-timeout fence queries.

Visible Scene projection now uses sculpt chunks alongside packed meshes for
occlusion. Opaque sculpt geometry blocks the image. Hidden and ghosted
objects, fully transparent surfaces and Target Only mode let it reach the
target. The PBR regression checks authored and PBR alpha roles through the
published scene query and gates the actual worker to check publication races.
The native probe reproduces projection through an opaque sculpt volume on
the earlier core and passes all 124 assertions with the fix.

The component matrices pass 12 renderer and seven projection tests per
Release and ASan/UBSan profile. The combined product passes eight targeted
tests per profile, 31 synthetic OpenXR checks per software and Intel Arc
profile, and 17 nested DomeD Wayland checks. The full Release sweep uses
the earlier plane-cut source. Physical-device acceptance remains open.
[GPU retirement evidence](validation/steady-gpu-retirement-20261126.json)
[Projection and combined application evidence](validation/renderer-projection-combined-20261126.json)

### Current selection and isolation regressions

The selection and isolation fixtures now check the working material-aware
ray query used by ordinary painted editing. The modal fixture samples an
actual placed sculpt chunk after Cancel, close, focus loss, tracking loss
or Confirm, then checks that the still-held trigger cannot change the scene.
The three previous fixtures reproduce their old assumptions on the frozen
plane-cut build. The updated cases pass 257 checks per Release and ASan/UBSan
profile. The same application passes 11 synthetic OpenXR checks each on
software GL and Intel Arc for direct selection, multiselect, translucent
reference meshes and the rendered hierarchy.
[Selection fixture evidence](validation/selection-fixtures-20261126.json)

### Creator VRM0 export on current main

The selected-avatar worker now reconstructs the certified creator shape
from its embedded licensed source and saved controls. Shaped CC0 VRoid
avatars export their complete skin, current pose and morph weights with
refitted first-person and spring metadata. The generated unlit groom
uses its own genesis and material identity and shares the avatar skin.
Supported UV seams preserve the original rest corner and accessor
identity while exporting the edited UVs. A common affine placement is
emitted through the hierarchy for uniform creator shapes and for shaped
avatars without spring geometry.

The earlier core refuses the same shaped groom fixture. All 11 Release
cases pass, including 460 independent shaped-avatar checks across both
CC0 bases. Nine matching ASan/UBSan cases pass at this checkpoint. The
shaped-avatar and native source-hint cases are still running in the
full sanitizer matrix. The optimized Intel Arc consumer passes 27 checks.
The combined and isolated Arc sanitizer runs stop at the canonical
preview readiness check. The software sanitizer consumer passes that check.

Native Wayland export and chooser cancellation pass ten checks on DomeD
`acc2b70a`. The exact app also reopens and saves the authoring project
byte for byte in synthetic OpenXR startup on software GL and Intel Arc.
All 32 emitted files pass the pinned VRM0 schema and Khronos glTF validation
with zero errors. Khronos reports 647 extension-name and skinned-node
hierarchy warnings. The 13 completed placement and normal-frame files
match across Release and ASan/UBSan, and the seven Arc consumer files match.

The path requires verified creator provenance, compatible material
roles and one shared rig placement. Older generated grooms without a
genesis record, arbitrary creator rest edits, nonlinear spring refitting
under general affine placement and external dynamic spring simulation
remain open. The separate full Release regression still uses the
earlier plane-cut snapshot.
[Creator VRM0 evidence](validation/creator-vrm0-current-20261126.json)

The frozen ASan/UBSan run subsequently passed all 11 cases, including
both cases still running at the Release checkpoint. All 31 emitted files
match Release byte for byte. The release viewer's seven Intel Arc
consumer files also match. The same sanitizer binary passed the
isolated five-check canonical workflow on Intel Arc and software GL
with the original readiness deadline. Two earlier Arc readiness failures
remain in the evidence. Stack samples locate the expensive work in
CPU source-image sampling inside the native paint composite.
[Completed sanitizer and format evidence](validation/creator-vrm0-strict-closure-20261126.json)

### Source texture sampling during paint preview

The CPU paint composite validates each source view once and precomputes
wrapped taps per output row and column for axis-aligned UV transforms.
Coupled transforms evaluate the same sampler at each output texel. Both
paths use exact byte-to-float decoding and the original accumulation
order. The scalar sampler keeps its original source and coordinate
validation. An independent reference checks 183,816 samples per profile
across sRGB and linear data, all wrap combinations, source filtering,
and diagonal, reflected, constant and coupled UV transforms.

The cold canonical avatar worker takes 3.68–3.93 seconds in optimized
Release on software GL, compared with 8.91–11.34 seconds on the prior
core. Two sanitizer captures on Intel Arc take 22.32 and 25.80 seconds,
both within the original 30-second deadline. The prior captures take
20.70 and 35.64 seconds. All captures reproduce the independent rendered image and
canonical VRM output. Each native profile passes ten selected source,
paint, material, cache and renderer cases. The seven normal-frame VRM
outputs match the prior files byte for byte. Nested DomeD Wayland passes
ten selected-avatar checks and emits the prior exact VRM. The synthetic
OpenXR startup and exact Save pass on software GL and Intel Arc.
[Source sampling validation](validation/paint-source-grid-20261126.json)

### Current native paint resolution

The universal Paint menu opens the FLTK resolution picker for an original
source mesh. The XR Material Texture Sets page uses the same detached
worker. Choosing the current size preserves the existing raster. Enlargement
copies the stored planes and skips empty tile footprints. Reduction measures
common paint, masks, alternate PBR color, and FLOAT/legacy emission. It also
compares the visible overlay over common footprints while honoring padding.
An over-budget or out-of-tolerance request leaves the source Scene intact.

Both verified CC0 VRoid faces go from 128 to 256 and back to 128 with every
tested authored color, mask and hidden emission byte recovered. Both empty
faces resize to 2048. The desktop worker enlarges the sparse painted face to
1024. A separate ordinary native mesh preserves hidden FLOAT emission with
sub-UNORM8 coverage. Release and ASan/UBSan with leak detection each pass
three suites, and all seven native project files match byte for byte.
Nested DomeD Wayland passes 12 checks through the actual FLTK dialog and
universal menu. The OpenXR loader passes 18 synthetic-controller checks each
on software GL and Intel Arc, including the rendered dialog, Save, Undo and
Redo. All three runtime paths write the same 256-pixel project bytes.

Prepared and baked sampling domains, raw linked-source HDR authoring,
accelerated painted resampling and physical headset checks remain required.
The fresh combined Release build uses frozen `d9ea0716` in
`artifacts/native-grid-combined-source-20261126`. Follow the user service
`ds-native-grid-combined-release-20261126.service` and its status in
`artifacts/native-grid-combined-release-20261126/status.json`.
[Current resize evidence](validation/native-authored-grid-20261126.json)

### Matching topology Bake

The FLTK Bake dialog and XR Projection Policy panel expose an explicit
matching-triangles mode. A source and target must share ordered vertices
and triangle indices. The bake interpolates the corresponding source point
for each covered target texel and tests signed front/back and total
displacement in the existing projection metric. Partial mode keeps previous
bake samples where the new source misses. The existing backface and AO
paths apply and the sampled material still follows the true source triangle.
The worker uses the existing normal, color, material and FLOAT emission
resolvers. The FLTK dialog disables the cage in matching mode. Explicitly
choosing a cage in XR returns to ray projection.

Matching recipes use recipe v2 and the ordinary ray recipes retain their
v1 encoding. Native fixtures cover the whole target of a displaced source
that the ray mode partially misses, a measured normal gradient, FLOAT
radiance, AO ray counts, preserved misses, wrong index order, cage conflict,
detached cancellation, exact Save and history. Both original CC0 VRoid
FaceSkin probes use real displaced detail with prepared normals and a
common scaled group. Their 256-pixel grids record 50,680 and 49,931
projected samples and zero projection rays. Both projects match byte for
byte between Release and ASan/UBSan with leak detection. The eight focused
native suites pass in each profile. Nested DomeD Wayland covers keyboard
selection, Cancel, Bake, Recall, Save, Undo and Redo. Both
synthetic OpenXR profiles exercise the rendered policy and use the same
native worker. All three frontend runs save the same bytes. Physical
headset verification, the complete current regressions and broader
integration work remain open.
[Matching Bake evidence](validation/matching-bake-20261126.json)

The older plane-cut Release job on `fadacc00` has completed with 1,318
passes, 18 failures and zero skips. Its evidence retains the original
test outputs and candidate identity. On the current matching Bake
product, emission controls, editable XR export and native MToon HDR
pass the unchanged tests. The polygon archive diagnostic and the previous
prepared-normal and VRM1 expression guard fixtures still fail their
assertions. The separate combined Release build on frozen `d9ea0716`
remains active.
[Full plane-cut Release results](validation/full-release-fadacc00-20261126.json)

### Retained archive depth and normal authoring regressions

The retained ownership walker memoizes each validated owner's longest
descendant path. Revisiting the owner under a deeper route charges that
remaining depth against the existing limit. An independent probe uses two
objects with shared polygon history. The earlier core accepts the graph
after visiting the shorter route. The revised core reports the depth refusal.
The archive tests also exercise an in-budget shared graph, an actual cycle
and byte-identical preservation of an existing project after refused Save.

The prepared-normal regression now uses a genuinely prepared donor with
a clear target. Matching topology Bake reproduces the non-neutral normal
field within two RGB8 levels, retains exact source and frame owners, and
continues through the real UV editor. The VRM1 regression explicitly removes
base and morph tangents for the generated-frame refusal, and uses a separate
real authored-tangent asset for the rotated normal UV check. It samples
independent core and MToon transform coefficients and tests exact native
archive replay. Static Apply retains fixed editable paint. The mixed moving
upper-role expression remains guarded during dynamic export. All seven
selected suites pass in Release and ASan/UBSan with leak detection, with
five byte-identical output files across the two profiles. Intel Arc passes
39 normal consumer assertions. Across nine pose and morph combinations
the independent renderer agrees within one RGB8 level.
[Retained archive and normal evidence](validation/retained-depth-authoring-20261126.json)

### Native affine Bake donors

Product `6f11e65e` uses the ordinary Bake chooser for hidden affine native mesh
and sculpt donors. The reflected, posed retopology fixture transfers sparse
color and physical FLOAT emission onto the applied patch at 2 mm projection
bounds, with exact source retention, ordered Save, reopen and Undo/Redo.
Native tangent-map transfer preserves source winding and reflected handedness.
The translated sculpt at 2 m projected all 4,096 texels after recentering the
projection workspace before float conversion. The unrecentered fixture and
independent mesh probe preserve the earlier degenerate-triangle failure.

The exact build passes eight native CTests in both Release and ASan/UBSan with
leak detection. Release also passes the registered affine OpenXR retopology
test with 27 checks after allowing the full controller material edit to finish.
The production app passes ten nested DomeD Wayland checks and ten synthetic
OpenXR Bake checks each in software Release and Intel Arc ASan/UBSan. Native
Release and sanitizer patch outputs match byte for byte. The two XR outputs
also match each other. Their controller settings differ from the desktop test.
Original and prepared affine material domains and physical headset use remain
open. [Native affine Bake evidence](validation/affine-native-bake-20261126.json)

The older `d9ea0716` combined suite remains live. Its first observed failure
is the allocation partition `canonical-paint37-key-replace-fault-part-86`.
The native child completed all 345 prefixes and exited successfully. The outer
ELF observer captured Python mappings during child startup. The shared observer
now checks executable identity before and after sampling. A gated child verifies
the Python-to-native transition. With the original allocation binary and
fixture, partition 86 passes on a fresh plan with the exact original native
result. The original wrapper failure remains in the older suite log.

### Affine authored normal sources

Product `71f60afa` applies the same normal and tangent placement as the
viewport to each evaluated source corner. It keeps separate original UV roles,
inverse-transpose normals, linear tangents and reflected handedness. Initial
prepared normal planes use the existing source decoder in that placed basis.
Imported source skin positions reuse the authenticated original joint graph and
enter the centered Bake metric before float conversion.

Fixture `d087d27d` verifies a real imported authored VRM1, independently posed
VRM0 and VRM1, and initial prepared normal donors. The independent samplers
observe both normal roles. Three native matching outputs are byte-identical
between Release and ASan/UBSan with leak detection. The exact original skin
test distinguishes centered double evaluation from shifting pre-rounded world
positions. The focused replay retains exact source ownership and ordered
Save, reopen, Undo and Redo. On the earlier fixture, strict ray projection of
coincident edges missed 87 texels, while matching triangles covered all 3,969.
The inset ray fixture projected all 3,969 through the public controls.

Advanced retained UV and polygon normal domains and physical headset
verification remain open.
[Affine artist Bake and allocation observer evidence](validation/affine-artist-bake-20261126.json)

### Coincident Bake rays

Product `c9929606` first performs the existing exact ray query. For a miss, it
checks real source edges against the same finite depth segment and a radius
derived from float spacing at the target before and after recentering. The
query keeps source corner weights and shares the ordinary triangle work limit.
Exact hits, AO rays, backface policy, and partial-miss coverage keep their
existing behavior.

The original imported VRM1 chart had 87 ray misses at texel centers on
coincident borders. Every observed miss passed within about 0.11 micrometres
of a source edge. The revised build projects all 3,969 texels, with both normal
planes matching the corresponding-triangle route to within two byte levels.
The tests cover actual deeper-hit precedence, a genuine lateral gap, and
out-of-range front and back endpoints. Release, ASan/UBSan, nested DomeD
Wayland and software and Intel Arc synthetic OpenXR exercised the fix.

The fresh all-target Release build on frozen `c9929606` is running in
`ds-coincident-bake-ray-full-release-20261126.service`. Its predecessor on
`d9ea0716` completed with 1,330 passes, eight failures and one aggregate case
skipped because its allocation-partition dependency failed. Focused follow-ups
cover all eight failures. The archive preserves the original results and the
separately verified corrections.
[Coincident ray evidence](validation/coincident-bake-ray-20261126.json)
[Completed older Release sweep](validation/full-release-native-grid-20261126.json)

### VRM0 export regressions on main

Commit `a5a54e91` creates modified VRM0 fixtures before import, so the normal
importer assigns their material, rig and source identities. The tests preserve
the bundled creator hash check and its refusal when embedded bytes change.
The selected-avatar worker exports a painted derivative while ordered Save
retains the exact editable scene. A missing derived normal frame still refuses
export and preserves an existing file.

The two CC0 bases pass 179 checks each in Release and ASan/UBSan with leak
detection. Independent vertex-color and MToon consumers pass 63 checks in
each of software Release, software sanitizer and Intel Arc A770 Release,
with at most one RGB8 level of difference. All 15 consumer VRM files agree
byte for byte across profiles. Both selected-avatar exports and both
ordered native saves also agree between Release and sanitizer runs.
The integrated all-case sweep continues.
[VRM0 export evidence](validation/vrm-derived-source-20261126.json)

### Bake from UV-edited prepared normal sources

Bake now accepts a prepared normal source after either Rasterize or Retain
Source. Rasterize samples the edited atlas. Retain Source samples the saved
PBR and MToon coordinates with their paired normal detail. Both paths use the
placed, posed corner frames. The worker checks the complete UV replay graph
against its existing quota and pairs the resolver with the current normal,
material and sparse paint owners before projection.

Release passes 16 tests and ASan/UBSan with leak detection passes 15. Each
profile passes 263,498 advanced checks, including 17 normal and material
cases, four reflection/shear cases, and rejection of missing, foreign or
stale authority. Across the sampled cases, the maximum second-Bake normal
component error is 0.004875 against the 0.035 limit. All 39 native project
files match byte for byte across the two native profiles. Nested DomeD
Wayland, software synthetic OpenXR and synthetic OpenXR on Intel Arc A770
each pass 20 public action checks. All three routes save the same accepted
project bytes for each UV method.

The all-target build on frozen `afd3d40c` runs in
`ds-uv-edited-normal-bake-full-release-20261126.service`. Its full test run
queues behind the already-running `c9929606` sweep.
[UV-edited normal Bake evidence](validation/uv-edited-normal-bake-20261126.json)

### Bake from a converted native normal field

The shared Bake worker now accepts a mesh with a converted native normal
field, including sources with retained normal UV correspondence and current
skin or shapekey changes. It samples the two stored normal planes in their
retained coordinate domain. After Clear Bake it evaluates the live intrinsic
normal. Paint, material and FLOAT emission keep their own sampling data.
The worker pairs the normal resolver with its exact material snapshot.
Bound polygon texture-set fields keep their existing separate resolver.

All 17 focused Release tests and 16 ASan/UBSan tests with leak detection
pass. The 32-case native matrix and the affine and rejection controls pass
525,112 checks per profile, with maximum sampled rebake
normal error 0.004809 against the existing 0.035 bound. The fixture checks
exact native Save/reopen and Undo/Redo, and transfers painted FLOAT emission
above 7.5. All 67 native fixture projects match byte for byte between the
two profiles. The dependent Save regressions hold the real Bake until Save
has queued, then exercise the original failure. The prepared-source fixture
passes 20 runs and 40 dependent Save refusals with exact prior bytes.
Nested DomeD Wayland and synthetic OpenXR on software GL pass 20 public
checks each. Intel Arc A770 synthetic OpenXR passes 20 checks each with the
Release and sanitizer applications. Each route saves identical project bytes
for a given field state.
[Canonical Bake source evidence](validation/canonical-donor-current-20261126.json)

### Bake from independent writable paint grids

Native and canonical source meshes remain eligible after UV edits that keep
their writable paint coordinates. Bake maps each source hit through its
owning paint corners for colour, material and FLOAT emission. Normal fields
and original texture roles keep their own coordinates. The worker binds the
exact immutable material snapshot and the paint correspondence to the source
resolver. This also admits the tested prepared polygon source with separate
PBR colour and normal domains.

The 64 native and canonical cases pass 619,644 checks. The eight combined
colour and normal cases and the LDR and HDR app-ready cases pass 346,313
checks. Maximum sampled rebake normal error is 0.004871 against the existing
0.035 bound. The cases include current poses and keys, reflected and sheared
placement, HDR above 7.9, and exact ordered Save, reopen and Undo/Redo. The
19-test focused Release suite and the 18-test ASan/UBSan suite with leak
detection pass. Both profiles pass the same native checks. The 130 native
and canonical projects match byte for byte. The 18 joint projects differ
only in a generated import group name containing the fixture process ID.
Nested DomeD Wayland, software OpenXR and Intel Arc A770 OpenXR with the
Release application each pass 30 public checks. All three routes save
identical project bytes for each tested source family.
Intel Arc with the sanitizer application also passes 30 public checks and
saves the same accepted project bytes.
[Independent writable source evidence](validation/independent-writable-donor-20261126.json)

### Bake into canonical meshes with retained writable UVs

The shared Bake worker uses the target's retained writable UVs for colour,
material, AO and FLOAT emission. It projects PBR and MToon normals in their
separate normal field. The normal pass preserves the FLOAT emission
representation through validation. Before the fix, a low-dynamic-range Bake
used the display coordinates and a FLOAT emission donor could fail with
`Invalid texture image`.

Three cases distinguish the display, paint and normal coordinates, including a
seam split and a partial HDR projection. The complete material and normal
maps match the independent writable-atlas control. Matching-triangle cases
project 2,304 texels with zero rays. Partial HDR projects 1,152 texels and
preserves all 1,152 missed texels. Existing layers and sampling owners stay
attached. Dependent Save, reopen, Clear Bake and exact Undo/Redo pass.

The focused Release and ASan/UBSan cohorts each pass ten tests, including 77
recipient checks. Nine native fixture projects match byte for byte. Nested
DomeD Wayland and synthetic OpenXR on software GL and Intel Arc A770 each pass
ten checks and write the same accepted bytes. The Arc run uses the sanitizer
application. Physical headset qualification remains open.
[Canonical writable recipient evidence](validation/canonical-writable-recipient-20261126.json)

### Bake into plain native meshes with retained writable UVs

The shared Bake worker now uses the retained paint atlas and its Mikk tangent
basis on supported plain native meshes. Colour, material, AO, normals and
FLOAT emission remain writable across later display-UV changes and reopening.
The viewport and subsequent Bake jobs read the same retained coordinates.
Clear and Undo refresh the viewport's corner layout. The FLTK and XR controls
keep the established basis for this target.

The LDR and HDR matching-triangle fixtures each project 4,096 texels with
zero rays and match the original-atlas control. Both profiles pass 60 native
recipient checks, including ordered Save, exact Undo/Redo, Clear, later UV
seam splitting, rebake-source sampling and standard and editable GLB export.
All eight native projects and four exported GLBs match byte for byte between
Release and ASan/UBSan. The focused suite passes 11 tests per profile.

Software GL and Intel Arc A770 each pass 13 framebuffer and independent GLB
consumer checks. The retained Bake matches the original-atlas framebuffer at
rest and with mixed skin weights under a nonuniform pose. Standard and editable
LDR GLB agree within one RGB8 level. The independent Khronos validator reports
zero errors on all four files and one skinned-node parent warning per file.
Nested DomeD Wayland and synthetic OpenXR on software and Intel Arc each save
identical accepted project bytes. Wayland passes 10 checks including explicit
dialog cancellation. The two synthetic OpenXR routes each pass 11 checks
including focus-loss cancellation. The original XR test sequence sent a
second Bake command after closing the settings panel and is preserved.
Physical headset qualification remains open.
[Native writable recipient evidence](validation/native-writable-recipient-20261126.json)

### Bake into native meshes with authored shapekey frames

The shared Bake worker now keeps normals in the native shapekey's authored
frame while using the retained paint atlas for all baked channels. The
viewport, Bake donor resolver and GLB exporter use the same frame and atlas.
The native record identifies the authored normal interpretation and checks its
owning paint and frame on reopen. Standard and Editable GLB keep the existing
position, normal and tangent morph channels.

Nine focused tests pass in both Release and ASan/UBSan. The 49-check native
fixture projects 4,096 texels in both the LDR and HDR matching-triangle cases.
Both partial rebakes preserve all 2,048 misses. Ordered Save, Clear Bake,
exact Undo/Redo, a later UV seam split, an additional key and rebake-source
sampling pass. All eight native files and four GLBs match byte for byte
between the two native profiles.

Software GL and Intel Arc A770 each pass 45 graphical checks. An independent
GLB consumer agrees within one RGB8 level before and after UV edits with active
keys and mixed skin weights. The wrong tangent control differs by 11 levels.
The first graphics fixture used a displacement too small to test the visible
key change. The final replay uses a larger edit through the native authoring
command. Khronos reports zero errors and one skinned-node parent warning per
file for the four native fixture exports. Nested DomeD Wayland passes 10
checks. Software and Intel Arc synthetic OpenXR each pass 11, including focus
cancellation. All three save the same accepted bytes.

[Authored native recipient evidence](validation/native-key-writable-bake-20261126.json)

### Convert a Bake that predates the first shapekey

Use **Mesh → Convert to portable normals** in the universal menu or **Portable
normals** in the XR Bake source panel. The worker uses the original writable
paint coordinates and the sealed shapekey frame. It re-encodes the raw normals
and checks both decoders at rest across covered texels and filtered cells,
including chart borders and partial coverage. The command reports the maximum
sampled rest error. Posed and morphed shading follows the authored frame.

Color, AO/material, both emission representations, coverage and sparse layers
retain their values. The command retains the original rig, geometry, UV, key
and Bake recipe owners. Ordered Save stores the converted project. Undo restores
the original Bake bytes, and Redo restores the converted project. Failed quality
checks and cancellation preserve the existing project. Standard and Editable
GLB can export the converted project with position, normal and tangent targets.
The new frame also updates live GPU geometry identity when the packed layout
changes. The first Wayland replay exposed this stale identity during live
conversion. The corrected replay renders and saves successfully across
Convert, Undo and Redo in the same application process.

Release and ASan/UBSan each pass ten CTests and 50 focused checks. The partial
FLOAT-emission case measures 0.318 degrees of sampled rest error. The six native
projects and four GLBs match byte for byte between build profiles. Software GL
and Intel Arc A770 pass 43 graphical checks each. The converted rest view and
independent GLB views agree with their controls within one RGB8 level, including
a live edited pose and later UV seam edit. The four Khronos reports each show
zero errors and one skinned-node parent warning. Nested DomeD Wayland passes
eight checks. Synthetic OpenXR on software GL and strict Intel Arc each pass
11, including focus-loss admission. The three frontends save identical bytes.

An independent 1024-square fixture converts all 1,048,576 texels. At 2048 the
ordinary UV worker's fixed-work quota rejects the predecessor. The following
probe raises only that existing API limit and reaches the scene paint-map quota.
With the hidden donor removed after the successful 4,194,304-texel Bake,
the scene paint-storage quota still stops the workflow before conversion.
Full-resolution retained authoring, affine-placed conversion targets and physical
headset verification remain open.
[Legacy Bake conversion evidence](validation/legacy-key-bake-conversion-20261126.json)

### Keep a full-resolution writable atlas through UV editing and Bake

Native Keep paint detail now shares the immutable raster when its ordered
source corners still match. The display mesh and its sampling attachment retain
their own owners. The original raster supplies the texel positions, barycentric
coordinates, padding and paint-picking bounds. Native source replay uses the same
proof under the existing limits. The largest allocation in the 1024 fixture
fell from 40 MiB to 16 KiB. At 2048 the previous build refused the UV edit and
the current build's largest allocation is 64 KiB for the 2048 fixture.

The actual Document workflow preserves sparse paint through a 2048 UV transform,
projects all 4,194,304 texels with matching source triangles and AO disabled,
and preserves the new display UVs and bake recipe through ordered Save, Undo,
Redo and cold reopen. Release and ASan/UBSan each pass 11 focused CTests and 13
full-resolution checks. Five further regressions cover paint sampling,
allocation faults, rig/key UV edits and Source8 rendering. The outdated
transition fixture assumed both native Bake directions would refuse. Its
corrected replay passes 12 checks, including refusal of a fabricated authored
normal interpretation without the genuine frame.

Nested DomeD Wayland passes nine checks. Software and Intel Arc synthetic
OpenXR each pass ten, including focus cancellation. The accepted files match
the native workflow byte for byte. The successful frontend inputs retain a
genuine ray-Bake recipe with AO disabled. Separate probes confirm that the
default 16 AO samples can hit the ray quota at 2048 and the first key on a
fully baked 2048 target hits the Scene paint-map quota. Preserve the complete
history while addressing those limits. Physical headset verification remains open.
[Full-resolution writable atlas evidence](validation/native-writable-raster-2048-20261126.json)

### Default ambient occlusion at 2048

The shared Bake worker budgets projection and AO against the actual target
resolution and pass count. It reuses the deterministic hemisphere sample
pattern across texels. A second pass that writes the independent normal atlas
keeps both normal planes and performs only the required projection queries.
The low-level baker still enforces explicit caller limits and the existing
absolute cap.

At 2048, ordinary projection traces 71,303,168 rays and matching triangles
trace 67,108,864. Both use all 16 default AO samples on all 4,194,304 texels.
The independent wall fixture verifies actual darkening near an occluder and
unoccluded distant texels. Save, Undo/Redo and cold reopen preserve the complete
project and recipe. Release and ASan/UBSan pass all 12 focused CTests and save
byte-identical projects. AO, ORM and normal bytes match the previous kernel
at seven sample counts from 0 through 256. The independent normal pass fixture
confirms that both normal planes stay byte-identical when AO is enabled and
the ray count rises by exactly 16 per projected material texel. Nested DomeD
Wayland and synthetic OpenXR on software GL and Intel Arc save the same matched
Bake using the default settings without a previously saved recipe.

[Default AO evidence](validation/default-ao-bake-2048-20261126.json)

### First shapekey after a full-resolution native Bake

The native material frame and key derivation now share the exact finished
paint record when their geometry, Bake, layers and revisions match. Native
reopen replays the declared key geometry before preserving that identity.
Strict linked paint also shares immutable raster samples within one Scene
read. Each current geometry, material attachment and paint payload still
has its own validation. An altered REST corner is rejected even when it
points to the same raster. The native archive schema and its byte and
texel limits are unchanged.

The 2048-square LDR worker fixture creates and saves the first key over the
full Bake, reopens the saved project, edits the key, converts its normals
and exports Standard GLB. A fresh reopen followed by Shape Restore reproduces
the entire original project file. The saved first-key archive is 214,323,981
bytes. Release and ASan/UBSan each pass 12 focused tests and eight additional
tests covering UV, texture sets, raster replay and fault recovery. Both profiles
produce byte-identical projects and the same Standard GLB. A separate Release
probe creates and saves a first key on the previous fixture with all 16 default
AO samples. Nested DomeD Wayland and synthetic OpenXR on software GL and
Intel Arc each pass 10 checks, including cancellation. The first Arc observer
looked for the Release comparison fixture in the sanitizer output directory.
The corrected observer passes with the same application and runtime.

The full Release regression for `ed491ddf` finished with 1,335 passes,
two failures and 13 dependency skips. The failed cases are
`layered-normal-native` and `retopology-worker-accepted-publication`.
The terminal result and raw JUnit are under
`artifacts/first-key-2048-full-release-20261126/`. This run covers that
earlier snapshot.

Standard GLB passes Khronos validation with zero errors and a skinned-node
parent warning. The first-key checkpoint's default Editable GLB worker reached
its cumulative sample budget at this resolution. Its diagnostic run with a
larger explicit limit recovered a byte-identical native project.
[First shapekey evidence](validation/native-writable-first-key-2048-20261126.json)

### Editable GLB from the retained 2048 atlas

CPU composition now visits occupied visible tiles in original layer order.
The plain LDR retained export preflight charges the actual padded texel
references, coverage scans, and normal-plane pass under the existing limits.
The normal pass reads the baked directions directly. A tighter caller budget
still refuses before publishing a replacement file.

The default worker export of the converted 2048-square Bake and shapekey
matches the previous raised-budget diagnostic GLB byte for byte. Its native
payload reopens to the exact 214,324,184-byte project. The portable core view
uses the four retained 2048-square maps, including when the general export
dialog shows its default 512 setting. Khronos reports zero errors and one
skinned-node parent warning.

Release and ASan/UBSan each pass 13 focused tests and eight additional tests
covering source paint, UVs, texture sets and repeated package export. A
14-layer scene with overlapping sparse colour, roughness, metal and emission
layers produces the same Editable GLB as the previous compositor with a
higher diagnostic limit. The Wayland export and the synthetic OpenXR
controller export use the same bytes. The first software OpenXR test stub
omitted the active flag on the joystick click. Its corrected input replay
uses the same application binary.

A follow-up probe used a genuine physical-emission donor with full
2048-square coverage. Bake rejects the prospective 164 MiB of dense FLOAT
planes and other retained channels at the existing 128 MiB per-paint limit.
The probe reaches that refusal before the first key or portable HDR export.
Physical headset verification remains open.
[Editable GLB and physical Bake probe evidence](validation/native-editable-glb-2048-20261126.json)

### Lossless FLOAT Bake at 2048

The physical Bake worker now stages resolved RGB and reuses the projection
coverage states. When the original dense FLOAT layout exceeds its paint
allowance, the field stores bit-identical shader coefficients using shared
component constants, varying FLOAT values and exact binary coverage words.
Version 1 remains the wire format for fields that fit the dense path.
Decode validates the channel layout, values and retained size under the
existing Scene41/42 authority. OpenGL uploads the packed words and reads
the constants in the shader without expanding the field on the host.

The exact full-resolution matching Bake fixture keeps the radiance,
coverage, editable paint and coordinates through ordered Save, first key,
Undo/Redo, a cold reopen and byte-identical Shape Restore. The original
Bake uses 54,525,984 retained bytes and the keyed project uses 163,992,646
archive bytes. The independent varying-field oracle checks every sample in
two 2048-square grids. It retains 50,331,680 bytes with constant coverage
and 50,855,968 with binary partial coverage.

The full application and selected fixtures build cleanly in Release and
ASan/UBSan, with all 13 focused CTests passing in each profile. Both produce
identical native HDR files. Nested DomeD Wayland and synthetic OpenXR on software GL and Intel Arc pass
10 checks each. The Arc workflow passes in Release and ASan/UBSan. The
first Release Arc observer loaded the sanitizer SDK and stopped during
startup. The corrected observer loads the Release SDK. Actual OpenGL
contribution checks compare dense, packed and binary-coverage fields against
an independent oracle on software GL and Arc in both build profiles.

A separate spatially varying physical donor produces a 104,857,632-byte
Bake. The subsequent first-key command reaches the aggregate Scene paint
limit because the archive still charges the Bake in several paint owners.
The constant-radiance key converts its normals, then Standard HDR GLB
reaches its aggregate extraction limit when staging ten floats per texel.
Both limits reproduced against that Release build. The following checkpoint
closes the native shapekey failure. Physical headset verification remains open.
[Physical FLOAT Bake evidence](validation/native-hdr-compact-bake-2048-20261126.json)

### Shared full-resolution HDR Bake through shapekey history

Scene44 serializes a qualifying packed FLOAT Bake once when distinct native
paint leaves share it. Each Baked7 leaf retains its own mesh, layers and
sampling-domain reference. The reader checks the pool and every reference
before it shares the immutable Bake. The per-paint and aggregate Scene
budgets still apply, and unique Bakes keep the existing inline format.

The varying 2048-square donor reaches first shapekey and saves a
105,444,452-byte project. The live mesh, key frame and Restore state share
the decoded Bake. Shape Restore recovers the original project byte for byte.
The constant case now saves its keyed project in 54,940,517 bytes. Both
Release and ASan/UBSan pass 14 focused CTests, reject the foreign-domain
control, and write identical native projects. Nested DomeD Wayland and
synthetic OpenXR on software GL and Intel Arc pass 10 frontend checks each.
A separate ordered edit, normal conversion and cold reopen on the varying
fixture preserve the exact FLOAT field. The following checkpoint closes the
Standard HDR GLB staging limit for this fixture. Full integrated regression
and physical headset checks remain open.
[Shared HDR Bake validation](validation/native-shared-hdr-bake-20261127.json)

### Bounded Standard HDR GLB at 2048

Native HDR package5 reads the owning immutable paint raster in place and
encodes ten exact FLOAT32 OpenEXR channels in ZIP scanline blocks. The
writer evaluates the same texels for the portable PNG and measured
emissive strength. The native reader checks actual FLOAT samples, the
portable fallback metrics and the emitted paint coordinates where needed.
Existing package versions keep their original aggregate dense preflight.
Package5 bounds sample work, scanline scratch, encoded EXR and complete
container storage independently.

The varying 2048-square Bake with an edited shapekey and converted normal
frame writes a 51,266,256-byte Standard GLB. Release, ASan/UBSan, nested
DomeD Wayland and synthetic OpenXR on software GL and Intel Arc produce
identical bytes. The controller checks include focus-loss cancellation.
The focused native fixture reopens
the exact project under a 96 MiB image working budget and checks the
encoded EXR quota. The Khronos validator reports zero errors and one
warning about the skinned mesh's position in the node hierarchy.
The Editable GLB reached a separate non-emission sample limit in that build.
A separate full Release run builds the
exact product and waits for the earlier sweep before running the full suite.
[Bounded Standard HDR GLB validation](validation/native-hdr-standard-streaming-20261127.json)

### Editable GLB for varying full-resolution HDR Bake

Editable export budgets the actual occupied tiles in the non-emission
composite, including the transient byte Bake copy. Its HDR fallback samples
the existing padding, baked data and visible sparse layers directly. Each
tap evaluates only the original emission RGB contributions and coverage
before filtering. The colour, normal and ORM paths retain their own existing
compilers.

The 256, 512 and 1024 portable texture presets preserve the exact native
project from the edited, varying 2048-square Bake. Release and ASan/UBSan
write identical packages. The focused native test compares the emission
sampler against the existing five-plane sampler at padded, interior and
filtered samples. It also verifies that a tighter cumulative budget leaves an
existing output intact. The LDR fixture remains byte-identical to its
previous result.

The default 512 package matches the nested DomeD Wayland and synthetic
OpenXR exports on software GL and Intel Arc. All three presets pass the
Khronos validator with zero errors and one skinned-node warning each.
The visible retained texture-set follow-up has two actual FLOAT-painted
material members. Its Standard worker stops at surface extraction because it
needs the owning subset adapter. Its Editable worker reaches that adapter
and stops at the per-material precision check. The release fixture and
exact refusals are identified in the receipt. Physical headset checks and
the full integrated regression remain open.
[Editable HDR GLB validation](validation/native-hdr-editable-2048-20261127.json)

### Editable HDR per texture-set material

The Editable worker now authenticates the native texture-set plan and
compiles physical emission for each emitted PBR primitive. The finite
PNG and emissive strength use the existing writable-grid coordinates
and measured texel error. The native package preserves all exact
materials, membership, FLOAT layers, geometry and history.

Release and ASan/UBSan write identical files for the original retained
fixture and the distinct-radiance plain and retained fixtures. The
retained test reads the actual emitted corner accessors and PNG channels.
The plain case keeps one mesh, shared skin and morph data. Nested DomeD
Wayland and synthetic OpenXR on software GL and Intel Arc match the
native export byte for byte. Khronos reports zero errors for all three
files and one skinned-node warning on the plain fixture.
The following checkpoint adds exact Standard GLB per-field FLOAT packaging.
[Texture-set Editable HDR validation](validation/native-texture-set-hdr-editable-20261127.json)

### Standard GLB with exact HDR per texture-set material

Package6 maps separate ten-channel FLOAT OpenEXR resources to the actual
texture-set primitives. The shared PBR compiler supplies each portable
PNG, emissive strength and measured texel error. Native reopen checks the
primitive membership, paint coordinates, FLOAT coefficients and portable
fallback against the preserved native Scene. The tests reject stale
material plans and rehashed files with wrong coordinates, swapped FLOAT
resources or omitted visible materials.

Release, ASan/UBSan, nested DomeD Wayland and synthetic OpenXR on software
GL and Intel Arc write identical files for the visible two-field fixture
at 64-square per field.
Native tests also cover distinct plain and retained HDR fields, and a
texture-set mesh beside standalone HDR. Khronos reports zero errors for
all four files and one skinned-node warning on each of the two skinned
fixtures. The corresponding Editable output remains byte-identical.
Typed MToon sets, alternate source emission coordinates, texture-set HDR
VRM, production-resolution multi-field budgeting, physical headset checks
and full integrated regression remain open.
[Texture-set Standard HDR validation](validation/native-texture-set-hdr-standard-20261127.json)

### Production-size writable HDR texture sets

Product `81231961` opens and paints two independent 1024-square HDR PBR
fields under the default worker limits. The prior application refused the
project while forecasting a dense preview. The worker now charges the
retained grids, sparse paint directories and tiles that can affect alpha.
Desktop painting uses the same authenticated sparse packet for picking.
Cold Open and an accepted desktop stroke avoid dense CPU image generation
and preserve ordered Save and exact Undo/Redo.

Standard and Editable GLB keep each field's full-size portable images.
On plain unbaked fields the compiler resolves the ordered paint only where
the actual padded raster references an occupied tile. Empty regions reuse
their material baseline. Release and ASan/UBSan produce identical files
and exact native round trips for 1024+1024 and 2048+1024. The latter probe
raises the fixture creation work limit to construct the initial 2048 grid.
Open, preview and both exporters use the default limits. The registered
1024 fixture uses default limits throughout. It verifies every albedo,
alpha and ORM byte against the original compositor and every FLOAT EXR
channel bit against the dense sampler. Existing low-resolution GLBs
remain byte-identical, and the retained HDR controls pass separately.

Nested DomeD Wayland and synthetic OpenXR on software GL and Intel Arc
match the 1024+1024 Standard GLB. Khronos reports zero errors for all six
high-resolution outputs and the existing skinned-node warning on the two
with a rig. Production-resolution baked and retained sets, typed MToon,
alternate emission coordinates, HDR VRM, full integrated regression and
physical headset verification remain open.
[Production texture-set validation](validation/native-texture-set-hdr-production-20261127.json)

### Production-size baked native HDR texture sets

Product `9dcf0355` applies the existing exact FLOAT storage layouts when
baking each material member. The generator chooses the smaller layout and
keeps the dense form when all channels vary. An accepted rebake uses the
same selection. On the matching-triangle test, paint storage falls from
43,278,336 to 26,632,224 bytes per 1024-square member. Both members then
fit the existing Scene40 archive cap. A previously written dense project
still reproduces the same native Save and both GLB files byte for byte.
The first legacy replay wrapper used one basename for its executable and
output directory. The corrected wrapper ran the byte-identical executable.

The preview and portable exporter compile albedo, ORM and canonical
normal from the same exact padded grid. The renderer keeps the existing
GPU FLOAT emission packet. Two independently baked 1024-square fields
pass cold Open, rebake, exact Undo/Redo, both GLB formats and exact native
reopen. The test compares all material and normal bytes with the original
compositor and all exact EXR channel bits with the dense sampler.

Nested DomeD Wayland and synthetic OpenXR on software GL and Intel Arc
match the native 1024+1024 Standard GLB. The 512+512, 1024+1024 and rebake
Standard and Editable files pass Khronos validation with zero errors and
warnings.
A prepared retained-source 1024+1024 probe reaches the preview work cap
and the two export work caps. Its 512+512 control passes. Large retained
fields, typed MToon, alternate emission coordinates, HDR VRM, full
integrated regression and physical headset verification remain open.
[Baked texture-set validation](validation/native-texture-set-hdr-baked-production-20261127.json)

### Production-size retained-source HDR texture sets

Two independent prepared-source 1024-square members now cold-open, paint
through the desktop worker and export in Standard and Editable GLB. The
preview and exporter use the actual original padded raster for material
filtering. Work accounting charges both material grids, regional paint
and normal copies, and the shared original raster once. The compiler
reuses Bake samples only when their coefficients are constant. It keeps
the unpainted background separate and counts both in the measured
portable emission fallback. The source membership and distinct paint
and normal coordinates remain intact.

Release and ASan/UBSan compare every preview material and normal byte
against the original compositor and every Standard EXR coefficient
against the dense per-texel sampler. The native workflow verifies desktop
paint with exact Undo/Redo, independent normal accuracy, exact Save and
GLB reopen, and a smaller work limit that still refuses the export.
The older 512-square retained source and both exports reproduce the
original bytes. The two new 1024 cases are registered in CTest.

Nested DomeD Wayland and synthetic OpenXR on software GL and Intel Arc
match the native Standard package byte for byte. All six checked GLBs
pass Khronos validation with zero errors and warnings. Larger retained fields,
production-resolution retained rebaking, typed MToon, alternate source
emission coordinates, HDR VRM, full integrated regression and physical
headset acceptance remain open.
[Retained texture-set validation](validation/native-texture-set-hdr-retained-production-20261127.json)

### Layered-normal Bake and retopology regression follow-up

The earlier full Release sweep on `ed491ddf` finished with 1,335 passes,
two failures and 13 dependency skips. The layered-normal producer still
expected the independent Bake rejection that preceded authenticated source
frame transport. It now verifies the paired material and normal capture,
refuses a missing capture, then uses the actual Document worker to bake the
converted donor onto a separate native mesh. It verifies donor ownership,
direction at each covered interior texel, ordered Save and cold reopen,
and exact Undo/Redo. Software Release, software ASan/UBSan and the Arc A770
ASan/UBSan replay measure 272 samples with maximum direction error 0.00631529
under the existing 0.035 limit. Omitting the source normal raises the maximum
error to 0.98783.
The three profiles produce identical saved project bytes.

The retopology acceptance test now holds the actual worker before editing the
draft so Save attaches to the accepted publication before the injected fault.
It separately checks that a Save submitted after the failure refuses the still
open draft. Both paths preserve the prior file. Twelve repeated acceptance
runs pass 102 checks each in Release and ASan/UBSan. The product source for these
checks is unchanged from the retained HDR milestone.

All 19 selected Release CTests pass, including all 13 cases skipped in the
earlier sweep. Seven of the matching ASan/UBSan CTests have passed, including
both revised fixtures and the independent canonical source Bake. The
remaining sanitizer archives are running. The current full Release sweep
has started its all-target build on fixture commit `6b1d0c48` with the
canonical `acc2b70a` DomeD toolkit.
[Focused regression validation](validation/layered-normal-retopo-followup-20261127.json)

The earlier sanitizer archive sweep reached the union cases. Its rebaked UV
archive reached the 600-second CTest limit during the exhaustive Encode
fault pass. A separate replay of the same binary and input is exercising
all boundaries with a longer process window.

### Production retained-source LDR Bake

Two prepared retained 1024-square LDR PBR members now preview and Bake
within the existing work and byte limits. Preview and Standard GLB compile
color, ORM, byte emission and replacement coverage from the authentic
read raster and sparse tiles. The snapshot budgets each distinct retained
raster once and accounts for the actual layer capture and output arrays.
The normal field keeps its existing coordinate and material authority.

The registered workflow checks all material, coverage and normal bytes
against the original compositor. It exercises cancelling projection,
ordered Bake and Save, exact native reopen, Undo/Redo and Clear of the
selected field. The independent member keeps its original Bake and source.
Release and ASan/UBSan produce identical native and Standard GLB files.
Khronos validation reports zero errors and warnings and confirms two
1024-square color, normal and emission sets. Private DomeD Wayland and
synthetic OpenXR on software GL and Arc A770 reproduce the Standard GLB.
The three Editable GLB presets reopen the exact native scene and retain
both original 1024-square material fields. They emit the same validated
package for this fixture.
The previous production HDR Standard and Editable cases retain their
existing byte-identical outputs.

Larger retained fields, typed materials, alternate emission coordinates,
HDR VRM and physical input acceptance remain open.
[Production LDR Bake validation](validation/native-texture-set-ldr-production-bake-20261127.json)

### Repeated production Bake on retained material sets

Normal history shares immutable full coverage, byte-identical role images
and repeated write payloads. The renderer counts a common normal ancestor
once across retained members. Each accepted Bake keeps its own event,
selected material, source recipe and access to the prior field. Scene reopen
replays the recorded fields and retains the existing image references.
The older two-member project that failed the snapshot staging check now
opens with both ranges and saves byte for byte.

The 1024-square fixture alternates four more Bakes across two independently
painted retained fields. It repeats one recipe and projects a different
normal donor into each field. The test checks source isolation, exact
undo/redo, cold reopen, Standard GLB and unchanged material membership.
Editable GLB also restores the full native Bake history.

A separate reflected and sheared 1024-square fixture projects into distinct
paint and normal grids. Its donor is offset along the world-space geometric
normal. The strict Bake retains physical FLOAT emission and the projected
normal direction, and a short ray bound refuses atomically. The Standard
and Editable outputs preserve the owning native project. The previous
local-Z test placement has a real sideways shift under shear, so its strict
ray miss remains a valid control.

All 15 focused cases pass in Release and ASan/UBSan. Both production
cases produce the same native scenes and GLBs across profiles. The
isolated strict owning-archive replay passes all 3,257 decode and
4,903 encode allocation-failure checks and all 19 file-load cancellation
checks. Synthetic
OpenXR on software GL and Arc A770 reproduces both Standard GLBs. Native
DomeD Wayland reproduces the repeated Bake package. The four Standard and
Editable GLBs pass Khronos validation with zero errors and warnings.

Larger fields, other production scenes and physical headset acceptance
remain open. The full Release and sanitizer archive sweeps from the earlier
regression milestone retain their own source scopes.
[Repeated and reflected Bake validation](validation/native-texture-set-repeated-bake-20261127.json)

### Native MToon material assignment for texture sets

A native UV0 texture set can own a resolved MToon material, its original
role images and samplers. The shared material archive retains those
owners across save and reopen. Adjacent PBR sets keep their separate
materials and paint grids. The regular range renderer, alpha-aware
picking and desktop paint gesture share the selected field's identity.
The FLTK texture-set dialog and the XR View options both expose an
ordered MToon 1.0 assignment with Undo and Redo.

Release and strict ASan/UBSan each pass the four focused suites with
323 checks. The new shader and mask fixture passes on llvmpipe and
Intel Arc A770. The earlier shader suite passes all 81 checks on
llvmpipe. The actual FLTK universal-menu and modal replay on a private
Xvfb display passes 11 checks, including Cancel, ordered Save and fresh
application reopen. The native test exercises the real joystick input
worker. Both profiles emit byte-identical Editable GLB and recover the
same MToon graph, role image, paint, skin and morph data.

The Editable GLB's visible primitives use core PBR fallback. Typed
portable material output, imported artist frames and alternate
coordinates, typed Bake/resampling, matched Wayland, and physical XR
remain open.
[Native MToon validation](validation/native-mtoon-texture-sets-20261127.json)

### Portable MToon 1.0 on unpainted texture sets

The next export checkpoint writes `VRMC_materials_mtoon` for unpainted
native UV0 MToon 1.0 sets in Standard and Editable GLB. It preserves
authored alpha, toon factors, UV animation and per-role image bytes,
samplers and transforms. The adjacent PBR primitive, shared geometry,
rig and morphs retain their own data. Painted MToon remains editable
through the exact native data in Editable GLB. The visible fallback
identifies that embedded material. Standard GLB refuses unsupported
painted composition before replacing an existing file.

Release and ASan/UBSan each pass 187 export checks. Four exported
files match byte for byte across profiles. The independent cgltf
consumer validates the shared rig and morphs. The Khronos validator
reports zero errors. The unrigged MToon fixture has zero warnings.
The rigged outputs retain the existing non-root skinned mesh warning
from the PBR control. Each of the three typed outputs passes the
pinned MToon schema, including independent missing-index and
wrong-coordinate-type controls. Larger retained and painted typed
fields, alternate coordinates, VRM output and full device
qualification remain open.
[Portable MToon validation](validation/portable-mtoon-texture-sets-20261127.json)

### Painted MToon 1.0 texture-set export

Standard and Editable GLB now carry layered native RGBA and relative
emission on resolved MToon 1.0 UV0 fields with uniform static background
roles. The current compositor supplies color, emission and their
separate coverage. The exporter bounds the continuous clamp-linear
reconstruction at its filter taps and checks the uniform zero-coverage
branch. Masked and blended fields retain alpha compatibility. The
independent shade texture keeps its own UV and sampler, and the core
fallback retains the field's ORM image. Editable GLB reopens the exact
native layers and typed material. Standard GLB preserves the previous
output when a painted composition would change cutoff classification.

Release and ASan/UBSan each pass 204 native export checks. The two
standalone files replay against the original viewport on software GL
and Intel Arc A770. Each graphics profile passes 87 checks with
identical sampled alpha, 35 matching picking rays per fixture and
at most two RGB bytes of difference. The three registered Release
CTest cases pass. The four typed packages match byte for byte across
profiles and pass the pinned MToon schema. Khronos reports zero
errors and repeats the existing non-root skin warning on the two
rigged fixtures.

Varying background roles, shared base/shade textures, live painted UV
animation, physical HDR, typed normal Bake, additional source UVs,
VRM material integration and physical-device verification remain open.
[Painted MToon validation](validation/painted-mtoon-texture-sets-20261127.json)

### Painted MToon with a shared base and shade texture

Standard and Editable GLB export separate painted base and shade images
when both roles share one uniform static source image. The shade compiler
accounts for the viewport's positive paint clamp. For each filter cell
it bounds the difference between interpolating the clamped taps and
clamping the interpolated value. It also checks the original shade
branch at zero coverage. The native package retains the original alias
and exact authoring layers. A shade that exceeds the normalized portable
range leaves the previous Standard GLB intact.

Release and ASan/UBSan each pass 230 export and 131 software graphics
checks. The 512-square painted set exports beside a 64-square PBR
set and cold reopens with exact native paint. On the masked shared
shade fixture, software GL differs by at most two RGB bytes and
Intel Arc A770 by at most one. Alpha coverage and all 35 tested
picking rays agree. The five typed outputs pass the pinned MToon
schema with no Khronos errors. The rigged files keep the preexisting
non-root skin warning. Earlier painted files with independent shade
keep their exact bytes.
[Shared MToon shade validation](validation/shared-shade-mtoon-20261127.json)

### Painted MToon over varying source textures

Standard and Editable GLB support varying static MToon base, shade and
relative emission when the source images match the native paint grid
and use level-zero clamp-linear UV0. The worker bounds the difference
between multiplying the filtered source and uncovered fraction in the
viewport and filtering their product in the exported PNG. The bound
covers all locations between texels. Shared shade also carries its
positive-clamp error, and masked paint preserves the alpha decision.
Native reopen restores the original source textures and layers.
Mipmap or out-of-tolerance composition leaves the previous Standard
GLB intact.

Release and ASan/UBSan each pass 256 export and 175 software graphics
checks. Both export formats qualify at 64 and 512 square. Software GL
and Intel Arc A770 match sampled alpha and all 35 picking rays on the
varying fixture, with at most two RGB bytes of difference. The three
registered Release tests pass, and the five typed files match across
profiles and pass the pinned MToon schema. Khronos reports zero errors
with the existing non-root skin warning on the rigged files. Earlier
uniform shared shade packages retain their exact bytes.
[Varying MToon source validation](validation/varying-role-mtoon-20261127.json)

### Retopology Save queue ordering

The earlier full Release sweep reported a full file queue in
`retopology-save-handoff`. The input barrier proves topology is still
working, but the test also needed to account for when the file worker
dequeues Apply. The old fixture reproduced the error in nine of twelve
single-CPU runs. The corrected fixture holds an older Save at file sync.
Apply and seven dependent Saves fill the eight pending slots. Once the
file worker dequeues Apply, the eighth Save is admitted while topology
is still held. The test checks the exact old scene, the exact accepted
scene in each dependent output, preservation of the overflow destination,
and a successful retry after the queue drains.

All twelve replays on the original Release core, sixteen on the current
Release core, and four on the current leak-checked ASan/UBSan core pass
1,019 checks per run, including 76 persistent admission failures and
their retries. The six registered Release retopology controls also pass.
The original full sweep retains its failure. A fresh combined build
with the corrected fixture and current MToon changes is running separately.
[Retopology Save capacity validation](validation/retopo-save-queue-20261127.json)

### Native Bake on selected MToon texture sets

The shared Bake worker now accepts eligible native UV0 MToon fields in
the primary or an additional slot. It retains the exact typed binding,
original normal role, face domain, layer tiles, and per-field recipe.
The viewport applies canonical Mikk normals on projected texels, keeps
original shading at misses, and preserves the neighboring PBR field.
A donor remains at its own radiance when the recipient has non-unit
relative emission strength. The typed preview keeps the coverage and
normal images required by the MToon shader, including with FLOAT Bake.
Native Save and Editable GLB restore exact authoring state. The portable
portion of Editable GLB uses a labeled core PBR fallback, with measured
texel quantization error for FLOAT emission. Standard GLB refuses these
baked typed materials before replacing its destination.

Release and ASan/UBSan each pass 70 graphics checks in software and on
Intel Arc A770. All three 64- and 512-square fixtures agree with the CPU
shader oracle to one byte. Native projects and Editable GLBs match
across the four runs. Khronos reports zero errors and warnings on all
three GLBs. Release and ASan/UBSan each pass 19 actual-loader OpenXR
checks, including Recall, Cancel and focus loss. The second nested
DomeD Wayland run passes the full menu, ordered Save, Clear and Undo
workflow. The original Wayland completion-observer timeout is retained.

The earlier full Release sweep also reports a separate
`native-mtoon-physical` GPU-budget failure. The frozen executable
reproduces it in isolation at the exact cold-budget step, after the
one-byte-short rejection succeeds. This milestone does not change
that budget gate. Typed donors, larger typed previews, authored normal
frames, Standard GLB and VRM Bake interchange, and physical headset
qualification remain open.
[Native MToon Bake validation](validation/native-mtoon-bake-20261127.json)

### Exact GPU overlay staging budgets

The earlier full Release run's `native-mtoon-physical` and
`renderer-recovery` budget failures both reproduce independently. The
complete `6b1d0c48` run recorded 1,356 passes, three failures and zero
skips. The Save handoff fixture above accounts for the third failure.
The original log and JUnit report retain each result.

The unbaked overlay forecast counts four four-byte placeholders. Its actual
upload uses three RGBA8 texels and one R8 texel. The targeted old-header
fixture reports 699,104 forecast bytes against 699,101 actual bytes.

The overlay now derives the byte forecast and GL allocation from the
same per-plane upload dimensions and format. The targeted forecast and
the measured store ledger both report 699,101 bytes. Ordinary and FLOAT
Bakes also match their actual upload stores. The unmodified higher-level
GPU tests now admit the exact cold typed frame and the same mixed scene
with an injected late failure. The tests preserve one-byte-short refusal,
pending debt, accepted frame identity, successful retry after retirement,
and the existing guards against host readback and blocking GPU waits.
The corrected application also passes the nested DomeD Wayland Bake,
Save, Clear and Undo sequence. The software Release and ASan/UBSan
suites preserve the previous native projects and Editable GLB bytes.
Both affected suites and the focused overlay checks also pass on Intel
Arc A770. The 19-check synthetic OpenXR replay uses the same hardware
and writes byte-identical native projects to the earlier software run.
[Exact GPU overlay budget validation](validation/exact-overlay-gpu-budget-20261127.json)

### Standalone GLB with baked MToon materials

Standard and Editable GLB now emit MToon 1.0 for static LDR baked
texture sets with certified canonical tangents. The normal compiler
checks the face and transform basis and bounds the angular difference
over every bilinear filter cell. It accounts for independent coverage,
the normalization of the two directions, the product of the original
normal and the uncovered fraction, and PNG quantization. Partial Bake
supports uniform and matching clamp-linear UV0 source normal grids.
Full filtered coverage replaces an independently sampled original map.
The worker refuses sharp unresolved normal mixtures before replacing an
existing Standard file. Editable GLB preserves the original Scene.

Release and ASan/UBSan pass 136 graphics checks each in software and on
Intel Arc A770. A fresh import uses the exported tangent stream. The
three standalone fixtures have identical mask decisions, with a maximum
RGB difference of two bytes on software and one on Arc. The largest
reported angular bound is .01013 radians. All eight Standard and Editable
files pass Khronos with zero warnings and errors, and the six typed files
pass the pinned MToon schema. Headless application export reproduces the
three Standard files byte for byte. Standard FLOAT Bake, broader normal
coordinates, general affine and deforming frames, and VRM remain open.

The completed `f70483e9` Release build's test runner stopped on a stale
CTest name before the sweep started. The latest combined runner keeps
that build intact, reuses its unchanged objects in a private build,
rebuilds the affected targets, and uses the actual test registration.
[Portable MToon Bake validation](validation/portable-mtoon-bake-20261127.json)

### Standard GLB with FLOAT MToon Bake

The Standard GLB worker exports static typed MToon 1.0 Bake with its
certified canonical normal and tangent frame. The emitted texture
combines the original typed emission, the material-relative contribution
scaled by the original strength, and the independent absolute Bake and
paint values. It uses a per-channel factor and standard emissive strength.
For aligned clamp-linear UV0 sources, the covariance bound accounts for
multiplying the independently filtered original emission and uncovered
fraction. The recorded bound also includes PNG quantization. Sources
that cannot meet the bound leave the existing destination intact.

Each physical partition retains its own exact streamed RGB, contribution
and coverage channels in OpenEXR. Package replay verifies the model,
material membership, coordinates and actual emitted PNG. The mixed
scene preserves distinct typed MToon and PBR field records. Cold re-export
canonicalizes the generated unit strength and reproduces the original
GLB bytes. Editable GLB restores the full native state with its measured
PBR fallback. Deforming frames, broader source sampling, VRM and physical
XR remain open for this route.

The five export fixtures pass 171 graphics checks in each Release and
ASan/UBSan run on software GL and Intel Arc A770. The imported renders
preserve masked visibility and differ by at most two RGB bytes in
software and one on Arc. Ten GLBs pass Khronos validation without errors
or warnings. The five Standard MToon materials pass the pinned schema.
Both 512-square FLOAT outputs match the headless application's fresh
exports. Six focused registered Release tests pass. The same application
passes a 16-check native DomeD Wayland Bake workflow and a 19-check
synthetic OpenXR replay with accepted, cancelled and interrupted edits.
[Typed FLOAT Bake validation](validation/portable-mtoon-float-20261127.json)

### Editable GLB with FLOAT MToon Bake

Editable GLB now gives eligible native FLOAT texture sets the same static
MToon preview as Standard GLB. It compiles the normal, color and emission
proofs within the remaining working budget before emitting any images.
Two 512-square projects have byte-identical portable images and material
records in both formats. The mixed MToon and PBR scene keeps its distinct
material partitions. Document Open restores the exact Scene from Editable
GLB and produces both GLBs byte for byte on repeat export.

If a material cannot meet the sampling or normal certificate, its
existing core PBR preview remains available. Sample budget exhaustion
also keeps this preview with the exact editable source. When a final
file-size limit fits only the core preview, the worker retries encoding
before it performs the one atomic write. Wider source domains, larger
premultiplied fields, deforming frames and VRM remain open.

Release and ASan/UBSan each pass 189 graphics checks in software and on
Intel Arc A770. Seven focused Release tests pass. Seventeen files pass
Khronos validation without errors or warnings, and the ten typed files
pass the pinned MToon schema. The headless application independently
opens the two Editable fixtures and reproduces their Standard GLBs.
The same build passes 16 native DomeD Wayland and 19 synthetic OpenXR
Bake workflow checks.
[Editable FLOAT Bake validation](validation/editable-mtoon-float-20261127.json)

### Native texture-set accessories in Standard VRM1

The Standard VRM1 export worker places native rigid texture-set accessories
under the authenticated original avatar instance and retains their nested
native groups. The independent source tree keeps its authored node and
expression targets. The selected accessory resolves its enclosing VRM1
avatar for desktop and XR export. A separate avatar group remains outside
the selection and cannot be substituted as the accessory's source.

The 512-square partial Bake preserves MToon radiance, its canonical tangent
stream, the missed original normal, and the neighboring physical PBR
partition. The two partitions retain independent FLOAT32 OpenEXR resources.
The saved VRM restores the exact selected native scene and explicitly
marks the hidden donor unavailable when it falls outside export scope.
A second export reproduces the same file bytes. The Wayland universal menu
and synthetic OpenXR Files command write the same VRM as the Document worker.
Deforming or retained source texture-set partitions and VRM0 materials
remain open.

The native worker passes 20 focused checks in both Release and ASan/UBSan.
Five registered Release suites pass. Independent cgltf compares the original
node frames, geometry and morph identities with the source-only export.
Khronos reports zero errors or warnings across four VRMs, and 13 checks
pass the pinned VRM and MToon schemas. The nested Wayland chooser and
synthetic OpenXR on software GL and Intel Arc A770 each produce the exact
verified VRM. The headless application reopens it and emits a Standard GLB
with the identical accessory PNG payloads.
[Native VRM1 texture-set validation](validation/vrm1-native-texture-set-20261127.json)

### Native texture-set accessories in Editable VRM1

Editable VRM1 includes eligible rigid native accessories under the imported
avatar root. The selected accessory enables both the DomeD universal-menu
command and the controller Files command. The worker preserves the captured
accessory plan and compiles the original avatar parts in that same export.
The accessory keeps its certified native texture-set grid. The dialog's
resolution selects the compiled preview resolution for original source paint.

The portable accessory uses the same partition geometry, tangent frame,
MToon and PBR materials, samplers and PNGs as Standard VRM1. Original
expressions still bind to their source parts. Editable VRM keeps the exact
FLOAT Bake and authoring data in the embedded selected Scene. Document Open
restores that Scene, including the unavailable marker for a hidden donor
excluded from export. Repeat export reproduces the same bytes, and a foreign
accessory cannot replace an existing destination.

Release and ASan/UBSan each pass 31 focused native checks. Six registered
Release suites and three sanitizer suites pass. The native Wayland menu
passes default Cancel and confirms the export by keyboard and pointer.
Synthetic OpenXR on software GL and Intel Arc
A770 produces the same VRM through the controller Files command. The
controller Cancel preserves a prior destination at the durable write boundary.
A fresh headless process opens the Editable VRM and publishes the same GLB as
reopening its Standard counterpart. The Khronos validator and pinned VRM1 and
MToon schemas pass. Physical headset testing and skinned or retained-source
accessory material transport remain open.
[Editable VRM1 native texture-set validation](validation/vrm1-editable-native-texture-set-20261127.json)

### Rigid accessories attached to original VRM1 bones

Scene → Attach accessory to avatar bone places a selected rigid native
texture-set mesh under a joint of a visible original VRM1 skin. The worker
creates missing placement groups from the immutable original hierarchy and
keeps the mesh's current world placement. Linked posing moves the accessory
with the joint. Rest fitting preserves current placement and subsequent
posing and reset use the fitted pivot. Attach, ordered Save and Undo/Redo
preserve paint and source data. Repeating the same attachment adds no Undo
entry. A changed pose with a locked accessory refuses the linked operation.

Both VRM1 export modes emit the rigid mesh beneath the actual source bone.
Independent cgltf checks the emitted world matrix against the native pose and
verifies both material partitions on the same rigid mesh. The source keeps its
expression and explicit spring-joint references. The embedded project restores
the exact fitted and first-rest owners, attachment, and paint. The VRM 1.0
spring chain follows the explicit joint list. [VRM 1.0 spring-bone specification](https://github.com/vrm-c/vrm-specification/blob/master/specification/VRMC_springBone-1.0/README.md#joints)

The native DomeD Wayland command passes default Cancel, attachment, Save,
and Undo. Synthetic OpenXR on software GL and Intel Arc A770 writes an
identical Editable VRM through the controller Files page. Release and
ASan/UBSan each pass 39 focused assertions, with seven registered Release
and four registered sanitizer suites passing. A fresh application opens
both VRM formats and produces identical GLBs for the normal and fitted pose
fixtures. The Khronos
validator reports zero errors. Its material-extension and imported skinned
node warnings also appear in the source-only control.
[VRM1 bone accessory validation](validation/vrm1-bone-accessory-20261127.json)

Objects → Avatars → Rig and shapekeys → Attach to bone offers the same worker
in XR when a rigid native texture-set mesh is selected. The controller picker
displays the avatar instance and bone, defaults to Cancel, and clears its
draft on focus or tracking loss. Apply preserves placement and paint in one
Undo/Redo entry. The selected mesh exports with the chosen avatar instance
when the project contains multiple imports of the same source.

Release and ASan/UBSan each pass 49 focused assertions and six registered
cases. Two registered software OpenXR cases pass. Synthetic OpenXR records
18 assertions each on software GL and Arc A770 for Apply, Cancel, focus loss
and tracking loss, with matching saved scenes and balanced swapchain use.
The Arc Files workflow exports an identical Editable VRM from the saved XR
attachment. Its Khronos validation reports zero errors and the same seven
warnings as the source-only control. All five pinned VRM/MToon schema checks
pass. The native Wayland Attach, Save and Undo also pass. The first stereo
test counted cyan avatar pixels as palette pixels. Its results are preserved
alongside the corrected panel-background measurements. Physical headset tests
remain open.
[OpenXR attachment validation](validation/vrm1-xr-attachment-20261127.json)

### Shapekey sculpt and export across native texture sets

The existing FLTK and XR shapekey tools now operate on the shared mesh of
writable native texture sets. The ray follows actual posed and visible faces
across material partitions, including the inactive paint set. Preview stays
in detached geometry. The accepted stroke updates the selected target while
preserving the native rest mesh, paint fields, Bake and saved morph weights.
Undo, Redo, ordered Save, explicit Cancel and XR focus loss each exercise the
same native Scene authority as Create and Mirror.

Standard and Editable VRM 1.0 keep a rigid accessory shapekey on the actual
original avatar bone. The portable mesh uses one morph target across its
material primitives, with normals derived from the shared mesh. Baked-normal
corners carry derived tangent deltas. Independent buffer reads match the
native weight-one endpoints. A target that changes tangent handedness needs
an alternate portable representation. Retained source texture sets still need
their own shapekey authoring and export transport.

Archive8 now writes the nullable live rig fields expected by the Scene40
reader. Earlier texture-only Archive8 projects that omit all those fields
reopen and serialize to the complete layout. Mixed omission still refuses
before publication. The fixture verifies native reopen, attached posing, and
exact embedded Scene recovery from both export modes.
Release and leak-checked ASan/UBSan each pass 89 focused assertions, including
40 for the texture-set workflow. Eight registered Release cases and seven
registered sanitizer cases pass. The four native projects and both VRM files
match byte for byte across the two builds.
Nested DomeD Wayland passes nine checks, including default Cancel, Apply,
Save, Undo and Redo from the universal menu. The actual OpenXR loader and
synthetic runtime pass five export checks each on software GL and Intel Arc
A770. Both runs reopen the authored accessory and write the same Editable
VRM as the native worker. The Khronos validator reports zero errors and the
same seven warnings as the source-only control. Ten pinned extension schema
checks pass across the two files. Physical-headset qualification remains open.
[Texture-set shapekey validation](validation/texture-set-shapekeys-20261127.json)

### Native accessory skinning against original VRM 1.0 joints

Bind or transfer skin on desktop and the controller skin panel can bind a
native texture-set mesh to a visible original VRM 1.0 skin. Weight transfer
and legacy automatic binding keep the accessory's world placement, materials,
paint and morphs. The saved native link identifies one imported instance, its
reference mesh node and the original joint for each weight slot. Appending a
second copy namespaces the link. The active accessory can drive linked pose
and rest edits and identifies the intended avatar for export. Rest edits
transport the inverse binds and locked parts refuse the complete linked edit.

Both VRM 1.0 modes retain the accessory's two material primitives, weights,
inverse binds and shape target while using the same emitted joints as the
original avatar. An independent reader evaluates the actual joint matrices,
inverse binds, weights and morph deltas and checks the posed vertices against
the native mesh before and after rest fitting. Both exports restore the exact
native authoring state. A stale joint-slot table refuses export before it can
replace an existing file. The Khronos validator reports zero errors and eight
warnings per file. Seven also appear on the source-only control, with one
additional non-root skinned mesh warning for the accessory. The emitted
placement chain carries the authored mesh orientation. All 16 selected pinned
VRM/MToon schema checks pass across the four exports.

Nested DomeD Wayland exercises the universal-menu dialog, Cancel, transfer,
Save, Undo and Redo. Synthetic OpenXR on software GL and Intel Arc A770
exercises controller Transfer, ordered Save and Editable VRM export.
[Linked native skin validation](validation/vrm1-skinned-accessory-20261127.json)

Surface Heat now charges the actual shared mesh, raster, material membership,
paint layers and baked planes retained by the worker. It charges each shared
owner once. Preparation keeps the original paint and shapes, while publication
checks the collection identity and adopts the solved weights and original-joint
link together. The tests include a one-byte budget refusal, a stale edit to
the inactive paint set, and cancellation during publication. The verified
fixture has layers on two sets and a real normal and physical emission Bake on
the secondary set. Both native projects and the Editable VRM match across
Release and ASan/UBSan. The exported file passes four pinned VRM/MToon schema
checks with zero Khronos errors and eight warnings.

The DomeD Wayland dialog and synthetic OpenXR controllers on software GL and
Intel Arc A770 save the same bound project as the native worker. Both existing
19-part CC0 VRoid binding regressions pass in Release. VRM 0.x linked native
accessories, retained-source fields, independent prepared normal domains and
physical device use remain open.
[Surface Heat validation](validation/vrm1-surface-heat-20261127.json)

### Affine weight brushes and linked joint slots

The existing skin weight tool accepts world-space capsules on affine meshes.
Renderer picking and worker evaluation use the posed surface. Symmetry mirrors
the stroke through the object's local plane and preserves a circular radius
around the mirrored path. Ordinary similarity placement retains its existing
local brush coordinates. A held object's preview motion is removed from the
brush sample before solving, with the held object as the sole edit target.

Linked native accessories and source meshes resolve their selected, mirrored,
and locked joints through the same immutable original-node table. Each
recipient can use a different skin slot order. A recipient lacking a selected
joint can still receive a valid mirrored influence. A separately imported
instance of the same file remains outside that edit. Native tests exercise
reflected shear, differing tables, cancellation, Undo and Redo. The textured
VRM 1.0 fixture replays authored weights, morphs and baked FLOAT emission from
Editable VRM, and the Khronos and pinned VRM schema checks are recorded below.

The DomeD Wayland test invokes the actual universal-menu weight dialog and
paints the rendered heatmap with the pointer. Both synthetic OpenXR profiles
exercise controller contact after a reference-space change. Losing focus
before release restores the session's original native project. The first
fixture used pre-rebase coordinates and missed the mesh by 20 cm. The corrected
fixture keeps contact at the same physical point.
[Affine weight brush validation](validation/affine-weight-brush-20261127.json)

## Source and integration boundary

- Main now admits product1bc13125 and public fixturef1e193c7 after complete
  Release and strict sanitizer qualification. Read
  [the current admission](NORMAL-RUNTIME-ADMISSION-20261117.md) for exact
  owning-source/test/runtime roles. The newer advanced90fad product remains
  separate and is not admitted by this milestone.
- The earlier3d164382 baseline with the explicitly exercised
  c54 test reporter/02d coordinator remains separately qualified. Read
  [baseline admission](GUARD87-RUNTIME-ADMISSION-20261115.md): Release87 and strict
  sanitizer87, desktop208, syntheticXR776 and separately qualified software/Arc.
- The successor normal-source product1bc13125 has native/sanitizer and
  software/Arc component evidence. Read
  [the normal-source qualification](ARTIST-NORMAL-GRAPHICS-20261115.md).
- Frozen combined candidate090f009ede2c0623ca616fe892223b4f68f1c2c4 is pushed on
  work/authoring-normal-integration-20261115. Its worktree is
  artifacts/authoring-normal-integration-20261115. It merges main302e847d and
  test source6c8 through real merges; production remains exact1bc.
  Do not edit this source during its build/audits.
- A fresh App1bc component passes loader/version and the existing52-check GUI
  regression. This is separate from the full combined build and new workflow.
  Read [the GUI proof](APP1BC-SOURCE8-GUI52-PASSED-20261115.md).

## Build results and running jobs: inspect before acting

Authoritative state is the current service/process and its output, not this
snapshot. Never restart a job merely because an observation handle times out.

1. Release owning build: ds-native90-release-build-20261117.service,
   MainPID1978514, InvocationIDf18eb32adee84544b99a1c6404d1d403.
   Plan: artifacts/native90-release-planning-20261115/
   release-090f00-20261117-audit/plan.json, SHAccf9931035481459d7f51ec03e829ee2572e424d381d2bbc69a29c1fe26e1661.
   Status is execution-native90-v1/status.json under that audit directory.
   Actual build and final audit terminate0 in799.133s:291 fresh compilations,
  745 verified independent whole objects,737 fresh links,3 generators,1776
   outputs and1036 dependency owners/434920 incidences with0errors/drift[].
   Status SHA3c4fd01b2a6702ee0069a744375b9d4a087ef4d8ed6a7faff829d22fe49be36c.
   The unit is independently captured as successful and stopped. No reused
   object is called newly compiled; old/new compiler records remain separate.
   Native90 and both whole-App public desktop64/syntheticXR260 matrices now
   pass; see NATIVE90-RELEASE-ACTUAL-20261117.md and
   WHOLE090F-PUBLIC-UI64-XR260-20261117.md for exact source roles.
2. Strict sanitizer build: ds-native90-sanitize-build-v2-20261117.service,
   InvocationIDf2bcbf89dda84a1dae2590e06d016dd4. Plan-v2 SHA
  62116c27b70b37459d186e037acc51984d34fac8262760e5f50351ac8c21f8d9.
   Status is artifacts/native90-sanitize-planning-20261115/
   sanitize-090f00-20261117-audit/execution-native90-v2/status.json.
   Prepare-only was actual0. First executor launch stopped before staging:
   its policy incorrectly rejected two existing optimized CPU/FMA test owners.
   The [v2 correction](SAN90-EXECUTOR-V2-20261117.md) preserves exactly those
   two O3/march=native owners and O1 for the other1034, with ASan/UBSan and
   frame-pointer instrumentation for ALL1036. Source/CMake/commands are unchanged;
   original failure and expected pins remain preserved. The v2 owning build
   now terminates0 in5645.490s with1036 owners/1776 outputs, zero drift and
   no survivors; read NATIVE90-SANITIZE-OWNING-20261117.md. Its separately
   reviewed strict native90 run also passes ALL90 suites plus version,
   workspace27/373 and raw90159, with final drift[]/owned[]/released lease.
   Actual unit2934532/Invocation7d8e087a completed0 and was stopped only after
   root captured terminal properties and journal. Read
   NATIVE90-SANITIZE-ACTUAL-20261117.md for the scoped runtime proof.


Builds use regular-user bounded units, two compiler jobs and8GiB aggregate RSS.
No system installation, physical-headset launch or session restart occurred.

## New prepared-source public workflow

Initial6c8 fixture/runtime/font complete TUs and three links pass. Native91 also
passes, but the new capsule producer fails before UI: it compares PaintedMesh
wrapper pointers across Scene::snapshot(), which intentionally detaches wrappers.
The original failure is preserved under
artifacts/artist-prepared-public-link-v3-20261115/native-public-v3-20261117-v1.

Test-only childf1e193c7563eacc4db1d40518235450975460b15 captures the pointer baseline
inside the detached scene before Bake, additionally retaining full encoded input
and original-scene checks. Production is unchanged. Its complete fixture TU and
fresh link pass; runtime/font/scenarios remain explicitly6c8. Native capsule/
font qualification is now actual0, with all47 commands,4 genuine cases,
32 positive phases,8 wrong-Original refusals and all bitmap checks passing.
Read [the native seal](ARTIST-PUBLIC-NATIVE-20261117.md) and actor artifact namespace
artifacts/artist-public-snapshot-link-20261117; do not blindly rerun old failures.

The earlier component App passes desktop64/Arc syntheticXR260 in its explicitly
recorded3d context. The fresh whole090f App now ALSO passes desktop64 and
Arc syntheticXR260, with ordinary loader/version0, all7 critical ELF roles,
actual Arc PCI03/renderD129/i915/liveFD, exact source/normal/Save/history/reopen
checks, unchanged time/frame bounds,0drift/noowned and stopped units. Read
[whole-App qualification](WHOLE090F-PUBLIC-UI64-XR260-20261117.md). The two
matrices are distinct, not relabeled. Both use fixturef1 and runtime/font/
scenario6c8; no whole-f1 owning build is claimed.

The fresh wholeApp also passes14 actual native Wayland/DomeD checks on Arc:
application GL and canonical compositor Vulkan, visible clay canvas, real
universal menu/text/modal commands, desktop-side action, Undo and normal close.
Read [native Wayland GPU proof](WHOLE090F-WAYLAND-GPU-ACTUAL-20261117.md).
The canonical compositoracc build is optimized and uses the current SDK/private
bitmap stack; Cargo may reuse valid dependency artifacts. Private Xvfb presents
the nested compositor, which has a diagnostic copy. This is not native DRM
scanout/zero-copy or physical-headset acceptance. Failed staging/display/observer
attempts remain preserved separately. The test-only observational EGL hook
queries the actual context and changes no application rendering.

Operational drivers are in artifacts/prepared-public-operational-20261117 and
artifacts/whole090f-wayland-20261117. Use the common graphics lease before ldd/
products/GL and release only after owned-process cleanup. The whole SAN runtime
is now qualified separately above. New advanced-family products still require
their own reviewed component gates.

Combined native90 runner is prepared in artifacts/native90-release-gates-20261117;
its exact driver SHA is55f06be3963aaff1726962b224d7a534015ea89b179cb13e9e935dfe4744f057.
It now passes ALL90 actual native suites plus app-version/workspace27/373/
raw90159, with full posthash0drift/noowned and successful stopped user unit.
Actual status SHA8f496335c8b92cedc8887a9a53112d61c798ab20ecb465b37dbc853ceeddaaf2.
The native run uses the genuine whole090f build. Whole-App GUI/XR and native
Wayland evidence are recorded separately above. Use the common lease
/tmp/dome-sculpt-arc-device.lock before ldd/products/GL and release only after
owned cleanup. Original87/SAN/runtime failures remain honest separate records.

A further coherent source branch work/authoring-public-integration-20261117
(commit5605520b) merges the test-onlyf1 correction
with090f without modifying the frozen source. Product/tests/build
files matchf1 exactly. No whole-build560 claim follows from this source merge.
The separate pushed admission draft637ea1f4 on
work/normal-runtime-admission-20261117 merges that source with main771031f8;
read NORMAL-RUNTIME-ADMISSION-DRAFT-20261117.md in that worktree. Its strict
sanitizer condition is now satisfied; main merges this history in the current
qualified admission. No whole-f1 owning build is claimed.

## Next production slice

Agent artist_normal_completion is implementing owning Rasterize/RetainSource
normal Bake-source adapters in a separate branch, preserving source domains,
PBR/MToon roles, frame/pose transport and exact normal-event/material pairing.
Checkpoint102f0af4 now passes all16 actual native combinations with249415
checks, plus prepared91 and artist139; read
[the component proof](ARTIST-ADVANCED-NATIVE-20261117.md). Its separate child
90fad800 bounds the full owning ancestor replay graph before deep validation;
fixtureaa8db16a passes17 native cases/263495 checks plus prepared91/artist139,
including chained edits, every observed traversal cancellation boundary, cycle
refusal and atomic worker/Save quota refusal. Read
[the sealed child proof](ARTIST-ADVANCED-CHAIN-NATIVE-20261117.md);
native success is not strict sanitizer, graphics
or whole-App admission. Genuine first-Bake fixture setup
and stale-event negatives were corrected without weakening source guards;
original failures remain preserved. Canonical/native32/independent writable-paint
domains remain explicit refusals pending their own actual adapters.

All six new strict component TUs and three fresh links pass in
artifacts/artist-advanced-normal-sanitize-20261117. The separate native-v2
runtime now also completes0: advanced17/263495, prepared91 and artist139, with
live ASan/UBSan witnesses for each ELF, leak detection, all17 exact ordered-save
pairs, drift[]/owned[]/released lease. Status SHA
f8e9c649ebf0a324be9e3ba7ef48693eb662cf3fedcdb4281d47f694733dad03.
Root captured actual unit3089942/f021bca5 success before stopping it; the scoped
proof is integrated in main0094ee24. Graphics/whole-App admission remains
outstanding for advanced90fad.

Public source checkpoint8bb4072d adds separate source-use and UV-creation
desktop/XR scenarios. Its two complete Release test TUs and three fresh links
passed. The first retained-source producer exposed four geometry-only calls to
context-free PaintedMesh encoding, which requires an owning sampling archive.
Fixture-only child27ff940b compares the actual geometry directly instead; the
original failures remain archived. Its fresh native TU/link and native-v3 gates
pass: advanced17/263495, seventeen ordered-save pairs, eight source-use and eight
UV-creation cases, 128 positive verifications, 32 expected negative refusals and
bitmap checks. Read [the native proof](ADVANCED-PUBLIC-NORMAL-NATIVE-V3-20261117.md).

All eight actual desktop source-use cases pass128 checks in sixteen fresh Apps,
including real source/normal controls, second Bake, Save, Undo/Redo and reopen.
The normal-error maximum is below .00510 against .035; wrong-domain/omitted/
swapped controls retain .05 sensitivity. Read
[the desktop matrix](ADVANCED-PUBLIC-SOURCE-GUI-MATRIX-20261117.md).
These are explicitly product90fad/fixture27ff/runtime-and-scenarios8bb, unchanged
090f UI/support and font6c8. They do not admit advanced production into main.
All eight source-use syntheticXR cases pass65 checks each on authenticated Arc,
total520. All eight separate desktop UV-creation cases pass112 checks. Read
[source-use XR](ADVANCED-PUBLIC-SOURCE-XR-MATRIX-20261118.md) and
[desktop UV creation](ADVANCED-PUBLIC-UV-GUI-MATRIX-20261118.md).
UV-creation XR first fails a test reporter/capture contract: intended pressure
was logged for unused float actions, and captures14/27 conflict with actual
render skip/tracking loss. Test-only childb7d6ff17 records returned pressure and
observes13/29 while preserving all action timings and original render/tracking
events. Its full runtime TU/fresh DSO and all-eight rerun now pass208 checks;
read [the faithful XR observation proof](ADVANCED-PUBLIC-UV-XR-MATRIX-V2-20261118.md).
Operational statuses remain under artifacts/advanced-public-normal-operational-20261117.
Each case retains the original bounds and common device lease. No
physical-headset result follows from synthetic XR.

The independent advanced renderer compiled and linked successfully, but its
first actual software run failed the negative-control contrast requirement.
Correct PBR RGB errors were0,1,0,1; omitted-normal differences3,4,1,6 never
reached7. A separate wrapper rejected a non-ELF deleted Mesa lp_dma_buf mapping.
Both failures and all images are preserved. A CPU forecast across68 views
calibrates all16 known PBR control colours within1 and finds interior PBR
witnesses. Authored MToon estimates remain insensitive and graphically
uncalibrated. Read [the actual contrast record](ADVANCED-NORMAL-CONTRAST-ACTUAL-20261117.md).
The declared display-only presentation and extra interior probes now compile
and link. Its source2c687a1a preserves genuine normal data/source ownership and
publishes through Document. The CPU forecast passes68 views and selects438
probes including all272 original probes, with predicted contrast in both roles.
The first corrected software GL fails a MToon material control:231,217,209
against196,207,197. Dropped generic-source colour metadata caused that mismatch;
the corrected ordinary control now agrees exactly, with the initial six views
passing. The next actual failure is real continuous normal-detail loss: source
RetainSource64 sampled through a compressed current atlas into target64 exceeds
.035 between texel centres, with original-probe error up to .21789. All original
low-resolution cases and probes are preserved; production fidelity checking and
an explicit higher-resolution retry workflow are in progress. Results remain under
artifacts/advanced-normal-display-owner-build-20261118/software-display-v1-20261118.
The agent is diagnosing actual material/normal transport; no advanced GL/Arc
success is claimed and no threshold or genuine normal data is weakened.

The next canonical normal-field source adapter is implemented separately at
85eafc42. Its changed private headers invalidate142 existing owners; the selected
headless slice is49 core plus4 fixtures. The first compile stopped after28
successful complete TUs on a missing HDR-authority include. The include-only
child preserves that failure; compile-v3 prepares25 remaining complete TUs and
authenticates the original28 through actual dependency files and byte-identical
child inputs. Compile-v3 completes0 with all25 fresh TUs and no drift; the193-member
core archive (49 refreshed owners,144 authenticated unchanged owners) and four
fresh fixture links also complete0. The first canonical runtime fails a test
assertion comparing a deliberately detached conversion paint wrapper with its
mutable original. Fixture-only childb11f9d42 preserves the failure and compares
actual geometry/maps/event/content and detached deformation instead. Its fresh
fixture compile/link pass. Native execution passes advanced17/263495, prepared91
and artist139 independently, then canonical32/525092 with32 ordered Save pairs.
Read [canonical qualification](ARTIST-CANONICAL-NORMAL-NATIVE-20261118.md).
The fresh product85/b11 strict sanitizer core/four-fixture gate also passes;
read [its exact scope](CANONICAL-NORMAL-STRICT-SANITIZE-20261118.md).
Other affected consumers, new-family graphics and broader public application
qualification remain pending. Do not reuse an
old renderer with the changed private packet layout. The32-case canonical
matrix does not implement the separate native32 writable-paint source family.
The latter, canonical writable-paint and joint source-colour/normal adapters now
qualify as SOURCE paths at product441d9985 with explicit fixtureaa8dfdbd/joint48d5dfa3.
All six Release suites pass: advanced263495/prepared91/artist139/canonical525092,
writable64/619634 and joint8/346305. All121 ordered Save pairs match exactly;
read [the component proof](ARTIST-WRITABLE-JOINT-NATIVE-20261118.md).
This adds immutable paint-attachment capture, source-menu eligibility, correct
independent PBR/material sampling and bounded colour/normal ancestor replay.
Original compile/link/fixture failures remain preserved. Fresh strict sanitizer441
now also passes all six suites/1754756 checks and121 exact ordered Save pairs;
read [the strict component proof](SOURCE441-STRICT-SANITIZE-20261118.md).
Matching new-packet graphics and the combined application's own native/sanitizer
qualification remain pending. Product85 results are not relabeled441 or combined.

## Coherent integration build

Isolated branch work/authoring-canonical-public-integration-20261118 is pushed at
8a8ecea1. It merges current main, canonical85eafc42, public fixture27ff940b and
independent graphics2c687a1a through real merges. All765 production/build/asset
files match85 exactly; selected test/runtime roles are checked explicitly in
its integration receipt. This is source composition, not main admission.

Fresh Release configuration and the whole production application target pass in
artifacts/authoring-canonical-public-release-20261118 under
Invocation7d8c6f8b6e694690b7970cc3e097a259:242 compiler owners,93903 dependency
incidences, all193 core members and260 build steps in670.415s. Ordinary loader
exact72 and version also pass. Terminal/journal captured before stopping the
completed unit. Read [fresh build proof](CANONICAL-PUBLIC-RELEASE-APP-20261118.md).
The fresh application additionally passes one source-use desktop16 and matching
Arc syntheticXR65 canary, explicitly App8a/product85 with older unchanged
fixture/runtime/font roles. Read
[the coherent App canary](CANONICAL-WHOLE-APP-SOURCE-CANARY-20261118.md).
No all-target/test or full new-family application matrix is claimed. Keep its
source worktree frozen, including tests and CMake files.

The newer real-merge draftab497007 on
work/authoring-combined-source-20261118 combines main4416, SOURCE441/proof9bba,
filtered-quality8eba and creator75/test3666. Its fresh whole App target now
passes244 actual compiler owners/195 core members and262 steps in1116.610s under
ds-authoring-combined-release-app-20261118.service, Main1327750,
Invocation3721533d8d604d8c8c8a0b36d3b30149. Actual dependencies, the complete
195-member archive and174 linker inputs are audited. Ordinary
loader72/version0 also pass. The completed unit/journal are captured and stopped;
read [the exact build scope](COMBINED-AUTHORING-APP-BUILD-20261118.md).
No native/GL/application workflow or all-target acceptance is claimed for this
union. Keep its source and artifact tree frozen.

The separate pushed successor63956adc on
work/authoring-combined-checked-source-20261118 real-merges the bounded2048
target-resize childea838 and creator reporter/wordingd566. Its CMake conflict
resolution retains current filtered and full legacy17 tests plus all canonical,
writable and joint targets. Fresh App/seven-fixture compilation now completes0
with251 actual compiler owners/195 core members,276 steps in551.078s under
ds-authoring-combined-checked-release-20261118.service, Main1549843,
Invocation5f3dc23a5a99429d80b4351fca6d9067. Actual dependency/archive/link audit
also passes, and the terminal unit/journal are captured before stopping.
Read [the exact selected scope](COMBINED-CHECKED-APP-FIXTURES-BUILD-20261118.md).
No whole-family native or graphical qualification follows from compilation.

Fresh strict ASan/UBSan full core plus4 fixtures completes0 from immutable b11/
product85 in artifacts/canonical-normal-headless-sanitize-20261118:193 fresh core
members/212 actual compiler owners,851.199s. Runtime Invocation96b5dcc1 also
passes advanced263495/prepared91/artist139/canonical525092 with49 exact ordered
pairs, live ASan/UBSan witnesses, leak detection, no address-space cap and empty
drift/survivor lists. Both root units were captured then stopped successfully;
do not restart them. The compressed scoped proof is committed above.

## Current resumed slices — 2026-11-18

The latest user resume supersedes the previous round's pause. The original full
production goal stays active and incomplete. Main still admits product1bc; the
new component code is on explicit branches until combined qualification.

- **Combined integration:** frozenf599 Release App+13-fixture build/audit passes
  259 owners/197 core members, but its selected runtime exposes a missing
  separately qualified sampler producer. Root had merged fixturec56 without
  productione006. The original13 positives and final MToon validation failure
  remain preserved. Corrected real-merge child05f5d1cc adds e006 and its original
  helper/regression, with exactly2 affected complete owners +new sampler TU,
  257 qualified unchanged owners and15 fresh links. Loader/version72 pass.
  All15 coherent Release cases now pass265913 checks, including full17-family
  filtered workflow646 under originalAS2/RSS3 and all creator/HDR/legacy checks.
  Read [corrected runtime proof](CURRENT-COMBINED-SAMPLER-RUNTIME-20261118.md)
  and [initial owning build](CURRENT-AUTHORING-COMPOSITION-20261118.md).
  Current05 strict15 cohort has terminated unsuccessfully under
  ds-authoring-current-sampler-sanitize-native-v2-20261118.service,
  Invocation695aa961493d49299c1c84da387f9870 (former Main252918). No AS caps,
  original RSS and900s case bounds. Sampler55 passes; advanced17 exceeds the
  original deadline at900.127s/-15 with peak owned RSS2625769472 below3GiB.
  Remaining cases do not run. Terminal/journal capture and process-identity
  cleanup are complete; the device lease is independently free. See
  native-selected-v2/terminal-closure.json in the strict artifact directory.
  Its first
  fast-sampler observer miss is preserved, corrected observer holds actual
  executable FD and captures maps before post-run hashing. Sampler55 has
  actual live ASan/UBSan witness; full strict acceptance remains pending.
  Public current App/desktop/XR and broader all-target admission remain pending.
- **Independent HDR GPU:** productc524/fixture212 now passes actual llvmpipe
  source64/current512 PBR and MToon, before/after editable physical paint.
  All original FLOAT coefficients survive GPU extraction exactly;4422 checks
  pass, PBR error1 and MToon0 under bound2. The same production's prior old
  FLOAT172040 and complete MToon81 product steps pass separately; their failed
  outer/new-fixture phases stay failed. Read
  [the scoped proof](HDR-INDEPENDENT-GPU-20261118.md). Exact product hardware
  now also passes on authenticated A770:105 reads share one EGL context,
  all4422 checks/coefficients and four RGB phases pass unchanged. Read
  [Arc proof](HDR-INDEPENDENT-GPU-ARC-20261118.md); root independently rehashes
  all34 actual archived authorities. Resource/fault stress and actual combined/
  public application qualification remain pending.
- **HDR/native export:** genuine1a joint51247409 and current controls752/24 now
  pass on current exportcore. SOURCE8 export60a1 implements the actual owning
  source corner/paint route while preserving the visible original source.
  Native export16400 checks and23707 independent probes pass (HDR2.513e-6 under
  unchanged2e-4), separate64/512 witnesses, Scene43 restore, byte-identical
  second-cycle/worker export and real forgery refusals. Three actual GLBs have
  Khronos0 errors. Expanded Release32822 and strict ASan/UBSan/leak80255
  checks now pass, including actual coordinate/source-owner forgery, hidden
  Scene43 restoration and legacy worker controls. Root rehashes all570 actual
  archived authorities; read [source export proof](RETAINED-HDR-SOURCE-EXPORT-20261118.md).
  Original guard failures remain preserved. No combined/public admission yet.
- **Filtered normals:** e006/c56 passes native17 current families plus historical
  corpus. CPU forecast68/37968 dense points now passes under unchanged bounds,
  and all68 software views/432 points/1796 PNGs pass3721 checks, max RGB1.
  Root independently rehashes every archived member and actual image authority.
  Read [forecast](ADVANCED-NORMAL-FORECAST-20261118.md) and
  [software graphics](ADVANCED-NORMAL-FILTERED-GRAPHICS-20261118.md).
  Arc's actual product and complete independent saved-evidence audit now pass,
  including actualA770/renderD129/i915/136boundaries and all images/numerics.
  The original outer renderer-prefix/parser failure remains preserved separately;
  the full scoped software/Arc proof is linked above. Root independently
  rehashes all1818 Arc archive members against actual authorities and audit0.
- **Creator:** b75/de60 actual native448 VRM +44 workspace +352 controls +1
  fixture checks pass, including six female/male styled/reopened/posed exports
  and six genuine refusals. All six exports pass official schemas and Khronos
  with0 errors (21 naming/existing skinned-node warnings each). An unrelated
  empty Scene object was incorrectly dereferenced by the fixture; corrected
  avatar-group scoping preserves unrelated objects. An outer metadata assertion
  expected fixture0 instead of actual1; original1 is retained and a separate
  read-only9518-pin review establishes the precise positive scope. Read
  [native VRM proof](CREATOR-NATIVE-VRM-20261118.md). Current strict and actual
  desktop/XR UI runtimes remain pending; do not borrow oldApp GUI results.

Two genuine production defects are now isolated from the qualified05 source:

- HDR source capture's whole-before-Scene retains unrelated2048 destination
  rasters (160MiB) against32MiB source quota. Exact joint2048 reproduces the
  before-raster refusal. Source/dependency-only context closure is implemented
  separately in6a7d55a8, compiling/qualifying without raising the quota; old
  Scene43 contexts and full outer project restoration must stay exact.
- Independent sculpt edits double-charge persistent shared storage across
  different COW roots. Same fullsize4-object probe fails f599 at the second
  edit and passes3aa7aea8 allfour within512MiB, final327634597 bytes versus
  initial228304414, preserving density/queries/affine transforms/guards. Cold
  reopen, recovery and original independent-authoring sustained benchmark remain
  pending before this isolated feature can be integrated.

Root rechecked canonical DomeD local and remote main onNov18: both remainacc2b70.
No system installation, physical-headset launch or active-session restart occurred.

## Canonical toolkit and full remaining goal

[Nov17 effective-closure checks](CURRENT-TOOLKIT-20261117.md) confirm canonical
DomeD local/remoteacc2b70 and both SDKs remain current. Use
artifacts/sdk-20261111/toolkit-{release,sanitize} and the explicit private bitmap
runtime /opt/fltk-vr/bdf-runtime. Updated unrelated /usr font-library copies are
outside the actual selected72-provider closure; do not rewrite old expectations
or rebuild solely because an unused historical/global manifest differs.

The [Nov18 progress assessment](PROGRESS-ASSESSMENT-20261118.md) describes
the earlier pause and the remaining production work at that checkpoint. This
Nov26 handoff reflects resumed work.
Complete production sculpt/local meshing/recovery, painting/texture sets/baking,
remesh/retopology/UV workflows, humanoid/rig/weight authoring, glTF/VRM coverage,
physical XR/input and accelerator execution remain required. Controller trays
and spatial node editing and history are the next implementation milestone.
ArmorPaint is assessed, not integrated as a hosted engine. Preserve the accepted
selection interface and CC0 VRoid-only creator bases. Passing subsets, build
completion or an integration checkpoint do not complete the goal.
