"""Check the actual Z coordinate of samples along each Unreal drive.

Compare to the modeled surface of the indicated ramp or approach. Include only
immediately adjacent edges in the same directed trip near a seam. Never search
for the nearest unrelated road at a crossing. These are game consistency checks,
not survey elevations or measured physical clearance.
"""
import argparse
from collections import Counter
import json
import struct
from pathlib import Path

import numpy as np
from pilot_bank import shelf

from connection_build import land as ground
from pilot_client import DATA, Places
from pilot_positions import read_measurements
from pilot_records import WHEEL_DATUM_M
from pilot_results import rows, save, load
from pilot_rules import graph, METRO
from pilot_survey import signature, sha


# South abutment of Hangang Bridge. A 50 m DEM spans the highway,
# water and crest. Model the lower embankment inside the river corridor.
# The terrace stops at the approach, before the first surface connection.
def land(xy):
    return shelf(xy,ground(xy))


class Profiles:
    def __init__(self,cache):
        if sha(cache/'graph.bin')!=load(DATA/'Rules.json')['graph_sha256']:
            raise ValueError('Wrong graph for the simulated build')
        nodes,e=graph(cache)
        a,b=e['a'],e['b']
        self.x=nodes['p'][a]
        self.v=nodes['p'][b]-self.x
        self.length=np.linalg.norm(self.v,axis=1)
        self.norm=self.v/np.maximum(.0001,self.length**2)[:,None]
        self.z=nodes['z'][a]
        self.h=nodes['z'][b]-self.z
        self.flags=e['flags']
        self.w=e['width']*.5
        self.way=e['way']
        self.landings=np.zeros(len(e),dtype=bool)
        for way,a0,b0 in [(59054157,[4000.,8960.25],[3922.67,8700.54]),
                          (59054163,[3905.76,8705.71],[3995.04,9000.]),
                          (59054167,[3898.53,8622.38],[3807.76,8331.36]),
                          (660731154,[3729.63,8116.31],[3892.96,8661.90]),
                          (59054160,[4197.94,9616.58],[4089.71,9258.77]),
                          (59054159,[4094.89,9324.76],[4183.10,9622.56]),
                          (522332649,[11341.96,9519.37],[11108.27,9610.19]),
                          (522332649,[11108.27,9610.19],[11341.96,9519.37])]:
            hits=(self.way==way)&(self.length>245.)&((self.flags&66)==2)
            for k in np.flatnonzero(hits):
                if np.linalg.norm(self.x[k]-a0)<.1 and np.linalg.norm(self.x[k]+self.v[k]-b0)<.1:
                    self.landings[k]=True
        if self.landings.sum()!=8:
            raise ValueError('Long road approach endpoints changed')
        # Some approach links have a shared through lane before the descent.
        # Use the staged profile at each fractional station, not a chord
        # between a 200 m approach link's endpoints.
        self.has_grade=np.zeros(len(e),bool)
        table=[]
        for name in ('PilotGrades.bin','PilotBanks.bin'):
            grades=(METRO/name).read_bytes()
            magic,n,m,count=struct.unpack_from('<4I',grades)
            if magic!=0x31525750 or n>len(nodes) or m>len(e):
                raise ValueError('Wrong passage profile')
            pos=16
            for _ in range(count):
                edge,u,v,w,start,end,width,lanes,points=struct.unpack_from('<iiiQfffii',grades,pos)
                pos+=40
                if (edge<0 or edge>=m or self.has_grade[edge] or
                        u!=a[edge] or v!=b[edge] or w!=e[edge]['way'] or
                        abs(start-nodes[u]['z'])>.004 or abs(end-nodes[v]['z'])>.004):
                    raise ValueError('Approach does not agree with the current graph')
                self.has_grade[edge]=True
                table.append((edge*2,start))
                for j in range(points):
                    t,h=struct.unpack_from('<ff',grades,pos)
                    table.append((edge*2+t,h))
                    pos+=8
                table.append((edge*2+1,end))
            if pos!=len(grades):
                raise ValueError('Unexpected trailing passage profile data')
        # Both packets keep old edge IDs. Their relative order is independent.
        self.at,self.heights=np.array(sorted(table)).T
        if not np.all(np.diff(self.at)>0.):
            raise ValueError('Invalid passage profile data')
        self.lift=nodes['z']-land(nodes['p'])
        self.head=np.maximum(0.,self.lift[a])
        self.tail=np.maximum(0.,self.lift[b])
        tied=np.abs(self.lift)<.035
        self.start,self.end=tied[a],tied[b]
        self.dest=np.full(len(a),-2,dtype='<i4')
        for r in rows(DATA/'Evidence.csv'):
            self.dest[int(r['edge'])]=int(r['next'])

    def predict(self,k,xy,terrain):
        # Linear decks, smoothed ends at ground ties, and separate tunnel
        # profiles. Terrain roads follow the underlying 50 m height grid.
        t=np.clip(np.sum(self.norm[k]*(xy-self.x[k]),axis=1),0.,1.)
        raw=self.z[k]+self.h[k]*t
        mask=self.has_grade[k]
        if np.any(mask):
            raw[mask]=np.interp(k[mask]*2+t[mask],self.at,self.heights)
        length=self.length[k]
        span=np.maximum(.05,np.minimum(23.,length*.96))
        def blend(t):
            x=np.minimum(1.,t*length/span)
            return x*x*(3.-2.*x)
        factor=np.where(self.start[k],blend(t),1.)*np.where(self.end[k],blend(1.-t),1.)
        deck=terrain+np.maximum(0.,raw-terrain)*factor
        long=np.flatnonzero(self.landings[k])
        if len(long):
            def tie(t):
                x=np.clip(t*length[long]/115.,0.,1.)
                return 1.-x*x*(3.-2.*x)
            deck[long]=terrain[long]+self.head[k[long]]*tie(t[long])+self.tail[k[long]]*tie(1.-t[long])
        z=np.where(self.flags[k]&64,raw,np.where(self.flags[k]&2,deck,terrain))
        return z,t

    def deviations(self,block):
        k=block['edge']
        if (k<0).any() or (k>=len(self.dest)).any() or (self.dest[k]==-2).any():
            raise ValueError('Unregistered segment in height check')
        xy=block['xy'].astype('f8')
        terrain=land(xy)
        # The same wheel datum used in MetroDriver::surface.
        level=block['z'].astype('f8')-WHEEL_DATUM_M
        # Calculate profiles only when the vehicle or the indexed segment
        # is on a different level from the continuous ground surface.
        delta=level-terrain
        special=np.flatnonzero(self.flags[k]&(2|32|64))
        if len(special):
            expected,_=self.predict(k[special],xy[special],terrain[special])
            delta[special]=level[special]-expected
        for shift in (0,-1,1,-2,2):
            choose=np.flatnonzero(np.abs(delta)>.45)
            if not len(choose):
                break
            near=np.clip(choose+shift,0,len(block)-1)
            same=block['index'][near]==block['index'][choose]
            adjacent=k[near] if shift else self.dest[k[choose]]
            possible,t=self.predict(adjacent,xy[choose],terrain[choose])
            difference=level[choose]-possible
            dist=np.linalg.norm(xy[choose]-self.x[adjacent]-t[:,None]*self.v[adjacent],axis=1)
            improve=same&(adjacent>=0)&(dist<self.w[adjacent]+1.)&(np.abs(difference)<np.abs(delta[choose]))
            delta[choose[improve]]=difference[improve]
        return delta

