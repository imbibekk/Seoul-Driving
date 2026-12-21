"""Join the westbound library exit to the mapped short tunnel under the park.

This uses Seoul's IDs, full OSM node sequences and the same NGII A2 reference
as the other routes. The nearby candidate in the older tunnel inventory is a
different facility. Do not use its dimensions, directions or portal locations.
"""
import json,math
import numpy as np
import shapely as g
from connection_build import land,smooth,unit,opening_mesh,write_surfaces,OPEN,BORE
from pilot_passages import stations,normals
from pilot_visitor_lanes import coords
from pilot_rules import classify,EXCLUDED,UNCERTAIN

CHAIN=[1454603281,379943749,37399713,244399272]
NEIGHBOURS=[357958295,1454603285,244399271]
SOURCE_IDS=set(CHAIN+NEIGHBOURS)
def inspect_links(cache,refs,tags):
    if not (refs[357958295][-1]==refs[1454603285][-1]==refs[CHAIN[0]][0]):
        raise ValueError('Library entrance has moved')
    for a,b in zip(CHAIN,CHAIN[1:]+[244399271]):
        if refs[a][-1]!=refs[b][0]:raise ValueError(('New junction',a,b))
    for k in CHAIN:
        t=tags[k][0]
        if (t.get('oneway')!='yes' or t.get('highway')!='secondary' or
             t.get('name')!=('소월로' if k in CHAIN[:2]else '소월로3길') or
             (t.get('tunnel')=='yes')!=(k==244399272) or classify(t)&(UNCERTAIN|EXCLUDED)):
            raise ValueError(('Access changed',k))
    relations=[]
    for rid,rule,members,*other in json.loads((cache/'tags.json').read_bytes())['turns']:
        if not any(kind=='w' and key in SOURCE_IDS for _,kind,key in members):continue
        # The added continuation makes a shallow right at 436856284.
        # No connection from a crossing street or a U-turn is added.
        if rid==19897182 and rule=='no_left_turn' and members==[['via','n',436856284],['to','w',37399713]]:
            ab=np.diff(np.array(tags[379943749][1][-2:]),axis=0)[0]
            cd=np.diff(np.array(tags[37399713][1][:2]),axis=0)[0]
            if ab[0]*cd[1]<=ab[1]*cd[0] or float(unit(ab)@unit(cd))<.92:
                raise ValueError('Approach turn changed')
        elif rid in {19897183,19897184,19897185,19897186,19897187} and rule=='no_u_turn':
            frm,to=members[0][2],members[-1][2]
            if any((prev,nxt)==(frm,to) for prev,nxt in zip(CHAIN,CHAIN[1:])):raise ValueError('Reversal')
        else:raise ValueError(('Check new restriction',rid))
        relations.append(rid)
    if set(relations)!=set(range(19897182,19897188)):raise ValueError('Review turn inventory')
    return relations

def make_surfaces(mesh,tags,n,l):
    # Leave Seoul crossing 06-0000029120 on its approach. Only replace the
    # last mesh span after the crossing and the three downhill exit spans.
    chain=mesh[0][3][:,:2];exit_path=mesh[10][3][:,:2]
    q=[stations(chain[-2:]),stations(np.array(tags[244399272][1])),stations(exit_path)]
    if len(chain)!=10 or len(exit_path)!=4:raise ValueError('Mesh revision')
    if g.LineString(q[1]).crosses(g.LineString(mesh[109][3][:,:2])) is False:raise ValueError('Check upper park walk')
    for a,b in zip(q,q[1:]):
        if math.dist(a[-1],b[0])>.025:raise ValueError('Seam mismatch')
    q[1][0]=q[0][-1];q[1][-1]=q[2][0]
    axes=[normals(v) for v in q]
    for a,b in zip(axes,axes[1:]):
        if a[-1]@b[0]<.97:raise ValueError('Check portal tangent')
        a[-1]=b[0]=unit(a[-1]+b[0])
    edge=5.21
    ds=[smooth(v) for v in q]
    cap=np.minimum.reduce([land(q[1]+r*axes[1]) for r in (-edge,0.,edge)])-5.82
    z=min(cap)
    lin=lambda d,a,b:a+(b-a)*d/d[-1]
    heights=[lin(ds[0],z-.37,z),np.full(len(q[1]),z),lin(ds[2],z,n['z'][346241])]
    if max(abs(np.diff(h)/np.diff(d)).max() for h,d in zip(heights,ds))>.085:raise ValueError('Approach grade')
    spans=[dict(way=k,q=q[i],normal=axes[i],z=heights[i],d=ds[i],kind=kind,edge=edge,width=9.6,
                one=True,lanes=3,limit=50,facility='')for i,(k,kind)in enumerate([(37399713,OPEN),(244399272,BORE),(244399271,OPEN)])]
    retired=[(0,2,0,9,9,*q[0][0],*q[0][-1],37399713),(0,2,10,1,3,*q[2][0],*q[2][-1],244399271)]
    cells,holes=opening_mesh(spans)
    if holes.intersection(g.LineString(q[1])).length>.015:raise ValueError('Park deck cut')
    packet=write_surfaces(spans,retired,cells)
    for i in range(3):
        eid=689345+i;j=346238+i
        if (int(l['way'][eid]),int(l['a'][eid]),int(l['b'][eid]),int(l['flags'][eid]))!=(244399271,j,j+1,28):raise ValueError('Exit changed')
        if not set(np.flatnonzero((l['a']==j)|(l['b']==j)))<={689345,689346,689347} or n[j]['signal']!=-1:raise ValueError('Additional branch')
        at=np.argmin(np.linalg.norm(q[2]-n['p'][j],axis=1))
        if math.dist(q[2][at],n['p'][j])>.02:raise ValueError('Exit moved')
        n['z'][j]=heights[2][at]
        l['flags'][eid]=92
    return spans,packet,dict(clearance_cover_m=round(float(min(cap)-z+5.82),3),approach_z=float(heights[0][0]),
        portal_z=float(z),exit_z=[float(v)for v in n['z'][346238:346241]],crossing='06-0000029120',
        inventory='Rejected an unrelated facility 960.45 m from this park passage. Height profile interpolated.',
        limits='A2 direction and distance checked along every section. MOCT coverage on the curved approach is incomplete. The tile carries three lanes through the merge, with two or fewer before it in surveyed sources.')

