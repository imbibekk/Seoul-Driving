"""Find candidate ground-level road centreline conflicts for visual Kakao checks.
Road directions sharing a vertex pair and way count once. A conflict in plan
view may be a valid covered passage. Do not use this list to delete buildings.
"""
import argparse
from collections import Counter
import csv
import itertools
import struct
from pathlib import Path
import numpy as np
import shapely as g
from pilot_city_model import AT,M,P,read,sha,lines,csvrows
from pilot_rules import graph
from pilot_reference import BASE,marker

def overlays():
    data=(M/'PilotFootprints.bin').read_bytes()
    assert sha(M/'PilotFootprints.bin')==read(P/'Footprints.json')['overlay_sha256']
    result={}
    offset=8
    for _ in range(struct.unpack_from('<i',data,4)[0]):
        x,y,i,_,*_,nr,nv,ni=struct.unpack_from('<4i4f3i',data,offset)
        offset+=44
        ends=np.frombuffer(data,'<i',nr,offset)
        v=np.frombuffer(data,'<f',nv*2,offset+4*nr).reshape(-1,2)
        result[f'{x}_{y}',i]=g.union_all([g.Polygon(part) for part in np.split(v,ends[:-1])]) if nr else None
        offset+=4*nr+8*nv+4*ni
    assert offset==len(data)
    spans=(M/'PilotSpans.bin').read_bytes()
    for k in range(8,len(spans),44):
        x,y,i=struct.unpack_from('<3i',spans,k)
        result[f'{x}_{y}',i]=None
    return result

def annotate(results):
    # A graph can store both travel directions. Match the original overlap
    # itself so a reversed graph edge is neither missed nor double counted.
    keys=('building_id','way','kakao','overlap_m')
    signature=lambda r:tuple(r[k] for k in keys)
    queue=list(csvrows(P/'YonseiReviewQueue.csv'))
    reviews=read(P/'StreetFits.json')['review']
    assert len(queue)==len(reviews)==127
    chart={signature(r):(n+1,reviews[n]['action']) for n,r in enumerate(queue)}
    matched=set()
    for r in results:
        key=signature(r)
        r['check']=''
        r['surface_review']=''
        if key not in chart:continue
        number,action=chart[key]
        assert number not in matched
        matched.add(number)
        r.update(status='reviewed in game',check=number,surface_review=action)
    assert len(matched)==127
    return results

def scan(atlas,net,out):
    assert sha(atlas/'blocks.jsonl')==read(P/'Footprints.json')['blocks_sha256']
    assert sha(net/'graph.bin')==read(P/'Rules.json')['graph_sha256']
    tagged=read(net/'matched.json')
    nodes,e=graph(net)
    excluded={int(i) for i,t in tagged.items() if any(t.get(k,'no')!='no'
              for k in ('bridge','tunnel','covered')) or t.get('layer','0')!='0'}
    active=np.flatnonzero(((e['flags']&(2|32|64|128))==0)&~np.isin(e['way'],list(excluded)))
    pairs=np.sort(np.column_stack((e['a'][active],e['b'][active])),axis=1)
    _,first=np.unique(np.column_stack((pairs,e['way'][active])),axis=0,return_index=True)
    active=active[first]
    shapes=g.linestrings(nodes['p'][pairs[first]])
    tree=g.STRtree(shapes)
    regions=read(AT/'Bounds.json')
    bounds=g.STRtree([g.Polygon(v['ring']).buffer(0) for v in regions])
    patch=overlays()
    passages=read(P/'StreetLevels.json')
    used={int(r['osm_way']) for r in csvrows(P/'Evidence.csv')}
    results=[]
    for t,group in itertools.groupby(lines(atlas/'blocks.jsonl'),key=lambda r:r[0]):
        rows=[];polys=[]
        for r in group:
            if r[4]==5:continue
            key=t,r[1]
            poly=patch[key] if key in patch else g.Polygon(*r[-2:])
            if poly is not None:polys.append(poly);rows.append(r)
        if not polys:continue
        polys=np.asarray(polys)
        bad=~g.is_valid(polys)
        polys[bad]=g.buffer(polys[bad],0)
        ii,jj=tree.query(polys,predicate='intersects')
        if not len(ii):continue
        cuts=g.intersection(polys[ii],shapes[jj])
        lengths=g.length(cuts)
        for k in np.flatnonzero(lengths>=1):
            r=rows[ii[k]];edge=active[jj[k]]
            mark=g.line_interpolate_point(shapes[jj[k]],g.line_locate_point(shapes[jj[k]],cuts[k].centroid))
            district=bounds.query(mark,predicate='intersects')
            if not len(district):continue
            way=str(e[edge]['way'])
            road=tagged.get(way,{}).get('name','')
            url=BASE+'map/'+marker('Check street',(mark.x,mark.y))
            def safe(s):return "'"+s if s.startswith(('=','+','-','@')) else s
            results.append(dict(district=regions[min(district)]['name'],building_id='b:'+t+':'+str(r[1]),
                tag=r[2],name=safe(r[7]),road=safe(road),edge=edge,way=way,overlap_m=round(float(lengths[k]),2),
                way_on_route=int(int(way) in used),status=('open in game' if 'b:'+t+':'+str(r[1]) in passages else 'needs review'),kakao=url))
    results.sort(key=lambda r:(r['district'],-r['overlap_m'],r['building_id'],r['edge']))
    annotate(results)
    with (out/'StreetChecks.csv').open('w',newline='',encoding='utf-8-sig') as f:
        writer=csv.DictWriter(f,list(results[0]))
        writer.writeheader();writer.writerows(results)
    print('Unique ground candidates examined',len(active),'pairs flagged',len(results),
          'buildings',len({r['building_id'] for r in results}),'districts',len(Counter(r['district'] for r in results)))
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for key in ('atlas','net','out'):p.add_argument(key,type=Path)
    a=p.parse_args()
    scan(a.atlas,a.net,a.out)
