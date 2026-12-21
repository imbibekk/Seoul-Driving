"""Check that the pedestrian animations have a crossing in the same place.

The Metro tiles keep the older feature numbers. Resolve the final on-screen
location in draw order, including the Atlas overrides and FootwayTile updates.
Read back the file in the independent portable test as a separate check.
"""
from collections import Counter
from pathlib import Path
import csv,json,sys

import numpy as np
import shapely as g

from field_base import ref,sha
from footway_roads import right,dot
from footway_space import WalkSpace
from footway_crossings import pack
from footway_register import identify
from footway_source import OUTPUT
from footway_gaps import painted_segments


def paint(cache,r,pins):
    points=np.array([v[2:4] for v in pins])
    pidx,sidx,d=painted_segments(r,r.segment_tree(),pins,points)
    u=r.axis[sidx]
    foot=r.a[sidx]+u*np.clip(dot(points[pidx]-r.a[sidx],u),0.,r.length[sidx])[:,None]
    places={}
    for j,k,p,v in zip(pidx,sidx,foot,right(u)):
        places[tuple(pins[j][:2])]=['district pin',*p,*v,float(2*r.half[r.ids[k]]),3.12]
    atlas=json.loads((ref/'Atlas/Crosswalks.json').read_bytes())
    for t,i,gu,uid,way,old,new,p,u,w in atlas['positions']:
        places[t,i]=['city pin',*p,-u[1],u[0],w*2,3.12]
    for t,i,gu,uid,way,p,v,l,w,*_ in atlas['rows']:
        places[t,i]=['Atlas shape',*p,*v,l,w]
    for t,i,uid,x,y,a,b,l,w,*_ in json.loads((cache/'zebras.json').read_bytes()):
        places[t,i]=['registered',x,y,a,b,l,w]
    for t,i,uid,street,source,id_,x,y,a,b,l,w,*_ in json.loads((cache/'repairs.json').read_bytes()):
        places[t,i]=[source,x,y,a,b,l,w]
    return places


def pairing(cache,places,pins,matches,ids,data):
    keys=[k for k,v in places.items() if v[-2]>0.]
    marks=np.array([places[k][1:] for k in keys])
    p=marks[:,:2];v=marks[:,2:4];u=right(v)
    l=marks[:,4]*.5;w=marks[:,5]*.5
    centres=g.STRtree(g.points(p))
    a,b=centres.query(g.points(data[:,:2]),predicate='dwithin',distance=16.)
    err=data[a,:2]-p[b]
    # Test the entire pair of straight traversals against the same mark.
    # Remaining approach distance is validated separately at both banks.
    cos=np.abs(dot(data[a,2:4],u[b]))
    sin=np.abs(dot(data[a,2:4],v[b]))
    side=w[b]-np.abs(dot(err,u[b]))-data[a,4]*sin-.72*cos
    ends=l[b]-np.abs(dot(err,v[b]))-data[a,4]*cos-.72*sin
    signal={(t,j):status for t,j,x,y,status in pins}
    compatible=np.array([signal[k] if matches[k][2]!='conflict' else -1 for k in keys])
    acceptable=(side>=.20)&(ends>=-.01)&(cos>.97)&(compatible[b]==data[a,8])
    # Unique, closest, signal-compatible assignments prevent duplicate agents.
    result={};used=set()
    for k in np.argsort(np.linalg.norm(err,axis=1)):
        if not acceptable[k] or int(ids[a[k]]) in result or b[k] in used:continue
        i=int(ids[a[k]])
        key=keys[b[k]]
        result[i]=[*key,matches[key][0],places[key][0],*marks[b[k]],float(side[k]),float(ends[k])]
        used.add(b[k])
    return result


def assemble(cache):
    space=WalkSpace(cache)
    pins=json.loads((cache/'pins.json').read_bytes())
    matches=identify(cache,pins)
    places=paint(cache,space.roads,pins)
    before=np.load(cache/'banks.npz')
    old=before['old'];valid=before['valid'].copy()
    ids=np.flatnonzero(valid)
    proof=pairing(cache,places,pins,matches,ids,old[ids])
    refused=sorted(set(ids)-set(proof))
    valid[refused]=False
    print('Legacy sites without compatible stripes',len(refused),'retained',len(proof),flush=True)
    primary={}
    for item in json.loads((cache/'zebras.json').read_bytes()):
        primary.setdefault(item[0],[]).append(item)
        assert matches[item[0],item[1]][0]==item[2]
    secondary=[]
    for t,j,key,street,kind,record,x,y,vx,vy,l,w,paired in json.loads((cache/'repairs.json').read_bytes()):
        if kind=='A004_A':
            assert matches[t,j][0]==key==record
            secondary.append([t,j,key,x,y,vx,vy,l,w,paired,0])
    pack(space,cache,old,valid,before['now'],primary,secondary)
    # Read the actual portable payload, with its final float32 precision.
    sys.path.insert(0,str(ref.parent/'Tests'))
    from footways import stripe_data
    active=[(i,row) for i,ok,row in stripe_data() if ok]
    ids=np.array([i for i,row in active])
    data=np.array([row for i,row in active])
    found=pairing(cache,places,pins,matches,ids,data)
    missing=sorted(set(ids)-set(found))
    if missing:raise ValueError(('unmatched final routes',len(missing),missing[:30]))
    with (OUTPUT/'CrossingAssignments.csv').open('w',encoding='utf8') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow(['id','tile','pin','register','source','east','south','dx','dy','length','width','inside_edge_m','end_margin_m'])
        for i,v in sorted(found.items()):
            out.writerow([i,*v[:4],*(round(n,7) for n in v[4:])])
    with (OUTPUT/'CrossingDecisions.csv').open('w',encoding='utf8') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow(['tile','pin','register','match','signal','source','east','south','dx','dy','length','width'])
        for t,j,x,y,status in pins:
            key,anchor,tie=matches[t,j]
            method,*geometry=places.get((t,j),['no surface',x,y,1.,0.,0.,0.])
            out.writerow([t,j,key,tie,status,method,*(round(n,7) for n in geometry)])
    record=json.loads((OUTPUT/'Banks.json').read_bytes())
    record.update(pin_ids=len(pins),without_surface=len(pins)-len(places),
                  paint_types=dict(Counter(v[0] for v in places.values())),
                  active_types=dict(Counter(v[3] for v in found.values())),
                  phase_only=int((before['mission']&~valid).sum()),
                  off_paint_excluded=len(refused),assignments_sha256=sha(OUTPUT/'CrossingAssignments.csv'))
    (OUTPUT/'Banks.json').write_text(json.dumps(record,indent=2)+'\n')
    print('Visible crossings',sum(v[-2]>0 for v in places.values()),'paired actors',len(found),record['active_types'])


if __name__=='__main__':
    assemble(Path(sys.argv[1]))
