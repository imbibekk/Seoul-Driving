"""Audit driven road sides against paired Seoul centreline and kerb-side markings."""
from __future__ import annotations
import argparse
from collections import Counter
import csv
import json
import math
from pathlib import Path

import numpy as np
import shapely as g
from pilot_records import sha

FILES=('OA-15537-11.xlsx','OA-15537-9.zip')


def extract(folder, target):
    from field_streets import observedLines
    from field_base import project
    raw, records=observedLines(*(folder/key for key in FILES))
    sizes=np.array([len(r[-1]) for r in records],dtype='<i4')
    xy=project(np.concatenate([x[-1] for x in records]))
    lines=np.array([row[:3]for row in records],dtype='<i4')
    if (len(np.unique(lines[:,2]))!=len(records) or not np.isfinite(xy).all() or
            (sizes<2).any() or (np.abs(xy)>50000).any()):
        raise ValueError('Invalid road marking data')
    stamps=np.array([sha(folder/key)for key in FILES])
    np.savez(target,sizes=sizes,lines=lines,xy=xy,raw=raw,stamps=stamps)
    print(len(lines),'matching polylines',len(xy),'points',flush=True)

def unit_dot(a,b):
    return a[:,0]*b[:,0]+a[:,1]*b[:,1]


class Stripes:
    """Straight pieces of the recorded polylines, retaining shape and facility IDs."""
    def __init__(self,index,verified):
        h=np.load(index)
        rows, sizes, xy = h['lines'],h['sizes'],h['xy']
        mask=np.isin(rows[:,2],verified)&np.isin(rows[:,0],[1,7,9,10])
        use=np.repeat(mask,sizes)
        use[np.cumsum(sizes)-1]=False
        seg=np.flatnonzero(use)
        ids=np.repeat(np.arange(len(rows)),sizes)[seg]
        a=xy[seg]
        b=xy[seg+1]
        delta=b-a
        length=np.linalg.norm(delta,axis=1)
        keep=length>.01
        self.obj=rows[ids[keep],2]
        self.kind=rows[ids[keep],0]
        self.a=a[keep]
        self.b=b[keep]
        self.u=delta[keep]/length[keep,None]
        self.index=g.STRtree(g.linestrings(np.stack([self.a,self.b],axis=1)))

    def sample(self,xy,u,half):
        # Intersect actual survey pieces with a 2-D cross section. Never
        # extend the paint beyond its endpoints or across gaps in the layer.
        size=len(xy)
        v=u[:,::-1]*[-1.,1.]
        r=np.minimum(20.,2.*half+1.5)
        dv=v*r[:,None]
        i,j=self.index.query(g.linestrings(np.stack((xy-dv,xy+dv),axis=1)))
        same=abs(unit_dot(self.u[j],u[i]))>=math.cos(math.radians(11.))
        i,j=i[same],j[same]
        a,b=self.a[j]-xy[i],self.b[j]-xy[i]
        s0,s1=unit_dot(a,u[i]),unit_dot(b,u[i])
        crosses=((s0<=0)&(s1>0))|((s1<=0)&(s0>0))
        x=np.flatnonzero(crosses)
        fraction=s0[x]/(s0[x]-s1[x])
        i,j=i[x],j[x]
        d=unit_dot(a[x]+fraction[:,None]*(b[x]-a[x]),v[i])
        oid=self.obj[j]
        kinds=self.kind[j]
        centre=(kinds==1)&(abs(d)<=np.minimum(5.,half[i]*.84))
        def nearest(good,cost):
            candidates=np.flatnonzero(good)
            candidates=candidates[np.lexsort((oid[candidates],cost[candidates],i[candidates]))]
            keep=candidates[np.unique(i[candidates],return_index=True)[1]]
            model=np.full(size,np.nan,dtype='f8')
            key=np.full(size,-1,dtype='<i4')
            model[i[keep]]=d[keep]
            key[i[keep]]=oid[keep]
            return model,key
        c,mid=nearest(centre,abs(d))
        # Reject overlapping dividers. Some parallel slip roads have their
        # own centreline within the width of the main road.
        ambiguous=centre&(abs(d-c[i])>.48)
        c[i[ambiguous]]=np.nan
        mid[i[ambiguous]]=-1
        side=d-c[i]
        edge=(kinds!=1)&(abs(side)>=2.22)&(abs(side)<=np.minimum(18.,half[i]*1.65+1.))
        l,left=nearest(edge&(side<0),-side)
        h,right=nearest(edge&(side>0),side)
        return c,mid,l,left,h,right

