"""Suppress procedural lane lines through registered, physically matched crossings.
Verify circulating paint against the same way direction used in drive planning.
Coordinates are in east/south metres. This operation cannot change the routing graph.
"""
from pathlib import Path
import argparse,json,math,hashlib,struct,csv
from collections import Counter,defaultdict

import numpy as np
import shapely as g
from footway_roads import Streets
from pilot_visitor_lanes import write,coords,digest
from pilot_rules import graph,REVERSE

def boulevard(db):
    patch=(db/'Survey/Corrections.bin').read_bytes()
    tag,add,n=struct.unpack_from('<3i',patch)
    if tag!=0x53565231:raise ValueError('Corrections version')
    k=12+20*add
    changes={}
    for _ in range(n):
        f,size=struct.unpack_from('<32si',patch,k)
        k+=36
        path=f.split(b'\x00',1)[0].decode()
        if path.startswith('Boulevard/'):
            changes[path]=[struct.unpack_from('<iiII',patch,k+i*16) for i in range(size)]
        k+=size*16
    out={}
    for file in sorted((db/'Boulevard').glob('*.bin')):
        data=bytearray(file.read_bytes())
        for p,num,old,new in changes.get(file.relative_to(db).as_posix(),[]):
            if data[p:p+num]!=struct.pack('<I',old)[:num]:raise ValueError('Stale survey')
            data[p:p+num]=struct.pack('<I',new)[:num]
        tag,n=struct.unpack_from('<ii',data)
        if tag!=0x424c5631:raise ValueError(file)
        off=8
        for j in range(n):
            total,phase,limit,num=struct.unpack_from('<ffii',data,off)
            off+=16
            ranges=[struct.unpack_from('<ff',data,off+i*8)for i in range(num)]
            out[file.stem,j]=(total,ranges)
            off+=8*num
        if off!=len(data):raise ValueError('Incomplete data')
    return out

def csvrows(file):
    with file.open(encoding='utf-8-sig',newline='')as f:return list(csv.DictReader(f))

