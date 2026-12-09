#!/usr/bin/env python3
"""Real loader/stereo GL plus synthetic controller image browser and paint; no HMD claim."""
import json,signal,subprocess,sys,tempfile
from pathlib import Path
from xr_test_graphics import hardware_environment, hardware_renderer
signal.pthread_sigmask(signal.SIG_SETMASK,[])
binary,runtime,helper,out=map(lambda p:Path(p).resolve(),sys.argv[1:5]);out.mkdir(parents=True,exist_ok=True);checks=[]
tray = len(sys.argv) > 5 and sys.argv[5] == 'tray'
def check(ok,label):
 checks.append({'passed':bool(ok),'check':label});print(('PASS ' if ok else 'FAIL ')+label,flush=True);(out/'report.json').write_text(json.dumps({'checks':checks,'physical_headset':False},indent=2)+'\n');assert ok,label
with tempfile.TemporaryDirectory(prefix='dome-projection-xr-') as directory:
 root=Path(directory);home=root/'images';home.mkdir();manifest=root/'runtime.json';manifest.write_text(json.dumps({'file_format_version':'1.0.0','runtime':{'library_path':str(runtime)}}))
 env={**hardware_environment(),'XR_RUNTIME_JSON':str(manifest),'LP_NUM_THREADS':'2','HOME':str(home),'XDG_RUNTIME_DIR':str(root),'XDG_CONFIG_HOME':str(root/'config'),'XDG_STATE_HOME':str(root/'state'),'XDG_CACHE_HOME':str(root/'cache'),'XDG_DATA_HOME':str(root/'data')}
 fixture=home/'source.dsculpt';subprocess.run([str(helper),'--ui-fixture',str(fixture)],check=True,env=env);subprocess.run([str(helper),'--image-fixture',str(home/'projector.png')],check=True,env=env)
 def inspect(p):return json.loads(subprocess.check_output([str(helper),'--inspect',str(p)],env=env))
 original=inspect(fixture)
 for mode in (('tray',) if tray else ('accept','focus')):
  original_mtime = fixture.stat().st_mtime_ns
  target=out/(mode+'.dsculpt');report=out/(mode+'.json')
  input_fixture = {'DOME_XR_FIXTURE_WORKSPACE': 'projection-tray'} if tray else {'DOME_XR_FIXTURE_PROJECTION': mode}
  with (out/(mode+'.log')).open('w') as log:result=subprocess.run([str(binary),'--xr','--open',str(fixture),'--frames','84' if tray else '96','--save',str(target)],env={**env,**input_fixture,'DOME_XR_FIXTURE_REPORT':str(report)},stdout=log,stderr=subprocess.STDOUT,timeout=90)
  check(result.returncode==0,'Actual projection '+mode+' loader session closes and saves normally')
  current=inspect(target);r=json.loads(report.read_text())
  check(hardware_renderer(r),'Projection '+mode+' captures the actual hardware OpenGL renderer')
  check(r.get('acquires')==r.get('image_waits')==r.get('releases') and r.get('left_eye_nonblank',0)>0 and r.get('right_eye_nonblank',0)>0 and r.get('tracking_losses',0)==0,'Projection '+mode+' balances actual nonblank stereo swapchains without tracking loss')
  if mode in ('accept', 'tray'):
   check(current['red']>240 and current['blue']<5 and current['coverage']>200,
         'Controller loads a PNG and paints its color through the native worker')
   a=current['scene']['objects'][0].copy();b=original['scene']['objects'][0].copy();paint=a.pop('painted');before=b.pop('painted');check(a==b and paint['mesh']==before['mesh'],'Actual XR projection retains exact REST/source/material/placement fields')
   if tray:
    check(fixture.stat().st_mtime_ns > original_mtime and fixture.read_bytes() == target.read_bytes(),
          'The reopened Functions tray writes the accepted projected paint to the active project')
    panels = r['workspace_images']
    for eye in ('0', '1'):
     check(all(panels[str(f)][eye]['backing_pixels'] > panels['6'][eye]['backing_pixels'] + 1000
               for f in (13, 18, 24, 37, 69)),
           f'Eye {eye} shows the projection browser, image controls, returned tray, and Save')
     check(panels['33'][eye]['backing_pixels'] < panels['24'][eye]['backing_pixels'],
           f'Eye {eye} shows projector placement with the tray dismissed')
  else:
   check(current==original,'Actual runtime focus loss cancels the complete unaccepted projected gesture')
   check(r.get('focus_losses')==1 and r.get('focus_regains')==1,'Projection cancellation crosses real loader focus-loss/regain events')
print(str(len(checks))+' actual loader projection checks passed',flush=True)
