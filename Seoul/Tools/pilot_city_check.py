"""Match missing in-game speed information against directed Korean ITS links.

Only reads local project sources. Regenerate from the same atlas-cache and
sv-cache that built this game. No provider-specific travel data is retained.
"""
import argparse,collections,csv,hashlib,json,math,struct
from pathlib import Path
import numpy as np
import shapely as g
ROOT=Path(__file__).resolve().parents[1]
DATA=ROOT/'Reference/Pilot'
BOUNDS=ROOT/'Reference/Atlas/Bounds.json'
METRO=ROOT/'Content/Metro'
OUT=ROOT/'Source/Seoul/Public/PilotStreetLimits.inl'

def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def zones(xy):
    regs=json.loads(BOUNDS.read_bytes())
    polys=[g.Polygon(v['ring']).buffer(0) for v in regs]
    tree=g.STRtree(polys)
    hits=tree.query(g.points(np.asarray(xy)),predicate='within')
    out=np.full(len(xy),'Outside',dtype=object)
    for a,b in zip(*hits):
        out[a]=regs[b]['name'] if out[a]=='Outside' else 'Boundary'
    return out

def plans(key):
    p=METRO/'Boulevard'/(key+'.bin')
    buf=p.read_bytes()
    tag,n=struct.unpack_from('<II',buf)
    assert tag==0x424c5631
    pos=8
    result=[]
    for i in range(n):
        length,phase,posted,runs=struct.unpack_from('<ffii',buf,pos)
        result.append((length,posted))
        pos+=16+8*runs
    assert pos==len(buf)
    return result

