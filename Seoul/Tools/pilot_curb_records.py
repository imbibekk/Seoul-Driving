"""Reproduce measured cross sections from public markings and aerial checks."""
import math
import struct
from pilot_records import rows,load,sha


def axes(item):
    a,b=item['line']
    length=math.dist(a,b)
    return a,(b[0]-a[0])/length,(b[1]-a[1])/length,length


def local(item,point):
    a,u,v,_=axes(item)
    x,y=point[0]-a[0],point[1]-a[1]
    return (u*x+v*y,u*y-v*x)


def smooth(x):
    t=max(0.,min(1.,x))
    return t*t*(3.-2.*t)


def painted(item):
    features={v['shape']:v for v in item['markings']}
    def line(ids,kind):
        points=[]
        for i in ids:
            row=features[i]
            if row['kind']!=kind:
                raise ValueError('Wrong marking function')
            points.extend(local(item,q) for q in row['geometry'])
        x,y=zip(*points)
        m,n=sum(x)/len(x),sum(y)/len(y)
        slope=sum((a-m)*(b-n)for a,b in points)/sum((a-m)**2 for a in x)
        if not (min(x)<17 and max(x)>92 and .014<slope<.042 and
                max(abs(a*slope+n-m*slope-b)for a,b in points)<.26):
            raise ValueError('Inconsistent edges on Dongil-ro')
        return lambda s:n+slope*(s-m)
    left,middle,right=line([312705],9),line([312703,75041],1),line([312388],9)
    for feature,sign in [(75042,-1),(75039,1),(312702,1)]:
        if features[feature]['kind']!=6:
            raise ValueError('Unrecognised dashed marking')
        for point in features[feature]['geometry']:
            s,y=local(item,point)
            if not 2.5<(y-middle(s))*sign<3.6:
                raise ValueError('Bad white separator')
    def profile(s,length):
        d=smooth(s/16.)*smooth((length-s)/13.)
        lo,c,hi=left(s),middle(s),right(s)
        if not 5.5<c-lo<6.7 or not 5.5<hi-c<6.7:
            raise ValueError('Unusual divider or shoulder')
        return -3.2+d*(lo+3.2),d*c,3.2+d*(hi-3.2)
    return profile


def aerial(item):
    # Relative to tile 18/101565/223430. The north end overlaps the previous
    # tile. Samples are manual visual readings with an estimated pixel error.
    def pixel(x,y):
        lat=math.radians(37.574-y/111320)
        lon=126.977+x/111320/math.cos(math.radians(37.574))
        return ((lon+180)/360*2**26-223430*256,
                (1-math.asinh(math.tan(lat))/math.pi)/2*2**26-101565*256)
    a,b=[pixel(*x)for x in item['line']]
    scale=math.dist(a,b)/axes(item)[-1]
    ux,uy=(b[0]-a[0])/math.dist(a,b),(b[1]-a[1])/math.dist(a,b)
    anchors=[((ux*(x-a[0])+uy*(y-a[1]))/scale,(ux*(y-a[1])-uy*(x-a[0]))/scale)
             for x,y in item['samples']]
    length=axes(item)[-1]
    if (not 2.1<scale<2.13 or len(anchors)<12 or
        not all(14<s<length-6 and -8.3<d<2. for s,d in anchors)):
        raise ValueError('Unexpected divider location')
    # Average hand-read points over a 22-metre window at this scale.
    # Return to the original joint at each end, keeping the existing width.
    def profile(s,length):
        weighted=[(q,math.exp(-.5*((s-p)/11.)**2))for p,q in anchors]
        c=sum(v*w for v,w in weighted)/sum(w for v,w in weighted)
        c*=smooth(s/27.)*smooth((length-s)/27.)
        return c-6.9,c,c+6.9
    if max(abs(q-profile(p,length)[1])for p,q in anchors)>1.95:
        raise ValueError('Survey and fitted shape disagree')
    for k,sign in [('bus-114000288',1),('bus-114000283',-1)]:
        s,d=local(item,item['stops'][k])
        if not 6.9<(d-profile(s,length)[1])*sign<12.:
            raise ValueError('The official stop falls inside or far beyond the curb')
    return profile




