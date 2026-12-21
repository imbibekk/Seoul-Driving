"""Check the driver's measured positions and build compact offline map traces.

Run after pilot_survey.py --samples. Distances refer to the vehicle centre. The
corridor is the game's width around each mapped centreline. That width may
be estimated. A corridor match says nothing about paint or legally usable lanes.
Use --partial only for troubleshooting. Publication requires all origins.
"""
from __future__ import annotations

import argparse
from collections import Counter
import csv
import json
import math
from pathlib import Path
import struct
import zlib

import numpy as np
import shapely as g

from pilot_client import DATA, Places
from pilot_survey import sha, signature
from pilot_results import rows, save, load

TYPE = np.dtype([('index','<i4'),('edge','<i4'),('xy','<f4',(2,)),('z','<f4'),
                 ('speed','<u2'),('drift','<u2')])
STEP = 4.
SIMPLIFY = .32
UNIT = .1


class Roads:
    def __init__(self):
        meta = load(DATA/'Comparison.json')
        if meta['sha256']!=sha(DATA/'Evidence.csv'):
            raise ValueError('Map export changed')
        n = (DATA.parents[1]/'Content/Metro/PilotTraffic.bin').stat().st_size
        self.x, self.y, self.u, self.v, self.half, self.length = np.zeros((6,n))
        self.next = np.full(n,-1,dtype='i4')
        self.pocket=np.zeros(n,dtype=np.int8)
        self.profiles={}
        if (DATA/'Pockets.json').exists():
            from pilot_pocket_records import verify
            name='Content/Metro/PilotPockets.bin'
            for k,row in verify(DATA,{name:sha(DATA.parents[1]/name)}).items():
                self.pocket[k]=1 if k==row['edges'][0] else -1
                self.profiles[k]=row['profile']
        self.curved={}
        if (DATA/'CurbProfiles.json').exists():
            from pilot_curb_records import verify,axes,cuts
            name='Content/Metro/PilotCurbs.bin'
            for k,row in verify(DATA,{name:sha(DATA.parents[1]/name)}).items():
                if self.pocket[k]:
                    raise ValueError('Overlapping cross sections')
                self.pocket[k]=1 if k==row['edges'][0] else -1
                self.curved[k]=(axes(row)[-1],np.asarray(cuts(row)))
        if (DATA/'LaneSplits.json').exists():
            from pilot_split_records import verify
            for k,row in verify(DATA).items():
                if self.pocket[k]:
                    raise ValueError('Conflicting lane split')
                self.pocket[k]=1 if k==row['edges'][0] else -1
                self.curved[k]=(math.dist(*row['line']),np.asarray(row['curve']))
        self.touched = np.zeros(n,dtype='i8')
        self.way = np.zeros(n,dtype='i8')
        self.covered = np.zeros(n,dtype=bool)
        self.its = self.covered.copy()
        self.planning = self.covered.copy()
        self.peaks = np.zeros(n)
        for r in rows(DATA/'Evidence.csv'):
            k = int(r['edge'])
            x,y = float(r['start_x']),float(r['start_y'])
            u,v = float(r['end_x'])-x,float(r['end_y'])-y
            dist = math.hypot(u,v)
            self.x[k],self.y[k],self.u[k],self.v[k] = x,y,u/dist,v/dist
            self.length[k],self.half[k] = dist,float(r['width_m'])/2
            self.next[k],self.way[k] = int(r['next']),int(r['osm_way'])
            self.covered[k] = True
            self.its[k],self.planning[k] = bool(r['its_link']),bool(r['plan_id'])
        if self.covered.sum()!=meta['edges']:
            raise ValueError('Inconsistent road count')

    def gap(self, xy, links):
        # Distance outside the modelled road, rounded caps at intersections.
        dx = xy[:,0]-self.x[links]
        dy = xy[:,1]-self.y[links]
        u,v = self.u[links],self.v[links]
        h = np.clip(dx*u+dy*v,0.,self.length[links])
        gaps=np.hypot(dx-u*h,dy-v*h)-self.half[links]
        # Reconstruct the width and displacement from the same asymmetric
        # cross section the road surface and pedestrian tests use.
        active=self.pocket[links]
        for k in np.unique(links[active!=0]):
            i=links==k
            sign=self.pocket[k]
            if int(k) in self.curved:
                length,shape=self.curved[int(k)]
                s=h[i] if sign>0 else length-h[i]
                locations=np.linspace(0.,length,len(shape))
                a=np.interp(s,locations,shape[:,0])
                b=np.interp(s,locations,shape[:,2])
                width=.5*(b-a)
                shift=sign*.5*(a+b)
            else:
                left,_,_,right,stop,length=self.profiles[int(k)]
                s=h[i] if sign>0 else length-h[i]
                t=np.clip(s/min(13.,stop-.5),0.,1.)
                gain=t*t*(3.-2.*t)
                width=self.half[k]+gain*(.5*(right-left)-self.half[k])
                shift=sign*gain*.5*(left+right)
            gaps[i]=np.hypot(dx[i]-u[i]*h[i]+v[i]*shift,dy[i]-v[i]*h[i]-u[i]*shift)-width
        return gaps

    def residuals(self, samples):
        edge,xy = samples['edge'],samples['xy']
        if (edge<0).any() or (edge>=len(self.covered)).any() or not self.covered[edge].all():
            raise ValueError('A measurement refers to an edge outside the route export')
        gap = self.gap(xy,edge)
        # The controller labels a sample before the integration step. In
        # bends it can carry the label of the road just entered or just left.
        # Check adjacent links of this trip only, never an unrelated road
        # passing under the car. Include short links between position samples.
        for shift in [0,-1,1,-2,2]:
            i = np.flatnonzero(gap>0)
            if not len(i):
                break
            j = np.clip(i+shift,0,len(edge)-1)
            keep = samples['index'][j]==samples['index'][i]
            i,j = i[keep],j[keep]
            links = edge[j]
            for look in range(3):
                if shift or look:
                    gap[i] = np.minimum(gap[i],self.gap(xy[i],links))
                links = self.next[links]
                keep = (gap[i]>0)&(links>=0)
                i,links = i[keep],links[keep]
                if not len(i):
                    break
        np.add.at(self.touched,edge,1)
        np.maximum.at(self.peaks,edge,gap)
        return np.maximum(gap,0.)


