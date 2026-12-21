"""Measure and repair vertical conflicts between OSM bridges and surface roads.

Input graph ends after --memorial. A bridge must have both a positive OSM
layer and a bridge tag and cross another mapped carriageway. Nothing in this
pass creates a junction or moves a road sideways. Road grades, pavement
thickness and clearance are modeled, never presented as field measurements.
"""
import argparse
from collections import defaultdict, Counter
import csv
import heapq
import json
from pathlib import Path
import struct

import numpy as np
import shapely as g

from connection_build import land, packed_roads
from pilot_rules import METRO, OUTPUT, graph, digest

# The bridge meshes have a 1.25 m underside and follow the same .137 m road
# datum. A modest surface allowance keeps the underside clear on mild grades.
GOAL = 4.5+1.25+.35
LIMIT = .093
BASE = 683589


def level(tag):
    try:
        return int(tag.get('layer','0'))
    except ValueError:
        return 0


def measure(nodes, edges, tags):
    a=nodes['p'][edges['a']]
    b=nodes['p'][edges['b']]
    f=edges['flags']
    lengths=np.linalg.norm(b-a,axis=1)
    single=(edges['a']<edges['b'])|((f&8)>0)
    at_surface={way for way,row in tags.items() if (row.get('tunnel','no')=='no' and row.get('bridge','no')=='no' and
                level(row)<=0 and row.get('highway') not in ('construction','proposed','pedestrian','cycleway'))}
    on_deck={way for way,row in tags.items() if row.get('bridge','no')!='no' and level(row)>0}
    valid=single&(f&(32|64|128)==0)
    # Include single-lane ramps. A 3.2 m branch below Gwangpyeong-ro
    # was missed by the earlier 4.3 m threshold even as the two adjacent
    # expressway lanes correctly received their own crossing checks.
    ground=np.flatnonzero(valid&(f&2==0)&(edges['width']>=3.15)&np.isin(edges['way'],list(at_surface)))
    upper=np.flatnonzero(valid&(f&2>0)&np.isin(edges['way'],list(on_deck))&(np.arange(len(f))<BASE))
    def lines(idx):
        return g.linestrings(np.stack((a[idx],b[idx]),axis=1))
    roads=lines(ground)
    bridges=lines(upper)
    i,j=g.STRtree(roads).query(bridges,predicate='crosses')
    # Edge crossings, never shared endpoints or collinear lane tapers.
    x,y=upper[i],ground[j]
    dots=np.abs(np.sum((b[x]-a[x])*(b[y]-a[y]),axis=1)/(lengths[x]*lengths[y]))
    keep=(dots<.96)&(edges['way'][x]!=edges['way'][y])
    i,j=i[keep],j[keep]
    xy=g.get_coordinates(g.intersection(bridges[i],roads[j]))
    top,low=upper[i],ground[j]
    t=np.linalg.norm(xy-a[top],axis=1)/lengths[top]
    terrain=land(xy)
    bottom=edges['a'][top]
    end=edges['b'][top]
    gap=nodes['z'][bottom]*(1.-t)+nodes['z'][end]*t-terrain
    # Never lift a ramp through a mapped surface crossing or alter a deck
    # involved in a second, independently graded flyover crossing.
    ramps={way for way,row in tags.items() if row['highway'] in
           ('trunk_link','motorway_link','primary_link','secondary_link','tertiary_link','motorway','trunk','primary','secondary','tertiary')
           and row.get('tunnel','no')=='no' and row.get('bridge','no')=='no' and level(row)>=0}
    # The short residential bridges over Wolgye-ro, Sagajeong-ro and
    # other through roads have short residential approaches on both
    # sides. Permit a degree-two continuation to the nearest fixed tie.
    # Keep every shared street junction, crossing and stop at grade.
    nearby=set(edges['a'][upper].tolist()+edges['b'][upper].tolist())
    local=np.flatnonzero(np.isin(edges['way'],[way for way,row in tags.items()
       if row['highway']=='residential' and not row.get('bridge') and level(row)==0
       and not row.get('tunnel')]))
    near=np.isin(edges['a'][local],list(nearby))|np.isin(edges['b'][local],list(nearby))
    candidates=local[near&(f[local]&8==0)&(lengths[local]<82)]
    ramps.update(edges['way'][candidates].tolist())
    movable=(np.arange(len(f))<BASE)&(f&(32|64|128)==0)
    slip=(f&2==0)&np.isin(edges['way'],list(ramps))&movable
    # Two-way streets need both directions of the same road to agree.
    # A fully bidirectional branch at a public junction is a fixed tie.
    slip[(f&8==0)&(edges['width']<5.5)]=False
    # West service loop at Seoul World Cup Stadium. This narrow
    # approach joins the raised ring beyond the south vehicle exit.
    # Only these six unbranched intervals may rise. Keep all junctions,
    # competing surface crossings, transit pins and deck tests below.
    # Mapping supports the level order, the actual deck height is unknown.
    ring=np.flatnonzero((edges['way']==1250121672)&movable&(f==0))
    if (len(ring)!=12 or set(edges['a'][ring])!={127253,*range(127326,127332)}
            or set(edges['b'][ring])!=set(edges['a'][ring])
            or np.any(np.abs(edges['width'][ring]-3.84)>.02)
            or np.sum((top==259072)&(low==259045))!=1
            or int(edges[259045]['way'])!=1250121671 or int(edges[259072]['way'])!=1250121673
            or int(edges[259072]['a'])!=127326):
        raise ValueError('Recheck the west stadium service approach')
    slip[ring]=True
    approach=np.flatnonzero(slip)
    # Do not elevate a surface crossing, curbside transit stop or the
    # public street at the end of a ramp. Bridges were already elevated.
    stops = [row for row in csv.DictReader((OUTPUT/'Origins.csv').open(encoding='utf-8-sig'))
             if row['type'] in ('bus','exit','bike')]
    pins = g.points([(float(row['x']),float(row['y'])) for row in stops])
    data=np.fromfile(METRO/'crossings.bin','<f4',offset=8).reshape(-1,9)
    origin,step=data[:,:2],data[:,2:4]
    # Account for a crossing extending over more than one carriageway.
    delta=np.stack((-step[:,1],step[:,0]),axis=1)*data[:,5:6]
    crossings=g.linestrings(np.stack((origin-delta,origin+delta),axis=1))
    approaches=lines(approach)
    for layer in (pins,crossings):
        row,col=g.STRtree(layer).query(approaches,predicate='dwithin',distance=15.)
        slip[approach[row[g.distance(approaches[row],layer[col])<edges['width'][approach[row]]*.5+1.8]]]=False
    # Long, uninterrupted through segments can serve as approaches if
    # their original terrain is close to the endpoint interpolation.
    long=approach[lengths[approach]>135]
    # The straight approaches to the two Gyeongbu Expressway
    # bridges over Seocho-daero extend well beyond 245 m without a
    # junction. Their surface follows the terrain beyond the landing.
    # Also allow the undivided 250.7 m Gwangpyeong-ro approach next
    # to Bundang-Suseo. No branch or crossing joins the span. The surface
    # road at the far end stays at its shared elevation.
    # Saimdang-ro and Hyoryeong-ro run underneath both carriageways
    # of Gyeongbu. The 311 m and 374 m segments descend along the
    # terrain away from each landing. Keep the adjacent 184 m and
    # 197 m southern approaches eligible up to the next mapped tie.
    # Only these stretches on these four ways qualify. All junction,
    # bus stop, crossing, vertical order and grade tests still apply.
    seocho=np.isin(edges['way'],[59054143,59054150,59054159,59054160])&(lengths>180.)&(lengths<375.)
    long_tie=np.isin(edges['way'],[522332649,59054157,59054163,59054167,660731154])&(lengths<610.)
    long_tie|=seocho
    slip[(lengths>245)&~long_tie]=False
    long=long[~long_tie[long]]
    for w in np.arange(.1,1.,.1):
        current=land(a[long]*(1.-w)+b[long]*w)
        chord=nodes['z'][edges['a'][long]]*(1.-w)+nodes['z'][edges['b'][long]]*w
        slip[long[np.abs(current-chord)>1.12]]=False
    # A bridge can end one or two vertices before a divided road splits
    # into a through lane and an unsignalised exit. A shared ramp landing
    # must keep the same height at its fork. Only propagate it while all
    # three arms are eligible and none is the lower side of a crossing.
    # At a fork, strip widths can overlap until well past the shared graph
    # vertex. Do not lift a surface ramp through its adjacent through lane.
    # Positive layers that converge at the same raised junction are already
    # mapped above ground. Preserve their continuous approach to that tie.
    levels={way:level(tag) for way,tag in tags.items()}
    directions=(b-a)/lengths[:,None]
    # A protected split between two divided ramps is a common profile.
    # Both arms must continue at the landing. They retain the same height
    # and the solver's normal grade cap, including at merges.
    ramp_join=slip.copy()
    for ends in (edges['a'], edges['b']):
        multi=np.bincount(ends,minlength=len(nodes))>1
        conflict=approach[multi[ends[approach]]]
        candidates=np.flatnonzero(np.isin(ends,ends[conflict]))
        grouped=defaultdict(list)
        for j in candidates:
            grouped[ends[j]].append(j)
        for k in conflict:
            # Wolgye-ro exits the Dongbu crossing onto a short shared
            # entry ramp. Its far end is fixed by the adjacent ramp,
            # not a second crossing. Keep the landing level at the fork.
            if edges[k]['way']==1479167830 and 56.<lengths[k]<57.:
                continue
            if any(k!=j and np.dot(directions[k],directions[j])>.88 and
                   not (ramp_join[j] and ramp_join[k]) and
                   not (levels[edges['way'][k]]>0 and
                        levels.get(edges['way'][j])==levels[edges['way'][k]]) for j in grouped[ends[k]]):
                slip[k]=False
    crossing,other=g.STRtree(roads).query(lines(approach),predicate='crosses')
    slip[approach[crossing]]=False
    high=np.flatnonzero((f&2>0)&single)
    c,d=g.STRtree(lines(high)).query(lines(high),predicate='crosses')
    # A three-level crossing may have a viaduct far above both lanes.
    # Permit the upper deck to rise. Bound both ends of a lower span by
    # the actual spare room at the intersection. All other deck pairs
    # stay fixed when their layers or order cannot be corroborated.
    under,over=high[c],high[d]
    pt=g.get_coordinates(g.intersection(lines(under),lines(over)))
    def projected(link):
        f=np.linalg.norm(pt-a[link],axis=1)/lengths[link]
        return nodes['z'][edges['a'][link]]*(1.-f)+nodes['z'][edges['b'][link]]*f
    clearance=projected(over)-projected(under)
    ordered=np.asarray([levels.get(u,0)<levels.get(v,0) for u,v in
                        zip(edges['way'][under],edges['way'][over])],dtype=bool)
    allowance=np.maximum(0.,np.where(ordered,clearance-GOAL,0.))
    # Both directed pairs are in the spatial join. On the higher deck
    # a positive increment increases the gap. For equal or uncertain
    # layers, preserve both grades. Keep the lower deck constrained.
    above=np.array([levels.get(u,0)>levels.get(v,0) and u in on_deck and v in on_deck
                    for u,v in zip(edges['way'][under],edges['way'][over])],dtype=bool)
    allowance[above]=6.35
    locked=np.full(len(nodes),6.35)
    for k in ('a','b'):
        np.minimum.at(locked,edges[k][under],allowance)
    # Protect publicly shared portals and downstream intersections.
    movable &= (((f&2)>0)&np.isin(edges['way'],list(on_deck)))|slip
    return top,low,xy,t,gap,lengths,movable,locked