def strip(item,key,style,s):
    line,=[r for r in item['markings']if r['shape']==key]
    if line['kind']!=style:
        raise ValueError('Wrong Jongno line code')
    points=sorted(local(item,p) for p in line['geometry'])
    for (p,d),(q,e)in zip(points,points[1:]):
        if p<=s<=q and q>p:return d+(e-d)*(s-p)/(q-p)
    raise ValueError('Missing station line')


def platform(item):
    if (item['way']!=1533106754 or item['busway']!=1205728388 or item['edges']!=[388802,-1]
            or item['model']!='median_stop' or item['lanes']!=2):
        raise ValueError('Unmatched Jongno carriageway')
    point=item['stops']['bus-100000390']
    along,lateral=local(item,point)
    if not (67.<along<68.5 and .2<lateral<1.):
        raise ValueError('Unexpected official stop pin')
    a,u,v,length=axes(item)
    samples=[]
    for s in (35.,52.,along,72.,79.):
        yellow,inside,outside,dashed=(strip(item,k,c,s)for k,c in
                           [(207665,1),(191964,7),(207439,7),(207440,6)])
        if not (3.2<inside-yellow<4. and 3.6<outside-inside<4.1 and
                2.8<dashed-outside<3.3 and abs(dashed-2.45)<.17):
            raise ValueError('Missing busway or refuge')
        samples.append([yellow,inside,outside,dashed])
    yellow,inside,outside,dashed=samples[2]
    median=(inside+outside)*.5
    lane=(yellow+inside)*.5
    # Model only the local boarding section. The platform continues west
    # in the imagery. Keep the door within the surveyed parallel lines.
    def xy(s,l):return [a[0]+u*s-v*l,a[1]+v*s+u*l]
    pad=xy(along-3.95,median)
    boarding=xy(along,lane+2.39)
    if not (math.dist(pad,point)<5.95 and median-1.5<lane+2.39<median+1.5):
        raise ValueError('Boarding point outside refuge')
    return dict(centre=pad,axis=[u,v],half=8.,radius=1.50,offset=math.dist(pad,point),
                coach=lane,boarding=boarding,divider=dashed)


def island(item):
    q=platform(item)
    def section(s,length):
        # The inner line keeps general traffic clear of the island.
        # The lane divider agrees with the recorded dashed stripe.
        centre=q['divider']*smooth(s/25.)*smooth((length-s)/10.)
        return centre-3.2,centre,centre+3.2
    return section

def registered(item):
    """Trace a measured divider and the two outer road markings.

    Side streets meet fixed public nodes. Tie back smoothly there. A wide
    shoulder, parked lane or a local flare does not create another through
    lane. Preserve the original lane count from the national links.
    """
    from statistics import median
    length=axes(item)[-1]
    count=math.ceil(struct.unpack('<f',struct.pack('<f',length))[0])
    if not (70.<=length<=220. and len(item['national'])==10):
        raise ValueError('Unsupported street length or source link')
    strands=[]
    for mark in item['markings']:
        points=[local(item,v)for v in mark['geometry']]
        for a,b in zip(points,points[1:]):
            if a[0]>b[0]:
                a,b=b,a
            span=b[0]-a[0]
            if span>.04 and abs(b[1]-a[1])<.194*span:
                strands.append((a[0],b[0],a[1],(b[1]-a[1])/span,mark['kind']))
    stations=[]
    for x in range(1,count):
        layer=[(y+(x-a)*slope,t)for a,b,y,slope,t in strands if a<=x<b]
        mid=[y for y,t in layer if t==1 and abs(y)<=5.7]
        if not mid:
            continue
        if len(mid)!=1:
            raise ValueError('Ambiguous centre marking')
        c=mid[0]
        sides=[min((sign*(y-c) for y,t in layer if t in (7,9,10) and
                    2.7<sign*(y-c)<=11.),default=None) for sign in (-1.,1.)]
        stations.append((x,c,*sides))
    both=[p for p in stations if None not in p]
    if len(both)<30 or len(stations)<.56*length or any(
            b[0]-a[0]>2 or abs(b[1]-a[1])>.35 for a,b in zip(stations,stations[1:])):
        raise ValueError('Insufficient continuous paired markings on '+item['road'])
    # The model retains two lanes in each direction. Use the recorded kerb
    # when it bounds two lanes. Beyond that, retain the two-lane envelope.
    def width(d):
        return d if 5.5<=d<=7. else 6.9
    def estimate(x,j):
        points=[r for r in stations if r[j] is not None]
        nearest=min(abs(r[0]-x) for r in points)
        if j>1 and nearest>12.:
            return 6.9
        value=median(r[j]for r in points if abs(r[0]-x)<=max(3.,nearest+.55))
        if j==1:
            return value
        return 6.9+(width(value)-6.9)*(1.-smooth((nearest-4.)/8.))
    samples=[tuple(estimate(i,j)for j in (1,2,3))for i in range(count+1)]
    def smooth_at(i,j):
        # Small moving average prevents isolated survey vertices or a
        # break in a parking restriction creating a kink in the kerb.
        return sum(samples[min(count,max(0,i+k))][j]*(7-abs(k))
                   for k in range(-6,7))/49.
    distance=min(.40*length,max(13.,6.3*max(abs(t[0])for t in samples)))
    result=[]
    for i in range(count+1):
        x=length*i/count
        f=smooth(min(x,length-x)/distance)
        c=f*smooth_at(i,0)
        result.append((c-6.9-f*(smooth_at(i,1)-6.9),c,c+6.9+f*(smooth_at(i,2)-6.9)))
    return result


