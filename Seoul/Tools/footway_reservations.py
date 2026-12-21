"""Fill only evidenced traffic reservations between the two road meshes.

A pair of one-way road axes cannot tell us whether the separating space is a
park, a platform, asphalt or an unrecorded island. Match longitudinal centre
paint and safety-zone outlines and exclude competing uses before drawing.
"""
from collections import defaultdict
from pathlib import Path
import csv
import json
import sys

import numpy as np
import shapely as g

from footway_roads import size, unit, dot, right, legs, tiles
from footway_space import WalkSpace
from footway_source import OUTPUT, read_index, write_index


def hatch(site):
    # Survey supplies the perimeter only. Diagonal spacing is a rendering choice.
    with np.errstate(invalid="ignore",divide="ignore"):
        boundary=g.get_coordinates(g.oriented_envelope(site))
    assert np.isfinite(boundary).all()
    axes=np.diff(boundary,axis=0)[:2]
    along=unit(axes[np.argmax(size(axes))])
    sweep=unit(along+right(along))
    tangent=right(sweep)
    xy=np.array(site.centroid.coords[0])
    bounds=(boundary-xy)@sweep
    p=np.arange(np.min(bounds),np.max(bounds),1.75)[:,None]*sweep+xy
    cross=g.linestrings(np.stack([p-tangent*160.,p+tangent*160.],axis=1))
    parts=g.get_parts(g.intersection(cross,g.buffer(site,-.09)))
    paths=[site.exterior,*parts[g.length(parts)>.28]]
    a,b,_=legs(g.segmentize(paths,2.5))
    return a,b


