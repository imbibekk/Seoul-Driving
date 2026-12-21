"""Screen one-way ramps against the full network, including late tunnel and junction passes.
Coordinates near a road do not identify a connection. Require the source node ID.
The list is a review queue. Selection for the game requires a separate check.
"""
from pathlib import Path
from collections import defaultdict,Counter
import argparse,csv,json,math
import numpy as np
import shapely as g
from connection_build import land
from pilot_rules import graph,classify,EXCLUDED,UNCERTAIN
from pilot_links import boundary
from pilot_seoripul import need
from pilot_visitor_lanes import Survey,unit,digest
from footway_source import read_index,polygons
from pilot_visitor_corridors import moct

def rows(p):
    with p.open() as stream:
        for l in stream:yield json.loads(l)

def excluded(t):
    if set(t).intersection({'width:carriageway','width','maxheight','maxwidth','maxwidth:physical',
            'motor_vehicle:conditional','motorcar:conditional','access:conditional','vehicle:conditional',
            'oneway:motor_vehicle','oneway:motorcar','construction','barrier'}):return True
    if any(t.get(k,'yes') not in ('yes','permissive','designated')for k in ('motorcar','vehicle','access','motor_vehicle')):return True
    if t.get('oneway')!='yes' or t.get('layer','0')!='0':return True
    if any(t.get(k,'no')!='no'for k in ('tunnel','covered','bridge')):return True
    return False

