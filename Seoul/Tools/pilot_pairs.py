"""Restore omitted double yellow centre markings where two B2 lines corroborate
a current Seoul A058 record. Use only ordinary, unsplit surface roads.
"""
import argparse,json,struct,zlib
from pathlib import Path
from collections import defaultdict,Counter
import numpy as np
import shapely as g
from footway_roads import Streets
from footway_source import read_index
from field_base import district,regions
from pilot_visitor_lanes import Survey,graph,kinds,digest,coords,write,PIN
from pilot_visitor_paint import csvrows,boulevard
from pilot_visitor_dividers import load_markings,statuses,local_tangent,correspond

def field_lines(root,db,state):
    tiles=json.loads((root/'Reference/Field/Streets.json').read_bytes())['tiles']
    record=struct.Struct('<ii6f4B')
    pts=[]
    for name,want in sorted(tiles.items()):
        f=db/'Field/Streets'/name
        if digest(f)!=want:raise ValueError(name)
        data=f.read_bytes()
        raw=zlib.decompress(data[4:])
        magic,_,_,n=struct.unpack_from('<4i',raw)
        if magic!=0x4d524b32 or len(raw)!=int.from_bytes(data[:4],'little') or n*record.size>len(raw)-16:raise ValueError(name)
        for j in range(len(raw)-n*record.size,len(raw),record.size):
            road,src,x,y,xx,yy,trace,claim,kind,style,boundary,_=record.unpack_from(raw,j)
            if 1<=state[src]<=2 and kind==1:pts.append(((x,y),(xx,yy)))
    return g.STRtree(g.linestrings(pts))

def pair(tree,pts,tangent):
    # Intersect both paint strokes with the road's section. Exclude mere
    # duplicates at adjoining vertices and pairs on different bearings.
    p=g.get_coordinates(pts)
    right=np.stack((-tangent[:,1],tangent[:,0]),axis=1)
    left=np.full(len(p),np.inf)
    high=-left.copy()
    cuts=g.linestrings(np.stack([p-right*1.25,p+right*1.25],axis=1))
    ii,jj=tree.query(cuts,predicate='intersects')
    if len(ii):
        mesh=tree.geometries[jj]
        hit=g.intersection(cuts[ii],mesh)
        v=g.get_coordinates(g.get_point(mesh,1))-g.get_coordinates(g.get_point(mesh,0))
        raw=abs((v*tangent[ii]).sum(axis=1))
        ok=(g.get_type_id(hit)==0)&(raw>.993*np.linalg.norm(v,axis=1))&(raw>.10)
        index=ii[ok]
        distance=np.sum((g.get_coordinates(hit[ok])-p[index])*right[index],axis=1)
        np.minimum.at(left,index,distance)
        np.maximum.at(high,index,distance)
    missing=~np.isfinite(left)
    left[missing]=high[missing]=0.
    mid=(left+high)*.5
    return mid,high-left,p+right*mid[:,None]

