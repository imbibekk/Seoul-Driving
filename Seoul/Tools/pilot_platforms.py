"""Join the November 2026 median-stop inventory to mapped OSM platforms.

The measured body is a local boarding section, not the entire platform. Stops
without a reliable platform keep their curb fit. The length of a long platform
is capped at the modeled boarding section and its shelter furniture is estimated.
"""
import argparse
import csv
import json
import math
from pathlib import Path
import struct
from collections import Counter

import numpy as np
import openpyxl
import shapely as g

from field_base import earth, read, ref
from pilot_rules import METRO, OUTPUT, digest


def section(shape, pin):
    """Return a local straight segment. Reject curved, short or remote fits."""
    if shape.is_ring:
        polygon = g.Polygon(shape)
        if not polygon.is_valid or polygon.area < 23:
            return
        # The GEOS rotating-calipers implementation may test a zero-length
        # side of the convex hull. Only retain finite, nondegenerate boxes.
        with np.errstate(invalid='ignore'):
            box = g.oriented_envelope(polygon)
        if box.geom_type!='Polygon' or not np.isfinite(box.bounds).all() or box.area<=0.:
            return
        ring = np.asarray(box.exterior.coords)
        chords = np.diff(ring,axis=0)
        axis = chords[np.argmax(np.linalg.norm(chords,axis=1))]
        axis = axis/np.linalg.norm(axis)
        centre = np.array(pin.coords[0])
        u = (np.asarray(polygon.exterior.coords)-centre)@axis
        extent = min(8.5,(u.max()-u.min())*.44)
        if extent < 4.5:
            return
        base = centre+axis*np.clip(0.,u.min()+extent,u.max()-extent)
        # Cut across both curb edges at the stop and on either side, then
        # estimate the usable platform width near the actual boarding point.
        normal = np.array([-axis[1],axis[0]])
        samples, widths = [], []
        for offset in [-.85*extent,0,.85*extent]:
            p = base+axis*offset
            cut = g.LineString((p-11.*normal,p+11.*normal)).intersection(polygon)
            if cut.geom_type!='LineString' or not 1.8<=cut.length<=5.5:
                return
            samples.append(np.asarray(cut.interpolate(.5,normalized=True).coords[0]))
            widths.append(cut.length)
        core = samples[1]
        line = samples[2]-samples[0]
        if np.linalg.norm((samples[2]+samples[0])*.5-core)>.65:
            return
        width = min(widths)
        if width < 2.2 or width>4.6 or max(widths)-width>1.1:
            return
        mode = 'mapped_polygon'
    else:
        extent = min(8.5,shape.length*.49)
        if extent<4.5:
            return
        middle = np.clip(shape.project(pin),extent,shape.length-extent)
        start,end = (np.asarray(shape.interpolate(middle+t).coords[0]) for t in (-extent,extent))
        line = end-start
        core = (start+end)*.5
        if np.linalg.norm(line)<1.96*extent:
            return
        # The open way supplies alignment, not surveyed platform edges.
        width, mode = 3.06, 'mapped_axis_estimated_width'
    offset = pin.distance(g.Point(core))
    if offset>6. or np.linalg.norm(line)<5.:
        return
    direction = line/np.linalg.norm(line)
    return mode,core,direction,float(extent),float(width/2),offset


def build(cache, scratch):
    workbook = cache/'OA-21288-42.xlsx'
    f = openpyxl.load_workbook(workbook,data_only=True,read_only=True)
    rows = list(f.active.iter_rows(min_row=2,values_only=True))
    f.close()
    stats = {r[0]:r for r in read(ref/'Streets/Boardings.json')['stops'] if r[-2]==r[-1]=='중앙차로'}
    stations = {int(n): (str(ars).zfill(5),name,xy)
                for (n,ars,name,*_),xy in zip(rows,earth([[q[3],q[4]] for q in rows]))}
    assert len(rows)==len(stations) and set(stats)<=stations.keys()
    data = json.loads((cache/'osm-platform-ways.json').read_bytes())
    shapes = [g.LineString(r[2]) for r in data]
    idx = g.STRtree(shapes)
    taken = Counter()
    fits = {}
    for node,(ars,name,xy) in stations.items():
        if node not in stats:
            continue
        r = stats[node]
        assert r[1]==ars and math.dist(xy,r[6])<.03
        pin = g.Point(xy)
        proposals = []
        for k in idx.query(pin,predicate='dwithin',distance=5.):
            way,t,_ = data[k]
            if t.get('bus')!='yes' and t.get('highway')!='platform':
                continue
            if t.get('ref','').isdigit() and t['ref'].zfill(5)!=ars:
                continue
            fit = section(shapes[k],pin)
            if fit is None:
                continue
            proposals.append((fit[-1],way,fit))
        proposals.sort(key=lambda x:x[0])
        if not proposals or (len(proposals)>1 and proposals[1][0]-proposals[0][0]<2):
            continue
        d,way,fit = proposals[0]
        taken[way]+=1
        fits[node]=way,fit
    file_curbs=OUTPUT/'CurbProfiles.json'
    if file_curbs.exists():
        from pilot_curb_records import platform
        for segment in json.loads(file_curbs.read_bytes())['profiles']:
            if segment['model']!='median_stop':continue
            model=platform(segment)
            node=100000390
            if node not in stats or node in fits or stations[node][0]!='01015':
                raise ValueError('Unexpected boarding section')
            pin=segment['stops']['bus-100000390']
            if np.linalg.norm(stations[node][2]-pin)>.01:
                raise ValueError('Official bus pin changed')
            fits[node]=segment['way'],('paired_median_paint',model['centre'],model['axis'],
                                         model['half'],model['radius'],model['offset'])
            taken[segment['way']]+=1
    packed = bytearray()
    out = []
    counts=Counter()
    for node,(ars,name,pin) in sorted(stations.items()):
        mode,way,gap,geometry = 'no_matched_stop','', '', ['']*6
        if node in stats:
            mode='curb_estimate'
        if node in fits and taken[fits[node][0]]==1:
            way,(mode,p,u,h,w,gap) = fits[node]
            packed.extend(struct.pack('<i6f',node,*p,*u,h,w))
            geometry = [round(float(x),5) for x in (*p,*u,2*h,2*w)]
            gap=round(gap,3)
            if mode=='paired_median_paint':way=''
        counts[mode]+=1
        out.append([node,ars,name,round(pin[0],3),round(pin[1],3),mode,way,gap,*geometry])
    file = (cache if scratch else METRO)/'PilotPlatforms.bin'
    file.write_bytes(struct.pack('<II',0x31544c50,len(packed)//28)+packed)
    folder = cache if scratch else OUTPUT
    with (folder/'Platforms.csv').open('w',newline='',encoding='utf-8-sig') as f:
        writer=csv.writer(f,lineterminator='\n')
        writer.writerow(['node','ars','name','east','south','placement','osm_way','offset_m','centre_e','centre_s','axis_e','axis_s','modeled_length_m','modeled_width_m'])
        writer.writerows(out)
    meta=dict(inventory='Seoul OA-21288 / 2026-11-02',inventory_sha256=digest(workbook),
              shapes_sha256=digest(cache/'osm-platform-ways.json'),inventory_nodes=len(rows),matched_node_ars=len(stats),
              model=counts,sha256=digest(file))
    (folder/'Platforms.json').write_text(json.dumps(meta,indent=1)+'\n')
    print(counts)


if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('cache',type=Path)
    p.add_argument('--scratch',action='store_true')
    args=p.parse_args()
    build(args.cache,args.scratch)
