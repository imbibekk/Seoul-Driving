"""Generate the offline walking review from the real game files and capture log.

Usage: footway_guide.py cache-directory MedianReview.log release-folder [ShoeReview.log]
Keep the before and after camera captures in release-folder/Street.
"""
from collections import defaultdict
import csv
import json
from pathlib import Path
import re
import shutil
import sys

import numpy as np
import shapely as g

from field_base import origin, metres
from footway_check import original
from footway_encounters import encounters
from footway_source import OUTPUT, read_index, polygons
from footway_space import WalkSpace


def rows(file):
    with (OUTPUT/file).open(encoding='utf8') as f:
        return list(csv.DictReader(f))


def segments(g0,centre):
    if g0.is_empty:
        return ''
    if g0.geom_type=='Polygon':
        return ''.join(segments(ring,centre)+'Z' for ring in [g0.exterior,*g0.interiors])
    if g0.geom_type in ('LineString','LinearRing'):
        xy=np.round(g.get_coordinates(g0)-centre,2)
        return 'M'+' '.join(f'{x:g},{y:g}' for x,y in xy)
    if hasattr(g0,'geoms'):
        return ''.join(segments(v,centre) for v in g0.geoms)
    return ''


def build(cache,log,release,closeup=None):
    text=log.read_text(errors='replace')
    sites=re.findall(r'MEDIAN_SITE (\d+) (\d+) ([-.\d]+) ([-.\d]+)',text)
    assert 'MEDIAN_END 25 ' in text and 'PAVEMENT_ERR' not in text and len(sites)==25
    sample=defaultdict(list)
    for k,tick,route,x,y,s in re.findall(r'MEDIAN_AT (\d+) (\d+) (\d+) ([-.\d]+) ([-.\d]+) ([.\d]+)',text):
        sample[int(k)].append((float(x),float(y),int(route)))
    previous=original()
    flagged=rows('MedianReview.csv')
    oldindex=g.STRtree(previous[[int(r['legacy_id']) for r in flagged]])
    space=WalkSpace(cache,False)
    blocks,_=read_index(cache/'blocks.npz')
    buildings=g.STRtree(polygons(blocks))
    paths,source=read_index(cache/'current.npz')
    route_index=g.STRtree(paths)
    reference=rows('Routes.csv')
    geom=[]
    active=rows('CrossingAssignments.csv')
    for v in active:
        x,y,a,b,l,w=map(float,(v[t] for t in ('east','south','dx','dy','length','width')))
        p=np.array([x,y]);u=np.array([a,b])*l*.5
        geom.append(g.LineString([p-u,p+u]).buffer(w*.5,cap_style='flat'))
    crossing=g.STRtree(geom)
    def read(k):
        return json.loads((OUTPUT/(k+'.json')).read_bytes())
    audit=read('Checks')
    towns=read('GameplaySites')
    stats=rows('Districts.csv')
    detail=[]
    street=release/'Street'
    guide=release/'Field'
    guide.mkdir(exist_ok=True,parents=True)
    filenames=['After.png','Before.png','After-Overhead.png','Before-Overhead.png','Crossing.png']
    pairs=encounters(closeup,street,paths,reference,space.street,buildings,segments)
    if pairs:
        assert len(pairs)==25
        filenames.extend(x['photo'] for x in pairs)
    for k,legacy,x,y in sites:
        i=int(k)
        assert len(detail)==i
        item=next(a for a in towns[i]['cases'] if a['legacy']==int(legacy))
        centre=np.array([float(x),float(y)])
        assert np.linalg.norm(item['point']-centre)<.02
        box=g.box(*(centre-[145,85]),*(centre+[145,85]))
        def indices(tree):
            return sorted(map(int,tree.query(box,predicate='intersects')))
        def path(obj):
            if not obj.is_valid:obj=g.buffer(obj,0.)
            return segments(g.simplify(obj.intersection(box),.05),centre)
        controls=indices(oldindex)
        assert legacy in {flagged[j]['legacy_id'] for j in controls}
        original_sites=[(int(flagged[j]['legacy_id']),path(oldindex.geometries[j])) for j in controls]
        routes=[]
        for j in indices(route_index):
            row=reference[j]
            assert int(row['route'])==j and int(row['link_or_way_ids'].split()[0])==source['ids'][j]
            routes.append([j,row['source'],row['link_or_way_ids'],path(paths[j])])
        marks=[(active[j]['register'],path(crossing.geometries[j])) for j in indices(crossing)]
        roads=g.union_all(space.street.geometries[indices(space.street)])
        houses=''.join(path(buildings.geometries[j]) for j in indices(buildings))
        points=[]
        for a,b,route in sample[i]:
            a,b=np.array([a,b])-centre
            if abs(a)<140 and abs(b)<79:
                points.append([round(a,2),round(b,2),route])
        assert towns[i]['name']==stats[i]['district']
        location=(centre/metres+origin)[::-1].round(6).tolist()
        detail.append(dict(**stats[i],road=item['road'],coords=location,legacy=int(legacy),
                           roads=path(roads),houses=houses,previous=original_sites,now=routes,
                           active=marks,samples=points,inside=bool(item['no_sidewalk'])))
        if pairs:
            assert pairs[i]['district']==stats[i]['district']
            detail[-1]['pair']=pairs[i]
        filenames.append(f'District_{i+1:02}.png')
    assert audit['gameplay']['position_log_points']==sum(map(len,sample.values()))
    data=dict(sites=detail,walks=read('Network')['routes'],crossings=len(active),
              before=audit['routes']['candidates_in_districts'],hits=audit['gameplay']['independently_matched'])
    template=Path(__file__).with_suffix('.html').read_text()
    content=template.replace('@@GEOMETRY@@',json.dumps(data,ensure_ascii=False,separators=(',',':')).replace('<','\\u003c'))
    (street/'index.html').write_text(content.replace('@@PRE@@','').replace('@@MAIN@@','../Field/index.html'))
    (guide/'Footways.html').write_text(content.replace('@@PRE@@','Walk_').replace('@@MAIN@@','index.html'))
    for filename in filenames:
        file=street/filename
        assert file.read_bytes()[:8]==b'\x89PNG\r\n\x1a\n' and file.stat().st_size>50000
        shutil.copyfile(file,guide/('Walk_'+filename))
    launch=release/'Launch'
    launch.mkdir(exist_ok=True)
    onfoot=release/'On Foot'
    if pairs:
        onfoot.mkdir(exist_ok=True)
    for item in detail:
        num=int(item['id'])
        name=item['district']
        assert re.fullmatch('[A-Za-z-]+',name) and 1<=num<=25
        file=launch/f'{num:02} {name}.command'
        flag='sajik' if num==13 else f'walk {num}'
        file.write_text('#!/bin/bash\nset -euo pipefail\ncd "$(dirname "$0")/.."\nexec ./Seoul/Field.command '+flag+'\n')
        file.chmod(0o755)
        if pairs:
            foot=onfoot/file.name
            foot.write_text(file.read_text().replace('Field.command '+flag+'\n','Field.command stroll '+str(num)+'\n'))
            foot.chmod(0o755)
    print('Offline walking guide' ,len(detail),'districts',len(filenames),'captures',len(content),'characters')


if __name__=='__main__':
    build(*map(Path,sys.argv[1:]))
