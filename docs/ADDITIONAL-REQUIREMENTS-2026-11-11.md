# Additional XR authoring requirement — 2026-11-11

The user requested: “Additionally, mark spatial node-based editing/history as
further goal along with controller trays”. This extends the complete original
Dome Sculpt objective. On 2026-12-09, the user promoted both spatial node
editing and history and controller-mounted tool, function and selection trays
to the immediate implementation milestone. Finish integrating the mounted
workflow and qualify it with native and synthetic OpenXR checks before the
next live headset test. The live test then evaluates controller reach,
readability and the complete editing workflow in the headset.

Provide spatial node-based editing and an inspectable spatial representation of
editing history in the existing native C++20 FLTK/OpenXR application. Controller
interaction should support selecting and arranging nodes, editing their exposed
parameters and connections where applicable, and inspecting/navigating prior
editing states with a clear indication of the active document/history state.
The exact node types, graph layout, controller bindings and whether history
branching is appropriate remain design work; this request does not prescribe a
new document format or silently replace the current history model.

Use the existing shared document commands and preserve original geometry,
material/source-role and avatar authority, exact Undo/Redo/cancellation, stale
source/generation rejection, ordered saves and crash recovery. Node/tray focus
must prevent unintended scene strokes and handle tracking/reference/focus loss.
Respect DomeD universal-menu, bitmap appearance and standard keybinding rules.

Before a live test, qualify a GPU Release candidate with the native command
tests and the hardware-rendered synthetic OpenXR workflows. Cover opening the
trays, moving from Selection to Nodes, changing a node, undoing and redoing
through History, and saving and reopening the accepted project. Include a
cancelled gesture and a tracking-loss case that leave the scene exact.

Run the registered tray and node checks from the configured GPU Release
build directory with the selected GPU and hardware OpenGL available.

```sh
ctest --output-on-failure \
  -R '^(spatial-|object-selection$|texture-paint-mounted-controller$)' \
  -E '^spatial-gpu-render$'
```

