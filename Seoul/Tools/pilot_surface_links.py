"""Add previously screened single and multi-part connectors without reindexing the base.

Use the same private input snapshots as the road compiler. No endpoints are
matched by nearness alone. The lookup below is an explicit, reviewable set.
Numbers in the route arrays are the entering link, OSM way(s), exiting link.
"""
import argparse,csv,json,math,struct
from pathlib import Path
import numpy as np
import shapely as g
from connection_build import land
from pilot_rules import graph
from pilot_seoripul import need
from pilot_samil import meshes,subset
from pilot_visitor_lanes import digest,Survey,unit
from footway_source import read_index

CHECKS=[
    {
        "route": [
            352270,
            86099096,
            711960
        ],
        "label": "선사로 → 올림픽대로",
        "date": "2026-06",
        "notes": "Single entrance between trees and guardrails on Seonsa-ro. The motorway is below the approach at the far end.",
        "trip": "https://map.kakao.com/link/by/car/Start,37.5551940,127.1253299/Exit,37.5578192,127.1261318",
        "observed_km": 0.2,
        "views": [
            [
                "https://map.kakao.com/link/roadview/37.5559704,127.1256098",
                6
            ],
            [
                "https://map.kakao.com/link/roadview/37.5565239,127.1256775",
                5
            ],
            [
                "https://map.kakao.com/link/roadview/37.5569747,127.1257273",
                5
            ]
        ]
    },
    {
        "route": [
            692112,
            522946377,
            539824
        ],
        "label": "양재역 → 강남대로",
        "date": "2026-06",
        "notes": "One bollard-separated turn. The 30 sign faces traffic leaving the school zone and says 해제. Only the entry retains the lower limit.",
        "trip": "https://map.kakao.com/link/by/car/Start,37.4842081,127.0325558/Exit,37.4835371,127.0348685",
        "observed_km": 0.2,
        "views": [
            [
                "https://map.kakao.com/link/roadview/37.4843478,127.0335113",
                89
            ],
            [
                "https://map.kakao.com/link/roadview/37.4843092,127.0339134",
                108
            ]
        ]
    },
    {
        "route": [
            291821,
            783692390,
            714021
        ],
        "label": "퇴계로 → 삼일대로",
        "date": "2026-06",
        "notes": "One surface lane beside the descending underpass, green guidance and a separate pink uphill branch to the right.",
        "trip": "https://map.kakao.com/link/by/car/Start,37.5609325,126.9867942/Exit,37.5602159,126.9895186",
        "observed_km": 0.3,
        "views": [
            [
                "https://map.kakao.com/link/roadview/37.5609925,126.9875181",
                81
            ],
            [
                "https://map.kakao.com/link/roadview/37.5610014,126.9879942",
                81
            ],
            [
                "https://map.kakao.com/link/roadview/37.5610077,126.9889247",
                142
            ],
            [
                "https://map.kakao.com/link/roadview/37.5607262,126.9891029",
                169
            ]
        ]
    },
    {
        "route": [
            255720,
            912409984,
            230561
        ],
        "label": "조원중앙로 → 신사로",
        "date": "2026-08",
        "notes": "One tree-lined lane. A visible yellow hump has no corresponding active Seoul or C4 feature within 14 m. Leave its height unresolved.",
        "trip": "https://map.kakao.com/link/by/car/Start,37.4842921,126.9082219/Exit,37.4855893,126.9103748",
        "observed_km": 0.2,
        "views": [
            [
                "https://map.kakao.com/link/roadview/37.4848759,126.9088569",
                53
            ],
            [
                "https://map.kakao.com/link/roadview/37.4850792,126.9091829",
                51
            ]
        ]
    },
    {
        "route": [
            31831,
            917668889,
            696672
        ],
        "label": "서해안로 회차",
        "date": "2026-07/08",
        "notes": "Single return around the end of a planted island below the curving structure.",
        "trip": "https://map.kakao.com/link/by/car/Start,37.4951103,126.8503289/Exit,37.4952361,126.8504196",
        "observed_km": 0.1,
        "views": [
            [
                "https://map.kakao.com/link/roadview/37.4951573,126.8506422",
                27
            ],
            [
                "https://map.kakao.com/link/roadview/37.4952510,126.8506527",
                340
            ],
            [
                "https://map.kakao.com/link/roadview/37.4953106,126.8505921",
                292
            ]
        ]
    },
    {
        "route": [
            300877,
            1212097839,
            302325
        ],
        "label": "서빙고로 회차",
        "date": "2024-08 · 2026-06",
        "notes": "Single return with a yield and U-turn sign. The close imagery at the opening is older. Kakao still routes over the turn.",
        "trip": "https://map.kakao.com/link/by/car/Start,37.5202892,126.9880501/Exit,37.5200528,126.9879005",
        "observed_km": 0.2,
        "views": [
            [
                "https://map.kakao.com/link/roadview/37.5202433,126.9871058",
                245
            ],
            [
                "https://map.kakao.com/link/roadview/37.5201503,126.9868747",
                220
            ],
            [
                "https://map.kakao.com/link/roadview/37.5200229,126.9869075",
                105
            ]
        ]
    },
    {
        "route": [
            693130,
            275631097,
            522341591,
            693129
        ],
        "label": "광평로 → 양재대로",
        "date": "2026-09",
        "notes": "One-lane turn inside a planted splitter. Merge from the right to the two-lane parallel road.",
        "trip": "https://map.kakao.com/link/by/car/Start,37.4848060,127.0761698/Exit,37.4879645,127.0795671",
        "observed_km": 0.5,
        "views": [
            [
                "https://map.kakao.com/link/roadview/37.4851870,127.0760426",
                346
            ],
            [
                "https://map.kakao.com/link/roadview/37.4857657,127.0758872",
                2
            ],
            [
                "https://map.kakao.com/link/roadview/37.4864669,127.0764298",
                56
            ],
            [
                "https://map.kakao.com/link/roadview/37.4870283,127.0774970",
                56
            ]
        ]
    },
    {
        "route": [
            652995,
            981882988,
            522341591,
            693129
        ],
        "label": "양재대로 합류",
        "date": "2026-09",
        "notes": "Two lanes approach a merging arrow and continue along a retaining wall.",
        "trip": "https://map.kakao.com/link/by/car/Start,37.4856014,127.0749978/Exit,37.4879645,127.0795671",
        "observed_km": 0.5,
        "views": [
            [
                "https://map.kakao.com/link/roadview/37.4862466,127.0759485",
                62
            ],
            [
                "https://map.kakao.com/link/roadview/37.4864669,127.0764298",
                56
            ],
            [
                "https://map.kakao.com/link/roadview/37.4870283,127.0774970",
                56
            ]
        ]
    },
    {
        "route": [
            104035,
            470199122,
            538351843,
            687722
        ],
        "label": "한강대교 남단 → 노들로",
        "date": "2026-06",
        "notes": "Right under the bridge. The branch is one lane with a 50 sign and pedestrian prohibition.",
        "trip": "https://map.kakao.com/link/by/car/Start,37.5145660,126.9565446/Exit,37.5142240,126.9550586",
        "observed_km": 0.2,
        "views": [
            [
                "https://map.kakao.com/link/roadview/37.5139142,126.9560428",
                237
            ],
            [
                "https://map.kakao.com/link/roadview/37.5138715,126.9559209",
                267
            ]
        ]
    },
    {
        "route": [
            115495,
            1496980959,
            1496980960,
            694161
        ],
        "label": "성산로 → 청송길 방면",
        "date": "2026-06",
        "notes": "Short turn around the island at the blue building. Preserve both existing roundabout approaches.",
        "trip": "https://map.kakao.com/link/by/car/Start,37.5673233,126.9472327/Exit,37.5659767,126.9462934",
        "observed_km": 0.2,
        "views": [
            [
                "https://map.kakao.com/link/roadview/37.5667290,126.9466391",
                230
            ],
            [
                "https://map.kakao.com/link/roadview/37.5666592,126.9465830",
                196
            ]
        ]
    }
]
# Lane estimates and speed caps for the controller. A zero on the HUD
# means no confirmed sign. Existing posted limits remain on the adjoining roads.
CAP={86099096:30,522946377:30,783692390:40,912409984:30,917668889:25,1212097839:25,
     275631097:40,981882988:40,522341591:40,470199122:50,538351843:50,1496980959:30,1496980960:30}
