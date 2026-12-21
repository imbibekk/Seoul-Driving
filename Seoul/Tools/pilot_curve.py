"""Fit the Sadang-ro bend over the tile seam near Soongsil University.

Run against the pre-curve graph with all ordinary registration applied.
A058_L is the only geometric source for the four continuous paint lines.
The approach under tree cover and the return to the old centreline are
estimates. The aerial checks are visual, not time-stamped ground truth.
"""
import argparse
import json
import math
from pathlib import Path

import numpy as np
import shapely as g

from connection_build import land
from pilot_curve_records import (ROAD,NODES,ARCS,LINES,STOP_IDS,FILE,RECORD,
                                 binary,nearest,scores,verified)
from pilot_fit import placement
from pilot_publish import staged
from pilot_records import rows,load,sha
from pilot_register import accepted
from pilot_rules import graph,METRO,OUTPUT
from pilot_stripes import FILES

# Positive offsets to the left in local east/south coordinates while travelling
# northwest. The seam is a displacement in X only. Approximate the bend by
# chords rather than placing both ends of a chord on the outside of a curve.
# On the approach the visible yellow line on 108283 runs between about 3.2 m
# and 4.9 m left of the old centre. Blend that observation into the divider.
OFFSETS=(1.85,2.2,3.05,4.93,6.06,7.13,None,7.95,7.76,6.46,3.14)
TILES=[(45,163),(45,164),(46,164),(46,165),(46,166),(46,167),(47,167),
       (47,168),(48,167),(48,168),(48,169),(49,169),(49,170),(49,171)]


def points(n):
    before=n['p'][list(NODES)]
    directions=np.diff(before,axis=0)
    directions/=np.linalg.norm(directions,axis=1)[:,None]
    forward=directions[:-1]+directions[1:]
    forward/=np.linalg.norm(forward,axis=1)[:,None]
    after=before.copy()
    for j,(t,z) in enumerate(zip(forward,OFFSETS,strict=True),1):
        if z is None:
            after[j,0]-=7.94
        else:
            after[j]+=z*t[::-1]*[1.,-1.]
    return before,after.astype('<f4').astype(float)


def obstacles(path):
    blocks=[]
    with path.open('rb') as f:
        for line in f:
            if line.split(b'"',2)[1] not in (b'-2_8',b'-2_9',b'-1_9',b'-1_8'):
                continue
            row=json.loads(line)
            blocks.append(g.Polygon(row[9],row[10] or []))
    return g.STRtree(blocks)


def build(cache,material,atlas,blocks,imagery):
    n,e=graph(cache)
    old=load(OUTPUT/'StreetAlignment.json')
    survey=load(OUTPUT.parent/'Field/Streets.json')['sources']
    lib=np.load(material)
    valid,meta=accepted(METRO,OUTPUT)
    if (lib['stamps'].tolist()!=[survey[k]for k in FILES] or
            not all(valid[k]for k in LINES) or sha(OUTPUT/'CurrentLines.csv')!=meta['csv_sha256'] or
            old['atlas_sha256']!=sha(atlas) or old['blocks_sha256']!=sha(blocks) or
            old['sha256']!=sha(METRO/'PilotAlignment.bin') or
            any((int(e[k]['a']),int(e[k]['b']),int(e[k]['way']),int(e[k]['lanes']))!=(a,b,ROAD,4)
                for a,b,k in zip(NODES,NODES[1:],ARCS))):
        raise ValueError('Use the original Sadang-ro road and paint editions')
    source={v['node']:v for v in old['updates']if v['node'] in NODES[1:-1]}
    if list(source)!=[51933]:
        raise ValueError('Changed prior fits')
    before,after=points(n)
    selected={}
    fresh=n['p'].copy()
    fresh[list(NODES)]=after
    for j,k in enumerate(NODES[1:-1],1):
        idx=np.flatnonzero((e['a']==k)|(e['b']==k))
        first,last=before[j].tolist(),after[j].tolist()
        ways=sorted(set(map(int,e['way'][idx])))
        if (any(e['flags'][idx]&(2|8|32|64|128)) or abs(land(first)-n['z'][k])>.01 or
                (t:=source.get(k)) and t['after']!=first):
            raise ValueError('Wrong prior surface '+str(k))
        selected[k]=dict(node=k,ways=ways,edges=idx.tolist(),before=first,after=last,
            height=[float(n['z'][k]),float(np.float32(land(last)))],
            moved_m=round(math.dist(first,last),5),
            kind=('seam' if k==51929 else 'survey' if j>=6 else 'transition'))
    # One vertex already has an ordinary adjustment. Bind its second small
    # displacement to the first overlay's output, using the same mesh offsets.
    rest={k:r for k,r in selected.items()if k not in source}
    if len(placement(rest,atlas))!=len(rest):
        raise ValueError('Incomplete mesh bindings')
    selected[51933]['mesh']=source[51933]['mesh']
    tree=obstacles(blocks)
    checks=[]
    for k in (*ARCS,108286):
        a,b=int(e[k]['a']),int(e[k]['b'])
        start,end=fresh[[a,b]]
        line=g.LineString([start,end])
        hit=tree.nearest(line)
        origin=n['p'][b]-n['p'][a]
        theta=math.atan2(abs((end-start)@(origin[::-1]*[-1.,1.])),(end-start)@origin)
        checks.append(dict(edge=k,way=int(e[k]['way']),length_m=round(line.length,3),
              building_m=round(line.distance(tree.geometries[hit]),3),
              grade=round(abs(land(start)-land(end))/line.length,6),rotation_deg=round(math.degrees(theta),4)))
    stops={}
    for row in rows(OUTPUT/'Origins.csv'):
        if row['id']in STOP_IDS:
            p=[float(row['x']),float(row['y'])]
            stops[row['id']]=[p,row['line'],round(nearest(p,after),4)]
    idx=np.r_[0,np.cumsum(lib['sizes'])]
    paint={}
    xy=lib['xy']
    for k in LINES:
        m,=np.flatnonzero(lib['lines'][:,2]==k)
        paint[str(k)]=xy[idx[m]:idx[m+1]].round(6).tolist()
    tiles=[f'19_{203000+y}_{447000+x}.jpg'for x,y in TILES]
    doc=dict(way=ROAD,name='사당로',nodes=list(NODES),before=before.tolist(),after=after.tolist(),
        edge_checks=checks,updates=list(selected.values()),paint=paint,stops=stops,
        register=sha(OUTPUT/'CurrentLines.csv'),base=sha(OUTPUT/'StreetAlignment.json'),
        images={s:sha(imagery/s)for s in tiles},source_graph=sha(cache/'graph.bin'),
        basis='Seoul OA-15537. Historical divider 169059, lane separator 169060 and margins 195704 / 169057. '
              'The old road centre, including ITS links 1190051901 and 1190051903, differs from the paint. '
              'VWorld z19 checked visually. Acquisition date unknown. The southern transition and road width '
              'are estimates. Bus pins corroborate sides only. Terrain height resampled.')
    doc['scores']=scores(doc)
    with staged(OUTPUT,METRO,[RECORD],[FILE]) as (data,metro):
        dest=metro/FILE
        dest.write_bytes(binary(doc))
        doc['binary']=sha(dest)
        (data/RECORD).write_text(json.dumps(doc,ensure_ascii=False,indent=1)+'\n')
        verified(data,file=dest,evidence=OUTPUT)
    print('Sadang-ro changes',len(selected),'divider samples, signed and absolute errors',doc['scores']['169059'])


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for arg in ('cache','material','atlas','blocks','imagery'):
        p.add_argument(arg,type=Path)
    build(**vars(p.parse_args()))

