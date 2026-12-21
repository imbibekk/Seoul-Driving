"""Offline checks for independently measured, asymmetric junction approaches."""
import csv
import math
import struct
from pilot_records import load,sha


def fit(item):
    a,b=item['line']
    length=math.dist(a,b)
    ux,uy=(b[0]-a[0])/length,(b[1]-a[1])/length
    def frame(xy):
        dx,dy=xy[0]-a[0],xy[1]-a[1]
        return (dx*ux+dy*uy,dy*ux-dx*uy)
    (s,l),(t,r)=sorted(map(frame,item['bar']['geometry']),key=lambda q:q[1])
    (p,y),(q,z)=sorted(map(frame,item['split']['geometry']))
    if (item['bar']['kind']!=4 or item['split']['kind'] not in (6,8)
            or abs(s-t)>.78 or not 5.4<r-l<6.8 or not -1.4<l<.1
            or not 4.45<r<5.85 or not 13.<s<length-8. or not 10.<q-p<length
            or p>1. or not 0<.5*(s+t)-q<6 or abs(z-y)>.55
            or not 2.57<z-l<3.55 or not 2.57<r-z<3.55):
        raise ValueError('Unrecognised 2+1 stop line or white separator')
    lefts=[]
    for side in item['margins']:
        for point in side['geometry']:
            at,d=frame(point)
            if 0<=at<=s and d<l:
                lefts.append(d)
        for point in zip(side['geometry'],side['geometry'][1:]):
            (f,u),(g,v)=map(frame,point)
            if min(f,g)<s<max(f,g):
                d=u+(v-u)*(s-f)/(g-f)
                if d<l:
                    lefts.append(d)
    # The width opposite the observed stop line is less certain. When
    # no measured margin exists, use the mean of the two approach lanes.
    left=sum(lefts)/len(lefts) if lefts else l-.5*(r-l)
    if not 2.6<l-left<4.1:
        raise ValueError('Opposite margin is inconsistent')
    return [round(v,5) for v in (left,l,z,r,.5*(s+t),length)]


def binary(items):
    out=bytearray(struct.pack('<II',0x314b5053,len(items)))
    seen=set()
    for row in items:
        edge,reverse=row['edges']
        if edge==reverse or {edge,reverse} & seen or row['profile']!=fit(row):
            raise ValueError('Invalid turn pocket')
        seen.update([edge,reverse])
        out+=struct.pack('<9iQ6f',edge,reverse,*row['nodes'],*row['mesh'],row['way'],*row['profile'])
    return bytes(out)


def verify(data,inputs):
    name='Content/Metro/PilotPockets.bin'
    if name not in inputs:
        return {}
    payload=load(data/'Pockets.json')
    checked=payload['approaches']
    source=data/'CurrentLines.csv'
    path=data.parents[1]/name
    if (not checked or payload['input']!=sha(source) or
            payload['graph']!=load(data/'Rules.json')['graph_sha256'] or
            payload['sha256']!=inputs[name] or sha(path)!=inputs[name] or
            binary(checked)!=path.read_bytes()):
        raise ValueError('Stale junction pocket survey')
    refs={m['shape']:m for r in checked for m in [r['bar'],r['split'],*r['margins']]}
    with source.open(encoding='utf-8-sig') as f:
        for r in csv.DictReader(f):
            item=refs.pop(int(r['shape']),None)
            if item and (item['id']!=r['id'] or item['kind']!=int(r['kind']) or
                    r['status'] not in ('consistent','length_check')):
                raise ValueError('Changed street marking')
    if refs:
        raise ValueError('Unregistered street marking')
    return {k:r for r in checked for k in r['edges']}
