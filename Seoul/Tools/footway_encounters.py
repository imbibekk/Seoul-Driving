"""Record paired pedestrians at a verified corner in each district.

Called by footway_guide.py. Coordinates and measurement times come from the
game. Keep the replay independent from the old-divider comparison camera.
"""
from collections import defaultdict
import csv
import json
from pathlib import Path
import re
import shutil
import struct

import numpy as np
import shapely as g

from field_base import origin, metres, sha, district
from footway_source import OUTPUT, TILES


def encounters(log, street, paths, reference, traffic, buildings, render):
    proof=street/'Passing.json'
    dig=sha(TILES/'Routes.bin')
    if log is None:
        if not proof.is_file():
            return []
        data=json.loads(proof.read_bytes())
        if data['network']!=dig:
            return []
        for scene in data['sites']:
            assert sha(street/scene['photo'])==scene['image_sha256']
        return data['sites']

    source=log.read_text(errors='replace')
    assert not re.search(r'CROWD_FAIL|CITY_DATA_ERROR|CITY_TILE_BAD|SHOE_MATERIAL_MISSING|Fatal error:',source,re.I)
    assert 'CROWD_NET {routes} {vertices}'.format(**json.loads((OUTPUT/'Network.json').read_bytes())) in source
    directory=Path(re.search(r'CROWD_OK 25 (/.+)',source).group(1).strip())
    series=defaultdict(list)
    for gu,tick,x1,y1,x2,y2 in re.findall(r'CROWD_XY (\d+) (\d+) ([-.\d]+) ([-.\d]+) ([-.\d]+) ([-.\d]+)',source):
        series[int(gu)].append([int(tick),float(x1),float(y1),float(x2),float(y2)])
    assert set(series)==set(range(25))
    chosen=re.findall(r'CROWD_PASS (\d+) (\d+) (\d+) ([.\d-]+) ([.\d-]+) ([.\d]+) ([.\d]+) ([.\d]+)',source)
    assert len(chosen)==25
    corners=json.loads((OUTPUT/'Corners.json').read_bytes())
    contacts=set(map(int,re.findall(r'CONTACT_TEST (\d+) ',source)))
    if contacts:
        assert len(contacts)==25 and source.count('SHOE_VIEW ')==100
    result=[]
    table=[]
    for i,(gu,choice,code,forward,reverse,separation,step,error) in enumerate(chosen):
        key=int(code)
        assert int(gu)==i and float(forward)>=4.6 and float(reverse)<=-3.3
        assert .73<=float(separation)<=1.6 and float(step)<=.113 and float(error)<=.00001
        turn=corners[i]['corners'][int(choice)]
        place=corners[i]['name']
        row=reference[key]
        assert key==turn['id'] and row['source']==turn['source']
        assert list(map(int,row['link_or_way_ids'].split()))==turn['link']
        centre=np.array(turn['at'])
        assert district(centre.reshape(1,2))[0]==i
        saved=series[i]
        assert [r[0] for r in saved]==[1,*range(4,217,4)]
        coords=np.array([r[1:] for r in saved]).reshape(-1,2)
        points=g.points(coords)
        assert g.distance(points,paths[key]).max()<.884
        _,clearance=traffic.query_nearest(points,all_matches=False,return_distance=True)
        assert len(clearance)==len(points) and clearance.min()>.25
        gap=np.linalg.norm(coords[::2]-coords[1::2],axis=1)
        # The minimum logged by Unreal uses all 216 ticks. This sample stores
        # every fourth tick plus the initial positions, rounded to millimetres.
        assert float(separation)-.002<=gap.min()<=float(separation)+.23
        for tick,x1,y1,x2,y2 in saved:
            table.append([i+1,place,key,tick,x1,y1,x2,y2])
        xy=(coords-centre).round(3)
        half=max(7.,float(np.ceil(np.max(np.abs(xy[:,1]))+1.2)),float(np.ceil((np.max(np.abs(xy[:,0]))+1.2)*9/16)))
        limit=np.array([half*16/9,half])
        view=g.box(*(centre-limit),*(centre+limit))
        def shapes(tree):
            ids=sorted(tree.query(view,predicate='intersects').tolist())
            cut=g.union_all(tree.geometries[ids]).intersection(view)
            return render(g.simplify(cut,.015),centre)
        photo=f'Pass_{i+1:02}.png'
        original=directory/f'Pass_{i:02}.png'
        with original.open('rb') as f:
            header=f.read(24)
        assert header[:8]==b'\x89PNG\r\n\x1a\n' and struct.unpack_from('>II',header,16)==(1440,810)
        shutil.copyfile(original,street/photo)
        result.append(dict(route=key,source=row['source'],links=turn['link'],district=place,
                           coords=(centre/metres+origin)[::-1].round(6).tolist(),
                           photo=photo,image_sha256=sha(street/photo),half=half,
                           roads=shapes(traffic),houses=shapes(buildings),
                           line=render(paths[key].intersection(view),centre),
                           positions=[[r[0],*a] for r,a in zip(saved,xy.reshape(-1,4).tolist())],
                           min_separation_m=float(separation),closest_road_m=round(float(clearance.min()),3)))
    with (street/'Passing.csv').open('w',encoding='utf-8-sig',newline='') as f:
        writer=csv.writer(f,lineterminator='\n')
        writer.writerow(['district_id','district','route','tick_24hz','a_east_m','a_south_m','b_east_m','b_south_m'])
        writer.writerows(table)
    proof.write_text(json.dumps(dict(network=dig,sites=result),ensure_ascii=False,indent=1)+'\n')
    print(len(result),'district encounters,',len(table)*2,'logged positions,',len(contacts),'contact checks')
    return result
