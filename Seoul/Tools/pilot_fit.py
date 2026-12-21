"""Conservative registration of level, two-way roads to Seoul A058 paint.

A reference profile uses a centreline and two parallel side markings observed
together. The lane count, legal access, source features and network topology
are invariant. The same mesh and routing vertices move in metres. The road
network must subsequently be exported, remeasured for obstacles and driven.
"""
from __future__ import annotations
import argparse
from collections import Counter,defaultdict
from pathlib import Path
import json
import math
import struct
import numpy as np
import shapely as g
from pilot_realign import tile_road_offsets
from connection_build import land,raw
from pilot_rules import METRO, OUTPUT, graph, digest
from pilot_records import rows,load


def suggestions(cache,scan):
    n,e=graph(cache)
    data=np.load(scan)
    if (not data['city'] or str(data['graph'])!=digest(cache/'graph.bin') or
            str(data['register'])!=digest(OUTPUT/'CurrentLines.csv')):
        raise ValueError('Registration requires the same unmodified city profile')
    ref,sections=data['ref'],data['sections']
    support={}
    for k in np.flatnonzero(ref['count']):
        q=ref[k]
        if q['length']<8 or e[k]['lanes']%2 or e[k]['width']<5.5:
            continue
        lo=int(q['first'])
        v=sections[lo:lo+int(q['count'])]
        s=np.flatnonzero((v['l_id']>=0)&(v['r_id']>=0))
        if len(s)<4:
            continue
        a=v[s]
        dl=a['centre']-a['left']
        dr=a['right']-a['centre']
        w=float(q['width'])/2.
        # Allow small shoulders and painted strips, guard against unequal
        # carriageways, bus bays, median islands and the next parallel road.
        ok=(abs(dl-dr)<1.4)&(abs(dl-w)<min(1.6,.28*w))&(abs(dr-w)<min(1.6,.28*w))
        s=s[ok]
        if len(s)<4:
            continue
        for m,near in enumerate([s,s[::-1]]):
            at=(near+.5)*q['step']
            t=at if m==0 else q['length']-at
            tcut=np.flatnonzero(np.diff(t)>4.6)
            span=int(tcut[0]+1)if len(tcut)else len(t)
            span=min(span,int(np.searchsorted(t,t[0]+18.)))
            if t[0]>10.6 or span<4:
                continue
            obs=v[near[:span]]
            # Blend all three traces to reject a single noisy centre mark.
            observed=(obs['centre']*2+obs['left']+obs['right'])/4.
            shift=float(np.median(observed))
            spread=float(np.percentile(abs(observed-shift),90))
            if spread>.54 or abs(shift)>4.5:
                continue
            u=q['direction'].astype(float)
            direction=u[::-1]*[-1.,1.]
            j=int(e[k]['b' if m else 'a'])
            pair=tuple(sorted(map(int,(e[k]['a'],e[k]['b']))))
            support[j,pair]=dict(edge=int(k),observed=round(shift,3),scatter=round(spread,3),
                normal=direction.round(8).tolist(),near_m=round(float(t[0]),2),stations=span,
                width_m=round(float(q['width']),5),
                cross_sections=[[int(x['l_id']),int(x['mid']),int(x['r_id']),
                                 *(round(float(x[key]),5) for key in ('left','centre','right'))]
                                for x in obs],
                shapes=sorted({int(i)for key in ('mid','l_id','r_id')for i in obs[key]}))
    return n,e,support


