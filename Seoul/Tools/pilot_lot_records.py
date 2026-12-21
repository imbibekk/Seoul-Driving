"""Read-only provenance for the footprint parts withheld from road surfaces."""
from collections import Counter,defaultdict
import struct

from pilot_records import load,sha


def verified(data,inputs):
    binary='Content/Metro/PilotFootprints.bin'
    file=data.parents[1]/binary
    survey=load(data/'Footprints.json')
    checks=load(data/'StreetReview.json')
    rules=load(data/'Rules.json')
    if (sha(file)!=survey['overlay_sha256'] or inputs[binary]!=survey['overlay_sha256'] or
            survey['street_sha256']!=sha(data/'StreetReview.json') or
            survey['parcel_sha256']!=sha(data/'ParcelPlan.json') or
            survey['national_sha256']!=checks['national_sha256'] or
            survey['planning_sha256']!=load(data/'Comparison.json')['planning_sha256'] or
            checks['lines_sha256']!=sha(data/'CurrentLines.csv') or
            survey['blocks_sha256']!=load(data/'Spans.json')['blocks']):
        raise ValueError('Road and provisional building evidence disagree')
    register={}
    for review in checks['streets']:
        for item in review['items']:
            if 'register' not in item:
                continue
            fields=item['register']['fields']
            if (not .995<=item['register']['overlap']<=1 or
                    item['tag'].split('-')[0]!='g'+str(fields['A0']) or
                    any(fields[k] for k in ('A9','A11','A13','A16','A24','A25','A26')) or
                    not item['boxes'] or not set(item['boxes'])<=checks['images'].keys() or
                    item['tag'] in register or not item['national']):
                raise ValueError('Mismatched building record for '+item['tag'])
            register[item['tag']]=item
    by_road=defaultdict(list)
    buf=file.read_bytes()
    header,count=struct.unpack_from('<II',buf)
    if header!=0x31545046 or count!=len(survey['changes']):
        raise ValueError('Footprint overlay size mismatch')
    kinds=Counter()
    cursor=8
    used=set()
    for change in survey['changes']:
        x,y,slot,size,x0,y0,x1,y1,parts,vertices,corners=struct.unpack_from('<4i4f3i',buf,cursor)
        cursor+=44
        key=change['source']
        ends=struct.unpack_from(f'<{parts}i',buf,cursor)
        cursor+=4*parts
        xy=struct.unpack_from(f'<{2*vertices}f',buf,cursor)
        cursor+=8*vertices
        triangles=struct.unpack_from(f'<{corners}i',buf,cursor)
        cursor+=4*corners
        area=0.
        start=0
        for end in ends:
            if not start+3<=end<=vertices:
                raise ValueError('Invalid footprint ring')
            points=list(zip(xy[2*start:2*end:2],xy[2*start+1:2*end:2]))
            if any(not (x0-.02<=a<=x1+.02 and y0-.02<=b<=y1+.02) for a,b in points):
                raise ValueError('Replacement footprint extends beyond source')
            area+=abs(sum(a*d-b*c for (a,b),(c,d) in zip(points,points[1:]+points[:1])))/2.
            start=end
        kind='trim' if parts else 'withhold_solid'
        if (not key.startswith('g') or key in used or size<3 or change['tile']!=f'{x}_{y}'
                or slot!=change['index'] or parts!=change['pieces'] or kind!=change['action']
                or start!=vertices or corners%3 or any(not 0<=v<vertices for v in triangles)
                or abs(change['remaining_m2']-area)>max(.08,.002*area)
                or not 0<=area<change['area_m2'] or not change['roads']):
            raise ValueError('Invalid provisional footprint '+key)
        used.add(key)
        kinds[kind]+=1
        extra={}
        if key in register:
            record=register[key]
            review=change['review']
            tiny=(key=='g12089-11' and kind=='withhold_solid' and
                  4.5<change['area_m2']<4.9 and review['zone_fraction']>.999 and
                  abs(change['area_m2']-review['road_area_m2'])<.01)
            if ((kind!='trim' and not tiny) or record['register']['record']!=review['cadastral_row'] or
                    record['marked_intersections']!=review['markings'] or
                    record['tile']!=change['tile'] or record['slot']!=slot):
                raise ValueError('Source review missing for '+key)
            extra=dict(register_row=review['cadastral_row'],extent=review['boundary'],
                       city_markings=review['markings'],aerial=list(record['boxes']))
        edges=defaultdict(list)
        for road in change['roads']:
            for edge in road['edges'] if 'edges' in road else [road['edge']]:
                if not 0<=edge<rules['edges']:
                    raise ValueError('Invalid supporting edge')
                edges[edge].append(road)
        for edge,proof in edges.items():
            by_road[edge].append(dict(shape=key,action=kind,original_m2=change['area_m2'],
                retained_m2=change['remaining_m2'],records=proof,**extra))
    if (cursor!=len(buf) or not register.keys()<=used or
            any(survey['summary'][k]!=v for k,v in kinds.items())):
        raise ValueError('Incomplete building review')
    return dict(by_road)
