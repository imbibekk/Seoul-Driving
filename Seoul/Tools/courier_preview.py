"""Review the same four packed pose streams and the portable follow camera."""
import struct
def load_body(fp,part):
 model,nv,nt,nkeys,stride=struct.unpack('<IIIIf',fp.read(20))
 assert model==part and nkeys==33
 uv=np.fromfile(fp,'<f4',2*nv).reshape(-1,2)
 uv[:,1]=1-uv[:,1]
 idx=np.fromfile(fp,'<u2',3*nt).reshape(-1,3)[:,[0,2,1]].astype(np.int32).ravel()
 pos=np.fromfile(fp,'<i2',nv*3*nkeys).reshape(nkeys,nv,3).astype('f4')/12000.
 pos[:,:,1]*=-1;fp.seek(nv*3*nkeys,1)
 return uv,idx,pos
avatar=[]
with (root/'Content/StreetData/courier.bin').open('rb') as fp:
 assert fp.read(4)==b'HDP1'
 for section,name in enumerate(['Local0_1','CourierKit']):
  uv,idx,w=load_body(fp,section);_,_,r=load_body(fp,section)
  loops=uv[idx]
  if section==0:
   idx,ids=weld_motion(idx,w,r)
   w,r=w[:,ids],r[:,ids]
  me=bpy.data.meshes.new('Courier '+name)
  ob=new('Courier '+name,me)
  me.vertices.add(w.shape[1]);me.vertices.foreach_set('co',w[-1].ravel())
  me.loops.add(len(idx));me.loops.foreach_set('vertex_index',idx)
  me.polygons.add(len(idx)//3)
  me.polygons.foreach_set('loop_start',np.arange(0,len(idx),3,dtype=np.int32))
  me.polygons.foreach_set('use_smooth',np.ones(len(idx)//3,dtype=bool))
  me.materials.append(mats[name]);me.update()
  me.uv_layers.new(name='UVMap').data.foreach_set('uv',loops.ravel())
  avatar.append((ob,w,r))
def dress(x,y,z,yaw,phase,weight,run):
 key=phase*32;k=int(key)%32;a=key%1
 def sample(p):return p[k]*(1-a)+p[(k+1)%32]*a
 for ob,w,r in avatar:
  pts=(sample(w)*(1-run)+sample(r)*run)*weight+w[-1]*(1-weight)
  if ob==avatar[0][0]:
   air=math.sin(math.pi*max(0.,phase%.5-.29)/.21)**2
   fix=.033*air*run*weight-float(pts[:,2].min())
  ob.location=x,-y,z+fix
  ob.rotation_euler.z=-yaw
  ob.data.vertices.foreach_set('co',pts.astype('f4',copy=False).ravel())
  ob.data.update()
def framecam(x,y,z,yaw,pitch,fov):
 cam.location=Vector((x,-y,z))
 cam.rotation_euler=Vector((math.cos(yaw)*math.cos(pitch),-math.sin(yaw)*math.cos(pitch),math.sin(pitch))).to_track_quat('-Z','Y').to_euler()
 cam.data.lens=18./math.tan(math.radians(fov/2.))
def output(directory,number):
 directory.mkdir(exist_ok=True)
 sc.render.filepath=str(directory/('%04d.png'%number));bpy.ops.render.render(write_still=True)
if 'fitting' in arg:
 for key in map(int,arg[4:]):
  x,y=-7.64,18.72;z=ground(x,y)+.16
  side=key//100
  pose=key%100
  dress(x,y,z,math.pi*.5,pose%32/32.,float(pose<64),float(pose>=32))
  if side==0:framecam(x-.54,y-3.94,z+1.79,math.pi*.5,-.127,70.)
  if side==1:framecam(x-3.17,y+.24,z+1.07,-.061,-.06,62.)
  if side==2:framecam(x-1.05,y-1.73,z+1.51,1.03,-.133,40.)
  if side==3:framecam(x-.38,y+3.06,z+1.29,-1.46,-.104,63.)
  output(root.parent/'fitting',key)
else:
 paths=np.loadtxt(root.parent/('finish.txt' if 'finish' in arg else 'player.txt'))
 sc.render.use_persistent_data=True
 for f in range(*map(int,arg[3:6])):
  animate(f)
  row=paths[f]
  dress(*row[:7]);framecam(*row[7:13])
  output(root.parent/('arrival' if 'finish' in arg else 'followHD' if 'hi' in arg else 'follow'),f)
