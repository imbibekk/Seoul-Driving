"""Test the review callback's file and timing logic with a stand-in for UE."""
import os,json,sys,tempfile,types,runpy
from pathlib import Path
from PIL import Image
from unittest.mock import patch
root=Path(__file__).resolve().parents[1]
views=json.loads((root/'Reference/scene.json').read_text())['cameras']
class FakeCamera:
 def __init__(self,v):self.name=v[0]
 def get_actor_label(self):return 'Review_'+self.name
 def get_actor_location(self):return self.name
 def get_actor_rotation(self):return 0
class StandIn:
 def __init__(self,folder):self.folder=folder;self.results=[];self.errors=[];self.files=[]
 def get_editor_world(self):return self
 def get_name(self):return 'Hongdae'
 def get_all_level_actors(self):return list(reversed([FakeCamera(v) for v in views.values()]))
 def set_level_viewport_camera_info(self,p,r):self.eye=p
 def take_high_res_screenshot(self,w,h,file,camera):
  assert camera.name==self.eye
  assert (w,h)==(1920,1080)
  self.files.append(Path(file))
 def unregister(self,handle):
  assert handle is self.cb
  self.cb=None
 def quit_editor(self):
  assert self.cb is None
  self.closed=True
 def start(self,quick=False):
  self.closed=False
  u=types.SimpleNamespace(Paths=types.SimpleNamespace(convert_relative_path_to_full=lambda s:s,project_dir=lambda:str(root),project_saved_dir=lambda:str(self.folder)),
    UnrealEditorSubsystem=None,EditorActorSubsystem=None,get_editor_subsystem=lambda cls:self,
    AutomationLibrary=self,SystemLibrary=self,log=self.results.append,log_error=self.errors.append,
    register_slate_post_tick_callback=lambda fn:fn,unregister_slate_post_tick_callback=self.unregister)
  with patch.dict(sys.modules,{'unreal':u}),patch.dict(os.environ,{'SEOUL_QUICK_REVIEW':'1' if quick else '0','SEOUL_EXIT_REVIEW':'1' if quick else '0'}):
   self.cb=runpy.run_path(str(root/'Tools/review.py'))['task']
 def tick(self,seconds):
  self.now+=seconds;self.cb(.016)
with tempfile.TemporaryDirectory() as tmp:
 fake=StandIn(tmp);fake.now=0
 with patch('time.monotonic',lambda:fake.now):
  fake.start()
  for i,(name,*_) in enumerate(views.values()):
   fake.tick(6);fake.tick(6)
   assert len(fake.files)==i+1 and fake.files[i].name=='Review_'+name+'.png'
   f=fake.files[i]
   f.write_bytes(b'pending')
   fake.tick(9)
   assert len(fake.results)==i and not fake.errors
   image=Image.new('RGB',(1920,1080))
   image.paste((110,146,235),(0,0,120+round(i*1680/(len(views)-1)),1080))
   image.save(f)
   fake.tick(1)
  fake.tick(1)
  assert not fake.cb and not fake.errors and 'SEOUL_REVIEW_FINISHED' in fake.results[-1]
  if sys.platform=='darwin':
   assert f'Checked {len(views)} distinct' in (Path(fake.folder)/'SeoulReview/Contrast.txt').read_text()
  fake.start();fake.tick(6);fake.tick(6)
  fake.tick(3)
  assert fake.cb and len(fake.files)==len(views)+1
  fake.tick(121)
  assert not fake.cb and not fake.closed and 'Timed out' in fake.errors[-1]
print('Review callback simulation passed for delayed, incomplete, fresh and stale files')
with tempfile.TemporaryDirectory() as tmp:
 fake=StandIn(tmp);fake.now=0
 keys=json.loads((root/'Tools/review_set.json').read_text())
 assert len(set(keys))==len(keys)==8
 with patch('time.monotonic',lambda:fake.now):
  fake.start(True)
  for i,key in enumerate(keys):
   fake.tick(6);fake.tick(6)
   f=fake.files[i]
   assert f==Path(tmp)/'SeoulReview'/'Quick'/('Review_'+views[key][0]+'.png')
   image=Image.new('RGB',(1920,1080))
   image.paste((212,188,192),(0,0,235+192*i,1080))
   image.save(f)
   fake.tick(1)
  fake.tick(1)
  assert not fake.cb and not fake.errors and 'SEOUL_REVIEW_FINISHED' in fake.results[-1]
  assert fake.closed
print('Quick review callback simulation passed for all eight camera names and automatic exit')
