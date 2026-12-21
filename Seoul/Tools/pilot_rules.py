"""Join OSM restrictions to the fully assembled lane network. Never add a connection by proximity."""
import argparse
import collections
import hashlib
import json
import math
from pathlib import Path
import struct

import numpy as np
from pilot_space import measure
from pilot_alignment import check_shape

ROOT = Path(__file__).resolve().parents[1]
METRO = ROOT / 'Content' / 'Metro'
OUTPUT = ROOT / 'Reference' / 'Pilot'
# Byte properties per directed edge. Unknowns are excluded from automated drives.
EXCLUDED, REVERSE, MAJOR, LOCAL, THROUGH, UNCERTAIN, NO_START, HAZARD = (1 << n for n in range(8))


def digest(file):
    with file.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def graph(cache):
    with (cache / 'graph.bin').open('rb') as f:
        n, m = struct.unpack('<ii', f.read(8))
        nodes = np.fromfile(f, dtype=[('p', '<f8', (2,)), ('z', '<f8'), ('signal', '<i4')], count=n)
        edges = np.fromfile(f, dtype=[('a', '<i4'), ('b', '<i4'), ('way', '<u8'), ('width', '<f4'),
                                      ('speed', '<f4'), ('flags', '<i4'), ('lanes', '<i4')], count=m)
        assert len(edges) == m and not f.read(1)
    return nodes, edges


def classify(tags):
    kind = tags['highway']
    flags = 0
    if tags['car'] not in {'yes', 'permissive', 'designated', ''} or kind in {
        'proposed', 'construction', 'busway', 'bus_guideway', 'raceway', 'cycleway', 'pedestrian',
        'steps', 'footway', 'path', 'abandoned', 'bridleway', 'platform', 'track'
    }:
        flags |= EXCLUDED
    if kind in {'motorway', 'trunk'} or kind.endswith('_link'):
        flags |= NO_START
    if kind in ('motorway', 'trunk', 'primary', 'secondary'):
        flags |= MAJOR
    if kind in ('residential', 'service', 'living_street', 'unclassified', 'road'):
        flags |= LOCAL
    if tags.get('service') in {'driveway', 'parking_aisle', 'emergency_access', 'drive-through'}:
        flags |= EXCLUDED
    if tags.get('tunnel', 'no') != 'no' or tags.get('bridge', 'no') != 'no':
        flags |= NO_START
    if 'access:conditional' in tags or 'motor_vehicle:conditional' in tags:
        flags |= UNCERTAIN
    return flags


def directions(points, x0, y0, x1, y1):
    # Resolve curved, subdivided ways against their closest original segment.
    best, dot = float('inf'), 0
    x, y = (x0+x1)*.5, (y0+y1)*.5
    ax, ay = points[0]
    for bx, by in points[1:]:
        dx, dy = bx-ax, by-ay
        length2 = dx*dx+dy*dy
        if length2 > .00001:
            f = min(1., max(0., ((x-ax)*dx+(y-ay)*dy)/length2))
            d = (ax+f*dx-x)**2+(ay+f*dy-y)**2
            if d < best:
                best, dot = d, (x1-x0)*dx + (y1-y0)*dy
        ax, ay = bx, by
    return dot, math.sqrt(best)


