"""Fit the road through the low crop houses either side of Heolleung-ro.

The ground register has continuous older plots across the bridge. Roadview
shows rows of low metal hoops on both verges. Only the two checked rows
are fitted. Retain the registered outlines outside the road and verge.
"""
from pathlib import Path
import argparse
import numpy as np
import shapely as g
from shapely.affinity import affine_transform
from pilot_samil import meshes
from realism_envelopes import footprints

ROOT = Path(__file__).resolve().parents[1]
DEST = ROOT / 'Source/Seoul/Private/MetroFarmData.inl'
ROWS = [391,392,393,394,395,396,397,398,399,400,401,402,403,406,415,416]


def build():
    roads = list(meshes('6_12'))
    strips = []
    for index in (101,116,118,119,130,131,132):
        width, flags, lanes, pts = roads[index]
        assert lanes == 2 and abs(width - 5.76) < .01 and flags in (0,2)
        strips.append(g.LineString(pts[:,:2]).buffer(width/2+.99, join_style=2))
    keep_out = g.union_all(strips)
    result = ['// Tools/realism_farms.py. Metres, city reference frame.']
    prior = remaining = 0.
    registered = rings = 0
    for desc, shape in footprints('6_12',all_sizes=True):
        tile,i,kind,height,vertices,bounds = desc
        if i not in ROWS:
            continue
        assert kind == 0 and height == 3.2 and vertices == 4 and bounds == 1
        prior += shape.area
        registered += 1
        original = shape.minimum_rotated_rectangle
        p = np.array(original.exterior.coords)
        vectors = np.diff(p,axis=0)
        v = vectors[np.argmax(np.linalg.norm(vectors,axis=1))]
        v /= np.linalg.norm(v)
        if v[0] < 0:
            v *= -1
        u = np.array([-v[1], v[0]])
        mid = np.array(original.centroid.coords[0])
        radius = np.ptp((p-mid)@u)/2
        assert 2.5 < radius < 4.5
        crops = sorted(g.get_parts(shape.difference(keep_out)),key=lambda x:x.bounds)
        lo,hi = shape.bounds[:2],shape.bounds[2:]
        result.append(f'case {i}:')
        result.append(' if(!bound(%.3f,%.3f,%.3f,%.3f))return false;' % (*lo,*hi))
        for crop in crops:
            if crop.area < 5:
                continue
            remaining += crop.area
            rings += 1
            assert crop.geom_type == 'Polygon' and not crop.interiors
            # Preserve the actual contact polygon, including the fragments
            # on opposite verges, separately from the curved cladding.
            result.append(' ring({'+','.join('P(%.3f,%.3f)' % xy for xy in list(crop.exterior.coords)[:-1])+'});')
            section = affine_transform(crop,[*v,*u,-mid@v,-mid@u])
            _,bottom,_,top = section.bounds
            heights = set(y for x,y in section.exterior.coords)
            heights.update(y for y in radius*np.sin(np.linspace(-np.pi/2,np.pi/2,15)) if bottom<y<top)
            # Every interval is bounded by two consecutive edge events.
            # Horizontally concave fragments can yield several spans.
            for low,high in zip(sorted(heights),sorted(heights)[1:]):
                if high-low < .0005:
                    continue
                def runs(y):
                    line=g.LineString([(-125.,y),(125.,y)])
                    return sorted((p.bounds[0],p.bounds[2]) for p in g.get_parts(section.intersection(line)) if p.length>1.e-7)
                e=min(.0000008,(high-low)*1.e-4)
                a,b=runs(low+e),runs(high-e)
                if len(a)!=len(b):
                    raise ValueError((i,low,high,a,b))
                lift=lambda y: 1.86+1.34*np.sqrt(max(0.,1.-(y/radius)**2))
                for (l,r),(q,s) in zip(a,b):
                    values=[*(mid+v*l+u*low),*(mid+v*r+u*low),*(mid+v*q+u*high),*(mid+v*s+u*high),lift(low),lift(high)]
                    result.append(' band('+','.join('%.3f'%v for v in values)+');')
        result.append(' break;')
    assert registered == len(ROWS)
    print(f'{registered} rows, {rings} retained pieces, {prior:.1f} original m², {remaining:.1f} outside the lane and verge.')
    return '\n'.join(result)+'\n'


if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--generate',action='store_true')
    args=p.parse_args()
    body=build()
    if args.generate:
        DEST.write_text(body,encoding='utf-8')
    elif DEST.read_text(encoding='utf-8')!=body:
        raise ValueError('Crop rows changed. Check the alignment before regenerating.')
