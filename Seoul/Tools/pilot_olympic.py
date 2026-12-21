"""Check and fit the four eastbound through lanes before the two pairs split.

Graph nodes, branch identities, direction flags and public access stay stable.
A centre offset is shared between rendering, steering and the surface query.
"""
import argparse,math,json,struct
from pathlib import Path
import numpy as np
import shapely as g
from footway_source import read_index
from pilot_samil import meshes
from pilot_visitor_lanes import Survey,unit,digest
from pilot_rules import graph
from pilot_seoripul import need
from pilot_visitor_corridors import moct

OBSERVATIONS={
    "OlyStart": [
        "https://map.kakao.com/link/roadview/37.5173255,126.9439041",
        85
    ],
    "OlyApproach": [
        "https://map.kakao.com/link/roadview/37.5174513,126.9464543",
        108
    ],
    "OlyPier": [
        "https://map.kakao.com/link/roadview/37.5167327,126.9487212",
        127
    ],
    "OlySlip": [
        "https://map.kakao.com/link/roadview/37.5156098,126.9510900",
        114
    ],
    "RailBefore": [
        "https://map.kakao.com/link/roadview/37.5167955,126.9484945",
        107
    ],
    "RailUnder": [
        "https://map.kakao.com/link/roadview/37.5166608,126.9489138",
        106
    ],
    "RailAfter": [
        "https://map.kakao.com/link/roadview/37.5159511,126.9498999",
        313
    ]
}

def survey_lanes(s,p,d):
    # A nearby entry lane can be present on the right. Count the through
    # lanes from the median and only accept four consecutive, aligned tracks.
    v=d[::-1]*[-1,1]
    cut=g.LineString([p-v*13,p+v*13])
    ix=s.index.query(cut,predicate='intersects')
    ix=ix[(s.directions[ix]@d)>.94]
    offsets=np.sort((g.get_coordinates(g.intersection(cut,s.lines[ix]))-p)@v)
    a=offsets[:4]
    if len(a)!=4 or min(np.diff(a))<2.55 or max(np.diff(a))>4.61:return None
    return a

