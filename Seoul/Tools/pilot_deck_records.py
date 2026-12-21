"""Match bridge/surface checks to directed route edges, including reverse travel.

Crossings express vertical separation in the game at a centreline.
Do not use them for vehicle height restrictions or real navigation.
"""
from __future__ import annotations
from collections import defaultdict
import math
from pilot_records import rows, sha

REVIEW_METRES = 5.75


def matches(folder, layers, edges):
    from pilot_bridge_register import verify
    evidence=verify(folder)
    path = folder / 'Decks.csv'
    if layers['surface'] != sha(path):
        raise ValueError('Surface crossing table changed')
    updated = {(int(r['upper']), int(r['lower'])): r for r in layers['prior']}
    if len(updated) != len(layers['prior']):
        raise ValueError('Repeated bridge adjustment')
    # The surface survey keeps a single direction. A route may use the
    # reverse link. A name or way alone can match kilometres of road.
    directions = {}
    for r in rows(folder/'DeckDirections.csv'):
        k, w, a, b, mate = (int(r[t]) for t in ('edge','way','a','b','reverse'))
        if min(k,a,b) < 0 or mate < -1 or w <= 0 or a == b or k == mate or k in directions:
            raise ValueError('Invalid bridge direction')
        directions[k] = w, mate
    used = set()

    def reverse(k, way):
        if k not in directions or directions[k][0] != way:
            raise ValueError('Crossing has no direction record')
        used.add(k)
        mate = directions[k][1]
        return None if mate == -1 else mate

    index = defaultdict(list)
    for edge, way, x, y, x1, y1 in edges:
        index[int(way)].append((int(edge), float(x), float(y), float(x1), float(y1)))

    def directed(k, way, x, y):
        result = set()
        for edge, a, b, c, d in index.get(way, ()):
            u, v = c-a, d-b
            t = max(0., min(1., ((x-a)*u+(y-b)*v) / max(.0001, u*u+v*v)))
            if k == edge or (x-a-u*t)**2+(y-b-v*t)**2 < .005**2:
                result.add(edge)
        return sorted(result)

    seen = set()
    for row in rows(path):
        key = int(row['upper']), int(row['lower'])
        if key in seen or key[0] == key[1]:
            raise ValueError('Repeated or identical bridge links')
        seen.add(key)
        x, y = float(row['east']), float(row['south'])
        initial = float(row['original_m'])
        height = float(row['modeled_m'])
        if key in updated:
            adjustment = updated.pop(key)
            if abs(height - adjustment['before_m']) > .001:
                raise ValueError('Unexpected previous crossing height')
            height = adjustment['model_m']
        layer = int(row['osm_layer'])
        if layer < 1 or not all(map(math.isfinite, (x, y, height, initial))):
            raise ValueError('Invalid bridge location or order')
        high = int(row['bridge_way'])
        low = int(row['lower_way'])
        yield dict(upper=key[0], lower=key[1], east=x, south=y, osm_layer=layer,
                   national=evidence.get(key), upper_way=high, lower_way=low, upper_name=row['bridge_name'], lower_name=row['lower_name'],
                   original_m=initial, model_m=height, needs_review=height < REVIEW_METRES,
                   upper_reverse=reverse(key[0], high), lower_reverse=reverse(key[1], low),
                   upper_edges=directed(key[0], high, x, y), lower_edges=directed(key[1], low, x, y))
    if used != directions.keys():
        raise ValueError('Unreferenced bridge arcs')
    if updated:
        raise ValueError('Missing original crossing')


def route_geometry(folder):
    for r in rows(folder / 'Evidence.csv'):
        yield (r['edge'], r['osm_way'], r['start_x'], r['start_y'], r['end_x'], r['end_y'])


def inspect(items, order=None, edge=None, issues_only=False, start=0, limit=12, *, passes=None, index=None, observed_only=False):
    from pilot_client import DEGREES_X, DEGREES_Y
    selected = []
    from pilot_surface_records import evidence
    for item in items:
        hit = []
        for side in ('upper', 'lower'):
            candidates = set(item[side + '_edges'])
            if order is None:
                candidates.add(item[side])
                mate = item[side + '_reverse']
                if mate is not None:
                    candidates.add(mate)
            for k in sorted(candidates):
                if edge is not None and k != edge:
                    continue
                if order is not None and k not in order:
                    continue
                hit.append(dict(edge=k, level=side, route_step=None if order is None else order[k]))
        if not hit:
            continue
        if order is not None:
            hit.sort(key=lambda m: m['route_step'])
        r = {k: v for k, v in item.items() if not k.endswith('_edges')}
        actual = evidence(passes or {},item,index,edge)
        if observed_only and not actual['passes']:
            continue
        if actual['needs_review']:
            r['needs_review']=True
        if issues_only and not r['needs_review']:
            continue
        r.update(matched=hit, observed_below=actual,
                 latitude=round(37.574-r['south']/DEGREES_Y, 7),
                 longitude=round(126.977+r['east']/DEGREES_X, 7))
        selected.append(r)
    if order is not None:
        selected.sort(key=lambda r: r['matched'][0]['route_step'])
    else:
        selected.sort(key=lambda r: (min(r['model_m'], r['observed_below']['minimum_m']
                                          if r['observed_below']['passes'] else math.inf),
                                     r['upper'],r['lower']))
    return dict(total=len(selected), catalog=len(items), start=start, threshold_m=REVIEW_METRES,
                flagged=sum(r['needs_review'] for r in selected),
                next=start+limit if start+limit < len(selected) else None, items=selected[start:start+limit],
                source='OpenStreetMap bridge and layer tags, game terrain and fitted road surfaces.',
                note='Edge matches may include partial links. The centreline estimate and observed_below '
                     'both describe game surfaces. The latter interpolates static drive samples where they '
                     'cross the finite upper axis. Zero passes can mean a turn or a seam. Neither value is '
                     'a measurement of the underside or a posted vehicle height limit.')