def propagate(values,adjacency):
    # Dijkstra for the maximum attainable profile from any ground tie.
    heap=[(float(values[k]),k) for k in adjacency]
    heapq.heapify(heap)
    while heap:
        h,k=heapq.heappop(heap)
        if h>values[k]:
            continue
        for other,dh in adjacency[k].items():
            if h+dh<values[other]:
                values[other]=h+dh
                heapq.heappush(heap,(h+dh,other))
    return values


def solve(nodes,edges,measurement):
    top,low,xy,t,gap,lengths,movable,locked=measurement
    base=nodes['z']
    adjacency=defaultdict(dict)
    for k in np.flatnonzero(movable):
        a,b=int(edges[k]['a']),int(edges[k]['b'])
        # The short Cheongnyang overpass has an unusually short
        # approach at the housing entrance. Both ends stay anchored.
        grade=.108 if int(edges[k]['way']) in (470803539,379568696,379738968) else LIMIT
        dh=max(abs(base[b]-base[a]),lengths[k]*grade)
        adjacency[a][b]=dh
        adjacency[b][a]=dh
    anchored=np.ones(len(nodes),dtype=bool)
    branches=set(edges['a'][movable&(edges['flags']&8!=0)].tolist())|set(edges['b'][movable&(edges['flags']&8!=0)].tolist())
    for k in adjacency:
        if (len(adjacency[k])==2 or (len(adjacency[k])==3 and k in branches)) and nodes['signal'][k]<0:
            anchored[k]=False
    # The layer-1 approach into Yongsan station parking terminates
    # on the elevated deck. Its end has no street-level connection.
    # Every crossing, signal and regular dead end stays pinned.
    if not (len(nodes)>50102 and len(edges)>103751 and
            len(adjacency.get(50102,()))==1 and nodes['signal'][50102]<0 and
            np.linalg.norm(nodes[50102]['p']-[-1139.7,5043.4])<.2 and
            int(edges[103751]['way'])==622322702 and
            50102 in (int(edges[103751]['a']),int(edges[103751]['b']))):
        raise ValueError('Recheck the Yongsan parking entrance and its single tie')
    anchored[50102]=False
    anchored[edges['a'][~movable]]=True
    anchored[edges['b'][~movable]]=True
    anchored[locked<=.001]=True
    # An edge below a raised crossing remains at its mapped ground level.
    anchored[edges['a'][low]]=True
    anchored[edges['b'][low]]=True
    cap=propagate(base+np.where(anchored,0.,locked),adjacency)
    left,right=edges['a'][top],edges['b'][top]
    possible=gap+(cap[left]-base[left])*(1.-t)+(cap[right]-base[right])*t
    desired=base.copy()
    # A short deck may only be able to supply part of the separation.
    # Try the lower road independently, accounting for any gained here.
    limit=np.where(np.isin(edges['way'][top],[
        547353166,416753718,183521078,520932374,204778123,
        # Jeungga-ro, Hangaram-ro, Cheongnyang. The companion pass
        # checks the actual combined separation below the raised deck.
        516368432,65112827,470803539]),1.25,3.25)
    for i in np.flatnonzero((gap<GOAL-.05)&(possible>gap+.15)&(possible>=limit)):
        k=top[i]
        if not movable[k]:
            continue
        a,b=int(left[i]),int(right[i])
        # Raise both ends of the bracketing segment without flattening the
        # terrain. Reallocate only if one end is constrained by a fixed tie.
        delta=GOAL-gap[i]
        ha,hb=min(base[a]+delta,cap[a]),min(base[b]+delta,cap[b])
        short=delta-(ha-base[a])*(1.-t[i])-(hb-base[b])*t[i]
        if short>.001:
            if ha==cap[a]:
                hb=min(cap[b],hb+short/max(1.e-5,t[i]))
            else:
                ha=min(cap[a],ha+short/max(1.e-5,1.-t[i]))
        desired[a]=max(desired[a],ha)
        desired[b]=max(desired[b],hb)
    final=-propagate(-desired,adjacency)
    final=np.maximum(base,np.minimum(cap,final))
    # Two descending carriageways can follow the same slab for the first
    # metres after a split. Do not send a short link to ground level while
    # the through lane still occupies the same space several metres up.
    # Carry the higher plane into the narrower arm, subject to all ties and
    # slope caps. No horizontal shape or driving permission changes.
    joins=defaultdict(list)
    for k in np.flatnonzero(movable&(edges['flags']&8!=0)):
        a,b=int(edges[k]['a']),int(edges[k]['b'])
        for u,v,side in ((a,b,0),(b,a,1)):
            if final[u]-base[u]>.35 and len(adjacency[u])==3:
                joins[u,side].append((lengths[k],v,k))
    for (u,side),arms in joins.items():
        if len(arms)!=2:
            continue
        (short,v,i),(long,w,j)=sorted(arms)
        if short>60. or final[v]>=final[u] or min(cap[v]-final[v],final[u]-base[u])<.06:
            continue
        a=nodes['p'][v]-nodes['p'][u]
        b=nodes['p'][w]-nodes['p'][u]
        ratio=(a@b)/(long*long)
        if ratio<=0. or np.linalg.norm(a-b*ratio)>(edges[i]['width']+edges[j]['width'])*.5:
            continue
        other=final[u]+(final[w]-final[u])*ratio
        desired[v]=max(desired[v],min(cap[v],other))
    final=np.minimum(cap,-propagate(-desired,adjacency))
    assert np.max(np.abs(final[anchored]-base[anchored]))<1.e-6
    after=gap+(final[left]-base[left])*(1.-t)+(final[right]-base[right])*t
    return final,after,anchored

