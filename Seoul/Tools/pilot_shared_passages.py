"""Add independently corroborated, two-way Seoul tunnel connections.

Keep the original atlas/network IDs and only join at shared PBF nodes. A
directional road match can support the lane count, never the elevation.
The numerical sections below are game terrain fits, not surveyed levels.
"""
from __future__ import annotations

import argparse
import csv
import hashlib
import json
import math
import struct
from collections import defaultdict,Counter
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
METRO=ROOT/'Content/Metro'
REF=ROOT/'Reference/Pilot'
BINS=('PilotShared.bin','PilotBanks.bin','PilotVaults.bin')
RECORD='SharedPassages.json'

# OSM way, kind, two existing endpoints. Never connect the closest pair by distance.
# Intermediate levels are offsets from the chord joining the ground ties.
# Stations are in metres, with -1 denoting the far portal.
SECTIONS={
    97937000: ('arch',(113987,113988),[(0,-5.55),(96,-4.00),(240,-1.30),(-1,0)]),
    199637113: ('arch',(334197,334223),[(0,0),(81,-2.52),(143,-2.50),(-1,0)]),
    380240545: ('arch',(243079,241570),[(0,0),(107,-5.40),(206,-5.30),(628,-1.72),(-1,0)]),
    414842971: ('rail',(314587,314697),[(0,0),(82,-5.84),(121,-5.84),(-1,0)]),
    468219628: ('rail',(313832,313626),[(0,0),(-1,0)]),
    536369056: ('arch',(205798,205142),[(0,0),(72,-2.41),(-1,-6.04)]),
    776660278: ('arch',(19982,19973),[(0,-3.76),(55,-3.13),(77,-2.54),(-1,0)]),
    801008454: ('rail',(314600,314601),[(0,-4.94),(30,-6.32),(48,-6.22),(-1,0)]),
}
# Only these graph edges are to be re-graded. Paired opposite directions
# keep their existing lanes, longitudinal alignment, and traffic eligibility.
APPROACHES={
    97937000:[(232137,232139)],
    536369056:[(411627,411628),(411629,413452)],
    776660278:[(42771,42773),(42774,42775)],
    801008454:[(630682,631589)],
}
# The game road datum is interpolated at the tile split, not a real junction.
# The 50 m DEM places a 17% ramp on Sinjeong-ro. Ease the 44.5 m approach
# into the west portal at 8.6%, keeping the ordinary street west of the
# tile boundary and the surveyed XY positions on both sides unchanged.
TRANSITION={205143:71.14,19981:10.88}
BORE_GRADE=.081
RAMP_GRADE=.103


def sha(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f,'sha256').hexdigest()


def read(path):
    return json.loads(path.read_bytes())


def need(test,why):
    if not test:raise ValueError(why)


def rail_source(pbf,out):
    import osmium
    class Rail(osmium.SimpleHandler):
        def __init__(self):
            super().__init__()
            self.lines=[]
        def way(self,w):
            if (w.tags.get('railway') not in ('rail','light_rail','tram','monorail','subway') or
                    w.tags.get('tunnel')=='yes'):return
            if not all(n.location.valid() for n in w.nodes):return
            pts=[[round((n.lon-126.977)*111320*math.cos(math.radians(37.574)),3),
                  round((37.574-n.lat)*111320,3)] for n in w.nodes]
            if len(pts)<2:return
            fields={k:w.tags[k] for k in ('name','railway','bridge','layer','service') if k in w.tags}
            self.lines.append([w.id,fields,pts])
    handler=Rail()
    handler.apply_file(str(pbf),locations=True)
    out.write_text(json.dumps(dict(osm=sha(pbf),tracks=handler.lines),ensure_ascii=False)+'\n')


def line_segments(points,pitch=3.65):
    import numpy as np
    out=[points[0]]
    for a,b in zip(points,points[1:]):
        count=math.ceil(np.linalg.norm(b-a)/pitch)
        out.extend(np.linspace(a,b,count+1)[1:])
    return np.array(out)


