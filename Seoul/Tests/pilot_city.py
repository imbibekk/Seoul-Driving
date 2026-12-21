"""Exercise the installed agent against the matching local city files."""
import csv
import json
from pathlib import Path
import sys
import math
import hashlib

city=Path(sys.argv[1]).resolve()
sys.path.insert(0,str(city.parent/'Seoul/Tools'))
from pilot_client import Places,Game,DATA
from pilot_city_nearby import building_gap,closest
from seoul_agent import Service

def read(path):
    return json.loads(path.read_bytes())

def check():
    m=read(city/'Manifest.json')
    for k,digest in m['files'].items():
        assert hashlib.sha256((city/'tiles'/(k+'.js')).read_bytes()).hexdigest()==digest,k
    agent=Service(Game())
    p=agent.places
    assert len(p.anchors)==27
    assert len({p.items[p.index[k]]['district'] for k in p.anchors if k.startswith('landmark-')})==25
    for key,a in p.anchors.items():
        i=p.index[key]
        assert [float(p.starts[i][s]) for s in 'xy']==a['car']
        point={'lat':a['lat'],'lon':a['lon']}
        nearby=agent.call('nearest_location',dict(**point,radius_m=1,limit=40))
        assert any(r['id']==key and r['distance_to_feature_m']<.02 for r in nearby['items'])
        route=agent.call('inspect_kakao_route',dict(origin=key))
        assert route['feature_anchor']['geometry_verified']==False
        assert route['road_start']['edge']==int(p.starts[i]['edge'])
        if a['alias']:assert p.search(a['alias'],group='landmark')[0]['id']==key
        block=agent.call('inspect_city_block',dict(**point,limit=12,radius_m=100))
        assert not block['geometry_verified']
        assert key in [v['id'] for v in block['places']],key
        assert block['streets'] and block['driving_links'],key
        if key!='start-yonsei':
            assert any(v['distance_m']==0 for v in block['buildings']),key
        if key=='start-palace':
            assert block['buildings'][0]['id']=='mesh:gate'
            assert '37.5746384,126.9772158' in route['url']
        if key=='landmark-9':
            assert any(b['outline']=='repaired' and b['distance_m']==0 for b in block['buildings'])
    assert closest([8,2],[[1,0],[7,0],[9,0]])[0]==(2,(8,0))
    assert building_gap((4,4),[[0,0],[0,8],[8,8],[8,0]],[[[3,3],[3,5],[5,5],[5,3]]],[])==1
    with (city/'Coverage.csv').open(encoding='utf-8-sig') as f:
        rows=list(csv.DictReader(f))
        assert len(rows)==26 and sum(int(r['place_spot_checks']) for r in rows)==27
        assert sum(int(r['outline_unresolved']) for r in rows)==0
        assert all(r['kakao_geometry_verified']=='0' for r in rows)
    print('All',len(m['files']),'digests, 27 site checks, road starts, local spatial lookups and aliases passed')

if __name__=='__main__':check()