def compile_speeds(atlas,its,cache):
    source=its/'roads.jsonl'
    rows=[]
    for _,r,s in map(json.loads,source.open()):
        if r[2] and r[4]=='000' and r[5]=='0' and 1<=r[1]<=8:
            rows.append((r,s))
    shapes=g.from_wkb([s for r,s in rows])
    tree=g.STRtree(shapes)
    names=np.array([r[2] for r,s in rows],dtype=object)
    speeds=np.array([int(r[3] or 0) for r,s in rows])
    tags=json.loads((cache/'matched.json').read_bytes())
    updates={(v['tile'],v['index']):v for v in json.loads((DATA.parent/'Survey/Roads.json').read_bytes())}
    maps={}
    existing={}
    cells=[]
    probes=[]
    for tile,idx,way,width,n,_,flags,kind,name,points in map(json.loads,(atlas/'roads.jsonl').open()):
        if flags&3 or not name or kind not in {'primary','secondary','tertiary','residential','unclassified'}:continue
        src=tags.get(str(way),{})
        if src.get('name')!=name or any(k.startswith('maxspeed:') for k in src) or src.get('tunnel') or src.get('bridge'):continue
        if tile not in maps:maps[tile]=plans(tile)
        length,posted=maps[tile][idx]
        patch=updates.get((tile,idx))
        if patch:posted=patch['new'][2]
        existing[tile,idx]=posted,str(src.get('maxspeed',''))
        if length<10 or width<4.6 or n<1:continue
        line=g.LineString(points)
        if abs(line.length-length)>.19:continue
        j=len(cells)
        # Sample the whole way at <= 4m intervals, including the endpoints.
        ks=np.linspace(.03,length-.03,max(6,math.ceil(length/4)+1))
        cells.append((tile,idx,way,width,n,flags,kind,name,length,len(ks)))
        probes.extend((j,t) for t in ks)
    links={}
    for s in (atlas/'roads.jsonl').open():
        tile,idx,way,_,_,_,_,_,_,points=json.loads(s)
        if tile in maps:links[tile,idx]=g.LineString(points)
    if not probes:raise ValueError('No eligible streets')
    group,t=np.array(probes).T
    group=group.astype(int)
    line=np.array([links[v[0],v[1]] for v in cells],object)[group]
    def at(lines,dist):return g.line_interpolate_point(lines,np.maximum(0.,dist))
    def axis(lines,dist):
        v=g.get_coordinates(at(lines,dist+1.6))-g.get_coordinates(at(lines,dist-1.6))
        return v/np.maximum(np.linalg.norm(v,axis=1)[:,None],.001)
    p=at(line,t)
    f=axis(line,t)
    u,v=tree.query(p,predicate='dwithin',distance=8.)
    labels=np.array([r[7] for r in cells],object)
    take=names[v]==labels[group[u]]
    u=u[take];v=v[take]
    along=g.line_locate_point(shapes[v],p[u])
    d=g.distance(shapes[v],p[u])
    cosines=(f[u]*axis(shapes[v],along)).sum(axis=1)
    choices=collections.defaultdict(list)
    for k,i,gap,dot in zip(u,v,d,cosines):
        j=group[k]
        if abs(dot)<.965 or gap>min(6.5,1.5+cells[j][3]*.46):continue
        choices[j].append((int(k),int(i),float(gap),float(dot)))
    accepted=[]
    points=[]
    rejection=collections.Counter()
    for j,c in enumerate(cells):
        tile,idx,way,width,n,flags,kind,name,length,count=c
        candidates=choices[j]
        one=bool(flags&8)
        seen={(k,dot>0) for k,i,gap,dot in candidates}
        if len(seen)!=count*(1 if one else 2) or one and any(not sign for k,sign in seen):
            rejection['incomplete or opposing']+=1;continue
        limits={int(speeds[i])for k,i,gap,dot in candidates}
        if len(limits)!=1 or not limits.issubset({20,30,40,50,60}):
            rejection['conflicting or unsupported speed']+=1;continue
        gap=max(r[2]for r in candidates)
        cos=min(abs(r[3]) for r in candidates)
        if gap>5.5 or cos<.979:
            rejection['insufficient alignment']+=1;continue
        codes=sorted({rows[i][0][0]for k,i,_,_ in candidates})
        dates=sorted({rows[i][0][6] for k,i,_,_ in candidates})
        x,y=map(int,tile.split('_'))
        shape=links[tile,idx]
        points.append(shape.interpolate(.5,normalized=True).coords[0])
        posted,explicit=existing[tile,idx]
        speed=next(iter(limits))
        status=('already' if speed==posted else 'conflict' if explicit and str(speed)!=explicit else
                'confirmed' if explicit else 'missing' if not posted else 'conflict')
        accepted.append(dict(previous=posted,explicit=explicit,status=status,tile_x=x,tile_y=y,slot=idx,way=way,name=name,kmh=next(iter(limits)),metres=round(length,3),flags=flags,
                             probes=count,directions=1 if one else 2,max_gap_m=round(gap,3),min_cosine=round(cos,5),
                             its_links=' '.join(codes),updates=' '.join(map(str,dates))))
    # Recheck complete OSM tags even for roads without a continuous ITS match.
    # A sign from a slip road, school zone or timed restriction must not
    # become an unconditional speed limit for the whole carriageway.
    seen={(a['tile_x'],a['tile_y'],a['slot']) for a in accepted}
    exact=json.loads((cache/'full-speed.json').read_bytes())
    if exact['source']!=json.loads((DATA/'Rules.json').read_bytes())['osm_sha256']:
        raise ValueError('Different OSM snapshot')
    if sha(source)!=json.loads((DATA/'LaneAudit.json').read_bytes())['its_source_sha']:
        raise ValueError('Different national road snapshot')
    for j,c in enumerate(cells):
        tile,idx,way,width,n,flags,kind,name,length,count=c
        x,y=map(int,tile.split('_'))
        if (x,y,idx) in seen:continue
        posted,explicit=existing[tile,idx]
        tag=exact['ways'].get(str(way),{})
        if explicit not in {'20','30','40','50','60'} or tag.get('maxspeed')!=explicit:continue
        if tag.get('name')!=name or tag.get('highway')!=kind:continue
        if any('conditional' in k or k.startswith('maxspeed:') and k not in ('maxspeed:type','maxspeed:source') for k in tag):continue
        if any(k in tag for k in ('tunnel','bridge','indoor','covered','construction','area','junction')):continue
        if tag.get('layer','0')!='0' or tag.get('access','yes') not in ('yes','public') or tag.get('motor_vehicle','yes')!='yes':continue
        speed=int(explicit)
        if posted and speed>=posted:continue
        shape=links[tile,idx]
        # A nearby same-name national link that disagrees vetoes the change,
        # even if it did not qualify as a whole-fragment match above.
        nearby=tree.query(shape,predicate='dwithin',distance=8.)
        same=[k for k in nearby if names[k]==name]
        if any(speeds[k]!=speed for k in same):continue
        if posted and not choices[j] and tag.get('maxspeed:type')!='sign':continue
        points.append(shape.interpolate(.5,normalized=True).coords[0])
        accepted.append(dict(previous=posted,explicit=explicit,status='signed' if tag.get('maxspeed:type')=='sign' else 'osm',
                    tile_x=x,tile_y=y,slot=idx,way=way,name=name,kmh=speed,metres=round(length,3),flags=flags,
                    probes=0,directions=1 if flags&8 else 2,max_gap_m='',min_cosine='',
                    its_links=' '.join(sorted({rows[k][0][0]for k in same})),updates=' '.join(sorted({str(rows[k][0][6])for k in same}))))
    if not accepted:raise ValueError('No verified limits')
    for a,b in zip(accepted,zones(points)):a['district']=b
    accepted.sort(key=lambda a:(a['tile_x'],a['tile_y'],a['slot']))
    live=[a for a in accepted if a['district'] not in ('Outside','Boundary')]
    with (DATA/'StreetLimits.csv').open('w',encoding='utf-8',newline='')as f:
        w=csv.DictWriter(f,fieldnames=list(live[0]));w.writeheader();w.writerows(live)
    with OUT.open('w') as f:
        f.write('// Generated from national links and OSM by Tools/pilot_city_check.py.\n')
        for a in live:
            if a['status'] not in ('missing','confirmed','signed','osm'):continue
            f.write(' {%d,%d,%d,%d,%d,%d,%.3f},\n'%tuple(a[k] for k in ('tile_x','tile_y','slot','flags','previous','kmh','metres')))
    meta=dict(eligible=len(cells),rejections=dict(rejection),outside_or_boundary=len(accepted)-len(live),counts=dict(collections.Counter(v['status'] for v in live)),
              method='ITS checks require a continuous directional surface match on every probe. OSM-only corrections use exact way IDs and unconditional speed tags and reject conflicting nearby same-name ITS links. Districts use fragment midpoints.',
              source='National ITS MOCT_LINK snapshot used in Seoul. OpenStreetMap road names and game mesh slots.',
              sources={'atlas':sha(atlas/'roads.jsonl'),'its':sha(source),'bounds':sha(BOUNDS),'osm':sha(cache/'matched.json')},
              table=sha(DATA/'StreetLimits.csv'),runtime=sha(OUT))
    (DATA/'StreetLimits.json').write_text(json.dumps(meta,indent=2)+'\n')
    print('Matched',len(live),'limits in',len(set(a['district'] for a in live)),'districts covering',round(sum(a['metres'] for a in live)/1000,2),'km')
    print(rejection,meta['counts'])

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('atlas','its','cache'):p.add_argument(name,type=Path)
    a=p.parse_args()
    compile_speeds(a.atlas,a.its,a.cache)

