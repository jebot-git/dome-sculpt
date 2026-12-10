#!/usr/bin/env python3
"""Exercise the mounted trays through the native OpenXR loader on a GPU."""
import json
import math
from pathlib import Path
import re
import signal
import struct
import subprocess
import sys
import tempfile

from xr_test_graphics import hardware_environment, hardware_renderer

signal.pthread_sigmask(signal.SIG_SETMASK, [])
app, runtime, helper, output = (Path(arg).resolve() for arg in sys.argv[1:5])
mode = sys.argv[5] if len(sys.argv) > 5 else '1'
nodes = mode == 'nodes'
node_drags = mode == 'node-drags'
node_navigation = mode == 'node-navigation'
node_values = mode == 'node-values'
sculpt_tools = mode == 'sculpt-tools'
brush_sliders = mode == 'brush-sliders'
paint_tools = mode == 'paint-tools'
paint_layer_handoff = mode == 'paint-layer-handoff'
polygon_tools = mode == 'polygon-tools'
retopo_tools = mode == 'retopo-tools'
uv_handoff = mode == 'uv-handoff'
uv_remount = mode == 'uv-remount'
uv_tools = mode == 'uv-tools' or uv_handoff or uv_remount
texture_set_tray = mode == 'texture-set-tray'
history_branches = mode == 'history-branches'
history_selection = mode == 'history-selection'
layer_nodes = mode == 'layer-nodes'
layer_opacity = mode == 'layer-opacity'
shape_nodes = mode == 'shape-nodes'
shape_weight = mode == 'shape-weight'
joint_pose_apply = mode == 'joint-pose-apply'
joint_nodes = mode == 'joint-nodes' or joint_pose_apply
material_grid = mode == 'material-grid'
material_nodes = mode == 'material-nodes' or material_grid
material_membership = mode == 'material-membership'
bake_tray = mode == 'bake-tray'
node_remesh = mode == 'node-remesh-tray'
remesh_tray = mode == 'remesh-tray' or node_remesh
node_cut = mode == 'node-cut-tray'
cut_tray = mode == 'cut-tray' or node_cut
layer_detail = mode == 'layer-detail-tray'
detail_tray = mode == 'detail-tray' or layer_detail
recovery_tray = mode == 'recovery-tray'
project_tray = mode == 'project-tray'
project_save_as = mode == 'project-save-as'
skin_tray = mode == 'skin-tray'
skin_cleanup = mode == 'skin-cleanup'
rig_fit_tray = mode == 'rig-fit-tray'
files_tray = mode == 'files-tray'
files_import_handoff = mode == 'files-import-handoff'
avatar_tray = mode == 'avatar-tray'
expression_tray = mode == 'expression-tray'
creator_tray = mode == 'creator-tray'
add_sculpt = mode == 'add-sculpt'
node_actions = mode == 'node-actions'
node_ungroup = mode == 'node-ungroup'
node_names = mode == 'node-names'
node_selection = mode == 'node-selection'
selection_drawer = mode == 'selection-drawer'
selection_inspect = mode == 'selection-inspect'
readonly_nodes = mode == 'readonly-nodes'
node_batch_actions = mode == 'node-batch-actions'
topology_tools = polygon_tools or retopo_tools
frames = 170 if history_selection else 114 if node_navigation or files_tray else 104 if recovery_tray else 129 if shape_nodes or paint_tools else 84 if layer_detail or node_actions or node_selection or creator_tray or add_sculpt or files_import_handoff else 260 if project_tray else 132 if joint_nodes else 120 if layer_nodes or expression_tray else 96 if detail_tray or node_names else 84 if nodes or node_values or layer_opacity or retopo_tools or remesh_tray or cut_tray or avatar_tray or history_branches or selection_drawer or shape_weight else 72 if (
    polygon_tools or uv_tools or sculpt_tools or paint_layer_handoff or
    material_nodes or material_membership or bake_tray or skin_tray or skin_cleanup or rig_fit_tray or creator_tray
    or node_ungroup or node_batch_actions or project_save_as or readonly_nodes or selection_inspect
) else 54
output.mkdir(parents=True, exist_ok=True)
report = output / 'runtime.json'
destination = output / 'saved.dsculpt'
application_log = output / 'application.log'


def panel_pixels(frame, eye, left, top, right, bottom):
    _, size, _, rgb = (output / f'runtime.json.tools-{frame}-{eye}.ppm').read_bytes().split(b'\n', 3)
    width, height = map(int, size.split())
    scale = width / (2 * .69 * math.tan(.6))
    center = .182 if eye == '0' else .118
    x0, x1 = (round(width * .5 + (center + (u - .5) * .402) * scale) for u in (left, right))
    y0, y1 = (round(height * .5 - (-.08 + (.5 - v) * .402) * scale) for v in (top, bottom))
    offsets = (3 * (y * width + x) for y in range(y0, y1) for x in range(x0, x1))
    return (rgb[offset:offset + 3] for offset in offsets)


def panel_accent(frame, eye, left, top, right, bottom):
    return sum(r < 150 and g > 130 and b > 220 for r, g, b in panel_pixels(frame, eye, left, top, right, bottom))


