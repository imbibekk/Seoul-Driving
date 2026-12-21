"""Road clearance for recorded Seoul trees, using ground-level game lanes.

The 4.1 m envelope above the carriageway is a game design allowance for
our bus bodies. Crown shapes and pruning estimates are not city observations.
No tree is moved to a different coordinate. Measurements are in metres.
"""
import argparse
from collections import Counter
import hashlib
import json
import math
from pathlib import Path
import struct
import zlib

import numpy as np
import shapely as geo
from pilot_city_model import ROOT, M, P, read, sha

NAMES=['TreeGinkgo0','TreePlane0','TreeZelkova0','TreeZelkova1','TreeBroadleaf0',
       'RedPine','TreeBroadleaf0','TreeBroadleaf0','TreeBroadleaf0','TreePlane1','TreeZelkova1']
CROWN=('Bark','Twig','Bud','Shade','Sun','Annual')
CLEARANCE=4.10


def groups(name):
    base=ROOT/'Reference'
    if name=='RedPine':base=base/'Seasons'
    chunks=read(base/'Engine.json')['groups'][name]
    for material,pos,n in chunks:
        a=np.memmap(base/'Hongdae.bin',dtype='<f4',offset=pos,mode='r',shape=(n,3,5))
        yield material,np.asarray(a).copy()


def radius_profile(mesh):
    # Maximum radius up to each ten centimetre height, including every
    # edge crossing the horizontal section through a branch or leaf card.
    verts=np.concatenate([a[:,:,:3] for m,a in mesh if m in CROWN]).astype(float)
    a=verts.reshape(-1,3)
    b=np.roll(verts,1,axis=1).reshape(-1,3)
    table=np.zeros(180,float)
    for j in range(1,len(table)):
        z=j*.10
        mask=(a[:,2]<z)&(b[:,2]>z)|(b[:,2]<z)&(a[:,2]>z)
        start=a[mask]
        step=b[mask]-start
        pts=start[:,:2]+step[:,:2]*((z-start[:,2])/step[:,2])[:,None]
        valid=np.concatenate((a[a[:,2]<=z,:2],pts),axis=0)
        table[j]=max(table[j-1],np.max(np.linalg.norm(valid,axis=1),initial=0.))
    return table


def load(folder):
    trees=np.fromfile(folder/'TreeOrigins.bin','<f4').reshape(-1,10).astype(float)
    lanes=np.fromfile(folder/'TreeLanes.bin','<f4').reshape(-1,10).astype(float)
    assert len(trees)>200000 and len(lanes)>300000
    # A record may be owned by the tile next door. Test every lane entirely
    # independently of the tile that happened to be loaded when spawning it.
    road=lanes[(lanes[:,4]>.35)&(np.linalg.norm(lanes[:,2:4]-lanes[:,:2],axis=1)>.01)]
    a,b=road[:,:2],road[:,2:4]
    margin=road[:,4:5]+10.
    bounds=geo.box(*(np.column_stack([np.minimum(a,b)-margin,np.maximum(a,b)+margin]).T))
    tree=geo.STRtree(bounds)
    i,j=tree.query(geo.points(trees[:,:2]))
    n=road[j]
    d=n[:,2:4]-n[:,:2]
    vx=trees[i,:2]-n[:,:2]
    f=np.sum(vx*d,axis=1)/np.sum(d*d,axis=1)
    v=d*np.clip(f,0.,1.)[:,None]-vx
    dist=np.linalg.norm(v,axis=1)
    h=n[:,5]+(n[:,6]-n[:,5])*np.clip(f,0.,1.)+.124-trees[i,2]
    room=dist-n[:,4]
    # Deck and tunnel lamps have separate clearance checks. Keep ramps near
    # grade, skip roads passing below the tree and high bridge spans.
    good=(room<=8.1)&(h>-1.65)&(h<1.75)
    i,j,v,room,h=i[good],j[good],v[good],room[good],h[good]
    facing=np.arctan2(v[:,1],v[:,0])
    return trees,road,i,j,room,h,facing


def damage(data,profiles):
    t,road,i,j,room,h,facing=data
    kind=t[:,6].astype(int)
    demand=np.ceil((h+CLEARANCE)/t[i,5]*10.).astype(int).clip(1,179)
    needed=profiles[kind[i],demand]*t[i,4]+.047
    return needed>room,needed

# The first two variants have a street-facing side along local +X. The
# third is a narrow, columnar crown for corners with more than one road.
VARIANTS=('', 'Lift', 'Edge', 'Narrow')
DIRECTIONS=72
BINS=164
SAFETY=.047

