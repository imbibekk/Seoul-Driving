"""More townspeople: Microsoft Rocketbox avatars (MIT) posed with the library's own recorded walks.
Run in Blender: blender -b -P pose_townspeople.py -- <folder with av/<name>/a.fbx and anim/<walk>.fbx> <out folder>
Writes townspeople.bin (the clip format bake_citizens.mjs reads) and, per person, the triangles each garment covers."""
import json,struct,sys
import bpy
import numpy as np
from mathutils import Matrix,Quaternion
SRC,OUT=sys.argv[sys.argv.index('--')+1:][:2]
PEOPLE=[(8,'Female_Adult_05','f_walk_neutral_01','f_idle_neutral_02'),(9,'Female_Adult_07','f_walk_neutral_03','f_idle_neutral_02'),(10,'Female_Adult_09','f_walk_fast_01','f_idle_neutral_02'),
 (11,'Female_Adult_14','f_walk_neutral_02','f_idle_neutral_02'),(12,'Male_Adult_02','m_walk_neutral_01','m_idle_breathe_01'),(13,'Male_Adult_03','m_walk_stroll_01','m_idle_breathe_01'),
 (14,'Male_Adult_07','m_walk_neutral_02','m_idle_breathe_01'),(15,'Male_Adult_10','m_walk_neutral_03','m_idle_breathe_01'),(16,'Female_Adult_12','f_walk_stroll_01','f_idle_neutral_02'),(17,'Male_Adult_09','m_walk_fast_01','m_idle_breathe_01'),(18,'Business_Male_02','m_walk_fast_01','m_idle_breathe_01')]
# Seoul faces: these outfits wear the head of another avatar. Every adult of one sex has the same resting skeleton, so heads are interchangeable.
HEADS={8:'Female_Adult_03',9:'Sports_Female_02',10:'Female_Adult_11',11:'Female_Adult_03',12:'Business_Male_02',13:'Male_Adult_10',14:'Business_Male_02'}
FACE=('Eye','Jaw','Lip','lip','Tongue','Mouth','Masseter','Caninus','Cheek','Nose')
COUNT=32
# Where each source texture sits in the combined 2048 x 1024 sheet: x, y, width, height.
SHEET={'body':(0,0,.5,1),'head':(.5,0,.5,.625),'opacity':(.5,.625,.5,.375)}
def load(path):
    before=set(bpy.data.objects);bpy.ops.import_scene.fbx(filepath=path);return [o for o in bpy.data.objects if o not in before]
def armature(objects):return next(o for o in objects if o.type=='ARMATURE')
def turns(arm,frame):
    whole=int(np.floor(frame));bpy.context.scene.frame_set(whole,subframe=frame-whole);w=arm.matrix_world
    return {b.name:(w@b.matrix).to_quaternion() for b in arm.pose.bones},(w@arm.pose.bones['Bip01 Pelvis'].matrix).translation.copy()
def pose(arm,rot,pelvis):
    """World rotations from the recording on this person's own bone lengths."""
    w=arm.matrix_world;size=w.to_scale()[0];wr=w.to_quaternion().inverted();done={}
    for b in arm.pose.bones: # parents come first
        rest=b.parent.bone.matrix_local.inverted()@b.bone.matrix_local if b.parent else b.bone.matrix_local
        m=done[b.parent.name]@rest if b.parent else rest.copy()
        if b.name in rot and not any(f in b.name for f in FACE):m=Matrix.LocRotScale(m.translation,wr@rot[b.name],None)
        if not b.parent:m.translation=w.inverted()@pelvis
        done[b.name]=m
        local=(b.parent.bone.matrix_local.inverted()@b.bone.matrix_local).inverted()@done[b.parent.name].inverted()@m if b.parent else b.bone.matrix_local.inverted()@m
        b.matrix_basis=local
    bpy.context.view_layer.update()
