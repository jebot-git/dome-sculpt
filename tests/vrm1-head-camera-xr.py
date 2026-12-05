#!/usr/bin/env python3
"""Verify room-scale tracking and stereo projection from an authored VRM head."""
import json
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
with tempfile.TemporaryDirectory(prefix='dome-vrm-head-camera-') as home:
    manifest = Path(home) / 'runtime.json'
    manifest.write_text(json.dumps({'file_format_version': '1.0.0', 'runtime': {'library_path': str(runtime)}}))
    env = {**hardware_environment(), 'XR_RUNTIME_JSON': str(manifest), 'DOME_XR_FIXTURE_VRM_HEAD_CAMERA': '1',
           'DOME_XR_FIXTURE_PBR_VIEW': '1', 'DOME_XR_FIXTURE_REPORT': str(report),
           'HOME': home, 'XDG_RUNTIME_DIR': home, 'XDG_CONFIG_HOME': str(Path(home) / 'config')}
    with (output / 'application.log').open('w') as stream:
        subprocess.run([str(app), '--xr', '--open', str(original), '--frames', '86', '--save', str(saved)],
                       env=env, stdout=stream, stderr=subprocess.STDOUT, timeout=100, check=True)
state = json.loads(report.read_text())
assert hardware_renderer(state), 'OpenXR must draw with hardware OpenGL'
assert state['acquires'] == state['image_waits'] == state['releases'] > 0, 'Unbalanced swapchains'
assert state['frames_ended'] == 86 and state['stereo_submissions'] == 74, 'Every renderable frame must submit both runtime eye poses'
images = state['head_camera_images']
for eye in ('0', '1'):
    before, mounted, moved, returned, restored = (images[str(frame)][eye] for frame in (6, 32, 43, 51, 82))
    assert before['hash'] != mounted['hash'], (eye, before, mounted)
    assert mounted['witness_pixels'] > 1000 and moved['witness_pixels'] > 1000, (eye, mounted, moved)
    assert abs(mounted['witness_x'] - 512) < 40, (eye, mounted)
    assert 85 < mounted['witness_x'] - moved['witness_x'] < 135, (eye, mounted, moved)
    assert mounted == returned and before == restored, (eye, mounted, returned, before, restored)
    print(f'PASS eye {eye} tracks a 24 cm head translation and restores both camera views', flush=True)

for frame in ('32', '43'):
    left, right = images[frame]['0']['witness_x'], images[frame]['1']['witness_x']
    assert 20 < left - right < 40, (frame, left, right)

assert saved.read_bytes() == original.read_bytes(), 'Head camera preview must preserve the project'
print('PASS stereo disparity, compositor eye poses and byte-identical native Save', flush=True)