def survey(cache,base,rail,its,inventory):
    from pilot_passages import Inventory,National,one
    from pilot_rules import graph,classify,EXCLUDED,UNCERTAIN
    import shapely as g
    import numpy as np
    nodes,links=graph(base)
    known=set(links['way'].tolist())
    ban={way for _,_,_,v in read(cache/'tags.json')['barriers'].values() for way in v}
    survey=read(rail)
    need(survey['osm']==read(REF/'Rules.json')['osm_sha256'],'Rail data from another import')
    rails=survey['tracks']
    railway=g.STRtree([g.LineString(v[-1])for v in rails])
    geometry=nodes['p']
    city=g.STRtree(g.points(geometry))
    records={}
    for k,t,xy in map(json.loads,(cache/'ways.jsonl').open()):
        if (k in known or k in ban or t.get('tunnel')!='yes' or one(t) or
            t.get('oneway:motor_vehicle',t.get('oneway','no')) not in ('no','false','0') or
            t['highway'] not in ('primary','secondary','tertiary','residential','unclassified') or
            classify(t)&(EXCLUDED|UNCERTAIN) or len(xy)<2):
            continue
        path=g.LineString(xy)
        if not path.is_simple or path.length<12.:continue
        ends=[]
        for pt in [xy[0],xy[-1]]:
            candidates=city.query(g.Point(pt),predicate='dwithin',distance=.028)
            if len(candidates)!=1:break
            ends.append(int(candidates[0]))
        if len(set(ends))!=2:continue
        records[k]=dict(way=k,ends=ends,tags=t,points=xy,length_m=round(path.length,3))
    keys={i for r in records.values() for i in r['ends']}
    by_node=defaultdict(lambda:[set(),set()])
    neighbors=set()
    for a,b,w in zip(links['a'].tolist(),links['b'].tolist(),links['way'].tolist()):
        if a in keys:by_node[a][0].add(w);neighbors.add(w)
        if b in keys:by_node[b][1].add(w);neighbors.add(w)
    refs={}
    for k,row in map(json.loads,(cache/'refs.jsonl').open()):
        if k in neighbors or k in records:refs[k]=row
    national=National(its)
    register=Inventory(inventory)
    audited=[]
    for k,row in sorted(records.items()):
        ref=refs[k]
        if len(ref)!=len(row['points']):continue
        joins=[]
        for node,pin in zip(row['ends'],[ref[0],ref[-1]]):
            outgoing,incoming=by_node[node]
            take=lambda arms:sorted(t for t in arms if pin in refs.get(t,()))
            a,b=take(outgoing),take(incoming)
            if not a or not b:break
            joins.append(dict(node=node,osm_node=pin,incoming=b,outgoing=a))
        if len(joins)!=2:continue
        coords=np.array(row['points'])
        query=g.LineString(coords)
        tests=[national.check(row['tags'],xy)for xy in (coords,coords[::-1])]
        supported=all(len(x['lanes'])==1 and x['matched']>=x['samples']*.78 for x in tests)
        crossings=[]
        for i in sorted(railway.query(query,predicate='intersects')):
            way,tags,points=rails[i]
            hit=g.intersection(query,railway.geometries[i])
            if hit.geom_type=='Point':
                crossings.append(dict(rail=way,tags=tags,at_m=round(query.project(hit),3)))
        national_record=register.nearby(coords)
        # A nearest result may refer to a different facility. In particular
        # the listed Dongbu underpass is not evidence for Seokgwan.
        compatible=(national_record['gap_m']<26. and national_record['alignment']>.977 and
                    abs(national_record['length_m']-query.length)<=max(31.,.16*query.length))
        record=national_record if compatible else None
        decision='unconfirmed directions'
        if supported:
            decision='approach or vertical separation pending review'
        if k in SECTIONS:
            decision='modeled'
            kind,expected,controls=SECTIONS[k]
            need(supported and tuple(row['ends'])==expected,f'Changed portal or probe {k}')
            need(tests[0]['lanes']==tests[1]['lanes'],f'Asymmetric lane count {k}')
            lanes=2*tests[0]['lanes'][0]
            need(all(v['structural']>=.77*v['samples']for v in tests) or
                 (k==468219628 and len(crossings)==4 and
                  all(v['matched']>=.8*v['samples'] for v in tests) and
                  all(link['name']==row['tags']['name'] for v in tests for link in v['links']) and
                  all(v['tags'].get('layer')=='1' for v in crossings)),f'Missing grade evidence {k}')
            speeds={int(item['speed_kmh']) for v in tests for item in v['links']}
            need(len(speeds)==1 and min(speeds) in range(20,81),f'Conflicting posted speeds {k}')
            need(int(row['tags'].get('lanes',lanes))==lanes and
                 (record is None or record['lanes']==lanes),f'Conflicting lane counts {k}')
            need((kind=='arch' and record and record['kind']=='도로터널') or
                 (kind=='rail' and len(crossings)>=2),f'Missing crossing or inventory {k}')
            row.update(lanes=lanes,speed_kmh=min(speeds),kind=kind)
        row.update(anchors=joins,refs=ref,its=tests,molit=record,rail=crossings,
                   decision=decision,both_directions=supported)
        audited.append(row)
    need({r['way'] for r in audited if r['decision']=='modeled'}==set(SECTIONS),
         f"Some requested ways have no shared node proof: {set(SECTIONS)-{r['way']for r in audited}}")
    return audited

