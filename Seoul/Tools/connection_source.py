"""Freeze the input records used to audit links from Gwanghwamun to Sinchon.

This step needs pyosmium. The geometry compiler runs independently of it.
The extraction keeps OSM node IDs, because proximity does not imply a junction.
"""
import csv
import hashlib
import json
import math
import sys
from pathlib import Path

REF = Path(__file__).resolve().parents[1]/'Reference/Connections'
# Way sequences traced in both directions. Repeated ways at a split must
# connect via a shared node. Some sequences use part of their first/last way.
WEST = [616037664,1266736990,1084173181,908603619,1153283298,1497035563,
        1497034645,196075801,1153283303,78594887,1497011720,1497011739,
        1497011741,99364613,99364603,204778118,825346358,204778128,1496980958,
        1441985166,204778122,1504807475,1178747970,246158664]
EAST = [516372147,618545800,219839090,1178739306,1358895718,1504803469,
        338082907,1441985165,1497037013,99364608,99364601,825346357,
        825346355,825346356,825346359,1497011734,516417603,1153283302,
        1497035564,1153283300,1153283297,825346360]
BRANCHES = [
    [78594887,1497011719,78594888,99364613],
    [1497011741,99364588], [825346356,1497011718,1497011729,1497011730,1497011731,1497011733,516417603],
    [524128557,1497011729], [516177113,825346358], [99364601,99364616],
    [1496980958,1178724926,1496980957], [516736340,1497037013],
    [222843830,1495371406,1509406016], [37399752,141957153,142077711],
    [517328038,464155346,1497011720], [464155347,78594887], [1497011741,1168305918],
    [495905371,37399752], [37399752,1084408271],
    [495905370,142077711], [142077711,495905369],
]
TUBES = {1497011739,78594888,825346359,1497011731,204778128,99364608,141957153,1495371406}
# National link identifiers. Keep both carriageways, including the split
# official links of Geumhwa. Use directed lane counts, not whole-tunnel totals.
LINKS = """
1000048801 1000049001 1000048901 1000048701 1000032100 1000032200
1120006304 1120006312 1120006404 1120006413 1120004001 1120003901
1120023500 1120023501 1120023400 1120023401 1120019600 1120019601
1120019500 1120019501 1000049402 1000049301 1000049101 1000049102
1000049201 1000007904 1000008004 1000007903 1000008003 1120006305
1120006405 1120006303 1120006403 1120006306 1120006406 1120006302
1120006402 1120006410 1120006310 1000007907 1120004905
""".split()
NAMES = ('사직터널(구)','사직터널(신)','금화터널','중앙지하보차도')
GATE = 5799952872
ORIGIN = (126.977,37.574)
DX = 111320*math.cos(math.radians(ORIGIN[1]))


def xy(lon,lat):
    return [round((lon-ORIGIN[0])*DX,2),round((ORIGIN[1]-lat)*111320,2)]