def omok_landing(nodes,edges,tags,final):
    # The old importer put an independent triangular hump on each arm.
    # Both arms use the same layer and share the landing of Omok Bridge.
    # The north/south through road goes under Omok-ro on a different axis.
    # Project the shared paved area onto the through deck. Only lower interior
    # link vertices with no junction and no independent roadway underneath.
    links=(276658985,276658986)
    road=1412734791
    ids=np.flatnonzero(edges['way']==road)
    sides=np.flatnonzero(np.isin(edges['way'],links))
    if len(ids)!=4 or any(level(tags[k])!=1 or tags[k].get('bridge')!='yes' for k in (*links,road)):
        raise ValueError('Recheck Omok surface layers')
    along=np.flatnonzero((edges['way']==links[0])&np.isin(edges['b'],edges['a'][ids]))
    if len(along)!=1:
        raise ValueError('Missing shared deck')
    root=int(edges['b'][along[0]])
    others=set(map(int,edges['b'][ids]))-{root}
    end=max(others,key=lambda v:np.linalg.norm(nodes['p'][v]-nodes['p'][root]))
    p=nodes['p'][root]
    d=nodes['p'][end]-p
    positions=nodes['p']
    box=(np.linalg.norm(positions[edges['a']]-p,axis=1)<120)|(np.linalg.norm(positions[edges['b']]-p,axis=1)<120)
    nearby=np.flatnonzero(box&(~np.isin(edges['way'],links)))
    outside=set(map(int,edges['a'][nearby]))|set(map(int,edges['b'][nearby]))
    def paths(group):
        return g.linestrings(np.stack([positions[edges['a'][group]],positions[edges['b'][group]]],axis=1))
    if g.STRtree(paths(nearby)).query(paths(sides),predicate='crosses').size:
        raise ValueError('Recheck grade separation on Omok arms')
    ids=sorted((set(map(int,edges['a'][sides]))|set(map(int,edges['b'][sides])))-outside)
    if len(ids)!=len(sides)-2 or np.any(nodes['signal'][ids]>=0):
        raise ValueError('Unexpected branch at Omok')
    t=np.clip((positions[ids]-p)@d/(d@d),0.,1.)
    terrain=land(positions[ids])
    relative=final[root]-land(p)
    z=terrain+relative*(1.-t)
    if np.max(final[ids]-z)>4.1 or np.any(z>final[ids]):
        raise ValueError('Recheck landing elevation')
    final[ids]=z
    return dict(way=list(links),osmid_main=road,arm_vertices=len(ids),location='오목교 서단',
                modeled='Continue the declining landing across its adjacent single-lane arms. Existing ramp centre lines and portal vertices retained.')


