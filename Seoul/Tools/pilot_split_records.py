"""Reconstruct continuous, asymmetric lane profiles without a GIS installation."""
import math
import struct
from bisect import bisect_left
from pilot_records import rows, load, sha

# The anchors are observed in a common direction, two lanes on the right.
# The road between paired observations is an interpolation, including the
# gap between stripes through the side street. Never create a turn here.
def lengths(parts):
    return [math.dist(*r['line']) for r in parts]


def fit(parts):
    size=lengths(parts)
    anchors=[]
    start=0.
    for segment,L in zip(parts,size,strict=True):
        if not 8.<=L<=110.:
            raise ValueError('Unrecognised segment length')
        samples=segment['sections']
        if segment is parts[-1]:
            # The returning curb is intermittent. Measure the divider,
            # opposing edge and white separator and infer the last margin
            # from two equal lanes only while tying back into the base map.
            samples=[(s,lo,mid,mid+2*(sep-mid)) for s,lo,mid,sep in segment['return_taper']]
        for s,lo,mid,hi in samples:
            if not (0.<=s<=L+.0001 and -8.<=lo<mid<hi<=8. and
                    2.76<=mid-lo<=7.35 and 5.65<=hi-mid<=7.50 and abs(mid)<=1.5):
                raise ValueError('Stripe does not describe a lane split')
            if anchors and start+s<=anchors[-1][0]:
                raise ValueError('Repeated split observation')
            anchors.append((start+s,lo,mid,hi))
        start+=L
    if (not anchors or len(anchors)<35 or
            max(b[0]-a[0] for a,b in zip(anchors,anchors[1:]))>85. or
            anchors[0][0]>13. or start-anchors[-1][0]>62.):
        raise ValueError('Insufficient coverage of split')
    # Insert a support at the end of the measured narrow margin across
    # the side street. It must agree with the continuing opposing curb.
    p=parts[-2]
    if not p.get('mouth') or len(p['mouth'])<2:
        raise ValueError('Missing paired margins beyond side street')
    for at,lo,hi in p['mouth']:
        station=start-size[-1]-size[-2]+at
        if not (0<=at<=size[-2] and -3.85<=lo<=-2.9 and 5.6<=hi<=6.8):
            raise ValueError('Unexpected return margin')
        # No centre paint at this mouth. Interpolate its position as one
        # third across the observed edges and keep it labelled as an estimate.
        anchors.append((station,lo,lo+(hi-lo)/3.,hi))
    anchors.sort()
    if max(b[0]-a[0] for a,b in zip(anchors,anchors[1:]))>43.:
        raise ValueError('Gap too long to model')
    x=[a[0] for a in anchors]
    def blend(t):
        t=min(1.,max(0.,t))
        return t*t*(3.-2.*t)
    def at(station):
        i=min(len(x)-1,max(1,bisect_left(x,station)))
        f=min(1.,max(0.,(station-x[i-1])/(x[i]-x[i-1])))
        # Seam with the untouched road. End the effect after the extra
        # lane returns. Outside these two tapers use the paint directly.
        m=blend(station/16.)*blend((start-station-14.)/25.)
        return [round(original+m*((1-f)*a+f*b-original),5)
                 for original,a,b in zip((-6.9,0.,6.9),anchors[i-1][1:],anchors[i][1:])]
    result=[]
    station=0.
    for item,L in zip(parts,size,strict=True):
        # The runtime reconstructs the sample count from the encoded
        # float32 length. Use that same value at integer boundaries.
        n=math.ceil(struct.unpack('<f',struct.pack('<f',L))[0])
        sections=[at(station+L*i/n) for i in range(n+1)]
        if any(abs(a-b)>.42 for s,t in zip(sections,sections[1:]) for a,b in zip(s,t)):
            raise ValueError('Abrupt change across road survey')
        result.append(sections)
        station+=L
    return result


def encode(doc):
    parts=doc['parts']
    lengths_m=lengths(parts)
    model=fit(parts)
    output=bytearray(struct.pack('<4I',0x314c5053,doc['edges'],len(parts),sum(map(len,model))))
    edges=set()
    previous=None
    for item,shape,L in zip(parts,model,lengths_m,strict=True):
        k,r=item['edges']
        a,b=item['nodes']
        if (min(k,r)<0 or max(k,r)>=doc['edges'] or k==r or {k,r}&edges or a==b or
                (previous and previous!=(a,item['line'][0]))):
            raise ValueError('Disconnected or duplicate lane profile')
        edges.update((k,r))
        previous=b,item['line'][1]
        output.extend(struct.pack('<9iQIf',k,r,a,b,*item['mesh'],doc['way'],len(shape),L))
        for section in shape:
            output.extend(struct.pack('<3f',*section))
    return output


