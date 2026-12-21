"""Restore missing one-way Seoul road underpasses with verified map connections.

Use the post-bridge graph (--decks), unsimplified OSM ways and node identities,
the Korean national road tunnel inventory and ITS node/link data. Only create
an opening where both portals and the streets through them have been checked.
Horizontal alignments are mapped. Vertical profiles are model estimates.
"""
from __future__ import annotations
import argparse
from collections import Counter, defaultdict
import csv
import json
from pathlib import Path
import struct

import numpy as np
import shapely as g

from connection_build import (BORE, OPEN, RAIL, land, length, opening_mesh,
                              packed_roads, right, smooth, unit, write_surfaces)
from connection_source import xy
from pilot_links import boundary
from pilot_rules import classify, digest, graph, METRO, OUTPUT, EXCLUDED, UNCERTAIN


class Inventory:
    def __init__(self,path):
        self.records=[]
        for r in csv.reader(path.open(encoding='utf-8-sig')):
            if r[7]!='서울특별시':
                continue
            a,b=[xy(float(r[j+1]),float(r[j])) for j in (11,13)]
            self.records.append(dict(name=r[0],kind=r[1],direction=r[6],portals=[a,b],
                length_m=float(r[15]),total_width_m=float(r[16]),sidewalk_m=float(r[17]),
                listed_height_m=float(r[18]),lanes=int(r[19]),data_as_of=r[-1]))
        self.rows=np.array([v['portals'] for v in self.records])
        self.chords=unit(self.rows[:,1]-self.rows[:,0])
        self.distance=np.array([r['length_m'] for r in self.records])

    def nearby(self,points):
        direct=unit(points[-1]-points[0])
        orient=self.chords@direct
        lane=self.rows.copy()
        lane[orient<0]=lane[orient<0,::-1]
        error=length(lane-points[[0,-1]])
        centre=length((lane-points[[0,-1]]).mean(axis=1))
        size=smooth(points)[-1]
        match=centre+.26*np.mean(error,axis=1)+110.*(1-np.abs(orient))+.30*abs(self.distance-size)
        k=int(np.argmin(match))
        return dict(**self.records[k],gap_m=round(float(centre[k]),2),
                    alignment=round(float(abs(orient[k])),4),end_error_m=error[k].round(2).tolist())


def one(tag):
    return tag.get('oneway:motor_vehicle',tag.get('oneway','yes' if tag['highway']=='motorway' else 'no'))=='yes'


def eligible(tag):
    return (one(tag) and tag['highway'] in ('motorway','trunk','primary','secondary','tertiary','unclassified',
                    'trunk_link','motorway_link','primary_link','secondary_link','tertiary_link')
            and not (classify(tag)&(EXCLUDED|UNCERTAIN)))


class Audit:
    def __init__(self,cache,inventory):
        self.cache=cache
        self.nodes,self.arcs=graph(cache/'BoreInput')
        self.inv=Inventory(inventory)
        self.pts=self.nodes['p']
        self.known=set(self.arcs['way'].tolist())
        self.city=boundary()
        self.tags={}
        self.shape={}
        self.refs={}
        self.adjacent=defaultdict(set)
        self.enter=defaultdict(list)
        self.leave=defaultdict(list)
        self.byway=defaultdict(list)
        self.inc=defaultdict(list)
        self.out=defaultdict(list)
        self.blocked={way for _,_,_,v in json.loads((cache/'tags.json').read_bytes())['barriers'].values() for way in v}
        for k,u,points in map(json.loads,(cache/'ways.jsonl').open()):
            if k in self.blocked or not eligible(u):
                continue
            self.tags[k]=u
            self.shape[k]=np.array(points)
        for k,refs in map(json.loads,(cache/'refs.jsonl').open()):
            if k in self.known:
                for ref in refs:
                    self.adjacent[ref].add(k)
            if k not in self.tags:
                continue
            if len(refs)!=len(self.shape[k]):
                raise ValueError('Wrong OSM node export')
            self.refs[k]=refs
            self.enter[refs[0]].append(k)
            self.leave[refs[-1]].append(k)
        for k,(u,v,w) in enumerate(zip(self.arcs['a'].tolist(), self.arcs['b'].tolist(), self.arcs['way'].tolist())):
            self.byway[w].append(k)
            self.inc[v].append(k)
            self.out[u].append(k)

    def scan(self):
        # Follow only a unique contiguous sequence of directed tunnel ways.
        tunnels={k for k,t in self.tags.items() if t.get('tunnel')=='yes' and k not in self.known and
                 self.city.covers(g.LineString(self.shape[k]))}
        for k in sorted(tunnels):
            if any(j in tunnels for j in self.leave[self.refs[k][0]]):
                continue
            trail=[k]
            while True:
                choices=self.enter[self.refs[trail[-1]][-1]]
                if len(choices)!=1 or choices[0] not in tunnels or choices[0] in trail:
                    break
                trail.extend(choices)
            entrance=self.leave[self.refs[k][0]]
            exit=self.enter[self.refs[trail[-1]][-1]]
            p=np.concatenate([self.shape[k]]+[self.shape[j][1:] for j in trail[1:]])
            inv=self.inv.nearby(p)
            yield dict(ways=trail,name=self.tags[k].get('name',''),length=round(float(smooth(p)[-1]),2),
                      before=entrance,after=exit,inventory=inv)


