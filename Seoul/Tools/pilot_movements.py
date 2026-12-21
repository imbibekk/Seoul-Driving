"""Compare driven paths with Seoul T-Data intersection maps, one movement at a time.

Use TData-10144…10147 from one edition. Lane points are incremental centimetre
offsets, east and north from the intersection centre. A signed cut across the
approach and exit bundle establishes that the vehicle really passed both, in
the recorded direction. No route is guessed between two nearby map points.
"""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import csv
import json
import math
from pathlib import Path
import struct
import zlib
import numpy as np

from pilot_client import DATA, Places
from pilot_positions import read_measurements, TYPE
from pilot_records import sha, load, rows
from pilot_survey import signature

LAT = 37.574
LON = 126.977
DEG = 111320.
LNG = DEG*math.cos(math.radians(LAT))
LABEL = {f'maneuver{k}Allowed':k.lower() for k in ('Straight','Left','Right','UTurn')}
CELL = 16
BIAS = 2048
SIZE = BIAS*2
DEPTH = 8.
GATE_ABS = 3.15


def table(folder,n):
    with (folder/f'TData-{n}.csv').open(encoding='utf-8-sig', newline='') as stream:
        parser = csv.reader(stream)
        next(parser)
        yield from parser


def lane_id(value):
    f = float(value)
    if not f.is_integer():
        raise ValueError('Fractional lane id')
    return int(f)


def perpendicular(d):
    return np.array([-d[1],d[0]])


def unit(d):
    return d/max(.0001,np.linalg.norm(d))


def bundle(candidates):
    """Group adjacent mouths with consistent tangents and no large longitudinal gap."""
    groups = []
    for key,h,axis in candidates:
        pairs = [i for i,g in enumerate(groups) if any(
            np.dot(axis,d)>.955 and abs((h-p)@d)<7.0 and abs((h-p)@perpendicular(d))<5.1
            for _,p,d in g)]
        if not pairs:
            groups.append([(key,h,axis)])
            continue
        joined = groups[pairs[0]]
        joined.append((key,h,axis))
        for j in pairs[:0:-1]:
            joined.extend(groups.pop(j))
    return groups


