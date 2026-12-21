"""Check projected bus departures beyond the last playable stop.

The old drawing extended the stop tangent for 39 metres. At bends it can
cross the centre of a two-way street. Require an unambiguous, level road
and the following Seoul BIS section before modelling the continuation.
"""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path

import numpy as np
import shapely as g

from pilot_bus_records import calls,originals,sources,verify,encode
from pilot_records import load,sha
from pilot_rules import METRO,OUTPUT,graph


def tie(points,trend,continuation,edges,table,start,axes,lengths,index):
    """Only a single supported segment. Do not approximate a fork, turn or overpass."""
    options=[]
    if continuation.length<26.:
        return
    for j in index.query(g.Point(points[-1]),predicate='dwithin',distance=5.):
        edge=int(edges[j])
        direction=axes[j]
        normal=direction[::-1]*[-1.,1.]
        if direction@trend<.956:
            continue
        station=(points-start[j])@direction
        if station.min()<-1.5 or station.max()>lengths[j]+.25:
            continue
        lateral=(points-start[j])@normal
        goal=float(table[edge]['width'])*.25
        if (not -2.1<lateral[-1]<.2 or not 1.15<lateral[0]<goal+.85
                or max(np.diff(lateral))>.04 or max(abs(lateral-goal))>3.6):
            continue
        at=continuation.project(g.Point(points[len(points)//2]))
        distances=np.linspace(max(0.,at-9.),min(at+9.,continuation.length),5)
        actual=g.get_coordinates(g.line_interpolate_point(continuation,distances))
        delta=np.diff(actual,axis=0)
        norms=np.linalg.norm(delta,axis=1)
        if norms.min()<1. or np.ptp(distances)<10.:
            continue
        dot=float(np.min((delta/norms[:,None])@direction))
        gap=float(np.max(np.abs((actual-start[j])@normal)))
        if dot<.978 or gap>8.:
            continue
        options.append((edge,lateral,goal,normal,dot,gap))
    if len(options)==1:
        return options[0]


def locate(cache):
    nodes,table=graph(cache)
    if sha(cache/'graph.bin')!=load(OUTPUT/'Rules.json')['graph_sha256']:
        raise ValueError('Rebuild the current graph first')
    labels=load(cache/'matched.json')
    hazards=(METRO/'PilotTraffic.bin').read_bytes()
    flags=table['flags']
    edges=np.flatnonzero(((flags&(8|2|32|64|128))==0)&(table['lanes']==2)&
                         (table['width']>=5.96)&(table['width']<=7.6))
    start=nodes['p'][table['a'][edges]]
    end=nodes['p'][table['b'][edges]]
    lengths=np.linalg.norm(end-start,axis=1)
    axes=(end-start)/lengths[:,None]
    index=g.STRtree(g.linestrings(np.stack([start,end],1)))
    notes=Counter()
    trips=[]
    links={(route,seq):(node,leg,kind,section,np.frombuffer(coords,'<f4').reshape(-1,2))
           for route,seq,node,leg,kind,section,coords in calls(METRO)}
    for i,label,source,a,b,controls in originals(METRO):
        notes['original_legs']+=1
        route,_,seq,_,dest=map(int,label[:5])
        first=links.get((route,seq))
        nxt=links.get((route,seq+1))
        if (not first or not nxt or first[1]!=i or first[2]&24 or nxt[2]&24 or
                len(first[-1])<2 or len(nxt[-1])<2 or nxt[0]!=dest or
                np.linalg.norm(first[-1][-1]-nxt[-1][0])>5.):
            continue
        notes['adjacent_sections']+=1
        path=np.frombuffer(source,'<f4').reshape(-1,2).astype(float)
        dist=np.r_[0.,np.linalg.norm(np.diff(path,axis=0),axis=1).cumsum()]
        begin=int(np.searchsorted(dist,b+8.))
        if (not 6<=len(path)-begin<=48 or not begin or dist[begin-1]<b+5.
                or any(s-b>=5 for s,_,_ in controls)):
            continue
        pts=path[begin:]
        delta=pts[-1]-pts[0]
        if np.linalg.norm(delta)<9.:
            continue
        notes['assessed']+=1
        candidate=tie(pts,delta/np.linalg.norm(delta),g.LineString(nxt[-1]),
                      edges,table,start,axes,lengths,index)
        if candidate is None:
            continue
        k,lat,goal,normal,dot,gap=candidate
        if hazards[k]:
            continue
        # Preserve the bus bay, stop phase, ticketing, signs, door position
        # and every downstream signal. Ease back into the mapped right lane.
        s=dist[begin:]-dist[begin-1]
        blend=np.minimum(1.,s/5.)
        result=pts+normal*((goal-lat)*blend*(2.-blend))[:,None]
        road=table[k]
        way=int(road['way'])
        clearance=(result-nodes['p'][road['a']])@normal
        if clearance.min()<1.32 or clearance.max()>goal*2-1.32:
            raise ValueError('Bus centre outside the usable lane')
        trips.append(dict(leg=i,route=route,line=label[1],sequence=seq,stop_id=dest,stop=label[8],
            section=nxt[3],trace_sha256=hashlib.sha256(nxt[-1].tobytes()).hexdigest(),
            edge=k,way=way,road=labels[str(way)].get('name',''),direction=round(dot,6),
            max_trace_offset_m=round(gap,3),vertices=len(path),first=begin,
            before=pts.round(5).tolist(),after=result.round(5).tolist(),
            old_min_side_m=round(float(lat.min()),3),new_min_side_m=round(float(clearance.min()),3),
            from_stop_m=round(float(dist[begin]-b),3),max_change_m=round(float(max(abs(lat-clearance))),3)))
    notes.update(dict(adjusted=len(trips),roads=len({v['way'] for v in trips})))
    blob=encode(trips)
    doc=dict(sources=sources(OUTPUT),counts=dict(notes),services=trips,
             sha256=hashlib.sha256(blob).hexdigest(),
             method='Seoul OA-1095 and T-Data BIS stop order and outgoing trace, checked against the game road. '
                    'The lane centre after drop-off is modelled. Signed distances increase to the right. '
                    'No measured bus positions are implied.')
    (METRO/'PilotCoaches.bin').write_bytes(blob)
    (OUTPUT/'BusAlignment.json').write_text(json.dumps(doc,indent=1,ensure_ascii=False)+'\n')
    verify(OUTPUT)
    print(dict(notes))


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('cache',type=Path)
    locate(cli.parse_args().cache)

