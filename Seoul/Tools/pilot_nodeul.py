"""Restore the two mapped Nodeul-ro feeders to eastbound Olympic-daero.

The intermediate merge has three incomplete ways. A search that requires
both endpoints to be in the original graph misses the whole component.
Keep original IDs. Require the same named OSM node on every arm, the
actual tile mesh and agreeing directional survey samples. No networking.
"""
import argparse,json,math,struct
from collections import Counter
from pathlib import Path
import numpy as np
import shapely as g
from connection_build import land
from pilot_rules import graph
from pilot_seoripul import need
from pilot_samil import subset,meshes
from pilot_visitor_corridors import moct,support
from pilot_visitor_lanes import Survey,unit,digest

EAST,WEST,SLIP,MAIN=359930763,282907473,359930758,525856592
FORK,ARM,MERGE,END=13698704131,2868515958,3645492209,798556062
TIES={FORK:61780,ARM:61777,END:62023}
MESH={EAST:(33,5,8,3.2),WEST:(16,0,9,3.2),SLIP:(32,0,5,2.24)}
RUNS=[(EAST,FORK,MERGE),(WEST,ARM,MERGE),(SLIP,MERGE,END)]
ENTRY=282907472
SPEED=40
LINKS=[
    "https://map.kakao.com/link/by/car/Start,37.5160642,126.8630211/Approach,37.5285318,127.0309746",
    "https://map.kakao.com/link/by/car/Start,37.5160642,126.8630211/Approach,37.5453328,127.0537885",
    "https://map.kakao.com/link/by/car/Start,37.5160642,126.8630211/Approach,37.5241049,127.1280193",
    "https://map.kakao.com/link/roadview/37.5149181,126.9345534",
    "https://map.kakao.com/link/roadview/37.5157086,126.9401412",
    "https://map.kakao.com/link/roadview/37.5159511,126.9414559",
    "https://map.kakao.com/link/roadview/37.5173705,126.9448109",
    "https://map.kakao.com/link/roadview/37.5173705,126.9454682",
    "https://map.kakao.com/link/roadview/37.5170920,126.9454456",
    "https://map.kakao.com/link/roadview/37.5173255,126.9464543",
    "https://map.kakao.com/link/roadview/37.5170022,126.9480524"
]

def verify(hd,info,roads,q):
    path=g.LineString(q)
    count=math.ceil(path.length)
    d=(np.arange(count)+.5)/count*path.length
    def at(values):
        return g.get_coordinates(g.line_interpolate_point(path,values))
    xy=at(d)
    axis=unit(at(d+.4)-at(d-.4))
    sep,_=hd.check(xy,axis)
    need(np.all(sep<5.),'Missing or conflicting direction on NGII A2')
    hit,_=support(g.points(xy),axis,['']*count,roads,info)
    its=Counter(info[i][0]for i in hit if i>=0)
    return dict(metres=round(path.length,3),samples=count,within_2m=int((sep<=2.).sum()),
                max_a2_offset_m=round(float(sep.max()),3),nearby_its=dict(sorted(its.items())))

