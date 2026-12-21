"""Portable, strict reader for the two-way road registration survey."""
from __future__ import annotations

from collections import Counter, defaultdict
import math
import struct
from pilot_records import load, rows, sha
import pilot_corridor_records as corridor


KEYS=('samples','divider','paired','interior','left','right')
CLASSES=('unused','consistent','length_check','revision','absent','ambiguous','category','length_conflict')


def verify_profile(t):
    """A single paint feature may wrap around both sides of an island."""
    import statistics
    sections=t['cross_sections']
    half=t['width_m']*.5
    if len(sections)!=t['stations'] or not 2.75<=half<=18. or not 0<=t['near_m']<=10.61:
        raise ValueError('Missing registered transverse measurements')
    observed=[]
    labels=set()
    for a,c,b,left,centre,right in sections:
        first=centre-left
        second=right-centre
        if (c in (a,b) or not all(math.isfinite(v) for v in (left,centre,right)) or
                min(first,second)<2.21999 or abs(first-second)>1.40002 or
                max(abs(first-half),abs(second-half))>min(1.6,.28*half)+.00002):
            raise ValueError('Invalid registered carriageway width or centreline')
        labels.update([a,b,c])
        observed.append((left+centre*2+right)*.25)
    shift=statistics.median(observed)
    deviations=sorted(abs(v-shift) for v in observed)
    k=.9*(len(sections)-1)
    scatter=deviations[int(k)]+(k-int(k))*(deviations[math.ceil(k)]-deviations[int(k)])
    if (sorted(labels)!=t['shapes'] or not abs(shift-t['observed'])<=.00052 or
            not abs(scatter-t['scatter'])<=.00052 or not abs(shift)<=4.50001):
        raise ValueError('Inconsistent lane registration evidence')


def verify_approach_fit(item):
    """Recompute the fitted yellow divider from the recorded transverse cuts."""
    traces=item['sections']
    group=item['paired_nodes']
    if (len(traces)!=2 or traces[0]['edge']==traces[1]['edge'] or traces[0]['lanes']!=traces[1]['lanes'] or
            len(item['guides'])!=2 or len(item['neighbours'])>4 or not set(item['guides'])<=set(item['neighbours']) or
            group and (len(group)!=2 or group[0]>=group[1] or item['node'] not in group)):
        raise ValueError('Incomplete paired approach')
    delta=[b-a for a,b in zip(item['before'],item['after'],strict=True)]
    vectors=[]
    for trace in traces:
        cuts=trace['cuts']
        if (trace['lanes']not in (2,4) or len(cuts)<5 or cuts[0][0]>19.501 or
                cuts[-1][0]-cuts[0][0]<5.709 or cuts[-1][0]>39.001):
            raise ValueError('Missing paired observations')
        t=[]
        y=[]
        for pos,lines in cuts:
            d,kind,style,k=lines[0]
            if (not 0<pos<=39.001 or t and not .0<pos-t[-1]<=6.251 or kind!=1 or
                    abs(d)>4.851 or not 3<=len(lines)<=5 or d!=d):
                raise ValueError('Invalid recorded centreline')
            codes={row[1]for row in lines[1:]}
            if trace['lanes']==2:
                if (len(lines)!=3 or not codes<={7,9,10} or
                        not 2.499<=d-lines[1][0]<=4.951 or not 2.499<=lines[2][0]-d<=4.951 or
                        abs(lines[1][0]+lines[2][0]-2*d)>.861):
                    raise ValueError('Invalid two-lane section')
            else:
                if not codes<={6,7,8,9,10} or not codes&{6,8} or not codes&{7,9,10}:
                    raise ValueError('Missing white line or street margin')
                for v,h,*_ in lines[1:]:
                    lo,hi=(2.569,4.351) if h in (6,8) else (5.119,8.451)
                    if not lo<=abs(v-d)<=hi:
                        raise ValueError('Implausible registered lane width')
            t.append(pos)
            y.append(d)
        mx=sum(t)/len(t)
        slope=sum((p-mx)*q for p,q in zip(t,y,strict=True))/sum((p-mx)**2 for p in t)
        intercept=sum(y)/len(y)-slope*mx
        errors=sorted(abs(q-intercept-slope*p) for p,q in zip(t,y,strict=True))
        ix=.95*(len(t)-1)
        spread=errors[int(ix)]+(ix-int(ix))*(errors[math.ceil(ix)]-errors[int(ix)])
        normal=trace['normal']
        if (abs(slope)>.068001 or not .64999<=abs(intercept)<=4.65001 or
                abs(slope*t[0])>.95001 or abs(intercept-trace['intercept'])>.000006 or
                abs(slope-trace['gradient'])>.0000006 or spread>.29001 or abs(spread-trace['error_m'])>.000006 or
                len(normal)!=2 or abs(math.hypot(*normal)-1.)>.00001):
            raise ValueError('Unsupported divider regression')
        vector=[q*intercept for q in normal]
        if sum(a*b for a,b in zip(vector,delta,strict=True))<=0:
            raise ValueError('Road moved away from the measured divider')
        vectors.append(vector)
    if math.dist(*vectors)>(1.9201 if group else 1.0801):
        raise ValueError('Approach measurements disagree')
    if not group and not {t['edge']for t in traces}<=set(item['edges']):
        raise ValueError('Wrong roads for divider regression')