def compile_road(cache,source,walk,official,hd,manifest,tags,out,expanded):
    need(source.resolve()!=expanded.resolve(),'Use a separate graph cache')
    n,e=graph(source);e=e.copy()
    main=525856592
    road,props=read_index(walk/'roads.npz')
    index,=np.flatnonzero((props['way']==main)&(props['tile']=='-3_6'))
    opposite,=np.flatnonzero((props['way']==228476247)&(props['tile']=='-3_6'))
    prev,=np.flatnonzero((props['way']==main)&(props['tile']=='-4_6'))
    need(props['order'][index]==71 and props['lanes'][prev]==4 and props['lanes'][opposite]==5,'Changed approach lanes')
    raw=json.loads(tags.read_bytes())
    need(raw['pbf']==json.loads((cache/'tags.json').read_bytes())['pbf_sha256'],'OSM extract changed')
    team=raw['links'][str(main)][2]
    need(team['lanes']=='4' and team['oneway']=='yes' and team['maxspeed']=='80' and team['name']=='올림픽대로','Check highway status')
    ids=list(range(126429,126440));arm=126441
    tile=meshes('-3_6')
    w,f,l,t=tile[71];v=t[:12,:2]
    need(f==12 and abs(w-6.4)<.01 and l==2 and len(t)==14,'Changed main surface')
    end=int(e[ids[-1]]['b'])
    need(set(np.flatnonzero(e['a']==end))=={126440,126441},'Changed fork')
    need(e[arm]['way']==1384129338 and props['order'][opposite]==11 and
        all(e['lanes'][i]==2 and abs(e['width'][i]-6.4)<.01 and e['flags'][i]==28 for i in ids+[arm]),'Changed links')
    need(tile[166][1:3]==(12,2) and len(tile[166][3])==3,'Changed left branch')
    u=tile[166][3][:2,:2]
    for i,p,q in list(zip(ids,v,v[1:]))+[(arm,*u)]:
        need(np.max(abs(n['p'][[e[i]['a'],e[i]['b']]]-[p,q]))<.02,'Changed mesh join')
    info,streets=moct(official)
    official_lanes={r[0]:r[1:4]for r in info if r[0]in('1180131501','1190000101','1190000105')}
    need(official_lanes['1180131501']==[4,'올림픽대로',80] and official_lanes['1190000101']==[2,'올림픽대로',80],'Recheck ITS links')
    s=Survey(hd,manifest)
    diff=np.diff(v,axis=0)
    dirs=unit(diff)
    distance=np.r_[0,np.cumsum(np.linalg.norm(diff,axis=1))]
    # Preserve both endpoints and look for a robust centre at shared vertices.
    fixed={0:0.,7:-3.2,len(v)-1:-3.2}
    marks=[];measure=[]
    for j,h in enumerate(dirs):
        for t in np.linspace(0,1,int(math.ceil(distance[j+1]-distance[j]))+1)[:-1]:
            p=v[j]+t*diff[j]
            off=survey_lanes(s,p,h)
            if off is None:continue
            marks.append(distance[j]+t*(distance[j+1]-distance[j]))
            measure.append(off)
    marks=np.array(marks);measure=np.array(measure)
    need(len(marks)>distance[-1]*.92,'Insufficient A2 support for four through lanes')
    shift=[]
    for j,(p,t) in enumerate(zip(v,distance)):
        estimate=np.median(measure[np.abs(marks-t)<18.])
        # Keep 0.8 m beyond the modelled westbound road and room to enter
        # the auxiliary lane. Tie into the unchanged four-lane upstream mesh.
        inner=8.+.8+6.4-road[opposite].distance(g.Point(p))
        shift.append(round(float(fixed.get(j,max(inner,min(estimate,-2.72)))),4))
    # A reverse bend can come closer between its vertices. Check the
    # inside shoulder against the whole opposite road, then relax only
    # the two affected controls toward the outer verge.
    for _ in range(5):
        for j,h in enumerate(dirs):
            normal=h[::-1]*[-1,1]
            boundary=v[j:j+2]+(np.array(shift[j:j+2])[:,None]-6.4)*normal
            residual=8.86-road[opposite].distance(g.LineString(boundary))
            if residual>.01:
                for k in (j,j+1):
                    if k not in fixed:shift[k]=round(shift[k]+residual,4)
    left=[];right=[]
    for j,h in enumerate(dirs):
        norm=h[::-1]*[-1,1]
        for f in np.linspace(0,1,101):
            p=v[j]+f*diff[j]+norm*(shift[j]+f*(shift[j+1]-shift[j]))
            left.append(p-6.4*norm);right.append(p+6.4*norm)
    gap=float(road[opposite].distance(g.LineString(left))-8.)
    need(gap>.75,'Recheck space for the median')
    expected=np.interp(marks,distance,shift)[:,None]+np.array([-4.8,-1.6,1.6,4.8])
    diff=abs(expected-measure)
    need(np.median(diff)<1.45 and np.percentile(diff,95)<2.9,'Cross-section fit is weak')
    rows=[]
    for j,i in enumerate(ids+[arm]):
        a,b=(v[j:j+2] if i!=arm else u)
        low,high=(shift[j:j+2] if i!=arm else (-6.4,0.))
        rows.append(dict(id=i,mesh=166 if i==arm else 71,leg=1 if i==arm else j+1,
            ax=round(a[0],3),ay=round(a[1],3),bx=round(b[0],3),by=round(b[1],3),
            start=low,end=high,count=2 if i==arm else 4))
    e['lanes'][ids]=4;e['width'][ids]=12.8
    expanded.mkdir(exist_ok=True,parents=True)
    with (expanded/'graph.bin').open('wb')as f:
        f.write(struct.pack('<ii',len(n),len(e)));n.tofile(f);e.tofile(f)
    (expanded/'matched.json').write_bytes((source/'matched.json').read_bytes())
    result=dict(way=main,tagged=4,source_graph=digest(source/'graph.bin'),expanded_sha256=digest(expanded/'graph.bin'),
        graph=dict(edges=len(e),nodes=len(n),added_edges=0,added_nodes=0),metres=round(distance[-1],3),lanes_before=2,lanes_after=4,
        source_hashes=dict(tags=digest(tags),manifest=digest(manifest)),rows=rows,observations=OBSERVATIONS,month='2026-06',
        through_sections=len(marks),worst_median_clearance_m=round(gap,4),
        median_lateral_residual_m=round(float(np.median(diff)),3),p95_lateral_residual_m=round(float(np.percentile(diff,95)),3),
        national=official_lanes,
        explanation='The 4-lane ITS link continues past the game tile boundary. The downstream inventory calls the road 2 lanes before the actual fork. Forward NGII A2 traces and Kakao Roadview show four through lanes. End the four-lane section where the two driveable pairs divide.',
        limits='Cross-sections used in fitting are not independent validation. The 3.2 m lane width and transition at the tile edge are game dimensions. Keep the opposing and incoming traffic separate.')
    print('Olympic',result['metres'],len(marks),np.percentile(diff,[50,95]),gap,shift)
    (out/'Olympic.json').write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n')
    with (out/'MetroOlympicData.inl').open('w')as f:
        f.write('// Generated by Tools/pilot_olympic.py. Eastbound lanes, plus the left fork.\n#pragma once\nnamespace SeoulOlympic {\n')
        f.write('struct Fit{int id,mesh,leg;double ax,ay,bx,by,start,end;int count;};\ninline constexpr Fit lanes[]={\n')
        for r in rows:f.write(' {'+','.join(map(str,r.values()))+'},\n')
        f.write('};\n}\n')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('cache','source','walk','official','hd','manifest','tags','out','expanded'):p.add_argument(k,type=Path)
    compile_road(**vars(p.parse_args()))
