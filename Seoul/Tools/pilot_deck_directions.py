"""Record both traffic directions at every measured grade separation.

After exporting the final graph, run with the cache directory as argument.
Only arcs sharing the two endpoint ids and OSM way can be opposite lanes.
"""
import csv
from pathlib import Path


def build(cache, folder):
    import numpy as np
    from pilot_rules import graph
    from pilot_records import rows
    n, e = graph(cache)
    required = {}
    for row in rows(folder/'Decks.csv'):
        for k, w in [('upper', 'bridge_way'), ('lower', 'lower_way')]:
            edge = int(row[k])
            if int(e[edge]['way']) != int(row[w]):
                raise ValueError('Stale crossing id')
            required[edge] = int(row[w])
    index = {}
    for i in np.flatnonzero(np.isin(e['way'], list(set(required.values())))):
        row = e[i]
        key = int(row['way']), int(row['a']), int(row['b'])
        index.setdefault(key, []).append(int(i))
    output = []
    for k, way in sorted(required.items()):
        r = e[k]
        a, b = int(r['a']), int(r['b'])
        if a == b:
            raise ValueError('Degenerate bridge segment')
        pair = index.get((way, b, a), [])
        if len(pair) > 1:
            raise ValueError(f'Ambiguous opposing arc at {k}')
        u=n['p'][b]-n['p'][a]
        u=u/np.linalg.norm(u)
        output.append([k,way,a,b,pair[0] if pair else -1,round(float(u[0]),8),round(float(u[1]),8)])
    f = folder / 'DeckDirections.csv'
    with f.with_suffix('.tmp').open('w', encoding='utf-8', newline='') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(['edge', 'way', 'a', 'b', 'reverse', 'ux', 'uy'])
        writer.writerows(output)
    f.with_suffix('.tmp').replace(f)
    print(len(output), 'distinct roads,', sum(r[4] >= 0 for r in output), 'with reverse arcs')


if __name__ == '__main__':
    import argparse
    from pilot_rules import OUTPUT
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('cache', type=Path)
    cli.add_argument('--out', type=Path, default=OUTPUT)
    args = cli.parse_args()
    build(args.cache, args.out)

