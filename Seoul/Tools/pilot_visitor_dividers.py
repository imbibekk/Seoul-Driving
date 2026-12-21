"""Validate dashed yellow centre lines against B2, city records and the game.
Regular intervals are derived from the current two-lane road mesh. Do not
import old polyline lengths, media or coordinates from a map viewer.
"""
from pathlib import Path
import numpy as np
import json,math,argparse,hashlib,struct
import shapely as g
from collections import defaultdict
from footway_roads import Streets
from footway_source import read_index
from field_base import metres,district,regions
from pilot_visitor_lanes import PIN as SOURCE_COMMIT,digest,coords,write,graph,kinds
from pilot_visitor_paint import csvrows,boulevard
def load_markings(hd,manifest):
    info=json.loads(manifest.read_bytes())
    if info['revision']!=SOURCE_COMMIT:raise ValueError('HD revision')
    o=info['origin']
    scale=np.abs(metres)/[o['kx'],o['kz']]
    origin=np.array([o['lon']-126.977,o['lat']-37.574])*metres
    rows=[]
    for key,sig in sorted(info['used_tile_hashes'].items()):
        raw=(hd/(key+'.bin')).read_bytes()
        if raw[:4]!=b'HDR1'or hashlib.sha256(raw).hexdigest()!=sig:raise ValueError('schema')
        n=np.frombuffer(raw,offset=4,count=6,dtype='<u4')
        if len(raw)!=28+2*int(n@[4,3,5,5,6,6]):raise ValueError('HD counts')
        if n[5]==0:continue
        chunk=np.frombuffer(raw,offset=len(raw)-12*int(n[5]),dtype='<i2').reshape(-1,6).astype(float)
        tile=np.array([int(v) for v in key.split('_')])*2000.
        for m in [0,2]:
            sl=slice(m,m+2)
            chunk[:,sl]=origin+(tile+.1*chunk[:,sl])*scale
        rows.append(chunk)
    return np.vstack(rows)

def statuses(db):
    data=(db/'PilotStripes.bin').read_bytes()
    tag,n=struct.unpack_from('<ii',data)
    assert tag==0x314e494c and len(data)==8+n
    return np.frombuffer(data[8:],dtype='u1')

def local_tangent(lines,pts):
    centres=g.line_locate_point(lines,pts)
    before=g.line_interpolate_point(lines,np.maximum(0,centres-.8))
    after=g.line_interpolate_point(lines,centres+.8)
    u=g.get_coordinates(after)-g.get_coordinates(before)
    return u/np.maximum(.00001,np.linalg.norm(u,axis=1,keepdims=True))

def correspond(tree,pts,ux,limit):
    i,j=tree.query(pts,predicate='dwithin',distance=limit)
    if not len(i):return np.zeros(len(pts),int)-1
    along=np.abs(np.sum(local_tangent(tree.geometries[j],pts[i])*ux[i],axis=1))
    side=g.distance(pts[i],tree.geometries[j])
    order=np.lexsort((j,side+16*(1-along),i))
    use=order[along[order]>.978]
    first,n=np.unique(i[use],return_index=True)
    choice=np.full(len(pts),-1)
    choice[first]=j[use[n]]
    return choice