class National:
    """Compare directed centre lines to MOCT_LINK at independent stations."""
    def __init__(self,folder):
        roads=[]
        for idx,record,wkb in map(json.loads,(folder/'roads.jsonl').open()):
            if record[5]=='0' and record[1] in range(1,9) and record[4] in ('002','004','000'):
                roads.append((record,wkb))
        self.records=[r for r,_ in roads]
        self.geom=g.from_wkb([v for _,v in roads])
        self.index=g.STRtree(self.geom)

    def check(self,tag,xy):
        q=g.LineString(xy)
        at=np.linspace(.05,.95,max(5,int(np.ceil(q.length/9.))))*q.length
        points=g.line_interpolate_point(q,at)
        approach=g.get_coordinates(g.line_interpolate_point(q,np.maximum(0.,at-3.)))
        ahead=g.get_coordinates(g.line_interpolate_point(q,np.minimum(q.length,at+3.)))
        f=unit(ahead-approach)
        i,j=self.index.query(points,predicate='dwithin',distance=12.)
        geom=self.geom[j]
        station=g.line_locate_point(geom,points[i])
        a=g.get_coordinates(g.line_interpolate_point(geom,np.maximum(station-4.,0.)))
        b=g.get_coordinates(g.line_interpolate_point(geom,np.minimum(station+4.,g.length(geom))))
        dot=np.sum(f[i]*unit(b-a),axis=1)
        gap=g.distance(points[i],geom)
        choices={}
        for v,k,angle,sep,s,length_m in zip(i,j,dot,gap,station,g.length(geom)):
            link,n,name,speed,level,_,stamp=self.records[k]
            if angle<.949 or sep>10.5 or min(s,length_m-s)<.06:
                continue
            specific=level in ('002','004')
            if not specific and (not name or name!=tag.get('name','') or sep>7.8):
                continue
            score=sep+12.*(1.-angle)+(0. if specific else 20.)
            choices.setdefault(v,[]).append((score,k,sep,angle))
        accepted=[]
        for v in choices:
            best,*others=sorted(choices[v])
            score,k,sep,angle=best
            if any(sc-score<1.5 and self.records[k][1:5]!=self.records[r][1:5] for sc,r,*_ in others):
                continue
            accepted.append((k,float(sep),float(angle)))
        specific=[row for row in accepted if self.records[row[0]][4] in ('002','004')]
        kept=specific or accepted
        keys=list(dict.fromkeys(int(r) for r,_,_ in kept))
        return dict(samples=len(at),matched=len(accepted),structural=len(specific),
                    lanes=sorted(set(self.records[k][1] for k in keys)),
                    max_offset_m=round(max((d for k,d,_ in kept),default=0.),2),
                    min_alignment=round(min((a for _,_,a in kept),default=0.),4),
                    links=[dict(id=v[0],lanes=v[1],name=v[2],speed_kmh=v[3],road_type=v[4],updated=v[6])
                           for v in (self.records[k] for k in keys)])


class Unresolved(Exception):
    pass


def require(test,message):
    if not test:
        raise Unresolved(message)


def pos(point):
    return tuple(np.round(np.asarray(point)*100).astype(int))


# On Gangbyeonbuk-ro the two OSM ways carry traffic in the same direction.
# The MOLIT table has one longer, four-lane entry. The Seoul expressway
# location register lists two separate two-lane entries at the same chainage.
ICHON={65388834:(798682741,798682920),65388964:(798684374,798684175)}
ICHON_NOTICES=(
    ('W455','https://www.sisul.or.kr/open_content/driveway/pis/pisMasDetail.do?pgno=402&pis_seq=594'),
    ('W456','https://www.sisul.or.kr/open_content/driveway/pis/pisMasDetail.do?pgno=402&pis_seq=595'))


def ichon_pair(audit,row,proof):
    """Require both original portals, one direction and a shared downstream node."""
    meta=row['inventory']
    pairs=list(ICHON)
    both=[audit.shape[k] for k in pairs if k in audit.refs and
          tuple(audit.refs[k][j] for j in [0,-1])==ICHON[k] and k not in audit.known and
          audit.tags[k].get('name')=='강변북로' and audit.tags[k].get('maxspeed')=='80' and
          audit.tags[k].get('tunnel')=='yes' and audit.tags[k].get('layer')=='-1']
    require(len(row['ways'])==len(row['before'])==len(row['after'])==1 and len(both)==2,
            'paired portal mismatch')
    lengths=[round(float(smooth(path)[-1]),2) for path in both]
    direct=[unit(path[-1]-path[0]) for path in both]
    require(meta['name']=='한강대교동측지하차도' and meta['lanes']==4 and
            meta['kind']=='지하차도' and meta['direction']=='상행' and
            meta['alignment']>.995 and meta['gap_m']<48 and
            abs(meta['length_m']-sum(lengths))<7 and direct[0]@direct[1]>.999 and
            11<g.LineString(both[0]).distance(g.LineString(both[1]))<21,'paired facility mismatch')
    merge=set(audit.refs[65388838])&set(audit.refs[65388921])
    require(len(merge)==1 and
            all(audit.enter[ICHON[k][1]]==[v] for k,v in zip(pairs,[65388838,65388921])),
            'paired merge mismatch')
    # ITS draws the main carriageway as one link. Never duplicate its lane
    # count onto each parallel bore or treat it as a structural measurement.
    branch=audit.national.check(audit.tags[pairs[1]],both[1])
    require(branch['matched']==branch['samples'] and len(branch['links'])==1 and
            branch['links'][0]['id']=='1020000602' and branch['lanes']==[4],
            'paired direction mismatch')
    row.update(national=proof,authority='Seoul Facilities Corporation + OSM',
               lanes_basis='SISUL W455 and W456 each record 2 lanes',
               lane_difference=True,paired=dict(ways=pairs,metres=lengths,merge_node=next(iter(merge)),
               approach='강변북로(난지방향) 동작대교 지난 1,525M',lanes_each=2,posted_kmh=80,
               sources=dict(ICHON_NOTICES),its=branch['links'][0],
               caveat='The inventory total is consistent with the pair. The individual limits of the covered portions come from OSM.'))
    return 2


