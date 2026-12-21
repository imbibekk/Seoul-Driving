"""Verify the active turns, their district, sidestep room and approach tangents.

Run legacy_crowds.py separately for the archived procedural routes.
"""
from collections import defaultdict
import json
import math

import numpy as np
import shapely as g

from footways import REF, check_paths, record, routes


def check_corners():
    turns=defaultdict(list)
    places=json.loads((REF.parent/'Atlas/Bounds.json').read_bytes())
    assert len(places)==25
    for area,group in zip(places,record('Corners')):
        assert group['name']==area['name']
        poly=g.Polygon(area['ring']).buffer(0)
        occupied=[]
        for turn in group['corners']:
            assert g.contains_xy(poly,*turn['at'])
            assert all(math.dist(at,turn['at'])>44.99 for at in occupied)
            occupied.append(turn['at'])
            turns[turn['id']].append(turn)
    angles=[]
    for i,kind,link,loop,raw in routes():
        if i not in turns:
            continue
        p=np.frombuffer(raw,dtype='<f4').reshape(-1,3).astype(float)
        segments=np.diff(p[:,:2],axis=0)
        dist=np.linalg.norm(segments,axis=1)
        station=np.r_[0.,dist.cumsum()]
        for turn in turns.pop(i):
            a,b=[np.argmin(abs(station-turn[k])) for k in ('enter','leave')]
            assert 0<a and a+5==b<len(dist)
            assert max(abs(station[a]-turn['enter']),abs(station[b]-turn['leave']))<.001
            assert dist[a-1]>5.99 and dist[b]>7.49
            assert min(p[a-1:b+2,2])>.524
            cosine=(segments[a-1]@segments[b])/(dist[a-1]*dist[b])
            assert -.501<cosine<.611
            angles.append(math.degrees(math.acos(cosine)))
    assert len(angles)==900 and not turns
    print(f'{len(angles)} in-district bends, {min(angles):.1f} to {max(angles):.1f} degrees, both approaches clear')


if __name__=='__main__':
    check_paths()
    check_corners()
