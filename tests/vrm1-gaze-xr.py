#!/usr/bin/env python3
"""Verify that the OpenXR gaze command affects captured eye geometry."""
import json
from pathlib import Path
import signal
import subprocess
import sys
import tempfile

from xr_test_graphics import hardware_environment, hardware_renderer

signal.pthread_sigmask(signal.SIG_SETMASK, [])
app, runtime, original, output = (Path(arg).resolve() for arg in sys.argv[1:5])
creator = sys.argv[5:] == ['creator']
# The full creator rig needs time to publish GPU-skinned geometry after each input.
frames = 186 if creator else 94
observations = (6, 72, 104, 134, 180) if creator else (6, 39, 48, 54, 89)
output.mkdir(parents=True, exist_ok=True)
report = output / 'runtime.json'
saved = output / 'saved.dsculpt'
with tempfile.TemporaryDirectory(prefix='dome-vrm-gaze-') as home:
    manifest = Path(home) / 'runtime.json'
    manifest.write_text(json.dumps({'file_format_version': '1.0.0', 'runtime': {'library_path': str(runtime)}}))
    env = {**hardware_environment(), 'XR_RUNTIME_JSON': str(manifest),
           'DOME_XR_FIXTURE_VRM_GAZE': 'creator' if creator else '1',
           'DOME_XR_FIXTURE_PBR_VIEW': '1', 'DOME_XR_FIXTURE_REPORT': str(report),
           'HOME': home, 'XDG_RUNTIME_DIR': home, 'XDG_CONFIG_HOME': str(Path(home) / 'config')}
    with (output / 'application.log').open('w') as stream:
        subprocess.run([str(app), '--xr', '--open', str(original), '--frames', str(frames), '--save', str(saved)],
                       env=env, stdout=stream, stderr=subprocess.STDOUT, timeout=100, check=True)
state = json.loads(report.read_text())
assert hardware_renderer(state)
assert state['frames_ended'] == frames and state['stereo_submissions'] == frames - frames // 7
assert state['acquires'] == state['image_waits'] == state['releases'] == 2 * state['stereo_submissions']
images = state['gaze_images']
for eye in ('0', '1'):
    before, gazing, moved, returned, restored = (images[str(frame)][eye] for frame in observations)
    assert before['hash'] != gazing['hash'] and gazing['hash'] != moved['hash'], (eye, before, gazing, moved)
    if not creator:
        assert before['witness_pixels'] > 50 and gazing['witness_pixels'] > 50, (eye, before, gazing)
        assert abs(before['witness_x'] - gazing['witness_x']) > 20, (eye, before, gazing)
    assert gazing == returned and before == restored, (eye, gazing, returned, before, restored)
    print(f'PASS eye {eye} shows the tracked gaze pose and restores the authored view', flush=True)

assert saved.read_bytes() == original.read_bytes(), 'Gaze preview must preserve the project'
print('PASS stereo submissions, balanced images and byte-identical native Save', flush=True)
