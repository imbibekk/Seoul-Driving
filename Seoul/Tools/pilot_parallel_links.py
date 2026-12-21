"""Review one-way sections where the first import selected a narrower ITS link.

Run after pilot_narrow.py with its original graph, the same national extract
and the rendered road index. Do not replace a main road by an adjacent slip
lane, or transfer a tunnel's count to the street above it.
"""
from pathlib import Path
from collections import defaultdict
import argparse
import json
import math
import struct

import numpy as np
import shapely as g

from pilot_rules import graph, OUTPUT, METRO, digest
from pilot_publish import staged
from pilot_width_records import MERGE, merge_bytes, verify
from pilot_records import rows, load


# VWorld map references only. Imagery is neither bundled nor streamed.
DECISIONS = {
    620357094: ("restore", "Northbound bridge exit. Three through lanes continue beside a separate one-lane ramp. The first import used the ramp count on the main road.", [(447001,203067),(447001,203068),(447000,203067)]),
    560609924: ("hold", "Parallel surface carriageway and three-lane structure. The preferred link changes within this fragment. Recheck the vertical separation before editing.", [(447076,203197),(447077,203197),(447078,203197),(447079,203197)]),
    218915133: ("hold", "Westbound surface approach beside a portal. The two-lane candidate belongs to the underpass.", [(447084,203041),(447085,203041)]),
    175357583: ("hold", "Different road levels. Explicit two-lane tag and same-direction tunnel record take precedence over the four-lane surface candidate.", []),
    183521234: ("hold", "Opposite side of the same tunnel. Do not borrow the surface road's four lanes.", []),
    469332626: ("hold", "Parallel structures and a barrier. The conflicting probe is on a raised link. No single count is justified for the whole section.", [(447035,203127)]),
    517019675: ("hold", "The elevated link runs beside a lower approach. Two local matches do not establish the count over the whole section.", [(446978,203031)]),
}


def sweep(cache, nodes, edges):
    survey=OUTPUT.parent/'Survey'/'Roads.json'
    changes=[v for v in load(survey) if v['oneway'] and v['new'][1]<v['old'][1] and 'ITS lanes' in v['why']]
    wanted={v['way'] for v in changes}
    anchors=defaultdict(list)
    for k in np.flatnonzero(np.isin(edges['way'],list(wanted))).tolist():
        anchors[int(edges[k]['way'])].append(k)
    proof=load(cache/'lanes.json')
    if any(digest(cache/f)!=h for f,h in proof['inputs'].items()):
        raise ValueError('Lane comparisons require the original graph and names')
    used={int(r['edge']) for r in rows(OUTPUT/'Evidence.csv')}
    items=[]
    for v in changes:
        key=v['way']
        hits=[]
        for k in anchors[key]:
            m=proof['by_edge'].get(str(k),{})
            if (int(edges[k]['lanes'])==v['new'][1] and m.get('national')==v['old'][1]):
                hits.append(dict(edge=k,links=m['links'],type=m['road_types'],probes=m['checked'],
                                 used=k in used))
        if hits:
            decision,reason,images=DECISIONS[key]
            items.append(dict(way=key,road=v['name'],tile=v['tile'],index=v['index'],
                    imported=v['new'][1],before=v['old'][1],used=any(t['used'] for t in hits),
                    hits=hits,initial=[r[0] for r in v['links']],decision=decision,reason=reason,
                    vworld_zxy=[[19,x,y] for x,y in images]))
    if len(changes)!=105 or len(items)!=7 or {i['way'] for i in items}!=DECISIONS.keys():
        raise ValueError('Review the national one-way count discrepancies')
    return dict(checked=len(changes),cases=items,survey=digest(survey),national=proof['source_sha'],
                graph=proof['inputs']['graph.bin'],comparison=digest(cache/'lanes.json'),
                scoped=sum(r['used'] for r in items),
                method='Scan every one-way reduction from ITS. Compare edges of the same way and imported count with the former count at four or more directed probes. Used denotes the reference itinerary snapshot before this repair.',
                images='VWorld visual review only. Capture dates unknown. Lane widths are model estimates.')