class Junctions:
    def __init__(self,src):
        files=[src/f'TData-{i}.csv' for i in range(10144,10148)]
        self.sources={f.name:sha(f) for f in files}
        expected=load(DATA.parent/'Field/Junctions.json')['sources']
        for k,v in self.sources.items():
            if v!=expected['Crossroads.csv' if k=='TData-10144.csv' else k]:
                raise ValueError('Different edition of '+k)
        self.sites={}
        for r in table(src,10144):
            k=int(r[0])
            self.sites[k]=(r[1],np.array([(float(r[3])-LON)*LNG,(LAT-float(r[2]))*DEG]))
        self.lanes={}
        for r in table(src,10145):
            if r[3]!='0' or r[2] not in ('0','1'):
                continue
            key=(int(r[0]),lane_id(r[1]))
            if key in self.lanes:
                raise ValueError(f'Invalid duplicate lane {key}')
            self.lanes[key]=(int(r[2]),r[4])
        self.motions=defaultdict(set)
        self.counts=Counter()
        for r in table(src,10146):
            k,a,b=int(r[0]),lane_id(r[1]),lane_id(r[2])
            if self.lanes.get((k,a),(-1,))[0]!=0 or self.lanes.get((k,b),(-1,))[0]!=1:
                self.counts['other_link']+=1
                continue
            if r[3] not in LABEL:
                self.counts['unknown_maneuver']+=1
                continue
            self.motions[k,a,b].add((LABEL[r[3]],r[4]))
        points=defaultdict(dict)
        for r in table(src,10147):
            j=lane_id(r[2])
            key=(int(r[0]),lane_id(r[1]))
            if j>9 or key not in self.lanes:
                continue
            if j<0 or j in points[key]:
                raise ValueError(f'Invalid node sequence at {key} {j}')
            points[key][j]=(float(r[3])*.01,-float(r[4])*.01)
        mouths=defaultdict(list)
        self.geometry={}
        for (site,lane), (role,desc) in sorted(self.lanes.items()):
            data=points.get((site,lane),{})
            if site not in self.sites or 1 not in data or sorted(data)!=list(range(len(data))):
                self.counts['missing_nodes']+=1
                continue
            local=np.cumsum([data[i] for i in range(len(data))],axis=0)
            if not np.isfinite(local).all() or np.linalg.norm(local[0])>97:
                self.counts['offset_review']+=1
                continue
            arc=np.r_[0.,np.cumsum(np.linalg.norm(np.diff(local,axis=0),axis=1))]
            if arc[-1]<DEPTH+1.:
                self.counts['short_lane']+=1
                continue
            def at(m):
                return np.array([np.interp(m,arc,q) for q in local.T])
            h=at(DEPTH)
            u=unit(at(DEPTH+5)-at(DEPTH-5))
            if np.linalg.norm(u)<.99 or h@u<2.5 or h@u<np.linalg.norm(h)*.36:
                self.counts['tangent_review']+=1
                continue
            c=self.sites[site][1]
            self.geometry[site,lane]=local+c
            mouths[site,role].append((lane,c+h,u))
        self.bundles=[]
        self.owner={}
        self.by_site=defaultdict(list)
        for (site,role),records in sorted(mouths.items()):
            for members in bundle(records):
                axis=unit(np.sum([d for _,_,d in members],axis=0))
                center=np.mean([p for _,p,_ in members],axis=0)
                if role==0:
                    axis=-axis
                normal=perpendicular(axis)
                # Each offset is projected along its own tangent to the
                # common cut. Do not assume a uniform lane width.
                bands=[]
                for key,p,d in members:
                    if abs(axis@d)<.93 or abs((p-center)@axis)>8.:
                        break
                    t=((center-p)@axis)/(d@axis)
                    bands.append((float((p+d*t-center)@normal),key))
                if len(bands)!=len(members):
                    self.counts['irregular_bundle']+=len(members)
                    continue
                bands.sort()
                if any(b[0]-a[0]<1.3 or b[0]-a[0]>5.45 for a,b in zip(bands,bands[1:])):
                    self.counts['overlap']+=len(members)
                    continue
                i=len(self.bundles)
                self.bundles.append((site,role,center,axis,bands))
                self.by_site[site,role].append(i)
                for _,lane in bands:
                    self.owner[site,lane]=i
        self.allowed=defaultdict(list)
        for (site,a,b),labels in self.motions.items():
            i,j=self.owner.get((site,a)),self.owner.get((site,b))
            if i is None or j is None:
                continue
            for label,code in sorted(labels):
                self.allowed[i,j].append((a,b,label,code))
        self.index()

    def index(self):
        pairs=[]
        for i,(site,role,center,d,bands) in enumerate(self.bundles):
            ends=center+perpendicular(d)*np.array([[bands[0][0]-GATE_ABS],[bands[-1][0]+GATE_ABS]])
            lower=np.floor((ends.min(axis=0)-5.15)/CELL).astype(int)+BIAS
            upper=np.floor((ends.max(axis=0)+5.15)/CELL).astype(int)+BIAS
            if min(lower)<0 or max(upper)>=SIZE:
                continue
            for x in range(lower[0],upper[0]+1):
                for y in range(lower[1],upper[1]+1):
                    pairs.append((x*SIZE+y,i))
        pairs.sort()
        keys,self.lookup=np.array(pairs,dtype='i4').T
        self.first=np.zeros(SIZE*SIZE,dtype='i4')
        self.count=np.zeros(SIZE*SIZE,dtype='i2')
        k0,start,freq=np.unique(keys,return_index=True,return_counts=True)
        self.first[k0]=start
        self.count[k0]=freq
        self.site=np.array([v[0] for v in self.bundles])
        self.role=np.array([v[1] for v in self.bundles])
        self.center=np.vstack([v[2] for v in self.bundles])
        self.axis=np.vstack([v[3] for v in self.bundles])
        self.low=np.array([v[4][0][0]-GATE_ABS for v in self.bundles])
        self.high=np.array([v[4][-1][0]+GATE_ABS for v in self.bundles])

    def describe(self):
        print('Surveyed',len(self.sites),'sites',len(self.lanes),'motor lanes,',
              len(self.motions),'lane pairs,',len(self.owner),'lane shapes checked,',
              len(self.bundles),'approach and exit groups.',dict(self.counts),flush=True)

    def cuts(self,block):
        """Intersect sample chords with oriented strips. Never join two journeys."""
        xy=block['xy'].astype('f8')
        cell=np.floor(xy[:-1]/CELL).astype('i4')+BIAS
        if np.any(cell<0) or np.any(cell>=SIZE):
            raise ValueError('Coordinates outside Seoul')
        keys=cell[:,0]*SIZE+cell[:,1]
        n=self.count[keys]
        n[block['index'][1:]!=block['index'][:-1]]=0
        ids=np.flatnonzero(n)
        if not len(ids):
            return
        repeats=n[ids]
        start=np.cumsum(repeats)-repeats
        i=np.repeat(ids,repeats)
        g=self.lookup[np.repeat(self.first[keys[ids]]-start,repeats)+np.arange(len(i))]
        d=self.axis[g]
        a=xy[i]-self.center[g]
        v=xy[i+1]-xy[i]
        def dot(x,y):
            return x[:,0]*y[:,0]+x[:,1]*y[:,1]
        x=dot(d,a)
        dx=dot(d,v)
        j=np.flatnonzero((x<=0.)&(x+dx>0.)&(dx>.92*np.sqrt(dot(v,v))))
        a,v,d,i,g,dx=(q[j] for q in (a,v,d,i,g,dx))
        t=-x[j]/dx
        r=a+v*t[:,None]
        z=d[:,0]*r[:,1]-d[:,1]*r[:,0]
        hit=np.flatnonzero((z>=self.low[g])&(z<=self.high[g]))
        if not len(hit):
            return
        norm=np.sqrt(dot(v,v))
        for j in hit[np.argsort((i[hit]+t[hit]),kind='stable')]:
            a,k=int(i[j]),int(g[j])
            site,role,center,axis,bands=self.bundles[k]
            lateral=z[j]
            closest=sorted((abs(q-lateral),key) for q,key in bands)
            err,lane=closest[0]
            confidence=dx[j]/norm[j]
            if err>GATE_ABS:
                continue
            clear=err<=1.4 and (len(closest)==1 or closest[1][0]-err>.55) and confidence>.96
            edge=int(block['edge'][a+int(t[j]>.5)])
            pos=xy[a]+t[j]*v[j]
            yield a+t[j],int(block['index'][a]),site,role,k,edge,lane,float(err),bool(clear),float(confidence),*pos

    def pairs(self,samples,features):
        # Allow multiple sites in a junction complex. Never join a new
        # approach to an earlier exit. Approximate sample indices are used
        # only for a broad length bound, not to locate the car.
        active={}
        for begin in range(0,len(samples)-1,180000):
            part=samples[begin:begin+180001]
            for hit in self.cuts(part):
                q,index,site,role,g,edge,lane,off,clear,angle,x,y=hit
                q+=begin
                key=(index,site)
                if edge not in features:
                    raise ValueError(f'Edge {edge} missing in the route evidence')
                if not role:
                    active[key]=(q,g,edge,lane,off,clear,angle,x,y)
                    self.counts['approaches']+=1
                    continue
                if key not in active:
                    continue
                t,f,k,previous,error,certain,align,u,v=active.pop(key)
                if not 1.8<q-t<51 or math.hypot(u-x,v-y)<7.5:
                    self.counts['span_review']+=1
                    continue
                self.counts['pairs']+=1
                directions=self.allowed.get((f,g),())
                status='unlisted'
                if directions:
                    status='movement'
                    if any(a==previous and b==lane for a,b,_,_ in directions):
                        status='pair'
                    elif any(a==previous for a,_,_,_ in directions):
                        status='incoming'
                # A two-dimensional overlap does not establish a movement
                # on an elevated deck or inside a tunnel.
                grade=bool((features[k][2]|features[edge][2])&(2|32|64))
                yield (index,site,f,g,k,edge,previous,lane,status,error,off,align,angle,
                       certain and clear,grade,u,v,x,y,t,q)