clips=[]
for number,name,walk,idle in PEOPLE:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    who=load(f'{SRC}/av/{name}/a.fbx');arm=armature(who);mesh=max((o for o in who if o.type=='MESH'),key=lambda o:len(o.data.vertices))
    if arm.animation_data:arm.animation_data_clear()
    if number in HEADS:
        def only(o,wanted):
            keep=[wanted(o.data.materials[p.material_index].name) for p in o.data.polygons];bpy.context.view_layer.objects.active=o
            import bmesh
            b=bmesh.new();b.from_mesh(o.data);b.faces.ensure_lookup_table();bmesh.ops.delete(b,geom=[f for f in b.faces if not keep[f.index]],context='FACES');b.to_mesh(o.data);b.free()
        other=load(f'{SRC}/av/{HEADS[number]}/a.fbx');head=max((o for o in other if o.type=='MESH'),key=lambda o:len(o.data.vertices))
        only(mesh,lambda n:'body' in n);only(head,lambda n:'body' not in n)
        bpy.context.view_layer.update();spot=lambda r,b:(r.matrix_world@r.data.bones[b].matrix_local).translation
        gap=max((spot(arm,b)-spot(armature(other),b)).length for b in ('Bip01 Head','Bip01 Neck','Bip01 L Clavicle','Bip01 L Hand'));assert gap<.004,gap
        bpy.ops.object.select_all(action='DESELECT');head.select_set(True);mesh.select_set(True);bpy.context.view_layer.objects.active=mesh;bpy.ops.object.join()
    own=(arm.matrix_world@arm.data.bones['Bip01 Pelvis'].matrix_local).translation.copy()
    moves=armature(load(f'{SRC}/anim/{walk}.fbx'));first,last=moves.animation_data.action.frame_range
    legs=(moves.matrix_world@moves.data.bones['Bip01 Pelvis'].matrix_local).translation.z;scale=own.z/legs if .7<own.z/legs<1.4 else 1
    takes=[turns(moves,first+(last-first)*k/COUNT) for k in range(COUNT+1)];a,b=takes[0][1],takes[-1][1];step=b-a
    drift=max(1-abs(takes[0][0][n].dot(takes[-1][0][n])) for n in takes[0][0])
    rest=armature(load(f'{SRC}/anim/{idle}.fbx'));still=turns(rest,rest.animation_data.action.frame_range[0])
    frames=[];normals=[];groups={g.index:g.name for g in mesh.vertex_groups}
    for k in range(COUNT+1):
        rot,at=takes[k] if k<COUNT else still
        if k<COUNT:p=at-step*(k/COUNT)-a;p.z=at.z
        else:p=at.copy();p.x=p.y=0
        p*=scale;pose(arm,rot,p);e=mesh.evaluated_get(bpy.context.evaluated_depsgraph_get());m=e.to_mesh();n=len(m.vertices)
        co=np.empty(n*3);m.vertices.foreach_get('co',co);no=np.empty(n*3);m.vertices.foreach_get('normal',no);w=np.array(e.matrix_world);r=w[:3,:3]/np.linalg.norm(w[:3,0])
        frames.append(co.reshape(-1,3)@w[:3,:3].T+w[:3,3]);normals.append(no.reshape(-1,3)@r.T);e.to_mesh_clear()
    q=np.array(frames);no=np.array(normals)
    # Which way they face: toes ahead of ankles.
    d=(arm.matrix_world@arm.pose.bones['Bip01 L Toe0'].matrix).translation-(arm.matrix_world@arm.pose.bones['Bip01 L Foot'].matrix).translation
    f=np.array([0,np.sign(d.y),0]) if abs(d.y)>abs(d.x) else np.array([np.sign(d.x),0,0]);right=np.cross(f,[0,0,1]);basis=np.stack([f,right,[0,0,1]])
    q=q@basis.T;no=no@basis.T;q[:COUNT,:,2]-=q[:COUNT,:,2].min();q[COUNT,:,2]-=q[COUNT,:,2].min()
    q[COUNT,:,:2]-=q[COUNT,:,:2].mean(0);q[:COUNT,:,:2]-=q[:COUNT,:,:2].mean((0,1))
    # Average heights in Korea are a little below the library's.
    q*=(tall:=.94 if name[0]=='F' else .965)
    d=mesh.data;d.calc_loop_triangles();sheet=[next(v for key,v in SHEET.items() if key in s.name) for s in d.materials];kinds=[next(key for key in SHEET if key in s.name) for s in d.materials];uvs=d.uv_layers[0].data;known={};ids=[];order=[];parts=[]
    bone=[max(v.groups,key=lambda g:g.weight).group if v.groups else -1 for v in d.vertices]
    for t in d.loop_triangles:
        x,y,sw,sh=sheet[t.material_index]
        for v,l in zip(t.vertices,t.loops):
            u=uvs[l].uv;key=(v,round(x+min(max(u[0],0),1)*sw,5),round(y+(1-min(max(u[1],0),1))*sh,5))
            if key not in known:known[key]=len(order);order.append(key)
            ids.append(known[key])
        names=[groups.get(bone[v],'') for v in t.vertices];over=sum(any(s in n for s in ('Spine','Clavicle','UpperArm','Forearm')) for n in names);under=sum(any(s in n for s in ('Thigh','Calf','Pelvis')) for n in names)
        parts.append(kinds[t.material_index][0]+('u' if over>under else 'c' if sum('Calf' in n for n in names)>1 else 'l' if under else '-'))
    pick=np.array([k[0] for k in order]);uv=np.array([k[1:] for k in order]);q=q[:,pick];no=no[:,pick];stride=float(np.hypot(step.x,step.y)*scale*tall)
    print('PERSON',number,name,'verts',len(order),'tris',len(ids)//3,'height',round(float(q[-1,:,2].max()),3),'stride',round(stride,3),'loop gap',round(drift,5),'scale',round(scale,3),'seconds',(last-first)/30,flush=True)
    clips.append(struct.pack('<IIIIf',number,len(order),len(ids)//3,COUNT+1,stride)+uv.astype('<f4').tobytes()+np.array(ids,'<u2').tobytes()+np.rint(q*12000).astype('<i2').tobytes()+np.rint(no*127).astype('i1').tobytes())
    json.dump({'name':name,'head':HEADS.get(number,name),'uv':uv.round(5).tolist(),'tri':ids,'part':parts},open(f'{OUT}/person{number}.json','w'))
open(f'{OUT}/townspeople.bin','wb').write(struct.pack('<4sII',b'HDW1',len(clips),0)+b''.join(clips))
