"""Independent comparisons with paired national directions at A058_L cuts.

The geometric midpoint is a second estimate of the divider, **not** a
legal lane line. Directions can be displaced from the pavement centre.
The city right-side line can be a parking restriction inside the curb.
"""
from collections import Counter
import json
import math
from pathlib import Path

from pilot_records import load,rows,sha

FILE='DirectionChecks.json'
URL='https://www.its.go.kr/opendata/opendataList?service=nodelink'
SCOPE=('Use one named forward and one opposing ITS link across the measured road section. '
       'Only unique, same-name, nearly parallel opposite links 2.5–16 m apart within 16 m of the road axis qualify. '
       'Include disagreements even if the divider lies outside this pair. Counts refer to car samples, which can repeat the same cut. '
       'The midpoint is a geometric cross-check. Right-side paint can indicate parking rules. '
       'Neither source establishes the legal lane or the current curb.')
COLUMNS=('paired_its','divider_within_75cm','lane_counts_match','divider_outside_pair')


def compare(row, car, side):
    f,fl,right,b,bl,left,divider,edge,lanes=row
    midpoint=(right+left)*.5
    return dict(forward=f,returning=b,forward_lanes=fl,return_lanes=bl,modeled_lanes=lanes,
                forward_offset_m=right,return_offset_m=left,painted_divider_m=divider,
                painted_right_m=edge,national_midpoint_m=round(midpoint,4),car_offset_m=car,
                divider_outside_pair=not left<divider<right,
                divider_difference_m=round(abs(midpoint-divider),4),
                lane_counts_match=(fl+bl==lanes),
                finding=('past right marking' if side=='right' else
                         'left of both estimates' if car<midpoint-.5 else 'left of city line only'))


class DirectionSurvey:
    """Builder only. No GIS dependencies are needed for the agent to read the checks."""
    def __init__(self,data,cache,ref,sections,national,origins):
        import numpy as np
        from pilot_corridors import Directions
        from pilot_rules import graph
        self.digest=sha(national)
        if self.digest!=load(data/'LaneChoices.json')['national']:
            raise ValueError('Use the national links from the tested lane survey')
        _,e=graph(cache)
        index=Directions(national)
        names={int(v['edge']):v['road'] for v in rows(data/'Evidence.csv') if v['road']}
        self.ref=ref
        self.info={}
        self.codes=np.zeros(len(sections),dtype='u1')
        self.totals=np.zeros((origins,len(COLUMNS)),dtype='i8')
        self.flags=[]
        for k in np.flatnonzero(ref['count']):
            if k not in names:continue
            r=ref[k];start=int(r['first'])
            span=sections[start:start+r['count']]
            selected=np.flatnonzero((span['mid']>=0)&(span['l_id']>=0)&(span['r_id']>=0))
            if not len(selected):continue
            u=r['direction'].astype(float)
            pts=r['start']+np.outer((selected+.5)*r['step'],u)
            for i,a,m,h,b,n,l in index.pairs(names[k],pts,u):
                j=int(selected[i])
                divider=round(float(span[j]['centre']),5)
                boundary=round(float(span[j]['right']),5)
                h,l=round(float(h),5),round(float(l),5)
                if not (2.5<=h-l<=16. and -16<=l<h<=16):
                    continue
                lanes=int(e[k]['lanes'])
                code=1|(2 if abs((h+l)*.5-divider)<=.75 else 0)|(4 if m+n==lanes else 0)|(0 if l<divider<h else 8)
                self.codes[start+j]=code
                self.info[start+j]=(str(a),int(m),h,str(b),int(n),l,divider,boundary,lanes)

    def accumulate(self,origins,slots):
        import numpy as np
        codes=self.codes[slots]
        for j in range(len(COLUMNS)):
            self.totals[:,j]+=np.bincount(origins[(codes&(1<<j))!=0],minlength=len(self.totals))

    def record(self,row,slot,side):
        if slot not in self.info:
            return
        self.flags.append([row['index'],row['sample'],row['edge'],round(float(side),5),*self.info[slot]])

    def write(self,folder,summary):
        if summary['partial']:
            raise ValueError('Direction comparisons require complete drives')
        doc=dict(national=self.digest,street=summary['files']['StreetExceptions.csv'],
                 checks=summary['files']['StreetChecks.csv'],graph=summary['graph'],
                 counts=self.totals.tolist(),flags=sorted(self.flags))
        (folder/FILE).write_text(json.dumps(doc,separators=(',',':'))+'\n')
        summary['files'][FILE]=sha(folder/FILE)
        summary['directions']=dict(zip(COLUMNS,map(int,self.totals.sum(axis=0)),strict=True))
        summary['directions'].update(related_flags=len(self.flags),compared_sections=len(self.info),
                                     outside_sections=int(((self.codes&8)!=0).sum()))
        print('National pairs',summary['directions'],flush=True)


