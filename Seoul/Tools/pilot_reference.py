"""Kakao Map is the sole external route reference. All coordinates below come
from the game. Building a link or driving successfully supplies no map verdict.
"""
import math
import re
from urllib.parse import quote

from pilot_client import DEGREES_X, DEGREES_Y

PROVIDER = 'Kakao Map'
BASE = 'https://map.kakao.com/link/'


def marker(name, xy):
    x, y = map(float, xy)
    if not all(math.isfinite(n) and abs(n)<=50000 for n in (x,y)):
        raise ValueError('Outside the Seoul map')
    label = ' '.join(re.sub(r'[,/?#%\\\x00-\x1f]+', ' ', name).split())[:54] or 'Seoul'
    label = quote(label, safe="!'()*")
    return f'{label},{37.574-y/DEGREES_Y:.7f},{126.977+x/DEGREES_X:.7f}'


def reference(places, index):
    gate = places.index['start-yonsei']
    def pin(i):
        row = places.starts[i]
        return marker(places.items[i]['name'], (row['x'], row['y']))
    local = index == gate
    url = BASE + ('map/'+pin(gate) if local else 'by/car/'+pin(index)+'/'+pin(gate))
    return dict(provider=PROVIDER, status='at_gate' if local else 'pending', url=url,
                origin=places.items[index]['id'], destination='start-yonsei',
                endpoints='Game road positions', automatic_edits=False)


def review(places, index, archive, offset=None):
    result = reference(places, index)
    start = places.starts[index]
    result.update(game_route_m=float(start['route_m']), game_path_hash=start['path_hash'],
                  district=places.items[index]['district'], outside=bool(int(start['outside'])))
    location=places.location(index)
    if 'feature_anchor' in location:
        result['feature_anchor']=location['feature_anchor']
        result['access_pin']=location['access_pin']
        result['road_start']=location['road_start']
    if offset is not None:
        if result['status']=='at_gate':
            raise ValueError('The gate has no driving segments')
        edge = archive.section(index, offset, 1)['segments'][0]
        midpoint = [(float(edge['start_'+k])+float(edge['end_'+k]))/2 for k in 'xy']
        result['game_segment'] = dict(offset=offset, edge=int(edge['edge']), road=edge.get('road',''),
                                      url=BASE+'map/'+marker(edge.get('road',''), midpoint))
    return result