def build(cache):
    space=WalkSpace(cache)
    roads=space.roads
    current,attr=read_index(cache/'current.npz')
    # Never extrapolate the treatment through an unregistered space.
    z=dict(np.load(cache/'pairs.npz'))
    a,b=z['left'],z['right']
    allowed=(z['same']&~z['stops']&~z['blue']&(z['gap']>.58)&(z['gap']<8.)
             &roads.major[a]&roads.major[b]&~(roads.blocked[a]|roads.blocked[b]).astype(bool)
             &(dot(roads.axis[z['seg']],roads.axis[z['opp']])<-.95))
    idx=np.flatnonzero(allowed)
    land=space.pairs.geometries
    avoid=[(space.area,1.0),(space.blocks,.38),(space.trunks,.78),(space.barriers,.36),
           (space.cars,.5),(g.STRtree(current),.82),(g.STRtree([space.sajik,g.box(-45.,-210.,41.,500.)]),4.),
           (g.STRtree(space.islands[space.zone['style']!='001']),.55)]
    gardens=[g.Polygon(v) for _,kind,v in json.loads((cache/'areas.json').read_bytes()) if kind==3 and len(v)>=4]
    avoid.append((g.STRtree(gardens),.3))
    for tree,margin in avoid:
        allowed[idx[tree.query(land[idx],predicate='dwithin',distance=margin)[0]]]=False
    idx=np.flatnonzero(allowed)
    print('Verified space candidates',len(idx),flush=True)
    # One transect can match only the nearest, locally parallel centreline.
    marks,m=read_index(cache/'marking.npz')
    centre_ids=np.flatnonzero(m['kinds']==1)
    v,w,owner=legs(marks[centre_ids])
    axis=unit(w-v)
    mid=g.points((z['a'][idx]+z['b'][idx])*.5)
    line=g.STRtree(g.linestrings(np.stack([v,w],1)))
    (i,j),dist=line.query_nearest(mid,max_distance=1.8,all_matches=False,return_distance=True)
    chosen=idx[i]
    exact=(np.abs(dot(axis[j],roads.axis[z['seg'][chosen]]))>.96)&(dist<z['gap'][chosen]*.405)
    chosen=chosen[exact]
    hits=centre_ids[owner[j[exact]]]
    groups=defaultdict(list)
    for id_,q in zip(hits,chosen):
        groups[id_].append(q)
    reserved=[]
    reports=[]
    drawings=defaultdict(list)
    filenames={f.stem for f in tiles()}
    def pen(a,b,style):
        for x,y in zip(a,b):
            cell=np.floor((x+y)/2000.).astype(int)
            name=f'{cell[0]}_{cell[1]}'
            if name in filenames:
                drawings[name].append([*x,*y,style])
    # Avoid laying an extra paint stroke where the field importer already
    # renders one on the road or a pedestrian crossing supersedes the line.
    zebra=g.STRtree(space.stripe)
    zones=g.STRtree(space.islands)
    for key,take in sorted(groups.items()):
        # Require a run, not one nearby point. Clip the original geometry.
        if len(take)<3:
            continue
        region=g.union_all(land[take])
        inside=g.get_parts(g.intersection(marks[key],region))
        inside=inside[g.length(inside)>6.8]
        if not len(inside):
            continue
        parts=land[take]
        keep=g.STRtree(inside).query(parts,predicate='intersects')[0]
        if not len(keep):
            continue
        reserved.extend(parts[np.unique(keep)])
        x,y,parent=legs(g.segmentize(inside,1.5))
        length=size(y-x)
        stroke=g.linestrings(np.stack([x,y],axis=1))
        use=np.ones(len(x),bool)
        for tree,d in ((zebra,.21),(zones,.08),(space.street,.11)):
            use[tree.query(stroke,predicate='dwithin',distance=d)[0]]=False
        style=int(m['styles'][key])
        if style==2:
            chain=length.cumsum()-length*.5
            use&=(chain%6.)<3.
        pen(x[use],y[use],style)
        if use.any():
            reports.append(('A058_L',str(m['ids'][key]),style,round(float(length[use].sum()),2)))
    print('Centreline alignments',len(reports),flush=True)
    # A safety zone must be on the carriageway, bounded by the same pair
    # and free of bus facilities, registered walkways and physical islands.
    ok=g.STRtree(land[idx])
    reject=g.STRtree(land[~allowed])
    surface=space.islands
    ids=np.flatnonzero((space.zone['style']=='001')&(g.area(surface)>5.)&(g.area(surface)<660.)&
                        (g.minimum_bounding_radius(surface)<65.))
    total=0
    for k in ids:
        patch=surface[k]
        pair=ok.query(patch,predicate='intersects')
        if not len(pair) or len(reject.query(patch,predicate='intersects')):
            continue
        if len(zebra.query(patch,predicate='dwithin',distance=.26)):
            continue
        if any(len(tree.query(patch,predicate='dwithin',distance=d)) for tree,d in avoid):
            continue
        union=g.union_all(land[idx[pair]])
        if patch.intersection(union).area < .77*patch.area:
            continue
        rest=patch.difference(union.buffer(.24))
        if not rest.is_empty:
            near=space.street.query(rest,predicate='intersects')
            if rest.difference(g.union_all(space.street.geometries[near])).area>1.5:
                continue
        reserved.extend(land[idx[pair]])
        reserved.append(patch)
        x,y=hatch(patch)
        pen(x,y,4)
        reports.append(('A005_A',str(space.zone['ids'][k]),1,round(patch.area,2)))
        total+=1
    assert len(reserved)>0
    rows=np.array([g.LineString(x.exterior.coords) for x in reserved])
    write_index(cache/'reservation.npz',rows)
    (cache/'dividers.json').write_text(json.dumps(drawings,separators=(',',':')))
    with (OUTPUT/'TrafficPaint.csv').open('w',encoding='utf8') as out:
        wr=csv.writer(out,lineterminator='\n')
        wr.writerow(['inventory','id','style','metres_line_or_square_metres_zone'])
        wr.writerows(reports)
    print('Verified zones',total,'segments',sum(map(len,drawings.values())),'tiles',len(drawings),flush=True)


if __name__=='__main__':
    build(Path(sys.argv[1]))
