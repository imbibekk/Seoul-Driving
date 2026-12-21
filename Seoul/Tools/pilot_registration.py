"""Supplement the interior fit with high-confidence painted road approaches.

For each end of a named approach estimate the normal displacement of Seoul's
centre marking. Require bounding observations on the same cross section.
Four-lane roads must show a separate white lane mark. For a two-lane street
require matched road margins on both sides. Compare both approaches of the
same road before moving any vertex. Never change topology or restrictions.
"""
from __future__ import annotations

import argparse
from collections import Counter,defaultdict
import hashlib
import json
import math
from pathlib import Path
import struct

import numpy as np
import shapely as g

from pilot_fit import alignment, placement, restrict, land, raw
from pilot_rules import METRO, OUTPUT, digest, graph
from pilot_records import load,rows
from pilot_stripes import FILES
from pilot_register import accepted



class Lines:
    def __init__(self,file,verified):
        h=np.load(file)
        rows,sizes,xy=h['lines'],h['sizes'],h['xy']
        active=np.isin(rows[:,2],verified)&np.isin(rows[:,0],[1,5,6,7,8,9,10,17])
        used=np.repeat(active,sizes);used[np.cumsum(sizes)-1]=False
        seg=np.flatnonzero(used)
        ids=np.repeat(np.arange(len(rows)),sizes)[seg]
        a,b=xy[seg],xy[seg+1]
        delta=b-a;length=np.linalg.norm(delta,axis=1)
        keep=length>.04
        self.obj=rows[ids[keep],2];self.kind=rows[ids[keep],0];self.style=rows[ids[keep],1]
        self.a=a[keep];self.b=b[keep];self.u=delta[keep]/length[keep,None]
        self.index=g.STRtree(g.linestrings(np.stack([self.a,self.b],axis=1)))
    def transverse(self,xy,u,radius=17.):
        v=u[::-1]*[-1.,1.]
        dv=v*radius
        i,j=self.index.query(g.linestrings(np.stack((xy-dv,xy+dv),axis=1)))
        same=np.abs(self.u[j]@u)>.9816
        i,j=i[same],j[same]
        a,b=self.a[j]-xy[i],self.b[j]-xy[i]
        s0,s1=a@u,b@u
        crosses=((s0<=0)&(s1>0))|((s1<=0)&(s0>0))
        x=np.flatnonzero(crosses)
        fraction=s0[x]/(s0[x]-s1[x])
        i,j=i[x],j[x]
        d=(a[x]@v)*(1.-fraction)+(b[x]@v)*fraction
        result=[[]for _ in range(len(xy))]
        for k,w,offset in zip(i,j,d,strict=True):
            result[k].append((float(offset),int(self.kind[w]),int(self.style[w]),int(self.obj[w])))
        return [sorted(r)for r in result]


def road_cuts(count, section):
    centre=[v for v in section if v[1]==1 and abs(v[0])<=4.85]
    if len(centre)!=1:
        return None
    ctr=centre[0][0]
    if any(0<abs(v[0]-ctr)<2.5*count and v[1] in (1,5,17) for v in section):
        return None
    # Only the yellow divider locates the road. Use white lane marks and
    # observed margins as independent checks. Unequal shoulders, parking
    # strips or an extra turning lane must not move the centre estimate.
    evidence=[centre[0]]
    for sign in (-1,1):
        side=sorted((v for v in section if (v[0]-ctr)*sign>0.),key=lambda v:abs(v[0]-ctr))
        edge=next((v for v in side if v[1] in (7,9,10)),None)
        lane=next((v for v in side if v[1] in (6,8)),None)
        if count==2:
            if edge is None or not 2.5<=abs(edge[0]-ctr)<=4.95:
                return None
            if lane and abs(lane[0]-ctr)<abs(edge[0]-ctr)-.15:
                return None
            evidence.append(edge)
        else:
            if edge and abs(edge[0]-ctr)<5.12:
                return None
            stripe=lane and 2.57<=abs(lane[0]-ctr)<=4.35
            if stripe:
                evidence.append(lane)
            if (edge and 5.12<=abs(edge[0]-ctr)<=8.45 and
                    (not stripe or 2.51<=abs(edge[0]-lane[0])<=4.55)):
                evidence.append(edge)
    if count==4:
        if (not any(v[1] in (6,8) for v in evidence) or not any(v[1] in (7,9,10) for v in evidence)):
            return None
    elif abs(sum(v[0] for v in evidence)-3.*ctr)>.86:
        return None
    return [[round(x,4),k,t,shape] for x,k,t,shape in evidence]