def cuts(item):
    length=axes(item)[-1]
    count=math.ceil(struct.unpack('<f',struct.pack('<f',length))[0])
    if item['model']=='paired_paint' and item['lanes']==2:
        fn=painted(item)
    elif item['model']=='median_stop' and item['lanes']==2:
        fn=island(item)
    elif item['model']=='registered_divider' and item['lanes']==4:
        return registered(item)
    elif item['model']=='aerial_curve' and item['lanes']==4:
        fn=aerial(item)
    else:
        raise ValueError('Unknown street section')
    return [fn(length*k/count,length)for k in range(count+1)]


def binary(records):
    raw=bytearray(struct.pack('<II',0x31565253,len(records)))
    touched=set()
    for row in records:
        seq=cuts(row)
        live={i for i in row['edges']if i>=0}
        if live&touched or len(live)!=(1 if row['model']=='median_stop' else 2):
            raise ValueError('Overlapping cross sections')
        touched.update(live)
        raw.extend(struct.pack('<9iQ2if',*row['edges'],*row['nodes'],*row['mesh'],
                               row['way'],row['lanes'],len(seq),axes(row)[-1]))
        for r in seq:
            raw.extend(struct.pack('<3f',*r))
    return bytes(raw)


def verify(data,inputs):
    name='Content/Metro/PilotCurbs.bin'
    if name not in inputs:
        return {}
    payload=load(data/'CurbProfiles.json')
    path=data.parents[1]/name
    if (payload['graph']!=load(data/'Rules.json')['graph_sha256'] or
            payload['markings']!=sha(data/'CurrentLines.csv') or
            payload['origins']!=sha(data/'Origins.csv') or
            sha(path)!=payload['binary'] or inputs[name]!=payload['binary'] or
            binary(payload['profiles'])!=path.read_bytes()):
        raise ValueError('Cross sections differ from the game')
    markers={v['shape']:v for r in payload['profiles']for v in r.get('markings',[])}
    for row in rows(data/'CurrentLines.csv'):
        v=markers.pop(int(row['shape']),None)
        if v and (row['id']!=v['id'] or row['status'] not in ('consistent','length_check') or
                  int(row['kind'])!=v['kind']):
            raise ValueError('Changed municipal marking')
    seats={k:xy for p in payload['profiles']for k,xy in p.get('stops',{}).items()}
    for row in rows(data/'Origins.csv'):
        xy=seats.pop(row['id'],None)
        if xy and xy!=[float(row['x']),float(row['y'])]:
            raise ValueError('Bus stop survey changed')
    if seats or markers:
        raise ValueError('Missing street observations')
    return {k:r for r in payload['profiles']for k in r['edges'] if k>=0}

