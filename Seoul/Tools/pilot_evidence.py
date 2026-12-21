"""Independent directed road comparison against the archived Korean MOCT_LINK snapshot."""
import argparse
from collections import Counter
import csv
import json
from pathlib import Path
import re
import struct

import numpy as np
import shapely as g

from pilot_rules import graph, digest, METRO, OUTPUT


def match(cache, its):
    nodes, arcs = graph(cache)
    records, shapes = [], []
    for line in (its/'roads.jsonl').open():
        _, meta, geom = json.loads(line)
        # The reviewed 49 m bridge landing is still assigned to the
        # three-lane bridge by ITS. A same-name surface link is the ramp.
        bridge_end=meta[0]=='1130010400' and meta[1:3]==[3,'서강로'] and meta[4]=='001'
        if (not bridge_end and meta[4] != '000') or meta[5] != '0' or meta[1] not in range(1, 9):
            continue
        records.append(meta)
        shapes.append(geom)
    lines = g.from_wkb(shapes)
    tree = g.STRtree(lines)
    tags = json.loads((cache/'matched.json').read_bytes())
    names = [tags.get(str(k), {}).get('name', '') for k in arcs['way'].tolist()]
    pts = nodes['p']
    a, b = pts[arcs['a']], pts[arcs['b']]
    directions = (b-a) / np.linalg.norm(b-a, axis=1)[:, None]
    chosen, ambiguous = {}, set()
    for start in range(0, len(arcs), 25000):
        group = np.arange(start, min(start+25000, len(arcs)))
        group = group[np.array([bool(names[i]) for i in group])]
        midpoints = g.points((a[group]+b[group])*.5)
        x, y = tree.query(midpoints, predicate='dwithin', distance=11.)
        same = np.array([names[group[i]] == records[j][2] for i, j in zip(x, y)], dtype=bool)
        x, y = x[same], y[same]
        if not len(x):
            continue
        center = midpoints[x]
        line = lines[y]
        along = g.line_locate_point(line, center)
        total = g.length(line)
        ahead = g.get_coordinates(g.line_interpolate_point(line, np.minimum(total, along+3.)))
        behind = g.get_coordinates(g.line_interpolate_point(line, np.maximum(0., along-3.)))
        axes = (ahead-behind)/np.maximum(.01, np.linalg.norm(ahead-behind, axis=1))[:, None]
        dot = (directions[group[x]]*axes).sum(axis=1)
        gap = g.distance(center, line)
        for k, j, d, align, edge in zip(group[x], y, gap, dot, np.minimum(along, total-along)):
            if align < .949 or edge < .05 or d > min(10., 3.+arcs[k]['width']*.55):
                continue
            k, j = int(k), int(j)
            landing=k in (190754,191447) and arcs[k]['way']==620357094
            if ((records[j][0]=='1130010400' and not landing) or
                (landing and records[j][0]!='1130010400')):
                continue
            # The mapped Cheonggyesan underpass approach and a separate
            # surface ramp run almost parallel. The midpoint of the former
            # is close to the ramp's national link, but its ends diverge by
            # 6.6 and over 30 m. Never count the same exit as both surfaces.
            if arcs[k]['way']==376673533 and records[j][0]=='1210120600':
                ambiguous.add(k)
                continue
            score = d+14.*(1.-align)
            if k in chosen:
                old, prev, *_ = chosen[k]
                if abs(score-old) < 1.8 and records[prev][1:4] != records[j][1:4]:
                    ambiguous.add(k)
                if score >= old:
                    continue
            chosen[k] = (score, j, round(float(d), 2), round(float(align), 4))
    links = {k: [*records[j][:4], gap, dot, records[j][6]] for k, (_, j, gap, dot) in chosen.items() if k not in ambiguous}
    (cache/'its.json').write_text(json.dumps(links, ensure_ascii=False, separators=(',', ':')))
    # Only lower the unattended player's ceiling when the official same-name,
    # same-direction link is close and agrees on orientation. Keep conflicting
    # evidence available for inspection instead of changing posted signs.
    caps = []
    for i, v in links.items():
        if v[4] <= 6.0 and v[5] >= .981 and 10 <= v[3] <= 90 and v[3] < arcs['speed'][i]*3.6-.8:
            caps.append([i, int(v[3])])
    caps.sort()
    data = bytearray(struct.pack('<III', 0x31435053, len(arcs), len(caps)))
    for edge, speed in caps:
        data.extend(struct.pack('<ii', edge, speed))
    (METRO/'PilotSpeeds.bin').write_bytes(data)
    info = dict(source='ITS MOCT_LINK 2026-12-01', cached_sha256=digest(its/'roads.jsonl'),
                original_sha256=json.loads((its/'sources.json').read_bytes()).get('MOCT_LINK.shp'),
                eligible=len(records), matched=len(links), ambiguous=len(ambiguous),
                lower_ceiling=len(caps), packed_sha256=digest(METRO/'PilotSpeeds.bin'))
    (OUTPUT/'National.json').write_text(json.dumps(info, indent=2)+'\n')
    print(info, flush=True)


from pilot_alignment import check_shape