def generate(root,hd,manifest,cache,walk,output,observations=None):
    output.mkdir(parents=True,exist_ok=True)
    ref=root/'Reference/Pilot';db=root/'Content/Metro'
    current={int(x['shape']):x for x in csvrows(ref/'CurrentLines.csv')
           if x['kind']=='1' and x['style']=='3' and int(x['pieces'])==0 and x['status']=='consistent'}
    state=statuses(db)
    tg,attr=read_index(walk/'marking.npz')
    use=np.isin(attr['ids'],list(current))&(attr['kinds']==1)&(attr['styles']==3)&(state[attr['ids']]==1)
    selected=g.STRtree(tg[use]);ids=attr['ids'][use]
    other=g.STRtree(tg[~use&(attr['kinds']==1)&np.isin(state[attr['ids']],[1,2])])
    print(len(ids),'active records with no rendering',flush=True)
    live=field_lines(root,db,state)
    marks=load_markings(hd,manifest)
    m=marks[marks[:,4]==501]
    b2=g.STRtree(g.linestrings(m[m[:,5]==111,:4].reshape(-1,2,2)))
    avoid=g.STRtree(g.linestrings(m[m[:,5]!=111,:4].reshape(-1,2,2)))
    tags=json.loads((cache/'matched.json').read_bytes())
    nodes,edges=graph(cache)
    elevated=kinds(edges,tags)>0
    grade=g.STRtree(g.linestrings(nodes['p'][np.stack([edges['a'][elevated],edges['b'][elevated]],axis=1)]))
    reserved=set(json.loads((ref/'StreetFits.json').read_bytes())['streets'])
    plans=boulevard(db)
    cuts=defaultdict(list)
    for file in ['CrosswalkPaint.csv','DashedYellow.csv']:
        for row in csvrows(output/file):
            cuts[(int(row['tx']),int(row['ty']),int(row['road']))].append((float(row['start']),float(row['end'])))
    streets=Streets(walk)
    candidates=np.unique(streets.index.query(selected.geometries,predicate='dwithin',distance=2.1)[1])
    print('fragments to screen',len(candidates),flush=True)
    spans=[]
    for j in candidates:
        lanes=int(streets.lanes[j])
        if streets.flags[j]&(1|2|8|32|64|128)or streets.blocked[j] or lanes not in (2,4,6):continue
        if not 2.64<=streets.width[j]/lanes<=3.78:continue
        key=str(streets.tile[j]);road=int(streets.order[j])
        if f'r:{key}:{road}'in reserved:continue
        tx,ty=map(int,key.split('_'))
        way=str(streets.way[j]);t=tags.get(way,{})
        if any(t.get(k,'no')!='no'for k in ['bridge','tunnel','covered'])or t.get('layer','0')!='0'or t.get('junction')in ('roundabout','circular'):continue
        geom=streets.lines[j]
        total,runs=plans[key,road]
        if not runs or not geom.is_simple or total<12 or abs(total-geom.length)>.09:continue
        stations=np.linspace(0,total,int(np.ceil(total/1.17))+1)
        allowed=np.zeros(len(stations),bool)
        for a,b in runs:allowed|=(stations>a+.48)&(stations<b-.48)
        for a,b in cuts[(tx,ty,road)]:allowed&=(stations<a-.38)|(stations>b+.38)
        if allowed.sum()<10:continue
        points=g.line_interpolate_point(geom,stations)
        u=local_tangent(geom,points)
        offset,sep,mid=pair(b2,points,u)
        allowed&=(sep>.238)&(sep<.491)&(abs(offset)<(.48 if lanes==2 else .69))
        if allowed.sum()<10:continue
        pts=g.points(mid)
        choice=correspond(selected,pts,u,1.36)
        allowed&=(choice>=0)
        for tree,eps in ((avoid,1.6),(other,1.05),(live,2.05),(grade,7.8)):
            allowed[tree.query(pts,predicate='dwithin',distance=eps)[0]]=False
        good=np.flatnonzero(allowed)
        if not len(good):continue
        breaks=(np.diff(good)>1)|(np.abs(np.diff(offset[good]))>.12)|(np.abs(np.diff(sep[good]))>.10)|(np.diff(choice[good])!=0)
        for run in np.split(good,np.flatnonzero(breaks)+1):
            a,b=stations[run[0]],stations[run[-1]]
            if b-a<12:continue
            shape=int(ids[choice[run[0]]]);gu=int(district(mid[[run[len(run)//2]]])[0])
            if gu<0:continue
            route=mid[run];half=sep[run]*.5
            delta=np.diff(route,axis=0)
            if np.min(np.linalg.norm(delta,axis=1))<.8:continue
            max_gap=float(g.distance(pts[run],selected.geometries[choice[run]]).max())
            lat,lon=coords(*route[len(run)//2])
            spans.append(dict(tx=tx,ty=ty,road=road,total=round(total,4),start=round(a,4),end=round(b,4),
                way=int(way),lanes=lanes,street=str(streets.name[j]),district=regions[gu]['name'],shape=shape,
                registry=current[shape]['id'],B2_sections=len(run),max_record_offset=round(max_gap,3),
                max_mesh_offset=round(max(abs(offset[run])),3),min_gap=round(float(sep[run].min()),3),max_gap=round(float(sep[run].max()),3),
                lat=lat,lon=lon,review=f'https://map.kakao.com/link/roadview/{lat},{lon}',
                vertices=np.column_stack((route,half)).round(4).tolist()))
    spans.sort(key=lambda a:(a['tx'],a['ty'],a['road'],a['start']))
    if not spans:raise RuntimeError('No matched markings')
    audit=json.loads((observations or ref/'Median inspections.json').read_bytes())
    if len(audit)!=len(spans):raise ValueError('New visual check required')
    sv=Survey(hd,manifest)
    all_rows=[];kept=[];samples=[]
    lookup={(str(t),int(k)):j for j,(t,k) in enumerate(zip(streets.tile,streets.order))}
    for i,(span,note) in enumerate(zip(spans,audit)):
        verts=span.pop('vertices')
        if note['key']!=[span[k]for k in ('shape','tx','ty','road','start','end')]:
            raise ValueError('Review key changed')
        span.update(imagery=note['imagery'],view=note['category'],note=note['comment'])
        j=lookup[(f"{span['tx']}_{span['ty']}",span['road'])]
        segment=g.LineString(np.array(verts)[2:-2,:2])
        lane_gap=segment.distance(sv.lines[sv.index.nearest(segment)])
        mesh_gap=float(streets.width[j])/(2*span['lanes'])-float(np.max(g.distance(streets.lines[j],g.points(np.array(verts)[2:-2,:2]))))
        span.update(A2_clearance_m=round(lane_gap,3),inner_lane_gap_m=round(mesh_gap,3))
        span['installed']='held'
        if span['view'] in ('double','rail','posts'):
            barrier=0
            if mesh_gap>=1.365 and lane_gap>1.55:
                barrier={'rail':1,'posts':2}.get(span['view'],0)
            span['installed']=['paint','paint and rail','paint and posts'][barrier]
            kept.append([*(span[k]for k in ['tx','ty','road','shape','lanes']),len(samples),len(verts),barrier,span['total']])
            samples.extend(verts)
        all_rows.append(span)
    target=output/'Median fit.csv'
    write(target,all_rows)
    lines=['// Generated by Tools/pilot_pairs.py from NGII and Seoul municipal data.',
           'struct Run {int tx,ty,road,shape,lanes,first,count,guard;double total;};',
           'constexpr Run jobs[]={']
    lines+=[' {'+', '.join(map(str,r))+'},'for r in kept]
    lines+=['};','struct Point {double x,y,half;};','constexpr Point samples[]={']
    lines+=[' {'+', '.join(map(str,s))+'},'for s in samples]
    lines+=['};']
    (output/'MetroPairsData.inl').write_text('\n'.join(lines)+'\n')
    revised=[a for a in all_rows if a['installed']!='held']
    summary=dict(revision=PIN,candidates=len(all_rows),screened=len(ids),fragments=len(candidates),
         installed=len(kept),actions=dict(Counter(a['installed']for a in all_rows)),
         district_count=len(set(a['district']for a in revised)),plans_sha256=digest(target),
         registry_count=len(set(a['registry']for a in revised)),
         total_road_m=round(sum(a['end']-a['start']for a in revised),2),stroke_segments=2*(len(samples)-len(kept)),
         source='OA-15537 A058, NGII B2 pair kind 501 type 111, visual review at the midpoints. Centre-line paint clipped to existing game triangles.',
         limits='Partial lengths only. A physical divider additionally requires a visible barrier and clearance to both the surveyed A2 travel paths and the innermost game lane. Post spacing and dimensions are estimated. No direction or turn rules are inferred.')
    (output/'Median fit.json').write_text(json.dumps(summary,ensure_ascii=False,indent=2)+'\n')
    print(summary)
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('root','hd','manifest','cache','walk','output'):p.add_argument('--'+k,type=Path,required=True)
    p.add_argument('--observations',type=Path)
    generate(**vars(p.parse_args()))

