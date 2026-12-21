"""Evidence and byte-level checks for the Sadang-ro bend at the Soongsil campus.

Pure Python so the CLI and MCP tools can check the same measurements.
The city table identifies active lines, not current vertex coordinates.
"""
import math
import statistics
import struct
from collections import defaultdict

from pilot_records import load,rows,sha

ROAD=521279994
ACCESS=913262311
NODES=(52637,52643,52644,52645,52646,52647,52648,51929,51930,51931,51932,51933,51934)
ARCS=(108267,108279,108281,108283,108285,108288,108290,106743,106746,106748,106750,106752)
LINES={169059:('11-0000218257',1),169060:('11-0000030630',6),
       195704:('11-0000366308',10),169057:('11-0000030631',10)}
STOP_IDS=('bus-119000319','bus-119000320')
FILE='PilotCurves.bin'
RECORD='Curves.json'


def samples(coords):
    # Arc length in metres, without weighting the result towards points
    # placed more densely around corners.
    at=0.
    for a,b in zip(coords,coords[1:]):
        length=math.dist(a,b)
        if not 0<length<251:
            raise ValueError('Degenerate line segment')
        while at<length:
            yield tuple(x+(y-x)*at/length for x,y in zip(a,b))
            at+=1.
        at-=length


def nearest(p,path):
    def on(a,b):
        x,y=p[0]-a[0],p[1]-a[1]
        u,v=b[0]-a[0],b[1]-a[1]
        length=u*u+v*v
        if not length>0:
            raise ValueError('Degenerate road')
        t=max(0.,min(1.,(x*u+y*v)/length))
        r=math.hypot(x-t*u,y-t*v)
        return r if y*u>=x*v else -r
    return min((on(a,b)for a,b in zip(path,path[1:])),key=abs)


def scores(doc):
    path=doc['after']
    before=doc['before']
    score={}
    for k in LINES:
        pts=list(samples(doc['paint'][str(k)]))
        if k==195704:
            # The outside stripe continues past the end of the fitted bend.
            pts=[p for p in pts if p[0]>=-1362.5]
        dist=sorted(nearest(p,path) for p in pts)
        score[str(k)]=[len(pts),*[round(t,4) for t in (
            min(dist),statistics.median(dist),max(dist),
            statistics.median(map(abs,dist)),max(map(abs,dist)),
            statistics.median(abs(nearest(p,before)) for p in pts))]]
    return score


def binary(doc):
    """Build all new field values and require exact prior field values."""
    sets=defaultdict(dict)
    def add(name,offset,x,y):
        if name not in ('lanes.bin','-2_8.bin','-2_9.bin') or offset in sets[name] or offset%4:
            raise ValueError('Ambiguous curve field')
        if x==y:
            return
        pair=struct.pack('<ff',x,y)
        if not (struct.unpack('<ff',pair)==(x,y) and 0<abs(x-y)<8.):
            raise ValueError('Unrepresentable curve field')
        sets[name][offset]=pair
    for r in doc['updates']:
        k=r['node']
        addr=16+k*20
        for axis,(old,new) in enumerate(zip(r['before'],r['after'],strict=True)):
            add('lanes.bin',addr+axis*4,old,new)
            for _,tile,_,_,offset in r['mesh']:
                add(tile+'.bin',offset+axis*4,old,new)
        add('lanes.bin',addr+8,*r['height'])
    if len(sets)!=3:
        raise ValueError('Both sides of the seam must be present')
    data=bytearray(struct.pack('<3i',0x31474c41,len(sets),sum(map(len,sets.values()))))
    for name,fields in sorted(sets.items()):
        data.extend(struct.pack('<32si',name.encode(),len(fields)))
        for offset,value in sorted(fields.items()):
            data.extend(struct.pack('<i8s',offset,value))
    return bytes(data)