For live acceptance, first verify valid stereo submission and the headset and
controller tracking needed for the workflow. Move the mounted tray to the
other controller with grip plus stick click and continue on the same page.
Check tray position, text readability and reach on each hand. On a test project, switch
brushes and make a sculpt stroke with Tools mounted, then use Save there.
Switch to a different sculpt object through Selection and check that its
brush starts disarmed. Use **Sculpt** on the object's Nodes card to arm its
current layer and check the target name in Tools before the next stroke.
From a group in Nodes, open **Add sculpt** and check the destination. Hold
**Clay sphere**, check its outline and release on **Empty sculpt** to cancel
the gesture. Close and remount on the other hand. Check the same destination,
then confirm either starter on release. If work is pending, remount and
choose **Save when ready**. Close again and remount after publication.
Check that Nodes reveals the new sculpt inside the group. Undo and redo
the creation from History, then reopen the saved project.
From a browsed Selection page, open **History** and hold **Back to Selection**.
Interrupt the holder's grip tracking before releasing. Remount on the other
hand, try releasing away from the button, then use a fresh press and release
over Back. Check the original page and selected objects. Open **Nodes** and
visit History again. Undo and redo an edit, use **Back to Nodes**, and check
the active card. Save the accepted state and cold reopen the project.
On a test project, open **Manage node** and review **Delete**. Close during
the confirmation press, remount on the other hand and verify the same
node and cleared confirmation. Start Delete again, then remount during
work. Try **Cancel work** after queueing Save and check the open file.
Complete a retry and confirm that Nodes reveals the surviving object.
Repeat with a selected batch and with **Ungroup** on a nested group. For
Ungroup, verify the former parent's children and check Undo and Redo.
From Nodes, open an editor for a sculpt layer, material field, shape key
or joint. Apply an edit, close its tray or interrupt the holder's grip
tracking, then remount on the other hand. Check the same page and target.
While work is pending, queue **Save when ready** and use **Cancel work**.
Verify that the open file still has its original content. On retry, close
while the edit runs and reopen after it finishes. Check that the browsing
page and active target are still available, even if the active card was off
the browsed page. Review the edit in History and reopen the saved project.
Open **Edit faces** on a material field and select a face. Hold **Assign**,
close the tray with the other controller, and remount. Check the same picked
face and destination, then confirm the assignment with a fresh press.
Remount during the job to try **Cancel work** after queueing Save. Retry and
close during the accepted job. On remount, check the authored Materials field.
Repeat with **New set from faces** from the Tools tray. Verify the new set,
then undo, redo and reopen the saved project.
Open **Files** and browse to a folder containing OBJ and FBX files.
Select a model on a later page. Hold **Import**, check its outline and
release over another entry. Close and remount on the other hand. Check the
same folder, page and selected file. Confirm Import and, while work is
pending, remount again to use **Save when ready**. If the import finishes
while closed, check the selected node after remount. If Files stays
mounted, choose **Show imported**. Undo and redo the import in History,
then reopen the saved project and check the existing paint.
Hold a Nodes editor shortcut, check its outline and release away from it.
Repeat with tracking loss during the press. Verify that only a release over
the same button opens the editor for the captured mesh.
Inspect an eligible inactive mesh in Nodes and launch Edit UVs directly.
Check that the mesh becomes active on release, the other selected meshes
stay selected, and cancelling returns to the inspected card. Repeat with
Polygons, Retopo, Remesh and Plane cut on a test project.
Apply Remesh from Nodes, close the tray during processing and remount on
the other hand. Check that Cancel work and Save when ready follow the job.
Try Cancel after queuing Save. The original file should stay intact, and
the staged dimensions should be available for retry. Complete a retry with
Save when ready and check that Nodes focuses the accepted result.
Apply Plane cut from Functions and from Nodes. Close the tray during Apply
and remount it on the other hand. Use Cancel work after queueing Save, then
check the original file and staged plane. Retry with Save when ready. Check
that Functions stays mounted from its own shortcut and that the Nodes shortcut
opens the shell beside its cap in the cut group.
While staging a plane, open History and compare the named placement, cap and
parameter checkpoints. Jump back several edits, then jump forward and check
the restored preview. Release away from a held card and try again after
tracking loss. Close on an older page and reopen it on the other hand.
During Apply, interrupt grip tracking on the tray holder with a trigger
held. Use grip plus stick click on the tracked hand to reopen the same job.
Bring the original hand back with its trigger still held and aim it at
Cancel work. Confirm that the job continues and that a fresh press after
release can use the control.
Open **Procedural Detail** from Functions and stage a grid and seed.
Interrupt grip tracking during an unconfirmed grid adjustment and remount on
the other hand. Check that the staged grid and seed return. Confirm Apply,
close the tray and remount to check Cancel and Save when ready. Repeat from
**Sculpt layers** and let Apply finish while the tray is closed. Remount to
the new layer, then reopen Detail and compare the retained settings.
Fill a mask with Tools mounted. While the job is pending, close with Escape
or interrupt grip tracking and remount on the other hand. Verify that
**Cancel work** and **Save when ready** operate on the same job. Reopen after
the job finishes and check the same mask brush. Undo the fill in History.
Confirm that a held trigger cannot cancel the job or start a stroke after
the tray moves. Switch the active object while Tools is closed and check that
the previous brush stays disarmed on remount.
On a painted mesh, choose **Paint** from Nodes and check the object and
layer named in Tools. Open **Materials** directly from Tools. On a mesh with
multiple fields, select a different field and check that Tools disarms the
brush. Use **Paint field** once the selection finishes and check the new
target in Tools. Select a different named layer in Layers and return through
the ordinary Tools tab. Check that the brush is disarmed. Use **Paint layer**
from Layers to arm that target, then change channels, complete a stroke and
use Save on the same tray.
With a texture-set field active, choose **Add paint layer** from Tools.
Close the tray or interrupt the holder's grip tracking while work is pending.
Remount on the other hand and use **Cancel work** after queueing Save. The
paint, named layer and open file should stay exact. Retry and let Add finish
while the tray is closed, then verify the brush on the new layer. Repeat
with **Next paint layer** and **Layer visible**. A hidden layer disarms the
brush. Check each named edit in History, then use Save and reopen.
Open **Image projection**, browse to a later page of a PNG library and hold
a file row. Close and remount on the other hand. Check the same folder and
page, then release over the PNG on a fresh press. Remount during a second
load to try **Cancel image load** and check that the previous image and
page return. Place the projector, interrupt either controller while holding
the trigger, and remount. The previous pose should return and the held
trigger should require release before another action.
Release a paint stroke from Tools or Projection and interrupt the tray
holder's tracking while the stroke finishes. Remount on the other hand
and check the object, field and layer. In Projection also check the loaded
image and pose. Queue Save and cancel the stroke to check the prior file
and surface. Retry and let the stroke finish with the tray closed. Remount,
undo and redo the stroke, then save and reopen the project.
From **Materials**, resize a field with paint that supports the target grid.
While the resize is pending, check the field name and try **Save when ready**
after moving the tray to the other hand. Check the named resize and field in
History and verify that Undo restores the previous grid and paint. Try
**Cancel work** on a second pending resize and check the open project file.
Open **Bake** from a secondary material field. Release the held Bake
control away from its button, then repeat with tracking interrupted.
Confirm that the field stays unchanged. Start a Bake, close the tray, and
remount on the other hand. Check the recipient, cage page, Cancel work and
Save when ready. After the worker finishes, use Back to reveal the baked
field in Materials and verify its name in History. Hold Clear baked and
release away before confirming it on a second press and release.
From an active mesh's node, open **Edit UVs**, rotate an island, and apply.
Move the tray to the other controller. The live node and any pending transfer
controls should remain available if the original controller loses tracking.
Use History to undo and redo the edit, then save and reopen the project.
Repeat with the progress tray closed or with its current holder's tracking
interrupted. Reopen on the tracked hand and verify the same Cancel and Save
controls. Let one transfer finish while closed, then remount and check the
original node, group and transform mode.
When a transfer is still pending, **Cancel work** should restore the draft and
the current UV tool to the tray holder. If that holder loses tracking during
cancellation, the draft should stay closed and the accepted file stay intact.
On a disposable project, start **Apply polygons** from a mesh's node. Close
Functions and remount it on the other hand while Apply is pending. Use
**Cancel work** after queueing Save and check that the draft and open file are
intact. Repeat with **Apply patch**, queue **Save when ready** after remounting,
and check that Nodes focuses the accepted patch and the file reopens with it.
In both drafts, perform several edits and open History. Read the operation
names, jump to an older checkpoint and return to the newest card. Try holding
a card and releasing over a different card. Keep the draft intact and check
that the same older page remains visible when you remount History on the other
hand.
Add a temporary paint layer with the brush armed, undo the addition from
History and return to Tools. Check that the restored layer is named and
painting starts only after arming the brush again. Repeat after restoring
an archived branch that uses the same layer ID.
On a skinned mesh, select a joint and paint its influence in mounted Tools.
After releasing, close the tray with Escape or interrupt grip tracking and
remount it on the other hand. Verify that Cancel work and Save when ready
follow the same stroke and that the joint name stays visible. Repeat and let
work finish while closed, then remount, save the result and return to the
same joint card. Tracking loss while the trigger is still held cancels the
stroke. Changing joints while the tray is closed disarms its previous brush.
Lock an influence and open **Bind / transfer**, then **Clean weights**.
From a joint's child branch, set a lower influence limit and release over
**Apply cleanup**. Interrupt grip tracking of the tray holder or close the
tray. Remount on the other hand and check the same pending Cancel and Save
controls. Cancel after asking to save, then retry with Save when ready.
Use **Rig joints** to return to the same branch. Verify the locked weight,
and undo the cleanup to restore the prior weights. Repeat the confirmation
with Bind or Transfer, releasing away the first time and over the button
the second time. Check the named actions in History on a disposable project.
Open **Fit rig** and stage a landmark. Close and remount on the other
controller and check the same marker page and fitting settings. Start
placing a second marker, then interrupt the holder's grip tracking. Remount
and check that the unfinished placement rolled back and the first marker
remains staged. Hold Apply and release away. Repeat over Apply, then close
and remount during the worker. Check Cancel and Save when ready, and reopen
the saved fit from disk. For an existing rig, start from a joint branch and
return to that branch from the result.
Open **Creator** from Functions and stage a custom name and slider value.
Start changing a slider again, then interrupt the holder's grip tracking.
Remount on the other hand and check the last confirmed value. Hold
**Create**, check its outline and release away. Repeat and release on
**Create**, then close and remount while avatar generation is in progress.
Choose **Save when ready** and reopen the saved project. Use **Open Avatar**
to reveal its group in Nodes. Browse to a later page of avatar parts, open
**Copy style**, close it and reopen on the other hand. Check the copied
settings, then choose **Cancel** to return to the same avatar parts page.
Use History to undo and redo the creation.
From **Rig joints**, open **Pose rotation** and stage a change. Check that the
title, axis values and confirmation controls are readable at normal reach on
both hands. Hold **Apply**, check its outline and release away from it. The
rotation remains staged. Release over **Cancel** to return to the same joint
without an edit. Repeat and release on **Apply**. The Joints tray keeps the
same joint in view. While pose work is pending, move the tray to the other
hand and choose **Save when ready**. After completion, undo and redo the turn
from History, then use **Back to rig joints** to return to the same card.
The pointing hand can also click and release its thumbstick to apply.
Interrupt the mounting controller's tracking during another held
**Apply**. Verify that the control closes, the pose stays the same, and the
held trigger cannot apply it when tracking returns.
Open the joint's children, select a child, close the tray, and mount it on
the other hand. Check that the same branch and child are visible and **Parent**
returns to the originating joint.
From a joint branch, open **History**, close and remount it, then use
**Back to rig joints**. The scoped branch and selected child should still
be in view. Repeat with Layers, Materials, and Shape keys. Restore an
archived branch and use Nodes to inspect the restored object.
On a mesh with shape keys, select one key, sculpt it with Tools mounted,
and release. While the stroke is finishing, interrupt the holding
controller's tracking or close Tools and mount it on the other hand.
Check the original key, **Cancel work**, and **Save when ready**. Cancel
after queueing Save and verify the prior project and History. Retry, queue
Save and close Tools while finishing. Remount to check the same armed key,
then reopen the saved project and return to its card. Duplicate a key, arm
its brush and Undo with Tools mounted. Check the name of the restored key,
then verify that sculpting requires arming the brush again. With weight
painting armed, restore an archived branch and check
that the brush needs to be armed again even if the same joint is selected.
Open **Expressions** from a source VRM 1.0 avatar and set a weight. Hold
**Apply pose** and release away to check that the preview stays open.
Confirm Apply, then close the tray or interrupt the holding controller's
tracking. Remount to check **Cancel work** and **Save when ready**. Cancel
after queueing Save and verify the prior pose and project. Retry and let
Apply finish while closed, then reopen to the same Avatar part. Repeat from
Shape keys and check the same key and page after remount. Undo, redo, save
and reopen the accepted pose.
From **Avatar**, choose a part and open **First-person / look-at**. Stage a
visibility change and close the editor to check that the draft clears.
Apply the change again, interrupt either controller, and remount on the
tracked hand. Check **Cancel work** and **Save when ready** while the job is
pending. Finish an edit with the progress tray closed and reopen the same
avatar part. Repeat with Metadata, Spring settings, Springs / colliders,
and Constraints. Undo, redo, save and reopen the edited project.
Select multiple objects by row and by pointing past Selection. In Nodes,
turn on **Select objects** (shown as **Select** beside Remesh) and point at a
ghosted mesh past the tray. Check
the scene marker and card outline, then release on the same mesh. Find the
active card even when it was on another page. Move the tray to the other
hand and touch a selected mesh to toggle it out of the batch. Try losing
tracking or releasing over the tray during a pick and check that membership
stays intact.
With **Select objects** off in Nodes, inspect an inactive node and release over
**Make active**. Check the **Active** label and the remaining selection,
then move or reparent the object. Browse a different branch and use
**Show active** to return to the editing card. Inspect a node in a collapsed
branch, switch to Selection, and check its revealed row without changing the
selection. Try **Inspect** beside a locked or hidden object in Selection.
Check that its Nodes card opens while the same meshes remain selected and
the original editing mesh stays active. Press **Inspect** and release over
the row label to check that the tray and selection stay put. Open the locked
mesh's Layers or Shape keys graph and choose a different card. Check the
highlight and authored value, then reopen the tray and check that the same
card is in focus. The edited object and posed geometry should stay the same.
On a disposable copy, press the Delete confirmation and release
away, then repeat with release over the confirmation.
Verify that only the second gesture starts Delete and that Undo restores the
object and its selection.
Inspect the active and saved History states, then undo and redo. Use
**Show current** after paging away and **Save current** while browsing
an alternate branch. Compare the previewed selection count with the scene
after a jump across a batch edit and after restoring an empty selection.
Open Selection directly from History and check that it reveals the editing
row without changing membership. Page away and use **Show active** to return.
Undo and Redo with Selection mounted and check the restored row on each jump.
Point at a paint state to check the destination
object, field and layer before restoring it. Compare the key names on both
sides of a shape-key duplication. Check that the joint named for a pose or
weight stroke stays the same when the live joint changes. Return to Nodes
and verify the restored card and selection. Switch to History and open
**Projects**. Press **Back** and check that the same timeline or branch is visible.
In Projects, browse a nested folder and select a file on a later page.
Close the tray or interrupt its holder's tracking, then remount on the
other hand. Check the same folder, page and file. Start a fresh review
and confirm Open. Interrupt the holder during loading and recover
**Cancel work**. Retry and let loading finish while closed, then remount
to the loaded scene in Nodes.
Open **Projects** again and reopen the saved project. Repeat on an untitled
test scene. After **Recovery saved** appears, make another edit and open
**Projects** from History. Choose **Save current** and remount on the
other hand, then review and open the same selected copy. Make one more
node edit and save from Nodes.
Browse to an output folder and switch to **Export**. Choose a format,
hold **Export**, and interrupt the tray holder's tracking. On the other
hand check the format, page and folder, and verify that the held press
produced no file. Use **Export as new** and confirm the filename.
Remount during export and check the displayed destination. Cancel while
the export is preparing and check that the destination stays absent.
Retry, close the tray during export, and remount after the file is written.
Browse **Recovery** to a checkpoint on a later page. Hold **Restore copy**
in the review and interrupt the holder's tracking. On the other hand
check the same page and checkpoint, then start a fresh review. Refresh
the catalog while the tray is closed and check that the old selection
clears. Remount a confirmed restore and cancel it during verification.
Confirm again and close while it runs. Remount into Nodes, edit and undo,
then save the restored copy and reopen it.
Use the controller Undo and Redo buttons with Tools or Functions mounted
after reparenting a node. Return to Nodes and check that its card follows
the restored parent.
Open **Connect parent** on a node or selected batch and browse to another
page of destination groups. Hold a destination card, then interrupt the
tray holder's grip tracking. Remount on the other hand and verify the
same source and destination page. Confirm with a fresh press and release.
Check the world placement and Undo/Redo before saving. Repeat with
**Close**, then use Escape to return to the original branch.
Open **Set values** on a node, enter two coordinates and hold **Apply**.
Interrupt the tray holder's grip tracking and confirm the preview rolls
back. Remount on the other hand and check the same node, numbers and
selected axis. A returning hand with its trigger held must release before
it can confirm. Close and remount the keypad, then apply, undo, redo, save
and reopen the transform. Escape discards the entered values.
Close the tray, undo or redo the same edit, then reopen Nodes on either hand.
Verify that Undo during a held transform or closing the tray leaves the
scene as it was before the gesture.
Rename a material field on a later page. Hold **Use** and interrupt the
tray holder's tracking. Remount and verify the same field, draft and
caret. Press **Use** and release away from it, then confirm with a new
press and release. Repeat with a partial Unicode sequence in a layer
name and an inactive object under **Manage node**. Test **Back** and
Escape, then undo and redo an accepted rename and reopen the saved project.
From Nodes, focus a hidden or locked part and open **Selection** to
reveal it. Hold **Inspect** on a different row and interrupt the holder's
tracking. Remount and verify the original page and marker. Choose a
group, close and remount Selection, then open Nodes on that group.
Use **Show active** and check that Nodes opens the editing mesh while
keeping the same selected members.

This changes the order of the XR milestones. The underlying material,
painting, geometry, history and other functionality from the original goal
remain required. See [HANDOFF.md](HANDOFF.md) for the current integration
checkpoint.