def generate(cache,source,official,hd,manifest,out,expanded,slips):
    need(expanded.resolve() not in (source.resolve(),cache.resolve()),'Use a new folder')
    n,e=graph(source)
    n,e=n.copy(),e.copy()
    N,M=len(n),len(e)
    need((N,M)==(373507,719056),'Run the Namsan pass first')
    keys={EAST,WEST,SLIP,MAIN,ENTRY}
    ways=subset(cache/'ways.jsonl',keys)
    refs={k:v[0] for k,v in subset(cache/'refs.jsonl',keys).items()}
    # This merge reuses part of an existing way. Screen all arms and
    # adjoining links again, including the two classified as endpoints.
    base=json.loads((cache/'tags.json').read_bytes())
    independent=json.loads(slips.read_bytes())
    need(base['pbf_sha256']==independent['pbf'],'Different extract at Nodeul-ro')
    bars={k for item in base['barriers'].values() for k in item[3]}
    turns={k for _,_,members,_,_ in base['turns'] for role,kind,k in members if kind=='w'}
    need(not(keys&(turns|bars)),'Recheck movement or barrier at Nodeul-ro')
    for k in keys:
        date,seq,detail=independent['links'][str(k)]
        need(seq==refs[k] and detail.get('oneway')=='yes','Changed Nodeul approach')
        if k in (WEST,EAST,SLIP):
            need(detail=={'highway':'trunk_link','oneway':'yes'},'New arm restriction or lane information')
    mesh=meshes('-3_6')
    for k,ref,id,side in [(EAST,FORK,126124,'b'),(ENTRY,ARM,125990,'b'),(MAIN,END,126436,'a')]:
        need(refs[k].count(ref)==1 and int(e[id]['way'])==k and int(e[id][side])==TIES[ref] and
             math.dist(ways[k][1][refs[k].index(ref)],n['p'][TIES[ref]])<.014,'Wrong road junction')
    for k in (WEST,SLIP):
        need(not np.any(e['way']==k),'Duplicate slip')
    need(not np.any((e['a']==TIES[FORK])&(e['way']==EAST)),'Approach already connected')
    survey=Survey(hd,manifest)
    info,roads=moct(official)
    official_links={v[0]:v for v in info}
    for code,v in [('1190043600',40),('1190043500',40),('1190000101',80)]:
        need(official_links[code][2:4]==['올림픽대로',v],'Changed national reference')
    points=[];arcs=[];reports=[];ties=TIES.copy();all_points={}
    for k,start,end in RUNS:
        props,xy=ways[k]
        need(props.get('highway')=='trunk_link' and props.get('oneway')=='yes' and
             all(props.get(a,'no')=='no' for a in ('tunnel','bridge','covered')) and
             props.get('layer','0')=='0' and not props.get('access') and not props.get('car'),
             'Recheck ramp status')
        i,j,size,width=MESH[k]
        w,flags,lanes,part=mesh[i]
        ids=refs[k][j:];q=np.array(xy[j:],float)
        need(len(ids)==len(q)==size-j and (ids[0],ids[-1])==(start,end),'Changed arm endpoints')
        need(flags==8 and lanes==1 and abs(width-w)<.01 and len(part)==size and
             np.max(abs(part[j:,:2]-q))<.015,'Changed rendered segment')
        check=verify(survey,info,roads,q)
        check.update(way=k,mesh=i,first_segment=j+1,osm_nodes=ids)
        reports.append(check)
        for r,p,z in zip(ids,q,land(q)):
            if r not in ties:
                ties[r]=N+len(points)
                points.append((np.float32(p),np.float32(z),-1))
            if r in TIES:
                need(math.dist(n['p'][ties[r]],p)<.015 and abs(n['z'][ties[r]]-z)<.04,'Detached tie')
            if r in all_points:
                need(r==MERGE and math.dist(p,all_points[r])<.001,'Unexpected shared node')
            all_points[r]=p
        for a,b in zip(ids,ids[1:]):
            arcs.append((ties[a],ties[b],k,3.2,SPEED/3.6,24,1))
    need(len(arcs)==14 and len(points)==12 and sum(x['samples']for x in reports)==366,'Changed network extent')
    need(all(sum(p==v for p,_,*_ in arcs)==1 for v in range(N,N+12)) and
         sum(q==ties[MERGE] for _,q,*_ in arcs)==2,'Incomplete arm')
    arcs.sort()
    nodes=np.array(points,dtype=n.dtype)
    edges=np.array(arcs,dtype=e.dtype)
    def chain(way,prev):
        seq=[]
        while True:
            step=[i for i,(a,_,k,*_) in enumerate(arcs) if k==way and a==prev]
            if not step:break
            need(len(step)==1 and len(seq)<14,'Non-unique arm')
            seq.append(M+step[0]);prev=arcs[step[0]][1]
        return seq
    paths=[chain(k,ties[a])for k,a,_ in RUNS]
    need(sorted(sum(paths,[]))==list(range(M,M+14)),'Graph fork')
    data=bytearray(struct.pack('<5I',0x3158504c,N,M,len(points),len(arcs)))
    for node in nodes:data.extend(struct.pack('<3f',*node['p'],node['z']))
    for a,b,k,w,speed,f,c in arcs:data.extend(struct.pack('<iiffiiQ',a,b,w,speed,f,c,k))
    expanded.mkdir(exist_ok=True,parents=True);out.mkdir(exist_ok=True,parents=True)
    with (expanded/'graph.bin').open('wb')as f:
        f.write(struct.pack('<ii',N+len(points),M+len(arcs)))
        for block in (n,nodes,e,edges):block.tofile(f)
    tags=json.loads((source/'matched.json').read_bytes())
    for k in MESH:tags[str(k)]=ways[k][0]
    (expanded/'matched.json').write_text(json.dumps(tags,ensure_ascii=False,separators=(',',':')))
    with (out/'MetroNodeulData.inl').open('w')as f:
        f.write('// Generated from the three shared ramp sections by Tools/pilot_nodeul.py.\n#pragma once\nnamespace SeoulNodeul {\n')
        f.write(f'inline constexpr int base={N},first={M},points={len(points)},count={len(arcs)},merge={ties[MERGE]};\n')
        for name,seq in zip(('fromWest','fromEast','slip'),paths):
            f.write('inline constexpr int '+name+'[]={'+','.join(map(str,seq))+'};\n')
        f.write('inline constexpr unsigned char linkData[]={\n')
        for i in range(0,len(data),32):f.write(' '+','.join(map(str,data[i:i+32]))+',\n')
        f.write('};\n}\n')
    result=dict(name='노들로 → 올림픽대로',source_graph=digest(source/'graph.bin'),
        expanded_sha256=digest(expanded/'graph.bin'),national_sha256=digest(official/'roads.jsonl'),
        graph=dict(nodes=N,edges=M,added_nodes=len(nodes),added_edges=len(edges)),
        source_nodes=N,source_arcs=M,new_nodes=len(nodes),new_links=len(edges),new_length_m=round(sum(v['metres'] for v in reports),3),
        checked_restrictions=sorted(keys),tags_sha256=digest(slips),ties=TIES,merge_node=ties[MERGE],sections=reports,link_ids=paths,
        method='Check shared OSM node IDs, one-way and grade tags, road tile vertices and NGII A2 in the driving direction within five metres and 20 degrees. All arms must agree. Retain both existing alternatives.',
        limits='One lane at a modeled 3.2 m and 40 km/h through the slip. The ITS links are sparse around the split. An A2 sample can see the next lane. Terrain is interpolated. Live trips can change banks with traffic.',
        sources=LINKS+['https://www.its.go.kr/nodelink/nodelinkRef','https://www.openstreetmap.org/copyright','https://www.data.go.kr/data/15059912/fileData.do'])
    (out/'Nodeul.json').write_text(json.dumps(result,indent=2,ensure_ascii=False)+'\n')
    print(result['name'],result['new_length_m'],paths)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('cache','source','official','hd','manifest','out','expanded','slips'):
        parser.add_argument(name,type=Path)
    generate(**vars(parser.parse_args()))