with tempfile.TemporaryDirectory(prefix='dome-workspace-') as home:
    config = Path(home)
    manifest = config / 'runtime.json'
    manifest.write_text(json.dumps({'file_format_version': '1.0.0', 'runtime': {'library_path': str(runtime)}}))
    env = {**hardware_environment(), 'XR_RUNTIME_JSON': str(manifest), 'DOME_XR_FIXTURE_WORKSPACE': mode,
           'DOME_XR_FIXTURE_REPORT': str(report), 'HOME': home, 'XDG_RUNTIME_DIR': home,
           'XDG_CONFIG_HOME': str(config / 'config'), 'XDG_STATE_HOME': str(config / 'state')}
    project = (config / 'project' if files_tray or files_import_handoff or project_tray or project_save_as else config) / 'source.dsculpt'
    if (creator_tray or add_sculpt or files_import_handoff or remesh_tray or cut_tray or detail_tray or material_membership or joint_nodes or
        shape_nodes or skin_cleanup or rig_fit_tray):
        env['DOME_XR_FIXTURE_ORDERED_PROJECT'] = str(project)
    if files_tray or files_import_handoff or project_tray or project_save_as:
        project.parent.mkdir()
    fixture = ('--node-fixture' if nodes or node_drags else '--ui-fixture' if detail_tray else
               '--node-navigation-fixture' if add_sculpt else
               '--remesh-tray-fixture' if node_remesh else
               '--material-nodes-fixture' if material_membership else
               '--joint-nodes-fixture' if joint_pose_apply else
               '--uv-handoff-fixture' if uv_handoff or uv_remount else
               '--files-tray-fixture' if files_import_handoff else
               '--selection-drawer-fixture' if selection_inspect else
               f'--{mode}-fixture' if mode != '1' else '--fixture')
    if avatar_tray or expression_tray:
        project.write_bytes(Path(sys.argv[6]).read_bytes())
    elif cut_tray:
        subprocess.run([sys.argv[6], '--ui-fixture', str(project)], env=env, check=True)
    elif recovery_tray:
        subprocess.run([str(helper), '--tray-source', str(project)], env=env, check=True)
        recovery_state = config / 'state' / 'dome-sculpt'
        checkpoints = recovery_state / 'recovery'
        subprocess.run([str(helper), '--tray-fixtures', str(checkpoints)], env=env, check=True)
        trusted = next(p.with_suffix('.dsculpt') for p in checkpoints.glob('*.recovery')
                       if Path(json.loads(p.read_bytes())['source_path']).name == 'Checkpoint 1.dsculpt').read_bytes()
    elif project_tray or project_save_as:
        subprocess.run([str(helper), '--project-fixtures', str(project)], env=env, check=True)
        target = project.parent / 'Projects' / 'Target study.DSCULPT'
        trusted = target.read_bytes()
        target_mtime = target.stat().st_mtime_ns
    else:
        subprocess.run([str(helper), fixture, str(project)], env=env, check=True)
    original = project.read_bytes()
    original_mtime = project.stat().st_mtime_ns
    if project_tray:
        study = config / 'state' / 'dome-sculpt' / 'Earlier study.dsculpt'
        study.parent.mkdir(parents=True, exist_ok=True)
        study.write_bytes(original)
    if (sculpt_tools or brush_sliders or paint_tools or topology_tools or uv_tools or texture_set_tray or
        history_branches or history_selection or layer_nodes or layer_opacity or shape_nodes or shape_weight or joint_nodes or material_nodes or bake_tray or skin_tray or skin_cleanup or
        rig_fit_tray or files_tray or files_import_handoff or avatar_tray or creator_tray or add_sculpt or node_actions or node_ungroup or node_names or
        node_selection or node_batch_actions or selection_drawer or remesh_tray or cut_tray or detail_tray):
        source = json.loads(subprocess.check_output([str(helper), '--inspect', str(project)], env=env))
    frame_limit = 0 if (retopo_tools or remesh_tray or cut_tray or detail_tray or material_membership or
                        material_grid or shape_weight or node_actions or node_ungroup or files_import_handoff or sculpt_tools or paint_layer_handoff or uv_handoff or uv_remount or bake_tray or
                        skin_tray or skin_cleanup or rig_fit_tray) else frames
    cancel_frame = 40 if rig_fit_tray or node_names else 37 if creator_tray or files_import_handoff else 30 if add_sculpt else 34 if skin_cleanup else 27 if node_ungroup else 23 if selection_inspect else None
    if cancel_frame:
        cancelled = output / 'cancelled.dsculpt'
        with (output / 'cancelled.log').open('w') as stream:
            subprocess.run([str(app), '--xr', '--open', str(project), '--frames', str(cancel_frame), '--save', str(cancelled)],
                           env=env, stdout=stream, stderr=subprocess.STDOUT, timeout=100, check=True)
        assert cancelled.read_bytes() == original, 'An unconfirmed command must leave the complete project exact'
    with application_log.open('w') as stream:
        subprocess.run([str(app), '--xr', '--open', str(project), '--frames', str(frame_limit), '--save', str(destination)],
                       env=env, stdout=stream, stderr=subprocess.STDOUT, timeout=100, check=True)
    if not (recovery_tray or project_tray or project_save_as):
        assert project.stat().st_mtime_ns > original_mtime, 'Save tile must write the original project path'
        if not paint_tools:
            assert project.read_bytes() == destination.read_bytes(), 'Tray Save and shutdown Save must agree'
    if recovery_tray:
        copies = list(recovery_state.glob('Recovery-*.dsculpt'))
        assert len(copies) == 1, 'Restored project must receive a new file from the Save tile'
        assert project.stat().st_mtime_ns == original_mtime and project.read_bytes() == original
        assert destination.read_bytes() == copies[0].read_bytes() == trusted, 'The reviewed checkpoint must restore exactly'
        reopened = output / 'reopened.dsculpt'
        reopened_report = output / 'reopen-runtime.json'
        with (output / 'reopen.log').open('w') as stream:
            subprocess.run([str(app), '--xr', '--open', str(destination), '--frames', '6', '--save', str(reopened)],
                           env={**env, 'DOME_XR_FIXTURE_REPORT': str(reopened_report)},
                           stdout=stream, stderr=subprocess.STDOUT, timeout=60, check=True)
        reopened_state = json.loads(reopened_report.read_text())
        assert hardware_renderer(reopened_state) and reopened_state['stereo_submissions'] >= 4
        assert reopened.read_bytes() == trusted, 'XR cold Open preserves the restored checkpoint bytes'
    elif project_tray:
        assert project.stat().st_mtime_ns == original_mtime and project.read_bytes() == original, (
            'Opening the target from History must leave the starting project untouched')
        assert target.stat().st_mtime_ns > target_mtime, 'Save must use the opened project path'
        assert target.read_bytes() == trusted, 'The chosen project must reopen exactly'
        copies = list((config / 'state' / 'dome-sculpt').glob('Recovery-*.dsculpt'))
        assert len(copies) == 1 and destination.read_bytes() == copies[0].read_bytes(), (
            'Save after reopening must update the adopted recovery archive')
        assert study.read_bytes() == original, 'The earlier project must stay untouched'
        reopened = output / 'reopened.dsculpt'
        reopened_report = output / 'reopen-runtime.json'
        with (output / 'reopen.log').open('w') as stream:
            subprocess.run([str(app), '--xr', '--open', str(destination), '--frames', '6', '--save', str(reopened)],
                           env={**env, 'DOME_XR_FIXTURE_REPORT': str(reopened_report)},
                           stdout=stream, stderr=subprocess.STDOUT, timeout=60, check=True)
        reopened_state = json.loads(reopened_report.read_text())
        assert hardware_renderer(reopened_state) and reopened_state['stereo_submissions'] >= 4
        assert reopened.read_bytes() == destination.read_bytes(), 'XR cold Open preserves the final reopened project'
        created = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        objects = created['objects']
        assert len(objects) == 2 and objects[0]['volume']['samples']
        assert objects[1]['name'] == 'Empty sculpt' and not objects[1]['volume']['samples']
        assert objects[0]['id'] == created['active'], 'Selection must hand the sphere to Nodes and History'
        assert abs(objects[0]['translation'][0] - .15) < 1e-6, 'Open must load the resaved sphere and allow a third move'
        assert abs(objects[1]['translation'][0] - .6) < 1e-6, 'The other node must stay in place'
    elif project_save_as:
        assert project.stat().st_mtime_ns == original_mtime and project.read_bytes() == original
        named = project.parent / 'Projects' / 'éaa.dsculpt'
        assert named.read_bytes() == destination.read_bytes() == original, 'The confirmed Unicode project keeps the native scene'
    elif nodes:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        assert saved['version'] == 55 and len(saved['node_layout']) == 1, saved.get('node_layout')
        is_group, key, position = saved['node_layout'][0]
        assert not is_group and abs(position[0] - .9058) < .02 and abs(position[1] - .55) < .02, position
        body = next(obj for obj in saved['payload']['objects'] if obj['id'] == key)
        assert body['name'] == 'Body' and body['group'] == 2, (body['name'], body['group'])
        assert abs(body['translation'][0] - (-.16 - .17 + .05)) < 1e-6, body['translation']
        expected = (0., 0., math.sin(math.pi / 24), math.cos(math.pi / 24))
        assert all(abs(q - ref) < 1e-6 for q, ref in zip(body['rotation'], expected, strict=True)), body['rotation']
        assert abs(body['scale'] - 1.1) < 1e-6, body['scale']
        assert [(g['id'], g['parent']) for g in saved['payload']['groups']] == [(1, 0), (2, 1), (3, 0)]
    elif node_values:
        def inspect(path):
            doc = json.loads(subprocess.check_output([str(helper), '--inspect', str(path)], env=env))
            return doc.get('payload', doc)

        initial = config / 'before.dsculpt'
        initial.write_bytes(original)
        before, after = (inspect(p) for p in (initial, destination))
        value = after['objects'][0]['translation'][0]
        assert abs(value - (-.1374)) < 1e-8, value
        before['objects'][0]['translation'][0] = value
        assert before == after, 'The edit changes exactly one local coordinate in the affine project'
        reopened = output / 'reopened.dsculpt'
        reopened_report = output / 'reopen-runtime.json'
        with (output / 'reopen.log').open('w') as stream:
            subprocess.run([str(app), '--xr', '--open', str(destination), '--frames', '6', '--save', str(reopened)],
                           env={**env, 'DOME_XR_FIXTURE_REPORT': str(reopened_report)},
                           stdout=stream, stderr=subprocess.STDOUT, timeout=60, check=True)
        reopened_state = json.loads(reopened_report.read_text())
        assert hardware_renderer(reopened_state) and reopened_state['stereo_submissions'] >= 4
        assert reopened.read_bytes() == destination.read_bytes(), 'XR reopen preserves the accepted affine edit'
    elif node_navigation:
        def inspect(path):
            return json.loads(subprocess.check_output([str(helper), '--inspect', str(path)], env=env))

        original_scene = config / 'before.dsculpt'
        original_scene.write_bytes(original)
        before, after = (inspect(p) for p in (original_scene, destination))
        groups = {group['id']: group for group in before['groups']}
        a, b = before['objects'][0], after['objects'][0]
        old_parent, new_parent = groups[a['group']], groups[b['group']]
        assert old_parent['name'] == 'Body parts' and new_parent['name'] == 'Delivery group'
        assert a['painted'] == b['painted'] and a['rotation'] == b['rotation']
        for u, v, s, t in zip(a['translation'], b['translation'], old_parent['translation'],
                              new_parent['translation'], strict=True):
            assert abs((u * old_parent['scale'] + s) - (v * new_parent['scale'] + t)) < 1e-6
        assert abs(b['scale'] * new_parent['scale'] - a['scale'] * old_parent['scale']) < 1e-6
        assert after['groups'] == before['groups'] and after['objects'][1:] == before['objects'][1:]
        reopened = output / 'reopened.dsculpt'
        reopened_report = output / 'reopen-runtime.json'
        with (output / 'reopen.log').open('w') as stream:
            subprocess.run([str(app), '--xr', '--open', str(destination), '--frames', '6', '--save', str(reopened)],
                           env={**env, 'DOME_XR_FIXTURE_REPORT': str(reopened_report)},
                           stdout=stream, stderr=subprocess.STDOUT, timeout=60, check=True)
        reopened_state = json.loads(reopened_report.read_text())
        assert hardware_renderer(reopened_state) and reopened_state['stereo_submissions'] >= 4
        assert reopened.read_bytes() == destination.read_bytes(), 'XR reopen preserves the accepted hierarchy'
    elif node_drags:
        inspect = lambda p: json.loads(subprocess.check_output([str(helper), '--inspect', str(p)], env=env))
        original_scene = config / 'before.dsculpt'
        original_scene.write_bytes(original)
        before, after = (inspect(p)['objects'][0] for p in (original_scene, destination))
        c, s = math.cos(math.pi / 6), math.sin(math.pi / 6)
        world_delta = (.10, .03, .02)
        local_delta = ((c * world_delta[0] + s * world_delta[1]) / 1.1,
                       (-s * world_delta[0] + c * world_delta[1]) / 1.1,
                       world_delta[2] / 1.1)
        assert all(abs(n - (b + d)) < 1e-6 for n, b, d in
                   zip(after['translation'], before['translation'], local_delta, strict=True))
        half = math.sin(math.pi / 8)
        expected = (s * half, c * half, 0, math.cos(math.pi / 8))
        assert all(abs(q - ref) < 1e-6 for q, ref in zip(after['rotation'], expected, strict=True))
        assert abs(after['scale'] - 1.4) < 1e-6 and after['painted'] == before['painted']
    elif avatar_tray:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document) for document in (source, saved))
        assert after == before
        assert len(saved['view_edits']) == 1
        settings = saved['view_edits'][0]['settings']
        assert any(row['node'] == 1 and row['type'] == 'firstPersonOnly'
                   for row in settings['firstPerson']['meshAnnotations'])
        assert not project.with_suffix('.vrm').exists()
        vrm = (project.parent / 'a.vrm').read_bytes()
        assert struct.unpack_from('<4sII', vrm) == (b'glTF', 2, len(vrm))
        json_size, chunk_type = struct.unpack_from('<I4s', vrm, 12)
        document = json.loads(vrm[20:20 + json_size])
        assert chunk_type == b'JSON'
        annotations = document['extensions']['VRMC_vrm']['firstPerson']['meshAnnotations']
        assert sum(entry['type'] == 'firstPersonOnly' for entry in annotations) == 1
        assert all('mesh' in document['nodes'][entry['node']] for entry in annotations)
        (output / 'exported.vrm').write_bytes(vrm)
        reopened = output / 'reopened.dsculpt'
        reopened_report = output / 'reopen-runtime.json'
        with (output / 'reopen.log').open('w') as stream:
            subprocess.run([str(app), '--xr', '--open', str(destination), '--frames', '6', '--save', str(reopened)],
                           env={**env, 'DOME_XR_FIXTURE_REPORT': str(reopened_report)},
                           stdout=stream, stderr=subprocess.STDOUT, timeout=60, check=True)
        reopened_state = json.loads(reopened_report.read_text())
        assert hardware_renderer(reopened_state) and reopened_state['stereo_submissions'] >= 4
        assert reopened.read_bytes() == destination.read_bytes(), 'XR cold Open must retain the exact edited avatar'
    elif expression_tray:
        expected = config / 'expected-expression.dsculpt'
        subprocess.run([str(helper), '--expression-tray-expected', sys.argv[6], str(expected)], env=env, check=True)
        assert expected.read_bytes() != original
        assert destination.read_bytes() == expected.read_bytes(), 'Redo and Save must preserve the exact native VRM pose'
        reopened = output / 'reopened.dsculpt'
        reopened_report = output / 'reopen-runtime.json'
        with (output / 'reopen.log').open('w') as stream:
            subprocess.run([str(app), '--xr', '--open', str(destination), '--frames', '6', '--save', str(reopened)],
                           env={**env, 'DOME_XR_FIXTURE_REPORT': str(reopened_report)},
                           stdout=stream, stderr=subprocess.STDOUT, timeout=60, check=True)
        reopened_state = json.loads(reopened_report.read_text())
        assert hardware_renderer(reopened_state) and reopened_state['stereo_submissions'] >= 4
        assert reopened.read_bytes() == destination.read_bytes(), 'XR cold Open must retain the exact static expression pose'
    elif node_actions:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document) for document in (source, saved))
        assert after['objects'][0]['name'] == 'xr'
        before['objects'][0]['name'] = 'xr'
        assert after == before, 'Undo must restore the exact renamed object, paint and grouping'
    elif node_ungroup:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document['payload'] for document in (source, saved))
        parent, removed, child = before['groups']
        assert len(after['groups']) == 2, 'Ungroup must remove exactly one group'

        def reparent(item, parent_key):
            return dict(item, **{parent_key: parent['id']}, translation=[
                a + b for a, b in zip(item['translation'], removed['translation'], strict=True)])

        for expected, actual in ((reparent(child, 'parent'), after['groups'][1]),
                                 (reparent(before['objects'][1], 'group'), after['objects'][1])):
            assert all(abs(a - b) < 1e-6 for a, b in zip(expected['translation'], actual['translation'], strict=True))
            assert dict(expected, translation=actual['translation']) == actual
        assert after['groups'][0] == parent and after['active'] == before['active']
        assert after['objects'][0] == before['objects'][0] and after['objects'][2:] == before['objects'][2:]
        assert source['node_layout'] == saved['node_layout'], 'Existing cards keep their layout'
    elif node_batch_actions or history_selection:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document) for document in (source, saved))
        assert after['groups'] == before['groups']
        assert after['objects'][:4] == before['objects'], 'Original objects must keep their paint, pose and flags'
        assert len(after['objects']) == 6 and after['active'] == after['objects'][-1]['id']
        for original_obj, copy in zip(before['objects'][:2], after['objects'][4:], strict=True):
            expected = dict(original_obj, id=copy['id'], name=original_obj['name'] + ' copy', locked=True)
            assert {key: value for key, value in copy.items() if key != 'translation'} == {
                key: value for key, value in expected.items() if key != 'translation'}
            x, y, z = original_obj['translation']
            assert all(abs(a - b) < 1e-5 for a, b in zip(copy['translation'], (x + .6, y, z), strict=True))
        if history_selection:
            reopened = output / 'reopened.dsculpt'
            reopened_report = output / 'reopen-runtime.json'
            with (output / 'reopen.log').open('w') as stream:
                subprocess.run([str(app), '--xr', '--open', str(destination), '--frames', '6', '--save', str(reopened)],
                               env={**env, 'DOME_XR_FIXTURE_REPORT': str(reopened_report)},
                               stdout=stream, stderr=subprocess.STDOUT, timeout=60, check=True)
            reopened_state = json.loads(reopened_report.read_text())
            assert hardware_renderer(reopened_state) and reopened_state['stereo_submissions'] >= 4
            assert reopened.read_bytes() == destination.read_bytes(), 'XR cold Open preserves the accepted History state'
    elif selection_inspect:
        assert destination.read_bytes() == original, 'Inspect and reveal must preserve the authored project exactly'
        reopened = output / 'reopened.dsculpt'
        reopened_report = output / 'reopen-runtime.json'
        with (output / 'reopen.log').open('w') as stream:
            subprocess.run([str(app), '--xr', '--open', str(destination), '--frames', '6', '--save', str(reopened)],
                           env={**env, 'DOME_XR_FIXTURE_REPORT': str(reopened_report)},
                           stdout=stream, stderr=subprocess.STDOUT, timeout=60, check=True)
        reopened_state = json.loads(reopened_report.read_text())
        assert hardware_renderer(reopened_state) and reopened_state['stereo_submissions'] >= 4
        assert reopened.read_bytes() == original, 'XR cold Open preserves the inspected project'
    elif selection_drawer:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document) for document in (source, saved))
        assert after['objects'][2:] == before['objects'][2:], 'Hidden and locked reference objects stay unchanged'
        assert after['groups'][:-1] == before['groups']
        group = after['groups'][-1]
        assert group['name'] == 'Group 9' and group['parent'] == 0
        assert after['active'] == after['objects'][1]['id']
        prior_groups = {entry['id']: entry for entry in before['groups']}
        for original_obj, grouped in zip(before['objects'][:2], after['objects'][:2], strict=True):
            expected = dict(original_obj, translation=grouped['translation'], group=group['id'])
            assert grouped == expected
            old_world = tuple(a + b for a, b in zip(original_obj['translation'],
                                                  prior_groups[original_obj['group']]['translation'], strict=True))
            if original_obj['id'] == after['active']:
                old_world = (old_world[0] + .05, old_world[1], old_world[2])
            new_world = tuple(a + b for a, b in zip(grouped['translation'], group['translation'], strict=True))
            assert all(abs(a - b) < 1e-5 for a, b in zip(old_world, new_world, strict=True)), (
                'Only the isolated panel should move before grouping', grouped['name'], old_world, new_world)
    elif node_selection:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document) for document in (source, saved))
        assert after['active'] == after['objects'][0]['id'], 'Make active must save Panel A as the active object'
        assert after['objects'][2:] == before['objects'][2:], 'Unselected objects must remain unchanged'
        assert after['groups'][:-1] == before['groups'] and after['groups'][-1]['name'] == 'Group 9'
        parents = {group['id']: group for group in before['groups']}
        destination_group = parents[2]
        assert destination_group['name'] == 'Destination'
        old_positions = [
            [a + b for a, b in zip(obj['translation'], parents[obj['group']]['translation'], strict=True)]
            for obj in before['objects'][:2]
        ]
        center = [(a + b) * .5 for a, b in zip(*old_positions, strict=True)]
        angle = math.pi / 12
        expected_turn = (0, 0, math.sin(angle / 2), math.cos(angle / 2))
        for old_pos, old, obj in zip(old_positions, before['objects'][:2], after['objects'][:2], strict=True):
            assert obj['group'] == destination_group['id'] and obj['painted'] == old['painted']
            assert abs(obj['scale'] - 1.1) < 1e-5
            assert all(abs(a - b) < 1e-5 for a, b in zip(obj['rotation'], expected_turn, strict=True))
            x, y, z = ((p - c) * 1.1 for p, c in zip(old_pos, center, strict=True))
            expected = (center[0] + .05 + math.cos(angle) * x - math.sin(angle) * y,
                        center[1] + math.sin(angle) * x + math.cos(angle) * y, center[2] + z)
            actual = (a + b for a, b in zip(obj['translation'], destination_group['translation'], strict=True))
            assert all(abs(a - b) < 1e-5 for a, b in zip(actual, expected, strict=True))
    elif node_names:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document) for document in (source, saved))
        a = next(field for field in before['objects'][0]['texture_sets']['additional'] if field['id'] == 7)
        b = next(field for field in after['objects'][0]['texture_sets']['additional'] if field['id'] == 7)
        assert b['name'] == 'xr'
        assert b['painted']['payload']['layers'][1]['name'] == 'ink'
        a['name'] = 'xr'
        a['painted']['payload']['layers'][1]['name'] = 'ink'
        assert after == before, 'Only the chosen material field label and its painted layer name may change'
        reopened = output / 'reopened.dsculpt'
        reopened_report = output / 'reopen-runtime.json'
        with (output / 'reopen.log').open('w') as stream:
            subprocess.run([str(app), '--xr', '--open', str(destination), '--frames', '6', '--save', str(reopened)],
                           env={**env, 'DOME_XR_FIXTURE_REPORT': str(reopened_report)},
                           stdout=stream, stderr=subprocess.STDOUT, timeout=60, check=True)
        reopened_state = json.loads(reopened_report.read_text())
        assert hardware_renderer(reopened_state) and reopened_state['stereo_submissions'] >= 4
        assert reopened.read_bytes() == destination.read_bytes(), 'XR cold Open preserves the renamed fields'
    elif add_sculpt:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document) for document in (source, saved))
        assert after['objects'][:-1] == before['objects'] and after['groups'] == before['groups']
        starter = after['objects'][-1]
        parent = next(group for group in after['groups'] if group['name'] == 'Body parts')
        anchor = next(obj for obj in before['objects'] if obj['id'] == before['active'])
        assert starter['id'] == after['active'] and starter['group'] == anchor['group'] == parent['id']
        assert starter['name'] == 'Empty sculpt' and not starter['volume']['samples']
        assert abs(starter['translation'][0] - anchor['translation'][0] - .6 / parent['scale']) < 1e-5
    elif creator_tray:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document) for document in (source, saved))
        group, = after['groups']
        draft = group['humanoid']
        assert draft['baseline'] == 'vroid-beta-male' and abs(draft['height'] - 1.7) < 1e-5, draft
        assert abs(draft['anime'] - .25) < 1e-5 and abs(draft['eye_size'] - .2) < 1e-5, draft
        assert after['objects'][0]['painted'] == before['objects'][0]['painted']
        parts = [obj for obj in after['objects'] if obj['group'] == group['id']]
        assert len(parts) > 2 and any(obj['deformation'] and obj['deformation']['skin'] for obj in parts)
    elif files_import_handoff:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document) for document in (source, saved))
        model = after['objects'][-1]
        def represented_fields(objects):
            return [{key: value for key, value in obj.items() if value is not None} for obj in objects]

        assert represented_fields(after['objects'][:-1]) == represented_fields(before['objects']), (
            'The import must preserve the existing objects and paint')
        assert model['id'] == after['active'] and model['name'].startswith('Target triangle')
        mesh = model['painted']['mesh']
        assert struct.unpack('<3I', bytes(mesh['indices']['bytes'])) == (0, 1, 2)
        vertices = struct.unpack('<9f', bytes(mesh['positions']['bytes']))
        assert all(abs(a - b) < 1e-6 for a, b in zip(vertices, (0, 0, 0, .3, 0, 0, 0, .4, 0), strict=True))
    elif files_tray:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document)['objects'] for document in (source, saved))
        assert len(after) == len(before) + 1 and after[0]['painted'] == before[0]['painted']
        assert after[1]['name'].startswith('Target triangle')
        mesh = after[1]['painted']['mesh']
        assert struct.unpack('<3I', bytes(mesh['indices']['bytes'])) == (0, 1, 2)
        vertices = struct.unpack('<9f', bytes(mesh['positions']['bytes']))
        assert all(abs(a - b) < 1e-6 for a, b in zip(vertices, (0, 0, 0, .3, 0, 0, 0, .4, 0), strict=True))
        assert not project.with_suffix('.glb').exists()
        glb = (project.parent / 'Models' / 'é.glb').read_bytes()
        assert struct.unpack_from('<4sII', glb) == (b'glTF', 2, len(glb))
        json_size, chunk_type = struct.unpack_from('<I4s', glb, 12)
        document = json.loads(glb[20:20 + json_size])
        assert chunk_type == b'JSON' and len(document['meshes']) == 2
        assert any(document['accessors'][mesh['primitives'][0]['indices']]['count'] == 3 for mesh in document['meshes'])
        (output / 'exported.glb').write_bytes(glb)
        reopened = output / 'reopened.dsculpt'
        reopened_report = output / 'reopen-runtime.json'
        with (output / 'reopen.log').open('w') as stream:
            subprocess.run([str(app), '--xr', '--open', str(destination), '--frames', '6', '--save', str(reopened)],
                           env={**env, 'DOME_XR_FIXTURE_REPORT': str(reopened_report)},
                           stdout=stream, stderr=subprocess.STDOUT, timeout=60, check=True)
        reopened_state = json.loads(reopened_report.read_text())
        assert hardware_renderer(reopened_state) and reopened_state['stereo_submissions'] >= 4
        assert reopened.read_bytes() == destination.read_bytes(), 'XR cold Open preserves the project after export'
    elif rig_fit_tray:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        assert not source['fitted'] and saved['fitted'] and saved['bound']
        before, after = (document['scene']['objects'][0] for document in (source, saved))
        a, b = before['deformation'], after['deformation']
        assert a['morphs'] == b['morphs'] and a['morph_weights'] == b['morph_weights']
        points = b['landmarks']['points']
        assert all(abs(actual - wanted) < 1e-5 for actual, wanted in zip(points['hips'], (.01, 1, 0), strict=True))
        assert all(points[name] == point for name, point in a['landmarks']['points'].items() if name != 'hips')
        after['deformation'] = a
        assert before == after, 'Fitting may only change the recipient deformation'
    elif skin_cleanup:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document) for document in (source, saved))
        old = before['objects'][0]['deformation']['skin']['vertices']
        cleaned = after['objects'][0]['deformation']['skin']['vertices']
        for original_row, clean_row in zip(old, cleaned, strict=True):
            assert [joint for joint, _ in clean_row] == [0, 1, 2, 3]
            assert clean_row[0] == original_row[0], 'Cleanup must keep the locked root weight exactly'
            retained = original_row[1:-1]
            remainder = 1 - original_row[0][1]
            mass = sum(weight for _, weight in retained)
            assert all(abs(output - original * remainder / mass) < 1e-7
                       for (_, output), (_, original) in zip(clean_row[1:], retained, strict=True))
        before['objects'][0]['deformation']['skin']['vertices'] = cleaned
        assert after == before, 'Cleanup may change only the active mesh weights'
    elif skin_tray:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document)['objects'] for document in (source, saved))
        assert before[0]['deformation'] is None
        receiver, donor = after[0]['deformation'], before[7]['deformation']
        assert before[7]['name'] == 'Transfer rig' and not before[7]['visible']
        assert receiver['skeleton'] == donor['skeleton']
        assert all(dict(row) == {0: .25, 1: .75} for row in receiver['skin']['vertices'])
        assert after[0]['painted'] == before[0]['painted']
        assert [{k: v for k, v in obj.items() if v is not None} for obj in after[1:]] == [
            {k: v for k, v in obj.items() if v is not None} for obj in before[1:]]
    elif bake_tray:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document)['objects'] for document in (source, saved))
        # A first recipe upgrades the project schema and adds empty archive references.
        empty_references = {'bake_recipe', 'material_bindings', 'polygon', 'retopology', 'shape_source'}
        def compact(obj):
            return {key: value for key, value in obj.items() if key not in empty_references or value is not None}
        assert [compact(obj) for obj in after[1:]] == [compact(obj) for obj in before[1:]]
        assert after[0]['painted']['layers'] == before[0]['painted']['layers']
        assert after[0]['painted']['mesh'] == before[0]['painted']['mesh']
        recipe = after[0]['bake_recipe']
        assert recipe['source']['object'] == before[7]['id'] and recipe['source']['name'] == 'Green source'
        assert recipe['cage']['object'] == before[8]['id'] and recipe['cage']['name'] == 'Raised cage'
        assert recipe['settings']['ao_samples'] == 16
        maps = after[0]['painted']['baked']
        covered = maps['coverage']['bytes']
        color = maps['color']['bytes']
        assert sum(v != 0 for v in covered) > 8000
        assert all(color[4*i+1] > 2*max(color[4*i], color[4*i+2]) for i, v in enumerate(covered) if v)
        assert len(maps['normal']['bytes']) == len(maps['orm']['bytes']) == len(color) == 128*128*4
    elif material_membership:
        oracle = config / 'assigned.dsculpt'
        subprocess.run([str(helper), '--material-membership-oracle', str(oracle)], env=env, check=True)
        expected, saved = (json.loads(subprocess.check_output([str(helper), '--inspect', str(path)], env=env))
                           for path in (oracle, destination))
        assert saved == expected, 'The saved project must match the native face assignment and preserve editable paint'
        reopened = output / 'reopened.dsculpt'
        reopened_report = output / 'reopen-runtime.json'
        with (output / 'reopen.log').open('w') as stream:
            subprocess.run([str(app), '--xr', '--open', str(destination), '--frames', '6', '--save', str(reopened)],
                           env={**env, 'DOME_XR_FIXTURE_REPORT': str(reopened_report),
                                'DOME_XR_FIXTURE_ORDERED_PROJECT': str(destination)},
                           stdout=stream, stderr=subprocess.STDOUT, timeout=60, check=True)
        reopened_state = json.loads(reopened_report.read_text())
        assert hardware_renderer(reopened_state) and reopened_state['stereo_submissions'] >= 4
        assert reopened.read_bytes() == destination.read_bytes(), 'XR reopen must retain the exact face assignment'
    elif material_grid:
        oracle = config / 'resized.dsculpt'
        subprocess.run([str(helper), '--material-grid-oracle', str(oracle)], env=env, check=True)
        assert destination.read_bytes() == oracle.read_bytes(), (
            'The saved grid must match the native resize and preserve the other material fields')
        reopened = output / 'reopened.dsculpt'
        reopened_report = output / 'reopen-runtime.json'
        with (output / 'reopen.log').open('w') as stream:
            subprocess.run([str(app), '--xr', '--open', str(destination), '--frames', '6', '--save', str(reopened)],
                           env={**env, 'DOME_XR_FIXTURE_REPORT': str(reopened_report)},
                           stdout=stream, stderr=subprocess.STDOUT, timeout=60, check=True)
        reopened_state = json.loads(reopened_report.read_text())
        assert hardware_renderer(reopened_state) and reopened_state['stereo_submissions'] >= 4
        assert reopened.read_bytes() == destination.read_bytes(), 'XR reopen must retain the exact resized field'
    elif material_nodes:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document)['objects'] for document in (source, saved))
        initial, edited = before[0]['texture_sets'], after[0]['texture_sets']
        fields = [next(field for field in sets['additional'] if field['id'] == 7) for sets in (initial, edited)]
        roughness = fields[1]['material']['roughness']
        assert abs(roughness - .75) < 1e-5 and abs(fields[0]['material']['roughness'] - .4) < 1e-5
        fields[0]['material']['roughness'] = roughness
        initial['active'] = 7
        assert after == before, 'Only the chosen set and its roughness may change'
    elif retopo_tools:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document) for document in (source, saved))
        original_object, = before['objects']
        guide, patch = after['objects']
        assert {k: v for k, v in guide.items() if v is not None} == {
            k: v for k, v in dict(original_object, visible=False).items() if v is not None}
        assert patch['name'] == original_object['name'] + ' retopo' and after['active'] == patch['id']
        assert patch['retopology']['source'] == guide['id']
        topology = json.loads(patch['retopology']['topology'])
        assert len(topology['vertices']) == 3 and len(topology['faces']) == 1, topology
        assert set(topology['faces'][0][1]) == {vertex[0] for vertex in topology['vertices']}
        expected = ((-.053, -.058, 0), (.054, -.055, 0), (0, .061, 0))
        for (_, projected, *_), position in zip(topology['vertices'], expected, strict=True):
            assert math.dist(projected, position) < 1e-6, (projected, position)
    elif joint_nodes:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document)['objects'] for document in (source, saved))
        assert after[1:] == before[1:]
        assert after[0]['painted'] == before[0]['painted'] and after[0]['material'] == before[0]['material']
        a, b = (objs[0]['deformation'] for objs in (before, after))
        assert a['skeleton'] == b['skeleton']
        if joint_pose_apply:
            original_pose = a['pose'] or [
                {key: bone[key] for key in ('rotation', 'translation', 'scale')} for bone in a['skeleton']['bones']
            ]
            assert original_pose[:7] == b['pose'][:7] and original_pose[8:] == b['pose'][8:]
            assert b['pose'][7]['translation'] == original_pose[7]['translation']
            assert b['pose'][7]['scale'] == original_pose[7]['scale']
            assert math.dist(b['pose'][7]['rotation'], (math.sqrt(.5), math.sqrt(.5), 0, 0)) < 1e-5, (
                'Apply, History Redo, and Save must retain the authored Wrist turn')
        else:
            assert a['pose'] == b['pose'], 'Neither release away from Apply nor tracking loss may apply the staged joint pose'
        v0, v1 = (skin['skin']['vertices'] for skin in (a, b))
        actual = dict(v1[0])
        assert actual[7] > dict(v0[0])[7] and abs(sum(actual.values()) - 1) < 1e-6
        assert set(actual) == {0, 7} and v1[1:] == v0[1:]
        if not joint_pose_apply:
            a['skin']['vertices'] = v1
            assert after == before, 'Handoff and Save must change only the painted weights'
        reopened = output / 'reopened.dsculpt'
        reopened_report = output / 'reopen-runtime.json'
        with (output / 'reopen.log').open('w') as stream:
            subprocess.run([str(app), '--xr', '--open', str(destination), '--frames', '6', '--save', str(reopened)],
                           env={**env, 'DOME_XR_FIXTURE_REPORT': str(reopened_report),
                                'DOME_XR_FIXTURE_ORDERED_PROJECT': str(destination)},
                           stdout=stream, stderr=subprocess.STDOUT, timeout=60, check=True)
        reopened_state = json.loads(reopened_report.read_text())
        assert hardware_renderer(reopened_state) and reopened_state['stereo_submissions'] >= 4
        assert reopened.read_bytes() == destination.read_bytes(), 'XR reopen must retain the exact rigged project'
    elif shape_weight:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (project.get('payload', project) for project in (source, saved))
        weight = after['objects'][0]['deformation']['morph_weights'][7]
        assert abs(weight - .5) < 1e-5, weight
        before['objects'][0]['deformation']['morph_weights'][7] = weight
        assert saved == source, 'Redo and Save must change only the selected shape weight'
    elif shape_nodes:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document)['objects'] for document in (source, saved))
        # Native shape sculpting admits a provenance archive, which adds nullable
        # references to otherwise unchanged objects in the scene codec.
        for original_object, saved_object in zip(before[1:], after[1:], strict=True):
            assert {k: v for k, v in original_object.items() if v is not None} == {
                k: v for k, v in saved_object.items() if v is not None}
        assert after[0].get('shape_source') is not None
        assert after[0]['painted'] == before[0]['painted'] and after[0]['material'] == before[0]['material']
        initial, edited = (objs[0]['deformation'] for objs in (before, after))
        assert initial['morph_weights'] + [0.] == edited['morph_weights']
        a, b = (deformation['morphs']['targets'] for deformation in (initial, edited))
        assert len(a) == 9 and len(b) == 10 and a[:7] == b[:7] and a[8:] == b[8:9]
        assert a[7]['name'] == b[7]['name'] == 'Key 8' and b[7]['delta'][0][2] > a[7]['delta'][0][2] + .001
        assert b[9]['delta'] == b[7]['delta'], 'Redo must restore the duplicate of the edited key'
        reopened = output / 'reopened.dsculpt'
        reopened_report = output / 'reopen-runtime.json'
        with (output / 'reopen.log').open('w') as stream:
            subprocess.run([str(app), '--xr', '--open', str(destination), '--frames', '6', '--save', str(reopened)],
                           env={**env, 'DOME_XR_FIXTURE_REPORT': str(reopened_report),
                                'DOME_XR_FIXTURE_ORDERED_PROJECT': str(destination)},
                           stdout=stream, stderr=subprocess.STDOUT, timeout=60, check=True)
        reopened_state = json.loads(reopened_report.read_text())
        assert hardware_renderer(reopened_state) and reopened_state['stereo_submissions'] >= 4
        assert reopened.read_bytes() == destination.read_bytes(), 'XR reopen must retain the exact edited shape keys'
    elif layer_nodes or layer_opacity:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document)['objects'] for document in (source, saved))
        expected_sculpt = before[1]
        layer = expected_sculpt['volume']['sculpt_layers'][7]
        assert layer['name'] == 'Sculpt 8' and not layer['locked']
        volume = expected_sculpt['volume']
        assert layer['visible'] and layer['delta']
        if layer_opacity:
            layer['opacity'] = 0
        else:
            layer.update(locked=True, visible=False)
        volume['active_sculpt_layer'] = layer['id']
        def binary32(value):
            return struct.unpack('=f', struct.pack('=f', value))[0]
        band = binary32(volume['voxel_size'] * 4)
        volume['samples'] = [[x, y, z, max(-band, binary32(band + delta))]
                             for x, y, z, delta in volume['sculpt_layers'][0]['delta']
                             if binary32(band + delta) < band]
        assert after[1] == expected_sculpt and after[2:] == before[2:]
        expected_material = before[0]
        if layer_nodes:
            sets = expected_material['texture_sets']
            field = next(field for field in sets['additional'] if field['id'] == sets['active'])['painted']['payload']
            highlights = next(layer for layer in field['layers'] if layer['name'] == 'Highlights')
            field['layers'].remove(highlights)
            field['active'] = field['layers'][-1]['id']
        assert after[0] == expected_material
    elif history_branches:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document)['objects'][0] for document in (source, saved))
        assert after == before, 'Restoring the fork must discard the diverged Y edit and the intermediate X edit'
    elif texture_set_tray:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document)['objects'][0] for document in (source, saved))
        sets = after['texture_sets']
        assert sets['active'] == 1 and [(entry['id'], entry['name']) for entry in sets['additional']] == [(1, 'Material 1')]
        assert struct.unpack('<II', bytes(sets['slots']['bytes'])) == (1, 0), sets['slots']
        assert after['material'] == before['material']
        assert after['translation'] == before['translation'] and after['rotation'] == before['rotation']
    elif uv_tools:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        initial, edited = (document['objects'][0] for document in (source, saved))
        before_mesh, after_mesh = (obj['painted']['mesh'] for obj in (initial, edited))
        assert before_mesh['positions'] == after_mesh['positions']
        assert before_mesh['indices'] == after_mesh['indices']
        before_uv, after_uv = (
            struct.iter_unpack('<ff', bytes(mesh['uv']['bytes'])) for mesh in (before_mesh, after_mesh))
        for (u, v), (s, t) in zip(before_uv, after_uv, strict=True):
            assert abs(s - (1 - v)) < 1e-6 and abs(t - u) < 1e-6, (u, v, s, t)
        paint_before, paint_after = (obj['painted']['layers'] for obj in (initial, edited))
        assert [layer['name'] for layer in paint_before] == [layer['name'] for layer in paint_after]
        assert paint_after[1]['name'] == 'UV test ink' and paint_after[1] != paint_before[1]
        if uv_handoff or uv_remount:
            assert source['active'] == source['objects'][1]['id']
            assert saved['active'] == edited['id'] and saved['objects'][1:] == source['objects'][1:]
            reopened = output / 'reopened.dsculpt'
            reopened_report = output / 'reopen-runtime.json'
            with (output / 'reopen.log').open('w') as stream:
                subprocess.run([str(app), '--xr', '--open', str(destination), '--frames', '6', '--save', str(reopened)],
                               env={**env, 'DOME_XR_FIXTURE_REPORT': str(reopened_report)},
                               stdout=stream, stderr=subprocess.STDOUT, timeout=60, check=True)
            reopened_state = json.loads(reopened_report.read_text())
            assert hardware_renderer(reopened_state) and reopened_state['stereo_submissions'] >= 4
            assert reopened.read_bytes() == destination.read_bytes(), 'XR reopen must retain the exact transferred paint and atlas'
    elif topology_tools:
        after = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        initial = source['objects'][0]
        retained = after['objects'][0]
        if polygon_tools:
            records = after['polygon_sources']
            current = records['authorities'][retained['polygon']]
            origin = records['origins'][current['origin']]
            assert len(current['topology']['faces']) == 10
            assert records['volumes'][origin['volume']] == initial['volume']
            assert records['paints'][origin['painted']] == initial['painted']
            assert records['authorities'][origin['polygon']]['topology'] == source['polygon_sources']['authorities'][initial['polygon']]['topology']
        else:
            assert len(after['objects']) == 2
            assert not retained['visible'] and retained['id'] == initial['id']
            assert retained['painted'] == initial['painted'] and retained['volume'] == initial['volume']
            patch = after['objects'][1]['retopology']
            topology = json.loads(patch['topology'])
            assert patch['source'] == initial['id'] and len(topology['faces']) == 1
            expected = ((-.053, -.058, 0), (.054, -.055, 0), (0, .061, 0))
            for vertex, position in zip(topology['vertices'], expected, strict=True):
                assert all(abs(a - b) < 1e-6 for a, b in zip(vertex[1], position, strict=True)), vertex
    elif remesh_tray:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document) for document in (source, saved))
        assert len(after['objects']) == 3, 'The saved remesh should contain one derived mesh and both original objects'
        painted, sculpt, result = after['objects']
        # A polygon archive adds null slots to the existing objects.
        def authored(obj):
            return {key: value for key, value in obj.items() if value is not None}
        assert authored(painted) == authored(dict(before['objects'][0], visible=False))
        assert authored(sculpt) == authored(before['objects'][1])
        assert result['name'] == 'Painted reference remesh' and after['active'] == result['id']
        assert result['group'] == painted['group'] and result['translation'] == painted['translation']
        paint = result['painted'].get('payload', result['painted'])
        assert any(layer['name'] == 'Editable ink' for layer in paint['layers'])
    elif cut_tray:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document['scene'] for document in (source, saved))
        assert len(after['objects']) == 3, 'The saved cut should contain the retained source, shell and cap'
        retained, shell, cap = after['objects']
        assert retained == dict(before['objects'][0], visible=False)
        assert after['active'] == shell['id'] and shell['group'] == cap['group'] != 0
        assert after['polygon_sources']['color_bases'] == before['polygon_sources']['color_bases']
        assert saved['closed'] and abs(saved['x_min'] - .05) < 1e-5 and abs(saved['x_max'] - .2) < 1e-5
    elif detail_tray:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document) for document in (source, saved))
        initial, authored = (document['objects'][0]['volume'] for document in (before, after))
        for volume in (initial, authored):
            volume['samples'].sort()
            for layer in volume['sculpt_layers']:
                layer['delta'].sort()
        base, detail = authored['sculpt_layers']
        assert base == initial['sculpt_layers'][0] and detail['name'] == 'Panels seed 2'
        assert authored.get('sculpt_controls') == initial.get('sculpt_controls') and authored['samples'] != initial['samples']
        assert len(after['objects']) == 1 and before['active'] == after['active']
        oracle_source = config / 'detail-oracle.dsculpt'
        oracle_source.write_bytes(original)
        oracle = json.loads(subprocess.check_output([str(helper), '--detail-oracle', str(oracle_source)],
                                                    env=env, text=True).splitlines()[-1])
        assert authored == oracle, 'The saved detail must match the one-by-one grid and selected seed'
    elif brush_sliders:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        before, after = (document.get('payload', document) for document in (source, saved))
        settings = after['objects'][0]['volume']['sculpt_controls']
        assert abs(settings['mask_strength'] - .25) < 1e-5, settings
        expected = before['objects'][0]['volume']['sculpt_controls']
        expected.update(mask_edit=True, mask_strength=settings['mask_strength'])
        assert before == after, 'The sliders must preserve samples, masks and paint'
    elif paint_layer_handoff:
        initial = config / 'before.dsculpt'
        initial.write_bytes(original)
        expected = config / 'expected.dsculpt'
        subprocess.run([str(helper), '--paint-layer-handoff-oracle', str(initial), str(expected)], env=env, check=True)
        assert destination.read_bytes() == expected.read_bytes(), (
            'Add, Next, Undo and Redo must save exactly the intended paint field and selected layer')
        reopened = output / 'reopened.dsculpt'
        reopened_report = output / 'reopen-runtime.json'
        with (output / 'reopen.log').open('w') as stream:
            subprocess.run([str(app), '--xr', '--open', str(destination), '--frames', '6', '--save', str(reopened)],
                           env={**env, 'DOME_XR_FIXTURE_REPORT': str(reopened_report)},
                           stdout=stream, stderr=subprocess.STDOUT, timeout=60, check=True)
        reopened_state = json.loads(reopened_report.read_text())
        assert hardware_renderer(reopened_state) and reopened_state['stereo_submissions'] >= 4
        assert reopened.read_bytes() == destination.read_bytes(), 'XR cold Open must retain the exact paint field'
    elif sculpt_tools or paint_tools:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        initial_scene, final_scene = (document.get('payload', document) for document in (source, saved))
        clay, mesh = final_scene['objects']
        initial_clay, initial_mesh = initial_scene['objects']
        if sculpt_tools:
            settings = clay['volume']['sculpt_controls']
            assert settings['mask_edit'] and settings['mask_tool'] == 1 and settings['symmetry_axes'] == 1, settings
            mask = clay['volume']['sculpt_mask']
            assert mask['default'] == initial_clay['volume']['sculpt_mask']['default']
            changed = {(x, y, z): value for x, y, z, value in mask['values']}
            assert any(x > 0 and value < mask['default'] for (x, y, z), value in changed.items())
            assert all(changed.get((-x, y, z)) == value for (x, y, z), value in changed.items()), changed
            assert clay['volume']['samples'] == initial_clay['volume']['samples'] and mesh == initial_mesh
            reopened = output / 'reopened.dsculpt'
            reopened_report = output / 'reopen-runtime.json'
            with (output / 'reopen.log').open('w') as stream:
                subprocess.run([str(app), '--xr', '--open', str(destination), '--frames', '6', '--save', str(reopened)],
                               env={**env, 'DOME_XR_FIXTURE_REPORT': str(reopened_report)},
                               stdout=stream, stderr=subprocess.STDOUT, timeout=60, check=True)
            reopened_state = json.loads(reopened_report.read_text())
            assert hardware_renderer(reopened_state) and reopened_state['stereo_submissions'] >= 4
            assert reopened.read_bytes() == destination.read_bytes(), 'XR cold Open must retain the exact sculpt mask'
        else:
            assert clay == initial_clay
            assert len(mesh['painted']['layers']) == 2, mesh['painted'].keys()
            tray_save = json.loads(subprocess.check_output([str(helper), '--inspect', str(project)], env=env))
            tray_scene = tray_save.get('payload', tray_save)
            tray_paint = tray_scene['objects'][1]['painted']
            before, after = (layer['id'] for layer in reversed(mesh['painted']['layers']))
            assert tray_paint['active'] == before and mesh['painted']['active'] == after, (
                'The tray save keeps the overlay active. The later layer selection saves the base as active.')
            tray_paint['active'] = after
            assert tray_save == saved, 'The later layer handoff changes only the active layer in the saved project'
            assert mesh['painted']['layers'][0] == initial_mesh['painted']['layers'][0]
            tiles = [tile['data']['bytes'] for tile in mesh['painted']['layers'][1]['tiles']]
            assert any(any(tile[10::14]) for tile in tiles), 'The new layer must receive metallic coverage'
            assert all(not any(tile[channel::14]) for tile in tiles for channel in (9, 11, 12))
            assert {key: value for key, value in mesh.items() if key != 'painted'} == {
                key: value for key, value in initial_mesh.items() if key != 'painted'}
    else:
        assert destination.read_bytes() == original, 'Tray gestures must preserve the project'