def verify(data,inputs=None,*,binary=None,context=None):
    file=data/'LaneSplits.json'
    ref=load(file)
    binary=binary or data.parents[1]/'Content/Metro/PilotSplits.bin'
    evidence=(context or data)/'CurrentLines.csv'
    if (ref['register']!=sha(evidence) or ref['binary']!=sha(binary) or
        (inputs is not None and (inputs.get('Content/Metro/PilotSplits.bin')!=ref['binary'] or
                                inputs.get('Reference/Pilot/LaneSplits.json')!=sha(file))) or
        ref['way']!=379533743 or ref['road']!='광평로34길' or len(ref['parts'])!=7 or
        not ref['images'] or any(len(digest)!=64 for digest in ref['images'].values()) or
        binary.read_bytes()!=encode(ref)):
        raise ValueError('Inconsistent lane split records')
    validate_paint(ref)
    expected={int(k):(value[0],value[1]) for k,value in ref['paint'].items()}
    pending=dict(expected)
    for row in rows(evidence):
        k=int(row['shape'])
        if k not in pending:continue
        if (row['status']!='consistent' or (row['id'],int(row['kind']))!=pending.pop(k)):
            raise ValueError('Changed lane split register')
        if not pending:break
    if pending or not {275575,277431,284384,281611,284385}<=set(expected):
        raise ValueError('Unmatched split markings')
    result={}
    for p,shape in zip(ref['parts'],fit(ref['parts']),strict=True):
        item=dict(**p,curve=shape)
        for k in p['edges']:result[k]=item
    return result


def describe(edge,item):
    """Return effective counts along this edge rather than the import default."""
    forward=edge==item['edges'][0]
    direction='southbound' if forward else 'northbound'
    counts=[2 if forward or mid-lo>=4.925 else 1 for lo,mid,_ in item['curve']]
    opposite=[2 if not forward or mid-lo>=4.925 else 1 for lo,mid,_ in item['curve']]
    sources=sorted({shape for _,shape,_ in item['separators']})
    name='광평로34길'
    detail='paired street markings' if item['sections'] else 'interpolated junction and approach'
    value=str(min(counts)) if min(counts)==max(counts) else '1–2'
    label=f'{name} · {direction} · {value} '+('lane' if value=='1' else 'lanes')+f' · {detail}'
    return dict(label=label,direction=direction,minimum_lanes=min(counts),maximum_lanes=max(counts),
                minimum_opposing_lanes=min(opposite),maximum_opposing_lanes=max(opposite),
                paired_sections=len(item['sections']),white_shapes=sources,
                divider_shape=275575 if item['sections'] else None,
                edge_shapes=[277431,284384] if item['sections'] else [],
                source='Seoul OA-15537 and VWorld visual review',
                basis='Measured edges and divider. The edge opposite the side road and the return taper use blends. Lane changes and vehicle trajectories are simulated.')


def validate_paint(record):
    """Check side ownership independently of the packaged section samples."""
    parts=record['parts']
    centre_observations=0
    side_matches={1:0,2:0}
    for item in parts:
        sections={s:(lo,mi,hi) for s,lo,mi,hi in item['sections']}
        if len(sections)!=len(item['sections']):
            raise ValueError('Repeated survey position')
        centre_observations+=len(sections)
        checked=set()
        for s,k,x in item['separators']:
            if s not in sections or k not in {275869,277430,281611,284385}:
                raise ValueError('Unmatched split observation')
            lo,mid,hi=sections[s]
            negative=k in (275869,277430)
            if negative and mid-lo<5.25:
                raise ValueError('Contradictory white line on single-lane side')
            side=1 if negative else 2
            if (s,side) in checked or abs(x-.5*(mid+(lo if negative else hi)))>.25:
                raise ValueError('Changed white line in measured lane split')
            checked.add((s,side))
            side_matches[side]+=1
    if (centre_observations<100 or side_matches[1]<10 or side_matches[2]<100 or
            len(parts[-1].get('return_taper',[]))<7 or
            len(parts[-1].get('return_separator',[]))<12 or
            any(not 2.72<mid-x<3.51 for s,x,mid in parts[-1]['return_separator'])):
        raise ValueError('Lane count lacks register support')