def encode(xy):
    # Relative decimetres. The consumer starts at the independently recorded
    # start point, so there is no shared prefix/suffix or guessed trajectory.
    if len(xy)>2:
        line = g.simplify(g.LineString(xy),SIMPLIFY,preserve_topology=False)
        shape = np.asarray(line.coords)
    else:
        shape = np.asarray(xy,dtype=float)
    delta = np.diff(np.rint((shape-shape[0])/UNIT).astype('i4'),axis=0)
    if len(delta)>65535 or (len(delta) and np.abs(delta).max()>32767):
        raise ValueError('Route exceeds record size')
    return struct.pack('<H',len(delta))+delta.astype('<i2').tobytes()


def read_measurements(directory, inputs):
    info = load(directory/'Run.json')
    if info['inputs']!=inputs or sha(directory/'Attempts.csv')!=info['attempts_sha256']:
        raise ValueError(f'Stale survey in {directory}')
    file = directory/'Vehicle.bin'
    if (not info.get('samples') or sha(file)!=info.get('samples_sha256')
            or file.stat().st_size!=8+TYPE.itemsize*info['samples']):
        raise ValueError(f'Missing or incomplete vehicle trace in {directory}')
    with file.open('rb') as f:
        if f.read(8)!=struct.pack('<II',0x31435053,24):
            raise ValueError('Invalid vehicle sample format')
    return np.memmap(file,dtype=TYPE,mode='r',offset=8),list(rows(directory/'Attempts.csv'))