def key(way, p, q):
    # Both inputs were exported from the same float32 records. Keep the
    # original OSM ID in the key so coincident levels never swap profiles.
    return (int(way), np.asarray([*p,*q],dtype='<f4').tobytes())


def tile_spans(atlas,nodes,edges,affected):
    index = defaultdict(list)
    selected=set(map(int,edges['way'][affected]))
    for k in affected:
        e=edges[k]
        a,b=nodes['p'][[e['a'],e['b']]]
        index[key(e['way'],a,b)].append((int(k),False))
        index[key(e['way'],b,a)].append((int(k),True))
    packed={}
    covered=set()
    output=[]
    for row in atlas.open():
        values=json.loads(row)
        tile,road,way,width,lanes,speed,flags=values[:7]
        if way not in selected or flags&1:
            continue
        if tile not in packed:
            packed[tile]=packed_roads(tile)
        pts=packed[tile][road]
        for j,(a,b) in enumerate(zip(pts,pts[1:]),1):
            active=index.get(key(way,a,b))
            if not active:
                continue
            k,reverse=active[0]
            output.append((*map(int,tile.split('_')),road,j,-k-1 if reverse else k))
            covered.update(x for x,_ in active)
    return sorted(output),set(map(int,affected))-covered


def build(cache,atlas,out):
    nodes,edges=graph(cache)
    tags={int(k):v for k,v in json.loads((cache/'matched.json').read_bytes()).items()}
    measurement=measure(nodes,edges,tags)
    top,low,xy,t,gap,lengths,movable,locked=measurement
    # A vertex participating in a road that the compiled renderer cannot
    # identify is a fixed tie. Recompute from scratch without that segment.
    for attempt in range(4):
        raised,after,anchored=solve(nodes,edges,measurement)
        landing=omok_landing(nodes,edges,tags,raised)
        changed=np.abs(raised-nodes['z'])>.001
        affected=np.flatnonzero(changed[edges['a']]|changed[edges['b']])
        assert np.all(movable[affected])
        spans,missing=tile_spans(atlas,nodes,edges,affected)
        print('Survey',len(top),'low',int(np.sum(gap<GOAL-.05)),'vertices',int(changed.sum()),
              'segments',len(affected),'tile spans',len(spans),'unbound',len(missing))
        if not missing:
            break
        movable[list(missing)]=False
    if missing:
        raise ValueError('Deck patch would not match rendering')
    raised[~changed]=nodes['z'][~changed]
    updated=np.flatnonzero(changed)
    if out:
        out.mkdir(exist_ok=True,parents=True)
    payload=bytearray(struct.pack('<6I',0x314b4450,len(nodes),len(edges),len(updated),len(affected),len(spans)))
    for j in updated:
        payload.extend(struct.pack('<i4f',j,*nodes['p'][j],nodes['z'][j],raised[j]))
    for k in affected:
        arc=edges[k]
        payload.extend(struct.pack('<iiiQ',k,arc['a'],arc['b'],arc['way']))
    for row in spans:
        payload.extend(struct.pack('<5i',*row))
    binary=(out or METRO)/'PilotDecks.bin'
    binary.write_bytes(payload)
    metrics=out or OUTPUT
    report=metrics/'Decks.csv'
    status=Counter()
    with report.open('w',encoding='utf-8-sig',newline='') as stream:
        writer=csv.writer(stream)
        writer.writerow('upper lower bridge_way bridge_name osm_layer lower_way lower_name east south original_m modeled_m status'.split())
        for i in np.argsort(top,kind='stable'):
            k,j=int(top[i]),int(low[i])
            u,v=int(edges[k]['way']),int(edges[j]['way'])
            style='existing' if gap[i]>=5.75 else 'constrained'
            if after[i]>gap[i]+.01:
                style='raised' if after[i]>=5.75 else 'partial'
            status[style]+=1
            if u==203973729:
                print(k,j,style,round(gap[i],3),round(after[i],3))
            writer.writerow([k,j,u,tags[u].get('name',''),level(tags[u]),v,tags[v].get('name',''),
                             *xy[i].round(3),round(float(gap[i]),3),round(float(after[i]),3),style])
    print(status)
    summary=dict(landing=landing,source='OSM bridge and positive layer + mapped non-bridge road on layer 0 or below (no covered tunnels). Nonparallel crossings without shared endpoints.',
                 note='Modeled road surface differences at centreline crossings. Design benchmark only. No measured clearance is implied.',
                 standard='https://www.law.go.kr/LSW/lsLinkCommonInfo.do?lsJoLnkSeq=1024181417',
                 target_m=GOAL,nominal_underside_m=1.25,nominal_slope_limit=LIMIT,
                 status=dict(status),nodes=len(updated),directed_edges=len(affected),mesh_spans=len(spans),
                 mesh_sha256=digest(binary),graph_input_sha256=digest(cache/'graph.bin'),crossings_sha256=digest(report))
    (metrics/'Decks.json').write_text(json.dumps(summary,indent=1)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('cache',type=Path)
    p.add_argument('atlas',type=Path,help='roads.jsonl with the same tile and road ordinals')
    p.add_argument('--scratch',type=Path)
    args=p.parse_args()
    build(args.cache,args.atlas,args.scratch)
