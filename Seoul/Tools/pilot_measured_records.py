"""Check measured library and Sadang-ro corrections before auditing routes."""
import math
import struct
from collections import defaultdict

from pilot_records import load,rows,sha


def verified(data, inputs=None):
    key='Content/Metro/PilotMeasured.bin'
    file=data.parents[1]/key
    src=data/'Measured.json'
    if not src.exists() and not file.exists() and (inputs is None or key not in inputs):
        return {}
    evidence=load(src)
    digest=sha(file)
    if (evidence['binary']!=digest or inputs is not None and inputs.get(key)!=digest or
            evidence['register']!=sha(data/'CurrentLines.csv') or
            evidence['road']!='신정로7길' or evidence['origin_tile']!=[18,223429,101563] or
            len(evidence['images'])<5 or len(evidence['pixels'])<9 or
            not 0<=evidence['pixel_error']<3 or not 0<=evidence['fit_error_m']<.09):
        raise ValueError('Different measured road evidence')
    pid=next(r for r in rows(data/'CurrentLines.csv')if r['shape']=='167897')
    if (pid['id']!='11-0000346315' or pid['kind']!='1' or pid['status'] not in ('consistent','length_check') or
            not 104.<float(pid['measured_m'])<106.):
        raise ValueError('Unknown Yangcheon divider')
    marks=evidence['points']
    a,b=marks[0],marks[-1]
    length=math.dist(a,b)
    if not (104.<length<106. and abs(float(pid['measured_m'])-length)<.2 and len(marks)>=5):
        raise ValueError('Insufficient divider observations')
    ux,uy=(b[0]-a[0])/length,(b[1]-a[1])/length
    def lateral(p):
        return ux*(p[1]-a[1])-uy*(p[0]-a[0])
    if abs(max(abs(lateral(p)) for p in marks)-evidence['fit_error_m'])>.00001:
        raise ValueError('Changed observations')
    stops={r['id']:r for r in rows(data/'Origins.csv') if r['id'] in ('bus-114000219','bus-114000220')}
    if len(stops)!=2 or set(stops)!=set(evidence['stops']):
        raise ValueError('Missing library bus stop')
    for k,r in stops.items():
        p=[float(r['x']),float(r['y'])]
        side=lateral(p)
        if (not 7.<abs(side)<10. or (side>0)!=(k=='bus-114000220') or
                r['line']!=evidence['stops'][k]['ars'] or evidence['stops'][k]['xy']!=p or
                abs(side-evidence['stops'][k]['side_m'])>.0001):
            raise ValueError('Divider does not separate the two bus stops')
    buf=file.read_bytes()
    if len(buf)!=420 or struct.unpack_from('<3i',buf)!=(0x32474c41,2,28):
        raise ValueError('Wrong library overlay size')
    slots={}
    cur=12
    for name,size in [(b'-13_6.bin',16),(b'lanes.bin',12)]:
        field,count=struct.unpack_from('<32si',buf,cur)
        if field.rstrip(b'\0')!=name or count!=size:
            raise ValueError('Unexpected library buffers')
        cur+=36
        for _ in range(count):
            offset,old,new=struct.unpack_from('<iff',buf,cur)
            cur+=12
            if (name,offset)in slots or not 0<abs(new-old)<=14.5:
                raise ValueError('Duplicate or invalid library edit')
            slots[name,offset]=(old,new)
    arms={19801:19698,19800:None,19704:19703,19803:None}
    if len(evidence['updates'])!=4 or {item['node']:item['arm']for item in evidence['updates']}!=arms:
        raise ValueError('Changed library junctions')
    touched=defaultdict(list)
    for v in evidence['updates']:
        k=v['node']
        before,after=v['before'],v['after']
        shift=math.dist(before,after)
        if (abs(shift-v['moved_m'])>.0001 or not 8.<shift<14.2 or abs(lateral(after))>.001 or
                v['divider']!=167897 or not v['mesh'] or set(v['ways'])!={t[0] for t in v['mesh']}):
            raise ValueError('Changed fit to library road')
        addr=16+20*k
        fields=[(b'lanes.bin',addr)]+[((tile+'.bin').encode(),offset)for _,tile,_,_,offset in v['mesh']]
        for name,offset in fields:
            for j in (0,1):
                if slots.pop((name,offset+4*j),None)!=(before[j],after[j]):
                    raise ValueError('Lane and mesh coordinates disagree')
        old,new=slots.pop((b'lanes.bin',addr+8))
        if abs(new-old)>.51:
            raise ValueError('Excessive vertical change')
        for edge in v['edges']:
            touched[edge].append(dict(**v,profiles=[],method=evidence['reference'],stops=evidence['stops']))
    if slots or len(touched)!=14:
        raise ValueError('Unaccounted library correction')
    from pilot_curve_records import verified as curves
    for k,updates in curves(data,inputs).items():
        if k in touched:
            raise ValueError('Two measured streets share an edge')
        touched[k]=updates
    return dict(touched)


def geometry(data,nodes,arcs):
    """Only a registered change can use the old OSM position to verify identity."""
    import numpy as np
    measured=verified(data)
    source=nodes.copy()
    for k,points in measured.items():
        edge=arcs[k]
        if edge['flags']&(2|8|32|64|128):
            raise ValueError('The road has changed class')
        for v in points:
            i=v['node']
            if (i not in (edge['a'],edge['b']) or int(edge['way']) not in v['ways'] or
                    np.linalg.norm(nodes[i]['p']-v['after'])>.001):
                raise ValueError('Measured correction does not match the graph')
            source[i]['p']=v['before']
    return source,measured

