"""Survey the displaced approach between Yangcheon Central Library and Sinwol-ro.

Use the long registered centreline as a separate observation. At each
junction, intersect it with a surveyed arm, keeping all original movements.
Compare the visible painted centre with VWorld and check the offset between
the two opposed bus stops before applying any extension beyond the line.
"""
import argparse
import csv
import json
import math
from pathlib import Path
import struct

import numpy as np
from pilot_fit import alignment,land,placement
from pilot_registration import Lines,accepted
from pilot_records import sha,load
from pilot_rules import METRO,OUTPUT,graph
from pilot_stripes import FILES


def image_position(p):
    # Pixel coordinates relative to the reviewed VWorld tile at zoom 18.
    x,y=p
    lat=math.radians(37.574-y/111320)
    lon=126.977+x/111320/math.cos(math.radians(37.574))
    return np.array([(lon+180)/360*2**26-223429*256,
                     (1-math.asinh(math.tan(lat))/math.pi)/2*2**26-101563*256])


def build(cache,material,atlas,imagery):
    n,e=graph(cache)
    valid,info=accepted(METRO,OUTPUT)
    sources=load(OUTPUT.parent/'Field/Streets.json')['sources']
    revision=sha(OUTPUT/'CurrentLines.csv')
    if (not valid[167897] or info['csv_sha256']!=revision or
            np.load(material)['stamps'].tolist()!=[sources[k]for k in FILES]):
        raise ValueError('Recheck the registered line geometry')
    lines=Lines(material,np.flatnonzero(valid))
    centre=lines.obj==167897
    if sum(centre)<4 or not all(lines.kind[centre]==1):
        raise ValueError('Missing divider')
    points=np.vstack([lines.a[centre],lines.b[centre][-1]])
    a,b=points[0],points[-1]
    u=(b-a)/np.linalg.norm(b-a)
    v=u[::-1]*[-1.,1.]
    residual=np.max(np.abs((points-a)@v))
    if not 104.<np.linalg.norm(a-b)<106. or residual>.09:
        raise ValueError('Wrong library divider')
    stops={}
    with (OUTPUT/'Origins.csv').open(encoding='utf-8-sig') as f:
        for r in csv.DictReader(f):
            if r['id'] in ('bus-114000219','bus-114000220'):
                p=np.array([float(r['x']),float(r['y'])])
                if r['name']!='양천중앙도서관.푸른마을2단지' or not 65<(p-a)@u<97:
                    raise ValueError('Station source changed')
                stops[r['id']]=dict(ars=r['line'],xy=p.tolist(),side_m=round(float((p-a)@v),4))
    if not -10<stops['bus-114000219']['side_m']<-7 or not 7<stops['bus-114000220']['side_m']<10:
        raise ValueError('Divider failed independent bus check')
    # Manually reviewed stripe centres, not a geodetic survey. No tile
    # imagery is distributed. Coordinates in the next tile include +256.
    pixels=[[65,53],[93,100],[114,135],[128,157],[134,166],[157,206],
            [178,238],[188,256],[285,414]]
    A,B=map(image_position,(a,b))
    error=max(abs(x-A[0]-(y-A[1])*(B[0]-A[0])/(B[1]-A[1]))for x,y in pixels)
    if error>3.:
        raise ValueError('Image and mark disagree')
    images={f'18_{y}_{x}.jpg':sha(imagery/f'18_{y}_{x}.jpg')
            for x,y in [(223429,101562),(223429,101563),(223429,101564),(223430,101564),(223430,101565)]}
    selected={}
    before={19801:[-12677.13,6546.53],19800:[-12592.83,6674.01],
            19704:[-12569.9,6712.81],19803:[-12545.31,6754.4]}
    for k,reference in before.items():
        old=n[k]['p']
        arm={19801:19698,19704:19703}.get(k)
        if arm:
            axis=n['p'][arm]-old
            # The intersecting road keeps the original inbound bearing.
            t,s=np.linalg.solve(np.array([axis,-u]).T,a-old)
            after=old+axis*t
            if not 0<t<.16:
                raise ValueError('Approach arm no longer matches')
        else:
            after=a+u*((old-a)@u)
        after=after.astype('<f4').astype(float)
        incident=np.flatnonzero((e['a']==k)|(e['b']==k))
        roads=sorted(set(int(way)for way in e['way'][incident]))
        if (np.linalg.norm(old-reference)>.003 or np.linalg.norm(old-after)>14.2 or
                abs(n['z'][k]-land(old))>.01 or abs(land(after)-land(old))>.5 or
                any(e['flags'][incident]&(2|8|32|64|128)) or
                not np.array_equal(np.floor(after/1000),np.floor(old/1000))):
            raise ValueError('Check the original street at '+str(k))
        selected[k]=dict(node=k,before=old.tolist(),after=after.tolist(),ways=roads,edges=incident.tolist(),
                arm=arm,road='신정로7길',moved_m=round(math.dist(old,after),4),divider=167897,
                extension_m=round(max(0.,float((a-after)@u),float((after-b)@u)),3))
    if len(placement(selected,atlas))!=4:
        raise ValueError('Not all road meshes agree with the lane nodes')
    for vtx in selected.values():
        k=vtx['node']
        for j in vtx['edges']:
            h=int(e[j]['a']+e[j]['b']-k)
            old=n['p'][h]-n['p'][k]
            new=np.array(selected[h]['after']if h in selected else n['p'][h])-vtx['after']
            if np.linalg.norm(new)<30 or np.dot(new,old)<.986*np.linalg.norm(new)*np.linalg.norm(old):
                raise ValueError('Excess angular change at '+str(k))
    blob=alignment(struct.pack('<3i',0x31474c41,0,0),selected,measured=True)
    target=METRO/'PilotMeasured.bin'
    target.write_bytes(blob)
    record=dict(road='신정로7길',origin_tile=[18,223429,101563],images=images,pixels=pixels,
                reference='Seoul marking 11-0000346315 / shape 167897, 2021 geometry, 2026 classification. '
                          'VWorld image dates unknown. Beyond the stripe, inferred extension to the junctions '
                          'and a taper to the next unchanged node. National network lines disagree in plan.',
                register=revision,binary=sha(target),points=points.tolist(),stops=stops,
                fit_error_m=round(float(residual),5),pixel_error=round(float(error),3),updates=list(selected.values()))
    (OUTPUT/'Measured.json').write_text(json.dumps(record,ensure_ascii=False,indent=1)+'\n')
    print(len(selected),'library vertices, stripe residual m',round(float(residual),3),
          'image error px',round(float(error),2))


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for k in ('cache','material','atlas','imagery'):
        parser.add_argument(k,type=Path)
    build(**vars(parser.parse_args()))

