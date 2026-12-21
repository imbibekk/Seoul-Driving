"""Read back the car's hold points and distinguish estimates from paint."""
import csv
import hashlib
import math
import struct

from pilot_records import load,sha


def check_pair(r):
    pair=r['pin_pair']
    rec=r['extended']
    u,v=pair['bearing']
    dx,dy=[p-q for p,q in zip(r['points'][0],pair['opposing'],strict=True)]
    pos=r['east']-r['points'][0][0],r['south']-r['points'][0][1]
    if (len(r['lanes'])!=1 or pair['lane'] in r['lanes'] or not 0<=pair['record']<40281 or
        'paint_match' in r or 'straight' not in rec['motions'] or not .997<=r['dot']<=1. or
        not 0<=rec['lane_gap']<=1.1 or not 0<=r['axis_gap']<=4.8 or
        not 2.549<=r['setback_m']-pair['crossing_m']<=9.101 or r['setback_m']>34. or
        not -1.<=pair['parallel']<=-.99 or not 2.5<=pair['spacing_m']<=5. or
        not abs(pair['stagger_m'])<=6. or not abs(u*u+v*v-1.)<.0001 or
        not abs(-dx*v+dy*u-pair['spacing_m'])<.002 or
        not abs(dx*u+dy*v-pair['stagger_m'])<.002 or
        not abs(pos[0]*u+pos[1]*v)<.002 or
        not abs(math.hypot(*pos)-rec['register'])<.002):
        raise ValueError('Unconfirmed opposing lane')


def check_pins(doc,evidence):
    from pilot_records import rows
    checked=[r['pin_pair']for r in doc['additional'] if 'pin_pair' in r]
    pending={q['record']:q['register'] for q in checked}
    if len(pending)!=len(checked) or len(checked)!=doc.get('paired',0):
        raise ValueError('Missing or reused crossing anchor')
    if not checked:return
    book=evidence.parent/'Footways'/'CrossingDecisions.csv'
    if sha(book)!=doc.get('crossings_sha256'):
        raise ValueError('Different crossing inventory')
    for i,r in enumerate(rows(book)):
        if i in pending and (r['register']!=pending.pop(i) or r['source']!='district pin'
                             or r['signal']!='2' or r['match']!='both'):
            raise ValueError('Incorrect crossing anchor')
    if pending:raise ValueError('Missing crossing anchor')


def encode_gates(doc,n):
    entries=bytearray()
    previous=-1
    seen=set()
    for r in doc['additional']:
        k,prior,sid,lanes=r['edge'],r['upstream_edge'],r['site'],r['lanes']
        extra=r.get('extended')
        stripe=r.get('paint_match')
        pair='pin_pair' in r
        if pair:check_pair(r)
        if stripe:
            if (not extra or not 0<stripe['mark']<2**31 or stripe['hit']!=[r['east'],r['south']] or
                    stripe['metres']!=r['setback_m'] or not abs(r['lane_end_m']-stripe['metres'])<=2.151 or
                    not 0.<=stripe['slope']<=.7801):
                raise ValueError('Incorrect corroboration for a painted line')
        if extra:
            if (not 0<=extra['span_m']<=9. or not 0<=extra['span_change']<=.42 or
                not 0<=extra['register']<=(4.5 if pair else 2.05) or not 0<=extra['lane_gap']<=10. or
                (len(lanes)==1 and (len(extra['motions'])<2 or r['dot']<.995 or (not pair and extra['register']>1.35)))):
                raise ValueError('Unsupported extended approach')
        if (not previous<k<n or not 0<=prior<n or not 0<sid<1000000 or
                not (1 if extra else 2)<=len(set(lanes))==len(lanes)==len(r['points']) or
                not r['baseline_m']+2.5<=r['setback_m']<=(42. if extra else 34.) or
                not 0<=r['axis_gap']<=(5.8 if extra else 3.65) or not .981<=r['dot']<=1 or
                not 0<=r['skew']<=.76 or any((sid,q) in seen for q in lanes)):
            raise ValueError('Invalid T-Data approach')
        if 'reciprocal' in r:
            flow=r['reciprocal']
            if (len(lanes)!=3 or flow['lane'] in lanes or not 4.25<=flow['distance_m']<=8.70 or
                    not -1.<=flow['dot']<=-.983 or r['axis_gap']>(5.8 if extra else 3.10)):
                raise ValueError('Inconsistent opposing bundle')
        entries.extend(struct.pack('<iiiQfii',k,r['signal'],r['node'],r['osm_way'],r['setback_m'],stripe['mark'] if stripe else -2-sid,prior))
        previous=k
        seen.update((sid,q) for q in lanes)
    return entries