def source_proof(audit,row):
    meta=row['inventory']
    k=row['ways'][0]
    require(len(row['ways'])==1 and len(row['before'])==len(row['after'])==1,'ambiguous passage')
    proof=audit.national.check(audit.tags[k],audit.shape[k])
    if k in ICHON:
        return ichon_pair(audit,row,proof)
    compatible=(meta['gap_m']<37 and meta['alignment']>.975 and
                abs(meta['length_m']-row['length'])<max(14.,.22*row['length']))
    independent=(proof['structural']>=.85*proof['samples'] and proof['max_offset_m']<=8.7 and
                 proof['min_alignment']>=.97 and len(proof['lanes'])==1)
    only=proof['links'][0] if proof['links'] else None
    if not compatible:
        require(independent and all(v['road_type']==only['road_type'] for v in proof['links']),
                'facility discrepancy')
        # Do not attribute an unmatched tunnel to the nearest named facility.
        row.pop('inventory')
        meta=row['inventory']=dict(name=row['name'] or only['name'],
             kind='도로터널' if only['road_type']=='004' else '지하차도',
             direction='ITS',lanes=only['lanes'])
    row['national']=proof
    row['authority']='MOLIT + ITS' if compatible and independent else 'MOLIT' if compatible else 'ITS'
    documented=int(meta['lanes'])
    if meta['direction']=='양방향':
        documented=documented//2 if not documented%2 else 0
    val=audit.tags[k].get('lanes','')
    # Structural records sometimes aggregate both directions. Use a
    # direction-specific, well aligned count if it is the safer choice.
    if val.isdigit():
        lanes=int(val)
        basis='OSM lane tag'
    elif independent and (not documented or only['lanes']<=documented):
        lanes=only['lanes']
        basis='ITS'
    else:
        lanes=documented
        basis='MOLIT per direction' if meta['direction']!='양방향' else 'even split of MOLIT total (inferred)'
    require(1<=lanes<=5,'lane discrepancy')
    row['lanes_basis']=basis
    row['lane_difference']=bool((independent and lanes!=only['lanes']) or (documented and lanes!=documented))
    return lanes