def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def extract(folder, national, inventory):
    import osmium
    REF.mkdir(exist_ok=True)
    paths=[WEST,EAST,*BRANCHES]
    paths+=[[464156013,37402394,78594887],[464155348,464155349,464155347,464156013]]
    need={way for group in paths for way in group}|{464156009}
    pbf=folder/'Seoul.osm.pbf'
    streets=folder/'Atlas/roads.jsonl'
    inputs={p.name if p!=national else 'MOCT_LINK.jsonl':digest(p) for p in [pbf,streets,national,inventory,folder/'TData-10144.csv']}
    ways={}
    restrictions=[]
    gate=None
    for f in osmium.FileProcessor(str(pbf)).with_locations():
        if f.is_node() and f.id==GATE:
            gate=[f.id,dict(f.tags),xy(f.location.lon,f.location.lat)]
        if f.is_way() and f.id in need:
            t=dict(f.tags)
            assert t['highway'] in {'primary','tertiary','primary_link','secondary','tertiary_link','service','living_street','residential'}
            assert t.get('oneway') in ('yes','no',None)
            assert all(t.get(key) not in ('no','private','customers') for key in ('motorcar','access','vehicle','motor_vehicle'))
            assert (t.get('tunnel')=='yes')==(f.id in TUBES)
            ways[f.id]={'tags':t,'nodes':[[v.ref,*xy(v.lon,v.lat)] for v in f.nodes]}
        if f.is_relation() and f.tags.get('type','').startswith('restriction'):
            members=[[v.ref,v.type,v.role] for v in f.members]
            if any(i in need and k=='w' for i,k,_ in members):
                restrictions.append([f.id,dict(f.tags),members])
    assert ways.keys()==need and gate and gate[1]['name']=='연세대 정문'
    ties={}
    for group in paths:
        for a,b in zip(group,group[1:]):
            ids={q[0] for q in ways[a]['nodes']}&{q[0] for q in ways[b]['nodes']}
            assert len(ids)==1,(a,b,ids)
            ties[f'{a}/{b}']=ids.pop()
    # The loop shares two real junctions with the same street.
    for a,b in ((464155346,464155348),(464155348,464156009)):
        loop_nodes={v[0] for v in ways[a]['nodes']}&{v[0] for v in ways[b]['nodes']}
        assert len(loop_nodes)==2
        ties[f'{a}/{b}']=sorted(loop_nodes)
    atlas=[]
    bus=set()
    with streets.open(encoding='utf-8') as fp:
        for row in map(json.loads,fp):
            if row[7]=='busway':
                bus.add(row[2])
            if row[2] in need:
                atlas.append(row)
    assert set(q[2] for q in atlas)==need-TUBES
    import struct
    official={}
    for line in national.open(encoding='utf-8'):
        i,m,c=json.loads(line)
        if m[0] not in LINKS:
            continue
        buf=bytes.fromhex(c)
        marker,kind,n=struct.unpack_from('<BII',buf)
        assert marker==1 and kind==2 and m[5]=='0'
        points=[[round(x,3),round(y,3)] for x,y in struct.iter_unpack('<2d',buf[9:])]
        assert len(points)==n and len(points)>=2
        official.setdefault(m[0],[]).append([i,m[1:],points])
    assert set(official)==set(LINKS),set(LINKS)-set(official)
    facilities={}
    with inventory.open(encoding='utf-8-sig',newline='') as fp:
        for r in csv.reader(fp):
            if r[0] in NAMES and r[7]=='서울특별시':
                xy1=xy(float(r[12]),float(r[11]))
                xy2=xy(float(r[14]),float(r[13]))
                facilities[r[0]]=dict(ends=[xy1,xy2],length=float(r[15]),width=float(r[16]),
                    walk=float(r[17]),height=float(r[18]),lanes=int(r[19]),year=int(r[20]),as_of=r[-1])
    assert set(facilities)==set(NAMES)
    junctions={}
    with (folder/'TData-10144.csv').open(encoding='utf-8-sig',newline='') as fp:
        for row in csv.reader(fp):
            if row[0] in {'1813','1857','3126','3225','3955','2419','2457','2444','2459','3665','3458'}:
                junctions[row[0]]=[row[1],xy(float(row[3]),float(row[2]))]
    assert junctions['2459'][0]=='연세대' and junctions['1813'][0]=='광화문'
    result=dict(sources=inputs,paths=paths,joins=ties,gate=gate,junctions=junctions,
                tunnels=facilities,national=official,ways=ways,restrictions=restrictions,atlas=atlas,bus_only=sorted(bus))
    (REF/'Source.json').write_text(json.dumps(result,ensure_ascii=False,separators=(',',':'))+'\n')
    print(len(ways),'OSM ways,',sum(1 if isinstance(x,int) else len(x) for x in ties.values()),'verified node joins,',len(official),'national links,',len(facilities),'inventory records')


if __name__=='__main__':
    extract(*(Path(s) for s in sys.argv[1:]))
