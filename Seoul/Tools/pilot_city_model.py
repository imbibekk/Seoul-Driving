"""Build an offline review scene of the Seoul game. No provider calls or tile capture."""
import argparse, base64, collections, csv, gzip, hashlib, itertools, json, math, struct
from pathlib import Path
import numpy as np
import shapely as geo
from pilot_rules import graph

ROOT=Path(__file__).resolve().parents[1]
AT=ROOT/'Reference/Atlas'
P=ROOT/'Reference/Pilot'
M=ROOT/'Content/Metro'

def read(p):return json.loads(p.read_bytes())
def sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def encode(o):return json.dumps(o,ensure_ascii=False,allow_nan=False,separators=(',',':'))
def csvrows(p):
    with p.open(encoding='utf-8-sig',newline='') as f:yield from csv.DictReader(f)
def lines(path):
    with path.open(encoding='utf-8') as f:yield from map(json.loads,f)
def tile(x,y):return f'{math.floor(x/1000)}_{math.floor(y/1000)}'
def write(p,data):
    b=gzip.compress(encode(data).encode(),compresslevel=3,mtime=0)
    p.write_bytes(b'cityLoad("'+p.stem.encode()+b'","'+base64.b64encode(b)+b'")\n')
    return sha(p)

def build(atlas,net,out):
    from pilot_city_fittings import Fittings
    revised=Fittings()
    folder=out/'tiles'
    folder.mkdir(parents=True,exist_ok=True)
    inputs=read(AT/'Inputs.json')
    if sha(atlas/'blocks.jsonl')!=read(P/'Footprints.json')['blocks_sha256']:
        raise ValueError('Wrong footprint edition')
    if sha(net/'graph.bin')!=read(P/'Rules.json')['graph_sha256']:
        raise ValueError('Wrong road network')
    for path,digest in inputs['files'].items():
        if sha(M/path)!=digest:raise ValueError('Changed base tile '+path)
    catalog=read(atlas/'tiles.json')
    coverage=read(AT/'Coverage.json')
    regions=read(AT/'Bounds.json')
    zones=geo.STRtree([geo.Polygon(r['ring']).buffer(0) for r in regions])
    names=[r['name'] for r in regions]+['Outside']
    assert len(names)==26
    counts=[collections.Counter() for _ in names]
    def classify(coords,key):
        found=np.full(len(coords),25)
        if len(coords):
            ii,jj=zones.query(geo.points(np.asarray(coords)),predicate='intersects')
            np.minimum.at(found,ii,jj)
            for i,n in enumerate(np.bincount(found)):counts[i][key]+=int(n)
        return found
    def middle(points):
        lengths=[math.dist(a,b) for a,b in zip(points,points[1:])]
        remain=sum(lengths)*.5
        for a,b,d in zip(points,points[1:],lengths):
            if d and remain<=d:return [round(i+(j-i)*remain/d,3) for i,j in zip(a,b)]
            remain-=d
        return points[0]
    adjust={}
    for t in catalog:
        f=M/'Atlas'/(t+'.bin')
        if sha(f)!=coverage['streams'][t]['sha256']:raise ValueError('Atlas changed '+t)
        b=f.read_bytes()
        for n in range(struct.unpack_from('<i',b,4)[0]):
            i,old,h=struct.unpack_from('<iff',b,44+n*12)
            adjust[t,i]=[old,h]
    known={(t,i) for t,i,*_ in read(AT/'Heights.json')}
    places=collections.defaultdict(list)
    lookup=[]
    def add(k,kind,name,pos,extra='',alias=''):
        x,y=pos
        places[tile(x,y)].append([k,kind,name,pos,extra])
        if name:lookup.append([name,kind,x,y,k,alias])
    anchors=read(P/'PlaceAnchors.json')
    for a in anchors.values():counts[names.index(a['district'])]['place_spot_checks']+=1
    geometry_issues=[]
    origin=list(csvrows(P/'Origins.csv'))
    departures=list(csvrows(P/'Starts.csv'))
    for row,start in zip(origin,departures,strict=True):
        assert row['id']==start['id']
        p=[float(row[k]) for k in ('x','y')]
        a=anchors.get(row['id'])
        if a:
            if a['access']!=p or a['car']!=[float(start[k]) for k in 'xy']:raise ValueError('Stale place checks')
            p=[a['x'],a['y']]
        add(row['id'],row['type'],row['name'],p,row['line'],row['alias'])
    for t,i,d,k,name,pos,*_ in read(AT/'Fronts.json'):
        add(f'front:{t}:{i}:{k}','front',name,pos)
    for t,i,d,k,name,pos,*_ in read(AT/'Doors.json'):
        add(f'door:{t}:{i}:{k}','door','' if name=='yes' else name,pos)
    for t,d,k,kind,pos,src,vis,tags,*_ in read(AT/'Spaces.json'):
        add('space:'+k,'open space',tags.get('name',''),pos,kind)
    for group in ('Trees','Furniture'):
        for t,d,k,kind,pos,*_ in read(AT/(group+'.json')):
            add(group+':'+k,group.lower(),'',pos)
    cross=collections.defaultdict(list)
    for r in csvrows(ROOT/'Reference/Footways/CrossingAssignments.csv'):
        x,y,dx,dy,length,width=[float(r[k]) for k in ('east','south','dx','dy','length','width')]
        cross[tile(x,y)].append([r['id'],x,y,dx,dy,length,width])
    print('Indexed points',len(lookup),flush=True)
    nodes,edges=graph(net)
    xy=nodes['p']
    starts,ends=xy[edges['a']],xy[edges['b']]
    centres=(starts+ends)/2
    classify(centres,'navigation_edges')
    keys=np.floor(centres/1000).astype(int)
    bins=collections.defaultdict(list)
    for i,(x,y) in enumerate(keys):bins[f'{x}_{y}'].append(i)
    routes={}
    for e in csvrows(P/'Evidence.csv'):
        i=int(e['edge'])
        if int(edges[i]['way'])!=int(e['osm_way']):raise ValueError('Mixed edge sets')
        routes[str(i)]=[int(e['next']),*map(float,[e['end_x'],e['end_y']])]
    index={r['id']:[int(r['edge']),float(r['x']),float(r['y']),float(r['route_m']),int(r['links'])] for r in departures}
    digests={'drives':write(folder/'drives.js',[routes,index])}
    blocks=itertools.groupby(lines(atlas/'blocks.jsonl'),key=lambda r:r[0])
    roads=itertools.groupby(lines(atlas/'roads.jsonl'),key=lambda r:r[0])
    def groups(it):
        for t,group in it:yield t,list(group)
    bi,ri=groups(blocks),groups(roads)
    b,r=next(bi,None),next(ri,None)
    tiles=set(catalog)|set(places)|set(bins)|set(cross)
    road_names=set()
    bounds={}
    grand=collections.Counter()
    for t in sorted(tiles):
        buildings=[];streets=[];nav=[]
        if b and b[0]==t:
            polys=[]
            for _,i,tag,h,kind,levels,reported,name,typ,ring,holes in b[1]:
                if (t,i) in adjust:
                    old,new=adjust[t,i]
                    if abs(h-old)>.02:raise ValueError('Height mismatch')
                    h=round(new,2)
                source=2 if (t,i) in known else int(bool(reported))
                name,typ,h,source,ring,holes=revised.fix(t,i,tag,name,typ,h,source,ring,holes)
                buildings.append([i,name,typ,h,source,kind,ring,holes])
                polys.append(geo.Polygon(ring,holes))
            fixes={}
            for idx in np.flatnonzero(~geo.is_valid(polys)):
                raw=polys[idx]
                fixed=raw.buffer(0)
                row=buildings[idx]
                if fixed.is_empty or not fixed.is_valid:
                    fixes[row[0]]=('unresolved',geo.is_valid_reason(raw),0)
                    continue
                parts=sorted(geo.get_parts(fixed),key=lambda p:-p.area)
                def rings(p):
                    return [list(p.exterior.coords)[:-1],[list(k.coords)[:-1] for k in p.interiors]]
                row[6:8]=rings(parts[0])
                polys[idx]=fixed
                fixes[row[0]]=('repaired',geo.is_valid_reason(raw),[rings(p) for p in parts[1:]])
            coords=geo.get_coordinates(geo.point_on_surface(polys))
            assert len(coords)==len(buildings)
            region=classify(coords,'buildings')
            for row,pos,j in zip(buildings,coords,region):
                i,name,typ,h,src,kind=row[:6]
                counts[j][['height_estimated','height_source','height_register_match'][src]]+=1
                pt=[round(float(v),3) for v in pos]
                row.append(pt)
                if (t,i) in revised.coverage:
                    assert i not in fixes
                    row.extend([revised.coverage[t,i],'fitted'])
                if i in fixes:
                    status,reason,extra=fixes[i]
                    row.extend([extra or [],status])
                    counts[j]['outline_'+status]+=1
                    geometry_issues.append([names[j],t,i,status,reason,*pt])
                if name:lookup.append([name,'building',*pt,'b:'+t+':'+str(i),typ])
            b=next(bi,None)
        if r and r[0]==t:
            mid=[]
            for _,i,way,w,lanes,speed,flags,kind,name,pts in r[1]:
                pts,borders=revised.road(t,i,way,pts)
                at=middle(pts)
                mid.append(at)
                streets.append([i,name,kind,w,lanes,pts,at,*borders])
                if name and (name,t) not in road_names:
                    lookup.append([name,'road',*at,'r:'+t+':'+str(i),kind])
                    road_names.add((name,t))
            classify(mid,'road_fragments')
            r=next(ri,None)
        for i in bins[t]:
            q=edges[i]
            nav.append([i,*np.round(starts[i],3).tolist(),*np.round(ends[i],3).tolist(),round(float(q['width']),2),int(q['lanes'])])
        here=places[t]
        classify([p[3] for p in here],'points')
        classify([a[1:3] for a in cross[t]],'crossings')
        for k,v in zip(('buildings','roads','edges','points','crossings'),(buildings,streets,nav,here,cross[t])):
            grand[k]+=len(v)
        extents=[p for row in streets for p in row[5]]
        extents.extend(row[3] for row in here)
        extents.extend(v for row in streets for border in row[7:] for v in border)
        for _,x,y,X,Y,*_ in nav:extents.extend(((x,y),(X,Y)))
        for _,x,y,u,v,L,W in cross[t]:extents.extend(((x-L,y-L),(x+L,y+L)))
        for row in buildings:
            extents.extend(row[6])
            if len(row)>9:
                for shell,_ in row[9]:extents.extend(shell)
        if extents:
            points=np.asarray(extents)
            bounds[t]=points.min(0).tolist()+points.max(0).tolist()
        digests[t]=write(folder/(t+'.js'),[buildings,streets,nav,here,cross[t]])
    assert b is None and r is None
    assert all(grand[k]==v for k,v in inputs['totals'].items()) and grand['edges']==len(edges)
    visits=[k for k in anchors if k.startswith('landmark-')]
    for key in ('anchors','gate'):digests[key]=sha(folder/(key+'.js'))
    with (out/'Outlines.csv').open('w',encoding='utf-8-sig',newline='') as f:
        issues=csv.writer(f)
        issues.writerow(['district','tile','building','preview_status','issue','east','south'])
        issues.writerows(geometry_issues)
    digests['search']=write(folder/'search.js',lookup)
    meta=dict(tiles=sorted(tiles),visits=visits,water=[e['ring'] for e in read(P/'River.json')['water']],totals=grand,
              index={r[4]:r[:4] for r in lookup[:len(origin)] if r[4] in ('start-yonsei','start-palace')})
    meta.update(passages=revised.passages,sites=revised.extras,review=revised.check())
    from pilot_city_checks import build as audit_index
    digests['audits']=audit_index(atlas,out)
    digests['city']=write(folder/'city.js',meta)
    with (out/'Coverage.csv').open('w',encoding='utf-8-sig',newline='') as f:
        columns=['district','buildings','height_register_match','height_source','height_estimated','road_fragments','navigation_edges','points','crossings','outline_repaired','outline_unresolved','place_spot_checks','kakao_geometry_verified']
        w=csv.DictWriter(f,columns)
        w.writeheader()
        for name,c in zip(names,counts):w.writerow({k:name if k=='district' else c[k] for k in columns})
    (out/'Manifest.json').write_text(encode(dict(source='Seoul game',geometry_verified_by_kakao=False,
        graph_sha256=sha(net/'graph.bin'),files=digests,bounds=bounds,totals=grand,passages=meta["passages"],sites=meta["sites"],review=meta["review"])))
    print(len(tiles),len(lookup),grand,flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('atlas','network','output'):p.add_argument(k,type=Path)
    a=p.parse_args()
    from pilot_place_anchors import build as anchor_build
    (a.output/'tiles').mkdir(parents=True,exist_ok=True)
    anchor_build(a.atlas,a.output)
    build(a.atlas,a.network,a.output)