def profiles(cache, lines, d, out, target=1.5, city=False):
    from pilot_rules import graph
    from pilot_records import rows
    n,e=graph(cache)
    # Use the full, unclipped geometry of the directed link from the graph.
    roads=np.array(sorted({int(r['edge']) for r in rows(d/'Evidence.csv')}),dtype=np.int32)
    if city:
        roads=np.flatnonzero((e['a']<e['b'])&(e['lanes']>=2))
    eligible=roads[(e[roads]['flags']&(2|8|32|64|128))==0]
    k=e[eligible]
    a=n['p'][k['a']]
    b=n['p'][k['b']]
    lengths=np.linalg.norm(b-a,axis=1)
    if np.min(lengths)<.01:
        raise ValueError('Unusable road length')
    u=(b-a)/lengths[:,None]
    count=np.ceil(lengths/target).astype('i4')
    stride=lengths/count
    print('Sections',len(eligible),'ground two-way edges',count.sum(),'probes',flush=True)
    start=np.cumsum(count)-count
    edges=np.repeat(np.arange(len(k)),count)
    ref=np.zeros(len(e),dtype=[('first','i4'),('count','i4'),('step','f4'),
                    ('start','f4',(2,)),('direction','f4',(2,)),('width','f4'),('length','f4')])
    for key,array in zip(ref.dtype.names,(start,count,stride,a,u,k['width'],lengths),strict=True):
        ref[key][eligible]=array
    sections=np.empty(len(edges),dtype=[('centre','f4'),('mid','i4'),('left','f4'),('l_id','i4'),('right','f4'),('r_id','i4')])
    for part in range(0,len(edges),75000):
        group=slice(part,part+75000)
        ij=edges[group]
        along=(np.arange(part,part+len(ij))-start[ij]+.5)*stride[ij]
        pts=a[ij]+along[:,None]*u[ij]
        result=lines.sample(pts,u[ij],k['width'][ij]*.5)
        for key,array in zip(sections.dtype.names,result,strict=True):
            sections[key][group]=array
    sets=(sections['mid']>=0)&(sections['r_id']>=0)&(sections['l_id']>=0)
    print('Sections with a centre',np.sum(sections['mid']>=0),'right side',np.sum(sections['r_id']>=0),
          'triple',sets.sum(),len(np.unique(edges[sets])),flush=True)
    np.savez(out,ref=ref,sections=sections,city=city,evidence=sha(d/'Evidence.csv'),graph=sha(cache/'graph.bin'),
             register=sha(d/'CurrentLines.csv'))


def locate(data,ref,sections):
    k=data['edge']
    start=ref['start'][k]
    u=ref['direction'][k]
    delta=data['xy']-start
    at=unit_dot(delta,u)
    # Project to the nearest cell whose longitudinal extent contains the
    # measured vehicle position. Cell centres are never over 75 cm away.
    eligible=(at>=0)&(at<ref['length'][k])&(ref['count'][k]>0)
    slot=np.flatnonzero(eligible)
    q=k[slot]
    local=np.minimum(ref['count'][q]-1,(at[slot]/ref['step'][q]).astype('i4'))
    index=ref['first'][q]+local
    usable=sections['mid'][index]>=0
    i=slot[usable]
    j=index[usable]
    side=unit_dot(delta[i],u[i,::-1]*[-1.,1.])
    sep=side-sections['centre'][j]
    right=sections['right'][j]-side
    inside=(at[i]>=2.5)&(at[i]<=ref['length'][k[i]]-2.5)
    both=(sections['l_id'][j]>=0)&(sections['r_id'][j]>=0)
    return i,j,sep,right,inside,both


