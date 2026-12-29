"""Fit hand-observed approach details to our existing road centrelines.

The panorama is a visual check. The road file supplies the metres, tangents
and limits, not the picture. No network, tile images or credentials needed.
"""
import argparse
import csv
import math
from pathlib import Path

import numpy as np
from pilot_samil import meshes

ROOT = Path(__file__).resolve().parents[1]
TABLE = ROOT / 'Reference' / 'Pilot' / 'Grounding' / 'Street details.csv'
TARGET = ROOT / 'Source' / 'Seoul' / 'Private' / 'MetroViewSites.inl'
# Pin the chosen axis. An updated map must be reviewed if it no longer agrees.
MESH = (342,297,196,173,20,171,214,101,12,109,1,61,82,123,8,20,50,49,130,70,52,78,155,0,235,7)
STYLES = ('none banner tube4 tube2 cone wood lowHedge mesh black white mint dark '
          'fence hedge planter posts stone pot red picket brick green bush postGold').split()


def sample(row, number):
    p = np.array([float(row['east']), float(row['south'])])
    lat, lon = map(float, row['view'].rsplit('/',1)[1].split(','))
    assert np.linalg.norm(p - [(lon-126.977)*111320*math.cos(math.radians(37.574)),
                               (37.574-lat)*111320]) < 1.
    tile = '_'.join(str(math.floor(x / 1000.)) for x in p)
    width, flags, lanes, xy = meshes(tile)[MESH[number]]
    assert not flags & 3
    angle = math.radians(float(row['bearing_deg']))
    axis = np.array([math.sin(angle), -math.cos(angle)])
    road = xy[:, :2]
    if number == 0:  # Use the surveyed, widened approach in MetroDriver.
        road = road.copy()
        road[:,0] = 13.58 + .0272 * road[:,1] + 8.
    def closest(points):
        delta = np.diff(points,axis=0)
        length = np.linalg.norm(delta,axis=1)
        assert min(length) > 0
        along = delta/length[:,None]
        to = p-points[:-1]
        fraction = np.clip((along*to).sum(1),0,length)
        lateral = np.linalg.norm(to-along*fraction[:,None],axis=1)
        agreement = along@axis
        i = (lateral+22*(1-abs(agreement))).argmin()
        assert lateral[i] < width/2+.1 and abs(agreement[i])>.95, (number,lateral[i],agreement[i])
        chain = np.cumsum(np.r_[0.,length])
        return agreement[i], chain[i]+fraction[i], chain
    if closest(road)[0] < 0:
        road = road[::-1]
    alignment, origin, chain = closest(road)
    assert alignment > .95
    low = max(0.,origin-20.)
    high = min(chain[-1],origin+(31. if number in (3,13,20) else 59.))
    steps = max(1,int((high-low)/2.15+.5))
    assert steps >= 3
    pts = np.array([np.interp(np.linspace(low,high,steps+1),chain,x) for x in road.T]).T
    # Parallel offset by the angle bisector, limiting the join at bends.
    vec = np.diff(pts,axis=0)
    lengths = np.linalg.norm(vec,axis=1)
    assert min(lengths)>1.35 and max(lengths)<2.8
    u = vec / lengths[:,None]
    normals = np.column_stack((-u[:,1],u[:,0]))
    before, after = np.vstack([normals[0],normals]), np.vstack([normals,normals[-1]])
    join = (before+after)/np.maximum(1.78,1+(before*after).sum(1))[:,None]
    return p,width,int(bool(flags&8)),np.hstack((pts,join))


def generate():
    with TABLE.open(encoding='utf-8-sig') as f:
        rows=list(csv.DictReader(f))
    assert len(rows)==len(MESH) and len({r['district'] for r in rows})==25
    sites, path = [], []
    for number,row in enumerate(rows):
        assert str(number)==row['index'] and row['observation'] and row['month']
        style = [row[x] for x in ('left','right','divider')]
        assert all(x in STYLES for x in style) and any(x!='none' for x in style)
        p,width,one,coords=sample(row,number)
        sites.append(' {%0.3f,%0.3f,%.3f,%s,%d,%d,%s}, // %s %s' %
                     (*p, width*.5, 'true' if one else 'false', len(path), len(coords),
                      ','.join('Detail::'+s for s in style), row['district'],row['location']))
        path.extend(' {%.3f,%.3f,%.5f,%.5f},'%tuple(x) for x in coords)
    return '\n'.join(['// Generated with Tools/street_details.py from Street details.csv and Metro roads.',
                      'enum class Detail : uint8 {'+', '.join(STYLES)+'};',
                      'struct ApproachSite {double x,y,half;bool one;int start,n;Detail left,right,centre;};',
                      'struct ApproachSample {double x,y,nx,ny;};',
                      'inline static constexpr ApproachSite ViewSites[]={',*sites,'};',
                      'inline static constexpr ApproachSample ViewLine[]={',*path,'};',''])


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check',action='store_true')
    check=parser.parse_args().check
    code=generate()
    if check:
        assert code==TARGET.read_text(), 'View sites are stale'
    else:
        TARGET.write_text(code)
    print(f'26 approaches, 25 districts, {sum(line.startswith(" {") for line in code.splitlines())-len(MESH)} fitted samples')
