#!/usr/bin/env python3
"""Real loader/stereo GL plus synthetic controller image browser and paint; no HMD claim."""
import json,signal,subprocess,sys,tempfile
from pathlib import Path
from xr_test_graphics import hardware_environment, hardware_renderer
signal.pthread_sigmask(signal.SIG_SETMASK,[])
binary,runtime,helper,out=map(lambda p:Path(p).resolve(),sys.argv[1:5]);out.mkdir(parents=True,exist_ok=True);checks=[]
tray = len(sys.argv) > 5 and sys.argv[5] == 'tray'
mounted = len(sys.argv) > 5 and sys.argv[5] == 'mounted-paint'
def check(ok,label):
 checks.append({'passed':bool(ok),'check':label});print(('PASS ' if ok else 'FAIL ')+label,flush=True);(out/'report.json').write_text(json.dumps({'checks':checks,'physical_headset':False},indent=2)+'\n');assert ok,label
with tempfile.TemporaryDirectory(prefix='dome-projection-xr-') as directory:
 root=Path(directory);home=root/'images';home.mkdir();manifest=root/'runtime.json';manifest.write_text(json.dumps({'file_format_version':'1.0.0','runtime':{'library_path':str(runtime)}}))
 env={**hardware_environment(),'XR_RUNTIME_JSON':str(manifest),'LP_NUM_THREADS':'2','HOME':str(home),'XDG_RUNTIME_DIR':str(root),'XDG_CONFIG_HOME':str(root/'config'),'XDG_STATE_HOME':str(root/'state'),'XDG_CACHE_HOME':str(root/'cache'),'XDG_DATA_HOME':str(root/'data')}
 fixture=home/'source.dsculpt';subprocess.run([str(helper),'--ui-fixture',str(fixture)],check=True,env=env);subprocess.run([str(helper),'--image-fixture',str(home/'projector.png')],check=True,env=env)
 def inspect(p):return json.loads(subprocess.check_output([str(helper),'--inspect',str(p)],env=env))
 original=inspect(fixture)
 for mode in (('mounted-paint',) if mounted else ('tray',) if tray else ('accept','focus')):
  original_mtime = fixture.stat().st_mtime_ns
  target=out/(mode+'.dsculpt');report=out/(mode+'.json')
  input_fixture = ({'DOME_XR_FIXTURE_WORKSPACE': 'projection-mounted-paint', 'DOME_XR_FIXTURE_ORDERED_PROJECT': str(fixture)}
                   if mounted else {'DOME_XR_FIXTURE_WORKSPACE': 'projection-tray'}
                   if tray else {'DOME_XR_FIXTURE_PROJECTION': mode})
  frames = '0' if mounted else '84' if tray else '96'
  with (out/(mode+'.log')).open('w') as log:result=subprocess.run([str(binary),'--xr','--open',str(fixture),'--frames',frames,'--save',str(target)],env={**env,**input_fixture,'DOME_XR_FIXTURE_REPORT':str(report)},stdout=log,stderr=subprocess.STDOUT,timeout=90)
  check(result.returncode==0,'Actual projection '+mode+' loader session closes and saves normally')
  current=inspect(target);r=json.loads(report.read_text())
  check(hardware_renderer(r),'Projection '+mode+' captures the actual hardware OpenGL renderer')
  check(r.get('acquires')==r.get('image_waits')==r.get('releases') and r.get('left_eye_nonblank',0)>0 and r.get('right_eye_nonblank',0)>0 and r.get('tracking_losses',0)==0,'Projection '+mode+' balances nonblank stereo swapchains while headset tracking stays valid')
  if mode in ('accept', 'tray', 'mounted-paint'):
   check(current['red']>240 and current['blue']<5 and current['coverage']>200,
         'Controller loads a PNG and paints its color through the native worker')
   a=current['scene']['objects'][0].copy();b=original['scene']['objects'][0].copy();paint=a.pop('painted');before=b.pop('painted');check(a==b and paint['mesh']==before['mesh'],'Actual XR projection retains exact REST/source/material/placement fields')
   if mounted:
    check(r.get('mounted_projection_result_ready') and r.get('mounted_projection_save_ready'),
          'The tracking script waits for the mounted authoring controls and the exact durable Save')
    check(r.get('mounted_projection_holder_lost'), 'Tracking loss interrupts the original tray holder after release')
    check(fixture.stat().st_mtime_ns > original_mtime and fixture.read_bytes() == target.read_bytes(),
          'Save on the mounted Projection tray writes the accepted brush stroke')
    panels = r['workspace_images']
    for eye in ('0', '1'):
     check(all(panels[str(f)][eye]['backing_pixels'] > panels['6'][eye]['backing_pixels'] + 1000
               for f in (13, 18, 24, 37, 44, 46, 51, 66, 71, 76, 85)),
           f'Eye {eye} keeps the tray visible through paint, cancellation, Undo, Redo and Save')
     check(panels['44'][eye]['backing_pixels'] == panels['51'][eye]['backing_pixels'] != panels['46'][eye]['backing_pixels'],
           f'Eye {eye} returns to the idle painting controls after crossing the panel')
     check(panels['60'][eye]['backing_pixels'] == 0 and
           panels['51'][eye]['tray_center_offset'] > 65 and panels['64'][eye]['tray_center_offset'] < -65 and
           panels['66'][eye]['tray_center_offset'] > 65,
           f'Eye {eye} sees the paint tray remount and return after tracking loss')

     def red_stroke_pixels(frame):
      path = out / f'{mode}.json.tools-{frame}-{eye}.ppm'
      header, size, maximum, rgb = path.read_bytes().split(b'\n', 3)
      assert header == b'P6' and maximum == b'255'
      width, height = map(int, size.split())
      # The surface just left of the mounted panel includes the projected stroke in both eyes.
      count = 0
      for y in range(int(.49 * height), int(.69 * height)):
       row = rgb[3 * (y * width + int(.31 * width)):3 * (y * width + int(.49 * width))]
       count += sum(red > 210 and green < 45 and blue < 110 for red, green, blue in
                    zip(row[0::3], row[1::3], row[2::3], strict=True))
      return count

     base, cancelled, applied, undone, redone, saved = map(red_stroke_pixels, (44, 51, 66, 71, 76, 85))
     check(base == cancelled == undone == 0 and applied == redone == saved and applied > 100,
           f'Eye {eye} shows the real paint disappear on Undo and return on Redo')
   elif tray:
    check(fixture.stat().st_mtime_ns > original_mtime and fixture.read_bytes() == target.read_bytes(),
          'The reopened Functions tray writes the accepted projected paint to the active project')
    panels = r['workspace_images']
    for eye in ('0', '1'):
     check(all(panels[str(f)][eye]['backing_pixels'] > panels['6'][eye]['backing_pixels'] + 1000
               for f in (13, 18, 25, 36, 46, 69)),
           f'Eye {eye} shows the projection browser, image controls, returned tray, and Save')
     check(panels['22'][eye]['backing_pixels'] == 0 and
           panels['18'][eye]['tray_center_offset'] > 65 and panels['25'][eye]['tray_center_offset'] < -65,
           f'Eye {eye} sees the closed file browser reopen on the other hand')
     check(panels['41'][eye]['backing_pixels'] < panels['36'][eye]['backing_pixels'],
           f'Eye {eye} shows projector placement with the tray dismissed')
   if mounted or tray:
    reopened = out / 'reopened.dsculpt'
    reopened_report = out / 'reopen-runtime.json'
    with (out / 'reopen.log').open('w') as stream:
     subprocess.run([str(binary), '--xr', '--open', str(target), '--frames', '6', '--save', str(reopened)],
                    env={**env, **input_fixture, 'DOME_XR_FIXTURE_ORDERED_PROJECT': str(target),
                         'DOME_XR_FIXTURE_REPORT': str(reopened_report)},
                    stdout=stream, stderr=subprocess.STDOUT, timeout=60, check=True)
    reopened_state = json.loads(reopened_report.read_text())
    check(hardware_renderer(reopened_state) and reopened_state['stereo_submissions'] >= 4
          and reopened.read_bytes() == target.read_bytes(), 'XR cold Open retains the saved projected paint exactly')
  else:
   check(current==original,'Actual runtime focus loss cancels the complete unaccepted projected gesture')
   check(r.get('focus_losses')==1 and r.get('focus_regains')==1,'Projection cancellation crosses real loader focus-loss/regain events')
print(str(len(checks))+' actual loader projection checks passed',flush=True)
