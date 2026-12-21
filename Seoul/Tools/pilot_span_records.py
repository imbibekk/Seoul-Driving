"""Standalone verification of elevated structures over ground streets."""
import math
import struct

from pilot_records import load,sha


# The official length describes the station, not a measured road clearance.
# Each reviewed association requires a station node inside the original shell
# and at least two elevated railway ways running the length of that shell.
STATION_SOURCE='https://data.seoul.go.kr/dataList/OA-11572/S/1/datasetView.do'
STATION_SHA='3d6b2a63921ea04054a9d25701fb41a6189b79b6548772f55b49f74799fd2cbe'
# OSM building way -> CSV serial, line, Korean name and published length in m.
HALLS={574636020:(20,2,'뚝섬',205),574636021:(21,2,'성수',205),
       380855815:(95,4,'불암산',205),626515823:(96,4,'상계',205),
       626515820:(97,4,'노원',205),381159450:(98,4,'창동',205),
       946455007:(235,7,'자양',165)}


def check_station(item):
    station=item.get('station')
    expected=HALLS.get(item['way'])
    if not station and not expected:
        return None
    if not expected or not station:
        raise ValueError('Missing association with the station register')
    tags=item['tags']
    paths=station['tracks']
    key=tuple(station[k] for k in ('serial','line','name','length_m'))
    if (key!=expected or station['source']!=STATION_SOURCE or station['sha256']!=STATION_SHA
            or station['floors']!='3F' or tags.get('building')!='train_station'
            or tags.get('building:levels','3')!='3' or int(tags.get('layer','0'))<1
            or station['node']<=0 or station['node_name']!=station['name']
            or len({v['way'] for v in paths})!=len(paths) or len(paths)<2
            or any(v['bridge'] not in ('yes','viaduct') or v['way']<=0 or v['layer']<1
                   or not (.85*key[3]<=v['inside_m']<=1.2*key[3]) for v in paths)):
        raise ValueError('Unconfirmed station opening at '+str(item['way']))
    return station


def check_platform(item):
    """Jungnang is a national rail stop outside the station building table.
    Require an independent city station point and four raised railway links
    across the full outline, alongside the mapped through-road."""
    p=item.get('platform')
    if item['way']!=330258695:
        if p:raise ValueError('Unexpected platform')
        return None
    if (not p or p['name']!='중랑' or p['node_name']!='중랑' or p['node']!=1458109500 or
            p['origin']!='rail-1201' or p['line_name']!='중앙선' or p['through_way']!=468219628 or
            len(p['tracks'])!=4 or p['length_m']!=round(sum(t['inside_m']for t in p['tracks'])/4,2) or
            not p.get('length_basis') or
            item['tags'].get('building')!='train_station' or item['tags'].get('layer')!='1' or
            sorted(t['way']for t in p['tracks'])!=[405047349,405047350,405047359,405047361] or
            any(t['bridge']!='yes' or t['layer']!=1 or not 211<t['inside_m']<217 for t in p['tracks'])):
        raise ValueError('Invalid Jungnang platform observation')
    return p

def lower_surface(tags, height, station=None):
    """Return a recorded clearance when available and label all estimates."""
    if tags.get('min_height') and float(tags['min_height'])>0:
        return float(tags['min_height']), 'mapped lower surface'
    if (tags.get('building:min_level','').isdigit() and tags.get('building:levels','').isdigit()
            and 0<int(tags['building:min_level'])<int(tags['building:levels'])):
        return height*int(tags['building:min_level'])/int(tags['building:levels']), 'modelled from mapped floors'
    if tags.get('building')=='bridge':
        return height-min(3.45,height*.34), 'estimated bridge underside'
    if station and station.get('origin')=='rail-1201':
        # Match the upper deck of the rail underpass. Neither the platform
        # width nor its track elevation is supplied as a survey datum.
        if not all(math.isfinite(station[q]) for q in ('terrain_high_m','road_high_m')):
            raise ValueError('Missing hall elevations')
        floor=max(station['terrain_high_m']+2.45,station['road_high_m']+5.67)
        return floor, 'estimated from the road beneath four raised railway tracks'
    if station:
        # Keep the pre-existing roof and an estimated two storeys of
        # separation. Allow a thinner shell within 0.75 m of that profile
        # to accommodate the smoothed terrain near banks or embankments.
        floor=max(height*2/3,station['terrain_high_m']+2.45,station['road_high_m']+4.35)
        if (not all(math.isfinite(station[q]) for q in ('terrain_high_m','road_high_m'))
                or station['terrain_high_m']+.02<station['road_high_m'] or floor>height*2/3+.75):
            raise ValueError('Station height outside grade tolerance')
        return floor, 'estimated from three floors, elevated tracks and local terrain'
    raise ValueError('Missing vertical separation')