def audit(project,hd,manifest,cache,walk,output):
    output.mkdir(parents=True,exist_ok=True)
    db=project/'Content/Metro'
    lines=load_markings(hd,manifest)
    B2=lines[lines[:,4]==501]
    dash=B2[B2[:,5]==112]
    solid=B2[B2[:,5]!=112]
    matches=g.STRtree(g.linestrings(dash[:,:4].reshape((-1,2,2))))
    avoid=g.STRtree(g.linestrings(solid[:,:4].reshape((-1,2,2))))
    tg,attr=read_index(walk/'marking.npz')
    state=statuses(db)
    status=state[attr['ids']]
    use=(attr['kinds']==1)&(attr['styles']==2)&np.isin(status,[1,2,7])
    # Status 7 still has current ID, operation, ground, style and history,
    # but its registered length conflicts with the historical geometry.
    # B2 determines the style interval. Never restore a full old line.
    index=g.STRtree(tg[use])
    ids=attr['ids'][use]
    other=g.STRtree(tg[(attr['kinds']==1)&(attr['styles']!=2)&np.isin(status,[1,2,7])])
    ref=project/'Reference/Pilot'
    current={int(x['shape']):x for x in csvrows(ref/'CurrentLines.csv') if x['kind']=='1' and x['style']=='2'}
    r=Streets(walk)
    tags=json.loads((cache/'matched.json').read_bytes())
    nodes,roads=graph(cache)
    elevated=kinds(roads,tags)>0
    grade=g.STRtree(g.linestrings(nodes['p'][np.stack([roads['a'][elevated],roads['b'][elevated]],axis=1)]))
    reserved=set(json.loads((ref/'StreetFits.json').read_bytes())['streets'])
    plans=boulevard(db)
    cuts=defaultdict(list)
    for cut in csvrows(output/'CrosswalkPaint.csv'):
        cuts[(int(cut['tx']),int(cut['ty']),int(cut['road']))].append((float(cut['start']),float(cut['end'])))
    # Require an additional independent visual check if there is no matching
    # A058 segment. Limit that exception to the observed approach, row 15613.
    site=next(x for x in csvrows(output/'HumpFits.csv')if int(x['row'])==15613)
    centre=g.Point(float(site['x']),float(site['y']))
    results=[]
    idx=np.unique(r.index.query(matches.geometries,predicate='dwithin',distance=1.4)[1])
    print('near B2',len(idx),flush=True)
    for j in idx:
        if r.flags[j]&(1|2|8|32|64|128) or r.blocked[j] or r.lanes[j]!=2 or not 5.1<=r.width[j]<=8.6:continue
        way=str(r.way[j]);t=tags.get(way,{})
        if (t.get('bridge','no')!='no' or t.get('tunnel','no')!='no' or t.get('covered','no')!='no' or
            t.get('layer','0')!='0' or t.get('junction')in ('roundabout','circular')):continue
        tile=r.tile[j];tx,ty=map(int,tile.split('_'));road=int(r.order[j])
        if f'r:{tile}:{road}'in reserved:continue
        geom=r.lines[j]
        total,runs=plans[tile,road]
        if abs(geom.length-total)>.10 or not geom.is_simple or not runs:continue
        stations=np.linspace(0,total,int(np.ceil(total/.75))+1)
        pts=g.line_interpolate_point(geom,stations)
        tangent=local_tangent(geom,pts)
        b2=correspond(matches,pts,tangent,1.20)
        tgis=correspond(index,pts,tangent,1.20)
        visual=(g.distance(pts,centre)<=17.)&(way==site['way'])
        eligible=(b2>=0)&((tgis>=0)|visual)
        for tree,distance in [(avoid,1.85),(other,1.85),(grade,9.)]:
            eligible[tree.query(pts,predicate='dwithin',distance=distance)[0]]=False
        real_range=np.zeros(len(pts),bool)
        for a,b in runs:real_range|=(stations>=a+.35)&(stations<=b-.35)
        for a,b in cuts[tx,ty,road]:real_range&=(stations<a-.20)|(stations>b+.20)
        eligible&=real_range
        ids_for_point=np.where(tgis>=0,ids[tgis],-1)
        kept=np.flatnonzero(eligible)
        for run in np.split(kept,np.nonzero(np.diff(kept)>1)[0]+1):
            if len(run)<2 or stations[run[-1]]-stations[run[0]]<10.8:continue
            a,b=stations[run[0]],stations[run[-1]]
            tglist=sorted(set(int(q)for q in ids_for_point[run]if q>=0))
            if any(i not in current for i in tglist):raise ValueError(tglist)
            mid=g.line_interpolate_point(geom,.5*(a+b));gu=int(district(np.array([mid.coords[0]]))[0])
            if gu<0:continue
            lat,lon=coords(*mid.coords[0])
            max_gap=float(g.distance(pts[run],matches.geometries[b2[run]]).max())
            results.append(dict(tx=tx,ty=ty,road=road,total=round(total,4),start=round(a,4),end=round(b,4),
                way=int(way),street=r.name[j],district=regions[gu]['name'],lines=' '.join(str(i)for i in tglist),
                survey=' '.join(current[i]['id']for i in tglist),length_conflict=int(any(state[i]==7 for i in tglist)),
                max_B2_gap_m=round(max_gap,3),B2_samples=len(run),hump_check=15613 if np.any(tgis[run]<0)else 0,
                lat=lat,lon=lon,review=f'https://map.kakao.com/link/roadview/{lat},{lon}'))
    results.sort(key=lambda d:(d['tx'],d['ty'],d['road'],d['start']))
    if not results:raise ValueError('No matching divider')
    write(output/'DashedYellow.csv',results)
    print('intervals',len(results),'districts',len(set(r['district']for r in results)),'ways',len(set(r['way'] for r in results)),'metres',sum(r['end']-r['start']for r in results))
    for row in results:
        if row['way']==37401407:print(*(row[k]for k in 'tx ty road start end lines length_conflict hump_check'.split()))
    content=['// Generated by Tools/pilot_visitor_dividers.py. East and south in m.','namespace SeoulDividers {',
        'struct Dash {int tx,ty,road; double total,start,end;};','inline constexpr Dash dashes[]={']
    for r0 in results:content.append(' {'+','.join(str(r0[i])for i in 'tx ty road total start end'.split())+'},')
    content+=['};','}']
    (output/'MetroVisitorDashes.inl').write_text('\n'.join(content)+'\n')
    info=dict(revision=SOURCE_COMMIT,source='NGII B2 kind 501 type 112, Seoul Metropolitan Government OA-15537 and active ID registry',
        note='B2 and A058 set the pattern. Existing measured paint takes precedence. Coordinates follow the two-lane mesh. Dashes use the same 9 m repeat as other surveyed lines. Row 15613 uses a visual check of the road and the NGII survey in place of A058. No line is taken from an image.',
        inputs={p.name:digest(p)for p in [walk/'roads.npz',walk/'marking.npz',db/'PilotStripes.bin',ref/'CurrentLines.csv',manifest,cache/'graph.bin',output/'HumpFits.csv',output/'CrosswalkPaint.csv']},
        segments=len(results),ways=len(set(r['way']for r in results)),districts=len(set(r['district']for r in results)),samples=sum(r['B2_samples']for r in results))
    (output/'DashedYellow.json').write_text(json.dumps(info,indent=2)+'\n')
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for key in 'project hd manifest cache walk output'.split():p.add_argument('--'+key,type=Path,required=True)
    audit(**vars(p.parse_args()))
