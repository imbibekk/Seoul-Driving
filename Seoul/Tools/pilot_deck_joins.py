"""Build open parapets and shared elevations for three reviewed Seoul ramp joins.

A plan-view crossing alone must never remove a barrier. Require the actual
shared OSM node, an incident directed link on each of the two decks, a
matching pair of national link records and two transverse rail intersections.
Use NGII where present. No map provider data or API keys enter this export.
"""
import json
import numpy as np
import shapely as g
from pilot_visitor_lanes import coords,unit,digest

# Street view reference, rendered tile, main & slip indexes, graph node,
# source ways, national directed link IDs, OSM junction. Last is a merge.
SITES=(
    (13,'-10_0',87,1,63,1499020152,204144676,'1130090101','1130067100',13727481015),
    (16,'2_5',46,13,212389,524280031,183272727,'1020001003','1020032000',1666195509),
    (15,'5_-3',100,12,259550,399174158,183272585,'1070075301','1070035500',2147578808))

def check(ok,reason):
    if not ok:raise ValueError(reason)

def outline(road,sign):
    width,_,_,v=road
    direction=unit(np.diff(v[:,:2],axis=0))
    edge=sign*width*.5*np.c_[-direction[:,1],direction[:,0]]
    return g.LineString(np.stack([v[:-1,:2]+edge,v[1:,:2]+edge],axis=1).reshape(-1,2))

def validate(roads,national,index,way,tag,at,survey):
    w,flags,lanes,v=roads[index]
    check(flags in (10,14) and abs(w-3.2*lanes)<.001,'changed street class')
    check(tag.get('bridge') in ('viaduct','yes') and tag.get('oneway')=='yes','changed bridge')
    record,route=national
    check(record[1]==lanes and record[5]=='0','national lane count or direction')
    line=g.LineString(v[:,:2])
    along=line.project(g.Point(at))
    s=np.arange(max(0,along-170),min(line.length,along+170),3.)
    def near(path,ds):
        return g.get_coordinates(g.line_interpolate_point(path,np.clip(ds,0,path.length)))
    pts=near(line,s)
    angle=unit(near(line,s+1)-near(line,s-1))
    same,_=survey.check(pts,angle)
    t=g.line_locate_point(route,g.points(pts))
    tangents=unit(near(route,t+1.5)-near(route,t-1.5))
    gap=np.linalg.norm(pts-near(route,t),axis=1)
    good=(t>.5)&(t<route.length-.5)&((angle*tangents).sum(axis=1)>.93)&(gap<10.)
    check(good.sum()>=15 and np.ptp(s[good])>42,'national direction check')
    return dict(way=way,mesh=index,lanes=lanes,width_m=round(w,2),national_id=record[0],national_road=record[2],
                revision=record[6],samples=len(s),national_aligned_10m=int(good.sum()),ngii_aligned_6m=int((same<=6).sum()))