def extend(cache,mesh,tags,refs,atlas,survey,n,l,extra,edges,evidence,branches,previous):
    reviewed=inspect_links(cache,refs,tags)
    strips,packet,record=make_surfaces(mesh,tags,n,l)
    record['reviewed_turns']=reviewed
    origin=at=146459;end=346238
    for k,idx in zip(CHAIN,[164,34,0,None]):
        tag,pts=tags[k][:2];previous[str(k)]=tag
        p=np.array(pts);line=g.LineString(p)
        stats=atlas.check(tag,p)
        if not stats['links'] or any(t['speed_kmh']!=50 or t['name']!=tag['name']for t in stats['links']):raise ValueError(stats)
        lane_count=2 if k in CHAIN[:2]else 3
        if k!=37399713 and (stats['samples']!=stats['matched'] or stats['lanes']!=[lane_count]):raise ValueError(stats)
        s=np.linspace(.025,.975,max(5,math.ceil(line.length/3.)))*line.length
        pt=lambda x:g.get_coordinates(g.line_interpolate_point(line,x))
        d,_=survey.check(pt(s),unit(pt(s+1.)-pt(np.maximum(0.,s-1.))))
        if np.max(d)>6.:raise ValueError(('A2 direction',k))
        if idx!=None:
            w,f,lanes,xyz=mesh[idx];q=xyz[:,:2]
            if f!=12 or lanes!=lane_count or abs(w-3.2*lanes)>.02 or g.LineString(q).hausdorff_distance(line)>.03:
                raise ValueError(('Changed road',idx))
            z=land(q)
            if idx==0:
                # Ease the three penultimate vertices into a lower park
                # cutting. The zebra and its stop line stay at surface level.
                length=smooth(q[3:-1])
                z[3:-1]=z[3]+(record['approach_z']-z[3])*length/length[-1]
                record['adjusted']=[[*x,float(y)]for x,y in zip(q[3:-1],z[3:-1])]
                q=np.vstack([q[:-2],strips[0]['q']]);z=np.r_[z[:-2],strips[0]['z']]
        else:q=strips[1]['q'];z=strips[1]['z']
        if math.dist(q[0],n['p'][at] if at==origin else extra[at-len(n)][:2])>.025:raise ValueError('Snapped node')
        prev=at
        for j in range(1,len(q)):
            finish=k==CHAIN[-1] and j==len(q)-1
            dest=end if finish else len(n)+len(extra)
            if not finish:extra.append((*q[j],z[j]))
            flag=124 if idx is None else 92 if idx==0 and j>=9 else 28
            edges.append((at,dest,k,3.2*lane_count,50./3.6,flag,lane_count))
            at=dest
        lat,lon=coords(*line.centroid.coords[0])
        evidence.append(dict(direction='library',way=k,start=prev,end=at,length_m=round(line.length,3),original_mesh=idx,
            mesh_lanes=lane_count,level='park tunnel' if idx is None else 'approach' if idx==0 else 'surface',
            osm_nodes=refs[k],lat=lat,lon=lon,ngii_agree=int((d<=6.).sum()),ngii_samples=len(s),national=stats))
    if math.dist(q[-1],n['p'][at])>.025 or abs(n['z'][end]-z[-1])>.007:raise ValueError('Check exit')
    branches.append(dict(direction='library',origin=origin,entry=294855,additional_entry=293803,terminal=end,continuation=689345))
    return packet,record

