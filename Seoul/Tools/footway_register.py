"""Recover exact municipal crossing numbers for the ground game pins.

OA-22906 is the district register used to make the original game tiles.
The city-centred and geographic exports carry different coordinate biases.
A robust translation is only a test for agreement, never a paint transform.
"""
import csv
from collections import Counter
import json

import numpy as np
import shapely as g

from field_base import earth, ref, sha


def districts(source,cache,central):
    data=source/'OA-22906.csv'
    assert sha(data)==json.loads((ref/'Atlas/Registers.json').read_bytes())['crosswalks-gu.csv']
    rows=[]
    gaps=[]
    with data.open(encoding='cp949') as f:
        for r in csv.DictReader(f):
            key=r['횡단보도관리번호']
            try:
                coords=earth([float(r['경도']),float(r['위도'])])
            except ValueError:
                gaps.append(key)
                continue
            rows.append((key,r['시군구명'],r['횡단보도종류'],r['보행등유무'],coords.tolist()))
    assert len({r[0] for r in rows})==len(rows)
    deltas=[]
    for key,gu,style,signal,xy in rows:
        if key not in central or signal not in ('Y','N'):
            continue
        kind,marked,target=central[key]
        if (signal=='Y')==marked and np.linalg.norm(xy-target)<15:
            deltas.append(xy-target)
    correction=np.median(deltas,axis=0)
    assert len(deltas)>20000 and np.linalg.norm(correction-[.107,5.409])<.05
    supplement={}
    anchors=[]
    conflict=[]
    for key,gu,style,signal,xy in rows:
        aligned=xy-correction
        tie='district'
        if key in central:
            kind,marked,target=central[key]
            if signal not in ('Y','N') or (signal=='Y')!=marked or np.linalg.norm(aligned-target)>4.5:
                conflict.append(key)
                tie='conflict'
            else:
                aligned=target
                tie='both'
        elif signal in ('Y','N'):
            supplement[key]=(style,signal=='Y',aligned)
        anchors.append([key,gu,xy,signal,tie,aligned.tolist()])
    (cache/'district_points.json').write_text(json.dumps(anchors,separators=(',',':'),ensure_ascii=False))
    status=dict(coordinates=len(rows),invalid=gaps,anchors=dict(Counter(r[4] for r in anchors)),
                offset_m=correction.round(5).tolist(),districts=len({r[1] for r in rows}))
    assert status['districts']==25
    return supplement,status


def identify(cache,pins):
    """The source coordinates and signal flags must agree down to tile precision."""
    rows=json.loads((cache/'district_points.json').read_bytes())
    index=g.STRtree(g.points([r[2] for r in rows]))
    ij,distance=index.query_nearest(g.points([p[2:4] for p in pins]),return_distance=True,
                                    all_matches=True,max_distance=.016)
    assert len(set(ij[0]))==len(set(ij[1]))==len(pins)==len(rows)==len(distance)
    result={}
    for i,j in ij.T:
        tile,pin,x,y,signal=pins[i]
        uid,gu,point,flag,kind,anchor=rows[j]
        assert (flag=='Y')==(signal==2)
        result[tile,pin]=(uid,anchor,kind)
    assert len(result)==len(pins)
    return result