def evidence():
    return {int(r['edge']):(int(r['osm_way']),r['road'],int(r['flags'])) for r in rows(DATA/'Evidence.csv')}



def turn_name(degrees):
    if abs(degrees)<23:
        return 'straight'
    if abs(degrees)>157:
        return 'uturn'
    if 34<abs(degrees)<140:
        return 'right' if degrees>0 else 'left'
    return 'uncertain'


def lane_names(s):
    return [LABEL[tag.strip()] for tag in s.split(',') if tag.strip() in LABEL]


def bearing(inward, outward):
    # Game coordinates increase to the south, so positive is clockwise.
    return math.degrees(math.atan2(inward[0]*outward[1]-inward[1]*outward[0],inward@outward))


def describe_pass(m, site, f, g, k, edge, previous, lane, status, grade):
    _,_,entry,approach,arms=m.bundles[f]
    _,_,exit,outward,leaves=m.bundles[g]
    degrees=bearing(approach,outward)
    turn=turn_name(degrees)
    direct=m.allowed.get((f,g),[])
    notes={key:lane_names(m.lanes[site,key][1]) for _,key in arms}
    later=[]
    if grade:
        status='level'
    elif status=='unlisted' and turn!='uncertain':
        # Retain indirect evidence separately. A pocket in another row
        # provides context, never proof that the driver used that pocket.
        for i in m.by_site[site,0]:
            if i==f or (i,g) not in m.allowed:
                continue
            _,_,pt,d,_=m.bundles[i]
            delta=pt-entry
            advance=float(approach@delta)
            lateral=float(perpendicular(approach)@delta)
            if approach@d<.978 or not 6.<advance<55. or abs(lateral)>14.:
                continue
            if turn in ('left','right') and (lateral>0)!=(turn=='right'):
                continue
            for a,b,label,code in m.allowed[i,g]:
                if label==turn:
                    later.append(dict(lane=a,exit_lane=b,movement=label,group=code,
                                      forward_m=round(advance,2),right_m=round(lateral,2)))
        if turn in notes[previous]:
            status='lane_note'
        elif later:
            status='separate'
    return dict(site=site,name=m.sites[site][0],in_edge=k,out_edge=edge,
                approach_group=f,exit_group=g,angle_deg=round(degrees,2),
                direction=turn,nearest_in=previous,nearest_out=lane,match=status,
                approach_notes=notes,exit_lanes=[i for _,i in leaves],
                connections=[dict(lane=a,exit_lane=b,movement=label,group=code) for a,b,label,code in direct],
                later_lanes=later)