def encode(spans):
    binary=bytearray(struct.pack('<II',0x314e5053,len(spans)))
    seen=set()
    for item in spans:
        key=tuple(map(int,item['tile'].split('_')))+(item['block'],)
        tags=item['tags']
        official=check_station(item) or check_platform(item)
        floor,method=lower_surface(tags,item['height_m'],official)
        if official and abs(floor-official['road_high_m']-item['clearance_m'])>.001:
            raise ValueError('Incorrect road clearance')
        bounds=item['bounds']
        outline=item['outline']
        if (len(outline)!=item['vertices'] or any(len(q)!=2 or not all(map(math.isfinite,q)) for q in outline)
                or bounds!=[fn(p[i] for p in outline) for fn in (min,max) for i in range(2)]):
            raise ValueError('Invalid outline '+str(key))
        # Binary discriminator for a national railway platform.
        kind=100 if item.get('platform') else official['line'] if official else (2 if tags['building']=='train_station' else 1)
        if (key in seen or not item['links'] or item['links']!=sorted(set(item['links'])) or
                not 3<=item['vertices']<20000 or len(bounds)!=4 or not all(math.isfinite(q)for q in bounds)
                or bounds[0]>=bounds[2] or bounds[1]>=bounds[3] or method!=item['method'] or
                abs(floor-item['floor_m'])>.001 or not 4.2<=item['clearance_m']<=80. or
                item['roof_m']-item['floor_m']<1.65 or item['roof_m']>item['height_m']+.01):
            raise ValueError('Invalid raised structure '+str(key))
        seen.add(key)
        binary.extend(struct.pack('<5i6f',*key,item['vertices'],kind,*bounds,item['floor_m'],item['roof_m']))
    return bytes(binary)


def verify_spans(data,inputs):
    path=data.parents[1]/'Content/Metro/PilotSpans.bin'
    if not path.exists() and not (data/'Spans.json').exists() and 'Content/Metro/PilotSpans.bin'not in inputs:
        return {}
    info=load(data/'Spans.json')
    compare=load(data/'Rules.json')
    if (info['source']!=compare['osm_sha256'] or info['graph']!=compare['graph_sha256'] or
            info['rail']!=sha(data.parent/'Metro/Rail.json') or
            info['sha256']!=sha(path) or sha(path)!=inputs['Content/Metro/PilotSpans.bin'] or
            not info['structures'] or encode(info['structures'])!=path.read_bytes()):
        raise ValueError('Overhead structure survey is stale')
    if {s['way'] for s in info['structures'] if s.get('station')}!=set(HALLS):
        raise ValueError('Incomplete station clearance checks')
    if len([s for s in info['structures'] if s.get('platform')])!=1:
        raise ValueError('Missing platform crossing')
    links={}
    for item in info['structures']:
        for k in item['links']:
            if not 0<=k<compare['edges']:
                raise ValueError('Unknown ground link')
            links.setdefault(k,[]).append(item)
    if len(links)!=info['links'] or len(info['structures'])!=info['count']:
        raise ValueError('Wrong number of overhead structures')
    return links


def summarise_passes(entries):
    return dict(origins=len({v['index'] for v in entries}),
        structures=len({(v['tile'],v['block']) for v in entries}),passes=len(entries),
        interpolated_only=sum(not v['samples'] for v in entries),
        minimum_m=min((v['minimum_m'] for v in entries),default=None),
        samples=sum(v['samples'] for v in entries))


def verify_passes(data, out, positions):
    info=load(out/'OverheadPasses.json')
    spans=load(data/'Spans.json')
    if (info['positions']!=sha(out/'Positions.json') or info['structures']!=sha(data/'Spans.json')
            or positions['partial'] or info['summary']!=summarise_passes(info['passes'])):
        raise ValueError('Underpass measurements are stale')
    structures={(v['tile'],v['block']):v['way'] for v in spans['structures']}
    edges=load(data/'Rules.json')['edges']
    hits={}
    for entry in info['passes']:
        k=entry['tile'],entry['block']
        i=entry['index']
        if (structures.get(k)!=entry['way'] or not 0<=i<positions['count'] or
                (i,k) in hits or not entry['edges'] or entry['edges']!=sorted(set(entry['edges'])) or
                any(not 0<=e<edges for e in entry['edges']) or
                not 0<=entry['samples']<=positions['samples'] or
                not 0<=entry['intervals']<=positions['samples'] or
                not entry['intervals']+entry['samples'] or
                not 0.<=entry['path_m']<=entry['intervals']*(positions['max_step_m']+.01) or
                not 3.0<=entry['minimum_m']<=100.):
            raise ValueError(f'Incorrect pass or insufficient simulated clearance at {i} under {k}')
        hits[i,k]=entry
    return hits
