"""Reconnect Seocho-daero under Seoripul Park at its original two road nodes.

Use the six-lane cross section documented at opening, checked against ITS
directions and the adjacent NGII survey. The survey largely stops at the
portals. It does not supply an underground track height or intermediate
alignment. A local profile keeps the surface street and park paths overhead.
"""
import argparse, json, math, struct
from pathlib import Path
import numpy as np
import shapely as g
from connection_build import OPEN, BORE, land, unit, smooth, opening_mesh, write_surfaces
from pilot_passages import Inventory, normals
from pilot_samil import subset, meshes
from pilot_sinwol import profile_at
from pilot_rules import graph, classify, EXCLUDED, UNCERTAIN
from pilot_visitor_lanes import digest, Survey

W, T, E = 523141749, 178441451, 684691948
# Each ramp uses its existing graph edge and exactly one source mesh span.
RAMPS={W:(402381,402383,1,130,5), E:(430697,429869,2,109,1)}
NODES=[200459,200460,214861,214517]
SPEED=50
WIDTH=19.2
PATH_WIDTH=2.4

def need(valid,message):
    if not valid:
        raise ValueError(message)

def joins(cache,n,e):
    tags=subset(cache/'ways.jsonl',{W,T,E})
    refs={k:v[0] for k,v in subset(cache/'refs.jsonl',{W,T,E}).items()}
    for rel in json.loads((cache/'tags.json').read_bytes())['turns']:
        need(not any(typ=='w' and key in tags for _,typ,key in rel[2]),'Check changed turn rules')
    for k,(tag,points) in tags.items():
        need(tag['name']=='서초대로' and tag['highway']=='primary' and
             not tag.get('oneway') and not classify(tag)&(EXCLUDED|UNCERTAIN),'Review access')
        need((tag.get('tunnel')=='yes')==(k==T) and len(points)==len(refs[k]),'Level mismatch')
    need(refs[W][-1]==refs[T][0]==2623456359 and refs[E][0]==refs[T][-1]==7513749191,'No shared portal')
    need(len(refs[T])==2 and not np.any(e['way']==T),'Check new tunnel alignment')
    xy=n['p'][NODES]
    need(np.max(np.abs(xy-np.array(tags[W][1][-2:]+tags[E][1][:2])))<.024,'Bad ramp attachment')
    need(np.max(np.abs(xy[1:3]-np.array(tags[T][1])))<.024,'Bad tunnel attachment')
    retired=[]
    for which,k in [(0,W),(2,E)]:
        a,b,x,road,j=RAMPS[k]
        w,f,lanes,pts=meshes(f'{x}_9')[road]
        need(lanes==6 and f==4 and np.max(np.abs(pts[j-1:j+1,:2]-xy[which:which+2]))<.022,'Stale mesh interval')
        for test,u,v in [(a,NODES[which],NODES[which+1]),(b,NODES[which+1],NODES[which])]:
            link=e[test]
            need((link['a'],link['b'],link['way'],link['flags'],link['lanes'])==(u,v,k,20,6)
                 and abs(link['width']-w)<.002,'Existing ramp changed')
        retired.append((x,9,road,j,j,*pts[j-1,:2],*pts[j,:2],k))
    attached=np.isin(e['a'],NODES[1:3])|np.isin(e['b'],NODES[1:3])
    need(set(np.flatnonzero(attached))=={r for row in RAMPS.values() for r in row[:2]}
         and np.max(n['signal'][NODES[1:3]])<0,'Would move another surface road')
    return tags,xy,retired

def check_sources(roads,tunnels,xy):
    inv=[r for r in Inventory(tunnels).records if r['name']=='서리풀터널']
    need(len(inv)==1 and inv[0]['direction']=='양방향' and inv[0]['length_m']==400.,'Check tunnel register')
    ports=inv[0]['portals']
    need(max(math.dist(v,p) for v,p in zip(xy[1:3],ports))<13.,'Review new portal survey')
    keys=[['1210157202','1210157400','1210157600'],['1210157500','1210157300','1210157100']]
    parts={}
    for row in (roads/'roads.jsonl').open(encoding='utf-8'):
        if '서초대로' not in row:continue
        _,tag,hexstr=json.loads(row)
        if tag[0] in keys[0]+keys[1]:
            need(tag[0] not in parts and tag[1:4]==[3,'서초대로',SPEED],'Check ITS lane evidence')
            parts[tag[0]]=tag,g.from_wkb(hexstr)
    findings=[]
    for ids,profile in zip(keys,(xy,xy[::-1])):
        path=[]
        for j,k in enumerate(ids):
            tag,line=parts[k];pts=list(line.coords)
            need(tag[4]==('004' if j==1 else '000'),'ITS type changed')
            if path:need(math.dist(path[-1],pts[0])<.02,'ITS break')
            path.extend(pts[int(bool(path)):])
        centre=g.LineString(path)
        run=np.linspace(profile[1],profile[2],201)
        axis=unit(run[-1]-run[0])
        lane=run+np.array([-axis[1],axis[0]])*5.
        gap=g.distance(centre,g.points(lane))
        need(axis@unit(np.subtract(path[-1],path[0]))>.995 and np.max(gap)<6.,'National direction disagreement')
        findings.append(dict(links=ids,lanes=3,kmh=SPEED,date=parts[ids[1]][0][-1],
                            samples=len(gap),max_offset_m=round(float(max(gap)),3)))
    return inv[0],findings

