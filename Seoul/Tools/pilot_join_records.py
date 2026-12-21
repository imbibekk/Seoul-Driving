"""Read verified ramp evidence with the standard library used by the Mac agent."""
import hashlib
import json
import math
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
METRO = ROOT/'Content/Metro'
OUTPUT = ROOT/'Reference/Pilot'

FILES = ('PilotJoins.bin', 'PilotJoinTiles.bin')
REPORT = 'RampJoins.json'
# OSM way -> (first OSM node, graph at junction, graph at tile cut, receiving
# arc, modeled lanes across the prefix, short field note). Compare these
# against the downloaded sources on every build. Never infer from a name.
SITES = {
    554600454: (5352126673,3793,345994,689037,1,'구로중앙로'),
    910060853: (8449957200,24408,343893,686860,1,'오리로 → 신정로'),
    428544127: (4276316582,35840,346247,689355,2,'소월로2길 → 소월로'),
    219137020: (2147528525,89244,345207,688209,2,'연희로 → 성산로'),
    911166322: (436819229,134198,345528,688567,1,'디지털로 → 도림천로'),
    204261526: (2142722973,135823,345918,688961,2,'공항대로 → 안양천로'),
    204261534: (2289557127,135814,345926,688969,1,'안양천로 → 노들로'),
    908313111: (8434124041,182634,347967,691155,1,'진황도로 → 진황도로61길'),
    380851174: (3841556888,219733,348619,691851,1,'보국문로 → 정릉로'),
    97847425: (1132502918,213144,348699,691941,2,'반포대로 → 사평대로'),
    982150253: (11064393975,311002,349621,692883,1,'상계로 → 수락산로'),
}
HOLD = {
    175369944: 'Overlaps the descending approach to 양재지하차도. A shared point does not establish a traversable split.',
    379533774: 'Closed loop returning to the same junction. No second distinct junction or verified passage through the terrain.',
    996172262: 'Wooded approach to a service road. No unambiguous ITS or Seoul T-Data through alignment in the missing section.',
}


def require(condition, why):
    if not condition:
        raise ValueError(why)


def validate(doc,net,tiles):
    require(doc.get('schema')==1 and len(net)>=20 and len(tiles)>=8,'Incomplete ramp ledgers')
    require(doc['files']=={f:hashlib.sha256(b).hexdigest() for f,b in zip(FILES,[net,tiles])},
            'Mismatched ramp evidence')
    tag,n,m,dn,dm = struct.unpack_from('<5I',net)
    key,count = struct.unpack_from('<2I',tiles)
    require(tag==0x3158504c and [n,m]==doc['original'] and [dn,dm]==doc['added'] and
            len(net)==20+12*dn+32*dm and key==0x314a5250 and len(tiles)==8+48*count,
            'Ramp binary layout changed')
    bindings = {}
    for x,y,idx,bits,size,lanes,way,x0,y0,x1,y1 in struct.iter_unpack('<6iQ4f',tiles[8:]):
        ref = (f'{x}_{y}',idx)
        require(ref not in bindings and way in SITES and bits&11==8 and lanes==SITES[way][4] and size>1,
                'Invalid tile binding')
        bindings[ref] = (way,[(x0,y0),(x1,y1)],size)
    require({v['way'] for v in doc['joins']}==set(SITES) and len(doc['joins'])==len(SITES) and
            not set(SITES).intersection(map(int,doc['withheld'])) and
            len(doc['withheld'])+len(SITES)==doc['reviewed'],'Missing ramp audit')
    edges,vertices = set(),set()
    for r in doc['joins']:
        way = r['way']
        ref,a,b,k,lanes,label = SITES[way]
        ids,xy,z = r['nodes'],r['xy'],r['levels_m']
        require(r['anchors']==[a,b] and r['first_osm_node']==ref and r['name']==label and r['incoming'] and
                (ids[0],ids[-1],r['continuation'])==(a,b,k) and len(ids)==len(set(ids))==len(r['edges'])+1 and
                len(ids)>2 and len(xy)==len(z)==len(ids) and all(len(p)==2 for p in xy) and r['model_lanes']==lanes and
                r['model_width_m']==round(3.2*lanes,1) and 0<=r['seam_m']<.08, 'Broken junction metadata')
        run = [math.dist(u,v) for u,v in zip(xy,xy[1:])]
        require(min(run)>.09 and max(run)<5.01 and abs(sum(run)-r['length_m'])<.035 and
                abs(max(abs(u-v)/l for u,v,l in zip(z,z[1:],run))-r['peak_grade'])<.001 and r['peak_grade']<.126,
                'Implausible ramp profile')
        for tile,index in r['tiles']:
            bound = bindings.pop((tile,index),None)
            require(bound and bound[0]==way and max(math.dist(bound[1][j],xy[j]) for j in [0,-1])<.035,
                    'Ramp tile does not match its road')
        for i,v in enumerate(ids[1:-1],1):
            require(n<=v<n+dn and v not in vertices,'Repeated ramp vertex')
            point = struct.unpack_from('<3f',net,20+(v-n)*12)
            require(math.dist(point,(*xy[i],z[i]))<.002,'Ramp vertex changed')
            vertices.add(v)
        for j,edge in enumerate(r['edges']):
            require(m<=edge<m+dm and edge not in edges,'Repeated ramp edge')
            u,v,width,speed,f,number,w = struct.unpack_from('<iiffiiQ',net,20+12*dn+32*(edge-m))
            require([u,v]==ids[j:j+2] and w==way and f in (8,24) and number==lanes and
                    abs(width-lanes*3.2)<.002 and abs(speed*3.6-r['cap_kmh'])<.01,
                    'Ramp arc does not match the GIS record')
            edges.add(edge)
    require(not bindings and len(edges)==dm and len(vertices)==dn,'Unaccounted ramp data')
    return doc


def proof(data=OUTPUT,folder=METRO):
    return validate(json.loads((data/REPORT).read_bytes()),*((folder/name).read_bytes() for name in FILES))


def inspect(archive,origin=None,way=None,edge=None):
    archive.verify()
    doc = proof()
    hits = {}
    if origin is not None:
        start = archive.places.starts[origin]
        key = int(start['edge'])
        if int(start['links']):
            archive.evidence(key)
        for pos in range(int(start['links'])):
            if key not in archive.roads:
                raise ValueError('Missing successor in route evidence')
            hits[key] = pos
            key = archive.roads[key][0]
    records = []
    for row in doc['joins']:
        if way is not None and way!=row['way']:
            continue
        ids = row['edges']
        if edge is not None and edge not in ids:
            continue
        if origin is not None:
            if not any(k in hits for k in ids) or (edge is not None and edge not in hits):
                continue
        entry = {k:v for k,v in row.items() if k not in ('nodes','xy','levels_m')}
        if origin is not None:
            entry['route_steps'] = [hits[k] for k in ids if k in hits]
        records.append(entry)
    if origin is not None:
        records.sort(key=lambda r:r['route_steps'][0])
    withheld = {k:v for k,v in doc['withheld'].items() if way is None or k==str(way)}
    return dict(count=len(records),joins=records,reviewed=doc['reviewed'],note=doc['note'],
                withheld=withheld if origin is None and edge is None else {})