def scan(cache,source,official,hd,manifest,walk,tags,out):
    n,e=graph(source)
    links=json.loads(tags.read_bytes())
    base=json.loads((cache/'tags.json').read_bytes())
    need(base['pbf_sha256']==links['pbf'],'The car tags belong to another city extract')
    links={int(i):v for i,v in links['links'].items() if v[2]['highway'].endswith('_link')}
    known=set(e['way'].tolist())
    barred={k for pp in base['barriers'].values() for k in pp[3]}
    limited={k for _,_,members,_,_ in base['turns'] for role,kind,k in members if kind=='w'}
    border=boundary()
    missing={}
    levels=Counter()
    flagged=barred|limited
    for k,t,q in rows(cache/'ways.jsonl'):
        if k not in links:continue
        levels['total']+=1
        if k in known:levels['represented']+=1;continue
        if k in flagged or excluded(links[k][2]) or classify(t)&(EXCLUDED|UNCERTAIN):
            levels['restricted_or_structural']+=1;continue
        path=g.LineString(q)
        if not border.contains(path) or path.length<2. or path.length>950.:levels['outside_or_length']+=1;continue
        if len(q)!=len(links[k][1]) or len(q)!=len(set(links[k][1])):levels['incomplete']+=1;continue
        missing[k]=(t,q,path)
    refs={r for k in missing for r in links[k][1]}
    joins=defaultdict(set)
    for k,seq in rows(cache/'refs.jsonl'):
        if k not in known:continue
        for v in seq:
            if v in refs:joins[v].add(k)
    selections=set().union(*joins.values())
    adjacent=defaultdict(set)
    for i in np.flatnonzero(np.isin(e['way'],list(selections))):
        v=e[i]
        for j in (int(v['a']),int(v['b'])):adjacent[j].add(int(v['way']))
    nodes=g.STRtree(g.points(n['p']))
    frame,r=read_index(walk/'roads.npz')
    mapped=defaultdict(list)
    for i,k in enumerate(r['way']):
        if int(k) in missing:mapped[int(k)].append(i)
    cover,other=read_index(walk/'blocks.npz')
    cover=polygons(cover)
    blocks=g.STRtree(cover)
    survey=Survey(hd,manifest)
    codes,roads=moct(official)
    roadIndex=g.STRtree(roads)
    result=[]
    for k in sorted(missing):
        t,q,path=missing[k]
        date,seq,extra=links[k]
        def tie(r,p):
            if not joins[r]:return -1
            options=[int(i) for i in nodes.query(g.Point(p),predicate='dwithin',distance=.026)
                if adjacent[i]&joins[r] and abs(n['z'][i]-float(land(np.array(p))))<.20]
            return options[0] if len(options)==1 else -2
        a,b=tie(seq[0],q[0]),tie(seq[-1],q[-1])
        cross=sum(bool(joins[v])for v in seq[1:-1])
        parts=mapped[k]
        mesh=' '.join('%s/%d'%(r['tile'][j],r['order'][j]) for j in parts)
        label=','.join(sorted(set('%d/%.2f'%(r['lanes'][j],r['width'][j]) for j in parts)))
        gap=float(g.hausdorff_distance(path,g.union_all(frame[parts]),densify=.2)) if parts else 999.
        if not math.isfinite(gap):gap=999.
        sid=sorted(set(joins[seq[0]]|joins[seq[-1]]))
        locked=bool(flagged.intersection(sid))
        hits=blocks.query(path.buffer(1.64,cap_style='flat'),predicate='intersects')
        why='screened'
        if min(a,b)<0 or a==b:why='endpoint'
        elif locked:why='inspect connected turn or barrier'
        elif cross:why='intermediate junction'
        elif gap>.035:why='mesh gap'
        elif len(hits):why='building'
        elif min(np.linalg.norm(np.diff(q,axis=0),axis=1))<.16:why='short segment'
        steps=math.ceil(path.length)
        d=(np.arange(steps)+.5)*path.length/steps
        def at(s):return g.get_coordinates(g.line_interpolate_point(path,s))
        axis=unit(at(d+.39)-at(d-.39))
        pts=at(d)
        try:sep,_=survey.check(pts,axis)
        except ValueError as ex:
            if 'coverage' not in str(ex):raise
            survey.used.intersection_update(survey.present)
            sep=np.array([np.inf]*len(d))
        mx=float(sep.max())
        if why=='screened' and mx>=5.:why='direction survey'
        near=set()
        if why in ('endpoint','screened') and mx<5.:
            # MOCT_LINK gives corridor context. It can also identify a
            # parallel road, so never infer a turn or vertical level here.
            near={codes[i][0] for i in roadIndex.query(path,predicate='dwithin',distance=6.)}
        mid=path.interpolate(.5,normalized=True)
        result.append(dict(way=k,road=t['highway'],x=round(mid.x,2),y=round(mid.y,2),
            start=a,end=b,metres=round(path.length,3),cross=cross,mesh=mesh,widths=label,
            tagged=extra.get('lanes',''),mesh_gap_m=round(gap,3),conflicts=len(hits),review=why,
            a2_samples=len(sep),a2_5m=int((sep<5.).sum()),a2_max=round(mx,3) if np.isfinite(mx)else '',
            date=date,nearby_its=" ".join(sorted(near)),from_ways=' '.join(map(str,sorted(joins[seq[0]]))),to_ways=' '.join(map(str,sorted(joins[seq[-1]])))))
    # Do the same test for a short chain of incomplete ways. No joining by distance.
    # The second-stage builder still checks access, turning movements, direction
    # on each arm and the effective mesh at both ends.
    paths=[];start_at=defaultdict(list);end_at=set()
    for item in result:
        if item['review'] not in ('endpoint','screened') or item['mesh_gap_m']>.035 or item['cross'] or item['conflicts']:continue
        if item['a2_samples']!=item['a2_5m']:continue
        k=item['way'];seq=links[k][1]
        start_at[seq[0]].append(k)
        if item['start']>=0:end_at.add(seq[0])
        if item['end']>=0:end_at.add(seq[-1])
    for start in sorted(end_at):
        pending=[(start,())];seen={start}
        while pending:
            at,path=pending.pop(0)
            if len(path)==7:continue
            for k in start_at[at]:
                dest=links[k][1][-1]
                if dest in seen:continue
                seen.add(dest)
                trail=path+(k,)
                if dest in end_at:
                    if len(trail)>1:paths.append(list(trail))
                    continue
                pending.append((dest,trail))
    out.mkdir(exist_ok=True,parents=True)
    with (out/'Ramp screen.csv').open('w',encoding='utf-8-sig',newline='')as f:
        w=csv.DictWriter(f,fieldnames=result[0].keys());w.writeheader();w.writerows(result)
    groups=Counter(v['review'] for v in result)
    summary=dict(checked=dict(levels),chains=paths,candidates=len(result),disposition=groups,graph=digest(source/'graph.bin'),
                 osm=base['pbf_sha256'],links=digest(tags))
    need(sum(levels.values())-levels['total']+len(result)==levels['total'],'Nonexclusive inventory')
    (out/'Ramp screen.json').write_text(json.dumps(summary,indent=2)+'\n')
    print(levels,len(result),groups)

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    for name in ('cache','source','official','hd','manifest','walk','tags','out'):parser.add_argument(name,type=Path)
    scan(**vars(parser.parse_args()))
