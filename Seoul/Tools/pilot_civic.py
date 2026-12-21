"""Find in-footprint detail areas for the 25 reviewed public buildings.

This is a fit within the existing city GIS. It never extracts an outline or
a texture from a map. The architectural choices are explained per site in
Landmarks.json and Architecture.json. Dimensions of trim are estimates.
"""
import struct
import zlib
import numpy as np
import shapely as geo
from pilot_city_model import AT, M, P, ROOT, read, csvrows


def roof_ring(t, k):
    data = zlib.decompress((M/(t+'.bin')).read_bytes()[4:])
    p = 50816
    n = struct.unpack_from('<i', data, p)[0]
    p += 4
    assert k < n
    for i in range(k+1):
        h,kind,nr,npnt,ni = struct.unpack_from('<fiiii', data, p)
        p += 20
        ends = struct.unpack_from('<'+'i'*nr, data, p)
        p += nr*4
        if i==k:
            ring = np.frombuffer(data, '<f4', count=npnt*2, offset=p).reshape(-1,2)
            assert ends[-1]==npnt
            rings = np.split(ring, ends[:-1])
            return geo.Polygon(rings[0], rings[1:]), npnt
        p += 8*npnt+4*ni
    raise ValueError(t)


def best_area(poly, u, east):
    # Largest rectangle in the building orientation. Erode before sampling
    # cells, then check the *whole* resulting rectangle against all rings.
    v = np.array([-u[1],u[0]])
    t = poly.centroid
    base = np.array(t.coords[0])
    R = np.array([u,v])
    def turn(r):
        return (np.array(r.coords)-base) @ R.T
    shape = geo.Polygon(turn(poly.exterior), [turn(r) for r in poly.interiors])
    safe = shape.buffer(-.89)
    a,b,c,d = safe.bounds
    stride = .33
    X = np.arange(a, c, stride)
    Y = np.arange(b, d, stride)
    bitmap = geo.contains_xy(safe, X[None,:], Y[:,None])
    best = 0.
    selected = None
    heights = np.zeros(len(X)+1,dtype=int)
    for j,row in enumerate(bitmap):
        heights[:-1]=(heights[:-1]+1)*row
        stack=[]
        for i,h in enumerate(heights):
            start=i
            while stack and stack[-1][1]>h:
                start,level=stack.pop()
                if (i-start)*level <= best:continue
                if i-start<12 or level<12:continue
                x=(X[start]+X[i-1])*.5
                y=(Y[j-level+1]+Y[j])*.5
                w=(i-start)*stride
                z=level*stride
                box=geo.box(x-w*.5,y-z*.5,x+w*.5,y+z*.5)
                centre=base+x*u+y*v
                score=(i-start)*level
                if east:score*=max(.15,min(1.,.7+(centre[0]-base[0])/95.))
                if score>best and shape.buffer(-.51).contains(box):
                    best=score
                    if w>=z:
                        selected=(centre,u.copy(),w,z)
                    else:
                        selected=(centre,v.copy(),z,w)
            if not stack or stack[-1][1]<h:stack.append((start,h))
    if selected is None:raise ValueError('No internal rectangle')
    p,axis,w,d=selected
    if axis[0]<0:axis=-axis
    v=np.array([-axis[1],axis[0]])
    corners=[p+.5*(axis*w*i+v*d*j) for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)]]
    assert poly.buffer(-.5).contains(geo.Polygon(corners))
    return p,axis,w,d


def generate():
    visits=read(AT/'Visits.json')
    sites=read(P/'Landmarks.json')['districts']
    assert len(visits)==len(sites)==25
    target=['// Compiled by Tools/pilot_civic.py. All units in metres.',
            'namespace SeoulCivic {',
            'struct Court {int tx,ty,id,n;double x,y,ux,uy,w,d,top;};',
            'inline constexpr Court sites[]={']
    for i,(r,s) in enumerate(zip(visits,sites,strict=True)):
        t,k,di,_,_,_,axis,_,_,h,levels,_=r['building']
        assert [t,k]==s['record'] and i==di and s['district']==r['district']
        poly,n=roof_ring(t,k)
        if not poly.is_valid:
            # Match the existing pilot_game_grounding outline repair.
            assert (t,k,n)==('-14_7',44,21)
            poly=poly.buffer(0)
            assert poly.geom_type=='Polygon' and not poly.interiors
            n=len(poly.exterior.coords)-1
            assert n==20
        assert poly.is_valid and s['check']
        edge=np.array(axis)
        p,u,w,d=best_area(poly,edge/np.linalg.norm(edge),i==17)
        assert w>=d>=3.9
        print(i,r['name'],round(w,1),round(d,1),'m')
        fields=[*t.split('_'),k,n,*(round(float(x),4) for x in p),*(round(float(x),8) for x in u),round(w,3),round(d,3),h]
        target.append('{'+','.join(map(str,fields))+'},')
    # Visits.bin predates the full measured street set. Correlate by survey
    # identity, then compare the registry decisions to the shipped binary.
    decisions={(r['tile'],int(r['pin'])):r for r in csvrows(ROOT/'Reference/Footways/CrossingDecisions.csv')}
    target+=['};','struct Crossing {int tx,ty,id;double x,y,ux,uy,length,width;bool overrideShape;};',
             'inline constexpr Crossing crossings[]={']
    for i,r in enumerate(visits):
        t,k,di,reg,_,point,*_=r['crossing']
        ref=decisions[t,k]
        assert i==di and ref['register']==reg and ref['source'] in ('Atlas shape','registered')
        expect=[float(ref[c]) for c in ('east','south','dx','dy','length','width')]
        assert np.linalg.norm(np.array(point)-expect[:2])<1.6 and min(expect[4:])>1
        raw=zlib.decompress((M/'Footways/Surface'/(t+'.bin')).read_bytes()[4:])
        magic,n,_=struct.unpack_from('<3i',raw)
        assert magic==0x46535732
        records=[row[1:] for row in struct.iter_unpack('<i6f',raw[12:12+28*n]) if row[0]==k]
        if ref['source']=='Atlas shape':
            # Retained Atlas profiles are deliberately absent in the overrides.
            assert not records
            row=r['crossing']
            assert expect==[*row[5],*row[6],*row[7:9]]
        else:
            assert len(records)==1 and np.allclose(records[0],expect,rtol=0,atol=.002)
        target.append('{'+','.join(map(str,[*t.split('_'),k,*expect,int(bool(records))]))+'},')
    target+=['};','}']
    (ROOT/'Source/Seoul/Private/MetroCivicData.inl').write_text('\n'.join(target)+'\n')


if __name__=='__main__':generate()