HUD={86099096:30,522946377:0,783692390:50,912409984:0,917668889:0,1212097839:0,
     275631097:40,981882988:40,522341591:0,470199122:50,538351843:50,1496980959:30,1496980960:0}
# Model widths. The city road meshes can change class in mid-turn at a kilometre tile boundary.
def width(k):
    if k in {981882988,522341591}:return (2,6.4)
    return (1,3.2)

def realign(s,q):
    axis=unit(q[2:]-q[:-2]);points=q.copy()
    for i,vec in enumerate(axis,start=1):
        pt=q[i]
        # Intersect the same-direction survey with the normal of the local
        # tangent. The outer lane terminates at the mouth of the curve.
        cross=vec[::-1]*[-1,1]
        transect=g.LineString([pt-cross*4.1,pt+cross*4.1])
        hits=s.index.query(transect,predicate='intersects')
        hits=hits[(s.directions[hits]@vec)>.82]
        cuts=g.get_coordinates(g.intersection(transect,s.lines[hits]))
        need(len(cuts)==(2 if i==14 else 1),'Lane survey changed inside Toegye-ro')
        # Multiple same-direction lanes converge before the final shared
        # junction. Preserve the existing merge and its approach tangent.
        if len(cuts)>1:continue
        points[i]=min(cuts,key=lambda xy:math.dist(xy,pt))
    return points