def tile_matches(a,b):
    # A float32 tile rounds by at most half its last place and the
    # register by half a millimetre. Keep the original 2 mm screen in
    # town, with a larger allowance for long projected coordinates.
    if not (math.isfinite(a) and math.isfinite(b)):return False
    return abs(a-b)<=max(.002,math.ldexp(1.,math.frexp(abs(b))[1]-25)+.000501)


def verify_ink(doc,data,metro):
    """Confirm every new skewed stop segment survived both publication stages."""
    import zlib
    from pilot_records import rows
    matches=[r['paint_match'] for r in doc['additional'] if 'paint_match' in r]
    if len(matches)!=doc['confirmed']:
        raise ValueError('Wrong number of corroborated lines')
    sought={q['mark']for q in matches}
    approved={int(r['shape']) for r in rows(data/'CurrentLines.csv')
              if int(r['kind'])==4 and r['status'] in ('consistent','length_check')}
    if not sought<=approved:
        raise ValueError('Unconfirmed stripe in gate supplement')
    remaining={k:set() for k in sought}
    for q in matches:
        remaining[q['mark']].add((*q['endpoints'][0],*q['endpoints'][1]))
    segment=struct.Struct('<ii6f4B')
    for name,digest in load(data.parent/'Field/Streets.json')['tiles'].items():
        if not remaining:break
        tile=metro/'Field/Streets'/name
        packet=tile.read_bytes()
        if hashlib.sha256(packet).hexdigest()!=digest:
            raise ValueError('Field marking tile has changed')
        raw=zlib.decompress(packet[4:])
        tag,_,_,n=struct.unpack_from('<4i',raw)
        if tag!=0x4d524b32 or not 0<=n<=(len(raw)-16)//segment.size:
            raise ValueError('Invalid marking record')
        if n:
            for r in segment.iter_unpack(raw[-n*segment.size:]):
                if r[8]==4 and r[1] in remaining:
                    # The engine tile has float32 coordinates and the survey
                    # saves millimetres. Avoid using decimal equality as ID.
                    pending=remaining[r[1]]
                    pending.difference_update({q for q in pending if
                       all(tile_matches(a,b) for a,b in zip(q,r[2:6]))})
                    if not pending:del remaining[r[1]]
    if remaining:raise ValueError('Missing stop line in engine tiles')


def verify_gates(data,metro,*,evidence=None,city=None):
    evidence=evidence or data
    city=city or metro
    doc=load(data/'LaneEnds.json')
    meta=load(data/'StopLines.json')
    raw=(metro/'PilotBars.bin').read_bytes()
    magic,n,m=struct.unpack_from('<III',raw)
    props=(city/'PilotRules.bin').read_bytes()[20:20+n]
    expected=load(evidence.parent/'Field/Junctions.json')['sources']
    sources={'TData-%s.csv'%k:expected['Crossroads.csv' if k==10144 else 'TData-%s.csv'%k] for k in range(10144,10148)}
    size=meta['matched']
    end=12+32*size
    painted=struct.pack('<III',0x31534250,n,size)+raw[12:end]
    if (magic!=0x32534250 or m!=size+len(doc['additional']) or
            sources!=doc['sources'] or n!=len(props) or meta['graph_sha256']!=doc['graph_sha256'] or
            hashlib.sha256(props).hexdigest()!=doc['access_sha256'] or
            sha(data/'StopLines.csv')!=meta['csv_sha256'] or sha(data/'LaneEnds.json')!=meta['lane_ends_sha256'] or
            sha(metro/'PilotBars.bin')!=meta['sha256'] or
            hashlib.sha256(painted).hexdigest()!=meta['painted_sha256'] or
            raw[end:]!=encode_gates(doc,n) or len(doc['additional'])!=meta['lane_ends']):
        raise ValueError('Signal geometry and evidence differ')
    with (data/'StopLines.csv').open(encoding='utf-8-sig') as f:
        known={int(r['edge']):float(r['setback_m']) for r in csv.DictReader(f)}
    sites={r['edge']:r for r in doc['additional']}
    if (sites.keys()&known.keys() or not doc['overlap'] or len(doc['overlap'])!=doc['calibration']['n'] or
            len({r['edge'] for r in doc['overlap']})!=len(doc['overlap']) or
            any(known.get(r['edge'])!=r['painted_m'] for r in doc['overlap'])):
        raise ValueError('Estimated line replaced observed paint')
    check_pins(doc,evidence)
    verify_ink(doc,evidence,city)
    return sites


