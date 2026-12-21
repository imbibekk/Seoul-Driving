"""Build the complete, auditable list of test origins. Retain map points separately from road starts."""
import argparse
from collections import Counter
import csv
import json
import math
from pathlib import Path
import re

import numpy as np
import openpyxl

from field_base import district, earth, project, read, ref, regions
from field_bus_guide import cards
from pilot_rules import OUTPUT, digest


def rows(csv_path):
    with csv_path.open(encoding='cp949', newline='') as f:
        reader = csv.reader(f)
        next(reader)
        return [row for row in reader if row]


def make(cache, output=OUTPUT):
    output.mkdir(exist_ok=True, parents=True)
    tags = read(cache / 'tags.json')
    points = []
    ids = set()

    def add(group, key, name, service, centre, alternate='', district_id=None):
        code = group + '-' + str(key)
        if code in ids:
            raise ValueError(code)
        ids.add(code)
        points.append(dict(id=code, type=group, name=name, line=service, alias=alternate,
                           x=round(float(centre[0]), 3), y=round(float(centre[1]), 3), gu=district_id))

    # The signal approach at Yonsei's main gate is a public street. Do not start a car inside campus.
    add('start', 'palace', '광화문', '경복궁 앞', [17.1, -71.], 'Gwanghwamun')
    add('start', 'yonsei', '연세대학교 정문', '신촌', [-3533., 1541.6], 'Yonsei Main Gate')
    rail = rows(cache / 'OA-21232.csv')
    rail_xy = earth([[float(x[4]), float(x[3])] for x in rail])
    rail_gu = district(rail_xy)
    stations = tags['stations']
    station_xy = np.array([s[3] for s in stations])
    for i, (code, name, line, *_rest) in enumerate(rail):
        if rail_gu[i] < 0:
            continue
        choices = [(dist, s[2]) for dist, s in zip(np.linalg.norm(station_xy - rail_xy[i], axis=1), stations)
                   if dist < 370 and s[1].removesuffix('역') == name.split('(')[0].removesuffix('역') and s[2]]
        add('rail', code, name, line, rail_xy[i], min(choices, default=(0, ''))[1])
    # The base game's line services may use a different pin and a shared transfer name.
    # Keep each as a separate test, including explicit out-of-game origins.
    for i, (line, name, xy, _code, gu, *_) in enumerate(read(ref/'Field/Metro.json')['platforms']):
        add('platform', i, name, f'{line}호선', xy, district_id=gu)
    for k, s in enumerate(district(station_xy)):
        if s >= 0:
            station, name, en, xy, kind, *_ = stations[k]
            add('osmrail', station, name, kind or 'rail', xy, en)
    dong = rows(cache / 'OA-22160.csv')
    for entry, pt in zip(dong, project([[float(x[2]), float(x[3])] for x in dong], 5181)):
        add('dong', entry[0], entry[1], '행정동', pt)
    places = read(ref/'Field/Places.json')
    for key, name, en, area, centre, rings in places['zones']:
        add('area', key, name, '서울시 주요 장소', centre, en)
    sites = read(ref/'Field/Junctions.json')['sites']
    pin = {v[1]: v[6] for v in sites}
    for v in read(ref/'Field/Districts.json')['visits']:
        add('district', v['site'], v['name'], v['district'], pin[v['site']])
    for i, row in enumerate((ref.parent/'Content/Metro/index.txt').read_text().splitlines()):
        name, x, y, _ = row.split('|')
        add('shortcut', i, name, '게임 지도', [x, y])
    for i, v in enumerate(read(ref/'Atlas/Visits.json')):
        add('landmark', i, v['name'], v['district'], v['point'])
    for group, code, name, gu, _d, _axes, xy, *_ in sites:
        add('junction', code, name, '교차로', xy, district_id=gu)
    for row, j in zip(tags['entrances'].items(), district([x[0] for x in tags['entrances'].values()])):
        if j < 0:
            continue
        code, (xy, number) = row
        # An exit is a mapped point. A nearby station name is a search hint only.
        distances = np.linalg.norm(station_xy - xy, axis=1)
        closest = stations[int(distances.argmin())]
        hint = closest[1] + ' 인근' if distances.min() < 300 else ''
        label = (number + '번 ' if number.isdigit() else (number + ' ' if number else '')) + '출입구'
        add('exit', code, label, '지하철', xy, hint)
    for key, name, en, area, centre, rings in places['zones']:
        for j, point in enumerate(places['access'].get(str(key), [])):
            add('access', f'{key}-{j}', name, '장소 접근점', point, en)
    special = {int(k): v for k, v in read(ref/'Field/Bus.json')['special'].items()}
    stops, piers = {}, {}
    for _, _, _, calls in cards(full_archive=True):
        for _, node, ars, gu, x, y, name, *_ in calls:
            if special.get(node) == 16:
                piers.setdefault(node, (ars, gu, x, y, name))
            if node not in special:
                stops.setdefault(node, (ars, gu, x, y, name))
    for node, (ars, gu, x, y, name) in sorted(stops.items()):
        add('bus', node, name, f'ARS {ars:05d}', [x, y], district_id=gu)
    if len(piers) != sum(mode == 16 for mode in special.values()):
        raise ValueError("Missing ferry terminal")
    for node, (ars, gu, x, y, name) in sorted(piers.items()):
        add('pier', node, name, '한강버스', [x, y], district_id=gu)
    bikes = read(ref/'Bikes/Stations.json')
    for v in bikes['stations']:
        # The release location is the original municipal point, independent of
        # the displacement applied for safe rack placement in the rendered world.
        add('bike', v['id'], v['name'], '따릉이', v['xy'], v['gu'], v['district'])
    for v in read(ref/'Cafes/Places.json'):
        add('cafe', v['number'], v['label'], '카페', v['at'])
    for i, job in enumerate(read(ref/'Metro/Shift.json')):
        for key, purpose in [('source','수령'),('target','배달')]:
            v = job[key]
            add('order', f'{i}-{key}', v['name'], purpose, v['p'], district_id=job['district'])
    for gu, seq, _, _, _, _, _, _, point, street, number, *_ in read(ref/'Real/Walks.json'):
        add('walk', f'{gu}-{seq}', f'{street} {number}', '도로명주소', point, district_id=gu)
    for v in read(ref/'Residences/Visits.json'):
        station = v['sample']
        label = ' '.join(filter(None, (station['register'],station['name'])))
        add('visit', station['id'], label or station['label'], '방문지', v['at'], district_id=v['district_id'])
    for site in read(ref/'Courts/Sites.json')['sites']:
        if site['name'] or site['en']:
            add('heritage', f"{site['key']}-{site['index']}", site['name'] or site['en'], '문화유산', site['center'], site['en'])
    for tile, i, code, kind, point, _, _, tags_venue, *_ in read(ref/'Atlas/Spaces.json'):
        if tags_venue.get('name'):
            add('space', f'{code}-{tile}-{i}', tags_venue['name'], kind, point, tags_venue.get('name:en',''))
    # The taxi activity uses passenger bus stop IDs. Surface any that are not
    # represented among the regular passenger calls instead of double counting.
    extra_cabs = set()
    for trip in read(ref/'Metro/Taxi.json')['routes']:
        for field, name, position in [('from_stop','origin',0),('to_stop','destination',-1)]:
            stop = int(trip[field])
            if stop not in stops and stop not in extra_cabs:
                extra_cabs.add(stop)
                add('taxi', stop, trip[name], '택시', trip['path'][position][:2])
    # The November route sequence omits stops with no listed passenger
    # calls. Include those as independent road checks but do not invent a bus
    # service. Keep older IDs stable by appending the inventory-only entries.
    inventory = openpyxl.load_workbook(cache/'OA-15067-60.xlsx',read_only=True,data_only=True)
    records = list(inventory.active.iter_rows(min_row=2, values_only=True))
    xy = earth([[float(r[3]),float(r[4])] for r in records])
    areas = district(xy)
    reviewed, source_ids = Counter(), set()
    by_stop = {int(p['id'].split('-')[1]):p for p in points if p['type'] in ('bus','pier')}
    with (output/'BusChecks.csv').open('w',newline='',encoding='utf-8-sig') as stream:
        writer = csv.writer(stream,lineterminator='\n')
        writer.writerow(['node','ars','stop','category','outside','source','east','south','route_east','route_south','offset_m'])
        for (node,ars,title,lon,lat,kind),p,home in zip(records,xy,areas):
            node = int(node)
            if node in source_ids:
                raise ValueError(f'Duplicate station node {node}')
            source_ids.add(node)
            route = by_stop.get(node)
            gap = ''
            if route is None:
                if kind == '한강선착장':
                    raise ValueError(f'Unlisted pier {node}')
                add('bus',node,title,'ARS '+str(ars).zfill(5),p)
                decision = 'inventory_only'
            else:
                gap = round(math.dist([route['x'],route['y']],p),3)
                # Route sequence and location inventory are independent Seoul
                # files. Retain route pins and publish both for discrepancies.
                decision = 'agreement_5m' if gap<=5 else 'route_pin_disputed'
            reviewed[decision]+=1
            if home<0:reviewed['outside']+=1
            writer.writerow([node,ars,title,kind,int(home<0),decision,round(p[0],3),round(p[1],3),
                             route['x'] if route else '',route['y'] if route else '',gap])
        for node in sorted(set(by_stop)-source_ids):
            route=by_stop[node]
            writer.writerow([node,route['line'],route['name'],'','','route_only','','',route['x'],route['y'],''])
            reviewed['route_only']+=1
    inventory.close()
    reviewed['inventory_nodes']=len(source_ids)
    fields = ['id', 'type', 'name', 'line', 'alias', 'district', 'x', 'y', 'lat', 'lon', 'outside']
    gu = district([[p['x'], p['y']] for p in points])
    with (output/'Origins.csv').open('w', newline='', encoding='utf-8-sig') as f, (cache / 'points.txt').open('w') as g:
        writer = csv.DictWriter(f, fieldnames=fields, lineterminator='\n')
        writer.writeheader()
        for i, p in enumerate(points):
            known = p.pop('gu')
            home = int(gu[i]) if known is None else known
            p['district'] = regions[home]['name'] if home >= 0 else ''
            p['outside'] = int(home < 0)
            p['lon'] = round(126.977+p['x']/(111320*math.cos(math.radians(37.574))), 7)
            p['lat'] = round(37.574-p['y']/111320, 7)
            writer.writerow(p)
            print(p['id'], p['x'], p['y'], p['outside'], file=g)
    report = dict(total=len(points), groups=Counter(p['type'] for p in points),
                  outside=Counter(p['type'] for p in points if p['outside']), districts=len({p['district'] for p in points if p['district']}),
                  bus_review=dict(reviewed), bus_review_sha256=digest(output/'BusChecks.csv'),
                  source={name: digest(cache/name) for name in ['OA-21232.csv', 'OA-22160.csv','OA-15067-60.xlsx']},
                  bikes_sha256=bikes['sha256'], osm_sha256=tags['pbf_sha256'], origin_sha256=digest(output/'Origins.csv'))
    (output/'Inventory.json').write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n')
    print(report)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('cache', type=Path)
    parser.add_argument('--destination', type=Path, default=OUTPUT)
    args = parser.parse_args()
    make(args.cache, args.destination)
