#!/usr/bin/env python3
"""Exercise the mounted trays through the native OpenXR loader on a GPU."""
import json
from pathlib import Path
import signal
import subprocess
import sys
import tempfile

from xr_test_graphics import hardware_environment, hardware_renderer

signal.pthread_sigmask(signal.SIG_SETMASK, [])
app, runtime, helper, output = (Path(arg).resolve() for arg in sys.argv[1:])
output.mkdir(parents=True, exist_ok=True)
report = output / 'runtime.json'
destination = output / 'saved.dsculpt'
with tempfile.TemporaryDirectory(prefix='dome-workspace-') as home:
    config = Path(home)
    manifest = config / 'runtime.json'
    manifest.write_text(json.dumps({'file_format_version': '1.0.0', 'runtime': {'library_path': str(runtime)}}))
    env = {**hardware_environment(), 'XR_RUNTIME_JSON': str(manifest), 'DOME_XR_FIXTURE_WORKSPACE': '1',
           'DOME_XR_FIXTURE_REPORT': str(report), 'HOME': home, 'XDG_RUNTIME_DIR': home,
           'XDG_CONFIG_HOME': str(config / 'config'), 'XDG_STATE_HOME': str(config / 'state')}
    project = config / 'source.dsculpt'
    subprocess.run([str(helper), '--fixture', str(project)], env=env, check=True)
    original = project.read_bytes()
    original_mtime = project.stat().st_mtime_ns
    with (output / 'application.log').open('w') as stream:
        subprocess.run([str(app), '--xr', '--open', str(project), '--frames', '54', '--save', str(destination)],
                       env=env, stdout=stream, stderr=subprocess.STDOUT, timeout=100, check=True)
    assert project.stat().st_mtime_ns > original_mtime, 'Save tile must write the original project path'
    assert project.read_bytes() == destination.read_bytes() == original, 'The tray gestures must preserve the project'

state = json.loads(report.read_text())
assert hardware_renderer(state), state.get('gl_renderer')
assert state['frames_ended'] == 54 and state['stereo_submissions'] == 47
assert state['acquires'] == state['image_waits'] == state['releases'] == 94
for eye in ('0', '1'):
    before, tools, functions, history, selection, hierarchy = (
        state['workspace_images'][str(frame)][eye] for frame in (6, 12, 20, 30, 38, 46))
    assert all(view['backing_pixels'] > before['backing_pixels'] + 1000 for view in
               (tools, functions, history, selection, hierarchy)), (eye, state['workspace_images'])
    assert len({view['hash'] for view in (before, tools, functions, history, selection, hierarchy)}) == 6
    print(f'PASS eye {eye} shows the tools, functions, history, selection and hierarchy views', flush=True)
print('PASS hardware stereo and balanced swapchains, ordered Save, and exact project bytes', flush=True)
