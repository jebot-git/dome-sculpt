#!/usr/bin/env python3
"""Drive native avatar authoring through the OpenXR loader with synthetic controllers."""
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
feature = sys.argv[6] if len(sys.argv) > 6 else 'settings'
report_key, frames_to_render, opened_frame, edit_frame, closed_frame = {
    'settings': ('spring_settings', '86', '29', '47', '80'),
    'legacy-spring': ('spring_settings', '86', '29', '47', '80'),
    'structure': ('spring_structure', '158', '29', '137', '152'),
    'endpoint': ('spring_structure', '92', '41', '65', '86'),
    'legacy-endpoint': ('spring_structure', '104', '47', '78', '99'),
    'legacy-structure': ('spring_structure', '122', '29', '101', '116'),
    'constraint': ('constraint', '112', '29', '83', '106'),
    'view': ('vrm_view_settings', '166', '36', '137', '160'),
    'legacy-view': ('vrm_view_settings', '138', '36', '113', '132'),
    'legacy-curve': ('vrm_view_settings', '162', '47', '125', '156'),
}[feature]
view_authoring = feature in ('view', 'legacy-view', 'legacy-curve')
for mode in ('cancel', 'apply'):
    directory = output / mode
    directory.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='dome-avatar-xr-') as home:
        manifest = Path(home) / 'runtime.json'
        manifest.write_text(json.dumps({'file_format_version': '1.0.0', 'runtime': {'library_path': str(runtime)}}))
        saved = directory / 'saved.dsculpt'
        report = directory / 'runtime.json'
        project = source
        if view_authoring:
            project = directory / 'working.dsculpt'
            project.write_bytes(source.read_bytes())
            original_stamp = project.stat().st_mtime_ns
        prefix = {'endpoint': 'endpoint-', 'legacy-endpoint': 'legacy-endpoint-', 'legacy-curve': 'legacy-curve-'}.get(
            feature, 'legacy-' if feature.startswith('legacy-') else '')
        replay_mode = prefix + mode
        env = {**hardware_environment(), 'XR_RUNTIME_JSON': str(manifest),
               'DOME_XR_FIXTURE_' + report_key.upper(): replay_mode,
               'DOME_XR_FIXTURE_PBR_VIEW': '1',
               'DOME_XR_FIXTURE_REPORT': str(report), 'HOME': home, 'XDG_RUNTIME_DIR': home,
               'XDG_CONFIG_HOME': home + '/config', 'XDG_STATE_HOME': home + '/state'}
        with (directory / 'application.log').open('w') as stream:
            subprocess.run([str(app), '--xr', '--open', str(project), '--frames', frames_to_render, '--save', str(saved)],
                           env=env, stdout=stream, stderr=subprocess.STDOUT, timeout=120, check=True)
        state = json.loads(report.read_text())
        check(hardware_renderer(state), mode + ' uses hardware OpenGL')
        check(state['acquires'] == state['image_waits'] == state['releases'] > 0,
              mode + ' keeps both swapchains balanced')
        frames = state[f'{report_key}_images']
        for eye in ('0', '1'):
            baseline, opened, edited, closed = (frames[frame][eye] for frame in ('6', opened_frame, edit_frame, closed_frame))
            check(opened['opaque'] > baseline['opaque'] + 1000 and edited['opaque'] > baseline['opaque'] + 1000
                  and opened['hash'] != edited['hash'],
                  f'{mode} eye {eye} renders the opened and edited authoring panel')
            check(baseline == closed, f'{mode} eye {eye} returns to the authored viewport')
        if view_authoring:
            check(project.stat().st_mtime_ns != original_stamp and project.read_bytes() == source.read_bytes(),
                  'The draft Save action writes the unchanged accepted project')
        if view_authoring or feature in ('legacy-spring', 'legacy-structure', 'endpoint', 'legacy-endpoint'):
            expected = source if mode == 'cancel' else Path(sys.argv[7]).resolve()
            check(saved.read_bytes() == expected.read_bytes(), mode + ' matches the native controller result byte for byte')
        elif mode == 'cancel':
            check(saved.read_bytes() == source.read_bytes(), 'Cancel and ordered Save preserve the source exactly')
        else:
            subprocess.run([str(helper), f'--verify-xr-{report_key.replace("_", "-")}', str(source), str(saved)],
                           env=env, timeout=30, check=True)
