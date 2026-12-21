"""Match Seoul's A067 hump type and footprint to independent NGII C4 geometry.
The height of a physical hump is a reference profile. Never assign raised
geometry or suspension motion to an image-only marking.
"""
import argparse,json,math,hashlib,struct
from pathlib import Path
from collections import Counter
import numpy as np
import shapefile
import shapely as g
from field_base import project,metres,district,regions
from footway_source import read_index,polygons
from footway_roads import Streets,right
from pilot_visitor_lanes import graph,write,digest,coords,PIN as SOURCE_COMMIT,kinds
from pilot_visitor_paint import csvrows

def c4_rectangles(root,manifest):
    """Read only NGII C4. Reject truncated, mixed or stale tile snapshots."""
    info=json.loads(manifest.read_bytes())
    if info['revision']!=SOURCE_COMMIT:
        raise ValueError('Review NGII source edition')
    data=[]
    keys=[]
    o=info['origin']
    scale=np.abs(metres)/[o['kx'],o['kz']]
    origin=np.array([o['lon']-126.977,o['lat']-37.574])*metres
    for key,signature in sorted(info['used_tile_hashes'].items()):
        raw=(root/(key+'.bin')).read_bytes()
        digest=hashlib.sha256(raw).hexdigest()
        if raw[:4]!=b'HDR1' or digest!=signature:
            raise ValueError('NGII input mismatch '+key)
        counts=np.frombuffer(raw,offset=4,count=6,dtype='<u4')
        if len(raw)!=28+2*int(counts@[4,3,5,5,6,6]):
            raise ValueError('NGII byte count '+key)
        count=int(counts[2])
        if not count:continue
        offset=28+2*int(counts[:2]@[4,3])
        raw_rects=np.frombuffer(raw,offset=offset,count=count*5,dtype='<i2').reshape(count,5).astype(float)
        tile=np.array([int(v) for v in key.split('_')])*2000.
        centre=origin+(tile+.1*raw_rects[:,:2])*scale
        theta=raw_rects[:,2]/1e4
        minor=np.column_stack((np.cos(theta),np.sin(theta)))
        across=right(minor)*raw_rects[:,3:4]*.1*scale
        along=minor*raw_rects[:,4:5]*.1*scale
        data.append(np.stack((centre-across-along,centre+across-along,
                              centre+across+along,centre-across+along),1))
        keys.extend(key+':'+str(n) for n in range(count))
    box=np.concatenate(data,axis=0)
    return box,keys


def unit(u):
    return u/np.linalg.norm(u)
def size(v):return float(np.linalg.norm(v))
def edges(p):
    shapes=np.array(p.exterior.coords)
    points=shapes[:4]
    v,w=sorted((points[1]-points[0],points[2]-points[1]),key=size)
    return unit(v),unit(w),size(v),size(w)