def sculpt(name,variant):
    parts=list(groups(name))
    if not variant:return parts
    tip=max(a[:,:,2].max() for _,a in parts)
    for mat,block in parts:
        if mat not in CROWN and variant==1:continue
        p=block.reshape(-1,5)
        x,y,z=[v.copy().astype(float) for v in p[:,:3].T]
        lift=np.clip((z-.7)*.81,0,1)*np.maximum(0,1-z/tip)*1.43
        smooth=np.clip((z-5.7)/2.65,0,1) if variant==1 else np.zeros_like(z)
        blend=smooth*smooth*(3.-2.*smooth)
        if variant==3:
            radius=np.hypot(x,y)
            # The trunk and the root flare stay at their original size.
            limit=.35+np.maximum(z-3.,0.)*.075
            target=.144+(limit-.144)*np.tanh(np.maximum(0.,radius-.144)/(limit-.144))
            factor=np.minimum(1.,target/np.maximum(1.e-8,radius))
            p[:,0]=x*factor
            p[:,1]=y*factor
        else:
            limit=.623 if variant==1 else .211
            threshold=.172 if variant==1 else .122
            reduced=threshold+(limit-threshold)*np.tanh((x-threshold)/(limit-threshold))
            p[:,0]=np.where(x<threshold,x,blend*x+(1.-blend)*reduced)
        if mat in CROWN:p[:,2]=z+lift
    return parts

def export(folder):
    folder.mkdir(exist_ok=True,parents=True)
    doc={'groups':{}}
    with (folder/'Hongdae.bin').open('wb') as dst:
        for name in sorted(set(NAMES)):
            for variant,prefix in enumerate(VARIANTS):
                if variant==0:continue
                record=[]
                for mat,block in sculpt(name,variant):
                    assert np.isfinite(block).all()
                    record.append([mat,dst.tell(),len(block)])
                    dst.write(block.astype('<f4').tobytes())
                doc['groups']['Avenue'+prefix+name]=record
    (folder/'Engine.json').write_text(json.dumps(doc)+'\n')
    print('Street tree meshes',len(doc['groups']))

def support(mesh):
    # The maximum projection of any leaf or branch onto a horizontal axis
    # within a height slice. Include the cast-iron surround at soil level.
    verts=np.concatenate([a[:,:,:3] for m,a in mesh]).astype(float)
    a=verts.reshape(-1,3)
    b=np.roll(verts,1,axis=1).reshape(-1,3)
    theta=np.arange(DIRECTIONS)*math.tau/DIRECTIONS
    directions=np.array([np.cos(theta),np.sin(theta)])
    result=np.zeros((BINS,DIRECTIONS),dtype=float)
    for j in range(1,BINS):
        z=j*.1
        if z>np.max(a[:,2])+.11:
            result[j:]=result[j-1];break
        mask=((a[:,2]<z)&(b[:,2]>z))|((b[:,2]<z)&(a[:,2]>z))
        pts=a[mask]
        step=b[mask]-pts
        cuts=pts[:,:2]+step[:,:2]*((z-pts[:,2])/step[:,2])[:,None]
        arrived=(a[:,2]<=z)
        if j>1:arrived&=a[:,2]>(j-1)*.1
        candidates=np.concatenate((a[arrived,:2],cuts),axis=0)
        if len(candidates):
            proj=np.einsum('ij,jk->ik',candidates,directions)
            result[j]=np.maximum(result[j-1],np.max(proj,axis=0))
        else:result[j]=result[j-1]
    return result

def projections():
    records={}
    for name in sorted(set(NAMES)):
        records[name]=[support(sculpt(name,k)) for k in range(len(VARIANTS))]
    return np.stack([records[s] for s in NAMES])

def clearance(values,kind,z,angle,variant):
    # A vector between two sample directions is their sine-weighted sum.
    # Summing the two maxima is an upper bound (not linear interpolation).
    r=angle*(DIRECTIONS/math.tau)
    left=np.floor(r).astype(int)
    phi=(r-left)*(math.tau/DIRECTIONS)
    step=math.tau/DIRECTIONS
    return (np.sin(step-phi)*values[kind,variant,z,left%DIRECTIONS]+
            np.sin(phi)*values[kind,variant,z,(left+1)%DIRECTIONS])/math.sin(step)