class Tiles:
    def __init__(self,audit,atlas,chosen):
        self.audit=audit
        self.forward=defaultdict(lambda:defaultdict(list))
        self.reverse=defaultdict(lambda:defaultdict(list))
        self.packed={}
        self.vtx=g.STRtree(g.points(audit.pts))
        self.incoming=defaultdict(set)
        self.outgoing=defaultdict(set)
        self.parts=defaultdict(list)
        self.taken=set()
        for raw in atlas.open():
            tile,j,k,width,lanes,limit,flags,*_=json.loads(raw)
            if k in chosen and flags&11==8:
                self.parts[k].append((tile,j,lanes,limit,width))
        for k in chosen:
            for h in audit.byway.get(k,[]):
                link=audit.arcs[h]
                a,b=int(link['a']),int(link['b'])
                if link['flags']&8:
                    self.incoming[pos(audit.pts[b])].add((k,b))
                    self.outgoing[pos(audit.pts[a])].add((k,a))

    def index(self,k):
        if k in self.taken:
            return
        self.taken.add(k)
        for tile,index,n,limit,width in self.parts[k]:
            if tile not in self.packed:
                self.packed[tile]=packed_roads(tile)
            points=self.packed[tile][index]
            for i,(a,b) in enumerate(zip(points,points[1:]),1):
                entry=(a,b,k,tile,index,i,n,limit,width)
                self.forward[k][pos(a)].append(entry)
                self.reverse[k][pos(b)].append(entry)

    def road(self,way,point,inbound):
        self.index(way)
        entries=(self.reverse if inbound else self.forward)[way][pos(point)]
        if not entries:
            # OSM extraction uses millimetres, while tile vertices were
            # rounded to centimetres before storage as floats.
            adjacent=(self.reverse if inbound else self.forward)[way]
            ix,iy=pos(point)
            entries=[v for i in (-1,0,1) for j in (-1,0,1) for v in adjacent.get((ix+i,iy+j),[])
                     if length(v[1 if inbound else 0]-point)<.018]
        require(len(entries)==1,'tile road unavailable')
        a,b=entries[0][:2]
        require(np.linalg.norm((b if inbound else a)-point)<.026,'tile seam')
        return entries[0]

    def approach(self,way,inbound):
        A=self.audit
        first=-1 if inbound else 0
        next_legs=A.leave if inbound else A.enter
        j=0 if inbound else -1
        anchor=A.refs[way][j]
        point=A.shape[way][j]
        distance=0.
        segments=[]
        walked=set()
        max_d=130.
        # Start at the same OSM node in both maps. Retire a prefix/suffix
        # of the original tile only, up to a verified shared lane vertex.
        choices=next_legs[anchor]
        while distance<1200. and len(segments)<180:
            require(len(choices)==1,'approach branch')
            k=choices[0]
            require(k not in walked,'approach loop')
            walked.add(k)
            tags=A.tags[k]
            require(tags.get('tunnel','no')=='no' and tags.get('bridge','no')=='no' and
                    A.refs[k][first]==anchor,'approach layer')
            if not segments:
                require(np.linalg.norm(A.shape[k][first]-point)<.015,'unshared portal')
                point=A.shape[k][first]
            raw=A.shape[k]
            geom=g.LineString(raw)
            entry=A.refs[k]
            ids={pos(p):ref for p,ref in zip(raw,entry)}
            for _ in range(160):
                item=self.road(k,point,inbound)
                a,b=item[:2]
                point=a if inbound else b
                ds=float(np.linalg.norm(b-a))
                require(.12<ds<435. and distance<1200.,'unsupported approach span')
                require(max(g.distance(geom,g.points(g.get_coordinates(g.segmentize(g.LineString([a,b]),3.)))) )<.21,
                        'tile alignment')
                require(A.city.covers(g.LineString([a,b])),'outside city')
                if segments:
                    d=unit(segments[-1][1]-segments[-1][0])
                    require(d@unit(b-a)>.855,'abrupt bend')
                segments.append(item)
                distance+=ds
                # A junction can only be a tie, never a lowered part of the cut.
                # On shared OSM vertices, look only at directed incident ways.
                ref=ids.get(pos(point))
                if ref is None:
                    near=np.flatnonzero(length(raw-point)<.023)
                    if len(near)==1:
                        ref=entry[int(near[0])]
                applicable={k}
                if ref is not None:
                    applicable.update(next_legs[ref])
                anchor_at=(self.incoming if inbound else self.outgoing)[pos(point)]
                # A single carriageway can end on an undivided avenue or
                # the middle of a longer way. Use that actual shared node,
                # including the direction of travel through the anchor.
                if ref is not None and A.adjacent[ref]:
                    applicable.update(A.adjacent[ref])
                    for node in self.vtx.query(g.Point(point),predicate='dwithin',distance=.024):
                        for h in (A.inc if inbound else A.out)[int(node)]:
                            src=int(A.arcs[h]['way'])
                            if src in applicable and not A.arcs[h]['flags']&(2|32|64|128):
                                anchor_at.add((src,int(node)))
                matches={v for src,v in anchor_at if src in applicable}
                if matches:
                    require(len(matches)==1,'ambiguous approach anchor')
                    v=next(iter(matches))
                    require(np.linalg.norm(A.pts[v]-point)<.025,'approach anchor mismatch')
                    junction=len(A.inc[v])+len(A.out[v])!=2 or A.nodes['signal'][v]>=0
                    if not junction:
                        junction=any(A.arcs[h]['way']!=k or A.arcs[h]['flags']&(2|32|64|128)
                                     for h in A.inc[v]+A.out[v])
                    if distance>=max_d or junction or ref==entry[j]:
                        return (segments[::-1] if inbound else segments),v
                require(not (ref is not None and len(next_legs[ref])>1),'unresolved join')
                if ref==entry[j]:
                    anchor=ref
                    choices=next_legs[ref]
                    break
            else:
                raise Unresolved('long approach')
        raise Unresolved('no directed approach tie')


def candidate_set(audit,records):
    chosen=set()
    for row in records:
        for inbound in [True,False]:
            k=row['ways'][0]
            legs=audit.leave if inbound else audit.enter
            anchor=audit.refs[k][0 if inbound else -1]
            distance=0.
            visited=set()
            while len(legs[anchor])==1 and distance<=850.:
                way=legs[anchor][0]
                if way in visited:
                    break
                visited.add(way)
                chosen.add(way)
                distance+=smooth(audit.shape[way])[-1]
                anchor=audit.refs[way][0 if inbound else -1]
            chosen.update(legs[anchor])
    return chosen


def screen(audit,atlas):
    # Append the twin bores after existing passages to preserve all lane IDs.
    options=sorted(audit.scan(),key=lambda v:v['ways'][0] in ICHON)
    tiles=Tiles(audit,atlas,candidate_set(audit,options))
    for row in options:
        k=row['ways'][0]
        try:
            lanes=source_proof(audit,row)
            incoming,source=tiles.approach(k,True)
            outgoing,target=tiles.approach(k,False)
            require(source!=target,'identical approach endpoints')
            yield row,lanes,incoming,outgoing,source,target
        except Unresolved as e:
            row['reason']=str(e)
            yield row,None,None,None,None,None


def stations(q):
    return np.array(g.segmentize(g.LineString(q),3.25).coords)