def observe(key,u,distances,marks,lane_count):
    good=[]
    for pos,cut in zip(distances,marks,strict=True):
        if pos>39.:
            break
        section=road_cuts(lane_count,cut)
        if section:
            if good and pos-good[-1][0]>6.25:
                break
            good.append([round(float(pos),4),section])
    if len(good)<5 or good[0][0]>19.5 or good[-1][0]-good[0][0]<5.71:
        return
    ds=np.array([v[0]for v in good])
    x=np.array([v[1][0][0]for v in good])
    slope,offset=np.polyfit(ds,x,1)
    spread=np.quantile(np.abs(x-ds*slope-offset),.95)
    if abs(slope)>.068 or spread>.29 or not .65<=abs(offset)<=4.65 or abs(slope)*ds[0]>.95:
        return
    return dict(edge=int(key),lanes=int(lane_count),intercept=round(float(offset),5),gradient=round(float(slope),6),
                error_m=round(float(spread),5),normal=(u[::-1]*[-1.,1.]).tolist(),cuts=good)


def supports(cache,profile,material):
    n,e=graph(cache)
    scan=np.load(profile)
    if (not scan['city'] or str(scan['graph'])!=digest(cache/'graph.bin') or
            str(scan['register'])!=digest(OUTPUT/'CurrentLines.csv')):
        raise ValueError('Expecting the complete initial profile')
    source=load(OUTPUT.parent/'Field/Streets.json')['sources']
    if np.load(material)['stamps'].tolist()!=[source[f]for f in FILES]:
        raise ValueError('Unrecognised geometry')
    valid,meta=accepted(METRO,OUTPUT)
    if meta['csv_sha256']!=digest(OUTPUT/'CurrentLines.csv'):
        raise ValueError('Mismatched line register')
    paint=Lines(material,[q for q,v in enumerate(valid) if v])
    tab=scan['sections']
    ref=scan['ref']
    potentials=(ref['length']>11.)&(ref['length']<211.)&np.isin(e['lanes'],[2,4])
    found={}
    for k in np.flatnonzero(potentials):
        edge=e[k]
        a,b=int(edge['a']),int(edge['b'])
        q=ref[k]
        start=q['first']
        value=tab['centre'][start:start+q['count']]
        if (np.abs(value)>.39).sum()<5:
            continue
        u=q['direction'].astype(float)
        dist=(np.arange(q['count'])+.5)*q['step']
        marks=paint.transverse(n[a]['p']+dist[:,None]*u,u)
        for j,h in ((a,b),(b,a)):
            choice=observe(k,u,dist,marks if j==a else marks[::-1],edge['lanes'])
            if choice:
                found[j,h]=choice
    print('Paired painted approaches',len(found),flush=True)
    return n,e,found

def axis_support(n,k,j):
    d=n['p'][j]-n['p'][k]
    return d/np.linalg.norm(d)


