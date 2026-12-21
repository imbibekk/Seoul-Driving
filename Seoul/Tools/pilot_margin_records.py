"""Validate the margin registrations independently of the geospatial build."""
from collections import defaultdict
from statistics import median
from hashlib import sha256
import math
import struct
from pilot_records import load,rows,sha


def check_site(v,accepted):
    move=math.dist(v['after'],v['before'])
    if (not .418<move<2.442 or abs(move-v['moved_m'])>.00011 or
            len(v['margin_fit']) not in (1,2) or not 2<=len(v['neighbours'])<=4 or
            len(v['guides'])!=2 or not set(v['guides'])<=set(v['neighbours']) or
            len(v['building_clearance_m'])!=len(v['neighbours']) or
            any(room<1.579 for _,room in v['building_clearance_m']) or
            not v['mesh'] or set(v['ways'])!={group[0] for group in v['mesh']} or
            any(math.floor(a/1000)!=math.floor(b/1000) for a,b in zip(v['before'],v['after'],strict=True))):
        raise ValueError('Invalid measured bend at '+str(v['node']))
    total=0
    vectors=[]
    for r in v['margin_fit']:
        cuts=r['cuts']
        x,y=r['normal']
        if (r['edge'] not in v['edges'] or r['lanes'] not in (2,4) or r['name']!=v['road'] or
                abs(math.hypot(x,y)-1.)>.00001 or len(cuts)<3 or not 0<=cuts[0][0]<=12.101 or
                cuts[-1][0]>24.001 or any(not 0<b[0]-a[0]<=4.561 for a,b in zip(cuts,cuts[1:]))):
            raise ValueError('Unverified approach')
        if len(v['margin_fit'])==1 and (len(v['neighbours'])!=2 or cuts[0][0]>10.601 or
                (cuts[0][0]>3.511 and cuts[-1][0]-cuts[0][0]<11.999)):
            raise ValueError('Single observation missing a continuous approach')
        total+=len(cuts)
        offsets=[]
        for _,a,b,c,l,m,h in cuts:
            low,high,delta=(2.589,4.871,1.261)if r['lanes']==2 else (5.379,8.331,1.641)
            if (len({a,b,c})!=3 or not low<m-l<high or not low<h-m<high or abs(m)>5.461 or
                    abs(l+h-2*m)>delta or accepted.get(b)!=1 or
                    any(accepted.get(i) not in (7,9,10) for i in (a,c))):
                raise ValueError('Changed line reference or curb distance')
            offsets.append(.75*m+.125*(l+h))
        d=r['offset']
        if (not abs(median(offsets)-d)<.0002 or abs(d)>5.301 or
                any(abs(q-d)>.901 for q in offsets)):
            raise ValueError('Conflicting centre observations')
        vectors.append((x*d,y*d))
    tx,ty=(sum(a)/len(vectors) for a in zip(*vectors))
    d=math.hypot(tx,ty)
    weight=.79 if len(vectors)==2 else .65
    predicted=[x+q*move/max(1.e-6,d) for x,q in zip(v['before'],[tx,ty])]
    if (total<8 or d<.619 or move>weight*d+.001 or math.dist(v['after'],predicted)>.0016 or
            math.dist(vectors[0],vectors[-1])>1.461):
        raise ValueError('Adjustment diverges from the registration')


def verify(data,meta):
    records=[r for r in meta['updates'] if 'margin_fit' in r]
    if not records or len(records)!=meta['margin_nodes']:
        raise ValueError('Incomplete margin update')
    unseen={n for v in load(data/'ContinuityVeto.json')['issues']for n in v['nodes']}
    if (data/'MarginVeto.json').exists():
        veto=load(data/'MarginVeto.json')
        if veto['prior']!=meta['margin_base'] or veto['profile']!=meta['margin_scan']:
            raise ValueError('Mismatched rejected margins')
        unseen.update(k for q in veto['excluded']for k in q['nodes'])
    accepted={int(r['shape']):int(r['kind']) for r in rows(data/'CurrentLines.csv')
              if r['status'] in ('consistent','length_check')}
    overlay=data.parents[1]/'Content/Metro/PilotAlignment.bin'
    edits=overlay.read_bytes()
    tag,num,count=struct.unpack_from('<3i',edits)
    if (sha256(edits).hexdigest()!=meta['sha256'] or tag!=0x31474c41 or num<2 or
            len(edits)!=12+36*num+12*count):
        raise ValueError('Unrecognized street alignment file')
    pos=12
    groups=defaultdict(dict)
    for _ in range(num):
        name,size=struct.unpack_from('<32si',edits,pos)
        pos+=36
        g=groups[name.rstrip(b'\0').decode('ascii')]
        for _ in range(size):
            offset,before,after=struct.unpack_from('<iff',edits,pos)
            pos+=12
            if offset in g:raise ValueError('Duplicate road coordinate')
            g[offset]=(before,after)
    if pos!=len(edits):raise ValueError('Incomplete geometry')
    cells=set()
    for r in records:
        if r['node'] in unseen:raise ValueError('Reused withheld vertex')
        cells.update(r['edges'])
        check_site(r,accepted)
        node=16+20*r['node']
        points=[('lanes.bin',node)]+[(tile+'.bin',loc) for _,tile,_,_,loc in r['mesh']]
        for name,at in points:
            for j,(x,y) in enumerate(zip(r['before'],r['after'],strict=True)):
                val=groups[name].pop(at+j*4,None)
                if (None if x==y else (x,y))!=val:
                    raise ValueError('Bend differs from tile or graph')
        z=groups['lanes.bin'].pop(node+8,None)
        if z is not None and abs(z[0]-z[1])>.421:
            raise ValueError('Unexpected vertical change')
    remaining=[(file,changes)for file,changes in sorted(groups.items())if changes]
    raw=bytearray(struct.pack('<3i',tag,len(remaining),sum(len(g) for _,g in remaining)))
    for file,changes in remaining:
        raw.extend(struct.pack('<32si',file.encode('ascii'),len(changes)))
        for k,values in sorted(changes.items()):raw.extend(struct.pack('<iff',k,*values))
    if sha256(raw).hexdigest()!=meta['margin_base']:
        raise ValueError('Unaccounted changes to the existing road network')
    seen=set()
    for i,n,b,a in meta['margin_offsets']:
        if (i in seen or i not in cells or n<3 or not 0<=a<=b+.101):
            raise ValueError('Invalid road centre comparison')
        seen.add(i)

