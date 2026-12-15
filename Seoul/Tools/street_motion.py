"""Cycles motion study using the UE pawn's portable route and pose data."""
import struct
driving='drive' in arg
if driving:driver_path=np.loadtxt(root.parent/'car8.txt')
play=np.loadtxt(root.parent/('drivefleet.txt' if driving else 'walk.txt')).reshape(240,-1,7)
frames=len(play)
nwalk=len(play[0])-len(traffic)+1
assert nwalk==80
poses=np.loadtxt(root.parent/('drivefleet.txt.poses' if driving else 'walk.txt.poses')).reshape(240,81,12)
bus_timing=np.loadtxt(root.parent/('drivefleet.txt.bus' if driving else 'walk.txt.bus')).reshape(240,2,2)
assert len(bus_rigs)==2 and all(len(rig)==8 for rig in bus_rigs)
reader=city['objects'][7]
assert reader[0]=='Local0' and city['wear']['7']=='Wear0_32' and city['outfits']['7']=='Local0_4'
exec((root/'Tools/head_motion.py').read_text())
with (root/'Content/StreetData/walk.bin').open('rb') as fp:
 magic,clips,paths=struct.unpack('<4sII',fp.read(12))
 assert magic==b'HDW1'
 animation={}
 for _ in range(clips):
  model,clip=read_clip(fp)
  animation[model]=clip
with (root/'Content/StreetData/gear.bin').open('rb') as fp:
 magic,ngear=struct.unpack('<4sI',fp.read(8));assert magic==b'HDG1'
 luggage=[read_clip(fp) for _ in range(ngear)]
 assert struct.unpack('<I',fp.read(4))[0]==nwalk
 assignment=list(fp.read())
 assert len(assignment)==nwalk
bodies=[]
clothes=[city['outfits'][str(k)] for k,(name,*_) in enumerate(city['objects']) if name.startswith('Stroll')]
assert len(clothes)==nwalk
for model,(uv,index,pos) in animation.items():
 welded,ids=weld_motion(index,pos)
 animation[model]=(uv[index],welded,pos[:,ids])