def fit_nodes(cache,n,e,observations,primary):
    """At each vertex require two independently measured halves.

    A crossing side road may join at a nearly right angle. In that case
    allow a length change only, limit transverse error to half a metre
    and move its endpoint by the exact same amount as the through street.
    """
    current=load(cache/'matched.json')
    keep={q['node'] for q in primary['updates']}
    deny={k for hit in load(OUTPUT/'AlignmentVeto.json')['collisions'] for k in hit['nodes']}
    base=raw(METRO/'lanes.bin')
    adj=defaultdict(lambda:defaultdict(list))
    def vector(m):
        return np.array(m['normal'])*m['intercept']
    shortlist={a for a,b in observations}
    for k in np.flatnonzero(np.isin(e['a'],list(shortlist))|np.isin(e['b'],list(shortlist))):
        a,b=int(e[k]['a']),int(e[k]['b'])
        adj[a][b].append(int(k))
        adj[b][a].append(int(k))
    def tags(a,b):
        return current.get(str(e[adj[a][b][0]]['way']),{})
    def place(node,direction,label,through,witness,group=None):
        if node in deny or node in keep or not 2<=len(adj[node])<=4:
            return None
        roads=sorted({k for ids in adj[node].values()for k in ids})
        group_edges=e[roads]
        if (group_edges['flags']&(2|32|64|128)).any():
            return None
        ways=sorted(set(map(int,group_edges['way'])))
        for way in ways:
            attrs=current.get(str(way),{})
            if (not attrs or attrs.get('layer','0')!='0' or attrs.get('tunnel','no')!='no' or
                    attrs.get('bridge','no')!='no' or attrs.get('junction')=='roundabout'):
                return None
        old=n['p'][node]
        for k in adj[node]:
            d=n['p'][k]-old
            u=d/np.linalg.norm(d)
            if k in through:
                if len(adj[node][k])!=2 or tags(node,k).get('name')!=label:
                    return None
                if (e[adj[node][k]]['flags']&8).any():
                    return None
                if k not in (group or []) and abs(direction@np.array([-u[1],u[0]]))>np.linalg.norm(d)*.065:
                    return None
            elif (abs(direction@np.array([-u[1],u[0]]))>.53 or
                  np.linalg.norm(d-direction)<max(2.3,.72*np.linalg.norm(d))):
                return None
        dest=(old+direction).astype('<f4').astype(float)
        if ((np.floor(dest/1000.)!=np.floor(old/1000.)).any() or
                min(abs((old+500)%1000-500))<.04 or
                not np.array_equal(struct.unpack_from('<3f',base,16+node*20),(*old,n['z'][node])) or
                abs(land(old)-n['z'][node])>.04 or abs(land(dest)-land(old))>.48):
            return None
        return dict(node=node,road=label,ways=ways,edges=roads,neighbours=sorted(adj[node]),
                    before=old.tolist(),after=dest.tolist(),moved_m=round(float(np.linalg.norm(dest-old)),3),
                    guides=through,sections=witness,paired_nodes=group or [])
    selected={}
    for k in sorted(shortlist):
        matches=[v for v in adj[k]if (k,v)in observations]
        if len(matches)!=2:
            continue
        a,b=matches
        label=tags(k,a).get('name')
        if not label or tags(k,b).get('name')!=label or axis_support(n,k,a)@axis_support(n,k,b)>-.972:
            continue
        pairs=[observations[k,a],observations[k,b]]
        if (pairs[0]['lanes']!=pairs[1]['lanes'] or
                np.linalg.norm(vector(pairs[0])-vector(pairs[1]))>1.08):
            continue
        avg=.5*(vector(pairs[0])+vector(pairs[1]))
        norm=np.linalg.norm(avg)
        span=min(np.linalg.norm(n['p'][v]-n['p'][k])for v in matches)
        if norm<.89:
            continue
        motion=avg/norm*min(.75*norm,2.23,.062*span)
        if np.linalg.norm(motion)<.64:
            continue
        info=place(k,motion,label,matches,pairs)
        if info:
            selected[k]=info
    # A short link may simply divide a continuous street at an alley
    # mouth. Keep its bearing and length exact by translating both
    # endpoints equally. Use the weaker of the two estimates as a bound.
    pairs={}
    for a in sorted(shortlist):
        if a in selected:
            continue
        for b in sorted(adj[a]):
            if (b<=a or b not in shortlist or b in selected or
                    not 2.5<=np.linalg.norm(n['p'][a]-n['p'][b])<=8.5):
                continue
            road=tags(a,b).get('name')
            if not road:
                continue
            outer=[]
            for j in a,b:
                opt=[r for r in adj[j]if r not in (a,b)and (j,r)in observations and tags(j,r).get('name')==road]
                if len(opt)!=1:
                    break
                outer.extend(opt)
            if len(outer)!=2:
                continue
            u,v=outer
            if (axis_support(n,a,u)@axis_support(n,a,b)>-.984 or axis_support(n,b,a)@axis_support(n,b,v)>-.984):
                continue
            fits=[observations[a,u],observations[b,v]]
            if fits[0]['lanes']!=fits[1]['lanes'] or max(len(r['cuts'])for r in fits)<12:
                continue
            x,y=map(vector,fits)
            if (np.linalg.norm(x-y)>1.92 or x@y<.948*np.linalg.norm(x)*np.linalg.norm(y)):
                continue
            extent=min(np.linalg.norm(x),np.linalg.norm(y),2.13,.33*(np.linalg.norm(x)+np.linalg.norm(y)))
            if extent<.73:
                continue
            motion=extent*(x+y)/np.linalg.norm(x+y)
            left=place(a,motion,road,[b,u],fits,[a,b])
            right=place(b,motion,road,[a,v],fits,[a,b])
            if left and right and a not in pairs and b not in pairs:
                pairs[a],pairs[b]=left,right
    selected.update(pairs)
    print('Paired short-link vertices',len(pairs))
    print('New vertices',len(selected),flush=True)
    return selected