def sections(n,xy,survey):
    sections=[]
    z0,z3=n['z'][NODES[0]],n['z'][NODES[-1]]
    # The land raster rises over the hill. Interpolate only the two orphan
    # ends of the ramps into a continuous grade below the park.
    heights=[z0,-10.34,-1.36,z3]
    slopes=[.036,.029,.006,-.030]
    for j,k in enumerate((W,T,E)):
        a,b=xy[j:j+2]
        q=np.linspace(a,b,math.ceil(math.dist(a,b)/3.55)+1);d=smooth(q)
        z=profile_at(d,[0.,d[-1]],heights[j:j+2],slopes[j:j+2])
        need(np.max(np.abs(np.diff(z)/np.diff(d)))<.058,'Unsupported slope')
        need(max(abs(n['z'][NODES[j:j+2]]-z[[0,-1]]))<16.9,'Approach adjustment too large')
        sections.append(dict(q=q,d=d,z=z,normal=normals(q),width=WIDTH,one=False,way=k,
                            kind=BORE if k==T else OPEN,limit=SPEED,lanes=6,facility='',
                            edge=12.5))
    for a,b in zip(sections,sections[1:]):
        a['normal'][-1]=b['normal'][0]=unit(a['normal'][-1]+b['normal'][0])
    reports=[]
    for s in sections:
        q,norm,h=s['q'],s['normal'],s['z']
        level=land(np.concatenate([q+norm*w for w in (-12.5,-8.,-4.,0.,4.,8.,12.5)])).reshape(7,-1)
        clear=np.min(level-h)
        if s['way']==T:need(clear>7.5,'Tunnel breaks ground')
        tangent=np.repeat(unit(q[-1]-q[0])[None,:],len(q),axis=0)
        stats=[]
        for sign in (1,-1):
            for offset in (1.6,4.8,8.0):
                dist,_=survey.check(q+norm*(sign*offset),sign*tangent)
                if s['way']!=T:need(np.max(dist)<6.,'A2 lane mismatch')
                stats.append(dict(offset_m=sign*offset,total=len(q),within6=int(np.sum(dist<=6.))))
        reports.append(dict(way=s['way'],length_m=round(float(s['d'][-1]),3),
                       start_z=round(float(h[0]),4),end_z=round(float(h[-1]),4),
                       max_grade=round(float(np.max(np.abs(np.diff(h)/np.diff(s['d'])))),5),
                       min_surface_above_m=round(float(clear),4),a2=stats))
    return sections,reports