def section(owner,outfit,clip):
 uv,index,pos=clip
 loops=uv if outfit.startswith('Local') else uv[index]
 me=bpy.data.meshes.new('Pedestrian')
 ob=new('Walker',me)
 me.vertices.add(pos.shape[1]);me.vertices.foreach_set('co',pos[0].ravel())
 me.loops.add(len(index));me.loops.foreach_set('vertex_index',index)
 me.polygons.add(len(index)//3)
 me.polygons.foreach_set('loop_start',np.arange(0,len(index),3,dtype=np.int32))
 me.polygons.foreach_set('use_smooth',np.ones(len(index)//3,dtype=bool))
 me.materials.append(mats[outfit]);me.update()
 me.uv_layers.new(name='UVMap').data.foreach_set('uv',loops.ravel())
 bodies.append((ob,owner,pos))
for j,(outfit,row,extra) in enumerate(zip(clothes,play[0,:nwalk],assignment)):
 i=int(row[0])
 section(j,outfit,animation[i])
 if extra!=255:
  model,clip=luggage[extra];assert i==model
  section(j,'Carry',clip)
section(nwalk,'Local0_4',animation[0])
section(nwalk,'Carry',luggage[0][1])
def ground(x,y):
 x=x*.5+300;y=y*.5+250
 a=int(x);b=int(y);u=x-a;v=y-b
 return (grid[b][a]*(1-u)+grid[b][a+1]*u)*(1-v)+(grid[b+1][a]*(1-u)+grid[b+1][a+1]*u)*v
def animate(frame):
 for rig,(roll,opening) in zip(bus_rigs,bus_timing[frame]):
  for part,hinge in rig:
   part.rotation_euler.y=roll if not hinge else 0.
   part.rotation_euler.z=-hinge*math.radians(opening)
 switch_lamps(play[frame,nwalk:])
 for ob,j,pos in bodies:
  if j==nwalk:
   _,x,y,z,deg=reader
   yaw,phase,weight=math.radians(deg),0.,0.
  else:i,x,y,z,yaw,phase,weight=play[frame,j]
  ob.location=x,-y,z
  ob.rotation_euler.z=-yaw
  n=len(pos)-1;key=phase*n;t=key%1
  pts=pos[int(key)%n]*(1.-t)+pos[(int(key)+1)%n]*t
  if weight<1.:pts=pts*weight+pos[-1]*(1-weight)
  apply_pose(pts,pos[-1,:,2],poses[frame,j])
  ob.data.vertices.foreach_set('co',pts.astype('f4',copy=False).ravel())
  ob.data.update()
 for ob,row in zip(traffic,play[frame,nwalk:]):
  x,y=row[1:3]
  ob.location=x,-y,ground(x,y)+.012
  ob.rotation_euler.y=-math.atan2(ground(x+1.4,y)-ground(x-1.4,y),2.8)*math.cos(ob.rotation_euler.z)
 # Stabilised sidewalk dolly. A slow lateral move reveals the crossing.
 t=frame/143.
 x=-10.28+t*3.41;y=5.58+t*2.53
 eye=Vector((x,-y,ground(x,y)+1.76))
 aim=Vector((.62-2.49*t,-3.16+1.31*t,2.18-.10*t))
 cam.location=eye;cam.data.lens=32.-7.*t
 if 'marketfilm' in arg:
  if frame<96:
   x=-7.76;y=15.13+5.58*frame/95
   eye=Vector((x,-y,ground(x,y)+1.782))
   aim=Vector((-.82,-y-6.34,ground(-.82,y+6.34)+2.28))
   cam.location=eye;cam.data.lens=31.
  else:
   x=5.42+4.65*(frame-96)/95;y=95.63
   eye=Vector((x,-y,ground(x,y)+1.80))
   aim=Vector((53,-96.4,ground(53,96.4)+4.25))
   cam.location=eye;cam.data.lens=29.
 if 'redfilm' in arg:
  x=5.4+6.2*t;y=95.63
  eye=Vector((x,-y,ground(x,y)+1.80))
  aim=Vector((53,-96.4,ground(53,96.4)+4.25))
  cam.location=eye;cam.data.lens=29.
 cam.rotation_euler=(aim-eye).to_track_quat('-Z','Y').to_euler()
if 'boarding' in arg:
 folder=root.parent/'boarding'
 folder.mkdir(exist_ok=True)
 sc.render.use_persistent_data=True
 samples=np.loadtxt(root.parent/'platform.txt')
 assert samples.shape==(144,11)
 for k in range(*map(int,arg[3:6])):
  x,y,h,a,b,c,lens,index,*_=samples[k]
  animate(int(index))
  cam.location=Vector((x,-y,ground(x,y)+h))
  aim=Vector((a,-b,ground(a,b)+c))
  cam.data.lens=lens
  cam.rotation_euler=(aim-cam.location).to_track_quat('-Z','Y').to_euler()
  sc.render.filepath=str(folder/('%04d.png'%k));bpy.ops.render.render(write_still=True)
elif 'lanefilm' in arg or 'commuters' in arg or 'canopyfilm' in arg or 'hotelfilm' in arg:
 exec((root/'Tools/canopy_film.py').read_text())
elif 'neon' in arg:
 folder=root.parent/('neontest' if 'test' in arg else 'neonfilm')
 folder.mkdir(exist_ok=True)
 playback=np.loadtxt(root.parent/'panels.txt',dtype=int)
 assert playback.shape==(240,4)
 boards=[]
 for key in ['H1Screen','Vega151','Nine152','Scarlet148']:
  slot=next(s for s in bpy.data.objects[key].material_slots if s.material==mats['TrackAd0' if key=='Scarlet148' else 'NineAd0' if key=='Nine152' else 'Media0'])
  slot.link='OBJECT'
  boards.append(slot)
 sc.render.use_persistent_data=True
 for k in range(*map(int,arg[3:6])):
  animate(k)
  for j,(s,ad) in enumerate(zip(boards,playback[k])):s.material=mats[('TrackAd%d' if j==3 else 'NineAd%d' if j==2 else 'Media%d')%ad]
  _,eye,look,lens=city['cameras']['duo']
  u=k/143.
  cam.location=Vector((eye[0]-1.34+2.04*u,-eye[1]+.89*u,eye[2]-.031*u))
  cam.data.lens=lens+.53*u
  aim=Vector((look[0]+.48*u,-look[1],look[2]-.29*u))
  cam.rotation_euler=(aim-cam.location).to_track_quat('-Z','Y').to_euler()
  sc.render.filepath=str(folder/('%04d.png'%k));bpy.ops.render.render(write_still=True)
elif 'beauty' in arg:
 folder=root.parent/('shoptest' if 'test' in arg else 'shopfilm')
 folder.mkdir(exist_ok=True)
 route=np.loadtxt(root.parent/'shoptrack.txt')
 assert route.shape==(216,6)
 sc.render.use_persistent_data=True
 for k in range(*map(int,arg[3:6])):
  animate(k)
  x,y,z,yaw,pitch,fov=route[k]
  cam.location=Vector((x,-y,z))
  cam.rotation_euler=Vector((math.cos(yaw),-math.sin(yaw),math.tan(math.radians(pitch)))).to_track_quat('-Z','Y').to_euler()
  cam.data.lens=18./math.tan(math.radians(fov*.5))
  sc.render.filepath=str(folder/('%04d.png'%k));bpy.ops.render.render(write_still=True)
elif driving:
 folder=root.parent/('drivecheck' if 'test' in arg else 'drivefilm')
 folder.mkdir(exist_ok=True)
 sc.render.use_persistent_data=True
 trace=[]
 for k in range(216):
  # Four seconds in chase view, then five seconds at the intersection.
  f=k if k<96 else k-96+36
  x,y,yaw,speed=driver_path[f]
  z=ground(x,y)+.011
  if k<96:
   angle=math.radians(9)
   eye=(x-6.9*math.cos(angle),y,z+1.49+6.9*math.sin(angle))
   target=(x,y,z+1.49);lens=18/math.tan(math.radians(36))
  else:
   _,eye,target,lens=city['cameras']['lanes']
  trace.append([*eye,math.degrees(math.atan2(target[1]-eye[1],target[0]-eye[0])),math.degrees(2*math.atan(18/lens)),f])
  if k not in range(*map(int,arg[3:6])):continue
  animate(f)
  car=traffic[-1]
  car.location=x,-y,z
  car.rotation_euler.y=-math.atan2(ground(x+1.4,y)-ground(x-1.4,y),2.8)
  cam.location=Vector((eye[0],-eye[1],eye[2]))
  cam.data.lens=lens
  cam.rotation_euler=(Vector((target[0],-target[1],target[2]))-cam.location).to_track_quat('-Z','Y').to_euler()
  sc.render.filepath=str(folder/('%04d.png'%k));bpy.ops.render.render(write_still=True)
 np.savetxt(folder/'lens.txt',trace,fmt='%.7f')
elif 'fitting' in arg or 'follow' in arg:
 exec((root/'Tools/courier_preview.py').read_text())
else:
 folder=root.parent/('marketfilm' if 'marketfilm' in arg else 'redfilm' if 'redfilm' in arg else 'motion');folder.mkdir(exist_ok=True)
 sc.render.use_persistent_data=True
 for frame in range(*map(int,arg[3:6])):
  animate(frame)
  sc.render.filepath=str(folder/('%04d.png'%frame))
  bpy.ops.render.render(write_still=True)