def inspect(cache,dirs,out,partial):
    inputs=signature()
    model=Profiles(cache)
    places=Places()
    entries={}
    details=[]
    counts=Counter()
    measurements=[]
    for folder in dirs:
        data,rows_in=read_measurements(folder,inputs)
        record=load(folder/'Run.json')
        measurements.append(dict(count=record['count'],sha256=record['samples_sha256']))
        expected={int(r['index']):r for r in rows_in}
        cut=np.r_[0,np.flatnonzero(np.diff(data['index']))+1,len(data)]
        actual=data['index'][cut[:-1]]
        if not partial and set(expected)!=set(actual):
            raise ValueError('Missing traces')
        for j in range(0,len(actual),120):
            finish=min(j+120,len(actual))
            block=data[cut[j]:cut[finish]]
            deviations=model.deviations(block)
            if not np.isfinite(deviations).all():
                raise ValueError('Nonfinite wheel measurement')
            for pos in range(j,finish):
                index=int(actual[pos])
                if index in entries or expected[index]['id']!=places.items[index]['id']:
                    raise ValueError('Wrong drive or duplicate measurements')
                name=places.items[index]['id']
                a,b=cut[pos]-cut[j],cut[pos+1]-cut[j]
                d=block[a:b]
                delta=deviations[a:b]
                flags=model.flags[d['edge']]
                worst=int(np.argmax(np.abs(delta)))
                code=int(d['edge'][worst])
                label=int(model.way[code])
                summary=dict(index=index,id=name,samples=len(d),deck_samples=int(np.count_nonzero(flags&2)),
                             graded_samples=int(np.count_nonzero(flags&64)),covered_samples=int(np.count_nonzero(flags&32)),
                             miss_1m=int(np.sum(np.abs(delta)>1.)),miss_2m=int(np.sum(np.abs(delta)>2.)),
                             peak_m=round(abs(float(delta[worst])),4),edge=code,osm_way=label,
                             east=round(float(d['xy'][worst,0]),3),south=round(float(d['xy'][worst,1]),3))
                entries[index]=summary
                if summary['miss_1m']:
                    counts[label]+=1
                    for i in np.flatnonzero(np.abs(delta)>1.):
                        k=int(d['edge'][i])
                        details.append(dict(index=index,id=name,sample=int(i),edge=k,osm_way=int(model.way[k]),
                                east=round(float(d['xy'][i,0]),3),south=round(float(d['xy'][i,1]),3),
                                observed_z_m=round(float(d['z'][i])-WHEEL_DATUM_M,3),observed_minus_model_m=round(float(delta[i]),3)))
        print('Checked profile',folder.name,len(data),'samples',flush=True)
    if not partial and set(entries)!=set(range(len(places.items))):
        raise ValueError('Incomplete height check')
    summary=dict(count=len(entries),partial=partial,max_vertical_m=max(s['peak_m'] for s in entries.values()),
                 origins_over_1m=sum(bool(r['miss_1m']) for r in entries.values()),
                 origins_over_2m=sum(bool(r['miss_2m']) for r in entries.values()))
    for key in ('samples','deck_samples','graded_samples','covered_samples','miss_1m','miss_2m'):
        summary[key]=sum(r[key] for r in entries.values())
    out.mkdir(exist_ok=True,parents=True)
    save(out/'Levels.csv',[entries[i] for i in sorted(entries)])
    save(out/'LevelExceptions.csv',details,['index','id','sample','edge','osm_way','east','south','observed_z_m','observed_minus_model_m'])
    meta=dict(**summary,measurements=measurements,inputs=inputs,graph=sha(cache/'graph.bin'),
              evidence=sha(DATA/'Evidence.csv'),starts=sha(DATA/'Starts.csv'),
              files={name:sha(out/name) for name in ('Levels.csv','LevelExceptions.csv')})
    (out/'Levels.json').write_text(json.dumps(meta,indent=2)+'\n')
    print(summary,counts.most_common(8))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('cache',type=Path)
    p.add_argument('surveys',nargs='+',type=Path)
    p.add_argument('--out',type=Path,default=DATA)
    p.add_argument('--partial',action='store_true')
    args=p.parse_args()
    inspect(args.cache,args.surveys,args.out,args.partial)