state = json.loads(report.read_text())
if project_tray:
    assert state['project_recovery_saved'] and state['project_recovery_resaved']
if creator_tray:
    assert state['creator_tray_ordered_save_ready']
if add_sculpt:
    assert state['add_sculpt_ordered_save_ready']
if files_import_handoff:
    assert state['files_import_ready'] and state['files_import_ordered_save_ready']
if joint_nodes:
    assert state['weight_tray_save_ready'] and bool(state.get('joint_pose_tray_tracking_loss')) != joint_pose_apply
    if not joint_pose_apply:
        assert state['weight_tray_holder_lost'] and state['weight_tray_remounted']
if shape_nodes:
    assert state['shape_brush_tray_save_ready'] and state['shape_tray_holder_lost']
if uv_handoff or uv_remount:
    assert state['uv_original_controller_lost'] and state['uv_handoff_ready']
if uv_remount:
    assert state['uv_before_close_ready']
assert hardware_renderer(state), state.get('gl_renderer')
wait_frames = sum(state.get(key, 0) for key in (
    'retopo_tray_wait_frames', 'node_remesh_wait_frames', 'remesh_tray_wait_frames',
    'cut_tray_wait_frames', 'bake_tray_wait_frames', 'layer_detail_wait_frames', 'detail_tray_wait_frames',
    'material_membership_wait_frames', 'material_grid_wait_frames',
    'shape_weight_wait_frames', 'uv_handoff_wait_frames', 'skin_tray_wait_frames', 'rig_fit_tray_wait_frames',
    'node_edit_wait_frames', 'sculpt_mask_wait_frames', 'paint_layer_wait_frames', 'files_import_wait_frames'))