def isu(cache,n,e,roads,survey):
    """Reconcile one parent way after a split near Isu station.

    The retained graph still calls the 92.5 m block by its parent ID. Keep
    graph ordinals fixed and require the full ordered node sequence, exact
    reverse edges, surveyed stroke directions and both ITS links per side.
    """
    way=1589503948
    keys={180126089,way,509191831}
    parts=subset(cache/'ways.jsonl',keys)
    refs={k:v[0] for k,v in subset(cache/'refs.jsonl',keys).items()}
    tag,pts=parts[way]
    need(refs[way][0]==refs[509191831][-1] and refs[way][-1]==refs[180126089][0],'Split nodes moved')
    need(len(pts)==len(refs[way])==7 and tag['highway']=='primary' and tag['name']=='사당로'
         and not tag.get('oneway') and not classify(tag)&(EXCLUDED|UNCERTAIN),'Recheck access at Isu')
    for rel in json.loads((cache/'tags.json').read_bytes())['turns']:
        need(not any((t=='w' and key in keys) or (t=='n' and key in refs[way]) for _,t,key in rel[2]),
             'Review Sadang-ro turn changes')
    idx=[304636,304640,304642,304645,304647,304649,304639,304641,304644,304646,304648,304650]
    nodes=np.arange(152225,152232)
    need(np.max(np.linalg.norm(n['p'][nodes]-pts,axis=1))<.025,'Parent geometry mismatch')
    for j,i in enumerate(idx):
        link=e[i]
        a=152225+j%6
        need((link['a'],link['b'])==((a,a+1) if j<6 else (a+1,a)) and
             (link['way'],link['flags'],link['lanes'])==(180126089,20,8) and
             abs(link['speed']*3.6-50.)<.005 and abs(link['width']-26.6)<.01,'Stale edge')
    w,f,count,m=meshes('0_9')[21]
    need(abs(w-26.6)<.005 and (f,count)==(4,8) and np.max(abs(m[:7,:2]-pts))<.025,'Sadang mesh changed')
    pairs=[('1190009100','1190009103'),('1190009002','1190009003')]
    evidence={}
    for row in (roads/'roads.jsonl').open(encoding='utf-8'):
        if '사당로' not in row:continue
        _,t,data=json.loads(row)
        if t[0] in pairs[0]+pairs[1]:
            need(t[1:5]==[4,'사당로',50,'000'] and t[0] not in evidence,'Recheck ITS block')
            evidence[t[0]]=g.from_wkb(data)
    line=g.LineString(pts)
    station=np.linspace(.01,line.length-.01,61)
    def at(s):return g.get_coordinates(g.line_interpolate_point(line,s))
    checks=[]
    for sign,links in zip((1,-1),pairs):
        left,right=map(evidence.get,links)
        need(math.dist(left.coords[-1],right.coords[0])<.03 and
             unit(np.subtract(right.coords[-1],left.coords[0]))@unit(np.subtract(pts[-1],pts[0]))*sign>.99,
             'ITS direction mismatch')
        axis=unit(at(station+.005)-at(station-.005))*sign
        normal=np.column_stack([-axis[:,1],axis[:,0]])
        through=g.line_merge(g.MultiLineString([left,right]))
        offset=g.distance(g.points(at(station)+normal*6.65),through)
        need(max(offset)<9.,'Review national centreline shift')
        worst=[]
        for lane in range(4):
            d,_=survey.check(at(station)+normal*(lane+.5)*(26.6/8),axis)
            need(np.max(d)<3.2,'A2 disagreement on Sadang-ro')
            worst.append(round(float(np.max(d)),3))
        checks.append(dict(links=links,samples_per_lane=len(axis),max_a2_m=worst,
                           max_centreline_gap_m=round(float(max(offset)),3)))
    return dict(parent=180126089,way=way,refs=refs[way],length_m=round(line.length,3),
                edges=idx,directions=checks,review='https://map.kakao.com/link/roadview/37.4851121,126.9813637')

def overhead(sections):
    # Inspect every surface mesh segment within the park strip. These
    # crossings must not become junctions or openings in the hill.
    middle=sections[1]
    axis=g.LineString(middle['q'])
    checks=[]
    for x in [1,2]:
        for j,(w,flags,lanes,points) in enumerate(meshes(f'{x}_9')):
            if (x,j) in [(1,130),(2,109)] or len(points)<2:continue
            loc=g.LineString(points[:,:2]).intersection(axis)
            if loc.is_empty:continue
            need(loc.geom_type=='Point' and flags in (0,1,8),'Recheck surface crossing')
            at=axis.project(loc);room=float(land(np.array(loc.coords))[0]-np.interp(at,middle['d'],middle['z']))
            need(room>7.5,'Crossing conflicts with tunnel roof')
            checks.append(dict(tile=f'{x}_9',road=j,walk=bool(flags&1),at_m=round(at,2),gap_m=round(room,2)))
    need(len(checks)==5 and sum(r['walk']for r in checks)==2,'Review changed park paths')
    return checks

def encode(parts,n,e,tags,source,expanded):
    N,M=len(n),len(e)
    rows=[]
    for strip in (parts[0],parts[-1]):
        k=strip['way']
        for rev,index in enumerate(RAMPS[k][:2]):
            edge=e[index]
            h=strip['z'][::-1] if rev else strip['z']
            a,b=int(edge['a']),int(edge['b'])
            n['z'][[a,b]]=np.float32(h[[0,-1]])
            edge['flags']|=64;edge['width']=WIDTH
            steps=len(h)-1
            row=bytearray(struct.pack('<iiiQfffii',index,a,b,k,h[0],h[-1],WIDTH,6,steps-1))
            for i in range(1,steps):row.extend(struct.pack('<ff',i/steps,h[i]))
            rows.append((index,row))
    slopes=struct.pack('<4I',0x31525750,N,M,len(rows))+b''.join(data for _,data in sorted(rows))
    bore=parts[1];v=len(bore['q'])-2
    nodes=np.empty(v,dtype=n.dtype)
    for j in range(v):
        nodes[j]=(np.float32(bore['q'][j+1]),np.float32(bore['z'][j+1]),-1)
    ids=[NODES[1]]+list(range(N,N+v))+[NODES[2]]
    pairs=sorted([*zip(ids,ids[1:]),*zip(ids[1:],ids)])
    lanes=np.array([(a,b,T,WIDTH,SPEED/3.6,116,6) for a,b in pairs],dtype=e.dtype)
    graph_data=bytearray(struct.pack('<5i',0x3158504c,N,M,v,len(pairs)))
    for node in nodes:graph_data.extend(struct.pack('<3f',*node['p'],node['z']))
    for a,b in pairs:graph_data.extend(struct.pack('<iiffiiQ',a,b,WIDTH,SPEED/3.6,116,6,T))
    expanded.mkdir(exist_ok=True,parents=True)
    raw=json.loads((source/'matched.json').read_bytes())
    raw[str(T)]=tags[T][0]
    with (expanded/'graph.bin').open('wb') as file:
        file.write(struct.pack('<ii',N+v,M+len(pairs)))
        for table in (n,nodes,e,lanes):table.tofile(file)
    (expanded/'matched.json').write_text(json.dumps(raw,ensure_ascii=False,separators=(',',':')))
    return slopes,graph_data,dict(nodes=N,edges=M,added_nodes=v,added_edges=len(pairs),
                          revised=sorted(i for i,_ in rows),portals=NODES[1:3],way=T)

