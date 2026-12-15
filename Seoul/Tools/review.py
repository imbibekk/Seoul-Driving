"""Run inside Unreal Editor from Review.command after a successful map import."""
import unreal as u
from pathlib import Path
import json,struct,time,subprocess,sys,os
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
assert editor.get_editor_world().get_name()=='Hongdae'
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
by_label={a.get_actor_label():a for a in actors.get_all_level_actors()}
views=json.loads((root/'Reference/scene.json').read_text())['cameras']
quick=os.environ.get('SEOUL_QUICK_REVIEW')=='1'
exit_after=os.environ.get('SEOUL_EXIT_REVIEW')=='1'
if quick:
 keys=json.loads((root/'Tools/review_set.json').read_text())
 views={key:views[key] for key in keys}
shots=[by_label['Review_'+v[0]] for v in views.values()]
path=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))/'SeoulReview'
if quick:path=path/'Quick'
path.mkdir(exist_ok=True,parents=True)
# High-resolution screenshots switch to game view. Show the baked preview
# actors only for this pass, then restore their original hidden state.
staged=[a for label,a in by_label.items()
        if label.startswith(('ReviewTraffic_','CoachPart_','Accessory_'))
        and a.get_editor_property('is_editor_only_actor') and a.get_editor_property('hidden')]
# Game view also culls editor-only actors, even with HiddenInGame disabled.
# Use transient copies so the saved level and PIE settings stay untouched.
copies=[]
for source in staged:
 a=actors.spawn_actor_from_class(u.StaticMeshActor,source.get_actor_location(),source.get_actor_rotation(),transient=True)
 copies.append(a)
 comp=a.static_mesh_component
 original=source.static_mesh_component
 comp.set_mobility(u.ComponentMobility.MOVABLE)
 comp.set_static_mesh(original.get_editor_property('static_mesh'))
 comp.set_collision_profile_name('NoCollision')
 for i,mat in enumerate(original.get_materials()):comp.set_material(i,mat)
 a.set_actor_scale3d(source.get_actor_scale3d())
if staged:u.log('SEOUL_REVIEW_STAGED '+str(len(staged)))
state={'next':time.monotonic()+5.,'index':0,'phase':'move'}
def finish(error=None):
 u.unregister_slate_post_tick_callback(state['callback'])
 if copies:actors.destroy_actors(copies)
 if error:u.log_error('SEOUL_REVIEW_FAILED '+error)
 else:u.log('SEOUL_REVIEW_FINISHED '+str(path))
 if exit_after:u.SystemLibrary.quit_editor()
def task(dt):
 now=time.monotonic()
 if now<state['next']:return
 if state['index']==len(shots):
  if sys.platform=='darwin':
   files=[str(path/(item.get_actor_label()+'.png')) for item in shots]
   try:
    checked=subprocess.run(['/bin/bash',str(root/'Tools/check_frames.sh'),*files],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,timeout=90)
    (path/'Contrast.txt').write_text(checked.stdout)
    if checked.returncode:
     finish(checked.stdout[-900:])
     return
   except (OSError,subprocess.TimeoutExpired) as error:
    finish(str(error))
    return
  finish()
  return
 camera=shots[state['index']]
 file=path/(camera.get_actor_label()+'.png')
 if state['phase']=='move':
  editor.set_level_viewport_camera_info(camera.get_actor_location(),camera.get_actor_rotation())
  state.update(phase='shoot',next=now+5.)
 elif state['phase']=='shoot':
  state['before']=file.stat().st_mtime_ns if file.is_file() else -1
  state['request']=u.AutomationLibrary.take_high_res_screenshot(1920,1080,str(file),camera=camera)
  state.update(phase='wait',next=now+1.,deadline=now+120.)
 else:
  if now>state['deadline']:
   finish('Timed out waiting for '+str(file))
   return
  state['next']=now+.3
  # Require a newly written complete PNG before moving the viewport again.
  try:
   if not file.is_file() or file.stat().st_mtime_ns==state['before'] or file.stat().st_size<36:return
   with file.open('rb') as fp:
    header=fp.read(24)
    fp.seek(-12,2)
    trailer=fp.read(12)
   if header[:8]!=b'\x89PNG\r\n\x1a\n' or trailer[4:8]!=b'IEND':return
   if struct.unpack('>II',header[16:24])!=(1920,1080):
    finish('Unexpected dimensions in '+str(file))
    return
  except OSError:return
  u.log('SEOUL_REVIEW_SAVED '+str(file))
  state.update(index=state['index']+1,next=now+.5,phase='move')
state['callback']=u.register_slate_post_tick_callback(task)