if retopo_tools:
    assert state['retopo_tray_ready'] == dict.fromkeys(('17', '34', '41', '44', '47', '50', '58'), True)
physical_frames = frames + wait_frames
assert state['frames_ended'] == physical_frames
assert state['stereo_submissions'] == physical_frames - frames // 7 - 1
assert state['acquires'] == state['image_waits'] == state['releases'] == 2 * state['stereo_submissions']
if node_remesh:
    assert state['node_remesh_result_ready'] and state['node_remesh_save_ready']
elif remesh_tray:
    assert state['remesh_tray_result_ready'] and state['remesh_tray_ordered_save_ready']
elif cut_tray:
    assert all(state[f'cut_tray_{step}_ready'] for step in ('source', 'preview', 'result', 'save'))
    if not node_cut:
        assert state['cut_tray_history_initial_ready'] and state['cut_tray_history_placed_ready']
        assert state['cut_holder_tracking_lost']
elif layer_detail:
    assert state['layer_detail_result_ready'] and state['layer_detail_save_ready'] and state['layer_detail_holder_lost']
elif detail_tray:
    assert state['detail_tray_result_ready'] and state['detail_tray_save_ready']
elif material_membership:
    assert state['material_membership_remounted']
    assert state['material_membership_result_ready'] and state['material_membership_save_ready']