def constraints(n,e,items,blocks):
    while True:
        filtered=restrict(n,e,items,blocks,approaches=True)
        keep={k:v for k,v in filtered.items() if all(h in filtered for h in v['paired_nodes'])}
        if not keep:
            raise ValueError('No supported road observations')
        if len(keep)==len(filtered):
            return keep
        items=keep


def attach(cache,n,e,items,atlas,blocks):
    chosen=constraints(n,e,placement(items,atlas),blocks)
    src=cache/'FirstFit.bin'
    trial=alignment(src.read_bytes(),chosen)
    veto=OUTPUT/'LaneVeto.json'
    if veto.is_file():
        log=load(veto)
        if (log['trial']!=hashlib.sha256(trial).hexdigest() or
                log['baseline']!=digest(src) or log['graph']!=digest(cache/'FirstGraph.bin')):
            raise ValueError('Remeasure the street clearances')
        withheld=set()
        for issue in log['collisions']:
            vertices=sorted(k for k,v in chosen.items()if issue['edge']in v['edges'])
            if not vertices or issue['nodes']!=vertices or not issue['cause']:
                raise ValueError('Inconsistent clearance exception')
            withheld.update(vertices)
        chosen=constraints(n,e,{k:v for k,v in chosen.items() if k not in withheld},blocks)
    return chosen


def publish(cache,material,items,primary):
    base=cache/'FirstFit.bin'
    if (primary['sha256']!=digest(base) or 'approach_nodes'in primary or
            primary['shapes_sha256']!=digest(OUTPUT/'CurrentLines.csv')):
        raise ValueError('Use original registered streets and reference survey')
    records=primary['updates']+list(items.values())
    if len({v['node']for v in records})!=len(records):
        raise ValueError('Duplicate change to a coordinate')
    data=alignment(base.read_bytes(),items)
    method=('Additional approach fits use the yellow line, corroborated by two margins on a two-lane '
            'road, or a white lane marking and a road margin on a four-lane road. Require both inbound '
            'and outbound observations for each vertex. A short link across an alley moves as one unit. '
            'Reject conflicting grades, nearby buildings and any new failures in the in-engine clearance sweep.')
    primary.update(updates=records,nodes=len(records),edges=len({k for v in records for k in v['edges']}),
                   max_move=max(q['moved_m']for q in records),roads=len({q['road']for q in records}),
                   approach_nodes=len(items),approach_method=method,approach_base=digest(base),
                   approach_graph=digest(cache/'FirstGraph.bin'),approach_scan=digest(material),
                   sha256=hashlib.sha256(data).hexdigest())
    (METRO/'PilotAlignment.bin').write_bytes(data)
    (OUTPUT/'StreetAlignment.json').write_text(json.dumps(primary,ensure_ascii=False,indent=1)+'\n')
    print('Registered streets',primary['roads'],'nodes',len(records),'edges',primary['edges'])


def build(cache,profile,material,atlas,blocks):
    primary=load(cache/'FirstFit.json')
    if (digest(cache/'graph.bin')!=digest(cache/'FirstGraph.bin') or
            digest(blocks)!=primary['blocks_sha256'] or digest(atlas)!=primary['atlas_sha256']):
        raise ValueError('Incorrect graph, buildings or road mesh')
    n,e,reports=supports(cache,profile,material)
    items=fit_nodes(cache,n,e,reports,primary)
    items=attach(cache,n,e,items,atlas,blocks)
    publish(cache,material,items,primary)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('cache','profile','material','atlas','blocks'):
        parser.add_argument(name,type=Path)
    build(**vars(parser.parse_args()))