def make(humps,hd,manifest,walk,cache,project_dir,output):
    output.mkdir(parents=True,exist_ok=True)
    rows=[];points=[];items=[];orig=[]
    shp=shapefile.Reader(str(humps),encoding='euc-kr',encodingErrors='replace')
    if len(shp)!=18384:raise ValueError('Review new city survey version')
    for record in shp.iterShapeRecords():
        row=record.record
        if (row.STAT_CDE,row.VIEW_CDE,row.EVE_CDE)!=('001','002','001')or len(record.shape.parts)!=1:continue
        poly=g.Polygon(record.shape.points)
        if poly.area<.1 or not poly.is_valid:continue
        items.append((row.oid,row.MGRNU,{'001':'raised','002':'painted'}[row.A067_KND_C]))
        orig.append(poly)
        points.append(poly.centroid.coords[0])
    xy=project(points);labels=district(xy)
    boxes,tile=c4_rectangles(hd,manifest)
    centres=boxes.mean(1)
    mask=district(centres)>=0
    box_points=g.points(centres[mask]);target=g.points(xy)
    first,second=g.STRtree(box_points).query(target,predicate='dwithin',distance=8.)
    mutual=(np.bincount(first)[first]==1)&(np.bincount(second)[second]==1)&(labels[first]>=0)
    i=first[mutual];j=np.flatnonzero(mask)[second[mutual]]
    print('reciprocal at 8 m',len(i),'C4',int(mask.sum()),'valid',int(sum(labels>=0)))
    r=Streets(walk);street_index=r.segment_tree()
    tags=json.loads((cache/'matched.json').read_bytes())
    nd,links=graph(cache);level=kinds(links,tags)>0
    grade=g.STRtree(g.linestrings(nd['p'][np.stack([links['a'][level],links['b'][level]],axis=1)]))
    ref=project_dir/'Reference'
    special=set(json.loads((ref/'Pilot/StreetFits.json').read_bytes())['streets'])
    at_grade=g.STRtree(polygons(read_index(walk/'A004_A.npz')[0]))
    islands=g.STRtree(polygons(read_index(walk/'A005_A.npz')[0]))
    barriers=g.STRtree(polygons(read_index(walk/'blocks.npz')[0]))
    active=csvrows(ref/'Footways/CrossingAssignments.csv')
    cross=g.STRtree(g.points([[float(a['east']),float(a['south'])]for a in active]))
    # Project all city corners at once, retaining the original record numbers.
    full=project(g.get_coordinates(np.array(orig,dtype=object)[i]))
    stops=np.r_[0,np.cumsum(g.get_num_coordinates(np.array(orig,dtype=object)[i]))]
    causes=Counter()
    def choose(k,a,b):
        p=xy[a];q=centres[b]
        idx,number,kind=items[a]
        # In the packaged build the asphalt triangles covered only part of
        # these paint rectangles. Keep them out of both rendering and contact.
        if idx in {8821,16320}:return 'partial in-game road'
        gap=size(p-q)
        if gap>2.6:return 'position'
        city=g.Polygon(full[stops[k]:stops[k+1]])
        if not city.is_valid or city.area<4.:return 'city polygon'
        rect=city.minimum_rotated_rectangle
        if city.area<.84*rect.area:return 'irregular'
        narrow,across,depth,width=edges(rect)
        ng=g.Polygon(boxes[b])
        if not ng.is_valid or ng.area<4.:return 'C4 box'
        _,transverse,hdep,hspan=edges(ng)
        if abs(across@transverse)<.962 or not (.63<depth/hdep<1.50 and .63<width/hspan<1.50):return 'orientation or scale'
        if city.intersection(ng).area<.51*max(city.area,ng.area):return 'limited agreement'
        if not (2.35<=depth<=5.5 and 3.7<=width<=17.):return 'unusual dimensions'
        if kind=='raised'and not (3.1<=depth<=4.1):return 'different vertical design'
        if len(grade.query(city,predicate='dwithin',distance=9.)):return 'other level'
        if len(cross.query(city,predicate='dwithin',distance=5.)) or len(at_grade.query(city,predicate='dwithin',distance=2.)):return 'pedestrian'
        if len(islands.query(city,predicate='dwithin',distance=.55)):return 'island'
        relevant=street_index.query(g.Point(p),predicate='dwithin',distance=5.)
        matches={}
        for seg in sorted(relevant):
            road=r.ids[seg]
            if r.flags[road]&(1|2|32|64|128)or r.blocked[road]or r.length[seg]<.32:continue
            dist=street_index.geometries[seg].distance(g.Point(p))
            if dist>r.half[road]-.1:continue
            key=str(r.way[road]); t=tags.get(key,{})
            if (t.get('bridge','no')!='no' or t.get('tunnel','no')!='no' or t.get('covered','no')!='no'
                or t.get('layer','0')!='0' or t.get('junction')in ('roundabout','circular')):continue
            if not (3.4<=r.width[road]<=16.5) or r.half[road]<dist+.8:continue
            if road not in matches or dist<matches[road][0]:matches[road]=(dist,seg)
        if len(matches)!=1:return 'uncertain road'
        base,(off,seg)=next(iter(matches.items()))
        if abs(narrow@r.axis[seg])<.983:return 'skew'
        tx,ty=map(int,r.tile[base].split('_'))
        if f'r:{tx}_{ty}:{r.order[base]}'in special:return 'other street treatment'
        if min(*(p-[tx*1000,ty*1000]), *(([tx*1000+1000,ty*1000+1000])-p))<16.:return 'seam'
        if abs(p[0])<100 and -270<p[1]<420:return 'palace'
        # Clip transverse coverage to the narrower of the two real outlines
        # and the actual local carriageway. Keep drainage space at both ends.
        ux=r.axis[seg];side=right(ux)
        lateral=float((p-r.a[seg])@side)
        edges0=np.asarray(rect.exterior.coords)
        shift=(edges0-p)@side
        left=max(float(min(shift))+.18,-r.half[base]-lateral+.27)
        end=min(float(max(shift))-.18,r.half[base]-lateral-.27)
        if end-left<max(width*.65,3.15):return 'kerb'
        centre=p+side*(left+end)*.5
        delta=depth*.5
        across_game=(end-left)*.5
        pts=np.array([centre+ux*y+side*x for x,y in [(-across_game,-delta),(across_game,-delta),(across_game,delta),(-across_game,delta)]])
        area=g.Polygon(pts)
        if area.intersection(city).area<.88*area.area:return 'footprint'
        if area.intersection(ng).area<.55*area.area:return 'survey extent'
        if len(barriers.query(area,predicate='intersects')):return 'obstruction'
        for pt in pts:
            if r.lines[base].distance(g.Point(pt))>r.half[base]-.16:return 'curvature'
        for road in r.index.query(area,predicate='dwithin',distance=6.):
            if road!=base and area.distance(r.lines[road])<r.half[road]+.55:return 'junction'
        if min(abs(point)for point in (r.lines[base].project(g.Point(centre)),r.lines[base].length-r.lines[base].project(g.Point(centre))))<4.:return 'short end'
        # The city operation code is the sole source of the type. The nominal
        # 100 mm rise only models raised records close to the 3.6 m standard.
        lat,lon=coords(*centre)
        return dict(row=idx,city_id=number,c4=tile[b],kind=kind,district=regions[labels[a]]['name'],
               road=str(r.name[base]),way=int(r.way[base]),tx=tx,ty=ty,mesh=int(r.order[base]),
               x=round(float(centre[0]),5),y=round(float(centre[1]),5),u=round(float(ux[0]),8),v=round(float(ux[1]),8),
               half_span=round(across_game,5),half_depth=round(delta,5),model_rise=0.1 if kind=='raised'else 0.,
               centre_gap_m=round(gap,3),clip_shift_m=round(size(centre-p),4),
               lat=lat,lon=lon,review=f'https://map.kakao.com/link/roadview/{lat},{lon}')
    for k,(a,b)in enumerate(zip(i,j)):
        result=choose(k,a,b)
        if isinstance(result,dict):rows.append(result)
        else:causes[result]+=1
    print('accepted',len(rows),Counter(r['kind']for r in rows),'districts',len({r['district']for r in rows}),causes)
    rows.sort(key=lambda q:(q['tx'],q['ty'],q['mesh'],q['row']))
    if not rows:return
    write(output/'HumpFits.csv',rows)
    digits='tx ty mesh row x y u v half_span half_depth model_rise'.split()
    text=['// Generated by Tools/pilot_visitor_humps.py. Coordinates in metres.',
        'namespace SeoulHumps {','struct Site {int tx,ty,road,row;double x,y,u,v,span,depth,rise;};','inline constexpr Site sites[]={']
    for r in rows:text.append(' {'+','.join(str(r[k])for k in digits)+'},')
    text+=['};','}']
    (output/'MetroHumpData.inl').write_text('\n'.join(text)+'\n')
    info=dict(source='Seoul Metropolitan Government OA-15541 A067, NGII C4 via VWorld and KoreaWorld',revision=SOURCE_COMMIT,
               note='Paint-only 002 has no lift. 001 gets a modelled circular profile of 100 mm where measured depth is 3.1 to 4.1 m. No site height is reported.',
               held_rows={8821:.9326,16320:.3953},eligible=len(i),types=Counter(r['kind']for r in rows),districts=len({r['district']for r in rows}),excluded=causes,
               inputs={p.name:digest(p)for p in [humps,manifest,cache/'graph.bin',walk/'roads.npz',ref/'Footways/CrossingAssignments.csv']})
    (output/'HumpFits.json').write_text(json.dumps(info,indent=2)+'\n')
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for k in ('project_dir','humps','hd','manifest','walk','cache','output'):parser.add_argument('--'+k,type=Path,required=True)
    make(**vars(parser.parse_args()))