def propose(cache,scan):
    n,e,support=suggestions(cache,scan)
    tags=load(cache/'matched.json')
    wanted={k[0] for k in support}
    incident=defaultdict(dict)
    for i in np.flatnonzero(np.isin(e['a'],list(wanted))|np.isin(e['b'],list(wanted))):
        a,b=int(e[i]['a']),int(e[i]['b'])
        for j,o in [(a,b),(b,a)]:
            if j in wanted:
                incident[j].setdefault(o,[]).append(int(i))
    veto=Counter()
    selected={}
    base=raw(METRO/'lanes.bin')
    for k in sorted(wanted):
        adj=incident[k]
        arcs=sorted({i for ii in adj.values() for i in ii})
        group=e[arcs]
        if (len(adj)!=2 or len(arcs)!=4 or (group['flags']&(2|8|32|64|128)).any() or
                np.ptp(group['width'])>.51 or np.ptp(group['lanes']) or
                any(len(v)!=2 for v in adj.values())):
            veto['junction_or_grade']+=1
            continue
        src=sorted(set(map(int,group['way'])))
        label=[tags.get(str(w),{})for w in src]
        names={r.get('name') for r in label}
        if len(names)!=1 or not next(iter(names)) or any(
                r.get('layer','0')!='0' or r.get('bridge','no')!='no' or r.get('tunnel','no')!='no'
                for r in label):
            veto['identity']+=1
            continue
        old=n['p'][k]
        links=sorted(adj)
        segs=n['p'][links]-old
        lens=np.linalg.norm(segs,axis=1)
        if min(lens)<10. or max(lens)>200. or segs[0]@segs[1]>-.975*np.prod(lens):
            veto['corner']+=1
            continue
        fits=[support.get((k,tuple(sorted([k,i])))) for i in links]
        if not all(fits):
            veto['unsupported']+=1
            continue
        sides=np.array([np.array(item['normal'])*item['observed'] for item in fits])
        if np.linalg.norm(sides[0]-sides[1])>1.04:
            veto['disagreement']+=1
            continue
        avg=sides.mean(axis=0)
        norm=np.linalg.norm(avg)
        if norm<.78:
            veto['already_close']+=1
            continue
        # Keep some weight on OSM. Bound the transverse slope into either
        # neighbour even if that adjoining point cannot be moved.
        step=min(norm*.75,2.23,float(lens.min())*.065)
        dest=(old+avg*(step/norm)).astype('<f4').astype(float)
        if ((np.floor(dest/1000.)!=np.floor(old/1000.)).any() or
                min(abs((old+500)%1000-500))<.04 or
                not np.array_equal(struct.unpack_from('<3f',base,16+k*20),(*old,n['z'][k])) or
                abs(land(old)-n['z'][k])>.04 or abs(land(dest)-land(old))>.48):
            veto['seam_or_prior_fit']+=1
            continue
        selected[k]=dict(node=k,road=next(iter(names)),ways=src,edges=arcs,neighbours=links,
               before=old.tolist(),after=dest.tolist(),moved_m=round(float(np.linalg.norm(dest-old)),3),
               profiles=fits)
    print('Evidence at',len(wanted),'nodes. Candidate interior vertices',len(selected),veto,flush=True)
    return n,e,selected