def measure(directory, inputs, roads, places, metrics, files, partial, deviations):
    data,records = read_measurements(directory,inputs)
    cut = np.r_[0,np.flatnonzero(np.diff(data['index']))+1,len(data)]
    expected = {int(r['index']):r for r in records}
    actual = data['index'][cut[:-1]]
    if len(actual)!=len(set(actual)) or not set(actual)<=set(expected):
        raise ValueError(f'Duplicate or unexpected measurement in {directory}')
    if not partial and set(actual)!=set(expected):
        raise ValueError(f'Missing measurement in {directory}')
    print('Checking',directory.name, len(records),'origins',len(data),'samples',flush=True)
    for k in range(0,len(actual),160):
        end = min(k+160,len(actual))
        block = data[cut[k]:cut[end]]
        if not np.isfinite(block['xy']).all() or not np.isfinite(block['z']).all():
            raise ValueError('Invalid vehicle position')
        residual = roads.residuals(block)
        for j in range(k,end):
            i = int(actual[j])
            if i in metrics or not 0<=i<len(places.items):
                raise ValueError(f'Duplicate or invalid origin {i}')
            source,plan = expected[i],places.starts[i]
            a,b = cut[j]-cut[k],cut[j+1]-cut[k]
            points = block[a:b]
            xy,edge = points['xy'].astype('f8'),points['edge']
            if partial and source['result'] not in ('local','arrived'):
                continue
            active = source['result']=='arrived'
            if (source['id']!=plan['id'] or int(source['path_match'])!=1 or
                    source['path_hash']!=plan['path_hash'] or
                    (not partial and not active and source['result']!='local')):
                raise ValueError(f'Unverified path or incomplete drive {i}')
            if math.dist(xy[0],(float(plan['x']),float(plan['y'])))>.03:
                raise ValueError(f'Incorrect vehicle start {i}')
            if math.dist(xy[-1],(float(source['x']),float(source['y'])))>.03:
                raise ValueError(f'Incorrect vehicle finish {i}')
            ds = np.linalg.norm(np.diff(xy,axis=0),axis=1)
            driven = float(source['driven'])
            if active and (abs((len(xy)-2)-math.floor(driven/STEP))>1 or
                           ds.max(initial=0)>6.25 or not .948*driven<=ds.sum()<=driven+max(.18,driven*.0001)):
                raise ValueError(f'Track discontinuity {i} {ds.max(initial=0)} {len(xy)} {ds.sum()} {driven}')
            r = residual[a:b]
            worst = int(np.argmax(r))
            k0 = int(edge[worst])
            metrics[i] = dict(index=i,id=plan['id'],samples=len(xy),sampled_m=round(float(ds.sum()),3),
                max_step_m=round(float(ds.max(initial=0)),3), max_model_gap_m=round(float(r[worst]),3),
                beyond_05m=int(np.count_nonzero(r>.5)),beyond_1m=int(np.count_nonzero(r>1.)),
                its_samples=int(np.count_nonzero(roads.its[edge])),
                planning_samples=int(np.count_nonzero(roads.planning[edge])),
                worst_edge=k0 if r[worst]>.05 else '',worst_way=int(roads.way[k0]) if r[worst]>.05 else '',
                east=round(float(xy[worst,0]),2) if r[worst]>.05 else '',
                south=round(float(xy[worst,1]),2) if r[worst]>.05 else '')
            for slot in np.flatnonzero(r>.50):
                deviations.append(dict(index=i,id=plan['id'],edge=int(edge[slot]),sample=int(slot),
                    east=round(float(xy[slot,0]),3),south=round(float(xy[slot,1]),3),outside_m=round(float(r[slot]),3)))
            files[i] = encode(xy)


def build(dirs, out, partial):
    if partial and out.resolve()==DATA.resolve():
        raise ValueError('Select a separate --out path for partial checks')
    places,inputs,roads = Places(),signature(),Roads()
    metrics,files,deviations = {},{},[]
    for d in dirs:
        measure(d,inputs,roads,places,metrics,files,partial,deviations)
    if not metrics or (not partial and set(metrics)!=set(range(len(places.items)))):
        raise ValueError('Incomplete position coverage')
    order = sorted(metrics)
    out.mkdir(exist_ok=True,parents=True)
    recs = [metrics[i] for i in order]
    save(out/'Positions.csv',recs)
    save(out/'Deviations.csv',sorted(deviations,key=lambda d:(d['index'],d['sample'])),
         ['index','id','edge','sample','east','south','outside_m'])
    data = bytearray(struct.pack('<II',0x31525053,len(order)))
    for i in order:
        data.extend(struct.pack('<I',i))
        data.extend(files[i])
    (out/'Tracks.z').write_bytes(zlib.compress(data,6))
    summary = dict(count=len(recs),partial=partial,step_m=STEP,simplify_m=SIMPLIFY,unit_m=UNIT,
        sampled_directed_edges=int(np.count_nonzero(roads.touched)),unseen_short_edges=int(np.count_nonzero(roads.covered&~(roads.touched>0))),
        max_step_m=max(r['max_step_m'] for r in recs),max_model_gap_m=max(r['max_model_gap_m'] for r in recs),
        origins_outside_1m=sum(bool(r['beyond_1m']) for r in recs),
        files={key:sha(out/key) for key in ['Positions.csv','Tracks.z','Deviations.csv']},
        starts=sha(DATA/'Starts.csv'),evidence=sha(DATA/'Evidence.csv'),inputs=inputs,
        measurements=[dict(count=load(d/'Run.json')['count'],sha256=load(d/'Run.json')['samples_sha256']) for d in dirs])
    for key in ['samples','beyond_05m','beyond_1m','its_samples','planning_samples']:
        summary[key]=sum(r[key] for r in recs)
    (out/'Positions.json').write_text(json.dumps(summary,indent=2)+'\n')
    print({k:v for k,v in summary.items() if isinstance(v,(int,float))})
    for r in sorted(recs,key=lambda r:r['max_model_gap_m'],reverse=True)[:6]:
        print(r['id'],r['max_model_gap_m'],r['worst_edge'],r['east'],r['south'])


if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('surveys',nargs='+',type=Path)
    p.add_argument('--partial',action='store_true')
    p.add_argument('--out',type=Path,default=DATA)
    args=p.parse_args()
    build(args.surveys,args.out,args.partial)
