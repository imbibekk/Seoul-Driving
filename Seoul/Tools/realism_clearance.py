"""Compile or check the package's bridge audit against the source crossing list.

The runtime measures the actual game supports, after all terrain and access
overlays. The numbers are distances between modeled paved surfaces. They
are not survey measurements or clearance signs.
"""
from pathlib import Path
from argparse import ArgumentParser
import csv
from collections import Counter

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / 'Reference/Pilot'
TABLE = ROOT / 'Source/Seoul/Private/MetroSpanPairs.inl'


def read(filename):
    with filename.open(encoding='utf-8-sig', newline='') as stream:
        return list(csv.DictReader(stream))


def compile_table(src):
    # The way IDs and coordinates are guards against a mismatched graph.
    # Compute the current intersection anew in the Unreal runtime.
    lines = ['// Tools/realism_clearance.py from Reference/Pilot/Decks.csv.']
    for r in src:
        lines.append(' {%d,%d,%dULL,%dULL,%.3f,%.3f},' % (
            int(r['upper']), int(r['lower']), int(r['bridge_way']), int(r['lower_way']),
            float(r['east']), float(r['south'])))
    return '\n'.join(lines) + '\n'


def report(sources, measured, target):
    readings = read(measured)
    joined = {(r['upper'], r['lower']): r for r in readings}
    if len(joined) != len(sources) or len(joined) != len(readings):
        raise ValueError('The survey is incomplete or contains duplicates')
    output = []
    for r in sources:
        x = joined[r['upper'], r['lower']]
        if x['in_city'] == '0':
            decision = 'outside tiles'
        elif int(x['lanes']) == 0:
            raise ValueError(f"No loaded supports at {r['upper']}")
        elif float(x['minimum_m']) < 2.75:
            decision = 'close in game'
        elif float(x['minimum_m']) < 5.75:
            decision = 'limited'
        else:
            decision = 'meets model target'
        if int(x['blocks']) or int(x['mismatch']):
            decision += ' / inspect lane'
        output.append(dict(upper=r['upper'], lower=r['lower'],
                           bridge=r['bridge_name'], lower_road=r['lower_name'],
                           layer=r['osm_layer'], way=r['bridge_way'], below=r['lower_way'],
                           east=r['east'], south=r['south'], profile=r['status'],
                           center_m=x['center_m'], lanes=x['lanes'], samples=x['samples'],
                           minimum_m=x['minimum_m'], blocked=x['blocks'],
                           missed_support=x['mismatch'], decision=decision))
    with target.open('w', encoding='utf-8', newline='') as f:
        d = csv.DictWriter(f, fieldnames=list(output[0]), lineterminator='\n')
        d.writeheader()
        d.writerows(output)
    print(len(output), 'mapped pairs,', sum(int(r['samples']) for r in output),
          'lane positions,', Counter(r['decision'] for r in output))


if __name__ == '__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('--generate', action='store_true')
    cli.add_argument('--readings', type=Path)
    cli.add_argument('--output', type=Path)
    args = cli.parse_args()
    data = read(DATA / 'Decks.csv')
    table = compile_table(data)
    if args.generate:
        TABLE.write_text(table)
    elif TABLE.read_text() != table:
        raise ValueError('Crossing table changed. Verify the source and use --generate')
    if args.readings:
        if not args.output:
            cli.error('Provide --output for the joined report')
        report(data, args.readings, args.output)