def updates(data, inputs):
    meta=load(data/'StreetAlignment.json')
    changes=load(data/'AlignmentVeto.json')
    if (meta['sha256']!=inputs['Content/Metro/PilotAlignment.bin'] or
            meta['shapes_sha256']!=sha(data/'CurrentLines.csv') or
            changes['baseline']!=meta['base_sha256'] or changes['graph']!=meta['prior_graph_sha256']):
        raise ValueError('Wrong registered alignment or line survey')
    excluded={node for hit in changes['collisions']for node in hit['nodes']}
    linked={}
    count=0
    if meta.get('approach_nodes'):
        veto=load(data/'LaneVeto.json')
        if veto['graph']!=meta['approach_graph'] or veto['baseline']!=meta['approach_base']:
            raise ValueError('Approach veto belongs to another graph')
        excluded.update(v for q in veto['collisions']for v in q['nodes'])
    from pilot_margin_records import verify as verify_margins
    verify_margins(data,meta)
    cells=defaultdict(list)
    ids=set()
    road_names=set()
    for site in meta['updates']:
        k=site['node']
        distance=math.dist(site['before'],site['after'])
        checks=site.get('profiles',[])
        if 'margin_fit'in site:
            if k in ids or k in excluded or checks or 'sections' in site:
                raise ValueError('Repeated or withheld surface movement')
            ids.add(k)
            road_names.add(site['road'])
            for edge in site['edges']:
                cells[edge].append({**site,'profiles':[]})
            continue
        if 'sections'in site:
            if checks or k in excluded or k in ids or distance>2.232 or not site['mesh'] or abs(distance-site['moved_m'])>.00051:
                raise ValueError('Unverified divider fit')
            verify_approach_fit(site)
            count+=1
            if site['paired_nodes']:
                linked[k]=site
            site={**site,'profiles':[]}
            ids.add(k)
            road_names.add(site['road'])
            for edge in site['edges']:
                cells[edge].append(site)
            continue
        if (k in ids or k in excluded or distance>2.232 or abs(distance-site['moved_m'])>.00051 or
                len(checks)!=2 or len(site['neighbours'])!=2 or not site['mesh'] or
                any(t['stations']<4 or len(t['shapes'])<2 or t['scatter']>.541 for t in checks)):
            raise ValueError('Unverified registration at vertex '+str(k))
        for t in checks:
            verify_profile(t)
        ids.add(k)
        road_names.add(site['road'])
        for edge in site['edges']:
            cells[edge].append(site)
    for item in linked.values():
        a,b=item['paired_nodes']
        if (a not in linked or b not in linked or linked[a]['sections']!=linked[b]['sections'] or
                linked[a]['paired_nodes']!=linked[b]['paired_nodes'] or
                abs(math.dist(linked[a]['before'],linked[b]['before'])-
                    math.dist(linked[a]['after'],linked[b]['after']))>.003):
            raise ValueError('Incomplete short-link change')
    if (count!=meta.get('approach_nodes',0) or len(ids)!=meta['nodes'] or len(road_names)!=meta['roads'] or len(cells)!=meta['edges'] or
            max(v['moved_m'] for v in meta['updates'])!=meta['max_move']):
        raise ValueError('Incomplete alignment coverage')
    from pilot_measured_records import verified
    for edge,measured in verified(data,inputs).items():
        by_id={v['node']:v for v in measured}
        retained=[]
        for record in cells[edge]:
            q=by_id.get(record['node'])
            if q:
                if q['before']!=record['after']:
                    raise ValueError('Unverified second adjustment')
                by_id[q['node']]=dict(q,prior_fit=record)
            else:
                retained.append(record)
        cells[edge]=retained+list(by_id.values())
    book=load(data/'Restriping.json')
    if 'uicheon' in book:
        from pilot_uicheon_records import check,FILE
        metro=data.parents[1]/'Content/Metro'
        if inputs.get('Content/Metro/'+FILE)!=sha(metro/FILE):
            raise ValueError('Uicheon-ro alignment belongs to a different build')
        for v in check(data,book,metro)['updates']:
            if v['node'] in ids:
                raise ValueError('Overlap with previous road adjustment')
            for edge in v['edges']:
                cells[edge].append(dict(v,profiles=[],basis='A058_L with paired national links',
                                        marks=book['uicheon']['codes']))
    return cells


