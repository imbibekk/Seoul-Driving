"""Hannam flyovers and the second Namsan 1 bore, part of the Samil overlay.

Verify source identity first. Use same-way tile vertices for both already
modelled bridge decks. A parallel line from the traffic register only checks
direction, class, lane count and location, it cannot become a new junction.
"""
from pathlib import Path
import json,math,struct
import numpy as np
import shapely as g
from connection_build import DB,land,smooth,unit,opening_mesh,write_surfaces,OPEN,BORE
from pilot_passages import normals,stations,National
from pilot_visitor_lanes import coords,digest
from pilot_rules import classify,EXCLUDED,UNCERTAIN

SOUTH=[1414486702,65103669,1414486701]
NORTH=[1414486700,233473661,279488901,135131177]
DECKS=[65103669,233473661]
ROAD_IDS=set(SOUTH+NORTH)
CONNECTIONS={65103536,438360328,135131180}
REF=DB.parents[1]/'Reference/Pilot'

def verify_its(xy,way,register):
    # MOCT_LINK 001 identifies flyovers. Some records start near the
    # physical merge, whereas OSM keeps the branches split a little longer.
    branch='south' if way in SOUTH else 'north'
    ids=['1020046900','1020046901'] if branch=='south' else ['1020020404','1020020407']
    merge=way==1414486700
    if merge:ids+=['1020013405','1020013407']
    features=[register[k] for k in ids]
    for record,_ in features:
        if record[5]!='0' or record[3]!=50:raise ValueError('Hannam speed or use changed')
        if record[0] in ids[:2] and record[1:3]!=[2,'삼일대로']:raise ValueError('Hannam deck changed')
    curve=g.LineString(xy)
    d=np.linspace(.02,.98,max(6,math.ceil(curve.length/4.)))*curve.length
    samples=g.line_interpolate_point(curve,d)
    heading=unit(g.get_coordinates(g.line_interpolate_point(curve,d+.1))-g.get_coordinates(samples))
    comparisons=[]
    for _,ref in features:
        at=g.line_locate_point(ref,samples)
        val=lambda s:g.get_coordinates(g.line_interpolate_point(ref,np.clip(s,0.,ref.length)))
        v=unit(val(at+1.)-val(at-1.))
        comparisons.append((g.distance(samples,ref),np.sum(v*heading,axis=1)))
    distance,dot=np.array(comparisons).transpose((1,0,2))
    nearest=np.argmin(distance+1000.*(dot<.91),axis=0)
    ix=(nearest,np.arange(len(d)))
    sep=distance[ix];align=dot[ix]
    if np.max(sep)>12.0 or np.min(align)<.91:raise ValueError((way,np.max(sep),np.min(align)))
    return dict(matched=len(d),samples=len(d),max_offset_m=round(float(np.max(sep)),2),
                min_alignment=round(float(np.min(align)),4),links=[ids[i]for i in sorted(set(nearest))])

def tube(tags,meshes,n):
    # All original tunnel vertices are retained. Additional stations exist
    # only to interpolate the lining, grade and lane, not to enable turns.
    q=[stations(meshes['2_3'][27][-1][:,:2]),
       stations(np.array(tags[135131177][1],dtype=float)),
       stations(n['p'][[348595,348596]])]
    for a,b in zip(q,q[1:]):
        if math.dist(a[-1],b[0])>.025:raise ValueError('Tunnel seam changed')
    q[1][0]=q[0][-1];q[1][-1]=q[2][0]
    axes=[normals(x) for x in q]
    for a,b in zip(axes,axes[1:]):
        if a[-1]@b[0]<.97:raise ValueError('Oblique portal')
        a[-1]=b[0]=unit(a[-1]+b[0])
    distance=[smooth(x) for x in q]
    edge=3.54
    cap=np.minimum.reduce([land(q[1]+r*axes[1]) for r in (-edge,0.,edge)])-5.72
    linear=lambda d,a,b:a+(b-a)*d/d[-1]
    z=linear(distance[1],cap[0],cap[-1])
    if (z>cap+.00001).any():raise ValueError('Insufficient tunnel cover')
    heights=[linear(distance[0],float(land(q[0][:1])[0]),z[0]),z,
             linear(distance[2],z[-1],n[348596]['z'])]
    grades=[float(np.abs(np.diff(h)/np.diff(d)).max())for h,d in zip(heights,distance)]
    if max(grades)>.095:raise ValueError('Approach too steep')
    strips=[]
    for k,(way,kind) in enumerate([(279488901,OPEN),(135131177,BORE),(135131180,OPEN)]):
        strips.append(dict(way=way,q=q[k],normal=axes[k],z=heights[k],d=distance[k],
                   kind=kind,edge=edge,width=6.4,one=True,lanes=2,limit=50,facility=''))
    retired=[(2,3,27,1,1,*q[0][0],*q[0][-1],279488901),
             (1,2,0,1,1,*q[2][0],*q[2][-1],135131180)]
    tiles,holes=opening_mesh(strips)
    if holes.intersection(g.LineString(q[1])).length>.01:raise ValueError('Portal overlaps bore')
    packet=write_surfaces(strips,retired,tiles)
    return strips,packet,dict(cover_m=round(float((cap+5.72-z).min()),3),
                               grades=[round(h,6)for h in grades],surface_packet_bytes=len(packet))

