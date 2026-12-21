"""Propose vehicle-clearance exceptions from completed Unreal drives.
Create a review file only. A registered junction is never modified by this script.
"""
import argparse
from collections import Counter
import csv
import json
import math
from pathlib import Path

import numpy as np
from pilot_rules import graph, OUTPUT, METRO, digest
from pilot_survey import read_log, cause


def review(cache, plan, logs, threshold=2.):
    nodes, links = graph(cache)
    starts = list(csv.DictReader((plan/'starts.csv').open()))
    tree = {int(r['edge']): int(r['next']) for r in csv.DictReader((plan/'tree.csv').open())}
    p, q = nodes['p'][links['a']], nodes['p'][links['b']]
    lengths = np.linalg.norm(q-p, axis=1)
    axis = (q-p)/lengths[:,None]
    counts = Counter()
    errors, rejected = {}, set()
    names = json.loads((cache/'matched.json').read_bytes())
    for folder in logs:
        rows, _ = read_log(folder/'Unreal.log')
        if (folder/'Run.json').exists():
            inputs = json.loads((folder/'Run.json').read_text())['inputs']
            if inputs['Content/Metro/PilotStarts.bin'] != digest(plan/'PilotStarts.bin'):
                raise ValueError('The drive and candidate plans do not match')
            if inputs['Content/Metro/PilotRules.bin'] != digest(plan/'PilotRules.bin'):
                raise ValueError('The road rules do not match')
        for j, row in sorted(rows.items()):
            result = row['result']
            issue = cause(row)
            if result == 'local':
                continue
            start, key = int(starts[j]['edge']), starts[j]['id']
            if result == 'arrived':
                if float(row['peak_error']) <= threshold or 'drift' not in row:
                    continue
                issue = 'drift'
                k, travelled, x, y, _ = row['drift']
            else:
                k, travelled, x, y = (row[name] for name in ('edge','driven','x','y'))
            k, travelled, x, y = int(k), float(travelled), float(x), float(y)
            if result == 'spawn' or travelled < (19. if issue in ('drift','off_path') else 10.):
                counts['start'] += 1
                rejected.add((key, start))
                continue
            if result not in ('arrived', 'off_path', 'blocked') or k not in tree:
                raise ValueError(f'Unexpected failure {j}, {result}, {k}. Inspect manually.')
            before = []
            cursor = start
            while cursor >= 0 and cursor != k and len(before) < 25000:
                before.append(cursor)
                cursor = tree[cursor]
            if cursor != k:
                raise ValueError(f'Trip {j} no longer contains edge {k}')
            nearby = [k]
            length = 0.
            for a in reversed(before):
                nearby.insert(0, a)
                length += lengths[a]
                if length > 29.:
                    break
            length = 0.
            while tree[nearby[-1]] >= 0 and length <= 29.:
                nearby.append(tree[nearby[-1]])
                length += lengths[nearby[-1]]
            choices = []
            for a, b in zip(nearby, nearby[1:]):
                if links['b'][a] != links['a'][b]:
                    raise ValueError('Broken directed-edge sequence')
                i, t = axis[a], axis[b]
                angle = math.degrees(math.atan2(i[0]*t[1]-i[1]*t[0], i @ t))
                distance = math.dist(q[a], (x,y))
                # Prefer a single failed turn over disqualifying a whole road.
                allowance = min(20., 8.5 + .4*max(links['width'][a], links['width'][b]))
                if issue in ('drift','off_path'):
                    allowance += 6.
                if distance <= allowance and abs(angle) >= 23:
                    choices.append((abs(angle)-2.8*distance, a, b, angle, distance))
            if choices:
                _, a, b, angle, gap = max(choices)
                kind = 'turn'
            else:
                a, b, angle, gap = k, -1, 0., 0.
                kind = 'passage'
            which = (a,b)
            counts[kind] += 1
            way = int(links['way'][a])
            detail = names.get(str(way), {})
            item = dict(edges=[a,b], way=way, road=detail.get('name',''), reason=issue,
                        approach=kind, angle_deg=round(angle,1), turn_distance_m=round(gap,1),
                        east=x, south=y, origin=key, sample=j, observations=1,
                        peak_m=float(row['peak_error']))
            if which in errors:
                current = errors[which]
                item['observations'] += current['observations']
                if current['reason']!='drift' or (issue=='drift' and current['peak_m']>=item['peak_m']):
                    current['observations'] += 1
                    continue
            errors[which] = item
    return list(errors.values()), sorted(rejected), counts


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('cache', type=Path)
    p.add_argument('plan', type=Path)
    p.add_argument('runs', nargs='+', type=Path)
    p.add_argument('--threshold', type=float, default=2.)
    args = p.parse_args()
    hazards, starts, counts = review(args.cache, args.plan, args.runs, args.threshold)
    (args.plan/'Review.json').write_text(json.dumps(hazards, ensure_ascii=False, indent=1)+'\n')
    (args.plan/'StartsToReview.txt').write_text(''.join(f'{k} {edge}\n' for k, edge in starts))
    print(counts, len(hazards), 'unique approaches', Counter((r['approach'],r['reason']) for r in hazards))
