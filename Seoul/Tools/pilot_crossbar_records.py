"""Read and verify signal setbacks inferred from marked crossings."""
from __future__ import annotations

import math
import struct
from pilot_records import load,rows,sha


# Existing vehicle signal approaches reviewed against Seoul crosswalks
# and aerial photographs. None of these entries is a surveyed bar.
# A pedestrian signal is independent of the vehicle approach light.
# The listed links run from junction to upstream. Keep every vertex.
REVIEWED = {
    # Godeok Business Valley. The road crosses two north and south lanes.
    # These are district points. The modeled spans are not survey widths.
    370549: ('06-0000055883', '2', 'district pin', 901451823, 3590, (370549,)),
    370553: ('06-0000055884', '2', 'district pin', 901451823, 3590, (370553,370555)),
    370584: ('06-0000055885', '2', 'district pin', 1188315031, 3590, (370584,370586)),
    57380: ('06-0000038064', '1', 'district pin', 465439257, 3110, (57380,)),
    # 독산로50길 at 독산로, reviewed against the aerial and the northbound 507.
    242311: ('06-0000004026', '2', 'city pin', 393461234, 1469, (242311,)),
    436995: ('06-0000020737', '1', 'A004_A', 379537218, 132, (436995,436997,436999,439042)),
    438003: ('06-0000015150', '2', 'district pin', 635356834, 132, (438003,438005)),
    # Jamwon-ro at Sinbanpo-ro 33-gil. The district record, city polygon
    # and June 2026 street view corroborate this oblique crossing. The
    # foot crossing itself is unsignalized. Keep the vehicle signal.
    426544: ('06-0000006760', '1', 'A004_A', 418110858, 3543, (426544,)),
}


def registration(edge):
    return 'district' if edge == 426544 else 'both'


def reviewed_skew(edge):
    # Apply the wider angle only to the corroborated side street.
    return .38 if edge == 426544 else .25


def corroborated(item, source):
    if item.get('method')!='reviewed arm':
        return (item['source'] in ('registered','A004_A','Seoul','OSM') and source['signal']=='2')
    k=item['edge']
    if k not in REVIEWED:
        return False
    code,signal,family,way,group,path=REVIEWED[k]
    return (item['register']==code and source['signal']==item['pedestrian_signal']==signal and
            item['source']==family and item['osm_way']==way and item['signal']==group and
            tuple(item['approach'])==path and item['upstream_edge']==path[-1] and item['crossing_edge'] in path)


def encode(doc):
    n=doc['edges']
    data=bytearray(struct.pack('<4i',0x31425A50,n,doc['base_count'],len(doc['holds'])))
    used=set()
    last=-1
    for row in doc['holds']:
        i,j=row['edge'],row['upstream_edge']
        record=row['record']
        d=row['setback_m']
        if (not last<i<n or not 0<=j<n or not 0<=record<40281 or record in used or
            not 0<row['osm_way']<2**63 or not 0<=row['node'] or not 0<=row['signal'] or
            not 0<=row['crossing_edge']<n or not 0.<=row['skew']<=(reviewed_skew(i)+.0001 if row.get('method')=='reviewed arm' else .2251) or
            not 7.<=row['baseline_m']<=13. or not row['baseline_m']+2.5<=d<=42. or
            not 0.<row['crossing_m']<row['near_m'] or
            not abs(d-row['near_m']-3.)<=.0011 or
            not all(math.isfinite(row[k])for k in ('east','south'))):
            raise ValueError('Invalid crossing estimate')
        last=i
        used.add(record)
        data.extend(struct.pack('<iiiQfii',i,row['signal'],row['node'],row['osm_way'],d,record,j))
    return bytes(data)


def verify(data,inputs=None,*,metro=None,context=None):
    ref=context or data
    city=ref.parents[1]/'Content/Metro'
    path=data/'CrosswalkHolds.json'
    binary=(metro or city)/'PilotCrossbars.bin'
    book=ref.parent/'Footways'/'CrossingDecisions.csv'
    for item in (path,binary,book,city/'PilotBars.bin'):
        if not item.is_file():
            raise ValueError(f'Missing signal control evidence: {item.name}')
    doc=load(path)
    if (doc['graph']!=load(ref/'Rules.json')['graph_sha256'] or
        doc['inventory']!=sha(book) or doc['base']!=sha(city/'PilotBars.bin') or
        doc['binary']!=sha(binary) or doc['count']!=len(doc['holds']) or not doc['count'] or
        (inputs is not None and any(inputs.get(name)!=sha(f) for name,f in (
          ('Reference/Pilot/CrosswalkHolds.json',path),('Content/Metro/PilotCrossbars.bin',binary),
          ('Reference/Footways/CrossingDecisions.csv',book)))) or
        binary.read_bytes()!=encode(doc)):
        raise ValueError('Unexpected pedestrian crossing references')
    base=(city/'PilotBars.bin').read_bytes()
    if doc['base_count']!=struct.unpack_from('<I',base,8)[0] or doc['edges']!=struct.unpack_from('<I',base,4)[0]:
        raise ValueError('Changed number of signal approaches')
    used={i[0] for i in struct.iter_unpack('<iiiQfii',base[12:])}
    found={r['edge']:r for r in doc['holds']}
    if used.intersection(found):raise ValueError('Crossing estimate replaced a signed approach')
    keys={r['record']:r for r in doc['holds']}
    for j,source in enumerate(rows(book)):
        item=keys.pop(j,None)
        if item is None:continue
        if (not corroborated(item,source) or
            item['source']!=source['source'] or item['register']!=source['register'] or
            source['match']!=registration(item['edge'])):
            raise ValueError('Changed pedestrian crossing')
    if keys:raise ValueError('Unmatched pedestrian crossing')
    return found