def export(cache):
    nodes, arcs = graph(cache)
    info = json.loads((cache/'matched.json').read_bytes())
    its = json.loads((cache/'its.json').read_bytes())
    zones = json.loads((cache/'zones.json').read_bytes())
    if zones['graph'] != digest(cache/'graph.bin'):
        raise ValueError('Run pilot_planning.py on the same input graph')
    regions = zones['edges']
    errors = {k: d for k, way, d in json.loads((cache/'deviations.json').read_bytes())}
    routes = list(csv.DictReader((cache/'tree.csv').open()))
    selected = np.array([int(r['edge']) for r in routes])
    deviations = check_shape(cache, nodes, arcs, selected)
    blob = (METRO/'PilotSpeeds.bin').read_bytes()
    magic, size, number = struct.unpack_from('<III', blob)
    if magic != 0x31435053 or size != len(arcs) or len(blob) != 12+8*number:
        raise ValueError('Incompatible national speed overlay')
    speeds = dict(struct.iter_unpack('<ii', blob[12:]))
    flags = (METRO/'PilotRules.bin').read_bytes()[20:20+len(arcs)]
    count = Counter()
    lines = {}
    inferred={}
    if (METRO/'PilotBars.bin').is_file():
        meta = json.loads((OUTPUT/'StopLines.json').read_bytes())
        if (meta['graph_sha256']!=digest(cache/'graph.bin') or meta['sha256']!=digest(METRO/'PilotBars.bin')
                or meta['csv_sha256']!=digest(OUTPUT/'StopLines.csv')):
            raise ValueError('Rebuild signal approach evidence')
        lines = {int(row['edge']):row for row in csv.DictReader((OUTPUT/'StopLines.csv').open(encoding='utf-8-sig'))}
        count['bar_sha256']=meta['csv_sha256']
        if meta.get('lane_ends'):
            from pilot_gate_records import verify_gates
            inferred=verify_gates(OUTPUT,METRO)
            count['lane_ends_sha256']=meta['lane_ends_sha256']
    with (OUTPUT/'Evidence.csv').open('w', encoding='utf-8-sig', newline='') as f:
        writer = csv.writer(f, lineterminator='\n')
        writer.writerow('edge next uses osm_way road class lanes width_m speed_kmh flags start_x start_y end_x end_y '
                        'osm_offset_over_45cm its_link its_lanes its_speed_kmh its_offset_m alignment updated osm_max_m speed_cap_kmh route_kmh plan_id plan_class plan_name signal_group stop_mark setback_m estimated_site'.split())
        for row in routes:
            k = int(row['edge'])
            arc = arcs[k]
            entry = info.get(str(arc['way']), {})
            official = its.get(str(k), ['', '', '', '', '', '', ''])
            a, b = nodes['p'][arc['a']], nodes['p'][arc['b']]
            uses = int(row['uses'])
            count['edges'] += 1
            if official[0]:
                count['its_edges'] += 1
            region = regions.get(str(k), [])
            plans = [zones['info'][i] for i in sorted(region)]
            if plans:
                count['planning_edges'] += 1
                if official[0]:
                    count['matched_both'] += 1
            if k in speeds:
                count['capped_edges'] += 1
            if flags[k] & (1|2|32|128) or int(arc['flags']) & 128:
                raise ValueError(f'Ineligible edge {k}')
            if deviations[k] > 1.:
                count['osm_max_over_metre'] += 1
            if k in errors:
                count['osm_offset_over_45cm'] += 1
            if not entry:
                count['no_osm'] += 1
            if arc['flags'] & 128:
                count['bus_only'] += 1
            group = int(nodes['signal'][arc['b']])
            line = lines.get(k)
            if line or inferred.get(k,{}).get('paint_match'):
                count['marked_approaches']+=1
            elif k in inferred:
                count['estimated_approaches']+=1
            if group>=0:
                count['signal_endpoints']+=1
            writer.writerow([k, row['next'], uses, arc['way'], entry.get('name', ''), entry.get('highway', ''),
                             arc['lanes'], round(float(arc['width']), 2), round(float(arc['speed'])*3.6, 1), arc['flags'],
                             *np.round(a, 2), *np.round(b, 2), errors.get(k, ''), official[0], official[1], *official[3:], deviations[k],
                             speeds.get(k, ''), speeds.get(k, round(float(arc['speed'])*3.6, 1)),
                             *['|'.join(str(p[j]) for p in plans) for j in range(3)],
                             group if group>=0 else '',line['a058_row'] if line else inferred.get(k,{}).get('paint_match',{}).get('mark',''),
                             line['setback_m'] if line else inferred.get(k,{}).get('setback_m',''),
                             inferred.get(k,{}).get('site','')])
    lengths = np.linalg.norm(nodes['p'][arcs['a'][selected]]-nodes['p'][arcs['b'][selected]], axis=1)
    count['max_shape_gap_m'] = float(max(deviations.values()))
    count['unique_osm_ways'] = len(np.unique(arcs['way'][selected]))
    count['directed_km'] = round(float(lengths.sum())/1000.,2)
    count['its_km'] = round(sum(float(length) for length,k in zip(lengths,selected) if str(k) in its)/1000.,2)
    count['planning_km'] = round(sum(float(v) for v,k in zip(lengths,selected) if str(k) in regions)/1000.,2)
    count['both_km'] = round(sum(float(v) for v,k in zip(lengths,selected) if str(k) in regions and str(k) in its)/1000.,2)
    count['planning_source'] = 'Seoul OA-21134, UQ151, 2026-09 · planning corridors only'
    count['planning_sha256'] = zones['source']
    count['sha256'] = digest(OUTPUT/'Evidence.csv')
    (OUTPUT/'Comparison.json').write_text(json.dumps(count, indent=2)+'\n')
    print(count)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('cache', type=Path)
    p.add_argument('--its', type=Path)
    p.add_argument('--export', action='store_true')
    args = p.parse_args()
    if args.its:
        match(args.cache, args.its)
    if args.export:
        export(args.cache)
