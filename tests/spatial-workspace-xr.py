#!/usr/bin/env python3
"""Exercise the mounted trays through the native OpenXR loader on a GPU."""
import json
import math
from pathlib import Path
import re
import signal
import subprocess
import sys
import tempfile

from xr_test_graphics import hardware_environment, hardware_renderer

signal.pthread_sigmask(signal.SIG_SETMASK, [])
app, runtime, helper, output = (Path(arg).resolve() for arg in sys.argv[1:5])
mode = sys.argv[5] if len(sys.argv) > 5 else '1'
nodes = mode == 'nodes'
sculpt_tools = mode == 'sculpt-tools'
paint_tools = mode == 'paint-tools'
frames = 84 if nodes else 72 if paint_tools else 54
output.mkdir(parents=True, exist_ok=True)
report = output / 'runtime.json'
destination = output / 'saved.dsculpt'
application_log = output / 'application.log'
with tempfile.TemporaryDirectory(prefix='dome-workspace-') as home:
    config = Path(home)
    manifest = config / 'runtime.json'
    manifest.write_text(json.dumps({'file_format_version': '1.0.0', 'runtime': {'library_path': str(runtime)}}))
    env = {**hardware_environment(), 'XR_RUNTIME_JSON': str(manifest), 'DOME_XR_FIXTURE_WORKSPACE': mode,
           'DOME_XR_FIXTURE_REPORT': str(report), 'HOME': home, 'XDG_RUNTIME_DIR': home,
           'XDG_CONFIG_HOME': str(config / 'config'), 'XDG_STATE_HOME': str(config / 'state')}
    project = config / 'source.dsculpt'
    fixture = '--node-fixture' if nodes else f'--{mode}-fixture' if sculpt_tools or paint_tools else '--fixture'
    subprocess.run([str(helper), fixture, str(project)], env=env, check=True)
    original = project.read_bytes()
    original_mtime = project.stat().st_mtime_ns
    if sculpt_tools or paint_tools:
        source = json.loads(subprocess.check_output([str(helper), '--inspect', str(project)], env=env))
    with application_log.open('w') as stream:
        subprocess.run([str(app), '--xr', '--open', str(project), '--frames', str(frames), '--save', str(destination)],
                       env=env, stdout=stream, stderr=subprocess.STDOUT, timeout=100, check=True)
    assert project.stat().st_mtime_ns > original_mtime, 'Save tile must write the original project path'
    assert project.read_bytes() == destination.read_bytes(), 'Tray Save and shutdown Save must agree'
    if nodes:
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
    elif sculpt_tools or paint_tools:
        saved = json.loads(subprocess.check_output([str(helper), '--inspect', str(destination)], env=env))
        initial_scene, final_scene = (document.get('payload', document) for document in (source, saved))
        clay, mesh = final_scene['objects']
        initial_clay, initial_mesh = initial_scene['objects']
        if sculpt_tools:
            settings = clay['volume']['sculpt_controls']
            assert settings['mask_edit'] and settings['mask_tool'] == 1 and settings['symmetry_axes'] == 1, settings
            assert clay['volume']['sculpt_mask'] == initial_clay['volume']['sculpt_mask']
            assert clay['volume']['samples'] == initial_clay['volume']['samples'] and mesh == initial_mesh
        else:
            assert clay == initial_clay
            assert len(mesh['painted']['layers']) == 2, mesh['painted'].keys()
            assert mesh['painted']['layers'][0] == initial_mesh['painted']['layers'][0]
            assert {key: value for key, value in mesh.items() if key != 'painted'} == {
                key: value for key, value in initial_mesh.items() if key != 'painted'}
    else:
        assert destination.read_bytes() == original, 'Tray gestures must preserve the project'

state = json.loads(report.read_text())
assert hardware_renderer(state), state.get('gl_renderer')
assert state['frames_ended'] == frames and state['stereo_submissions'] == frames - frames // 7 - 1
assert state['acquires'] == state['image_waits'] == state['releases'] == 2 * state['stereo_submissions']
summary = next(line for line in application_log.read_text().splitlines() if line.startswith('XR frames='))
counters = {key: int(value) for key, value in re.findall(r'([a-z_]+)=(\d+)', summary)}
assert counters['render_requests'] == state['stereo_submissions'] + 1, summary
assert counters['invalid_views'] == 1 and counters['unexpected_view_count'] == 0, summary
assert counters['tracked_head'] > 0 and counters['tracked_head'] <= counters['focused_frames'] <= frames, summary
samples = {
    'nodes': (6, 13, 20, 31, 34, 38, 41, 45, 48, 55, 59, 65, 75),
    'sculpt-tools': (6, 9, 13, 18, 29, 36, 38, 45),
    'paint-tools': (6, 9, 13, 18, 29, 30, 32, 34, 37, 40, 48, 51, 60),
    '1': (6, 12, 20, 30, 38, 46),
}[mode]
for eye in ('0', '1'):
    before, *views = (state['workspace_images'][str(frame)][eye] for frame in samples)
    assert all(view['backing_pixels'] > before['backing_pixels'] + 1000 for view in views), (eye, state['workspace_images'])
    # Returning from weights can restore the same paint panel seen after the flow edit.
    distinct = [state['workspace_images'][str(frame)][eye]['hash'] for frame in samples if not paint_tools or frame != 51]
    assert len(set(distinct)) == len(distinct), (eye, state['workspace_images'])
    print(f'PASS eye {eye} shows each distinct workspace state', flush=True)
print('PASS hardware stereo, balanced swapchains and matching ordered saves', flush=True)