def measurements(cache,profile,dirs,out,partial=False,national=None):
    """Join the full car trajectory with the matched at-grade cross sections."""
    from pilot_positions import read_measurements,signature
    from pilot_client import DATA
    from pilot_records import load,rows
    from pilot_results import save
    pos=load(out/'Positions.json')
    specs=[load(folder/'Run.json')for folder in dirs]
    expected=[dict(count=row['count'],sha256=row['samples_sha256'])for row in specs]
    refdata=np.load(profile)
    inputs=signature()
    if (refdata['city'] or refdata['evidence']!=sha(DATA/'Evidence.csv') or
        refdata['graph']!=sha(cache/'graph.bin') or refdata['register']!=sha(DATA/'CurrentLines.csv') or
        pos['evidence']!=str(refdata['evidence']) or pos['starts']!=sha(DATA/'Starts.csv') or
        pos['measurements']!=expected or pos['inputs']!=inputs or bool(pos['partial'])!=partial):
        raise ValueError('Use the same network, sources and position records')
    route=list(rows(DATA/'Starts.csv'))
    ref,sections=refdata['ref'],refdata['sections']
    names=('samples','divider','paired','interior','left','right')
    counts=np.zeros((len(route),len(names)),dtype='<i8')
    direction=None
    if national:
        from pilot_direction_checks import DirectionSurvey
        direction=DirectionSurvey(DATA,cache,ref,sections,national,len(route))
    observed=set()
    exceptions=[]
    for directory in dirs:
        data,records=read_measurements(directory,inputs)
        unique=set(map(int,np.unique(data['index'])))
        if (not unique or min(unique)<0 or max(unique)>=len(route) or
                unique&observed or unique!={int(r['index'])for r in records}):
            raise ValueError('Missing or duplicate origins in position stream')
        observed.update(unique)
        last=0
        for first in range(0,len(data),400000):
            block=data[first:first+400000]
            seen=block['index']
            posi,slot,sep,border,inside,both=locate(block,ref,sections)
            subset=seen[posi]
            interior=inside&both
            if direction:
                direction.accumulate(subset[interior],slot[interior])
            left=interior&(sep<-.5)
            right=interior&(border<-.5)
            for i,j in enumerate([seen,subset,subset[both],subset[interior],subset[left],subset[right]]):
                counts[:,i]+=np.bincount(j,minlength=len(route))
            # Recover per-drive indices without materializing the entire stream.
            start=np.r_[0,np.flatnonzero(np.diff(seen))+1]
            prior=last if first>0 and data[first-1]['index']==seen[0] else first
            starts=first+start
            starts[0]=prior
            last=int(starts[-1])
            for t in np.flatnonzero(left|right):
                k=int(posi[t])
                r=block[k]
                s=sections[slot[t]]
                trip=int(r['index'])
                sample=int(first+k-starts[np.searchsorted(start,k,side='right')-1])
                exceptions.append(dict(index=trip,id=route[trip]['id'],sample=sample,edge=int(r['edge']),
                     east=round(float(r['xy'][0]),2),south=round(float(r['xy'][1]),2),
                     side='left' if left[t] else 'right',beyond_m=round(-float(min(sep[t],border[t])),3),
                     left_shape=int(s['l_id']),centre_shape=int(s['mid']),right_shape=int(s['r_id'])))
                if direction:
                    direction.record(exceptions[-1],int(slot[t]),float(s['centre'])+float(sep[t]))
    if not partial and len(observed)!=len(route):
        raise ValueError('Partial lane sample coverage')
    index=[dict(index=i,id=route[i]['id'],path_hash=route[i]['path_hash'],
                **dict(zip(names,map(int,counts[i]),strict=True)))for i in sorted(observed)]
    save(out/'StreetChecks.csv',index)
    exceptions.sort(key=lambda r:(r['index'],r['sample']))
    save(out/'StreetExceptions.csv',exceptions,'index id sample edge east south side beyond_m left_shape centre_shape right_shape'.split())
    summary=dict(version=1,origins=len(index),partial=partial,starts=pos['starts'],evidence=pos['evidence'],
                 measurements=pos['measurements'],sha256=sha(DATA/'CurrentLines.json'),
                 register=str(refdata['register']),graph=str(refdata['graph']),
                 totals=dict(zip(names,map(int,counts.sum(axis=0)),strict=True)),
                 affected=int((counts[:,4:].sum(axis=1)>0).sum()),unique_edges=len({v['edge'] for v in exceptions}),
                 cross_sections=len(sections),url='https://data.seoul.go.kr/dataList/OA-15537/S/1/datasetView.do',
                 files={k:sha(out/k)for k in ('StreetChecks.csv','StreetExceptions.csv')},
                 method='Measured car centres on level, two-way links. Cross sections every 1.5 m or less with a yellow divider and parallel markings on both sides. Compare at least 2.5 m from link ends. Flag points over 0.5 m left of the divider or beyond the right-side line.',
                 limits='A parking restriction is only a proxy for the road edge. Older paint geometry can survive changes to the street. Offsets and gaps are review leads. The check cannot establish traffic violations or lane accuracy where markings are missing.')
    if summary['totals']['samples']!=pos['samples']:
        raise ValueError('Incorrect number of position samples')
    if direction:
        direction.write(out,summary)
    else:
        from pilot_direction_checks import FILE
        (out/FILE).unlink(missing_ok=True)
    (out/'StreetChecks.json').write_text(json.dumps(summary,indent=1)+'\n')
    print(summary['totals'],summary['affected'],'origins with flags',flush=True)