def attach(data,directory,meta,results,flags):
    """Require the same street checks and identify each matched sample exactly."""
    if 'directions' not in meta:
        if FILE in meta['files'] or (directory/FILE).exists():
            raise ValueError('Unbound direction observations')
        return
    if meta['files'].get(FILE)!=sha(directory/FILE):
        raise ValueError('Direction check file changed')
    doc=load(directory/FILE)
    if (doc['national']!=load(data/'LaneChoices.json')['national'] or doc['graph']!=meta['graph'] or
            doc['street']!=meta['files']['StreetExceptions.csv'] or doc['checks']!=meta['files']['StreetChecks.csv']):
        raise ValueError('Direction checks belong to another survey')
    totals=Counter()
    for result,counts in zip(results,doc['counts'],strict=True):
        if (len(counts)!=len(COLUMNS) or any(type(v) is not int or v<0 for v in counts) or
                counts[1]+counts[3]>counts[0] or not max(counts[1:])<=counts[0]<=result['interior']):
            raise ValueError('Inconsistent counts by origin')
        checked=dict(zip(COLUMNS,counts,strict=True))
        result['national']=checked
        totals.update(checked)
    by_sample={(i,r['sample']):r for i,records in flags.items() for r in records}
    road_ids={r['edge'] for r in by_sample.values()}
    roads={int(r['edge']):r for r in rows(data/'Evidence.csv') if int(r['edge']) in road_ids}
    last=(-1,-1)
    if not 0<=meta['directions']['outside_sections']<=meta['directions']['compared_sections']:
        raise ValueError('Invalid section counts')
    flagged=Counter()
    outside=Counter()
    for i,seq,k,side,*details in doc['flags']:
        key=i,seq
        v=by_sample.get(key)
        if (v is None or v['edge']!=k or key<=last or k not in roads or
                any(type(t) is not int for t in (i,seq,k))):
            raise ValueError('Unknown or duplicated national direction sample')
        last=key
        a,m,h,b,n,l,divider,edge,lanes=details
        if (a==b or not all(isinstance(t,str) and t.isascii() and t.isdecimal() for t in (a,b)) or
                any(type(t) is not int or t<1 or t>12 for t in (m,n,lanes)) or
                not all(math.isfinite(x) for x in (h,l,side,divider,edge)) or
                not (2.5<=h-l<=16. and -16<=l<h<=16 and divider<edge) or
                lanes!=int(roads[k]['lanes']) or not roads[k]['road']):
            raise ValueError('Invalid national direction pair')
        gap=divider-side if v['side']=='left' else side-edge
        x,y,ex,ey=(float(roads[k][a]) for a in ('start_x','start_y','end_x','end_y'))
        dx,dy=ex-x,ey-y
        length=math.hypot(dx,dy)
        if length<=0:
            raise ValueError('Missing road axis')
        measured=(dx*(v['south_m']-y)-dy*(v['east_m']-x))/length
        if abs(gap-v['beyond_m'])>.0006 or abs(measured-side)>.045:
            raise ValueError('Offsets differ from the car and the painted lines')
        flagged[i]+=1
        v['national']=compare(details,side,v['side'])
        outside[i]+=int(v['national']['divider_outside_pair'])
    if (any(outside[i]>results[i]['national']['divider_outside_pair'] or
            v-outside[i]>results[i]['national']['paired_its']-results[i]['national']['divider_outside_pair']
            for i,v in flagged.items()) or
            len(doc['flags'])!=meta['directions']['related_flags'] or
            any(totals[k]!=meta['directions'][k] for k in COLUMNS)):
        raise ValueError('Incomplete national direction comparisons')