elif material_grid:
    assert all(state[f'material_grid_{step}_ready'] for step in ('undo', 'redo', 'save'))
    assert state['material_grid_remounted']
elif shape_weight:
    assert all(state[f'shape_weight_{step}'] for step in ('undo_ready', 'undone', 'redo_ready', 'redone'))
elif node_actions:
    assert state.get('node_delete_review_preserved'), 'Off-target release must leave the Delete review mounted'
    assert state['node_delete_published'] and state['node_delete_remounted'] and state['node_delete_undone']
elif node_ungroup:
    assert state['node_ungroup_published'] and state['node_ungroup_remounted']
elif sculpt_tools:
    assert state.get('node_sculpt_shortcut_visible') and state.get('node_sculpt_tools_ready'), (
        'The Sculpt card shortcut must open the armed brush and its Save control')
    assert state.get('sculpt_mask_holder_lost') and state.get('sculpt_mask_tools_restored'), (
        'Fill must return to the mounted mask brush after grip tracking is interrupted')
elif paint_layer_handoff:
    assert state['paint_layer_holder_lost'] and state['paint_layer_tools_remounted'] and state['paint_layer_next_ready']
summary = next(line for line in application_log.read_text().splitlines() if line.startswith('XR frames='))
counters = {key: int(value) for key, value in re.findall(r'([a-z_]+)=(\d+)', summary)}
assert counters['render_requests'] == state['stereo_submissions'] + 1, summary
assert counters['invalid_views'] == 1 and counters['unexpected_view_count'] == 0, summary
assert 0 < counters['tracked_head'] <= counters['focused_frames'] <= physical_frames, summary
samples = {
    'nodes': (6, 13, 20, 31, 34, 38, 41, 45, 48, 55, 59, 65, 75),
    'node-drags': (6, 13, 19, 22, 30, 33, 39, 41, 51),
    'node-navigation': (6, 13, 18, 20, 24, 31, 34, 39, 44, 47, 50, 51, 54, 59, 79, 93, 106),
    'node-values': (6, 13, 18, 24, 30, 41, 45, 48, 55, 58, 62, 66, 71, 76, 82),
    'sculpt-tools': (6, 9, 11, 15, 19, 29, 36, 38, 45, 50, 55, 59, 62, 68),
    'paint-layer-handoff': (6, 11, 15, 23, 30, 36, 39, 41, 44, 48, 53),
    'brush-sliders': (6, 9, 13, 17, 20, 24, 26, 32, 36, 38, 41, 45),
    'paint-tools': (6, 9, 13, 18, 29, 30, 32, 34, 37, 40, 48, 51, 53, 57, 61, 64, 71, 73, 76, 86, 89, 97, 101, 116, 122),
    'polygon-tools': (6, 9, 13, 18, 23, 25, 29, 31, 33, 37, 39, 43, 46, 51, 55, 59, 62, 65),
    'retopo-tools': (6, 9, 13, 17, 22, 25, 29, 34, 38, 41, 44, 46, 50, 58, 61, 65, 68, 73),
    'uv-tools': (6, 9, 13, 18, 20, 41, 44, 47, 51, 54),
    'uv-handoff': (6, 9, 13, 18, 20, 37, 41, 44, 47, 51, 54),
    'uv-remount': (6, 9, 13, 18, 20, 41, 44, 47, 51, 54),
    'texture-set-tray': (6, 9, 13, 18, 20, 31, 36, 41, 46),
    'history-branches': (6, 13, 18, 20, 23, 34, 38, 40, 43, 48, 57, 60, 65),
    'history-selection': (6, 13, 22, 25, 48, 65, 67, 73, 80, 86, 96, 101, 106,
                          111, 114, 123, 128, 132, 135, 143, 148, 151, 159),
    'layer-nodes': (6, 13, 18, 20, 24, 29, 37, 41, 51, 55, 75, 81, 90, 107),
    'layer-opacity': (6, 13, 18, 24, 29, 38, 46, 58, 65, 73),
    'shape-nodes': (6, 13, 18, 20, 24, 29, 32, 41, 48, 51, 57, 64, 66, 69, 74, 92, 97, 108, 117),
    'shape-weight': (6, 13, 18, 20, 26, 34, 39, 47, 57, 62, 66, 71, 75),
    'joint-nodes': (6, 13, 18, 20, 24, 29, 32, 38, 41, 54, 66, 74, 85, 88, 95, 104, 122, 128),
    'material-nodes': (6, 13, 18, 20, 24, 29, 33, 37, 40, 50, 53),
    'material-membership': (6, 13, 18, 20, 24, 30, 33, 41, 46, 53, 64),
    'bake-tray': (6, 13, 18, 20, 24, 29, 32, 37, 52),
    'remesh-tray': (6, 13, 18, 20, 24, 29, 33, 64, 67, 71),
    'node-remesh-tray': (6, 13, 18, 20, 24, 29, 33, 62, 65, 67, 69, 74, 82),
    'cut-tray': (6, 13, 18, 24, 29, 34, 36, 39, 43, 60, 73, 81),
    'node-cut-tray': (6, 13, 18, 24, 29, 34, 60, 65, 69, 73, 81),
    'detail-tray': (6, 13, 18, 23, 38, 44, 75, 81, 85, 87),
    'layer-detail-tray': (6, 13, 18, 23, 38, 44, 60, 65, 69, 81),
    'recovery-tray': (6, 13, 18, 25, 31, 36, 41, 50, 54, 59, 69, 74, 78, 82, 89),
    'project-tray': (6, 13, 18, 22, 29, 31, 36, 41, 45, 59, 64, 67, 71, 81, 99, 101, 107,
                     121, 138, 151, 156, 160, 166, 174, 180, 187, 194, 202, 218, 227, 232, 242, 247),
    'project-save-as': (6, 13, 18, 23, 33, 45, 48, 52, 57, 64, 71),
    'skin-tray': (6, 13, 18, 20, 23, 29, 45, 55),
    'skin-cleanup': (6, 13, 18, 24, 26, 32, 59, 67),
    'rig-fit-tray': (6, 13, 18, 20, 24, 31, 52, 59),
    'files-tray': (6, 13, 18, 23, 26, 32, 45, 50, 58, 64, 69, 76, 80, 86, 93),
    'files-import-handoff': (6, 13, 18, 23, 26, 32, 37, 47, 54, 59, 62, 67, 71, 74),
    'avatar-tray': (6, 13, 18, 23, 30, 41, 47, 52, 58, 65, 75),
    'expression-tray': (6, 13, 18, 23, 26, 30, 39, 45, 51, 55, 61, 73, 79, 90, 94, 97, 101, 106, 110),
    'creator-tray': (6, 13, 18, 20, 24, 29, 36, 62, 66, 69),
    'add-sculpt': (6, 13, 20, 25, 30, 41, 55, 59, 64, 67, 71),
    'node-actions': (6, 13, 18, 22, 25, 30, 34, 37, 45, 53, 57, 69, 74, 81),
    'node-ungroup': (6, 13, 18, 22, 25, 30, 41, 44, 47, 52, 55),
    'node-names': (6, 13, 18, 22, 30, 39, 44, 51, 55, 71, 79, 86),
    'node-selection': (6, 13, 18, 22, 25, 32, 38, 46, 51, 55, 60, 66, 69, 75),
    'selection-drawer': (6, 11, 13, 18, 22, 25, 29, 32, 34, 38, 40, 44, 47, 51, 54, 57, 60, 62, 66, 69),
    'selection-inspect': (6, 13, 18, 23, 29, 33, 43, 48, 53, 58),
    'readonly-nodes': (6, 13, 18, 22, 29, 34, 38, 47, 52, 64, 69),
    'node-batch-actions': (6, 13, 18, 22, 25, 32, 38, 53, 62, 67),
    '1': (6, 12, 20, 30, 38, 46),
}['joint-nodes' if joint_pose_apply else 'material-nodes' if material_grid else mode]
if material_grid or sculpt_tools:
    samples = tuple(frame for frame in samples if frame != 50)