def generate(cache,source,official,tunnels,hd,manifest,output,expanded):
    need(expanded.resolve() not in (source.resolve(),cache.resolve()),'Use a fresh graph folder')
    n,e=graph(source)
    n,e=n.copy(),e.copy()
    tags,xy,retired=joins(cache,n,e)
    registered,links=check_sources(official,tunnels,xy)
    survey=Survey(hd,manifest)
    block=isu(cache,n,e,official,survey)
    parts,reports=sections(n,xy,survey)
    checks=overhead(parts)
    cells,holes=opening_mesh(parts)
    surface=write_surfaces(parts,retired,cells)
    slopes,lanes,info=encode(parts,n,e,tags,source,expanded)
    report=dict(source_graph=digest(source/'graph.bin'),expanded_sha256=digest(expanded/'graph.bin'),
        inventory_sha256=digest(tunnels),national_sha256=digest(official/'roads.jsonl'),
        name='서리풀터널',graph=info,isu=block,official=links,inventory=registered,sections=reports,
        shared_path_width_m=PATH_WIDTH,overhead=checks,retired=retired,cut_area_m2=round(holes.area,2),
        sources=['https://mediahub.seoul.go.kr/archives/1224411',
            'https://www.seocho.go.kr/site/seocho/ex/bbs/View.do?bcIdx=283416&cbIdx=57',
            'https://www.data.go.kr/data/15081955/fileData.do','https://www.its.go.kr/nodelink/nodelinkRef',
            'https://www.openstreetmap.org/copyright','https://www.data.go.kr/data/15059912/fileData.do',
            'https://map.kakao.com/link/by/car/Start,37.4846557,126.9697688/Approach,37.4980652,127.0276749',
            'https://map.kakao.com/link/roadview/37.4886784,126.9970955',
            'https://map.kakao.com/link/roadview/37.4904750,127.0029327',
            'https://map.kakao.com/link/roadview/37.4899810,127.0016406',
            'https://map.kakao.com/link/roadview/37.4900798,127.0015612'],
        method='Shared OSM road nodes at both ends. The Seoul opening report, national directional links and June 2026 Roadview show three lanes each way. The road inventory lists nine and the OSM way lists two. Used the opening report for the six lanes and 2.4 m path. The national register supplies the 400 m length check. A2 survey coverage is concentrated on the open approaches.',
        limits='Game levels are estimated. The profile keeps the park and roads above the tunnel. The inner alignment interpolates between mapped portals. The road and path finishes, furniture, light spacing and portal details are models.')
    output.mkdir(exist_ok=True,parents=True)
    (output/'Seoripul.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
    with (output/'MetroSeoripulData.inl').open('w')as out:
        out.write('// Generated by Tools/pilot_seoripul.py from the checked road network.\n#pragma once\nnamespace SeoulSeoripul {\n')
        for key,name in [('edges','first'),('nodes','base'),('added_nodes','points'),('added_edges','count')]:
            out.write(f'inline constexpr int {name}={info[key]};\n')
        for name,packet in [('roadData',surface),('linkData',lanes),('grades',slopes)]:
            out.write('inline constexpr unsigned char '+name+'[]={\n')
            for j in range(0,len(packet),36):out.write(' '+','.join(map(str,packet[j:j+36]))+',\n')
            out.write('};\n')
        out.write('}\n')
    print(report['name'],info,len(checks),'separate crossings')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ('cache','source','official','tunnels','hd','manifest','output','expanded'):
        parser.add_argument('--'+key,required=True,type=Path)
    generate(**vars(parser.parse_args()))