def verify_facilities(data,inputs,selected,full):
    info=load(data/'CurrentLines.json')
    if (info['field']!=sha(data.parent/'Field/Streets.json') or
            info['sha256']!=inputs.get('Content/Metro/PilotStripes.bin') or
            info['csv_sha256']!=sha(data/'CurrentLines.csv')):
        raise ValueError('Game markings and municipal records differ')
    packed=None
    if full:
        path=data.parents[1]/'Content/Metro/PilotStripes.bin'
        packed=path.read_bytes()
        if (sha(path)!=info['sha256'] or len(packed)!=8+info['shape_count'] or
                struct.unpack_from('<II',packed)!=(0x314e494c,info['shape_count'])):
            raise ValueError('Invalid street line data')
    counts,segments,excluded=Counter(),Counter(),Counter()
    touched={}
    last=-1
    total=0
    for r in rows(data/'CurrentLines.csv'):
        i=int(r['shape'])
        status=r['status']
        used=int(r['pieces'])
        if (not last<i<info['shape_count'] or status not in CLASSES[1:] or
                (packed is not None and packed[8+i]!=CLASSES.index(status)) or
                not 0<=int(r['reservations'])<=used):
            raise ValueError('Invalid line mask at '+str(i))
        last=i
        total+=1
        present=status in CLASSES[1:3]
        if used:
            counts[status]+=1
            dest=segments if present else excluded
            dest[r['kind']]+=used
        if i in selected:
            if not present:
                raise ValueError('Lane observation relies on a withheld line')
            touched[i]=dict(shape=i,id=r['id'],kind=int(r['kind']),style=int(r['style']),status=status)
    if (total!=info['records'] or counts!=Counter(info['classification']) or
            segments!=Counter(info['segments']) or excluded!=Counter(info['excluded_segments']) or
            sum(counts.values())!=info['used'] or counts['consistent']+counts['length_check']!=info['kept'] or
            set(touched)!=selected or (packed is not None and sum(k!=0 for k in packed[8:])!=total)):
        raise ValueError('Incomplete street line inventory')
    return touched