def normals(points):
    adjacent=unit(np.diff(points,axis=0))
    require(np.all(length(np.diff(points,axis=0))>.105),'duplicate station')
    require(np.min(np.sum(adjacent[1:]*adjacent[:-1],axis=1),initial=1.)>.90,'sharp vertex')
    return right(unit(np.vstack([adjacent[0],adjacent[1:]+adjacent[:-1],adjacent[-1]])))


def cheongnyang_rack(raw):
    # The same header and record structure as loadCycles(). Never
    # interpret a change of binary format as a change of location.
    if len(raw)<108:
        raise ValueError('Truncated station header')
    magic,count=struct.unpack_from('<II',raw)
    if magic!=0x42494b31 or count<1 or len(raw)!=108+40*count:
        raise ValueError('Bad station dimensions')
    matches=[r for r in struct.iter_unpack('<4i6f',raw[108:]) if r[0]==667]
    if len(matches)!=1:
        raise ValueError('Missing or repeated station 667')
    rack=matches[0]
    centre=np.asarray(rack[4:6])
    start=np.asarray(rack[6:8])
    axis=np.asarray(rack[8:10])
    # Reflect the launch position as MetroCycles.inl does. Retain the
    # original dock. Both the stand and the rider must clear the cut.
    if (not np.isfinite(rack[4:]).all() or abs(np.linalg.norm(axis)-1.)>.0001 or
            np.linalg.norm(centre-[6170.139,-1406.868])>.02 or
            np.linalg.norm(start-[6170.673,-1408.733])>.02 or
            abs((centre-start)@axis)>.01 or rack[2]!=5):
        raise ValueError('Recheck the Cheongnyang bicycle stand')
    return centre,centre*2.-start