def survey(folders, src, out):
    from pilot_results import save
    from pilot_controls import ARCHIVES, LABELS, LAYOUT, VERSION, check_parts, validate_summary
    reference=load(out/'Positions.json')
    measurements=[dict(count=load(d/'Run.json')['count'],sha256=load(d/'Run.json')['samples_sha256']) for d in folders]
    if (reference['partial'] or reference['inputs']!=signature() or
            reference['evidence']!=sha(DATA/'Evidence.csv') or
            reference['starts']!=sha(DATA/'Starts.csv') or reference['measurements']!=measurements):
        raise ValueError('Build a complete position survey with the same files and game before this comparison')
    places=Places()
    features=evidence()
    upper=max(features)+1
    levels=np.full(upper,-1,dtype='i1')
    for edge,(_,_,flags) in features.items():
        levels[edge]=int(bool(flags&(2|32|64)))
    junctions=Junctions(src)
    junctions.describe()
    unique={}
    catalogue=[]
    by_origin={}
    totals=Counter()
    clear_totals=Counter()
    sites=set()
    groups=set()
    sample_count=0
    for directory in folders:
        data,attempts=read_measurements(directory,reference['inputs'])
        cut=np.r_[0,np.flatnonzero(np.diff(data['index']))+1,len(data)]
        actual=data['index'][cut[:-1]].tolist()
        if actual!=[int(r['index']) for r in attempts]:
            raise ValueError(f'Missing or reordered trips in {directory}')
        offsets={}
        for i,r,start in zip(actual,attempts,cut[:-1],strict=True):
            if i in by_origin or i<0 or i>=len(places.starts):
                raise ValueError(f'Unexpected trip {i}')
            plan=places.starts[i]
            if (plan['id']!=r['id'] or plan['path_hash']!=r['path_hash'] or
                    r['result'] not in ('arrived','local') or r['path_match']!='1'):
                raise ValueError(f'Different route in {directory} at {i}')
            by_origin[i]=(bytearray(struct.pack('<I',i)),Counter(),Counter())
            offsets[i]=int(start)
        if data['edge'].min()<0 or data['edge'].max()>=len(levels):
            raise ValueError('Invalid link in position record')
        separation=levels[data['edge']]
        if separation.min()<0:
            raise ValueError('Position record has no comparison road')
        prefix=np.empty(len(data)+1,dtype='i4')
        prefix[0]=0
        np.cumsum(separation,dtype='i4',out=prefix[1:])
        print('Checking',directory.name,len(actual),'journeys',len(data),'samples',flush=True)
        sample_count+=len(data)
        for row in junctions.pairs(data,features):
            index,site,f,g,k,edge,a,b,status,e1,e2,align1,align2,clear,grade,x,y,u,v,t,q=row
            grade=bool(grade or prefix[math.ceil(q)+1]>prefix[int(t)])
            key=(site,f,g,k,edge,a,b,status,grade)
            if key not in unique:
                unique[key]=len(catalogue)
                catalogue.append(describe_pass(junctions,*key))
            pk=unique[key]
            kind=catalogue[pk]['match']
            blocks,counts,quality=by_origin[index]
            start=offsets[index]
            blocks.extend(LAYOUT.pack(pk,round(x*100),round(y*100),round(u*100),round(v*100),
                                      round((t-start)*100),round((q-start)*100),
                                      round(e1*100),round(e2*100),round(align1*10000),round(align2*10000),int(clear)))
            sites.add(site)
            groups.add((site,f,g))
            counts[kind]+=1
            totals[kind]+=1
            if clear:
                quality[kind]+=1
                clear_totals[kind]+=1
        print('Cumulative',dict(totals),flush=True)
    if len(by_origin)!=len(places.starts) or sample_count!=reference['samples']:
        raise ValueError('Survey did not cover all origins')
    index=[]
    with (out/'Movements.z').open('wb') as f:
        for i,plan in enumerate(places.starts):
            block,counts,quality=by_origin[i]
            part=zlib.compress(block,6)
            index.append(dict(index=i,id=plan['id'],path_hash=plan['path_hash'],offset=f.tell(),
                              bytes=len(part),count=sum(counts.values()),close=sum(quality.values()),
                              **{key:counts[key] for key in LABELS}))
            f.write(part)
    save(out/'MovementIndex.csv',index)
    raw=json.dumps(catalogue,ensure_ascii=False,separators=(',',':')).encode('utf-8')
    (out/'JunctionEvidence.z').write_bytes(zlib.compress(raw,8))
    report=dict(version=VERSION,partial=False,sources=junctions.sources,
                urls=['https://t-data.seoul.go.kr/dataprovide/trafficdataviewfile.do?data_id='+str(i) for i in range(10144,10148)],
                evidence=reference['evidence'],starts=reference['starts'],measurements=measurements,
                samples=sample_count,origins=len(by_origin),with_observations=sum(bool(r['count']) for r in index),
                inventory=dict(sites=len(junctions.sites),lanes=len(junctions.lanes),markers=len(junctions.owner),
                               connections=len(junctions.motions),bundles=len(junctions.bundles)),
                observed_sites=len(sites),observed_movements=len(groups),unique=len(catalogue),
                records=sum(totals.values()),classes=totals,close=clear_totals,diagnostics=junctions.counts,
                method='Signed approach and exit crossings of measured vehicle chords at 8 m into T-Data lane shapes. The nearest lane within 3.15 m is a candidate. Close requires both offsets <=1.40 m, lead over the next candidate >0.55 m and alignment cosine >0.96.',
                limits='Fixed survey drives only. Coverage is partial. No conclusion on legal permission or lane adherence from a missing link, nearby lane or superposed street. A lane number is local to a T-Data site.',
                meanings=LABELS,files={k:sha(out/k) for k in ARCHIVES})
    (out/'Movements.json').write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n')
    check_parts(out,validate_summary(DATA,out),places.starts)
    print('Verified',report['origins'],'origins',len(sites),'sites',sum(totals.values()),'crossings')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('official',type=Path)
    p.add_argument('surveys',nargs='+',type=Path)
    p.add_argument('--out',type=Path,default=DATA)
    a=p.parse_args()
    survey(a.surveys,a.official,a.out)
