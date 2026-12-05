#!/usr/bin/env python3
"""Drive native spring authoring through the OpenXR loader and synthetic controllers."""
import json
from pathlib import Path
import signal
import subprocess
import sys
import tempfile

from xr_test_graphics import hardware_environment, hardware_renderer


def check(value, label):
    print(('PASS ' if value else 'FAIL ') + label, flush=True)
    assert value, label


signal.pthread_sigmask(signal.SIG_SETMASK, [])
app, runtime, helper, source, output = (Path(arg).resolve() for arg in sys.argv[1:6])
structure = len(sys.argv) > 6 and sys.argv[6] == 'structure'
feature = 'structure' if structure else 'settings'
frames_to_render = '158' if structure else '86'
edit_frame, closed_frame = ('137', '152') if structure else ('47', '80')
for mode in ('cancel', 'apply'):
    directory = output / mode
    directory.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='dome-spring-xr-') as home:
        manifest = Path(home) / 'runtime.json'
        manifest.write_text(json.dumps({'file_format_version': '1.0.0', 'runtime': {'library_path': str(runtime)}}))
        saved = directory / 'saved.dsculpt'
        report = directory / 'runtime.json'
        env = {**hardware_environment(), 'XR_RUNTIME_JSON': str(manifest),
               'DOME_XR_FIXTURE_SPRING_' + feature.upper(): mode, 'DOME_XR_FIXTURE_PBR_VIEW': '1',
               'DOME_XR_FIXTURE_REPORT': str(report), 'HOME': home, 'XDG_RUNTIME_DIR': home,
               'XDG_CONFIG_HOME': home + '/config', 'XDG_STATE_HOME': home + '/state'}
        with (directory / 'application.log').open('w') as stream:
            subprocess.run([str(app), '--xr', '--open', str(source), '--frames', frames_to_render, '--save', str(saved)],
                           env=env, stdout=stream, stderr=subprocess.STDOUT, timeout=120, check=True)
        state = json.loads(report.read_text())
        check(hardware_renderer(state), mode + ' uses hardware OpenGL')
        check(state['acquires'] == state['image_waits'] == state['releases'] > 0,
              mode + ' keeps both swapchains balanced')
        frames = state[f'spring_{feature}_images']
        for eye in ('0', '1'):
            baseline, opened, edited, closed = (frames[frame][eye] for frame in ('6', '29', edit_frame, closed_frame))
            check(opened['opaque'] > baseline['opaque'] + 1000 and edited['opaque'] > baseline['opaque'] + 1000
                  and opened['hash'] != edited['hash'],
                  f'{mode} eye {eye} renders the opened and edited spring panel')
            check(baseline == closed, f'{mode} eye {eye} returns to the authored viewport')
        if mode == 'cancel':
            check(saved.read_bytes() == source.read_bytes(), 'Cancel and ordered Save preserve the source exactly')
        else:
            subprocess.run([str(helper), f'--verify-xr-spring-{feature}', str(source), str(saved)],
                           env=env, timeout=30, check=True)
