"""Check the actual shipped map files, including rounded road strip coordinates."""
import argparse
import csv
import json
from pathlib import Path
import sys
from collections import Counter
import shapely as geo

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Tools'))
from pilot_city_nearby import nearby, unpack
from pilot_client import DATA, DEGREES_X, DEGREES_Y


def check(city):
    m=json.loads((city/'Manifest.json').read_bytes())
    def tile(key):
        return unpack(city/'tiles'/(key+'.js'),key,m['files'][key])

    def find(key):
        typ,cell,index=key.split(':')
        return next(row for row in tile(cell)[int(typ=='r')] if row[0]==int(index))

    def building(key):
        b=find(key)
        if key in m['passages']:
            assert not m['passages'][key].get('top') or m['passages'][key]['floor']>2.5
            return geo.Polygon()
        shapes=[b[6:8]]+(b[9] if len(b)>9 else [])
        return geo.union_all([geo.Polygon(*part).buffer(0) for part in shapes])

    def street(key):
        r=find(key)
        line=geo.LineString(r[5])
        if len(r)==7:
            return line,line.buffer(r[3]/2,cap_style='flat')
        pts,left,right=r[5],r[7],r[8]
        assert len(pts)==len(left)==len(right)
        panels=[geo.Polygon([a,b,d,c]).buffer(0)
                for a,b,c,d in zip(left,left[1:],right,right[1:])]
        return line,geo.union_all(panels)

    checks=tile('audits')
    with (DATA/'YonseiReviewQueue.csv').open(encoding='utf-8-sig') as f:
        queue=list(csv.DictReader(f))
    assert len(queue)==len(checks)==127
    profiles=json.loads((DATA/'StreetFits.json').read_bytes())['streets']
    assert len(profiles)==93
    for key,section in profiles.items():
        row=find(key)
        for name,column in zip(('axis','left','right'),(5,7,8)):
            assert row[column]==section[name],(key,name)
    for i,(site,source) in enumerate(zip(checks,queue),1):
        assert site['id']==i and site['block']==source['building_id']
        assert site['map']==source['kakao'] and site['origin']==source['origin_id']
        assert site['map'].startswith('https://map.kakao.com/link/map/')
        assert abs(sum(geo.Polygon(*r).area for r in site['previous'])-site['area'])<.001
        assert site['area']>0
        # Check that the block inspector sees the very same correction as the map.
        block=nearby(37.574-site['y']/DEGREES_Y,126.977+site['x']/DEGREES_X,
                     radius_m=.2,limit=12,city=city)
        match=next(row for row in block['street_checks'] if row['id']==f'check-{i}')
        assert match['distance_m']==0 and match['kakao_reference']==site['map']
        assert match['sample_origin']==site['origin'] and match['street']==site['street']
        assert match['building']==site['block'] and match['method']==site['method']
        assert match['initial_overlap_m2']==site['area'] and match['game_overlap_m2']==0
        assert match['matching_starts']==site['departures']
        area=building(site['block'])
        axis,surface=street(site['street'])
        assert area.is_empty==(site['method'] in ('deck','clear'))
        assert area.intersection(axis).length<.001,site['id']
        assert area.intersection(surface).area<.001,(site['id'],area.intersection(surface).area)
    with (DATA/'KakaoChecks.csv').open(encoding='utf-8-sig') as f:
        spare=[r for r in csv.DictReader(f) if r['centreline_through_building']=='True']
    assert len(spare)==2
    for prior in spare:
        area=building(prior['building_id'])
        line,surface=street(prior['street_id'])
        assert not area.is_empty and prior['street_id'] in profiles
        assert area.intersection(line).length<.001
        assert area.intersection(surface).area<.001,(prior['street_id'],area.intersection(surface).area)
    print('Agent returned all',len(checks),'street checks and both older overlaps are clear')
    print(len(profiles),'map profiles and',len(checks),'pairs passed after serialization',dict(Counter(r['method'] for r in checks)))


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('city',type=Path)
    check(parser.parse_args().city)
