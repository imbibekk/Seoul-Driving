"""Select the other through lane on verified four-lane two-way roads.

An A058 cross section must have three marks. The same named pair of
opposite national links must cross it, both with two lanes. Their midpoint
must support the divider and the selected lane must fit on both maps.
Neither a lane count nor a legal restriction is inferred from proximity.
"""
from __future__ import annotations

import argparse
import csv
import json
from collections import Counter,defaultdict
from pathlib import Path

import numpy as np
import shapely as g

from pilot_rules import graph, OUTPUT, METRO, digest
from pilot_records import rows


class Directions:
    """Index short pieces of named surface links in the national ITS file."""
    def __init__(self, file):
        records,segments=[],[]
        with file.open() as source:
            for line in source:
                _,f,wkb=json.loads(line)
                if f[5]!='0' or f[4] not in ('000','001','002','004') or not f[2]:
                    continue
                records.append(f)
                segments.append(wkb)
        points,ix=g.get_coordinates(g.from_wkb(segments),return_index=True)
        length=np.linalg.norm(np.diff(points,axis=0),axis=1)
        k=np.flatnonzero((ix[:-1]==ix[1:])&(length>.05))
        self.names=np.array([str(f[2]) for f in records],object)[ix[k]]
        self.codes=np.array([str(f[0])for f in records],object)[ix[k]]
        self.lanes=np.array([int(f[1])for f in records])[ix[k]]
        self.a,self.b=points[k],points[k+1]
        self.u=(self.b-self.a)/length[k,None]
        self.tree=g.STRtree(g.linestrings(np.stack([self.a,self.b],axis=1)))

    def pairs(self,label,pts,u):
        """A unique forward and return segment at each cut, with original lane counts."""
        v=u[::-1]*[-1.,1.]
        lateral=v*16.
        i,j=self.tree.query(g.linestrings(np.stack([pts-lateral,pts+lateral],axis=1)))
        dot=self.u[j]@u
        ok=(self.names[j]==label)&(np.abs(dot)>.975)
        i,j=i[ok],j[ok]
        a,b=self.a[j]-pts[i],self.b[j]-pts[i]
        l,r=a@u,b@u
        cut=((l<=0)&(r>0))|((r<=0)&(l>0))
        a,b,l,r=a[cut],b[cut],l[cut],r[cut]
        across=((a@v)*r-(b@v)*l)/(r-l)
        points=defaultdict(dict)
        for idx,k,d in zip(i[cut],j[cut],across,strict=True):
            forward=self.u[k]@u>0
            key=(int(idx),forward)
            points[key][self.codes[k]]=(self.lanes[k],float(d))
        for q in range(len(pts)):
            f,b=points.get((q,True),{}),points.get((q,False),{})
            if len(f)==len(b)==1:
                (x,(m,h)),=f.items()
                (y,(n,l)),=b.items()
                if x!=y and h>l and m>0 and n>0:
                    yield q,x,m,h,y,n,l

    def sections(self,label,pts,u):
        for q,x,m,h,y,n,l in self.pairs(label,pts,u):
            if m==n==2 and 2.5<=h-l<=16.:
                yield q,x,h,y,l