def restrict(n,e,s,blocks,*,approaches=False,retained=None):
    """Discard unverified or conflicting edits, never alter the buildings."""
    edge_ids=sorted({k for q in s.values()for k in q['edges']})
    # The obstacle check uses the original, full building rings. Do not
    # assume a previous visual trim makes room for a registration change.
    coords=n['p'][np.unique(np.r_[e['a'][edge_ids],e['b'][edge_ids]])]
    tiles=set()
    for x,y in coords:
        for i in range(int((x-260)//1000),int((x+260)//1000)+1):
            for j in range(int((y-260)//1000),int((y+260)//1000)+1):
                tiles.add(f'{i}_{j}')
    polygons=[]
    reviewed=set()
    for line in blocks.open('rb'):
        if line.split(b'"',2)[1].decode() not in tiles:
            continue
        tile,i,tag,height,category,levels,registry,title,kind,shell,holes=json.loads(line)
        if retained and tag in retained:
            reviewed.add(len(polygons))
            polygons.append(retained[tag])
        else:
            polygons.append(g.Polygon(shell,holes or []))
    if not polygons:
        raise ValueError('No original building geometry')
    index=g.STRtree(polygons)
    def clearance(a,b):
        line=g.LineString([a,b])
        key=index.nearest(line)
        return float(line.distance(index.geometries[key]))
    selected=dict(s)
    while selected:
        drop=set()
        p=n['p'].copy()
        for k,v in selected.items():
            p[k]=v['after']
        for k,v in selected.items():
            half=float(e[v['edges'][0]]['width'])*.5
            clear=[]
            for b in v['neighbours']:
                old=n['p'][b]-n['p'][k]
                fresh=p[b]-p[k]
                dist=np.linalg.norm(fresh)
                room=clearance(p[b],p[k])
                before=clearance(n['p'][b],n['p'][k])
                clear.append([round(before,3),round(room,3)])
                if approaches:
                    # A minor street can already be narrower than the mapped
                    # width near a facade. Protect every building separately.
                    # An edit cannot introduce or worsen a narrow section.
                    width=max(float(e[i]['width']) for i in v['edges'] if b in (e[i]['a'],e[i]['b']))
                    half=.5*width
                    edge=g.LineString([p[b],p[k]])
                    old_edge=g.LineString([n['p'][b],n['p'][k]])
                    for m in index.query(edge,predicate='dwithin',distance=half+.22):
                        obstacle=polygons[m]
                        if m in reviewed and edge.distance(obstacle)>=half-.01:
                            continue
                        if edge.distance(obstacle)<old_edge.distance(obstacle)-.015:
                            drop.add(k)
                            if b in selected:
                                drop.add(b)
                            break
                if ((room<1.58 if approaches else room<min(before-.02,half+.22) or room<half-.23) or
                    abs(land(p[b])-land(p[k]))>.18*dist or
                    old@fresh<.997*np.linalg.norm(old)*dist):
                    drop.add(k)
                    if b in selected:
                        drop.add(b)
            v['building_clearance_m']=clear
        if not drop:
            break
        for k in drop:
            del selected[k]
    print('After grade, slope and building checks',len(selected),flush=True)
    return selected


def placement(items,atlas):
    by_way=defaultdict(dict)
    pending=set()
    included=defaultdict(list)
    for k,t in items.items():
        for way in t['ways']:
            by_way[way][tuple(t['before'])]=k
    offsets={}
    for s in atlas.open():
        tile,idx,way,_,_,_,flags,_,_,points=json.loads(s)
        if way not in by_way or flags&1:
            continue
        name=tile+'.bin'
        if name not in offsets:
            rawdata=raw(METRO/name)
            offsets[name]=rawdata,tile_road_offsets(rawdata)
        data,details=offsets[name]
        start,count=details[idx]
        if len(points)!=count:
            raise ValueError('Road mesh changed')
        for pos in range(count):
            loc=start+12*pos
            xy=struct.unpack_from('<ff',data,loc)
            k=by_way[way].get(xy)
            if k is None:
                continue
            if flags&2 or np.linalg.norm(xy-np.array(points[pos][:2]))>.003:
                pending.add(k)
                continue
            included[k].append([way,tile,idx,pos,loc])
    for k,v in items.items():
        if not included[k] or set(v['ways'])!={m[0] for m in included[k]}:
            pending.add(k)
        v['mesh']=included[k]
    return {k:v for k,v in items.items() if k not in pending}


def alignment(previous,items,*,measured=False):
    """Compose with the tested fork and earlier surveyed node edits."""
    header,groups,count=struct.unpack_from('<3i',previous)
    if header!=0x31474c41 or len(previous)!=12+36*groups+12*count:
        raise ValueError('Unrecognised alignment buffer')
    old=defaultdict(dict)
    i=12
    for _ in range(groups):
        key,m=struct.unpack_from('<32si',previous,i)
        i+=36
        dest=old[key.rstrip(b'\0').decode('ascii')]
        for _ in range(m):
            pos,values=struct.unpack_from('<i8s',previous,i)
            dest[pos]=values
            i+=12
    def add(key,pos,x,y):
        pair=struct.pack('<ff',x,y)
        if pair[:4]==pair[4:]:
            return
        if pos in old[key] or abs(x-y)>(14.5 if measured else 2.5):
            raise ValueError('Overlapping or excessive adjustment')
        old[key][pos]=pair
    base=raw(METRO/'lanes.bin')
    for k,v in items.items():
        a,b=v['before'],v['after']
        for axis,(x,y)in enumerate(zip(a,b,strict=True)):
            add('lanes.bin',16+20*k+4*axis,x,y)
            for _,tile,_,_,loc in v['mesh']:
                add(tile+'.bin',loc+4*axis,x,y)
        z=struct.unpack_from('<f',base,16+k*20+8)[0]
        add('lanes.bin',16+20*k+8,z,land(b))
    if measured:
        if count or groups or len(items)!=4 or set(old)!={'-13_6.bin','lanes.bin'}:
            raise ValueError('Expected the four measured road vertices')
        header=0x32474c41
    blob=bytearray(struct.pack('<3i',header,len(old),sum(map(len,old.values()))))
    for name,entries in sorted(old.items()):
        blob.extend(struct.pack('<32si',name.encode('ascii'),len(entries)))
        for pos,h in sorted(entries.items()):
            blob.extend(struct.pack('<i8s',pos,h))
    return blob


def reject_obstacles(cache,n,e,fits,prior,blocks):
    file=OUTPUT/'AlignmentVeto.json'
    if not file.exists():
        return fits
    log=load(file)
    import hashlib
    payload=alignment(prior.read_bytes(),fits)
    if (digest(cache/'graph.bin')!=log['graph'] or digest(prior)!=log['baseline'] or
            hashlib.sha256(payload).hexdigest()!=log['trial']):
        raise ValueError('Remeasure the new candidate street geometry before using the obstacle veto')
    blocked=set()
    for issue in log['collisions']:
        links=sorted(k for k,v in fits.items()if issue['edge'] in v['edges'])
        if not links or links!=issue['nodes'] or not issue['cause']:
            raise ValueError('Obstacle veto refers to a different street')
        blocked.update(links)
    return restrict(n,e,{k:v for k,v in fits.items()if k not in blocked},blocks)


def publish(cache,items,prior,atlas,blocks,out=None):
    if not items:
        raise ValueError('No verified interior shifts')
    old=prior.read_bytes()
    data=alignment(old,items)
    file=(out or METRO)/'PilotAlignment.bin'
    overview=dict(method='Two adjoining sections per level vertex, two kerb-side traces and a yellow centreline. Each side must support the same adjustment. Retain 25 percent or more weight on OSM. Limit offsets to 2.23 m, check changes against terrain, original buildings and the original mesh. No new turns or altered access.',
       source='Seoul public line register, A058_L and the OA-15537 workbook, with OpenStreetMap',
       shapes_sha256=digest(OUTPUT/'CurrentLines.csv'),base_sha256=digest(prior),
       blocks_sha256=digest(blocks),atlas_sha256=digest(atlas),
       prior_graph_sha256=digest(cache/'graph.bin'),sha256=__import__('hashlib').sha256(data).hexdigest(),
       roads=len({x['road']for x in items.values()}),nodes=len(items),
       edges=len({k for x in items.values()for k in x['edges']}),
       max_move=max(v['moved_m']for v in items.values()),updates=list(items.values()))
    (out or OUTPUT).mkdir(parents=True,exist_ok=True)
    file.write_bytes(data)
    (out or OUTPUT).joinpath('StreetAlignment.json').write_text(json.dumps(overview,indent=1,ensure_ascii=False)+'\n')
    print('Roads',overview['roads'],'nodes',len(items),'affected links',overview['edges'])


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('cache',type=Path,help='Assembled network after the existing fork adjustment')
    p.add_argument('scan',type=Path,help='All-city paired paint profile of the same graph')
    p.add_argument('prior',type=Path,help='Combined prior alignment overlay, up to and including the fork')
    p.add_argument('atlas',type=Path,help='Original roads.jsonl')
    p.add_argument('blocks',type=Path,help='Original blocks.jsonl')
    p.add_argument('--out',type=Path)
    a=p.parse_args()
    n,e,proposals=propose(a.cache,a.scan)
    fits=restrict(n,e,placement(proposals,a.atlas),a.blocks)
    fits=reject_obstacles(a.cache,n,e,fits,a.prior,a.blocks)
    publish(a.cache,fits,a.prior,a.atlas,a.blocks,a.out)