for eye in ('0', '1'):
    before, *views = (state['workspace_images'][str(frame)][eye] for frame in samples)
    assert all(view['backing_pixels'] > before['backing_pixels'] + 1000 for view in views), (eye, state['workspace_images'])
    # Draft geometry can change while the composition layer displays the same controls.
    if polygon_tools:
        frames_to_compare = (6, 13, 18, 23, 29, 37, 39, 46, 55, 59, 65)
        images = state['workspace_images']
        before_press, held = (sum(min(rgb) > 160 for rgb in panel_pixels(f, eye, .543, .122, .628, .129))
                              for f in (13, 16))
        assert held > before_press + 25, (eye, before_press, held)
        assert images['13'][eye]['node_cards_backing_pixels'] == images['51'][eye]['node_cards_backing_pixels']
        assert images['55'][eye]['backing_pixels'] == images['62'][eye]['backing_pixels'] != images['59'][eye]['backing_pixels']
    elif node_selection:
        frames_to_compare = samples
        # Panel B is in the right column when Select objects opens.
        before_hover, hovered = (sum(min(rgb) > 160 for rgb in panel_pixels(f, eye, .740, .364, .948, .371))
                                 for f in (17, 18))
        assert hovered > before_hover + 30, (eye, before_hover, hovered)
    elif add_sculpt:
        frames_to_compare = (13, 20, 25, 30, 41, 55, 59, 64)
    elif history_branches:
        frames_to_compare = samples
        assert state['workspace_images']['23'][eye]['history_target_pixels'] > 30, (
            'The timeline card must show the destination object below its edit title')
    elif history_selection:
        frames_to_compare = (6, 13, 22, 25, 48, 65, 67, 73, 80, 86, 96, 101)
        images = state['workspace_images']
        assert images['48'][eye]['history_selection_pixels'] > 30, (
            'The live Undo card must show the restored batch selection beside its object')
        revealed, away, returned = (images[f][eye]['active_selection_marker_pixels']
                                    for f in ('96', '101', '106'))
        assert revealed > 18 and returned > 18 and away < 4, (
            'Selection and Show active must reveal the restored editing row after paging', eye, revealed, away, returned)
        assert state['history_tray_holder_lost'] and images['118'][eye]['backing_pixels'] == 0
        offsets = [images[str(f)][eye]['tray_center_offset'] for f in (114, 123, 128)]
        assert offsets[0] > 65 and offsets[1] < -65 and offsets[2] > 65, (eye, offsets)
        back_label = [.37, .286, .63, .321]
        before_back, remounted_back = (list(panel_pixels(f, eye, *back_label)) for f in (114, 128))
        assert before_back == remounted_back and sum(min(rgb) > 160 for rgb in before_back) > 20, (
            'The Back to Selection label must survive the handoff', eye)
        assert all(images[f][eye]['active_selection_marker_pixels'] < 4 for f in ('111', '132'))
        assert abs(images['111'][eye]['backing_pixels'] - images['132'][eye]['backing_pixels']) < 256, (
            'Back returns to the browsed Selection page after handoff', eye)
        assert images['143'][eye]['hash'] != images['148'][eye]['hash'], ('Undo and Redo must display distinct states', eye)
        cards = [.05, .37, .66, .62]
        before_nodes, returned_nodes = (list(panel_pixels(f, eye, *cards)) for f in (135, 151))
        assert before_nodes == returned_nodes and sum(min(rgb) > 160 for rgb in before_nodes) > 100, (
            'Back restores the cards of the accepted Nodes graph', eye)
    elif node_navigation:
        frames_to_compare = (6, 13, 18, 20, 24, 39, 47, 51, 59)
        images = state['workspace_images']
        assert not images['51'][eye]['body_card_accent'] and images['54'][eye]['body_card_accent'], (
            'Show active must put the card focus back on Body')
        assert all(images[f][eye]['body_card_accent'] for f in ('79', '93', '106')), (
            'Returning from Functions after Undo or Redo must reveal Body inside its restored group')
        assert images['26'][eye]['backing_pixels'] == before['backing_pixels'], 'Close must remove the mounted graph'
        assert images['24'][eye]['hash'] == images['31'][eye]['hash'], 'Reopen must restore the focused graph'
        assert state['parent_tray_holder_lost'] and images['36'][eye]['backing_pixels'] == 0
        assert abs(images['39'][eye]['backing_pixels'] - images['44'][eye]['backing_pixels']) < 80, (
            'Releasing away keeps the destination picker open', eye)
        x = [images[f][eye]['panel_center_x'] for f in ('34', '39', '47', '50')]
        assert x[0] - x[1] > 100 and x[3] - x[2] > 100, (eye, x)
    elif node_values:
        frames_to_compare = (6, 13, 18, 24, 30, 41, 45, 55, 62, 66, 71, 82)
        images = state['workspace_images']
        assert state['numeric_tray_holder_lost'] and images['51'][eye]['backing_pixels'] == 0
        assert images['48'][eye]['tray_center_offset'] < -65 and images['55'][eye]['tray_center_offset'] > 65
        assert images['58'][eye]['tray_center_offset'] < -65
        assert images['41'][eye]['hash'] == images['58'][eye]['hash'], 'The handoff keeps the original keypad and values'
        history_before, history_undone, history_redone = (
            images[f][eye]['backing_pixels'] for f in ('66', '71', '76'))
        assert abs(history_before - history_redone) < 64 and abs(history_redone - history_undone) > 100, (
            'Redo restores the highlighted History state', eye)
        body = state['node_values_body']
        original, preview, cancelled, applied, undone, redone = (body[str(frame)][eye] for frame in (41, 45, 48, 62, 71, 76))
        assert all(pose['pixels'] > 500 for pose in (original, preview, cancelled, applied, undone, redone)), (eye, body)
        assert original == cancelled == undone and applied == redone, (eye, body)
        assert preview['mask'] != original['mask'], (eye, body)
        assert abs(preview['pixels'] - applied['pixels']) < 32, (eye, body)
        assert max(abs(preview[axis] - applied[axis]) for axis in ('x', 'y')) < .75, (eye, body)
    elif retopo_tools:
        frames_to_compare = (6, 13, 34, 41, 44, 50, 61, 65, 68, 73)
    elif joint_nodes:
        frames_to_compare = (6, 13, 18, 20, 24, 29, 32, 38, 41)
        images = state['workspace_images']
        before_stroke, during_stroke, after_release = (
            images[frame][eye]['backing_pixels'] for frame in ('38', '41', '54'))
        assert abs(before_stroke - during_stroke) < 500, 'Tools remains mounted during the stroke'
        if joint_pose_apply:
            assert abs(before_stroke - after_release) < 500, 'The same Tools tray remains mounted after release'
        else:
            assert images['45'][eye]['backing_pixels'] == 0 and after_release > 1000, 'Grip loss parks Tools before remount'
            offsets = [images[str(frame)][eye]['tray_center_offset'] for frame in (38, 54, 62)]
            assert offsets[0] > 65 and offsets[1] < -65 and offsets[2] > 65, (eye, offsets)
        wrist, tools, returned = (images[frame][eye]['node_cards_backing_pixels'] for frame in ('24', '54', '66'))
        assert abs(wrist - returned) < 128 and abs(wrist - tools) > 500, (eye, wrist, tools, returned)
        branch, reopened, returned, parent = (images[frame][eye] for frame in ('74', '85', '88', '95'))
        assert images['79'][eye]['backing_pixels'] < branch['backing_pixels'] / 2, 'History must close before reopening'
        assert reopened['hash'] != branch['hash'], 'Reopen must restore History'
        assert branch['joint_heading_pixels'] > 35 and branch['joint_heading'] == returned['joint_heading'], (
            'Return from History must retain the scoped joint branch', eye, branch, returned)
        assert branch['joint_child_accent_pixels'] > 25 and returned['joint_child_accent_pixels'] > 25, (
            'Return from History must retain the active child joint', eye, branch, returned)
        assert parent['joint_heading'] != returned['joint_heading'], 'Parent must return to the full joint graph'
        before_loss, off_target, held, released, remounted = (images[str(f)][eye] for f in (104, 106, 109, 110, 122))
        assert before_loss['hash'] != parent['hash'], 'Pose rotation must open a modal before tracking is lost'
        assert abs(before_loss['backing_pixels'] - off_target['backing_pixels']) < 1500, (
            'Releasing off Apply leaves the pose controls in view', eye)
        outlines = [sum(min(rgb) > 160 for rgb in panel_pixels(f, eye, .60, .917, .87, .926))
                    for f in (104, 106)]
        assert outlines[0] > outlines[1] + 60, ('Apply shows its held outline until release', eye, outlines)
        # At this distance nearest filtering drops fine bitmap strokes. The
        # title and first axis label are isolated against the panel backing.
        for label, region, minimum in (
            ('rotation title', (.37, .096, .63, .127), 100),
            ('X axis value', (.445, .284, .555, .312), 30),
        ):
            stroke_pixels = sum(110 <= min(rgb) < 223 for rgb in panel_pixels(104, eye, *region))
            assert stroke_pixels >= minimum, (
                'Mounted rotation controls must filter small bitmap glyphs', label, eye, stroke_pixels)
        if joint_pose_apply:
            applied, undone, redone = (images[str(f)][eye]['backing_pixels'] for f in (114, 117, 121))
            assert abs(applied - redone) < 20 and abs(applied - undone) > 60, (
                'History must visit the undone endpoint and redo the pose', eye)
            assert abs(images['128'][eye]['backing_pixels'] - parent['backing_pixels']) < 128, (
                'Return from History must restore the live joint graph', eye)
        else:
            assert max(held['backing_pixels'], released['backing_pixels']) < before_loss['backing_pixels'] / 2, (
                'Tracking loss closes the modal and keeps it closed when the held trigger returns')
            assert abs(remounted['node_cards_backing_pixels'] - wrist) < 128, 'Remounting restores the live rig graph'
        # A controller must be able to see the return control as well as hit it.
        _, size, _, rgb = (output / f'runtime.json.tools-85-{eye}.ppm').read_bytes().split(b'\n', 3)
        width, height = map(int, size.split())
        scale = width / (2 * .69 * math.tan(.6))
        center = .182 if eye == '0' else .118
        x0, x1 = (round(width * .5 + (center + (u - .5) * .402) * scale) for u in (.36, .64))
        y0, y1 = (round(height * .5 - (-.08 + (.5 - v) * .402) * scale) for v in (.28, .327))
        offsets = (3 * (y * width + x) for y in range(y0, y1) for x in range(x0, x1))
        assert sum(min(rgb[offset:offset + 3]) > 180 for offset in offsets) > 50, (
            'Reopened History must display the return label', eye)
    elif uv_tools:
        frames_to_compare = [frame for frame in samples if frame not in (41, 51, 54)]
        images = state['workspace_images']
        if uv_handoff or uv_remount:
            before, during_loss, returned = (images[f][eye]['tray_center_offset'] for f in ('13', '37', '41'))
            assert before > 65 and returned < -65, (eye, before, returned)
            if uv_remount:
                assert images['37'][eye]['backing_pixels'] == 0, 'Close removes the returning UV tray'
            else:
                assert during_loss < -65, ('The transferred tray stays visible through tracking loss', eye, during_loss)
            applied, undone, redone = (images[f][eye]['backing_pixels'] for f in ('44', '47', '51'))
            assert abs(applied - redone) < 24 and abs(applied - undone) > 24, (
                'The new tray must support History Undo and Redo', eye, applied, undone, redone)
        else:
            assert images['13'][eye]['node_cards_backing_pixels'] == images['41'][eye]['node_cards_backing_pixels'] != (
                images['18'][eye]['node_cards_backing_pixels'])
            assert images['44'][eye]['backing_pixels'] == images['51'][eye]['backing_pixels'] != images['47'][eye]['backing_pixels']
    elif history_branches:
        frames_to_compare = [frame for frame in samples if frame != 57]
    elif avatar_tray:
        frames_to_compare = (6, 13, 18, 23, 30, 41, 47, 52, 58, 65)
        images = state['workspace_images']
        assert state['avatar_apply_holder_lost'] and state['avatar_apply_remounted']
        assert images['36'][eye]['backing_pixels'] == 0
        assert images['18'][eye]['tray_center_offset'] > 65 and images['41'][eye]['tray_center_offset'] < -65
    elif expression_tray:
        frames_to_compare = (6, 13, 18, 23, 26, 39, 45, 55, 90, 97, 101, 110)
        images = state['workspace_images']
        assert images['23'][eye] == images['30'][eye], 'Paging back returns to the neutral expression catalog'
        assert images['45'][eye] == images['51'][eye], 'Off-card release must leave the binding browser open'
        assert images['23'][eye] == images['61'][eye], 'Returning from Shapes starts from the original pose'
        assert images['73'][eye]['backing_pixels'] == images['79'][eye]['backing_pixels'], 'Off-target Apply release leaves the weighted preview'
        assert state['expression_apply_remounted'] and images['85'][eye]['backing_pixels'] == 0
        assert images['79'][eye]['tray_center_offset'] > 65 and images['90'][eye]['tray_center_offset'] < -65
        assert images['94'][eye]['object_cards_backing_pixels'] == images['55'][eye]['object_cards_backing_pixels'], (
            'Apply returns to the originating Shapes graph')
        assert images['97'][eye]['backing_pixels'] == images['106'][eye]['backing_pixels'] != images['101'][eye]['backing_pixels'], 'Redo restores the accepted pose history'
    elif files_tray:
        frames_to_compare = (6, 13, 18, 23, 26, 32, 45, 50, 69, 76, 80, 93)
        images = state['workspace_images']
        assert state['export_tray_holder_lost'] and images['53'][eye]['backing_pixels'] == 0
        assert images['50'][eye]['tray_center_offset'] > 65 and images['58'][eye]['tray_center_offset'] < -65
        assert images['64'][eye]['tray_center_offset'] > 65
        assert images['80'][eye]['backing_pixels'] == images['86'][eye]['backing_pixels'], (
            'Off-target release must leave the named export in review')
    elif files_import_handoff:
        frames_to_compare = (13, 18, 23, 26, 32, 37, 47, 54, 59, 62, 67)
        images = state['workspace_images']
        assert images['43'][eye]['backing_pixels'] == 0
        assert images['32'][eye]['tray_center_offset'] > 65 and images['47'][eye]['tray_center_offset'] < -65
        edge = (.348, .899, .365, .951)
        white = [sum(min(pixel) > 180 for pixel in panel_pixels(frame, eye, *edge)) for frame in (34, 37)]
        assert white[1] > white[0] + 10, ('The held Import button must outline in each eye', eye, white)
        assert images['67'][eye]['hash'] != images['71'][eye]['hash'], ('History visits both import endpoints', eye)
    elif node_names:
        frames_to_compare = (6, 13, 18, 22, 30, 51, 55, 71, 79, 86)
        images = state['workspace_images']
        assert state['name_tray_holder_lost'] and images['34'][eye]['backing_pixels'] == 0
        assert images['30'][eye]['tray_center_offset'] > 65 and images['39'][eye]['tray_center_offset'] < -65
        assert images['44'][eye]['tray_center_offset'] > 65
    elif node_actions:
        frames_to_compare = [frame for frame in samples if frame != 57]
        images = state['workspace_images']
        assert images['53'][eye]['backing_pixels'] == images['57'][eye]['backing_pixels'], (
            'Releasing off confirmation must leave the Delete review mounted')
        assert images['66'][eye]['backing_pixels'] == 0
        assert images['57'][eye]['tray_center_offset'] > 65 and images['69'][eye]['tray_center_offset'] < -65
    elif node_ungroup:
        frames_to_compare = [frame for frame in samples if frame not in (30, 52)]
        images = state['workspace_images']
        assert images['25'][eye]['backing_pixels'] == images['30'][eye]['backing_pixels']
        assert images['44'][eye]['hash'] != images['47'][eye]['hash'] != images['52'][eye]['hash']
        assert images['37'][eye]['backing_pixels'] == 0
        assert images['30'][eye]['tray_center_offset'] > 65 and images['41'][eye]['tray_center_offset'] < -65
    elif shape_weight:
        frames_to_compare = (6, 13, 18, 20, 26, 34, 47, 57)
        images = state['workspace_images']
        assert images['62'][eye]['hash'] == images['75'][eye]['hash'] != images['66'][eye]['hash']
        body = state['shape_weight_body']
        initial, negative, cancelled, positive, committed, undone, redone = (
            body[str(frame)][eye] for frame in (26, 34, 39, 47, 57, 66, 71))
        assert all(pose['pixels'] > 500 for pose in (initial, negative, cancelled, positive, committed, undone, redone)), (eye, body)
        assert initial == cancelled == undone and positive == committed == redone, (eye, body)
        assert initial['mask'] != negative['mask'] != positive['mask'] != initial['mask'], (eye, body)
    elif shape_nodes:
        frames_to_compare = (6, 13, 18, 20, 24, 48, 51, 57, 64, 66, 74)
        images = state['workspace_images']
        assert all(images[f][eye]['backing_pixels'] > 5000 for f in ('29', '32', '41')), (
            'The Tools tray is visible during the stroke and after remount')
        assert images['38'][eye]['backing_pixels'] == 0, ('Tracking loss hides Tools', eye)
        assert images['29'][eye]['tray_center_offset'] > 65 and images['41'][eye]['tray_center_offset'] < -65
        assert images['51'][eye]['tray_center_offset'] > 65
        before_sculpt, returned = (images[f][eye]['node_cards_backing_pixels'] for f in ('24', '48'))
        assert abs(before_sculpt - returned) < 128, (eye, before_sculpt, returned)
        assert images['64'][eye]['backing_pixels'] == images['69'][eye]['backing_pixels'] != images['66'][eye]['backing_pixels']
        before_heading, after_heading = (images[f][eye] for f in ('108', '117'))
        assert before_heading['history_heading_pixels'] > 40 and after_heading['history_heading_pixels'] > 40
        assert before_heading['history_heading'] != after_heading['history_heading'], (
            'History must render different keys before and after the duplicate')
        assert all(images[f][eye]['backing_pixels'] > 5000 for f in ('92', '97')), (
            'Undo of the duplicate keeps Tools mounted')
        assert images['92'][eye]['shape_with_tray_accent'] and not images['97'][eye]['shape_with_tray_accent'], (
            'Undo of the duplicate disarms sculpt input on the restored key')
    elif node_batch_actions:
        frames_to_compare = [frame for frame in samples if frame != 38]
    elif brush_sliders:
        frames_to_compare = (6, 9, 13, 17, 20, 24, 32, 36, 38, 45)
        images = state['workspace_images']
        assert images['24'][eye]['hash'] != images['26'][eye]['hash'], (eye, images)
        assert images['36'][eye]['hash'] == images['41'][eye]['hash'], (eye, images)
    elif node_remesh:
        frames_to_compare = (6, 13, 18, 20, 24, 62, 65, 67, 74)
        images = state['workspace_images']
        applied, undone, redone = (images[frame][eye]['backing_pixels'] for frame in ('65', '67', '69'))
        assert applied == redone != undone, 'Undo and Redo must update the document History drawer'
        assert images['62'][eye]['node_cards_backing_pixels'] == images['82'][eye]['node_cards_backing_pixels'], (
            'Save must preserve the result card')
    elif remesh_tray:
        frames_to_compare = (6, 13, 18, 20, 24, 64, 71)
    elif bake_tray:
        frames_to_compare = (6, 13, 18, 24, 32, 40, 54)
        assert state['bake_tray_remounted'] and state['workspace_images']['46'][eye]['backing_pixels'] < 1000
        assert state['workspace_images']['54'][eye]['backing_pixels'] > 5000
        edge = (.510, .792, .522, .835)
        white = [sum(min(pixel) > 180 for pixel in panel_pixels(frame, eye, *edge)) for frame in (37, 40)]
        assert white[1] > white[0] + 10, ('Bake outlines the held confirmation in each eye', eye, white)
    elif node_cut:
        frames_to_compare = (6, 13, 18, 24, 29, 60, 69, 81)
        images = state['workspace_images']
        applied, cancelled, undone, redone = (images[frame][eye]['backing_pixels'] for frame in ('60', '65', '69', '73'))
        # The ray can cover a few pixels after moving off the button.
        assert abs(applied - cancelled) < 16, 'Releasing off Undo must leave the shell card focused'
        assert applied == redone and abs(undone - applied) > 1000, 'Nodes must follow the restored card on Undo and Redo'
    elif cut_tray:
        frames_to_compare = (6, 13, 18, 24, 29, 60, 81)
        assert state['workspace_images']['53'][eye]['backing_pixels'] < 1000, (
            'The lost holder must let go of the visible tray', eye)
        assert state['workspace_images']['60'][eye]['backing_pixels'] > 5000, (
            'The surviving hand must recover Functions and keep it open when the old hand regains tracking', eye)
        for frame, initial in ((36, False), (39, True), (43, False)):
            placed = panel_accent(frame, eye, .37, .660, .42, .678)
            start = panel_accent(frame, eye, .05, .660, .10, .678)
            assert (start > 80 and placed < 20) if initial else (placed > 80 and start < 20), (
                'The highlighted draft card must follow the restored plane in each eye', frame, eye, start, placed)
    elif layer_detail:
        frames_to_compare = (6, 13, 18, 23, 38, 44, 60, 65, 81)
        images = state['workspace_images']
        applied, undone, redone = (images[frame][eye]['backing_pixels'] for frame in ('60', '65', '69'))
        assert applied == redone != undone, 'Undo and Redo must restore the correct active layer in the same graph'
        assert images['55'][eye]['backing_pixels'] == 0 and applied > 5000
    elif detail_tray:
        frames_to_compare = (6, 13, 18, 23, 38, 75, 81, 85)
        held, returned = (state['workspace_images'][f][eye] for f in ('34', '38'))
        assert held['backing_pixels'] > before['backing_pixels'] + 1000 and held['hash'] != returned['hash'], (
            'The grid controls remain visible while Apply is held and return to Detail on release', eye)
        images = state['workspace_images']
        assert images['55'][eye]['backing_pixels'] == 0 and images['75'][eye]['backing_pixels'] > 5000
    elif recovery_tray:
        frames_to_compare = (6, 13, 18, 25, 31, 36, 41, 69, 74, 78, 82, 89)
        images = state['workspace_images']
        assert state['recovery_tray_holder_lost'] and images['45'][eye]['backing_pixels'] == 0
        assert images['36'][eye]['tray_center_offset'] > 65 and images['50'][eye]['tray_center_offset'] < -65
        assert images['54'][eye]['tray_center_offset'] > 65
        assert abs(images['36'][eye]['backing_pixels'] - images['54'][eye]['backing_pixels']) < 256
        assert images['41'][eye]['hash'] == images['59'][eye]['hash'], (
            'A fresh review after remount shows the same checkpoint in both eyes')
    elif layer_opacity:
        frames_to_compare = (6, 13, 18, 24, 29, 38, 65, 73)
        body = state['sculpt_opacity_body']
        original, preview, restored, repeated, applied = (body[str(frame)][eye] for frame in (29, 38, 46, 58, 65))
        assert all(view['pixels'] > 500 for view in (original, preview, restored, repeated, applied)), body
        assert original == restored and preview == repeated == applied and original != preview, body
    elif layer_nodes:
        frames_to_compare = [frame for frame in samples if frame != 75]
        images = state['workspace_images']
        assert images['51'][eye]['backing_pixels'] == images['58'][eye]['backing_pixels']
        assert min(images[f][eye]['backing_pixels'] for f in ('55', '62')) > images['58'][eye]['backing_pixels']
        assert images['81'][eye]['hash'] == images['99'][eye]['hash'] != images['90'][eye]['hash']
    elif project_tray:
        frames_to_compare = (6, 13, 18, 29, 31, 36, 41, 59, 64, 67, 71, 81)
        images = state['workspace_images']
        projects_roi = (.27, .037, .45, .113)
        before_back = list(panel_pixels(13, eye, *projects_roi))
        assert sum(min(rgb) > 160 for rgb in before_back) > 30, 'History must show the Projects label'
        assert before_back == list(panel_pixels(22, eye, *projects_roi)), 'Back must restore the History Projects tile'
        assert images['18'][eye]['hash'] != images['22'][eye]['hash'], 'Projects must open a different panel'
        assert images['99'][eye]['hash'] == images['107'][eye]['hash'] != images['101'][eye]['hash']
        assert len({images[str(f)][eye]['hash'] for f in (59, 121, 138, 151, 156, 160, 166)}) == 7
        assert images['174'][eye]['hash'] == images['187'][eye]['hash'] != images['180'][eye]['hash']
        assert state['projects_tray_holder_lost'] and images['222'][eye]['backing_pixels'] == 0
        assert images['218'][eye]['tray_center_offset'] > 65 and images['227'][eye]['tray_center_offset'] < -65
        assert images['232'][eye]['tray_center_offset'] > 65
        assert len({images[str(f)][eye]['hash'] for f in (202, 218, 232, 242, 247)}) == 5, (
            'History, Projects, the Open review, the reopened Nodes and its new edit must render')
    elif project_save_as:
        frames_to_compare = (6, 13, 18, 23, 33, 45, 48, 52, 71)
        images = state['workspace_images']
        assert images['45'][eye]['hash'] != images['48'][eye]['hash'], 'A repeated key updates the keyboard with a stationary pointer'
        assert images['52'][eye]['backing_pixels'] == images['57'][eye]['backing_pixels'], 'Off-target release must leave the review mounted'
        assert images['64'][eye]['hash'] != images['52'][eye]['hash'], 'Save completion must leave the review'
    elif selection_inspect:
        frames_to_compare = (6, 13, 18, 29, 33, 53, 58)
        images = state['workspace_images']
        assert sum(min(rgb) > 180 for rgb in panel_pixels(18, eye, .835, .614, .945, .65)) > 20, 'Inspect is visible beside Reserve'
        assert panel_accent(29, eye, .385, .545, .405, .563) > 30, 'Inspect focuses the hidden Reserve card'
        assert panel_accent(33, eye, .036, .613, .045, .644) > 20, 'Returning to Selection reveals Reserve'
        assert state['selection_tray_holder_lost'] and images['37'][eye]['backing_pixels'] == 0
        assert images['33'][eye]['tray_center_offset'] > 65 and images['43'][eye]['tray_center_offset'] < -65
        assert images['48'][eye]['tray_center_offset'] > 65
        assert panel_accent(48, eye, .036, .613, .045, .644) > 20, 'Remount retains the revealed Reserve row'
        assert panel_accent(53, eye, .041, .379, .063, .399) > 30, 'A fresh Inspect focuses the Left branch group card'
    elif readonly_nodes:
        frames_to_compare = (6, 13, 18, 22, 29, 34, 47, 52)
        images = state['workspace_images']
        key_focus = [panel_accent(frame, eye, .373, .465, .404, .483) for frame in (29, 38)]
        assert min(key_focus) > 40, ('Read-only Key 8 stays highlighted across History', eye, key_focus)
        layer_focus = [panel_accent(frame, eye, .05, .465, .081, .483) for frame in (47, 52, 64)]
        assert layer_focus[0] < 10 and min(layer_focus[1:]) > 40, (
            'The inspected base layer stays highlighted across tray reopening', eye, layer_focus)
        assert images['57'][eye]['backing_pixels'] < images['52'][eye]['backing_pixels'] / 2, 'The tray actually closes'
    elif selection_drawer:
        frames_to_compare = [frame for frame in samples if frame not in (44, 60)]
        images = state['workspace_images']
        assert images['25'][eye]['backing_pixels'] > 1000, 'Direct Select must keep the selection tray mounted'
        assert images['29'][eye]['hash'] != images['32'][eye]['hash'], 'Isolate must change the mounted selection view'
        assert images['47'][eye]['hash'] != images['51'][eye]['hash'], 'End isolation must update the panel'
        assert images['54'][eye]['hash'] == images['60'][eye]['hash'] != images['57'][eye]['hash']

        header, size, maximum, rgb = (output / f'runtime.json.tools-13-{eye}.ppm').read_bytes().split(b'\n', 3)
        assert header == b'P6' and maximum == b'255'
        width, height = map(int, size.split())
        pixels_per_metre = width * .5 / (.69 * math.tan(.6))
        y = round(height * .5 - (-.08 + (.5 - .5595) * .402) * pixels_per_metre)

        def marked(u):
            x = round(width * .5 + ((.182 if eye == '0' else .118) + (u - .5) * .402) * pixels_per_metre)
            for row in range(y - 3, y + 4):
                offset = 3 * (row * width + x)
                red, green, blue = rgb[offset:offset + 3]
                if red < 150 and green > 130 and blue > 220:
                    return True
            return False

        assert marked(.04) and not marked(.12), 'The unselected node row has its own focus marker'

        def panel_a_brightness(frame):
            header, size, maximum, rgb = (output / f'runtime.json.tools-{frame}-{eye}.ppm').read_bytes().split(b'\n', 3)
            assert header == b'P6' and maximum == b'255'
            width, height = map(int, size.split())
            # Panel A stays to the left of the mounted tray in both eyes.
            offset = 3 * (int(height * .53) * width + int(width * .31))
            return sum(rgb[offset:offset + 3])

        solid, ghost, still_ghost, restored = map(panel_a_brightness, (29, 32, 47, 51))
        assert 0 < ghost == still_ghost < solid == restored, (eye, solid, ghost, still_ghost, restored)
    elif material_membership:
        frames_to_compare = (6, 13, 18, 20, 24, 30, 41, 46, 64)
        images = state['workspace_images']
        assert images['37'][eye]['backing_pixels'] == 0, 'Close removes the picker from both eyes'
        assert images['33'][eye]['tray_center_offset'] > 65 and images['41'][eye]['tray_center_offset'] < -65

        def caption_pixels(frame, v):
            image = output / f'runtime.json.tools-{frame}-{eye}.ppm'
            header, size, maximum, rgb = image.read_bytes().split(b'\n', 3)
            assert header == b'P6' and maximum == b'255'
            width, height = map(int, size.split())
            pixels_per_meter = width * .5 / (.69 * math.tan(.6))
            center = (-.15 if frame >= 39 else .15) + (.032 if eye == '0' else -.032)
            x = int(width * .5 + center * pixels_per_meter)
            y = int(height * .5 - (-.08 + (.5 - v) * .402) * pixels_per_meter)
            return b''.join(rgb[3 * (row * width + x - 60):3 * (row * width + x + 60)]
                            for row in range(y - 9, y + 8))

        assert caption_pixels(30, 421/640) == caption_pixels(33, 421/640), 'Off-target release must preserve the picked face count'
        accepted, undone, redone, saved = (caption_pixels(frame, 236/640) for frame in (46, 53, 57, 64))
        assert accepted == redone == saved and accepted != undone, 'Undo and Redo must update the visible material member count'
    elif material_nodes:
        frames_to_compare = [frame for frame in samples if frame != 50]
        if material_grid:
            images = state['workspace_images']
            assert images['50'][eye]['backing_pixels'] == 0, 'Close removes Materials from both eyes'
            assert images['46'][eye]['tray_center_offset'] > 65 and images['53'][eye]['tray_center_offset'] < -65
            assert images['53'][eye]['hash'] != images['57'][eye]['hash'], 'Undo updates the remounted field'
    elif sculpt_tools:
        frames_to_compare = (6, 9, 11, 15, 19, 29, 36, 38)
        images = state['workspace_images']
        assert all(images[str(frame)][eye]['backing_pixels'] > 1000 for frame in (19, 24, 29)), (
            'Tools must stay mounted before, during and after the mask stroke')
        assert images['29'][eye]['hash'] == images['45'][eye]['hash'], (
            'Redo must restore the mask stroke and its mounted Tools view')
        assert images['50'][eye]['backing_pixels'] == 0, 'Grip loss must park the tray'
        offsets = [images[str(frame)][eye]['tray_center_offset'] for frame in (45, 55, 68)]
        assert offsets[0] > 65 and offsets[1] < -65 and offsets[2] > 65, (eye, offsets)
        assert images['59'][eye]['hash'] != images['62'][eye]['hash'], 'History must show the bulk mask Undo'
        assert images['68'][eye]['hash'] == images['45'][eye]['hash'], 'Undo must restore the same mounted mask view'
    elif paint_layer_handoff:
        frames_to_compare = (6, 11, 23, 30, 36, 39, 44)
        images = state['workspace_images']
        assert images['17'][eye]['backing_pixels'] == 0, 'Grip loss must park Tools in both eyes'
        assert images['11'][eye]['tray_center_offset'] > 65 and images['23'][eye]['tray_center_offset'] < -65
        assert images['36'][eye]['hash'] != images['39'][eye]['hash'], 'History must show the layer undo'
        assert images['30'][eye]['hash'] == images['48'][eye]['hash'], 'Redo and rearm must restore the same Tools view'
    elif skin_cleanup:
        frames_to_compare = (6, 13, 18, 24, 32, 59, 67)
        images = state['workspace_images']
        assert state['skin_tray_holder_lost'] and state['skin_tray_result_ready']
        assert images['43'][eye]['backing_pixels'] == 0 and images['48'][eye]['backing_pixels'] > 5000
        assert state['skin_cleanup_save_ready'], 'The remounted Save must write the accepted cleanup'
    elif skin_tray:
        frames_to_compare = samples
        assert state['skin_tray_result_ready']
        edge = (.510, .792, .522, .835)
        white = [sum(min(pixel) > 180 for pixel in panel_pixels(frame, eye, *edge)) for frame in (31, 34)]
        assert white[1] > white[0] + 10, ('Transfer outlines the held confirmation in each eye', eye, white)
    elif rig_fit_tray:
        frames_to_compare = samples
        images = state['workspace_images']
        assert state['rig_fit_tray_result_ready'] and state['rig_fit_tray_save_ready']
        assert images['46'][eye]['backing_pixels'] == 0 and images['52'][eye]['backing_pixels'] > 5000
        edge = (.348, .899, .365, .951)
        white = [sum(min(pixel) > 180 for pixel in panel_pixels(frame, eye, *edge)) for frame in (37, 40)]
        assert white[1] > white[0] + 10, ('Rig Fit outlines the held Apply in each eye', eye, white)
    elif paint_tools:
        frames_to_compare = (6, 9, 13, 18, 29, 30, 32, 34, 37, 40, 48, 64, 71, 76)
        images = state['workspace_images']
        assert not images['9'][eye]['paint_with_tray_accent'] and images['17'][eye]['paint_with_tray_accent'], (
            'Paint on the scene node must open Tools with the texture brush armed')
        assert images['71'][eye]['material_card_accent'] and images['73'][eye]['paint_with_tray_accent'], (
            'Materials must show the active field and Paint field must return to the armed brush')
        assert images['89'][eye]['paint_with_tray_accent'] and not images['97'][eye]['paint_with_tray_accent'], (
            'Undo of the temporary layer must return to Tools with the brush disarmed')
        arm_states = [images[str(frame)][eye]['paint_with_tray_accent'] for frame in (101, 116, 122)]
        assert arm_states == [True, False, True], (
            'A layer change in the graph needs an explicit Paint layer handoff', eye, arm_states)
        selected = [images[str(frame)][eye]['layer_card_accent'] for frame in (53, 57, 61)]
        assert selected == [[False, True], [True, False], [False, True]], (eye, selected)
        assert all(images[str(frame)][eye]['backing_pixels'] > 1000 for frame in (73, 76, 86)), (
            'Tools must stay mounted through a texture stroke and Save')
    else:
        frames_to_compare = samples
    distinct = [state['workspace_images'][str(frame)][eye]['hash'] for frame in frames_to_compare]
    assert len(set(distinct)) == len(distinct), (eye, state['workspace_images'])
    if detail_tray:
        edge = (.348, .767, .365, .826)
        white = [sum(min(pixel) > 180 for pixel in panel_pixels(frame, eye, *edge)) for frame in (47, 50)]
        assert white[1] > white[0] + 10, ('Detail outlines the held Apply in each eye', eye, white)
    if creator_tray:
        edge = (.348, .899, .365, .951)
        white = [sum(min(pixel) > 180 for pixel in panel_pixels(frame, eye, *edge)) for frame in (31, 37)]
        assert white[1] > white[0] + 10, ('Creator outlines the held Create in each eye', eye, white)
        images = state['workspace_images']
        assert images['43'][eye]['backing_pixels'] == images['72'][eye]['backing_pixels'] == 0
        assert all(images[str(frame)][eye]['backing_pixels'] > 5000 for frame in (62, 76, 81))
    if add_sculpt:
        images = state['workspace_images']
        edge = (.028, .483, .049, .556)
        white = [sum(min(pixel) > 180 for pixel in panel_pixels(frame, eye, *edge)) for frame in (26, 30)]
        assert white[1] > white[0] + 10, ('Add Sculpt outlines the held starter in each eye', eye, white)
        assert images['37'][eye]['backing_pixels'] == images['50'][eye]['backing_pixels'] == 0
        assert images['25'][eye]['tray_center_offset'] > 65 and images['41'][eye]['tray_center_offset'] < -65
        history_pixels = [images[str(frame)][eye]['backing_pixels'] for frame in (59, 64, 67)]
        assert history_pixels[0] == history_pixels[2] != history_pixels[1], ('History visits both endpoints', eye)
        assert images['55'][eye]['hash'] == images['71'][eye]['hash'], ('Redo restores the grouped node', eye)
    if nodes:
        transformed, earlier, restored = (state['history_body'][str(frame)][eye] for frame in (48, 55, 59))
        assert all(image['pixels'] > 500 for image in (transformed, earlier, restored)), state['history_body']
        assert transformed == restored and earlier != transformed, (eye, state['history_body'])
    if node_drags:
        poses = state['node_drag_body']
        before = poses['13'][eye]
        for preview, applied in ((19, 22), (30, 33), (39, 41)):
            moving, settled = (poses[str(frame)][eye] for frame in (preview, applied))
            assert moving['pixels'] > 500 and settled['pixels'] > 500, (eye, poses)
            assert moving != before and abs(moving['pixels'] - settled['pixels']) < 20, (eye, poses)
            before = settled
    if retopo_tools:
        initial = (.052, .665, .104, .679)
        face = (.368, .770, .420, .784)
        assert panel_accent(41, eye, *face) > 30 and panel_accent(41, eye, *initial) < 10
        assert panel_accent(44, eye, *initial) > 30 and panel_accent(44, eye, *face) < 10
        assert panel_accent(47, eye, *face) > 30 and panel_accent(47, eye, *initial) < 10
        version, size, maximum, rgb = (output / f'runtime.json.tools-38-{eye}.ppm').read_bytes().split(b'\n', 3)
        assert version == b'P6' and size == b'1024 1024' and maximum == b'255'
        # The synthetic patch crosses the Tools buttons in both eyes. Its green
        # wire must sit behind the opaque bitmap panel while the panel ray is visible.
        for y in range(444, 678):
            for x in range(510, 630):
                offset = 3 * (y * 1024 + x)
                r, g, b = rgb[offset:offset + 3]
                assert not (g > 150 and g > r + 70 and g > b + 70), (eye, x, y)
    print(f'PASS eye {eye} shows each distinct workspace state', flush=True)
print('PASS hardware stereo, balanced swapchains and matching ordered saves', flush=True)
