"""Small deterministic regressions for the car outline and canopy checks."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Tools'))
import math
import numpy as np
import shapely as g
from pilot_visitor_buildings import vehicle_sweep,sweep_polygons,toll_geometry,envelope

def body_checks():
    half,width,height=envelope()
    assert np.allclose([half,width,height],[2.365,1.075,2.512])
    raw=np.array([[-5.,0.],[0.,0.],[0.,0.],[0.,8.]])
    chunks=list(vehicle_sweep(raw,[(0,1),(1,2),(2,3)]))
    a,empty,b=[sweep_polygons(c,half,width) for c in chunks]
    assert empty.is_empty
    assert a.covers(g.box(-7.,-.97,-6.4,1.01))
    assert a.distance(g.Point(-2.,1.49))>.4
    # A 90 degree yaw has a wider swept outer corner. Splitting the trace
    # into bins must not leave a hole at the common turn vertex.
    outer=g.Point(1.69,-1.69)
    assert not a.covers(outer)
    for theta in np.linspace(0.,math.pi/2.,181):
        for x in (-half,half):
            for y in (-width,width):
                c=math.cos(theta);s=math.sin(theta)
                assert b.buffer(1.e-7).covers(g.Point(c*x-s*y,s*x+c*y))
    assert b.covers(g.Point(1.8,1.8))
    assert not b.covers(g.Point(2.7,2.7))
    roof,islands,under=toll_geometry()
    assert len(islands.geoms)==8 and roof.intersects(islands) and math.isclose(under,45.10)
    assert abs(islands.area-8*.98*8.84)<.001
    assert all(island.is_valid and roof.contains(island)for island in islands.geoms)
    print('All chassis, swept-turn, split, duplicate vertex and toll geometry checks passed.')
if __name__=='__main__':
    body_checks()