def from_table(cache,material,target,city=False):
    from pilot_client import DATA
    from pilot_records import rows,load
    from pilot_register import accepted
    mask,info=accepted(DATA.parents[1]/'Content/Metro',DATA)
    if info['csv_sha256']!=sha(DATA/'CurrentLines.csv'):
        raise ValueError('Current shape match table has changed')
    source=load(DATA.parent/'Field/Streets.json')['sources']
    if np.load(material)['stamps'].tolist()!=[source[f]for f in FILES]:
        raise ValueError('Wrong road markings or workbook')
    keys=[int(r['shape'])for r in rows(DATA/'CurrentLines.csv') if mask[int(r['shape'])]]
    profiles(cache,Stripes(material,keys),DATA,target,city=city)


if __name__=='__main__':
    from pilot_client import DATA
    p=argparse.ArgumentParser(description=__doc__)
    cmds=p.add_subparsers(dest='command',required=True)
    source=cmds.add_parser('extract')
    source.add_argument('official',type=Path)
    source.add_argument('target',type=Path)
    plan=cmds.add_parser('profiles')
    plan.add_argument('cache',type=Path)
    plan.add_argument('material',type=Path)
    plan.add_argument('target',type=Path)
    plan.add_argument('--city',action='store_true')
    test=cmds.add_parser('compare')
    test.add_argument('cache',type=Path)
    test.add_argument('profile',type=Path)
    test.add_argument('surveys',nargs='+',type=Path)
    test.add_argument('--out',type=Path,default=DATA)
    test.add_argument('--partial',action='store_true')
    test.add_argument('--national',type=Path,help='Original named ITS roads.jsonl for directional checks')
    a=p.parse_args()
    if a.command=='extract':
        extract(a.official,a.target)
    elif a.command=='profiles':
        from_table(a.cache,a.material,a.target,a.city)
    else:
        measurements(a.cache,a.profile,a.surveys,a.out,a.partial,a.national)