def write(cache, bootstrap=False, junctions=None):
    OUTPUT.mkdir(exist_ok=True, parents=True)
    nodes, arcs = graph(cache)
    from pilot_measured_records import geometry
    source_nodes,measured=geometry(OUTPUT,nodes,arcs)
    pts = nodes['p'].tolist()
    ends = arcs['b'].tolist()
    starts = arcs['a'].tolist()
    ways = arcs['way'].tolist()
    grouped = collections.defaultdict(list)
    outgoing = collections.defaultdict(list)
    for i, way in enumerate(ways):
        grouped[way].append(i)
        outgoing[starts[i]].append(i)
    flag = bytearray([UNCERTAIN]) * len(arcs)
    source = {}
    deviations = []
    for row in (cache / 'ways.jsonl').open():
        way, t, geom = json.loads(row)
        if way not in grouped:
            continue
        source[way] = t
        tags = classify(t)
        default = 'yes' if t.get('junction') in {'roundabout', 'circular'} or t['highway'] == 'motorway' else 'no'
        rule = t.get('oneway:motorcar', t.get('oneway:motor_vehicle', t.get('oneway', default)))
        for k in grouped[way]:
            flag[k] = tags
            dot, distance = directions(geom, *pts[starts[k]], *pts[ends[k]])
            if (rule in {'yes', 'true', '1'} and dot < 0) or (rule in {'-1', 'reverse'} and dot > 0):
                flag[k] |= REVERSE
            if rule in {'reversible', 'alternating'}:
                flag[k] |= UNCERTAIN
            if distance > .45:
                deviations.append((k, way, round(distance, 2)))
                # Reconstructed tunnel bores intentionally deviate from the plan view.
                if distance > 6 and k not in measured and not (arcs[k]['flags'] & 64):
                    flag[k] |= UNCERTAIN
    # A plausible midpoint can hide a mismatched end after a way is edited
    # or split. Reject the automated route when its own source ID cannot
    # support the full centreline. No snapping onto parallel streets.
    key = digest(cache/'graph.bin') + digest(cache/'ways.jsonl')
    check = cache/'shape-check.json'
    saved = json.loads(check.read_bytes()) if check.exists() else {}
    if saved.get('key') != key:
        subset = np.array([j for j, w in enumerate(ways) if w in source])
        distances = check_shape(cache, nodes, arcs, subset)
        saved = dict(key=key, gaps=[[int(j),float(gap)] for j,gap in distances.items() if gap > 2.5])
        check.write_text(json.dumps(saved))
    # Keep actual OSM residuals in the trip reports. Check identification
    # against the original geometry *and* validate both the surveyed
    # dividers and mesh/graph vertex pairs for the measured streets.
    audited={}
    if measured:
        before=check_shape(cache,source_nodes,arcs,np.array(sorted(measured)))
        if set(before)!=set(measured) or max(before.values())>2.5:
            raise ValueError('Uncertain way identity around a measured street')
        audited={j:delta for j,delta in saved['gaps']if j in measured}
        if not audited or max(audited.values())>14.2:
            raise ValueError('Measured street does not explain the OSM difference')
    withheld=[[j,delta]for j,delta in saved['gaps']if j not in audited]
    for j,_ in withheld:
        flag[j] |= UNCERTAIN
    (OUTPUT/'Alignment.json').write_text(json.dumps(dict(max_accepted_m=2.5, interval_m=4.,
        measured=audited,withheld=[[j,ways[j],delta] for j,delta in withheld]),separators=(',',':'))+'\n')
    tags = json.loads((cache / 'tags.json').read_bytes())
    banned = collections.defaultdict(set)
    applied = collections.Counter()
    unbound = collections.Counter()
    chains = []
    for rid, rule, members, exempt, conditional in tags['turns']:
        if {'motorcar', 'motor_vehicle', 'vehicle'} & set(exempt.split(';')):
            unbound['exempt'] += 1
            continue
        if conditional or not rule.startswith(('no_', 'only_')):
            unbound['conditional_or_other'] += 1
            continue
        frm = {j for role, kind, j in members if kind == 'w' and role == 'from'}
        to = {j for role, kind, j in members if kind == 'w' and role == 'to'}
        vias = [(kind, j) for role, kind, j in members if role == 'via']
        if not frm or not to or not vias:
            unbound['incomplete_extract'] += 1
            continue
        if vias[0][0] == 'w':
            chain = [j for kind, j in vias if kind == 'w']
            if all(w in grouped for w in frm | set(chain) | to):
                chains.append([rid, rule, sorted(frm), chain, sorted(to)])
            else:
                unbound['via_way_outside_graph'] += 1
            continue
        centre = tags['via'].get(str(vias[0][1]))
        if not centre or len(vias) != 1:
            unbound['no_coordinate'] += 1
            continue
        matched = False
        for way in frm:
            for a in grouped.get(way, []):
                node = ends[a]
                if math.dist(pts[node], centre) > .28:
                    continue
                for b in outgoing[node]:
                    same_arm = starts[a] == ends[b]
                    target = ways[b] in to
                    if ways[a] == ways[b] and target:
                        target = same_arm if rule.endswith('u_turn') else not same_arm
                    if target != rule.startswith('only_'):
                        banned[(a, b)].add(rid)
                        matched = True
        if matched:
            applied[rule] += 1
        else:
            unbound['outside_graph_or_no_matching_pair'] += 1
    # Match the entire observed movement, including its intermediate ways.
    # Negative IDs identify reviewed agent choices, separate from OSM.
    review = OUTPUT/'Maneuvers.json'
    decisions = json.loads(review.read_bytes()) if review.exists() else []
    issued = set()
    for choice in decisions:
        chain = choice['edges']
        if choice['id'] >= 0 or choice['id'] in issued or not choice['evidence'] or len(chain) < 2:
            raise ValueError('Invalid reviewed movement')
        issued.add(choice['id'])
        if any(not 0 <= k < len(arcs) for k in chain) or any(
                ends[a] != starts[b] for a,b in zip(chain,chain[1:])):
            raise ValueError('Reviewed turn changed topology')
        sequence = [ways[chain[0]]]
        for j in chain[1:]:
            if sequence[-1] != ways[j]:
                sequence.append(ways[j])
        if sequence != choice['ways'] or len(sequence)<2:
            raise ValueError('Reviewed turn changed ways')
        if len(sequence)==2:
            banned[chain[0],chain[1]].add(choice['id'])
        else:
            chains.append([choice['id'], choice['kind'], sequence[:1], sequence[1:-1], sequence[-1:]])
    barriers = 0
    unmatched_barriers = []
    for ref, (centre, _, _, way_ids) in tags['barriers'].items():
        matched = False
        for way in way_ids:
            for k in grouped.get(way, []):
                ax, ay = pts[starts[k]]
                bx, by = pts[ends[k]]
                dx, dy = bx-ax, by-ay
                f = max(0., min(1., ((centre[0]-ax)*dx + (centre[1]-ay)*dy)/(dx*dx+dy*dy)))
                if math.dist((ax+f*dx, ay+f*dy), centre) <= .28:
                    flag[k] |= EXCLUDED
                    matched = True
        barriers += matched
        if not matched:
            unmatched_barriers.append(int(ref))
    # Contact evidence is local to that turn. Keep separate from map-based prohibitions.
    hazards = []
    if (OUTPUT / 'Clearance.json').is_file():
        hazards = json.loads((OUTPUT / 'Clearance.json').read_bytes())
        for item in hazards:
            a, b = item['edges']
            if not (0 <= a < len(ways) and -1 <= b < len(ways) and ways[a] == item['way']):
                raise ValueError('Invalid clearance record')
            if b < 0:
                flag[a] |= HAZARD
            else:
                if ends[a] != starts[b]:
                    raise ValueError('Non-adjacent clearance record')
                banned[a, b].add(0)
    bands = [] if bootstrap else measure(OUTPUT, nodes, arcs, flag)
    curves = json.loads((OUTPUT/'Corners.json').read_bytes()) if (OUTPUT/'Corners.json').is_file() else []
    guidance=[]
    if not bootstrap and (OUTPUT/'Guidance.json').exists():
        doc=json.loads((OUTPUT/'Guidance.json').read_bytes())
        if (doc['graph_sha256']!=digest(cache/'graph.bin') or doc['eligible']!=len(doc['movements'])
                or doc['hazards_sha256']!=digest(METRO/'PilotTraffic.bin')):
            raise ValueError('Recompute junction guidance for this street graph')
        guidance=doc['movements']
    choices=[]
    permitted=[]
    advice=OUTPUT/'LaneChoices.json'
    if advice.exists() and not bootstrap:
        pref=json.loads(advice.read_bytes())
        if (not guidance or pref['graph']!=digest(cache/'graph.bin') or
                pref['register']!=digest(OUTPUT/'CurrentLines.csv') or
                pref['markings']!=digest(OUTPUT/'Markings.csv') or
                pref['clearance']!=digest(METRO/'PilotTraffic.bin')):
            raise ValueError('Mismatched measured lane selections')
        permitted=pref['compatible']
        choices=pref['choices']
        if (not choices or len(choices)!=pref['edges'] or permitted!=sorted(set(permitted)) or
                len({q['edge']for q in choices})!=len(choices)):
            raise ValueError('Invalid lane set')
    tangent=b''
    turnFits=[]
    fitSource=OUTPUT/'Tangents.json'
    if choices and fitSource.exists() and not bootstrap:
        from pilot_turn_records import tangent_bytes
        turnFits=json.loads(fitSource.read_bytes())
        tangent=tangent_bytes(turnFits)
        for item in turnFits:
            a,b=item['edges']
            if min(a,b)<0 or max(a,b)>=len(arcs) or ends[a]!=starts[b] or [int(ways[a]),int(ways[b])]!=item['ways']:
                raise ValueError('Changed turn')
            # Match the driver's tangent eligibility before publishing the
            # overlay. A shallow bend must keep the normal through lane.
            u,v=(nodes['p'][ends[j]].astype(float)-nodes['p'][starts[j]] for j in (a,b))
            if ((int(arcs[a]['flags'])|int(arcs[b]['flags']))&(2|32|64|128) or
                    u@v>.65*np.linalg.norm(u)*np.linalg.norm(v)):
                raise ValueError(f'Ineligible turn for tangent fitting {a} -> {b}')
    suffix=b''
    reversals=[]
    turn_data=OUTPUT/'Turnbacks.json'
    if choices and turn_data.exists() and not bootstrap:
        from pilot_turn_records import encode
        suffix,reversals=encode(OUTPUT,digest(cache/'graph.bin'))
        for item in reversals:
            a,b=item['edges']
            if min(a,b)<0 or max(a,b)>=len(arcs) or [int(ways[a]),int(ways[b])]!=item['ways']:
                raise ValueError('Changed carriageways')
    if tangent and not reversals:
        raise ValueError('Turn fits require a complete junction survey')
    data = bytearray(struct.pack('<IIIII', 0x38524C50 if tangent else 0x37524C50 if reversals else 0x36524C50 if choices else 0x35524C50 if guidance else 0x33524C50, len(arcs), len(banned), len(chains), len(bands))) + flag
    for a, b in sorted(banned):
        data.extend(struct.pack('<II', a, b))
    left_bytes=b''
    lefts=[]
    left_source=OUTPUT/'LeftTurns.json'
    channel_bytes=b''
    channels=[]
    channel_source=OUTPUT/'Channels.json'
    if not bootstrap and (junctions or channel_source.exists()):
        if not tangent:
            raise ValueError('Right turns need the complete city survey')
        from pilot_channel_records import encode_channels
        graph_key=digest(cache/'graph.bin')
        access_key=hashlib.sha256(data[20:]).hexdigest()
        if junctions:
            from pilot_channels import rebuild
            rebuild(OUTPUT,junctions,nodes,arcs,source,flag,banned,tags['pbf_sha256'],graph_key,access_key)
        channel_bytes,channels=encode_channels(OUTPUT,graph_key,tags['pbf_sha256'],len(arcs),access_key)
        for v in channels:
            if list(dict.fromkeys(ways[j]for j in v['channel']))!=v['ways']:
                raise ValueError('Different turn channel')
            if any(not (flag[j]&NO_START) or arcs[j]['flags']&234!=8 for j in v['channel']):
                raise ValueError('Turn channel is not a one-way connector')
            for path in (v['channel'],v['via']):
                if (any(ends[a]!=starts[b] or (a,b) in banned for a,b in zip(path,path[1:])) or
                    any(flag[i]&(EXCLUDED|REVERSE|UNCERTAIN|HAZARD) for i in path)):
                    raise ValueError('Disconnected or prohibited turn')
        data[:4]=b'PLR9'
        if junctions:
            from pilot_lefts import rebuild as rebuild_left
            rebuild_left(junctions,cache,flag,source,banned,tags['pbf_sha256'],access_key)
        if left_source.exists():
            from pilot_channel_records import encode_left
            left_bytes,lefts=encode_left(OUTPUT,graph_key,tags['pbf_sha256'],len(arcs),access_key)
            for row in lefts:
                a,b=row['edges']
                if (ends[a]!=starts[b] or (a,b) in banned or
                        [int(ways[a]),int(ways[b])]!=row['ways'] or
                        any(flag[i]&(EXCLUDED|REVERSE|UNCERTAIN|HAZARD) for i in (a,b))):
                    raise ValueError('Inconsistent left-turn evidence')
            data[:4]=b'PLRA'
    for _, rule, frm, via, to in chains:
        data.extend(struct.pack('<IIII', int(rule.startswith('only_')), len(frm), len(via), len(to)))
        for way in frm + via + to:
            data.extend(struct.pack('<Q', way))
    for entry in bands:
        data.extend(struct.pack('<ifff', *entry))
    data.extend(struct.pack('<I', len(curves)))
    seen = set()
    for curve in curves:
        a, b = curve['edges']
        if (not (0 <= a < len(ways) and 0 <= b < len(ways)) or ends[a] != starts[b] or (a,b) in seen or
            ways[a] != curve['way'] or not (0 < abs(curve['offset_m']) <= 2.1)):
            raise ValueError('Invalid turn correction')
        lead=curve.get('lead_m',0.)
        # The initial clearance bake has no guidance table yet and does
        # not steer a vehicle. Running routes still requires the lead data.
        if lead and ((not guidance and not bootstrap) or not 1.<=lead<=10. or abs(curve['offset_m'])>1.4):
            raise ValueError('Invalid compound turn lead')
        data.extend(struct.pack('<iif', a,b,curve['offset_m']))
        if guidance:
            data.extend(struct.pack('<f',lead))
        seen.add((a,b))
    if guidance:
        data.extend(struct.pack('<I',len(guidance)))
        seen=set()
        for hint in guidance:
            a,b=hint['edges']
            if (not (0<=a<len(arcs) and 0<=b<len(arcs)) or a==b or (a,b) in seen or
                    [int(ways[a]),int(ways[b])]!=hint['ways']):
                raise ValueError('Stale junction guidance')
            seen.add((a,b))
            coordinates=hint['entry']['aim']+hint['exit']['aim']
            if len(coordinates)!=4 or not all(abs(x)<40000. for x in coordinates):
                raise ValueError('Bad junction gate')
            data.extend(struct.pack('<IIffff',a,b,*coordinates))
    if choices:
        data.extend(tangent)
        data.extend(suffix)
        data.extend(struct.pack('<II',len(permitted),len(choices)))
        allow=set(permitted)
        for k in permitted:
            if (not 0<=k<len(arcs) or arcs[k]['flags']&(2|8|32|64|128) or arcs[k]['lanes']!=4 or
                    not 11.6<=arcs[k]['width']<=16.):
                raise ValueError('Unusable approach for a through lane')
            data.extend(struct.pack('<I',k))
        for q in choices:
            k=q['edge']
            if (k not in allow or int(ways[k])!=q['way'] or len(q['cuts'])<7 or
                    not 0<q['begin']<q['end']<=q['length_m']):
                raise ValueError('Unsupported through lane')
            data.extend(struct.pack('<Iff',k,q['begin'],q['end']))
    data.extend(channel_bytes)
    data.extend(left_bytes)
    (METRO / 'PilotRules.bin').write_bytes(data)
    (OUTPUT / 'Turns.json').write_text(json.dumps(
        dict(node_pairs=[[a, b, sorted(r)] for (a, b), r in sorted(banned.items())], way_chains=chains),
        ensure_ascii=False, separators=(',', ':')) + '\n')
    result = dict(osm_sha256=tags['pbf_sha256'], graph_sha256=digest(cache/'graph.bin'), binary_sha256=digest(METRO/'PilotRules.bin'),
                  left_preferences=len(lefts),left_sha256=digest(left_source) if left_bytes else None,
                  channels=len(channels),channels_sha256=digest(channel_source) if channel_bytes else None,
                  fitted_turns=len(turnFits),fit_sha256=digest(fitSource) if turnFits else None,
                  turnback_pairs=len(reversals),turnbacks_sha256=digest(turn_data) if reversals else None,
                  edges=len(arcs), ways=len(grouped), source_ways=len(source), prohibited=len(banned), by_restriction=applied,
                  via_ways=sum(row[0]>0 for row in chains), reviewed_choices=len(decisions), corner_corrections=len(curves), guidance_pairs=len(guidance), stripe_choices=len(choices), fitted_bands=len(bands), unbound=unbound, total_relations=len(tags['turns']), barriers=barriers, unmatched_barriers=unmatched_barriers,
                  unverified_geometry=len(withheld), measured_geometry=len(audited), flags=[sum(1 for f in flag if f & (1 << i)) for i in range(8)], clearance=len(hazards),
                  geometry_over_45cm=len(deviations), max_error_m=max((d[-1] for d in deviations), default=0.))
    (cache / 'matched.json').write_text(json.dumps(source, separators=(',', ':'), ensure_ascii=False))
    (cache / 'deviations.json').write_text(json.dumps(deviations))
    (OUTPUT / 'Rules.json').write_text(json.dumps(result, indent=2, ensure_ascii=False) + '\n')
    print(result)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('cache', type=Path)
    parser.add_argument('--bootstrap', action='store_true', help='Prepare raw rules for the first -PilotSpace bake')
    parser.add_argument('--junctions',type=Path,help='Rebuild channel evidence from Seoul T-Data 10144-47')
    args = parser.parse_args()
    write(args.cache, args.bootstrap, args.junctions)
