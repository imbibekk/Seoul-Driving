"""Validate local bus departures against the packed stop and BIS records."""
import csv
import hashlib
import math
import struct
import zlib
from pilot_records import load,sha


def unpack(file):
    payload=file.read_bytes()
    size=struct.unpack_from('<I',payload)[0]
    raw=zlib.decompress(payload[4:])
    if len(raw)!=size:
        raise ValueError('Changed bus data size')
    return raw


def originals(root):
    """Iterate the unmodified stop-to-stop paths in service order."""
    with (root/'services.txt').open(encoding='utf-8-sig',newline='') as f:
        labels=list(csv.reader(f,delimiter='|'))
    raw=unpack(root/'transit.bin')
    tag,num=struct.unpack_from('<II',raw)
    if tag!=0x53425431 or num!=len(labels):
        raise ValueError('Mismatched bus service table')
    off=8
    for leg,label in enumerate(labels):
        count,signs,a,b=struct.unpack_from('<iiff',raw,off)
        off+=16
        if len(label)!=11 or not 3<=count<=5000 or not 0<=signs<=256:
            raise ValueError('Invalid bus leg')
        xy=memoryview(raw)[off:off+8*count]
        off+=8*count
        controls=struct.iter_unpack('<fii',memoryview(raw)[off:off+signs*12])
        off+=signs*12
        yield leg,label,xy,a,b,controls
    if off!=len(raw):
        raise ValueError('Unexpected bus bytes')


def calls(root):
    """Read stop order, virtual-stop flags and measured BIS links."""
    raw=unpack(root/'Field/Bus.bin')
    tag,num=struct.unpack_from('<II',raw)
    if tag!=0x42555333 or not 0<num<=1500:
        raise ValueError('Wrong BIS edition')
    off=8
    for _ in range(num):
        route,count,name=struct.unpack_from('<3i',raw,off)
        off+=12+name
        off+=1+raw[off]*2
        for _ in range(count):
            seq,node,ars,town,x,y,leg,metres,flags,section,n=struct.unpack_from('<4i2f5i',raw,off)
            off+=44
            off+=1+raw[off]*2
            coords=memoryview(raw)[off:off+n*8]
            off+=8*n
            off+=4+struct.unpack_from('<i',raw,off)[0]*12
            yield route,seq,node,leg,flags,section,coords
    if off!=len(raw):
        raise ValueError('Unexpected BIS bytes')


def encode(records):
    result=bytearray(struct.pack('<II',0x31444342,len(records)))
    prior=-1
    for item in records:
        start,count=item['first'],item['vertices']
        a,b=item['before'],item['after']
        if (item['leg']<=prior or not 1<=start<count-4 or count>5000 or len(a)!=len(b) or
                len(a)!=count-start or len(a)>48 or not .978<=item['direction']<=1.00001 or
                not 0<=item['max_trace_offset_m']<=8. or not item['section']):
            raise ValueError('Invalid departure evidence')
        prior=item['leg']
        result.extend(struct.pack('<7i',prior,item['route'],item['sequence'],item['stop_id'],
                                  count,start,item['edge']))
        for old,new in zip(a,b):
            if not math.dist(old,new)<3.65:
                raise ValueError('Excessive bus offset')
            result.extend(struct.pack('<4f',*old,*new))
    return bytes(result)


def sources(data):
    root=data.parents[1]/'Content/Metro'
    current={name:sha(root/name) for name in ('transit.bin','services.txt','Field/Bus.bin')}
    authority=load(data.parent/'Field/Bus.json')
    if (authority['packed']!=current['Field/Bus.bin'] or any(
            current[k]!=authority['sources'][k] for k in ('transit.bin','services.txt'))):
        raise ValueError('BIS and bus source files disagree')
    current['graph']=load(data/'Rules.json')['graph_sha256']
    return current


def verify(data,inputs=None):
    root=data.parents[1]/'Content/Metro'
    file=root/'PilotCoaches.bin'
    doc=load(data/'BusAlignment.json')
    items=doc['services']
    if (not items or doc['sources']!=sources(data) or encode(items)!=file.read_bytes()
            or doc['sha256']!=sha(file) or inputs is not None and
            inputs.get('Content/Metro/PilotCoaches.bin')!=doc['sha256']):
        raise ValueError('Stale bus departure adjustments')
    selected={r['leg']:r for r in items}
    expected={}
    for j,label,source,first,last,signals in originals(root):
        if j not in selected:
            continue
        row=selected.pop(j)
        path=list(struct.iter_unpack('<ff',source))
        start=row['first']
        if (tuple(map(int,(label[0],label[2],label[4])))!=(row['route'],row['sequence'],row['stop_id'])
                or row['line']!=label[1] or label[8]!=row['stop'] or len(path)!=row['vertices']
                or any(math.dist(u,v)>.002 for u,v in zip(path[start:],row['before']))
                or any(s>last+5 for s,_,_ in signals)
                or sum(math.dist(a,b) for a,b in zip(path[:start],path[1:start]))<last+5.):
            raise ValueError('Bus alignment overlaps stop or signal')
        expected[row['route'],row['sequence']+1]=row
    for route,seq,node,leg,flags,section,points in calls(root):
        if (route,seq) in expected:
            item=expected.pop((route,seq))
            if (node!=item['stop_id'] or flags&24 or section!=item['section'] or
                    hashlib.sha256(points).hexdigest()!=item['trace_sha256']):
                raise ValueError('Bus link is not the next verified section')
    if selected or expected:
        raise ValueError('Missing bus service')
    return doc