def fit(data,values):
    t,road,i,j,room,h,facing=data
    sizes=t[:,4]
    kinds=t[:,6].astype(int)
    angles=t[:,3]*math.pi/180.
    demand=np.ceil((h+CLEARANCE)/t[i,5]*10.).astype(int).clip(1,BINS-1)
    assert np.min(t[i,5])>=.409 and np.max((h+CLEARANCE)/t[i,5])<.1*(BINS-1)
    original=clearance(values,kinds[i],demand,facing-angles[i],0)*sizes[i]+SAFETY
    touched=np.unique(i[original>room])
    print('Baseline',len(t),'registered trees.',len(touched),'need clearance.',flush=True)
    variant=np.zeros(len(t),int)
    scale=np.ones(len(t))
    yaw=angles.copy()
    score=np.full(len(t),10.)
    score[touched]=-1.
    test=np.isin(i,touched)
    ii=i[test]
    lim=(room[test]-SAFETY)/sizes[ii]
    orientation=facing[test]
    which=kinds[ii]
    section=demand[test]
    offset=np.full(len(t),np.inf)
    np.minimum.at(offset,ii,room[test])
    index=np.flatnonzero(room[test]==offset[ii])
    nearest=angles.copy()
    nearest[ii[index]]=orientation[index]
    for style,penalty in enumerate((0.,.145,.265,.44)):
        # First preserve the exact original width, then try shorter lateral
        # branches. The actor origin, height, species and trunk stay fixed.
        for k in [0]+[d for a in range(1,12) for d in (a,-a)]+[12]:
            axis=(angles if not style else nearest)+k*math.pi/12
            rad=clearance(values,which,section,orientation-axis[ii],style)
            ratio=np.ones(len(t))
            np.minimum.at(ratio,ii,lim/rad)
            ratio=np.clip(ratio,0.,1.)
            quality=ratio-penalty-abs(k)*.0017
            useful=(quality>score)&(ratio>=.68)
            yaw[useful]=axis[useful]
            scale[useful]=ratio[useful]
            variant[useful]=style
            score[useful]=quality[useful]
    scale[score<0]=0.
    # Quantise exactly as the game reads these values and repeat the bound.
    turn=((np.degrees(yaw)+360.)%360.).astype('<f4')
    scale=np.where(scale<1.,scale*.999,scale).astype('<f4')
    reach=clearance(values,kinds[i],demand,facing-np.radians(turn.astype(float))[i],variant[i])
    margin=room-reach*sizes[i]*scale[i]
    kept=scale[i]>0
    assert np.min(margin[kept])>SAFETY-.0001
    assert np.all(np.diff(np.sort(np.unique(touched)))>0)
    print('Treated',Counter(variant[touched].tolist()),'reduced',int(((scale<1.)&(scale>0)).sum()),'withheld',int((scale==0).sum()))
    print('Conflicting pairs',int((original>room).sum()),'remaining',int((margin[kept]<SAFETY-.0001).sum()),'minimum',round(margin[kept].min(),5))
    return touched,variant,turn,scale,margin[kept].min(),int((original>room).sum())


def run(folder,meshes,verify=False):
    source=load(folder)
    values=projections()
    if meshes:export(meshes)
    ids,variant,turn,scale,gap,nPairs=fit(source,values)
    t,road,i,j,room,h,facing=source
    rows=sorted(ids.tolist(), key=lambda v:tuple(t[v,[8,9,7]]))
    entries=bytearray(struct.pack('<III',0x53544331,len(rows),len(t)))
    seen=set()
    for v in rows:
        x,y,base,head,sx,sz,species,index,tx,ty=t[v]
        key=tuple(map(int,[tx,ty,index]))
        assert key not in seen
        seen.add(key)
        entries+=struct.pack('<5i6f',*key,int(species),int(variant[v]),x,y,sx,sz,turn[v],scale[v])
    assert len(entries)==12+len(rows)*44
    dest=M/'Avenue.bin'
    results={'input_tree_count':len(t),'input_lane_segments':len(road),
             'screened_pairs':len(i),'conflict_pairs':nPairs,'trees_affected':len(ids),
             'trees_withheld':int((scale==0).sum()),'trees_visible':int((scale>0).sum()),
             'scale_reduced':int(((scale>0)&(scale<1)).sum()),
             'methods':{name or 'rotate_or_reduce':int(((variant[ids]==k)&(scale[ids]>0)).sum()) for k,name in enumerate(VARIANTS)},
             'tiles_with_decisions':len(set(tuple(t[v,8:].astype(int)) for v in ids)),
             'minimum_horizontal_clearance_m':round(float(gap),4),
             'limits':'4.1 m bus envelope for the near-ground lane sample. Includes the grilles. Does not certify canopies above the envelope, inferred woodland or isolated elevated decks.',
             'basis':'Existing game tree meshes and lane cross sections. Crown orientation and pruning are calculated. Withheld trees retain their source entries for survey review.',
             'sha256':hashlib.sha256(entries).hexdigest(),
             'lane_sample_sha256':sha(folder/'TreeLanes.bin'),'tree_sample_sha256':sha(folder/'TreeOrigins.bin')}
    report=P/'Avenue.json'
    if verify:
        assert dest.read_bytes()==bytes(entries) and read(report)==results
        # Independent reload of transforms actually placed by the game.
        final=np.fromfile(folder/'TreePlacements.bin','<f4').reshape(-1,11).astype(float)
        kept=scale>0
        assert final.shape[0]==int(kept.sum())
        assert np.array_equal(final[:,[0,1,2,5,6,7,8,9]],t[kept][:,[0,1,2,5,6,7,8,9]])
        assert np.allclose(final[:,3],turn[kept],atol=.0001)
        assert np.allclose(final[:,4],(t[:,4]*scale)[kept],atol=2.e-6)
        assert np.array_equal(final[:,10],variant[kept])
        print('AVENUE_PLACEMENT_OK',len(final))
    else:
        dest.write_bytes(entries)
        report.write_text(json.dumps(results,indent=2)+'\n')
    return results

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('saved',type=Path,help='Unreal Saved folder after -StreetLevelReview')
    parser.add_argument('--meshes',type=Path,help='export the editor inputs for pilot_bake_canopy.py')
    parser.add_argument('--verify',action='store_true')
    args=parser.parse_args()
    run(args.saved,args.meshes,args.verify)
