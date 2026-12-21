"""Pick reproducible gameplay checks in districts where previous walkers entered dividers."""
import csv
import json
from pathlib import Path
import sys

import numpy as np
import shapely as g

from field_base import regions, root
from footway_source import read_index, OUTPUT
from footway_roads import Streets, unit, right, size, dot


def build(cache):
    paths,meta=read_index(cache/'current.npz')
    road=Streets(cache)
    rows=list(csv.DictReader((OUTPUT/'MedianReview.csv').open(encoding='utf8')))
    q=np.array([[float(x['east_m']),float(x['south_m'])] for x in rows])
    tree=g.STRtree(paths)
    zones=g.STRtree(g.points(q))
    a,b=tree.query(zones.geometries,predicate='dwithin',distance=75.)
    count=np.bincount(a,minlength=len(q))
    a,b=zones.query(zones.geometries,predicate='dwithin',distance=65.)
    local=np.bincount(a,minlength=len(q))
    strokes=[]
    for lines in json.loads((cache/'dividers.json').read_bytes()).values():
        strokes.extend([[x,y] for x,y,*_ in lines])
    marks=g.STRtree(g.points(strokes))
    output=[];table=[]
    for place in regions:
        gu=place['name']
        tests=[]
        for j,row in enumerate(rows):
            if row['district']!=gu or count[j]<2:
                continue
            pt=g.Point(q[j])
            ids=np.flatnonzero(road.way==int(row['osm_way_1']))
            if not len(ids):continue
            idx=ids[np.argmin(g.distance(road.lines[ids],pt))]
            if not road.major[idx] or road.blocked[idx] or not road.name[idx]:continue
            line=road.lines[idx]
            u=line.project(pt)
            vec=unit(np.array(line.interpolate(min(line.length,u+2)).coords[0])-np.array(line.interpolate(max(0,u-2)).coords[0]))
            if size(vec)<.99:continue
            measured=bool(len(marks.query(pt,predicate='dwithin',distance=21.)))
            neg=row['explicit_no_inner_sidewalk']=='1'
            busy=row['bus_corridor']=='1'
            score=min(30,count[j])/8.+min(local[j],6)+min(2,road.width[idx]/6.)+4*neg+6*measured-3*busy
            tests.append(dict(legacy=int(row['legacy_id']),road=str(road.name[idx]),point=list(q[j]),heading=float(np.arctan2(vec[1],vec[0])),
                              painted=measured,no_sidewalk=neg,nearby_routes=int(count[j]),score=float(score)))
        tests.sort(key=lambda v:-v['score'])
        assert tests,gu
        picks=[]
        for t in tests:
            if not any(np.linalg.norm(np.subtract(t['point'],r['point']))<65 for r in picks):
                picks.append(t)
                if len(picks)==4:break
        if gu=='Jongno-gu':
            centre=[-273.,-199.]
            nearest=min(tests,key=lambda v:np.linalg.norm(np.subtract(v['point'],centre)))
            picks=[dict(nearest,point=centre,road='사직로',heading=-3.018),*picks[:3]]
        output.append(dict(name=gu,cases=picks))
        table.append(' {'+','.join('{%.3f,%.3f,%.6f,%d}'%(*v['point'],v['heading'],v['legacy']) for v in picks)+'}')
    (root/'Source/Seoul/Private/FootwaySites.inl').write_text(',\n'.join(table)+'\n')
    (OUTPUT/'GameplaySites.json').write_text(json.dumps(output,ensure_ascii=False,indent=2)+'\n')
    print('Test roads',[s['cases'][0]['road'] for s in output])


if __name__=='__main__':
    build(Path(sys.argv[1]))
