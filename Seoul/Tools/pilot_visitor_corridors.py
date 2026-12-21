"""Cross-check A2 review spans without assuming they are one road or a defect.
Use the archived MOCT_LINK reference for road direction and the Seoul register
for the presence of traffic facilities. Neither source certifies a chosen lane.
"""
import argparse,csv,json,math
from pathlib import Path
from collections import Counter,defaultdict
import numpy as np
import shapely as g
from pilot_visitor_lanes import graph, write, coords, unit, digest, ANGLE
from footway_source import read_index,polygons

def load(f):
    with f.open(encoding='utf-8-sig',newline='') as inp:return list(csv.DictReader(inp))

def measure(raw,start,span):
    d=raw[:,3]
    hi=min(start+span,d[-1])
    t=np.linspace(start,hi,int(math.ceil(hi-start))+1)
    c=(t[1:]+t[:-1])*.5
    i=np.clip(np.searchsorted(d,c,side='right')-1,0,len(d)-2)
    xy=raw[:,:2]
    v=xy[i+1]-xy[i]
    q=xy[i]+v*((c-d[i])/(d[i+1]-d[i]))[:,None]
    return q,unit(v),raw[i,4].astype(int),np.diff(t)
def moct(its):
    records=[]; lines=[]
    for s in (its/'roads.jsonl').open():
        _,meta,wkb=json.loads(s)
        if meta[4]!='000' or meta[5]!='0' or meta[1] not in range(1,9):continue
        records.append(meta);lines.append(wkb)
    return records,g.from_wkb(lines)
def support(pts,dirs,names,lines,records):
    pa,ln=g.STRtree(lines).query(pts,predicate='dwithin',distance=7.)
    lines=lines[ln]
    d=g.line_locate_point(lines,pts[pa])
    length=g.length(lines)
    start=g.get_coordinates(g.line_interpolate_point(lines,np.maximum(0.,d-3.)))
    end=g.get_coordinates(g.line_interpolate_point(lines,np.minimum(length,d+3.)))
    dot=(dirs[pa]*unit(end-start)).sum(axis=1)
    sep=g.distance(pts[pa],lines)
    local=np.array([names[i]!='' and names[i]==records[k][2]for i,k in zip(pa,ln)])
    ok=(dot>=ANGLE)&(d>.03)&(length-d>.03)
    ix=np.full(len(pts),-1,int)
    for j in np.argsort(sep+(~local)*12.+(1.-dot)*5.):
        if ok[j] and ix[pa[j]]==-1:ix[pa[j]]=ln[j]
    named=np.array([z!=-1 and records[z][2]==nm and nm!=''for z,nm in zip(ix,names)])
    return ix,named

def run(its,source,cache,walk,output):
    spans=load(output/'Lane review.csv')
    _,arcs=graph(cache)
    tags=json.loads((cache/'matched.json').read_bytes())
    samples=[];sid=[];shape={};current=None
    for a,r in enumerate(spans):
        key=(int(r['origin']),int(r['destination']))
        if key!=current:
            current=key
            arr=np.loadtxt(source/f'Visitor-{key[0]:02}-{key[1]:02}.csv',delimiter=',',skiprows=1)
        result=measure(arr,float(r['start']),float(r['length']))
        samples.append(result)
        sid.append(np.full(len(result[2]),a))
    xy,dirs,eids,weight=map(np.concatenate,zip(*samples))
    ways=arcs['way'][eids].astype(int)
    names=[tags.get(str(i),{}).get('name','')for i in ways]
    pts=g.points(xy)
    records,lines=moct(its)
    refs,named=support(pts,dirs,names,lines,records)
    # Same-lane status is not inferred from a nearby crosswalk or yellow line.
    city={}
    for fname,within in [('A004_A',6.),('A005_A',5.),('marking',7.)]:
        shapes,data=read_index(walk/(fname+'.npz'))
        if fname.startswith('A00'):shapes=polygons(shapes)
        a,b=g.STRtree(shapes).query(pts,predicate='dwithin',distance=within)
        found=defaultdict(set)
        for i,j in zip(a,b):found[ways[i]].add(str(data['ids'][j]))
        city[fname]=found
    ids=np.concatenate(sid)
    def metres(mask):return round(float(weight[mask].sum()),1)
    def desc(use):
        return dict(length_m=metres(use),moct_aligned_m=metres(use&(refs>=0)),moct_named_m=metres(use&named),
                    moct_links=' | '.join(sorted({records[k][0]for k in refs[use] if k>=0})))
    groups=[]
    for i,r in enumerate(spans):
        use=ids==i
        ordered=list(dict.fromkeys(ways[use].tolist()))
        groups.append(dict(origin=int(r['origin']),destination=int(r['destination']),start_m=float(r['start']),
            near=r['road'],midpoint_way=r['way'],way_count=len(ordered),ways=' | '.join(map(str,ordered)),
            **desc(use),lat=r['lat'],lon=r['lon'],review=r['link']))
    table=[]
    for way in np.unique(ways):
        use=ways==way
        pivot=np.flatnonzero(use)[int(use.sum()//2)]
        lat,lon=coords(*xy[pivot])
        table.append(dict(way=int(way),name=names[pivot],spans=len(np.unique(ids[use])),
                **desc(use),**{key:' | '.join(sorted(values[way]))for key,values in city.items()},
                lat=lat,lon=lon,review=f'https://map.kakao.com/link/roadview/{lat},{lon}'))
    table.sort(key=lambda r:-r['length_m'])
    write(output/'Corridor spans.csv',groups)
    write(output/'Corridor ways.csv',table)
    stats=dict(archive=digest(its/'roads.jsonl'),spans=len(groups),multi_way=sum(r['way_count']>1 for r in groups),ways=len(table),
            length_m=metres(weight>0),moct_aligned_m=metres(refs>=0),moct_named_m=metres(named),
            note='Repeated route metres. Surface MOCT_LINK centre within 7 m, directed tangent within 20 degrees. Nearby A004, A005 and A058 features are context only.')
    (output/'Corridors.json').write_text(json.dumps(stats,indent=2)+'\n')
    print(stats)
    for a in table[:7]:print(a['way'],a['name'],a['length_m'],a['moct_aligned_m'],a['moct_named_m'])
if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    for key in ('its','source','cache','walk','output'):ap.add_argument('--'+key,type=Path,required=True)
    run(**vars(ap.parse_args()))