def extend(cache,official,meshes,tags,refs,n,l,extra,edges,evidence,branches,previous):
    if any(refs[x][-1]!=refs[y][0] for run in ([65103536]+SOUTH,[438360328]+NORTH+[135131180])for x,y in zip(run,run[1:])):
        raise ValueError('Expected shared OSM nodes')
    if n[348595]['signal']!=-1 or list(np.flatnonzero((l['a']==348595)|(l['b']==348595)))!=[691825]:
        raise ValueError('No longer an isolated entrance')
    if tuple(map(int,(l[691825]['a'],l[691825]['b'],l[691825]['way'])))!=(348595,348596,135131180):
        raise ValueError('North exit changed')
    # The final southbound shape point is an existing compiler tile split,
    # not an OSM junction. Check both halves and their shared source ID.
    if int(l[691900]['way'])!=1414486701 or int(l[691900]['a'])!=348659:
        raise ValueError('Unexpected tile boundary')
    bridges=json.loads((REF/'NationalBridges.json').read_bytes())['records']
    official_deck=next(t for t in bridges if t['row']==8700)
    if official_deck['name']!='한남1고가도로교' or official_deck['lanes']!=2 or official_deck['width_m']!=9.:
        raise ValueError('Revisit bridge inventory')
    register={r[0]:(r,g.from_wkb(w))for _,r,w in map(json.loads,(official/'roads.jsonl').open())
              if r[2] in ('삼일대로','한남대로')}
    strips,packet,profile=tube(tags,meshes,n)
    # One previously orphaned exit span meets the old surface again on
    # its next original vertex. No other link shares the adjusted height.
    n['z'][348595]=np.float32(strips[2]['z'][0])
    l['flags'][691825]=92
    profile.update(exit_node=348595,exit_edge=691825,exit_z=float(n['z'][348595]),bridge_record=official_deck)
    codes={1414486700:192,1414486701:193,1414486702:194,65103669:3,233473661:20,279488901:27}
    for direction,section,start,prev,end,nxt in [('outbound',SOUTH,348651,691891,348659,691900),
                                                ('inbound',NORTH,211643,425236,348595,691825)]:
        at=start
        last=n['p'][at]
        last_z=n['z'][at]
        for way in section:
            tag,points=tags[way][:2]
            previous[str(way)]=tag
            if tag.get('oneway')!='yes' or tag.get('name')!='삼일대로' or classify(tag)&(UNCERTAIN|EXCLUDED):
                raise ValueError(f'Review road access on {way}')
            if (tag.get('bridge')=='yes')!=(way in DECKS) or (tag.get('tunnel')=='yes')!=(way==135131177):
                raise ValueError('Changed grade')
            if way in (135131177,279488901):
                data=strips[int(way==135131177)]
                xy=data['q'];z=data['z']
            else:
                width,flags,lanes,xyz=meshes['2_3'][codes[way]]
                xy=xyz[:,:2]
                if flags!=(14 if way in DECKS else 12):raise ValueError('Tile level changed')
                if way==1414486700:
                    other=meshes['2_4'][194][-1]
                    if math.dist(other[-1,:2],xy[0])>.01:raise ValueError('North tile seam changed')
                    xy=np.vstack((other[:-1,:2],xy))
                if way==1414486701:
                    if math.dist(xy[-1],n['p'][348659])>.01:raise ValueError('South tile seam changed')
                    if math.dist(xy[-2],xy[-1])<.11:xy=np.vstack((xy[:-2],xy[-1]))
                z=xyz[:,2] if way in DECKS else land(xy)
            q=g.LineString(xy)
            expected=g.LineString(points)
            if way==1414486701:expected=g.intersection(expected,g.box(2000,3000,3000,4000))
            if q.hausdorff_distance(expected)>.04:raise ValueError(('Check mesh',way,q.hausdorff_distance(expected)))
            if math.dist(last,xy[0])>.023 or abs(last_z-z[0])>.055:raise ValueError(('Seam',way,last,last_z,z[0]))
            last,last_z=xy[-1],z[-1]
            if way==135131177:
                report=National(official).check(tag,xy)
                if report['structural']!=report['samples'] or report['lanes']!=[2]:raise ValueError('Check return bore')
            else:report=verify_its(xy,way,register)
            flag=30 if way in DECKS else 124 if way==135131177 else 92 if way==279488901 else 28
            depart=at
            for j in range(1,len(xy)):
                finish=way==section[-1] and j==len(xy)-1
                to=end if finish else len(n)+len(extra)
                if not finish:extra.append((*xy[j],z[j]))
                edges.append((at,to,way,6.4,50./3.6,flag,2))
                at=to
            lat,lon=coords(*q.centroid.coords[0])
            evidence.append(dict(direction=direction,way=way,start=depart,end=at,length_m=round(q.length,3),
                level='flyover' if way in DECKS else 'bore' if way==135131177 else 'approach',mesh_lanes=2,
                original_mesh=codes.get(way),lat=lat,lon=lon,osm_nodes=refs[way],national=report))
        if math.dist(last,n['p'][end])>.022 or abs(last_z-n['z'][end])>.03:raise ValueError('Unseated endpoint')
        branches.append(dict(direction=direction,origin=start,entry=prev,terminal=end,continuation=nxt))
    profile['data']={s:digest(REF/s)for s in ('NationalBridges.json','Passages.json')}
    return packet,profile
