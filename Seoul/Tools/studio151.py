"""Optional offline still life. Run Blender with --python studio151.py to
remake the baked product picture before building the city. No linked assets."""
import bpy,sys,math
from pathlib import Path
from mathutils import Vector
from math import pi,cos,sin
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'Tools'))
from leather151 import carry
bpy.ops.wm.read_factory_settings(use_empty=True)
s=bpy.context.scene
s.render.engine='CYCLES'
s.render.resolution_x=1440;s.render.resolution_y=1656
s.cycles.samples=32;s.cycles.use_denoising=True
s.view_settings.view_transform='AgX';s.view_settings.look='AgX - Medium High Contrast'
s.view_settings.exposure=-.33
s.world=bpy.data.worlds.new('Studio');s.world.color=(.215,.157,.2)
def material(name,hexadecimal,metal,rough,grain=False):
 m=bpy.data.materials.new(name);m.use_nodes=True;t=m.node_tree;bs=t.nodes.get('Principled BSDF')
 bs.inputs['Base Color'].default_value=(*( (n/255)**2.2 for n in bytes.fromhex(hexadecimal)),1)
 bs.inputs['Metallic'].default_value=metal;bs.inputs['Roughness'].default_value=rough
 if grain:
  nt=t.nodes.new('ShaderNodeTexNoise');nt.inputs['Scale'].default_value=278
  n=t.nodes.new('ShaderNodeBump');n.inputs['Distance'].default_value=.000235;n.inputs['Strength'].default_value=.4
  t.links.new(nt.outputs[0],n.inputs['Height']);t.links.new(n.outputs[0],bs.inputs['Normal'])
 return m
def create(name,verts,faces,mat,smooth=True):
 m=bpy.data.meshes.new(name);m.from_pydata(verts,[],faces);m.update()
 ob=bpy.data.objects.new(name,m);s.collection.objects.link(ob);m.materials.append(mat)
 for f in m.polygons:f.use_smooth=smooth
 return ob
mats={'Hide':material('Hide','693453',.274,.254,True),'Bright':material('Bright','FFF0E1',.94,.099),'Stitch151':material('Yarn','e8b8b2',.19,.45)}
faces={k:[] for k in mats}
def tr(m,a,b,c,uv=None):faces[m].append((a,b,c))
def qu(m,a,b,c,d):faces[m].append((a,b,c,d))
def rod(m,p,q,r,n):
 d=(Vector(q)-Vector(p)).normalized();u=d.orthogonal().normalized()*r;v=d.cross(u)
 def at(p,i):return tuple(Vector(p)+u*cos(i*2*pi/n)+v*sin(i*2*pi/n))
 for i in range(n):qu(m,at(p,i),at(p,i+1),at(q,i+1),at(q,i))
carry((0,0,.004),-.327,1,'Hide','Bright',0,qu,rod,tr,True)
for m,fs in faces.items():
 vv={};ff=[]
 for f in fs:ff.append([vv.setdefault((a,-b,c),len(vv)) for a,b,c in reversed(f)])
 create(m,list(vv),ff,mats[m])
pink=material('Cycle','f998c6',.02,.61)
v=[(x,y,z) for y,z in [(-2,0)]+[(.09+.36*sin(a*pi/64),.36-.36*cos(a*pi/64)) for a in range(33)]+[(.45,2)] for x in [-2,2]]
create('Sweep',v,[(i,i+1,i+3,i+2)for i in range(0,len(v)-2,2)],pink)
def lamp(p,t,power,size,rgb):
 bpy.ops.object.light_add(type='AREA',location=p);a=bpy.context.object
 a.rotation_euler=(Vector(t)-Vector(p)).to_track_quat('-Z','Y').to_euler()
 a.data.energy=power;a.data.color=rgb;a.data.shape='RECTANGLE';a.data.size=size;a.data.size_y=size*.68
lamp((-.49,-.37,.72),(0,0,.12),14,.33,(1,.81,.74))
lamp((.35,-.25,.34),(0,0,.14),5,.39,(.54,.68,1))
lamp((-.12,.22,.43),(0,0,.14),9,.21,(1,.59,.64))
lamp((.23,.02,.45),(0,.37,.45),14,.23,(1,.37,.66))
bpy.ops.object.camera_add(location=(0,-1.28,.36));cam=bpy.context.object;s.camera=cam
cam.data.lens=94;cam.rotation_euler=(Vector((0,0,.219))-cam.location).to_track_quat('-Z','Y').to_euler()
s.render.image_settings.file_format='JPEG';s.render.image_settings.quality=98
s.render.filepath=str(root/'Reference/Studio151.jpg')
bpy.ops.render.render(write_still=True)