def build(cache,base,records,roads,folder):
    import numpy as np
    import shapely as g
    from pilot_passages import graph,normals
    from connection_build import land,OPEN,BORE,RAIL,opening_mesh,write_surfaces,smooth
    n,e=graph(base)
    # Every replaced surface is keyed by the original tile, way and
    # segment, with both endpoints checked again at game load time.
    originals=defaultdict(list)
    search={910060853}|{int(e[a]['way']) for app in APPROACHES.values() for a,b in app}
    for line in roads.open('rb'):
        if int(line.split(b',',3)[2]) not in search:continue
        tile,i,way,width,lanes,_,flags,_,_,pts=json.loads(line)
        for j,(p,q) in enumerate(zip(pts,pts[1:]),1):
            originals[way].append((*map(int,tile.split('_')),i,j,j,*p,*q,way))
    extra=[]
    additions=[]
    patches=[]
    strips=[]
    retired=[]
    cuts=[]
    adjusted=dict(TRANSITION)
    rows=[r for r in records if r['decision']=='modeled']
    for row in rows:
        way=row['way']
        controls=SECTIONS[way][2]
        a,b=row['ends']
        for node,dz in [(a,controls[0][1]),(b,controls[-1][1])]:
            if dz:
                need(n[node]['signal']==-1,'Lowering a junction is not allowed')
                adjusted[node]=n[node]['z']+dz

    def height(node):
        return float(adjusted.get(node,n[node]['z']))
    def strip(way,kind,q,z,lanes,width,speed):
        d=smooth(q)
        grade=np.max(abs(np.diff(z)/np.diff(d)))
        need(grade<(RAMP_GRADE if kind==OPEN else BORE_GRADE),f'Unsupported grade {way} {grade:.4f}')
        section=dict(way=way,kind=kind,q=q,z=z,d=d,normal=normals(q),facility='',
                     lanes=lanes,limit=speed,one=False,width=width,
                     edge=width*.5+(.47 if kind==OPEN else .64 if kind==RAIL else .77))
        strips.append(section)
        # Clip the same triangular terrain cells as the game. At a portal
        # a 50 m DEM often runs through the ceiling. Only remove triangles
        # where the soil would intersect the road interior. Keep the hill
        # and any distinct surface streets over the middle of the bore.
        if kind==OPEN:
            cuts.append(section)
        else:
            levels=np.stack([land(q+section['normal']*x*section['edge']) for x in (-1.,-.5,0.,.5,1.)])
            inside=levels.min(axis=0)<z+4.95
            cut=inside[:-1]|inside[1:]
            singles=np.flatnonzero(np.diff(np.r_[False,cut,False].astype(int))).reshape(-1,2)
            for i,j in singles:
                part=dict(section,kind=OPEN)
                for key in ('q','normal','z','d'):part[key]=part[key][i:j+1]
                cuts.append(part)
        return round(float(grade),5)
    for r in rows:
        way=r['way']
        a,b=r['ends']
        design,endpoints,controls=SECTIONS[way]
        path=np.array(r['points'])
        need(max(np.linalg.norm(path[[0,-1]]-n['p'][[a,b]],axis=1))<.029,'Portal location mismatch')
        path[[0,-1]]=n['p'][[a,b]]
        points=line_segments(path)
        d=smooth(points)
        z=np.linspace(0.,1.,len(points))
        chord=n[a]['z']+(n[b]['z']-n[a]['z'])*d/d[-1]
        stations=np.array([t if t>=0 else d[-1] for t,dz in controls])
        need(np.all(np.diff(stations)>0.),'Out-of-order height constraints')
        z=chord+np.interp(d,stations,[dz for t,dz in controls])
        # Round vertical breaks with a short moving window, preserving
        # exact portal heights. The road centreline stays on its OSM way.
        for _ in range(3):
            z[1:-1]=.25*z[:-2]+.50*z[1:-1]+.25*z[2:]
        lanes=r['lanes']
        speed=r['speed_kmh']
        width=3.2*lanes
        start=len(extra)+len(n)
        ids=[a]+list(range(start,start+len(points)-2))+[b]
        extra.extend((*p,h)for p,h in zip(points[1:-1],z[1:-1]))
        prop=64|32|16|4
        for i,j in zip(ids,ids[1:]):
            for origin,dest in ((i,j),(j,i)):
                additions.append((origin,dest,width,speed/3.6,prop,lanes,way))
        r.update(max_grade=strip(way,BORE if design=='arch' else RAIL,points,z,lanes,width,speed),
                 portals_m=[round(float(x),3) for x in z[[0,-1]]],
                 controls=controls,modeled_width_m=width,count=len(ids),
                 new_nodes=[start,start+len(points)-3],strip=len(strips)-1,approaches=[])
        for edge,other in APPROACHES.get(way,()):
            link=e[edge]
            x,y,tag=map(int,(link['a'],link['b'],link['way']))
            need(all(e[other][f]==link[f]for f in ('way','lanes','flags','width')) and
                 e[other]['a']==y and e[other]['b']==x and not link['flags']&(2|8|32|64|128),
                 'Inexact reverse approach')
            tie=n['p'][[x,y]]
            matches=[s for s in originals[tag] if
                     np.max(np.abs(np.array(s[5:9]).reshape(2,2)-tie))<.02]
            need(len(matches)==1,f'Missing replacement for {way}, {tag} at {tie.tolist()}')
            retired.append(matches[0])
            q=line_segments(tie)
            zh=np.linspace(height(x),height(y),len(q))
            line_width=float(link['width'])
            lane_count=int(link['lanes'])
            grade=strip(tag,OPEN,q,zh,lane_count,line_width,round(float(link['speed'])*3.6))
            r['approaches'].append(dict(edges=[edge,other],way=tag,tile=matches[0],
                    levels_m=[round(float(v),3)for v in zh[[0,-1]]],max_grade=grade,strip=len(strips)-1))
            for k,i,j in [(edge,x,y),(other,y,x)]:
                patches.append((k,i,j,tag,height(i),height(j),line_width,lane_count,
                                [(h/(len(q)-1),float(v))for h,v in enumerate(
                                    zh[1:-1] if k==edge else zh[-2:0:-1],1)]))
    # The eastbound slip lane has merged into the main pavement at the
    # tile cut, before its explicit OSM junction. It must share the grade
    # of the overlapping three-lane direction. Preserve the directed link.
    connector=686860
    link=e[connector]
    need((link['way'],link['a'],link['b'],link['flags'])==(910060853,343893,19981,24),
         'Sinjeong slip lane no longer matches')
    target=next(r for r in rows if r['way']==776660278)
    approach=target['approaches'][0]
    lane=strips[approach['strip']]
    line=g.LineString(lane['q'])
    tie=n['p'][[343893,19981]]
    models=[a for a in originals[910060853] if
            np.max(np.abs(np.array(a[5:9]).reshape(2,2)-tie))<.02]
    need(len(models)==1 and line.buffer(lane['width']*.5-1.6).covers(g.LineString(tie)),
         'Slip lane outside the common carriageway')
    retired.append(models[0])
    adjusted[343893]=height(19980)
    ramp=line_segments(tie)
    run=g.line_locate_point(line,g.points(ramp))
    zs=np.interp(run,lane['d'],lane['z'])
    zs[0]=height(343893)
    grade=float(np.max(np.abs(np.diff(zs)/np.diff(smooth(ramp)))))
    need(grade<RAMP_GRADE and abs(zs[-1]-height(19981))<.001,'Unmatched slip lane grade')
    patches.append((connector,343893,19981,910060853,height(343893),height(19981),3.2,1,
                    [(i/(len(zs)-1),float(v))for i,v in enumerate(zs[1:-1],1)]))
    target['merge']=dict(edge=connector,way=910060853,ends=[343893,19981],tile=models[0],
                         lanes=1,modeled_width_m=3.2,strip=approach['strip'],max_grade=round(grade,5),
                         levels_m=[round(height(j),3)for j in (343893,19981)])
    # A road's end plane is shared by the preceding ramp. On a bend a
    # separate normal at each end leaves a triangular gap at the outside
    # lane, even though both centreline endpoints have exactly the same ID.
    # The clipped-terrain slices above use views of these normal arrays.
    for r in rows:
        ties=defaultdict(list)
        chain=[(r['strip'],r['ends'])]
        for item in r['approaches']:
            link=e[item['edges'][0]]
            chain.append((item['strip'],[int(link['a']),int(link['b'])]))
        for index,endpoints in chain:
            for j,key in zip((0,-1),endpoints):
                ties[key].append((index,j))
        shared=[]
        for key,pins in ties.items():
            if len(pins)==1:continue
            need(len(pins)==2,'Unexpected junction inside a graded approach')
            (i,a),(j,b)=pins
            left,right=strips[i],strips[j]
            need(np.linalg.norm(left['q'][a]-right['q'][b])<.002 and
                 abs(left['z'][a]-right['z'][b])<.002,'Broken landing')
            sign=-1 if a==b else 1
            first=left['normal'][a]
            other=right['normal'][b]*sign
            need(first@other>.96,'Portal bends too sharply')
            bisector=(first+other)/np.linalg.norm(first+other)
            left['normal'][a]=bisector
            right['normal'][b]=bisector*sign
            shared.append(dict(node=key,left=i,right=j,normal=list(map(float,bisector))))
        need(len(shared)==len(r['approaches']),'Unmatched ramp')
        r['ties']=shared
    # A physical connection is never generated at a grade-separated
    # crossover. Require headroom under every independently mapped lane.
    a,b=n['p'][e['a']],n['p'][e['b']]
    lines=g.linestrings(np.stack((a,b),axis=1))
    tree=g.STRtree(lines)
    edits={v[0] for v in patches}
    touched=set(np.flatnonzero(np.isin(e['a'],list(adjusted))|np.isin(e['b'],list(adjusted))))
    need(touched==edits,'Independent street affected by a lowered approach')
    for r in rows:
        body=strips[r['strip']]
        path=g.LineString(body['q'])
        overhead=[]
        for k in sorted(tree.query(path,predicate='intersects')):
            arc=e[k]
            if k in edits or arc['a'] in r['ends'] or arc['b'] in r['ends']:continue
            pt=lines[k].intersection(path)
            need(pt.geom_type=='Point','Ambiguous underpass crossing')
            s=path.project(pt)
            if min(path.length-s,s)<.04:continue
            z=float(np.interp(s,body['d'],body['z']))
            need(not arc['flags']&(2|32|64),'Conflict with another layer')
            gap=float(land(g.get_coordinates(pt))[0]-z)
            need(gap>=5.24,f"Not enough room at {r['way']} crossing {k} ({gap:.2f} m)")
            overhead.append(dict(edge=int(k),way=int(arc['way']),at_m=round(s,3),gap_m=round(gap,3)))
        r['crossing_roads']=overhead

    tiles,opening=opening_mesh(cuts)
    links=bytearray(struct.pack('<5i',0x3158504c,len(n),len(e),len(extra),len(additions)))
    for pt in extra:links.extend(struct.pack('<3f',*pt))
    ids=defaultdict(list)
    for index,entry in enumerate(sorted(additions),len(e)):
        ids[entry[-1]].append(index)
        links.extend(struct.pack('<iiffiiQ',*entry))
    for r in rows:r['edges']=ids[r['way']]
    grades=bytearray(struct.pack('<4I',0x31525750,len(n),len(e),len(patches)))
    for item in sorted(patches):
        grades.extend(struct.pack('<iiiQfffii',*item[:-1],len(item[-1])))
        for sample in item[-1]:grades.extend(struct.pack('<ff',*sample))
    packet=write_surfaces(strips,retired,tiles)
    folder.mkdir(exist_ok=True,parents=True)
    for name,blob in zip(BINS,(links,grades,packet)):(folder/name).write_bytes(blob)
    return dict(base_graph=sha(base/'graph.bin'),roads=sha(roads),source_nodes=len(n),source_edges=len(e),
                added_nodes=len(extra),added_edges=len(additions),revised=len(patches),
                strips=len(strips),areas=len(tiles),cells=sum(len(i['cells'])for i in tiles.values()),
                facilities=rows,files={name:sha(folder/name)for name in BINS})