def paint(project,walk,cache,study,output):
    db=project/'Content/Metro'
    ref=project/'Reference'
    output.mkdir(parents=True,exist_ok=True)
    streets=Streets(walk)
    lines=streets.lines
    tree=streets.segment_tree()
    no_change={r['id'] for r in json.loads(study.read_bytes())['cases'] if 'fit'in r}
    plans=boulevard(db)
    source=ref/'Footways/CrossingAssignments.csv'
    rows=csvrows(source)
    allowed={'A004_A','registered','Atlas shape'}
    reserved=set(json.loads((ref/'Pilot/StreetFits.json').read_bytes())['streets'])
    tags=json.loads((cache/'matched.json').read_bytes())
    def supported(j):
        if streets.flags[j]&(1|2|32|64|128) or streets.blocked[j]:return False
        t=tags.get(str(streets.way[j]),{})
        if (t.get('bridge','no')!='no' or t.get('tunnel','no')!='no' or t.get('covered','no')!='no'
            or t.get('layer','0')!='0' or t.get('junction') in ('roundabout','circular')):return False
        k=streets.tile[j],int(streets.order[j])
        return f'r:{k[0]}:{k[1]}' not in reserved
    out=[];indices=defaultdict(list); filtered=Counter()
    for row in rows:
        ix=int(row['id'])
        if ix in no_change or row['source'] not in allowed or not row['register'].startswith('06-'):continue
        x,y,vx,vy,length,width=[float(row[q])for q in ('east','south','dx','dy','length','width')]
        if not (2.4<=width<=11.5 and 4.8<=length<=65. and abs(math.hypot(vx,vy)-1.)<.001):continue
        p=np.array([x,y]);v=np.array([vx,vy])
        chord=g.LineString([p-v*length*.5,p+v*length*.5])
        hit=tree.query(chord,predicate='intersects')
        local={}
        for seg in sorted(hit):
            base=streets.ids[seg]
            if not supported(base):continue
            off=abs(streets.axis[seg]@v)
            if off>.342 or streets.length[seg]<.15:continue
            width_road=streets.width[base]
            point=chord.intersection(tree.geometries[seg])
            if not g.is_valid(point) or point.geom_type!='Point':continue
            co=math.sqrt(1-off**2)
            # Require most of both halves on this street. A divided crossing
            # may legitimately intersect two different ground carriageways.
            margin=length*.5-point.distance(g.Point(p))
            if margin*co<width_road*.34:continue
            tile=str(streets.tile[base]);order=int(streets.order[base]);road_key=(tile,order)
            total,runs=plans[road_key]
            if abs(total-lines[base].length)>.065:continue
            station=float(lines[base].project(point))
            reach=(width*.5+streets.half[base]*off)/co+.25
            start,end=max(0.,station-reach),min(total,station+reach)
            if end-start<width*.6:continue
            overlap=sum(max(0.,min(b,end)-max(a,start))for a,b in runs)
            if overlap<.05:continue
            if road_key in local and abs(local[road_key]['station']-station)>.1:
                filtered['ambiguous']+=1
                local[road_key]=dict(station=-1000.)
                continue
            tx,ty=map(int,tile.split('_'))
            lat,lon=coords(x,y)
            local[road_key]=dict(site=ix,register=row['register'],source=row['source'],tx=tx,ty=ty,road=order,
               station=round(station,4),length=round(total,5),start=round(start,4),end=round(end,4),overlap_m=round(overlap,3),
               way=int(streets.way[base]),street=str(streets.name[base]),lat=lat,lon=lon)
        for key,r in local.items():
            if r['station']>=0:out.append(r)
    out.sort(key=lambda r:(r['tx'],r['ty'],r['road'],r['start'],r['site']))
    for r in out:indices[r['tx'],r['ty'],r['road']].append(r)
    removed=0.
    for (tx,ty,road),group in indices.items():
        length,runs=plans[f'{tx}_{ty}',road]
        old=sum(b-a for a,b in runs)
        for r in group:
            s,t=r['start'],r['end']
            keep=[]
            for a,b in runs:
                if b<=s or a>=t:keep.append((a,b));continue
                if s-a>3.25:keep.append((a,s))
                if b-t>3.25:keep.append((t,b))
            runs=keep
        removed+=old-sum(b-a for a,b in runs)
    raw=(db/'PilotRules.bin').read_bytes()
    version,count=struct.unpack_from('<II',raw)
    rules=np.frombuffer(raw,dtype='u1',count=count,offset=20)
    nodes,edges=graph(cache)
    if count!=len(edges):raise ValueError('Wrong rules catalogue')
    circles={int(key)for key,t in tags.items()if t.get('junction')=='roundabout' and t.get('oneway')is None}
    loop=[];reject=Counter()
    for key in sorted(circles):
        ids=np.flatnonzero(edges['way']==key)
        props=rules[ids]
        permitted=ids[(props&(REVERSE|1|32))==0]
        reversed_ids=ids[(props&REVERSE)!=0]
        if not len(permitted)or set(zip(edges['a'][permitted],edges['b'][permitted]))!=set(zip(edges['b'][reversed_ids],edges['a'][reversed_ids])):
            reject['no reciprocal proof']+=1;continue
        # The drivable half of the graph has to agree with the source path.
        p=nodes['p'][edges['a'][permitted]]
        q=nodes['p'][edges['b'][permitted]]
        segments=g.linestrings(np.stack([p,q],axis=1))
        axes=(q-p)/np.maximum(.001,np.linalg.norm(q-p,axis=1))[:,None]
        geom_index=g.STRtree(segments)
        for j in np.flatnonzero(streets.way==key):
            if streets.flags[j]&(1|2|8|32|64|128) or streets.blocked[j]:
                reject['elevated, closed or already one way']+=1;continue
            tile,order=str(streets.tile[j]),int(streets.order[j])
            if f'r:{tile}:{order}' in reserved:reject['special mesh']+=1;continue
            pts=np.array(lines[j].coords)
            valid=np.linalg.norm(np.diff(pts,axis=0),axis=1)>.08
            v=np.diff(pts,axis=0)[valid]
            v=v/np.linalg.norm(v,axis=1)[:,None]
            origin=g.points((pts[:-1]+pts[1:])[valid]*.5)
            a=geom_index.nearest(origin)
            if not len(a) or np.max(g.distance(origin,segments[a]))>.32 or np.min((v*axes[a]).sum(axis=1))<.966:
                reject['unconfirmed direction']+=1;continue
            tx,ty=map(int,tile.split('_'))
            length,runs=plans[tile,order]
            if abs(length-lines[j].length)>.065:reject['geometry changed']+=1;continue
            lat,lon=coords(*lines[j].centroid.coords[0])
            loop.append(dict(tx=tx,ty=ty,road=order,way=key,name=tags[str(key)].get('name',''),length=round(length,5),
                width=round(float(streets.width[j]),4),lanes=int(streets.lanes[j]),permitted=len(permitted),paint_m=round(sum(b-a for a,b in runs),3),
                lat=lat,lon=lon))
    loop.sort(key=lambda r:(r['tx'],r['ty'],r['road']))
    write(output/'RoundaboutPaint.csv',loop)
    write(output/'CrosswalkPaint.csv',out)
    data=['// Generated by Tools/pilot_visitor_paint.py. Local street stations are in metres.',
          'namespace SeoulPaint {','struct Cut {int tx,ty,road,site;double length,start,end;};',
          'struct Ring {int tx,ty,road;double length,width;int lanes;};']
    for table,type_name,name,columns in [(out,'Cut','cuts','tx ty road site length start end'),(loop,'Ring','rings','tx ty road length width lanes')]:
        data.append(f'inline constexpr {type_name} {name}[]={{')
        for row in table:data.append(' {'+','.join(str(row[c]) for c in columns.split())+'},')
        data+=['};']
    data+=['}']
    (output/'MetroVisitorPaint.inl').write_text('\n'.join(data)+'\n')
    report=dict(assignments=len(rows),eligible=[q for q in sorted(allowed)],sites=len({r['site']for r in out}),segments=len(out),
       fragments=len(indices),tiles=len({(r['tx'],r['ty'])for r in out}),excluded_m=round(removed,2),circle_ways=len({r['way']for r in loop}),
       circle_fragments=len(loop),circle_source_count=len(circles),circle_visible=sum(r['paint_m']>0. for r in loop),
       circles_with_paint=len({r['way']for r in loop if r['paint_m']>0.}),declined=dict(reject),
       inputs={a.name:digest(a) for a in (db/'PilotRules.bin',cache/'graph.bin',cache/'matched.json',source,study,walk/'roads.npz')})
    (output/'VisitorPaint.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
    print({k:v for k,v in report.items()if k!='inputs'})
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for k in ('project','walk','cache','study','output'):parser.add_argument('--'+k,type=Path,required=True)
    paint(**vars(parser.parse_args()))