def fit(cache,official,output,nodes,edges,survey,meshes,subset):
    ids={w for e in SITES for w in e[5:7]}
    wanted={k for e in SITES for k in e[7:9]}
    tags=subset(cache/'ways.jsonl',ids)
    refs=subset(cache/'refs.jsonl',ids)
    national={v[0]:(v,g.from_wkb(b)) for _,v,b in map(json.loads,(official/'roads.jsonl').open()) if v[0] in wanted}
    check(wanted==national.keys(),'missing national links')
    rows=[];points=[];report=[]
    for site,tile,mi,ri,node,through,branch,nm,nr,osm in SITES:
        roads=meshes(tile)
        at=nodes['p'][node]
        M,R=roads[mi],roads[ri]
        check((M[1],R[1])==(14,10),'unexpected interchange')
        check(set(refs[through][0])&set(refs[branch][0])=={osm},'not a shared map node')
        evidence=[]
        for row,way,source in [(mi,through,nm),(ri,branch,nr)]:
            index=refs[way][0].index(osm)
            check(np.linalg.norm(np.array(tags[way][1][index])-at)<.025,'junction moved')
            valid=(edges['way']==way)&((edges['a']==node)|(edges['b']==node))&((edges['flags']&10)==10)
            check(valid.any() and np.all(edges['lanes'][valid]==roads[row][2]),'unconnected bridge or lane change')
            evidence.append(validate(roads,national[source],row,way,tags[way][0],at,survey))
        main,ramp=[g.LineString(q[3][:,:2])for q in (M,R)]
        shared=g.Point(at)
        check(main.distance(shared)<.01 and ramp.distance(shared)<.01,'displaced ramp')
        from_start=ramp.project(shared)<.02
        check(from_start or abs(ramp.project(shared)-ramp.length)<.02,'ramp split in middle')
        side=outline(M,1)
        cuts=[];ends=[]
        for sign in (-1,1):
            hit=side.intersection(outline(R,sign))
            check(isinstance(hit,g.Point) and not hit.is_empty,'ambiguous rail intersection')
            # Check that both projections are onto the flat edge of a segment.
            for road,line in [(M,main),(R,ramp)]:
                check(abs(line.distance(hit)-.5*road[0])<.002,'unresolved corner')
            cuts.append(main.project(hit));ends.append(ramp.project(hit))
        begin,end=sorted(cuts)
        check(end-begin>8 and (ends[1]<ends[0])==from_start,'reversed or short ramp')
        off=[[0.,station] if from_start else [station,ramp.length]for station in ends]
        tx,ty=map(int,tile.split('_'))
        for index,mesh,gaps in [(mi,M,[(0.,0.),(begin,end)]),(ri,R,off)]:
            width,flags,_,v=mesh
            rows.append((tx,ty,index,flags,len(v),width,*v[0,:2],*v[-1,:2],*gaps[0],*gaps[1]))
        # Blend a separate estimated height profile into the main deck at
        # its own station. Leave both the common node and the far end fixed.
        curve=R[3]
        axis=np.r_[0,np.cumsum(np.linalg.norm(np.diff(curve[:,:2],axis=0),axis=1))]
        gap=(axis-ends[0])*(1 if from_start else -1)
        guide=g.LineString(M[3]);local_height=g.line_interpolate_point(guide,g.line_locate_point(guide,g.points(curve[:,:2])))
        difference=g.get_z(local_height)-curve[:,2]
        weight=np.clip((gap-6.)/42.,0.,1.)
        rise=difference*(1-weight*weight*(3.-2.*weight))
        check(abs(rise[0])<.005 and abs(rise[-1])<.005 and np.max(abs(rise))<1.25,'incompatible heights')
        rise[[0,-1]]=0.
        # The ramp at Gayang already climbed at nearly 10% up to a
        # sharp reversed slope on the tile edge. Ease back over the full
        # remaining distance rather than steepening that short grade.
        if tile=='-10_0':
            last=int(np.searchsorted(axis,ends[0]))
            grade=np.interp(axis[last:],[axis[last],axis[-1]],[curve[last,2]+rise[last],curve[-1,2]])
            rise[last:]=grade-curve[last:,2]
        check(max(abs(rise))<1.25,'large ramp adjustment')
        links=edges[edges['way']==branch]
        keys=np.unique(np.r_[links['a'],links['b']])
        saved=0
        for j in np.flatnonzero(abs(rise)>.0001):
            p=curve[j]
            sel=keys[np.linalg.norm(nodes['p'][keys]-p[:2],axis=1)<.01]
            check(len(sel)==1,'ambiguous ramp sample')
            k=int(sel[0])
            adjacent=(edges['a']==k)|(edges['b']==k)
            check(nodes['signal'][k]<0 and adjacent.sum()==2 and np.all(edges['way'][adjacent]==branch),'extra road at height sample')
            check(abs(nodes['z'][k]-p[2])<.003,'nonconforming graph height')
            za=float(p[2]+rise[j])
            nodes['z'][k]=za
            points.append((tx,ty,ri,int(j),k,*p,za))
            saved+=1
        fixed=curve[:,2]+rise
        z=g.LineString(np.c_[curve[:,:2],fixed])
        pos=g.line_interpolate_point(z,np.arange(min(ends),max(ends)+.001,.25))
        delta=g.get_z(g.line_interpolate_point(guide,g.line_locate_point(guide,pos)))-g.get_z(pos)
        check(np.max(abs(delta))<.15 and np.max(abs(np.diff(fixed)/np.diff(axis))[np.abs(np.diff(rise))>0])<.098,'unsafe deck transition')
        report.append(dict(scene=site,tile=tile,map_node=osm,node=node,junction=coords(*at),roads=evidence,
            main_open_m=round(end-begin,3),main_station_m=[round(begin,4),round(end,4)],ramp_hidden_m=np.round(off,4).tolist(),
            adjusted_vertices=saved,largest_height_change_m=round(float(max(abs(rise))),3),max_center_gap_m=round(float(max(abs(delta))),4)))
    check(len({p[4]for p in points})==len(points),'overlapping edits')
    data=dict(sites=report,source_sha256=digest(official/'roads.jsonl'),
              note='Deck and parapet dimensions are modelled. The existing ramp and highway share a verified node. Heights meet at the join and blend back to the original ramp profile. Lane survey figures measure local plan-view proximity only.')
    (output/'Ramp joins.json').write_text(json.dumps(data,ensure_ascii=False,indent=2)+'\n')
    with (output/'MetroRampData.inl').open('w')as f:
        f.write('// Generated by Tools/pilot_deck_joins.py. Distances are in metres.\n')
        for name,values in [('Edge boundaries',rows),('Lift heights',points)]:
            f.write('inline constexpr '+name+'[]={\n')
            for row in values:
                f.write(' {'+','.join(str(int(q)) if i<5 else ('%.11f'%q) for i,q in enumerate(row))+'},\n')
            f.write('};\n')
    print('Deck joins',[(s['scene'],s['main_open_m'],s['adjusted_vertices'],s['max_center_gap_m'])for s in report])
    return len(rows),len(points)