def pathways(r):
    first,last=r['new_nodes']
    a,b=r['ends']
    nodes=[a,*range(first,last+1),b]
    need(len(nodes)==r['count'] and len(set(nodes))==len(nodes),'Corrupt section')
    return nodes


def read_pairs(doc,folder):
    """Trace every packed arc in both directions. Do not infer a reverse
    link from a street name, a neighboring coordinate or a route result.
    """
    raw=(folder/BINS[0]).read_bytes()
    header=struct.unpack_from('<5i',raw)
    n,m,dn,dm=(doc[k] for k in ('source_nodes','source_edges','added_nodes','added_edges'))
    need(header==(0x3158504c,n,m,dn,dm) and len(raw)==20+12*dn+32*dm,'Truncated tunnel graph')
    coords=list(struct.iter_unpack('<fff',raw[20:20+12*dn]))
    edges=list(struct.iter_unpack('<iiffiiQ',raw[20+12*dn:]))
    ends={}
    for index,(a,b,width,speed,flags,lanes,way) in enumerate(edges,m):
        need((a,b) not in ends and a!=b and flags==116,'Invalid or duplicate tunnel arc')
        ends[a,b]=(index,width,speed,lanes,way)
    used=set()
    mapped=set()
    rows=[]
    for r in doc['facilities']:
        path=pathways(r)
        k=r['way']
        need(k in SECTIONS and tuple(r['ends'])==SECTIONS[k][1] and
             [v['node']for v in r['anchors']]==r['ends'] and
             [v['osm_node']for v in r['anchors']]==[r['refs'][0],r['refs'][-1]]
             and all(v['incoming'] and v['outgoing'] for v in r['anchors']),
             f'No shared intersection at {k}')
        need(not used.intersection(path[1:-1]) and n<=path[1]<=path[-2]<n+dn,
             'Interior vertices leak between bores')
        used.update(path[1:-1])
        xyz=[(*r['points'][0],r['portals_m'][0]),*(coords[i-n] for i in path[1:-1]),
             (*r['points'][-1],r['portals_m'][1])]
        for p,q in zip(xyz,xyz[1:]):
            length=math.dist(p[:2],q[:2])
            need(.02<=length<=3.70 and abs(p[2]-q[2])<=BORE_GRADE*length+.0015,
                 f'Implausible gap or grade {k}')
        arcs=[]
        for route,test in zip([path,path[::-1]],r['its']):
            need(test['matched']>=.78*test['samples']>0 and
                 test['lanes']==[r['lanes']//2] and
                 all(u['speed_kmh']==r['speed_kmh'] for u in test['links']),
                 'Lane or speed evidence mismatch')
            chain=[]
            for a,b in zip(route,route[1:]):
                need((a,b) in ends,f'Broken chain {k} at {a}')
                index,width,speed,lanes,way=ends[a,b]
                need(way==k and lanes==r['lanes'] and abs(width-r['modeled_width_m'])<.001 and
                     abs(speed*3.6-r['speed_kmh'])<.01,'Mismatched road attributes')
                chain.append(index)
            arcs.append(chain)
        need(len(arcs)==2 and sorted(arcs[0]+arcs[1])==r['edges'],'Missing reverse arc')
        need(len(r['its'])==2 and r['both_directions'] and r['decision']=='modeled',
             'Unconfirmed passage')
        need((r['kind']=='arch' and r['molit'] and r['molit']['kind']=='도로터널')
             or (r['kind']=='rail' and len(r['rail'])>=2),'Missing tunnel evidence')
        need(all(v['gap_m']>=5.24 for v in r['crossing_roads']),'Insufficient separation')
        need([tuple(a['edges']) for a in r['approaches']]==APPROACHES.get(k,[]),
             'Unexpected approach')
        if k==776660278:
            ramp=r.get('merge',{})
            need(ramp.get('edge')==686860 and ramp['way']==910060853 and ramp['ends']==[343893,19981]
                 and ramp['strip']==r['approaches'][0]['strip'] and ramp['max_grade']<=RAMP_GRADE,
                 'Changed slip lane binding')
        need(r['max_grade']<=BORE_GRADE and all(a['max_grade']<=RAMP_GRADE for a in r['approaches']),
             'Unsupported road profile')
        rows.append(arcs)
        mapped.update(r['edges'])
    need(used==set(range(n,n+dn)) and mapped==set(range(m,m+dm)), 'Orphan nodes or edges')
    return rows

def traffic(data,facilities,pairs):
    groups={}
    for i,(site,chains) in enumerate(zip(facilities,pairs)):
        for j,chain in enumerate(chains):
            for k in chain:groups[k]=i,j,site['way']
    used=[[[],[]]for _ in facilities]
    with (data/'Evidence.csv').open(encoding='utf-8-sig') as f:
        for r in csv.DictReader(f):
            k=int(r['edge'])
            if k not in groups:continue
            i,j,way=groups[k]
            need(way==int(r['osm_way']),'Mixed road evidence')
            used[i][j].append([k,int(r['uses'])])
    summary=[]
    for duo,paths in zip(used,pairs):
        report=[]
        for rows,path in zip(duo,paths):
            counts=dict(rows)
            need(len(counts)==len(rows),'Duplicate segment in evidence')
            report.append(dict(used=len(rows),segments=len(path),max_uses=max(counts.values(),default=0),
                               min_uses=min((counts.get(k,0) for k in path),default=0)))
        summary.append(report)
    return summary


def proof(data=REF,folder=METRO):
    doc=read(data/RECORD)
    info=read(data/'Rules.json')
    need(doc['osm']==info['osm_sha256'] and doc['graph']==info['graph_sha256'] and
         doc['its']==read(data/'National.json')['cached_sha256'] and
         doc['evidence']==sha(data/'Evidence.csv'),'Tunnel evidence from another build')
    need(doc['files']=={name:sha(folder/name)for name in BINS},'Changed passage overlay')
    sites=doc['facilities']
    need([r['way'] for r in sites]==sorted(SECTIONS),'Missing or duplicate passages')
    need(not set(SECTIONS).intersection(r['way']for r in doc['withheld']) and
         all(r['decision']!='modeled' for r in doc['withheld']),'Conflicting withheld records')
    pairs=read_pairs(doc,folder)
    need(traffic(data,sites,pairs)==doc['drive_coverage'],'Drive evidence changed')
    return doc


def record(cache,folder,surveyed,rail,its,inventory):
    from pilot_rules import graph
    doc=read(folder/'paths.json')
    pairs=read_pairs(doc,folder)
    n,e=graph(cache)
    data=read(surveyed)
    by_way={r['way']:r for r in data}
    need(len(by_way)==len(data),'Duplicate candidates')
    for site,(fwd,back) in zip(doc['facilities'],pairs):
        ids=pathways(site)
        need(all(site[k]==v for k,v in by_way[site['way']].items()),'Source record drifted')
        for route,chain in [(ids,fwd),(ids[::-1],back)]:
            for a,b,k in zip(route,route[1:],chain):
                link=e[k]
                need((int(link['a']),int(link['b']),int(link['way']),int(link['lanes']))==
                     (a,b,site['way'],site['lanes']) and abs(link['width']-site['modeled_width_m'])<.001,
                     'Exported carriageway mismatch')
        need(all(math.dist(n[node]['p'],pt)<.03 for node,pt in
                 zip(site['ends'],[site['points'][0],site['points'][-1]])),'Shifted portal')
        if 'merge' in site:
            slip=site['merge']
            arc=e[slip['edge']]
            need([arc['a'],arc['b']]==slip['ends'] and arc['way']==slip['way'] and
                 arc['flags']==88 and arc['lanes']==1 and abs(arc['width']-3.2)<.001 and
                 all(abs(n[k]['z']-z)<.002 for k,z in zip(slip['ends'],slip['levels_m'])),
                 'Unmatched Sinjeong merge')
        for tie in site['approaches']:
            a,b=tie['edges']
            need(e[a]['a']==e[b]['b'] and e[a]['b']==e[b]['a'] and
                 e[a]['way']==e[b]['way']==tie['way'] and
                 all(abs(n[p]['z']-z)<.002 for p,z in zip((e[a]['a'],e[a]['b']),tie['levels_m'])),
                 'Approach grade mismatch')
    doc.update(osm=read(rail)['osm'],graph=sha(cache/'graph.bin'),
               its=sha(its/'roads.jsonl'),inventory=sha(inventory),evidence=sha(REF/'Evidence.csv'),
               withheld=[r for r in data if r['decision']!='modeled'],
               drive_coverage=traffic(REF,doc['facilities'],pairs),
               method='Shared OpenStreetMap portal nodes and direction-specific national road link matches. '
                      'The structural checks use the national tunnel inventory or a mapped railway overhead.',
               limits='This ledger covers the two-way tunnel additions. It is not a full inventory. '
                      'Lengths follow the game map. Grades, widths and structural clearances are modeled. '
                      'Route use counts come from the planned catalogue. They are not traffic measurements.')
    (REF/RECORD).write_text(json.dumps(doc,ensure_ascii=False,separators=(',',':'),allow_nan=False)+'\n')
    proof()
    print('Bidirectional tunnels',len(pairs),'verified road segments',doc['added_edges'],
          'withheld',len(doc['withheld']))
    for site,pair in zip(doc['facilities'],doc['drive_coverage']):
        print(site['way'],site['tags'].get('name'),[(p['used'],p['max_uses']) for p in pair])

def inspect(archive,origin=None,edge=None,start=0,limit=12):
    """One result for each contiguous pass, including regraded approaches."""
    archive.verify()
    doc=proof()
    sections=doc['facilities']
    slots={}
    for i,pair in enumerate(read_pairs(doc,METRO)):
        for j,chain in enumerate(pair):
            for k in chain:slots[k]=(i,j)
        for tie in sections[i]['approaches']:
            for k in tie['edges']:slots[k]=(i,None)
    hits=[]
    if origin is None:
        if edge is None:
            hits=[(i,None,[]) for i in range(len(sections))]
        elif edge in slots:
            hits=[(*slots[edge],[(None,edge)])]
    else:
        row=archive.places.starts[origin]
        k=int(row['edge'])
        if int(row['links']):archive.evidence(k)
        for pos in range(int(row['links'])):
            if k not in archive.roads:raise ValueError('Missing route edge')
            if k in slots:
                i,j=slots[k]
                if not hits or hits[-1][0]!=i or hits[-1][2][-1][0]+1!=pos:
                    hits.append((i,j,[]))
                if hits[-1][1] is None and j is not None:
                    hits[-1]=(i,j,hits[-1][2])
                hits[-1][2].append((pos,k))
            k=archive.roads[k][0]
        if edge is not None:
            hits=[hit for hit in hits if any(k==edge for _,k in hit[2])]
    records=[]
    for i,j,trace in hits[start:start+limit]:
        r=sections[i]
        result={k:r[k] for k in ('way','length_m','lanes','speed_kmh','max_grade',
                                 'modeled_width_m','portals_m','kind','molit','its','anchors')}
        result.update(road=r['tags'].get('name'),railways=[u['rail']for u in r['rail']],
                      drive_coverage=doc['drive_coverage'][i],
                      direction=None if j is None else ('forward','reverse')[j],
                      route_range=[trace[0][0],trace[-1][0]] if origin is not None else None,
                      edges=[k for _,k in trace],approach_edges=[k for a in r['approaches'] for k in a['edges']])
        records.append(result)
    return dict(total=len(hits),start=start,records=records,method=doc['method'],
                withheld=len(doc['withheld']),limits=doc['limits'])


def main():
    p=argparse.ArgumentParser(description=__doc__)
    actions=p.add_subparsers(dest='action',required=True)
    for mode,paths in (
        ('rail',('pbf','output')),
        ('survey',('cache','base','rail','its','inventory','surveyed')),
        ('build',('cache','base','surveyed','roads','folder')),
        ('record',('cache','folder','surveyed','rail','its','inventory')),
        ('verify',())):
        task=actions.add_parser(mode)
        for name in paths:task.add_argument(name,type=Path)
    a=p.parse_args()
    if a.action=='rail':
        rail_source(a.pbf,a.output)
    elif a.action=='survey':
        result=survey(a.cache,a.base,a.rail,a.its,a.inventory)
        a.surveyed.write_text(json.dumps(result,ensure_ascii=False,allow_nan=False)+'\n')
        print(Counter(r['decision']for r in result))
    elif a.action=='build':
        doc=build(a.cache,a.base,read(a.surveyed),a.roads,a.folder)
        read_pairs(doc,a.folder)
        (a.folder/'paths.json').write_text(json.dumps(doc,ensure_ascii=False,allow_nan=False)+'\n')
    elif a.action=='record':
        record(a.cache,a.folder,a.surveyed,a.rail,a.its,a.inventory)
    else:
        print(len(proof()['facilities']),'two-way passages verified')


if __name__=='__main__':
    main()