def compose(cache,source,walk,slips,out,expanded,hd,manifest):
    need(expanded.resolve() not in (cache.resolve(),source.resolve()),'Use a separate destination')
    n,e=graph(source)
    N,M=len(n),len(e)
    need((N,M)==(373519,719070),'Run the Nodeul junction first')
    keys=set(CAP)
    ways=subset(cache/'ways.jsonl',keys)
    refs={k:v[0] for k,v in subset(cache/'refs.jsonl',keys).items()}
    before=json.loads((out/'Nodeul.json').read_bytes())
    checks=json.loads((out/'Ramp screen.json').read_bytes())
    data=json.loads(slips.read_bytes())
    need(checks['links']==digest(slips) and checks['graph']==before['source_graph'] and
         before['expanded_sha256']==digest(source/'graph.bin'),'Mismatched snapshots')
    need(not np.isin(e['way'],list(keys)).any(),'Existing link would be duplicated')
    with (out/'Ramp screen.csv').open(encoding='utf-8-sig',newline='') as f:
        table={int(r['way']):r for r in csv.DictReader(f)}
    selected={}
    for case in CHECKS:
        prev,*arm,nxt=case['route']
        if len(arm)>1:need(arm in checks['chains'],'Unverified multisection path')
        else:need(table[arm[0]]['review']=='screened','Unverified single arm')
        need(all(refs[i][-1]==refs[j][0] for i,j in zip(arm,arm[1:])),'Not a shared junction')
        a=int(table[arm[0]]['start']);b=int(table[arm[-1]]['end'])
        need(a==e[prev]['b'] and b==e[nxt]['a'] and a!=b and
             str(e[prev]['way']) in table[arm[0]]['from_ways'].split() and
             str(e[nxt]['way']) in table[arm[-1]]['to_ways'].split(),'Stale end link')
        for r,i in ((refs[arm[0]][0],a),(refs[arm[-1]][-1],b)):
            need(selected.setdefault(r,i)==i,'Endpoint inconsistent')
        for k in arm:
            row=table[k]
            need(row['review'] in ('screened','endpoint') and int(row['cross'])==0 and int(row['conflicts'])==0 and
                 row['a2_samples']==row['a2_5m'] and float(row['mesh_gap_m'])<=.035 and
                 row['tagged'] in ('',str(width(k)[0])) and
                 data['links'][str(k)][1]==refs[k],'Invalid corridor')
    # Read each road tile again, independent of the screen's flattened index.
    roads,road=read_index(walk/'roads.npz')
    tilecache={}
    pieces=[]
    def surface(k):
        # Nodeul's continuous approach already has a full lane on both branches.
        for idx in np.flatnonzero(road['way']==k):
            tile=str(road['tile'][idx]);i=int(road['order'][idx])
            tx,ty=map(int,tile.split('_'))
            if tile not in tilecache:tilecache[tile]=meshes(tile)
            w,flags,prior,xyz=tilecache[tile][i]
            length=g.LineString(xyz[:,:2]).length
            need(flags==8 and abs(w-road['width'][idx])<.012 and prior==road['lanes'][idx]
                and math.dist(xyz[0,:2],roads[idx].coords[0])<.03 and math.dist(xyz[-1,:2],roads[idx].coords[-1])<.03,
                'Stale tile '+tile)
            lanes,span=width(k)
            limit=HUD.get(k,40)
            if k==522946377 and tx==4:limit=30
            pieces.append(dict(tx=tx,ty=ty,mesh=i,points=len(xyz),prior=int(prior),original=round(w,3),
                was=int(road['limit'][idx]),distance=round(length,4),x=round(xyz[0,0],3),y=round(xyz[0,1],3),
                X=round(xyz[-1,0],3),Y=round(xyz[-1,1],3),lanes=lanes,width=span,limit=limit,way=k))
    for k in sorted(keys|{359930758}):surface(k)
    need(set(p['way']for p in pieces)==keys|{359930758} and
         len({(p['tx'],p['ty'],p['mesh'])for p in pieces})==len(pieces),'Conflicting geometry')
    # The surface lane alongside the Toegye-ro underpass shares two
    # junctions with existing ways. Keep them and all existing graph IDs.
    tag=783692390
    original=np.array(ways[tag][1],float)
    need(original.shape==(16,2),'Stale branch')
    survey=Survey(hd,manifest)
    aligned=realign(survey,original)
    delta=np.linalg.norm(aligned-original,axis=1)
    need(delta[0]==delta[-1]==0 and delta.max()<4.1,'Toegye-ro movement changed')
    def review(points):
        line=g.LineString(points)
        loc=np.arange(.25,line.length-.23,.5)
        def at(x):return g.get_coordinates(g.line_interpolate_point(line,x))
        gap,_=survey.check(at(loc),unit(at(loc+.21)-at(loc-.21)))
        return dict(metres=round(line.length,3),samples=len(loc),maximum_m=round(float(gap.max()),4),
             median_m=round(float(np.median(gap)),4),within_05m=int((gap<.5).sum()))
    audit=dict(way=tag,original=review(original),lane=review(aligned),changed=int((delta>.01).sum()),
        largest_change_m=round(float(delta.max()),4),tile_hashes=digest(manifest),
        basis='Nearest same-direction NGII A2 crossing each interior vertex normal. Where two lanes converge, retain the existing merge. Keep the mapped entrance and exit. The finding is local to the Toegye-ro surface turn.')
    need(audit['lane']['median_m']<.12 and audit['lane']['maximum_m']<3.,'Surface lane survey conflict')
    # Split the replacement path at the original 1 km mesh seam.
    def seam(p):
        need(p[3,0]<1000.<p[4,0],'Moved seam')
        return np.insert(p,4,[1000.,np.interp(1000.,p[3:5,0],p[3:5,1])],axis=0)
    src=seam(original);target=seam(aligned)
    for j,index in enumerate(np.flatnonzero(road['way']==tag)):
        tile=str(road['tile'][index])
        need(tile in ('0_1','1_1'),'Unexpected surface lane tile')
        clip=src[:5] if tile=='0_1' else src[4:]
        need(np.abs(g.get_coordinates(roads[index])-clip).max()<.016,'Changed survey seam')
    p3={};arcs=[];coords=[]
    for k in sorted(keys):
        q=aligned if k==tag else np.array(ways[k][1],float)
        for ref,p,h in zip(refs[k],q,land(q),strict=True):
            if ref in p3:need(math.dist(p3[ref],(*p,h))<.008,'Changed internal branch')
            p3[ref]=(*p,h)
            if ref not in selected:
                selected[ref]=N+len(coords)
                coords.append((p,h,-1))
            elif selected[ref]<N:
                origin=n[selected[ref]]
                need(math.dist(origin['p'],p)<.026 and abs(origin['z']-h)<.2,'Unmatched grade')
        lane,span=width(k)
        for a,b in zip(refs[k],refs[k][1:]):
            need(a!=b and abs(p3[a][2]-p3[b][2])<math.dist(p3[a][:2],p3[b][:2])*.125,'Changed grade')
            arcs.append((selected[a],selected[b],k,span,CAP[k]/3.6,24,lane))
    arcs.sort()
    need(set(selected.values())=={v for a,b,*_ in arcs for v in [a,b]} and
         all(sum(i==a for a,*_ in arcs)==1 for i in range(N,N+len(coords))),'Incomplete arm')
    nodes=np.array(coords,dtype=n.dtype)
    edges=np.array(arcs,dtype=e.dtype)
    buf=bytearray(struct.pack('<5I',0x3158504c,N,M,len(nodes),len(edges)))
    for node in nodes:buf.extend(struct.pack('<3f',*node['p'],node['z']))
    for a,b,k,w,s,f,c in arcs:buf.extend(struct.pack('<iiffiiQ',a,b,w,s,f,c,k))
    expanded.mkdir(exist_ok=True,parents=True)
    with (expanded/'graph.bin').open('wb')as f:
        f.write(struct.pack('<ii',N+len(nodes),M+len(edges)))
        for block in (n,nodes,e,edges):block.tofile(f)
    props=json.loads((source/'matched.json').read_bytes())
    for k in sorted(keys):props[str(k)]=ways[k][0]
    (expanded/'matched.json').write_text(json.dumps(props,ensure_ascii=False,separators=(',',':')))
    ids={(a,b,k):i+M for i,(a,b,k,*_) in enumerate(arcs)}
    sequences=[];bundle=[]
    for case in CHECKS:
        prev,*arm,nxt=case['route']
        route=[prev]
        for k in arm:
            route.extend(ids[(selected[a],selected[b],k)]for a,b in zip(refs[k],refs[k][1:]))
        route.append(nxt)
        sequences.append(route)
        bundle.append(dict(**case,links=route,source_metres=round(sum(float(table[k]['metres'])for k in arm),3),
             metres=round(sum(audit['lane']['metres']if k==tag else float(table[k]['metres'])for k in arm),3)))
    ordered=sorted(pieces,key=lambda v:(v['tx'],v['ty'],v['mesh']))
    # Preserve the shared graph endpoints. A long, straight road can crest
    # between mapped vertices. Sample the DEM used for the actual pavement.
    packed=np.concatenate([n,nodes])
    profiles=[]
    for ix,edge in enumerate(edges):
        a,b,way=int(edge['a']),int(edge['b']),int(edge['way'])
        p,q=packed['p'][[a,b]]
        length=math.dist(p,q)
        count=max(2,math.ceil(length/2.5))
        s=np.linspace(0,1,count+1)
        h=land(p+s[:,None]*(q-p))
        ends=packed['z'][[a,b]]
        h[[0,-1]]=ends
        diff=float(abs(h-np.interp(s,[0,1],ends)).max())
        if diff<.28:continue
        need(abs(np.diff(h)).max()*count/length<.18,'Unexpected approach grade')
        profiles.append(dict(link=M+ix,way=way,intervals=count,metres=round(length,3),
            residual_before_m=round(diff,4),levels=h.round(5).tolist()))
    need(profiles,'Expected one or more surface profiles')
    info=dict(nodes=N,edges=M,added_nodes=len(coords),added_edges=len(arcs),
              source_metres=round(sum(float(table[k]['metres'])for k in keys),3),
              unique_metres=round(sum(audit['lane']['metres']if k==tag else float(table[k]['metres'])for k in keys),3),
              checked_samples=sum(int(table[k]['a2_samples'])for k in keys),
              added_ways=len(keys),mesh_parts=len(ordered),includes_nodeul_surface=True)
    summary=dict(graph=info,source_graph=before['expanded_sha256'],expanded_sha256=digest(expanded/'graph.bin'),
        turns=bundle,tiles=ordered,alignment=audit,surface_profiles=profiles,
        held=['Baekbeom-ro 99-gil. Adjacent U-turn and a barrier in the street image. The route does not establish this longer loop.',
              'Yangjae-daero at the sound barrier. The first endpoint has no incoming link and two intermediate junctions need review.',
              'Sowol-ro. An incomplete turn relation on the adjoining way and steep terrain need rechecking. Kakao used a different turn.'],
        method='Only rejoin matching mapped nodes with public access, street surfaces and a consistent direction survey. Measure the trace at one-metre intervals. Retain all current grade-separated and turn restrictions. Check short Kakao directions and Roadview separately.',
        limits='Kakao distances are rounded and the route endpoints can snap to a different part of the street. They do not certify a turning radius. Width, terrain, guidance and controller speeds are modeled. The two Gwangpyeong cases share the same final section. The mesh list includes the shared Nodeul entrance.',
        directions_utc='2026-12-20')
    (out/'Surface links.json').write_text(json.dumps(summary,ensure_ascii=False,indent=2)+'\n')
    with (out/'MetroSlipsData.inl').open('w')as f:
        f.write('// Generated by Tools/pilot_surface_links.py. Stable vertex and movement checks.\n#pragma once\nnamespace SeoulSlips {\n')
        f.write(f'inline constexpr int base={N},first={M},points={len(coords)},count={len(arcs)};\n')
        f.write('struct Mesh{int tx,ty,mesh,points,prior;double original;int was;double distance,x,y,endX,endY;int lanes;double width;int limit;uint64_t way;};\n')
        f.write('inline constexpr Mesh surfaces[]={\n')
        for row in ordered:f.write(' {'+','.join(map(str,row.values()))+'},\n')
        f.write('};\nstruct Route{int length,links[25];};\ninline constexpr Route moves[]={\n')
        for seq in sequences:
            need(len(seq)<=25,'Increase max connector length')
            f.write(' {'+str(len(seq))+',{'+','.join(map(str,seq))+'}},\n')
        f.write('};\nstruct LanePoint{double x,y,ex,ey;};\ninline constexpr LanePoint entry[]={\n')
        for v,t in zip(src,target,strict=True):f.write(' {'+','.join(f'{x:.5f}' for x in (*v,*t))+'},\n')
        f.write('};\ninline bool registerProfiles(SeoulRoads::Network& net){\n')
        for item in profiles:
            samples=','.join(map(str,item['levels']))
            f.write(' {constexpr double z[]={'+samples+'};\n')
            f.write(f"  if(!net.registerSurfaceGrade({item['link']},{item['way']}ULL,{item['intervals']},z))return false;}}\n")
        f.write(' return true;\n')
        f.write('}\ninline constexpr unsigned char linkData[]={\n')
        for i in range(0,len(buf),32):f.write(' '+','.join(map(str,buf[i:i+32]))+',\n')
        f.write('};\n}\n')
    # A lower road-width penalty is limited to reviewed one-way turns.
    # The trunk-link entrance contains a signed approach on both sides of the fork.
    # Keep minor tertiary roads, low-speed loops and the through lanes unchanged.
    approach={1272856510,1272856511,359930738,359930747,359930763,359930758,282907473,282907474}
    need(all(props[str(k)]['oneway']=='yes' and props[str(k)]['highway']in('primary_link','trunk_link') for k in approach),
         'Unverified approach')
    for k in keys:
        if props[str(k)]['highway'] in ('primary_link','secondary_link','trunk_link') and CAP[k]>=35:
            approach.add(k)
    with (out/'MetroRampClasses.inl').open('w')as f:
        f.write('// One-way approach roads with a checked movement and lane count.\n#pragma once\nnamespace SeoulSlips {\n')
        f.write('inline constexpr uint64_t dedicated[]={'+','.join(str(k)+'ULL'for k in sorted(approach))+'};\n}\n')
    print(len(approach),'reviewed connector classifications')
    print(info)
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('cache','source','walk','slips','out','expanded','hd','manifest'):parser.add_argument(name,type=Path)
    compose(**vars(parser.parse_args()))