def candidates(cache, profile, national):
    n,e=graph(cache)
    src=np.load(profile)
    if (not src['city'] or str(src['graph'])!=digest(cache/'graph.bin')
            or str(src['register'])!=digest(OUTPUT/'CurrentLines.csv')):
        raise ValueError('Expected complete registered city profile for this graph')
    ref,sect=src['ref'],src['sections']
    table=json.loads((cache/'matched.json').read_bytes())
    twin=Directions(national)
    # On a four lane road variants 2, 4 and 6 take the lane by the divider.
    masks=(METRO/'PilotTraffic.bin').read_bytes()
    if len(masks)!=len(e):
        raise ValueError('Missing obstruction survey')
    prohibited=set()
    for row in rows(OUTPUT/'Markings.csv'):
        edge=int(row['edge'])
        if int(row['lane'])==1:
            bits=int(row['signed_mask'])
            if (bits<0 and (-bits)&1) or (bits>=0 and not bits&1):
                prohibited.add(edge)
    # Exclude approaches with incompatible markings, bus lanes,
    # access restrictions, overpasses or mixed use of numbered lanes.
    wanted=np.flatnonzero((e['lanes']==4)&((e['flags']&(2|8|32|64|128))==0))
    reverse={(int(x['b']),int(x['a']),int(x['way'])):int(k)
             for k,x in zip(wanted,e[wanted],strict=True)}
    tally=Counter()
    result={}
    room={}
    for k in map(int,wanted):
        edge=e[k]
        road=table.get(str(edge['way']),{})
        name=road.get('name')
        if (not name or road.get('lanes') not in ('4',None) or road.get('layer','0')!='0' or
                road.get('bridge','no')!='no' or road.get('tunnel','no')!='no' or
                any('lanes:' in tag or ':lanes' in tag for tag in road) or
                k in prohibited or not 11.6<=edge['width']<=16.):
            continue
        other=reverse.get((int(edge['a']),int(edge['b']),int(edge['way'])))
        if other is None or masks[k]&42:
            continue
        room[k]=int(edge['way'])
        flip=edge['a']>edge['b']
        q=ref[other if flip else k]
        if q['length']<22. or q['count']<12:
            continue
        rec=sect[q['first']:q['first']+q['count']]
        v=rec[::-1] if flip else rec
        good=(v['mid']>=0)&(v['l_id']>=0)&(v['r_id']>=0)
        if good.sum()<7:
            continue
        if flip:
            left,centre,right=-v['right'],-v['centre'],-v['left']
            lkey,rkey=v['r_id'],v['l_id']
        else:
            left,centre,right=v['left'],v['centre'],v['right']
            lkey,rkey=v['l_id'],v['r_id']
        target=float(edge['width'])/8.
        outer=3.*target
        good&=(centre<-.75)&(right<outer+.45)&(right>target+.72)
        good&=(right-centre>5.2)&(right-centre<9.4)&(centre-left>5.2)&(centre-left<10.7)
        if good.sum()<7:
            continue
        tally['paint']+=1
        u=q['direction'].astype(float)*(-1. if flip else 1.)
        step=float(q['step'])
        index=np.flatnonzero(good)
        dist=(index+.5)*step
        pts=n[edge['a']]['p']+dist[:,None]*u
        cuts=[]
        for j,a,d,b,h in twin.sections(name,pts,u):
            ix=index[j]
            mid=float(centre[ix])
            if abs((d+h)*.5-mid)>1.25 or h>=mid-.8 or d<=mid+.8:
                continue
            cuts.append([round(float(dist[j]),3),int(lkey[ix]),int(v['mid'][ix]),int(rkey[ix]),
                         round(float(left[ix]),3),round(mid,3),round(float(right[ix]),3),
                         a,round(d,3),b,round(h,3)])
        if len(cuts)<7:
            tally['national']+=1
            continue
        # Never interpolate across a large break in either data set.
        parts=[]
        for cut in cuts:
            if not parts or cut[0]-parts[-1][-1][0]>4.55:
                parts.append([])
            parts[-1].append(cut)
        best=max(parts,key=len)
        if len(best)<7 or np.median([v[6]for v in best])>outer+.05:
            tally['short']+=1
            continue
        result[k]=dict(edge=k,way=int(edge['way']),name=name,osm_lanes=road.get('lanes'),
                       begin=best[0][0],end=best[-1][0],length_m=round(float(q['length']),3),
                       original_m=round(outer,3),inside_m=round(target,3),cuts=best)
    print(tally,'retained',len(result),'named roads',len({r['name']for r in result.values()}))
    ways={c['way'] for c in result.values()}
    return result,sorted(k for k in room if room[k] in ways)


def build(cache,profile,national,folder=OUTPUT):
    docs,room=candidates(cache,profile,national)
    report=dict(method="Select an existing straight lane in a modeled four-lane street. Accept either four OSM lanes or an omitted count, then require two lanes on each named national link, three corroborating Seoul markings, space on the inner lane and no conflicting arrows. Ease into the lane along the same way.",
                compatible=room,graph=digest(cache/'graph.bin'), markings=digest(OUTPUT/'Markings.csv'),
                register=digest(OUTPUT/'CurrentLines.csv'), national=digest(national),
                clearance=digest(METRO/'PilotTraffic.bin'), edges=len(docs),
                columns='along_m left_shape divider_shape right_shape left_m divider_m right_m national_forward forward_m national_return return_m'.split(),
                choices=list(docs.values()))
    (folder/'LaneChoices.json').write_text(json.dumps(report,ensure_ascii=False,separators=(',',':'))+'\n')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('cache',type=Path)
    p.add_argument('profile',type=Path)
    p.add_argument('national',type=Path,help='roads.jsonl from the standard ITS link files')
    p.add_argument('--out',type=Path,default=OUTPUT)
    a=p.parse_args()
    build(a.cache,a.profile,a.national,a.out)