def check(record,data):
    doc=record
    if (doc['way']!=ROAD or doc['name']!='사당로' or doc['nodes']!=list(NODES)
            or doc['register']!=sha(data/'CurrentLines.csv') or len(doc['images'])<10
            or any(len(h)!=64 for h in doc['images'].values())
            or doc['base']!=sha(data/'StreetAlignment.json')):
        raise ValueError('Unexpected Sadang-ro evidence')
    current={int(r['shape']):r for r in rows(data/'CurrentLines.csv') if int(r['shape']) in LINES}
    for key,(label,kind) in LINES.items():
        m=current[key]
        pts=doc['paint'][str(key)]
        length=sum(map(math.dist,pts,pts[1:]))
        if (m['id']!=label or int(m['kind'])!=kind or m['status']!='consistent'
                or abs(length-float(m['measured_m']))>.015):
            raise ValueError('Different Sadang-ro markings')
    q=scores(doc)
    if (q!=doc['scores'] or q['169059'][0]!=236 or q['169059'][5]>.85 or
            q['169059'][4]>.29 or q['169059'][6]<7 or q['169057'][1]<5.6 or
            q['169057'][3]>8 or q['195704'][3]>-5.4 or q['195704'][1]<-8.4 or
            q['169060'][3]>-2.1 or q['169060'][1]<-4.2):
        raise ValueError('Unexplained carriageway displacement')
    if len(doc['edge_checks'])!=13 or {c['edge'] for c in doc['edge_checks']}!=set(ARCS)|{108286}:
        raise ValueError('Missing clearance checks')
    for c in doc['edge_checks']:
        if (not 0<=c['grade']<.18 or not 0<=c['rotation_deg']<6 or
                not c['building_m']>9. or not c['length_m']>11):
            raise ValueError('Unsafe fit to neighbouring road')
    stops={r['id']:r for r in rows(data/'Origins.csv')if r['id'] in STOP_IDS}
    for key,sign in zip(STOP_IDS,(-1,1),strict=True):
        pt=[float(stops[key][j])for j in ('x','y')]
        d=nearest(pt,doc['after'])
        if (doc['stops'][key]!=[pt,stops[key]['line'],round(d,4)] or
                not 7.2<d*sign<15.5):
            raise ValueError('The two bus stop anchors do not straddle the road')
    if ([v['node']for v in doc['updates']]!=list(NODES[1:-1]) or len(doc['before'])!=len(NODES)
            or len(doc['after'])!=len(NODES) or doc['before'][::12]!=doc['after'][::12]):
        raise ValueError('Changed road limits')
    ids=defaultdict(list)
    for j,v in enumerate(doc['updates'],1):
        k=v['node']
        a,b=doc['before'][j],doc['after'][j]
        tags=[ROAD,ACCESS] if k==52646 else [ROAD]
        mesh=[(ROAD,'-2_9',87,j)] if j<7 else [(ROAD,'-2_8',42,j-7)]
        if k==52646:mesh.append((ACCESS,'-2_9',119,0))
        if k==51929:mesh.append((ROAD,'-2_9',87,7))
        if (v['before']!=a or v['after']!=b or not 0<math.dist(a,b)<8.
                or abs(math.dist(a,b)-v['moved_m'])>.0001 or abs(v['height'][0]-v['height'][1])>1.2
                or v['ways']!=tags or sorted(mesh)!=sorted(tuple(m[:4])for m in v['mesh'])
                or any(not 50816<=m[4]<32000000 for m in v['mesh'])
                or (k==51929 and (a[1]!=9000 or b[1]!=9000))
                or not set(ARCS[j-1:j+1])<=set(v['edges']) or len(set(v['edges']))!=(6 if k==52646 else 4)):
            raise ValueError('Curve node, boundary or tile changed')
        for edge in v['edges']:
            ids[edge].append(dict(**v,profiles=[],road=doc['name'],method=doc['basis'],
                    divider=169059,divider_median_m=q['169059'][4],stops=doc['stops']))
    if len(ids)!=26:
        raise ValueError('Incomplete Sadang-ro edge pairs')
    return dict(ids)


def verified(data,inputs=None,*,file=None,evidence=None):
    key='Content/Metro/'+FILE
    stage=data/RECORD
    target=file if file is not None else data.parents[1]/key
    for item in (stage,target):
        if not item.is_file():
            raise ValueError(f'Missing Sadang-ro overlay {item.name}. Build pilot_curve before checking the final road graph.')
    doc=load(stage)
    if (binary(doc)!=target.read_bytes() or sha(target)!=doc['binary']
            or (inputs is not None and (inputs.get(key)!=doc['binary']
            or inputs.get('Reference/Pilot/'+RECORD)!=sha(stage)))):
        raise ValueError('Unexpected Sadang-ro overlay')
    return check(doc,evidence if evidence is not None else data)

