"""Restore two disconnected stretches of Samil-daero without touching existing lane IDs.

Reads the same map, heights and road register that built the rest of Seoul.
No web requests. Cross-check each direction against the independent MOCT_LINK
and NGII A2 surveys. A coincident road below a bridge is not a junction.
"""
import pilot_deck_joins as dj
import pilot_hannam as hn
import pilot_sowol as sw
import argparse, json, math, struct
from pathlib import Path
import numpy as np
import shapely as g
from connection_build import DB, land, raw
from pilot_passages import National
from pilot_rules import graph, classify, EXCLUDED, UNCERTAIN
from pilot_visitor_lanes import Survey, unit, digest, coords, PIN

# start node, incoming edge, end node, outgoing edge, then the continuous
# sections of OSM ways. Only two short tunnel-tagged parts lack a road mesh.
RUNS = (
    ('south',194436,390487,348560,691778,[
        (413953596,0,211,2),(413953595,0,210,3),
        (135131181,0,5,3),(769116604,0,None,3)]),
    ('north',194378,691761,348563,691781,[(135131180,-2,4,2),(769116602,0,None,2)]))
MOUTHS={769116604,769116602}
BRIDGE=413953595

def meshes(tile='1_1'):
    """Decode the relevant rendered tile, including the two separated footways."""
    data=raw(DB/(tile+'.bin'))
    n=50816
    def take(fmt):
        nonlocal n
        result=struct.unpack_from('<'+fmt,data,n)
        n+=struct.calcsize('<'+fmt)
        return result
    for _ in range(take('i')[0]):
        _,_,r,c,t=take('fiiii')
        n+=4*r+8*c+4*t
    result=[]
    for _ in range(take('i')[0]):
        w,flags,lanes,count=take('fiii')
        xyz=np.frombuffer(data,'3f',count,n).astype(float)
        n+=12*count
        result.append((w,flags,lanes,xyz))
    return result

def subset(file,keys):
    result={}
    with file.open() as f:
        for row in f:
            k=int(row[1:row.find(',')])
            if k in keys:result[k]=json.loads(row)[1:]
    if result.keys()!=keys:raise ValueError('Missing source ways')
    return result

