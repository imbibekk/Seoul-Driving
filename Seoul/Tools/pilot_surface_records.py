"""Game bridge crossings observed between consecutive samples on the under-road.

Bridge and lower ids use the undirected audit pair. The fourth value is
the directed road the driving controller actually used. All distances
are estimated from game geometry. They are not clearance certifications.
"""
from __future__ import annotations
from collections import defaultdict
import json
import math
import zlib

from pilot_deck_records import REVIEW_METRES
from pilot_records import sha, load, rows

TABLE = 'SurfacePasses.z'
INDEX = 'SurfacePasses.json'


def sources(data, out):
    return dict(positions=sha(out/'Positions.json'), crossings=sha(data/'Decks.csv'),
                inventory=sha(data/'NationalBridges.json'),
                directions=sha(data/'DeckDirections.csv'), layers=sha(data/'BridgePairs.json'),
                roads=sha(data/'Evidence.csv'),table=sha(out/TABLE))


def describe(records):
    hits = {(r[1],r[2]) for r in records}
    low = {(r[1],r[2]) for r in records if r[-1] < REVIEW_METRES}
    return dict(origins=len({r[0] for r in records}),passes=len(records),
                crossings=len(hits),minimum_m=min((r[-1] for r in records),default=None),
                review_crossings=len(low),review_passes=sum(r[-1]<REVIEW_METRES for r in records))


def publish(data,out,items,positions,records):
    records = sorted([i,h,l,k,round(x,3),round(y,3),round(z,3)] for i,h,l,k,x,y,z in records)
    raw = json.dumps(records,separators=(',',':'),allow_nan=False).encode()
    (out/TABLE).write_bytes(zlib.compress(raw,9))
    report = dict(sources=sources(data,out),summary=describe(records),threshold_m=REVIEW_METRES,
                  fields=['index','upper','lower','directed_edge','east','south','model_m'],
                  note='Static game drives crossing the finite bridge axis on a mapped lower link. '
                       'Road surface separation estimated from the game, not underside height.')
    (out/INDEX).write_text(json.dumps(report,indent=2)+'\n')
    verify(data,out,items,positions)
    return report['summary']


def verify(data,out,items,positions,report=None):
    meta = load(out/INDEX)
    if (positions['partial'] or meta['sources'] != sources(data,out) or
            meta['threshold_m'] != REVIEW_METRES or positions['evidence'] != meta['sources']['roads'] or
            (report is not None and
             (report['sha256'].get(INDEX)!=sha(out/INDEX) or positions['inputs']!=report['inputs']))):
        raise ValueError('Stale bridge trace evidence')
    raw = (out/TABLE).read_bytes()
    try:
        records = json.loads(zlib.decompress(raw))
    except (zlib.error,ValueError) as error:
        raise ValueError('Unreadable bridge trace table') from error
    if not isinstance(records,list) or not records or len(records)>positions['count']*100:
        raise ValueError('Missing or oversized bridge trace table')
    # Compare the same directed path as the agent. Do this once per
    # participating origin rather than walking the city graph per pass.
    pairs={(r['upper'],r['lower']):r for r in items}
    direction={int(r['edge']):int(r['next']) for r in rows(data/'Evidence.csv')}
    starts=list(rows(data/'Starts.csv'))
    if len(starts)!=positions['count']:
        raise ValueError('Inconsistent start count')
    prev=-1
    result=defaultdict(list)
    previous=None
    for row in records:
        if (not isinstance(row,list) or len(row)!=7 or not all(type(v) is int for v in row[:4])
            or not all(type(v) in (float,int) and math.isfinite(v) for v in row[4:])):
            raise ValueError('Invalid bridge observation')
        # Publication sorts the full observation. A repeated observation
        # from the same pass must never inflate the total for this road.
        if previous is not None and row<=previous:
            raise ValueError('Duplicate or out-of-order bridge observation')
        previous=row
        i,h,l,k,x,y,z=row
        pair=pairs.get((h,l))
        if (not 0<=i<len(starts) or not pair or k not in pair['lower_edges']
            or math.hypot(pair['east']-x,pair['south']-y)>100. or not -100.<z<180.):
            raise ValueError('Wrong bridge, location or directed road')
        if prev!=i:
            if i<prev or int(starts[i]['index'])!=i:
                raise ValueError('Unordered bridge observation')
            prev=i
            path=set()
            edge=int(starts[i]['edge'])
            for _ in range(int(starts[i]['links'])):
                if edge not in direction or edge in path:
                    raise ValueError('Incomplete bridge approach')
                path.add(edge)
                edge=direction[edge]
        if k not in path:
            raise ValueError('Observation is off the driven route')
        result[h,l].append(dict(index=i,edge=k,east=x,south=y,model_m=z))
    if describe(records)!=meta['summary']:
        raise ValueError('Wrong bridge trace summary')
    return dict(result)


def evidence(passes, row, index=None, edge=None):
    events=passes.get((row['upper'],row['lower']),())
    found=[r for r in events if (index is None or r['index']==index)
                              and (edge is None or r['edge']==edge)]
    lowest=min(found,key=lambda r:r['model_m'],default=None)
    return dict(passes=len(found),origins=len({r['index'] for r in found}),
                minimum_m=lowest['model_m'] if lowest else None,
                needs_review=bool(lowest and lowest['model_m']<REVIEW_METRES),
                lowest=lowest)

