#!/usr/bin/env python3
"""Verify first-person and third-person pixels through the OpenXR loader."""
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile

from xr_test_graphics import hardware_environment, hardware_renderer

signal.pthread_sigmask(signal.SIG_SETMASK, [])
app, runtime, original, output = (Path(arg).resolve() for arg in sys.argv[1:])
output.mkdir(parents=True, exist_ok=True)
report = output / 'runtime.json'
saved = output / 'saved.dsculpt'
with tempfile.TemporaryDirectory(prefix='dome-vrm-visibility-') as home:
    manifest = Path(home) / 'runtime.json'
    manifest.write_text(json.dumps({'file_format_version': '1.0.0', 'runtime': {'library_path': str(runtime)}}))
    env = {**hardware_environment(), 'XR_RUNTIME_JSON': str(manifest), 'DOME_XR_FIXTURE_VRM_VISIBILITY': '1',
           'DOME_XR_FIXTURE_PBR_VIEW': '1', 'DOME_XR_FIXTURE_REPORT': str(report),
           'HOME': home, 'XDG_RUNTIME_DIR': home, 'XDG_CONFIG_HOME': os.path.join(home, 'config')}
    with (output / 'application.log').open('w') as stream:
        subprocess.run([str(app), '--xr', '--open', str(original), '--frames', '86', '--save', str(saved)],
                       env=env, stdout=stream, stderr=subprocess.STDOUT, timeout=100, check=True)
state = json.loads(report.read_text())
assert hardware_renderer(state), 'OpenXR must draw with hardware OpenGL'
assert state['acquires'] == state['image_waits'] == state['releases'] > 0, 'Unbalanced swapchains'
for eye in ('0', '1'):
    before, first, third, restored = (state['visibility_images'][str(frame)][eye] for frame in (6, 30, 54, 82))
    assert before['hash'] != first['hash'] != third['hash'] != before['hash'], (eye, before, first, third)
    assert before['opaque'] > first['opaque'] > 0 and before['opaque'] > third['opaque'] > 0, (eye, before, first, third)
    assert restored == before, (eye, before, restored)
    print(f'PASS eye {eye} renders distinct first and third person views and restores the authored view', flush=True)
assert saved.read_bytes() == original.read_bytes(), 'Viewport modes must preserve the project'
print('PASS visibility preview preserves the original project byte for byte', flush=True)