def bar_methods(data,inputs=None,*,walk_locations=None):
    """Validate nominal game signals, including cases with no matching survey."""
    from collections import Counter
    import math
    from pilot_records import rows
    ledger=data/'BarMethods.csv'
    if inputs and any(inputs.get('Reference/Pilot/'+f)!=sha(data/f)
                      for f in ('BarMethods.csv','LaneEnds.json','StopLines.csv')):
        raise ValueError('Signal approach comparison changed')
    paint={int(r['edge']):r for r in rows(data/'StopLines.csv')}
    estimated={r['edge']:r for r in load(data/'LaneEnds.json')['additional']}
    from pilot_crossbar_records import verify
    walks=verify(data,inputs)
    result={}
    counts=Counter()
    for row in rows(ledger):
        edge=int(row['edge'])
        group=int(row['group'])
        upstream=int(row['upstream'])
        method=row['method']
        basic,queue,active=(float(row[name]) for name in ('basic_m','queue_m','nominal_m'))
        if (edge<0 or group<0 or upstream<0 or edge in result or
                not 7<=basic<=13 or not basic<=queue<=24.021 or not 0.<active<=42.01):
            raise ValueError('Invalid model stop reference')
        if row['line_m'] and not math.isfinite(float(row['line_m'])):
            raise ValueError('Invalid observed line')
        crossing=None
        if any(row.get(k) for k in ('cross_right','cross_left','near_m')):
            j,a=int(row['cross_right']),int(row['cross_left'])
            near=float(row['near_m'])
            if (min(j,a)<0 or len({j,a,edge})!=3 or not 2.498<=queue-near<=2.802
                or queue<basic+1.499 or not 0.<near<=21.402):
                raise ValueError('Invalid cross street clearance')
            crossing=dict(right=j,left=a,near_m=near)
        adjusted=not crossing and queue>basic
        if edge in paint:
            source=paint[edge]
            if (method!='paint' or abs(float(row['line_m'])-active)>.001 or
                    abs(float(source['setback_m'])-active)>.001 or int(source['signal'])!=group or
                    int(source['upstream_edge'])!=upstream):
                raise ValueError('Held-out stripe differs from its registration')
            if adjusted:counts['fork_paint_overlap']+=1
        elif edge in estimated and 'paint_match' in estimated[edge]:
            source=estimated[edge]
            if (method!='paint' or abs(float(row['line_m'])-active)>.001 or
                abs(source['setback_m']-active)>.001 or source['signal']!=group or source['upstream_edge']!=upstream):
                raise ValueError('Incorrect corroborated stop reference')
            if adjusted:counts['fork_paint_overlap']+=1
        elif row['line_m']:
            raise ValueError('No source for stop-line observation')
        elif edge in estimated:
            source=estimated[edge]
            if (method!='lane end' or abs(source['setback_m']-active)>.001 or source['signal']!=group
                    or source['upstream_edge']!=upstream):
                raise ValueError('Held-out T-Data estimate differs from runtime')
            if adjusted:counts['fork_lane_overlap']+=1
        elif edge in walks:
            source=walks[edge]
            if (method!='crossing' or abs(source['setback_m']-active)>.001 or source['signal']!=group
                    or source['upstream_edge']!=upstream):
                raise ValueError('Crossing estimate differs from runtime')
        elif (method!=('cross street' if crossing else 'acute fork' if adjusted else 'width') or upstream!=edge or active!=queue):
            raise ValueError('Unexpected fallback for stop location')
        counts[method]+=1
        result[edge]=dict(method=method,group=group,upstream_edge=upstream,setback_m=active,
                          geometric_fallback_m=queue,width_baseline_m=basic)
        if crossing:result[edge]['cross_street']=crossing
        if edge in estimated and 'pin_pair' in estimated[edge]:
            result[edge]['paired_lane']=estimated[edge]['pin_pair']
        if edge in walks:
            r=walks[edge]
            result[edge]['crossing_estimate']={key:r[key] for key in ('register','record','source','crossing_m','near_m')}
    if not (paint.keys()|estimated.keys()|walks.keys())<=result.keys():
        raise ValueError('Incomplete nominal signal table')
    for key in ('fork_paint_overlap','fork_lane_overlap','cross street'):
        counts.setdefault(key,0)
    if walk_locations is not None:
        walk_locations.update(walks)
    return result,dict(counts)