class LaneGraph:
    def __init__(self,A):
        self.A=A
        n=A.nodes
        e=A.arcs
        self.lines=g.linestrings(np.stack([n['p'][e['a']],n['p'][e['b']]],axis=1))
        self.near=g.STRtree(self.lines)
        self.vtx=g.STRtree(g.points(n['p']))
        self.fresh=[]
        self.links=[]
        self.patches=[]
        self.replaced=set()
        self.regraded={}
        self.used=[]
        self.bores=[]
        self.ranges=[]
        self.removed=set()
        self.reserved=set()
        self.strips=[]
        self.cuts=[]
        self.entries=[]
        # Prevent edits that would pull the stop or a pedestrian crossing
        # into the depressed roadway along an approach.
        stops=[row for row in csv.DictReader((OUTPUT/'Origins.csv').open(encoding='utf-8-sig'))
               if row['type'] in ('bus','exit','bike')]
        # Two inventory pins describe an address on the road. Check the
        # occupied roadside objects in exactly their rendered positions.
        # Preserve the public coordinates and physical rack in the atlas.
        places=np.asarray([(float(r['x']),float(r['y'])) for r in stops])
        self.verified_stops={}
        self.rider_starts=[]
        for j,r in enumerate(stops):
            if r['id']=='bike-667':
                centre,rider=cheongnyang_rack((METRO/'stations.bin').read_bytes())
                if np.linalg.norm(places[j]-[6165.639,-1414.662])>.02:
                    raise ValueError('Recheck the Cheongnyang inventory point')
                places[j]=centre
                self.rider_starts.append(g.Point(rider))
                self.verified_stops[j]=(516643238,1.0)
            elif r['id']=='bus-108900040':
                # SM Villa, ARS 09835. Same projection and side as shelter().
                h=446272
                p=g.Point(places[j])
                line=self.lines[h]
                mid=np.asarray(line.interpolate(line.project(p)).coords[0])
                normal=places[j]-mid
                if (int(e[h]['way'])!=1137552050 or abs(line.distance(p)-3.327)>.02 or
                        np.linalg.norm(places[j]-[3111.879,-5792.575])>.01):
                    raise ValueError('Recheck the SM Villa shelter')
                places[j]=mid+normal/np.linalg.norm(normal)*(.5*float(e[h]['width'])+1.43)
                self.verified_stops[j]=(1137552050,1.0)
        self.stops=g.STRtree(g.points(places))
        data=np.fromfile(METRO/'crossings.bin','<f4',offset=8).reshape(-1,9)
        p,h=data[:,:2],data[:,2:4]
        normal=np.stack((-h[:,1],h[:,0]),axis=1)*data[:,5:6]
        self.walks=g.STRtree(g.linestrings(np.stack([p-normal,p+normal],axis=1)))

    def known(self,part):
        A=self.A
        a,b,way=part[:3]
        adjacent=self.vtx.query(g.Point(a),predicate='dwithin',distance=.028)
        hits=[j for v in adjacent for j in A.out[v] if A.arcs[j]['way']==way and
              length(A.pts[A.arcs[j]['b']]-b)<.026]
        require(len(hits)<=1,'duplicate approach in graph')
        if not hits:
            return -1
        k=hits[0]
        require(A.arcs[k]['flags']&(2|8|32|64|128)==8 and k not in self.replaced,'approach not a surface one-way')
        return k

    def setback(self,axis,edge,ids):
        # At a fork the adjacent surface lane can overlap the ramp for
        # several metres. Keep the entire shared section at street height.
        path=g.LineString(axis)
        cut=path.buffer(edge,cap_style='flat')
        start=0.
        for j in self.near.query(cut,predicate='intersects'):
            if j in ids or self.A.arcs[j]['flags']&2:
                continue
            part=cut.intersection(self.lines[j])
            if part.length<.035:
                continue
            projection=g.line_locate_point(path,g.points(g.get_coordinates(part)))
            start=max(start,float(projection.max())+2.7)
        return start

    @staticmethod
    def envelope(strip):
        q=strip['q']
        sides=strip['normal']*strip['edge']
        outer=g.Polygon(np.vstack([q-sides,(q+sides)[::-1]]))
        require(outer.is_valid,'overlapping road ribbon')
        return outer

    def guard(self,opening,ids):
        path=opening['q']
        cut=self.envelope(opening)
        require(all(p.distance(cut)>.45 for p in self.rider_starts),'bicycle dismount inside cut')
        require(not self.stops.query(cut,predicate='intersects').size,'surface transit stop')
        require(not self.walks.query(cut,predicate='intersects').size,'pedestrian crossing')
        for s in self.used:
            if s.intersection(cut).area>=.10:
                raise Unresolved('intersecting approaches')
        for j in self.near.query(cut,predicate='intersects'):
            if j not in ids and not self.A.arcs[j]['flags']&2:
                require(cut.intersection(self.lines[j]).length<.12,'surface lane in cutting')
        return cut

    def plan(self,row,lanes,front,tail,start,end):
        A=self.A
        way=row['ways'][0]
        require(start not in self.regraded and end not in self.regraded,'anchor changed')
        require(0<row['length']<4400,'unsupported passage length')
        use_tag=A.tags[way].get('maxspeed','')
        caps=[k['speed_kmh'] for k in row['national']['links'] if 13<=k['speed_kmh']<=90] if 'ITS' in row['authority'] else []
        speed=min([n for n in [int(use_tag) if use_tag.isdigit() else 75,50 if lanes<3 else 65,front[-1][7],tail[0][7],*caps] if n>0])
        require(13<=speed<=75,'speed limit conflict')
        # These paired OSM axes do not leave enough space for two 3.2 m
        # lanes plus the divider and full shoulders in each direction.
        tight=way in (75113082,480824684,45023399,1202250520,175357612,1346146423,
                      381285350,1500175986,380123624,1500230631,1571298742,246253102)
        width=(2.98 if tight else 3.2)*lanes
        if way in (1202250520,45023399):
            width=2.86*lanes
        width=max(3.2,width)
        edge=width*.5+(.21 if tight else .34)
        touched=[(*map(int,v[3].split('_')),v[4],v[5]) for v in front+tail]
        require(len(set(touched))==len(touched) and not self.removed.intersection(touched),'previously fitted section')
        prior=[self.known(part) for part in front+tail]
        def coords(leg):
            return np.array([leg[0][0]]+[v[1] for v in leg])
        a,b=coords(front),coords(tail)
        a[0]=A.pts[start]
        b[-1]=A.pts[end]
        centre=A.shape[way].copy()
        require(max(length(centre[0]-a[-1]),length(centre[-1]-b[0]))<.028,'portal coordinates')
        centre[0]=a[-1]
        centre[-1]=b[0]
        q=[stations(a),stations(centre),stations(b)]
        normal=[normals(p) for p in q]
        for j in (0,1):
            n=normal[j][-1]
            m=normal[j+1][0]
            require(n@m>.912,'diverging portal')
            normal[j][-1]=normal[j+1][0]=unit(n+m)
        along=[smooth(p) for p in q]
        # Restrict the ceiling across the full paved width. Use a straight
        # longitudinal chord under hills. Where the hill dips, carry the
        # lower envelope towards each portal with a capped running slope.
        clearance=5.72
        ceiling=np.minimum.reduce([land(q[1]+normal[1]*r) for r in (-edge,0.,edge)])-clearance
        d=along[1]
        chord=np.interp(d,[0.,d[-1]],[ceiling[0],ceiling[-1]])
        limit=.072
        rise=d*limit
        z=np.minimum(ceiling,chord)
        z=np.minimum.accumulate(z-rise)+rise
        z=np.minimum.accumulate((z+rise)[::-1])[::-1]-rise
        zz=[None,z,None]
        ends=[A.nodes['z'][start],A.nodes['z'][end]]
        # Both existing and added links can be long. Use a sampled grade
        # on the original road to start the decline after the fork and to
        # keep every lane of a shared surface junction at its terrain height.
        ids=set(prior)-{-1}
        offsets=[]
        for j,h,w in [(0,ends[0],z[0]),(2,ends[1],z[-1])]:
            y=along[j]
            x=q[j] if j==0 else q[j][::-1]
            at=smooth(x)
            hold=self.setback(x,edge,ids)
            if way in ICHON and j==2:
                require(np.linalg.norm(x[0]-np.array([-1092.15,5945.20]))<.05,'unexpected merge location')
                # At the mapped confluence the two exit surfaces meet along
                # their final 47 m. Bring both to terrain before that section.
                hold=max(hold,56.)
            i=int(np.searchsorted(at,hold))
            require(i<len(at)-1,'shared landing reaches mouth')
            hh=land(x)
            hh[0]=h
            at_ground=hh[i]
            grade=(w-at_ground)/(at[-1]-at[i])
            require(abs(grade)<=.108,'insufficient approach length')
            # Ease into the cut at normal road level, then preserve cover.
            phase=(at[i:]-at[i])/(at[-1]-at[i])
            blend=.60 if abs(grade)<.073 else .10 if abs(grade)<.098 else 0.
            eased=(1.-blend)*phase+blend*(3.-2.*phase)*phase**2
            hh[i:]=np.minimum(hh[i:]+.04,at_ground+(w-at_ground)*eased)
            hh[i]=at_ground
            hh[-1]=w
            for limit in (.091,.109):
                step=(at[i:]-at[i])*limit
                # A small embankment over a dip in the coarse terrain is
                # preferable to an implausibly steep approach to the bore.
                floor=np.maximum(at_ground-step,w-step[-1]+step)
                if np.max(floor-hh[i:])>1.18:
                    continue
                feasible=np.minimum.accumulate(np.maximum(floor,hh[i:])-step)+step
                feasible=np.minimum.accumulate((feasible+step)[::-1])[::-1]-step
                if abs(feasible[0]-at_ground)<.008 and abs(feasible[-1]-w)<.008:
                    hh[i:]=feasible
                    break
            require(np.all(np.abs(np.diff(hh)/np.diff(at))<.119),'unsupported terrain slope')
            offsets.append(i)
            zz[j]=hh if j==0 else hh[::-1]
        kind=BORE if row['inventory']['kind']=='도로터널' else RAIL
        queue=[]
        for j,tag in enumerate((front[-1][2],way,tail[0][2])):
            queue.append(dict(way=tag,q=q[j],z=zz[j],normal=normal[j],d=along[j],
                              kind=kind if j==1 else OPEN,edge=edge,width=width,one=True,
                              lanes=lanes,limit=speed,facility=''))
        openings=[]
        for j,offset in zip((0,2),offsets):
            which=slice(offset,None) if j==0 else slice(None,len(q[j])-offset)
            opening=dict(queue[j])
            for key in ('q','normal','z','d'):
                opening[key]=opening[key][which]
            openings.append(opening)
        cuts=[self.guard(opening,ids) for opening in openings]
        body=self.envelope(queue[1])
        # Two separated traffic streams need enough room for both shells.
        require(not any(s.intersection(body).area>1. for s in self.bores),'overlapping bores')
        require(not any(s.intersection(body).area>.5 for s in self.used),'intersecting portal')
        require(not any(s.intersection(c).area>.5 for c in cuts for s in self.bores),'opening cuts tunnel')
        # Confirm that existing graph sections inside a cut are a simple
        # chain. Shared surface vertices remain anchored at their old Z.
        q0=np.vstack([a[:-1],q[1][:-1],b])
        vertical=np.r_[np.interp(smooth(a),along[0],zz[0])[:-1],zz[1][:-1],np.interp(smooth(b),along[2],zz[2])]
        shape_profile=[]
        for i,guide in enumerate([a,q[1],b]):
            t=smooth(guide)
            for j in range(len(t)-1):
                mask=(along[i]>t[j]+.04)&(along[i]<t[j+1]-.04)
                shape_profile.append(list(zip((along[i][mask]-t[j])/(t[j+1]-t[j]),zz[i][mask])))
        existing=prior[:len(front)]+[-1]*(len(q[1])-1)+prior[len(front):]
        ways=[v[2] for v in front]+[way]*(len(q[1])-1)+[v[2] for v in tail]
        assert len(ways)==len(existing)==len(q0)-1
        vertices={0:start,len(q0)-1:end}
        for j,k in enumerate(existing):
            if k==-1:
                continue
            for i,key in [(j,'a'),(j+1,'b')]:
                v=int(A.arcs[k][key])
                require(vertices.setdefault(i,v)==v,'ambiguous graph seam')
        for j,v in vertices.items():
            require(length(q0[j]-A.pts[v])<.029,'old lane offset')
            if j in (0,len(q0)-1):
                continue
            require(not (set(A.inc[v]+A.out[v])-ids) and A.nodes[v]['signal']<0,'shared junction in reach')
            require(v not in self.reserved and v not in self.regraded,'approach conflict')
            require(abs(vertical[j]-A.nodes['z'][v])<17.,'regrade limit')
        require(len(vertices)==len(set(vertices.values())),'repeated anchor')
        require(np.all(length(np.diff(q0,axis=0))>.102),'edge length')
        extras=[]
        connections=[]
        patches=[]
        for j,(a0,h0) in enumerate(zip(q0,vertical)):
            if j not in vertices:
                vertices[j]=len(A.nodes)+len(self.fresh)+len(extras)
                extras.append((*a0,h0))
        for j,(k,w) in enumerate(zip(existing,ways)):
            ia,ib=vertices[j],vertices[j+1]
            if k!=-1:
                patches.append((k,ia,ib,w,float(vertical[j]),float(vertical[j+1]),width,lanes,shape_profile[j]))
                continue
            require(max(ia,ib)>=len(A.nodes),'pre-existing link endpoints')
            flags=64|16|8|4|(32 if len(front)<=j<len(front)+len(q[1])-1 else 0)
            a0=q0[j]
            # Short semantic intervals keep the same imported OSM vertices.
            for x,altitude in [*shape_profile[j],(1.,vertical[j+1])]:
                dest=ib
                if x<1.:
                    dest=len(A.nodes)+len(self.fresh)+len(extras)
                    extras.append((*(a0+x*(q0[j+1]-a0)),altitude))
                connections.append((ia,dest,width,speed/3.6,flags,lanes,w))
                ia=dest
        self.fresh.extend(extras)
        self.links.extend(connections)
        self.patches.extend(patches)
        self.reserved.update([start,end])
        self.replaced.update(ids)
        self.regraded.update({v:vertical[j] for j,v in vertices.items() if j not in (0,len(q0)-1) and v<len(A.nodes)})
        self.strips.extend(queue)
        self.cuts.extend(openings)
        self.used.extend(cuts)
        self.bores.append(body)
        self.removed.update(touched)
        for v in front+tail:
            self.ranges.append((*map(int,v[3].split('_')),v[4],v[5],v[5],*v[0],*v[1],v[2]))
        row.update(anchors=[start,end],portals=[A.refs[way][0],A.refs[way][-1]],lanes=lanes,
                   model_width_m=width,limit_kmh=speed,approach_m=[round(float(y[-1]),2) for y in [along[0],along[2]]],
                   approach_ways=list(dict.fromkeys(ways)),added=len(connections),revised=len(patches),
                   max_grade=round(float(max(np.max(np.abs(np.diff(h)/np.diff(t))) for h,t in zip(zz,along))),4),
                   min_cover_m=round(float(np.min(ceiling-z)+clearance),3))
        self.entries.append(row)


    def write(self,dest):
        first_node,first_link=self.legacy
        header=struct.pack('<7I',0x3258504c,len(self.A.nodes),len(self.A.arcs),
                           len(self.fresh),len(self.links),first_node,first_link)
        assert {a for a,*rest in self.links if a>=len(self.A.nodes)}==set(range(len(self.A.nodes),len(self.A.nodes)+len(self.fresh)))
        lanes=bytearray(header)
        for point in self.fresh:
            lanes.extend(struct.pack('<fff',*point))
        for rec in sorted(self.links[:first_link])+sorted(self.links[first_link:]):
            lanes.extend(struct.pack('<iiffiiQ',*rec))
        overlay=bytearray(struct.pack('<4I',0x31525750,len(self.A.nodes),len(self.A.arcs),len(self.patches)))
        for row in sorted(self.patches):
            samples=row[-1]
            overlay.extend(struct.pack('<iiiQfffii',*row[:-1],len(samples)))
            for pair in samples:
                overlay.extend(struct.pack('<ff',*pair))
        tiles,holes=opening_mesh(self.cuts)
        # A depressed lane is visible in cuts only. The surface road over
        # the closed part of a tube remains usable at its initial elevation.
        assert all(s.intersection(holes).area<.9 for s in self.bores)
        data={'PilotPassages.bin':lanes,'PilotGrades.bin':overlay,
              'PilotOpenings.bin':write_surfaces(self.strips,self.ranges,tiles)}
        for name,content in data.items():
            (dest/name).write_bytes(content)
        return {f:digest(dest/f) for f in data}