class Checks:
    def __init__(self,data,directory,starts,inputs,full=False):
        meta=load(directory/'StreetChecks.json')
        ref=load(directory/'Positions.json')
        if (meta['version']!=1 or meta['partial'] or ref['partial'] or ref['inputs']!=inputs or
                meta['graph']!=load(data/'Rules.json')['graph_sha256'] or
                meta['sha256']!=sha(data/'CurrentLines.json') or meta['register']!=sha(data/'CurrentLines.csv') or
                meta['origins']!=ref['count'] or meta['totals']['samples']!=ref['samples'] or
                meta['starts']!=ref['starts'] or meta['evidence']!=ref['evidence'] or
                meta['measurements']!=ref['measurements']):
            raise ValueError('Street and position archives differ')
        for name in ('StreetChecks.csv','StreetExceptions.csv'):
            if meta['files'][name]!=sha(directory/name):
                raise ValueError('Changed '+name)
        self.meta=meta
        self.registered=updates(data,inputs)
        self.choices=corridor.alternatives(data,inputs)
        self.steering=corridor.applied(data,self.choices,meta['origins'])
        self.flags=defaultdict(list)
        self.results=[]
        totals=Counter()
        sources={k for changes in self.registered.values()for c in changes for t in c['profiles']for k in t['shapes']}
        approaches={q['node']:q for vv in self.registered.values()for q in vv if 'sections'in q}
        sources.update(row[3]for q in approaches.values()for trace in q['sections']for _,cut in trace['cuts']for row in cut)
        margins={q['node']:q for vv in self.registered.values()for q in vv if 'margin_fit'in q}
        sources.update(k for q in margins.values() for r in q['margin_fit']for cut in r['cuts']for k in cut[1:4])
        sources.update(k for item in self.choices.values()for cut in item['cuts']for k in cut[1:4])
        for i,(record,pin,sample) in enumerate(zip(rows(directory/'StreetChecks.csv'),starts,
                                               rows(directory/'Positions.csv'),strict=True)):
            row={k:int(record[k])for k in KEYS}
            if (record['id']!=pin['id'] or record['path_hash']!=pin['path_hash'] or
                    i!=int(record['index']) or sample['id']!=record['id'] or
                    int(sample['samples'])!=row['samples'] or min(row.values())<0 or
                    not row['samples']>=row['divider']>=row['paired']>=row['interior']>=row['left']+row['right']):
                raise ValueError('Street measurements are misaligned at '+str(i))
            totals.update(row)
            self.results.append(dict(id=record['id'],**row))
        if len(self.results)!=meta['origins'] or totals!=Counter(meta['totals']):
            raise ValueError('Missing street measurements')
        previous=(-1,-1)
        edges=set()
        for rec in rows(directory/'StreetExceptions.csv'):
            i=int(rec['index'])
            seq=int(rec['sample'])
            if not (0<=i<len(self.results) and 0<=seq<self.results[i]['samples'] and previous<(i,seq)):
                raise ValueError('Bad street observation order')
            previous=i,seq
            if (rec['id']!=self.results[i]['id'] or rec['side'] not in ('left','right') or
                    not .5<=float(rec['beyond_m'])<100 or
                    not all(math.isfinite(float(rec[k]))for k in ('east','south'))):
                raise ValueError('Invalid lane offset evidence')
            ids=[int(rec[k+'_shape'])for k in ('left','centre','right')]
            sources.update(ids)
            edges.add(int(rec['edge']))
            self.flags[i].append(dict(sample=seq,edge=int(rec['edge']),east_m=float(rec['east']),
                    south_m=float(rec['south']),beyond_m=float(rec['beyond_m']),side=rec['side'],shapes=ids))
        if meta['affected']!=len(self.flags) or meta['unique_edges']!=len(edges):
            raise ValueError('Wrong number of flagged approaches')
        for i,row in enumerate(self.results):
            freq=Counter(v['side']for v in self.flags.get(i,()))
            if row['left']!=freq['left'] or row['right']!=freq['right']:
                raise ValueError('Wrong street offset counts')
        self.sources=verify_facilities(data,inputs,sources,full)
        corridor.verify_kinds(self.choices,self.sources)
        for q in approaches.values():
            for trace in q['sections']:
                for _,cut in trace['cuts']:
                    for _,kind,style,key in cut:
                        if (self.sources[key]['kind'],self.sources[key]['style'])!=(kind,style):
                            raise ValueError('Wrong type or style in a fitted lane')
        confirmed=set()
        for changes in self.registered.values():
            for vertex in changes:
                if vertex['node'] in confirmed:
                    continue
                confirmed.add(vertex['node'])
                for t in vertex['profiles']:
                    for a,c,b,*_ in t['cross_sections']:
                        if (self.sources[c]['kind']!=1 or self.sources[a]['kind'] not in (7,9,10)
                            or self.sources[b]['kind'] not in (7,9,10)):
                            raise ValueError('Wrong municipal marking categories in profile')
        from pilot_direction_checks import attach
        attach(data,directory,meta,self.results,self.flags)
        for items in self.flags.values():
            for record in items:
                l,c,r=[self.sources[k]['kind']for k in record['shapes']]
                if c!=1 or l not in (7,9,10) or r not in (7,9,10):
                    raise ValueError('Wrong street marking roles')

    def page(self,i,start=0,limit=12):
        found=self.flags.get(i,())
        items=[]
        for v in found[start:start+limit]:
            row=dict(v)
            row['markings']={key:self.sources[k]for key,k in zip(('left','centre','right'),row.pop('shapes'),strict=True)}
            items.append(row)
        extra={}
        if 'national' in self.results[i]:
            from pilot_direction_checks import SCOPE,URL
            extra=dict(national_source=URL,national_scope=SCOPE)
        return dict(**self.results[i],**extra,start=start,total_flags=len(found),items=items,
                    next=start+len(items) if start+len(items)<len(found) else None,
                    steering=self.steering.get(i,[]),steering_note='These targets show where the planned drive changed lane. Use inspect_route to compare against the observed trip.',
                    source=self.meta['url'],method=self.meta['method'],limits=self.meta['limits'])