def generate(cache,official,hd,manifest,output,expanded):
    if cache.resolve()==expanded.resolve():raise ValueError('Use a separate audit folder')
    output.mkdir(parents=True,exist_ok=True)
    expanded.mkdir(parents=True,exist_ok=True)
    n,l=graph(cache)
    N,M=len(n),len(l)
    roads=meshes()
    atlas=National(official)
    survey=Survey(hd,manifest)
    ways={way for *_,items in RUNS for way,*_ in items}
    linked={int(l[edge]['way']) for _,a,i,b,j,items in RUNS for edge in (i,j)}
    keys=ways|linked|hn.ROAD_IDS|hn.CONNECTIONS
    tags=subset(cache/'ways.jsonl',keys)
    refs={k:r[0]for k,r in subset(cache/'refs.jsonl',keys).items()}
    for rid,rule,members,*_ in json.loads((cache/'tags.json').read_bytes())['turns']:
        if any(kind=='w' and k in keys for role,kind,k in members):
            raise ValueError(f'Check changed OSM restriction {rid} before using this overlay')
    previous=json.loads((cache/'matched.json').read_bytes())
    extra=[];edges=[];evidence=[];branches=[]
    def aligns(p,u,tol=.025):
        if math.dist(p,u)>tol:raise ValueError(f'Displaced join {p} vs {u}')
    def common(k,node):
        key=int(l[k]['way'])
        hits=[i for i,p in enumerate(tags[key][1]) if math.dist(p,n[node]['p'])<.025]
        if len(hits)!=1:raise ValueError(f'Cannot identify node on {key}')
        return refs[key][hits[0]]
    for direction,origin,prev,exit_node,nxt,sections in RUNS:
        if int(l[prev]['b'])!=origin or int(l[nxt]['a'])!=exit_node:raise ValueError('Stale lane ID')
        at=origin
        last=common(prev,origin)
        for idx,(way,first,road,lanes) in enumerate(sections):
            tag,raw_xy=tags[way][:2]
            previous[str(way)]=tag
            pts=np.asarray(raw_xy[first:],dtype=float)
            r=refs[way][first:]
            if last!=r[0] or len(pts)!=len(r):raise ValueError(f'OSM node mismatch on {way}')
            last=r[-1]
            if tag.get('oneway')!='yes' or tag.get('highway')!='primary' or classify(tag)&(UNCERTAIN|EXCLUDED):
                raise ValueError(f'Check access on {way}')
            if tag.get('name')!='삼일대로' or (tag.get('tunnel')=='yes')!=(way in MOUTHS) or (tag.get('bridge')=='yes')!=(way==BRIDGE):
                raise ValueError(f'Check level on {way}')
            line=g.LineString(pts)
            # Same direction and road ID only. No nearest-road interpolation.
            if road is not None:
                width,flags,count,xy=roads[road]
                if (flags,count)!=(14 if way==BRIDGE else 12,lanes) or abs(width-3.2*lanes)>.01:
                    raise ValueError('Mesh changed')
                section=xy[first:,:2]
                if line.hausdorff_distance(g.LineString(section))>.035:raise ValueError(f'Mesh changed on {way}')
                aligns(section[0],pts[0]);aligns(section[-1],pts[-1])
            if way in MOUTHS or way==BRIDGE:
                walk=39 if way in MOUTHS else 485
                if not (roads[walk][1]&1 and line.crosses(g.LineString(roads[walk][-1][:,:2]))):
                    raise ValueError('Check separate levels at the pedestrian crossing')
            report=atlas.check(tag,pts)
            if not report['links'] or report['matched']!=report['samples'] or any(
                    a['name']!='삼일대로' or a['speed_kmh']!=50 for a in report['links']):
                raise ValueError('Direction or speed no longer confirmed')
            stations=np.linspace(.05,.95,max(5,math.ceil(line.length/3.)))*line.length
            point=lambda x:g.get_coordinates(g.line_interpolate_point(line,x))
            samples=point(stations)
            same,_=survey.check(samples,unit(point(stations+1.)-point(np.maximum(0,stations-1.))))
            if np.mean(same<=6)<(.6 if way==BRIDGE else .95):raise ValueError('A2 disagreement')
            z=land(pts)
            if idx==0:aligns(pts[0],n['p'][origin])
            first_id=at
            for j in range(1,len(pts)):
                finish=j==len(pts)-1 and idx==len(sections)-1
                to=exit_node if finish else N+len(extra)
                if not finish:extra.append((*pts[j],z[j]))
                edges.append((at,to,way,3.2*lanes,50./3.6,30 if way==BRIDGE else 28,lanes))
                at=to
            lat,lon=coords(*line.centroid.coords[0])
            evidence.append(dict(direction=direction,way=way,start=first_id,end=at,length_m=round(line.length,3),
                original_mesh=road,mesh_lanes=lanes,level='under footbridge' if way in MOUTHS else 'bridge' if way==BRIDGE else 'surface',
                osm_nodes=r,xy=pts.tolist(),z_model_m=z.round(3).tolist(),lat=lat,lon=lon,
                ngii_agree=int(np.sum(same<=6)),ngii_samples=len(same),national=report))
        if last!=common(nxt,exit_node):raise ValueError('End source node mismatch')
        aligns(pts[-1],n['p'][exit_node])
        branches.append(dict(direction=direction,origin=origin,entry=prev,terminal=exit_node,continuation=nxt))
    surfaces,profile=hn.extend(cache,official,{i:meshes(i)for i in ['2_3','2_4','1_2']},tags,refs,n,l,extra,edges,evidence,branches,previous)
    edges.sort(key=lambda x:x[0])
    v0,e0=len(extra),len(edges)
    tags.update(subset(cache/'ways.jsonl',sw.SOURCE_IDS))
    refs.update({k:r[0]for k,r in subset(cache/'refs.jsonl',sw.SOURCE_IDS).items()})
    park,library=sw.extend(cache,meshes('0_2'),tags,refs,atlas,survey,n,l,extra,edges,evidence,branches,previous)
    edges[e0:]=sorted(edges[e0:],key=lambda x:x[0])
    if len({e[0] for e in edges})!=len(edges):raise ValueError('Overlapping road sections')
    for branch in branches:
        first=next(i for i,e in enumerate(edges)if e[0]==branch['origin'])
        tail=next(i for i,e in enumerate(edges)if e[1]==branch['terminal'])
        branch.update(first=M+first,last=M+tail)
    # The binary decoder validates graph size, grades and sorted exits before installing anything.
    overlay=bytearray(struct.pack('<7i',0x3258504c,N,M,len(extra),len(edges),v0,e0))
    values=np.empty(len(extra),dtype=n.dtype)
    for i,v in enumerate(extra):
        overlay.extend(struct.pack('<fff',*v))
        values[i]=(np.float32(v[:2]),np.float32(v[2]),-1)
    for a,b,w,width,speed,flags,lanes in edges:
        overlay.extend(struct.pack('<iiffiiQ',a,b,width,speed,flags,lanes,w))
    dj.fit(cache,official,output,n,l,survey,meshes,subset)
    with (expanded/'graph.bin').open('wb') as f:
        f.write(struct.pack('<ii',N+len(extra),M+len(edges)))
        for arr in (n,values,l,np.asarray(edges,dtype=l.dtype)):arr.tofile(f)
    (expanded/'matched.json').write_text(json.dumps(previous,ensure_ascii=False,separators=(',',':')))
    rec=dict(hannam=profile,library=library,base_nodes=N,base_edges=M,added_nodes=len(extra),added_edges=len(edges),branches=branches,sections=evidence,
             graph_sha256=digest(cache/'graph.bin'),after_sha256=digest(expanded/'graph.bin'),ngii_snapshot=PIN,
             note='A2 is a simplified plan view. ITS validates direction and speed. Lane counts follow the adjoining game mesh where source counts differ. Height and roof dimensions are estimates.')
    (output/'Samil.json').write_text(json.dumps(rec,ensure_ascii=False,indent=2)+'\n')
    with (output/'MetroSamilData.inl').open('w')as f:
        f.write('// Generated by Tools/pilot_samil.py. Keep the lane fixture IDs stable.\nnamespace SeoulSamil {\n')
        f.write(f'inline constexpr int first={M},count={len(edges)},firstNode={N},nodes={len(extra)};\n')
        f.write('inline constexpr uint8_t payload[]={\n')
        for j in range(0,len(overlay),32):f.write(' '+','.join(map(str,overlay[j:j+32]))+',\n')
        f.write('};\nstruct Branch{int incoming,first,last,outgoing;};\ninline constexpr Branch routes[]={\n')
        for b in branches:f.write(' {%d,%d,%d,%d},\n'%(b['entry'],b['first'],b['last'],b['continuation']))
        f.write('};\ninline constexpr uint8_t surfaceData[]={\n')
        for j in range(0,len(surfaces),32):f.write(' '+','.join(map(str,surfaces[j:j+32]))+',\n')
        f.write('};\ninline constexpr double portalZ=%.12f;\n'%profile['exit_z'])
        f.write('inline constexpr uint8_t parkData[]={\n')
        for j in range(0,len(park),32):f.write(' '+','.join(map(str,park[j:j+32]))+',\n')
        f.write('};\ninline constexpr double exitZ[]={'+','.join(map(str,library['exit_z']))+'};\n')
        f.write('inline constexpr double curve[][3]={\n')
        for p in library['adjusted']:f.write(' {'+','.join(map(str,p))+'},\n')
        f.write('};\n}\n')
    print('Samil-daero',len(extra),'shape vertices,',len(edges),'directed links,',round(sum(e['length_m'] for e in evidence),1),'m',branches)
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ('cache','official','hd','manifest','output','expanded'):parser.add_argument('--'+key,type=Path,required=True)
    generate(**vars(parser.parse_args()))

