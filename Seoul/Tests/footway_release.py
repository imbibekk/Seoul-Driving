"""Check that the offline maps, their source tables and tested Mac starts agree.

Run from the released source or supply the root of the release. This is read
only and uses Python's standard library. It does not open the app or network.
"""
import csv
import hashlib
import json
import math
from pathlib import Path
import re
import struct
import sys

from footways import ROOT, REF, record


def read_rows(file):
    with file.open(encoding='utf-8-sig',newline='') as f:
        yield from csv.DictReader(f)


def embedded(file,key):
    return json.loads(re.search(r'^const '+key+'=(.*)$',file.read_text(),re.MULTILINE).group(1).rstrip(";"))


def digest(file):
    return hashlib.sha256(file.read_bytes()).hexdigest()


def verify(release):
    street=release/'Street'
    field=release/'Field'
    ui=embedded(street/'index.html','data')
    assert ui==embedded(field/'Footways.html','data')
    lookup=embedded(street/'Locations.html','geo')
    assert lookup==embedded(field/'Locations.html','geo')
    assert digest(street/'Locations.csv')==digest(field/'Locations.csv')
    stats=record('Checks')
    graph=record('Network')
    assert ui['walks']==graph['routes'] and ui['crossings']==record('Banks')['active']
    assert ui['hits']==stats['gameplay']['independently_matched']
    assert ui['before']==stats['routes']['candidates_in_districts']
    checks={int(v['legacy_id']):v for v in read_rows(REF/'DividerChecks.csv')}
    results=list(read_rows(street/'Locations.csv'))
    jct={int(v['site']) for v in read_rows(field/'Driving.csv')}
    assert len(jct)==1698
    assert len(checks)==len(lookup['cases'])==len(results)
    assert {int(v['previous_route']) for v in results}==set(checks)
    for v,details in zip(lookup['cases'],results):
        key=v[0]
        entry=checks[key]
        assert int(details['previous_route'])==key
        assert int(details['closest_junction'])==v[14] and v[14] in jct
        assert int(details['divider_sections_checked'])==int(entry['tested_sections'])==v[17]
        assert int(details['closest_current_walk'])==int(entry['nearest_current_route'])==v[18]
        assert float(details['distance_to_walk_m'])==float(entry['point_to_route_m'])==v[19]
        assert details['mapped_routes_at_marker']==entry['mapped_at_marker']==' '.join(map(str,v[20]))
        assert details['mapped_routes_in_any_section']==entry['mapped_in_any_section']==' '.join(map(str,v[21]))
        assert any(lookup['old'][local][0]==key for local in v[12])
    pairs=json.loads((street/'Passing.json').read_bytes())
    assert pairs['network']==graph['sha256'] and pairs['sites']==[s['pair'] for s in ui['sites']]
    assert len(pairs['sites'])==25
    starts=list(read_rows(street/'Starts.csv'))
    assert len(starts)==50
    corners=record('Corners')
    positions=list(read_rows(street/'Passing.csv'))
    assert len(positions)==1375
    for k,site in enumerate(ui['sites']):
        name=site['district']
        pair=site['pair']
        assert pair['district']==name==corners[k]['name'] and int(site['id'])==k+1
        assert site['legacy'] in checks
        matches=[t for t in corners[k]['corners'] if t['id']==pair['route'] and t['link']==pair['links']]
        assert matches and pair['image_sha256']==digest(street/pair['photo'])
        walks=[r for r in starts if r['district']==name and r['start']=='on foot']
        drives=[r for r in starts if r['district']==name and r['start']!='on foot']
        assert len(walks)==len(drives)==1
        assert int(walks[0]['old_route_or_current_walk'])==pair['route']
        assert float(walks[0]['target_distance_m'])<.01
        assert int(drives[0]['old_route_or_current_walk'])==site['legacy']
        assert float(drives[0]['target_distance_m'])<=(.01 if name=='Jongno-gu' else 47.02)
        samples=[r for r in positions if r['district']==name]
        assert len(samples)==len(pair['positions'])==55
        assert [v[0] for v in pair['positions']]==[1,*range(4,217,4)]
        offsets=[]
        for row,(tick,ax,ay,bx,by) in zip(samples,pair['positions']):
            assert int(row['route'])==pair['route'] and int(row['tick_24hz'])==tick
            assert math.hypot(bx-ax,by-ay)>=pair['min_separation_m']-.002
            offsets.extend([(float(row['a_east_m'])-ax,float(row['a_south_m'])-ay),
                            (float(row['b_east_m'])-bx,float(row['b_south_m'])-by)])
        assert any(all(math.dist(pos,c['at'])<.002 for pos in offsets) for c in matches)
    frames=list(street.glob('*.png'))
    assert len(frames)==55
    for f in frames:
        assert f.stat().st_size>50000 and digest(f)==digest(field/('Walk_'+f.name))
        with f.open('rb') as file:
            header=file.read(24)
        assert header[:8]==b'\x89PNG\r\n\x1a\n' and struct.unpack_from('>II',header,16)==(1440,810)
    field_data=embedded(field/'index.html',r'\{sites,towns,shots,hasReports\}')
    expected={(int(r['site']),r['selected_id']):r for r in read_rows(field/'Approaches.csv')}
    assert len(expected)==2471
    for site in field_data['sites']:
        for road,_,_,tested in site['r']:
            result=expected.pop((site['id'],str(road)))
            assert tested==[int(result['exact']),result['start_name'],result['start_id'],float(result['from_junction_m'])]
    assert not expected
    for name,checksum in json.loads((field/'Current.json').read_bytes())['sha256'].items():
        assert digest(field/name)==checksum
    print('Verified both street guides,',len(checks),'divider results, 55 captures, 50 player starts, 2,750 replay positions and 2,471 approach choices.')


if __name__=='__main__':
    verify(Path(sys.argv[1]).resolve() if len(sys.argv)>1 else ROOT.parent)