def run(cache,atlas,national,inventory,scratch):
    audit=Audit(cache,inventory)
    audit.national=National(national)
    directory=scratch or OUTPUT
    directory.mkdir(exist_ok=True,parents=True)
    fit=LaneGraph(audit)
    withheld=[]
    for row,n,front,tail,u,v in screen(audit,atlas):
        if n is not None:
            try:
                if row['ways'][0] in ICHON and not hasattr(fit,'legacy'):
                    fit.legacy=(len(fit.fresh),len(fit.links))
                fit.plan(row,n,front,tail,u,v)
                continue
            except Unresolved as err:
                row['reason']=str(err)
        withheld.append(row)
    built=[r for r in fit.entries if r['ways'][0] in ICHON]
    if len(built)!=2 or built[0]['anchors'][1]!=built[1]['anchors'][1]:
        raise ValueError('Check the twin bores at Ichon: '+str([(r['ways'],r['reason']) for r in withheld if r['ways'][0] in ICHON]))
    print('Selected',len(fit.entries),'withheld',len(withheld),Counter(r['reason'] for r in withheld))
    from pilot_separation import Crossings
    Crossings(fit,atlas,require).apply(directory,Unresolved)
    result=dict(selected=fit.entries,withheld=withheld,national=digest(national/"roads.jsonl"),
                note='OSM geometry and direction. Compare against MOLIT inventory. Heights, lighting and pavement widths are modeled.',
                inputs={p.name:digest(p) for p in [cache/'BoreInput'/'graph.bin',cache/'ways.jsonl',cache/'refs.jsonl',inventory,atlas]},
                new_nodes=len(fit.fresh),directed_links=len(fit.links),updated_links=len(fit.patches))
    output=directory/'Passages.json'
    output.write_text(json.dumps(result,ensure_ascii=False,indent=1)+'\n')
    result['files']=fit.write(scratch or METRO)
    output.write_text(json.dumps(result,ensure_ascii=False,indent=1)+'\n')
    print('New nodes',len(fit.fresh),'directed links',len(fit.links),'regraded',len(fit.patches))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('cache','atlas','national','inventory'):
        p.add_argument(name,type=Path)
    p.add_argument('--scratch',type=Path)
    run(**vars(p.parse_args()))