def measure(nodes, edges, atlas, roads, audit):
    if digest(roads)!=audit['national']:
        raise ValueError('Different MOCT_LINK geometry')
    shape={}
    codes={'1130010400':3,'1130042400':1,'1130044500':4}
    for line in roads.open():
        if '서강로' not in line:
            continue
        _,rec,wkb=json.loads(line)
        if rec[0] not in codes:
            continue
        if rec[1]!=codes[rec[0]] or rec[2]!='서강로' or rec[5]!='0' or rec[0] in shape:
            raise ValueError('Changed national merge records')
        shape[rec[0]]=g.from_wkb(wkb)
    if set(shape)!=codes.keys():
        raise ValueError('Missing national link')
    candidate,=[json.loads(line) for line in atlas.open() if line.startswith('["-5_3",117,')]
    if candidate[2:9]!=[620357094,3.2,1,50,12,'primary','서강로'] or len(candidate[-1])!=3:
        raise ValueError('Wrong main carriageway')
    coords=np.asarray(candidate[-1])
    for i,(k,a,b) in enumerate(MERGE['arcs']):
        v=edges[k]
        if ((int(v['a']),int(v['b']),int(v['way']),int(v['lanes']),int(v['flags']))!=(a,b,620357094,1,28)
            or abs(float(v['width'])-3.2)>.001
            or np.max(np.abs(nodes['p'][[a,b]]-coords[i:i+2]))>.012):
            raise ValueError('Road mesh or bridge exit changed')
    for k,way,count in ((190753,338588827,3),(191241,474327641,1),(190116,620357094,4),
                        (190071,474327641,4),(190072,479986149,4)):
        if (int(edges[k]['way']),int(edges[k]['lanes']))!=(way,count):
            raise ValueError('Unexpected neighbour at the merge')
    if (edges[190753]['b']!=93716 or edges[190116]['a']!=93276 or
        edges[190116]['b']!=edges[190071]['b'] or edges[190071]['b']!=edges[190072]['a']):
        raise ValueError('Main road and feeder no longer meet at this node')
    line=g.LineString(coords)
    # Approach probes stop before the two national links join each other.
    distances=np.arange(.05,.90,.10)*line.length
    points=g.line_interpolate_point(line,distances)
    gap=lambda code:np.round(g.distance(points,shape[code]),3).tolist()
    main,ramp=gap('1130010400'),gap('1130042400')
    if (max(main)>1.8 or min(ramp[:4])<4. or
        any(a>=b for a,b in zip(main[:6],ramp[:6])) or
        any(math.dist(shape[k].coords[-1],shape['1130044500'].coords[0])>.05
            for k in ('1130010400','1130042400'))):
        raise ValueError('The parallel ramp and bridge approach need fresh review')
    return dict(links=codes,along_m=np.round(distances,3).tolist(),main_m=main,ramp_m=ramp,
                length_m=round(line.length,3),bridge=190753,ramp=191241,exit=190072)


def build(cache,atlas,roads):
    book=load(OUTPUT/'Restriping.json')
    if 'parallel' in book or digest(atlas)!=book['atlas']:
        raise ValueError('Start after the narrow-street pass, using its road index')
    verify(OUTPUT)
    nodes,edges=graph(cache)
    audit=sweep(cache,nodes,edges)
    audit['surveyed']=measure(nodes,edges,atlas,roads,audit)
    audit['previous']=book['after_sha']
    book['parallel']=audit
    if set(MERGE['edges']).intersection(k for s in book['selected'] for k in s['edges']):
        raise ValueError('Overlapping section adjustments')
    book['selected'].append(MERGE)
    book['sections']+=1
    book['links']+=len(MERGE['arcs'])
    book['bases'][MERGE['basis']]=1
    raw=bytearray((METRO/'PilotLanes.bin').read_bytes())
    raw.extend(merge_bytes())
    struct.pack_into('<2I',raw,8,book['sections'],book['links'])
    with staged(OUTPUT,METRO,['Restriping.json'],['PilotLanes.bin'],['CurrentLines.csv','NarrowStreets.json']) as (ref,metro):
        target=metro/'PilotLanes.bin'
        target.write_bytes(raw)
        book['after_sha']=digest(target)
        (ref/'Restriping.json').write_text(json.dumps(book,ensure_ascii=False,separators=(',',':'))+'\n')
        verify(ref)
    print(audit['checked'],len(audit['cases']),audit['scoped'],audit['surveyed'])


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for key in ('cache','atlas','roads'):
        p.add_argument(key,type=Path)
    a=p.parse_args()
    build(a.cache,a.atlas,a.roads)

