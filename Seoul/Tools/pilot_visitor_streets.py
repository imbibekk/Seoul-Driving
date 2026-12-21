"""Build a named index of roads along each driving trace. All route distances
come from the Unreal simulation. Keep repeated visits to the same road distinct.
"""
import json, math, argparse
import numpy as np
from pathlib import Path
from pilot_rules import graph
from pilot_visitor_lanes import coords,digest,write
def process(cache,source,output):
    node,links=graph(cache)
    tags=json.loads((cache/'matched.json').read_bytes())
    allrows=[]
    lines={}
    traces=sorted(source.glob('Visitor-??-??.csv'))
    if len(traces)!=286:raise ValueError(len(traces))
    for f in traces:
        _,origin,dest=f.stem.split('-')
        raw=np.loadtxt(f,skiprows=1,delimiter=',')
        ix=raw[:,4].astype(int)
        starts=np.r_[0,np.flatnonzero(np.diff(ix)!=0)+1,len(ix)]
        rows=[]
        for a,b in zip(starts[:-1],starts[1:]):
            way=int(links[ix[a]]['way']);data=tags.get(str(way),{})
            road=data.get('name') or data.get('name:ko')or''
            if not rows or rows[-1][0]!=road:
                rows.append([road,a,b])
            else:rows[-1][2]=b
        compact=[]
        for road,i,j in rows:
            s=raw[i,3];e=raw[min(j,len(raw)-1),3]
            if e-s<.25:continue
            east,south=raw[(i+j)//2,:2];lat,lon=coords(east,south)
            if road:compact.append([road,round(s),round(e),round(east),round(south)])
            allrows.append(dict(origin=int(origin),destination=int(dest),road=road,at_m=round(s,2),to_m=round(e,2),length_m=round(e-s,2),
               lat=lat,lon=lon,kakao_roadview=f'https://map.kakao.com/link/roadview/{lat},{lon}'))
        lines[f'{int(origin)}-{int(dest)}']=compact
        if origin=='00':print(dest,[(q[0],q[2]-q[1])for q in compact if q[2]-q[1]>=170],flush=True)
    write(output/'Roads by drive.csv',allrows)
    (output/'RouteNames.json').write_text(json.dumps(lines,ensure_ascii=False,separators=(',',':'))+'\n')
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for k in ['source','cache','output']:parser.add_argument('--'+k,required=True,type=Path)
    process(**vars(parser.parse_args()))
