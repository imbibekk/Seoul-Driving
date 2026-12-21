"""Fit the Sajik-ro carriageways to Seoul's 1857, 21857 and 3126 lane surveys.
The independently measured junction offsets do not share a perfect global
translation. Use the registered A004_A crossing for the lateral tie point.
"""
import csv
import json
import struct
from collections import defaultdict
from pathlib import Path

import numpy as np
import shapely as g
from footway_roads import Streets, earth, read_index, size, OUTPUT
from footway_source import TILES, polygons

CROSSING='06-0000001960'
SITE=(-1,-1)
# Exact clipped road identities. Only the last straight section of 908603619
# is part of this alignment. Rebuilding against changed tiles must fail loudly.
WAYS=(1153283298,1153283300,908603619,1153283297)


def arms(src):
    def rows(i):
        with (src/f'TData-{i}.csv').open(encoding='utf-8-sig',newline='') as f:
            it=csv.reader(f)
            next(it)
            for row in it:
                site=int(row[0])
                if site in (1857,21857,3126):
                    yield site,row
    junctions={site:earth([float(row[3]),float(row[2])]) for site,row in rows(10144)}
    dirs={(s,int(float(r[1]))):int(r[2]) for s,r in rows(10145) if r[3]=='0' and r[2] in ('0','1')}
    pieces=defaultdict(list)
    for s,r in rows(10147):
        key=s,int(float(r[1]))
        if key in dirs:
            pieces[key].append([int(float(r[2])),float(r[3]),-float(r[4])])
    spans={}
    for key,vals in pieces.items():
        ordered=np.array(sorted(vals))
        assert np.array_equal(ordered[:,0],np.arange(len(ordered)))
        spans[key]=junctions[key[0]]+.01*np.cumsum(ordered[:,1:],axis=0)
    return dirs,spans


def build(src,cache,roads):
    dirs,spans=arms(src)
    outlines,cross=read_index(cache/'A004_A.npz')
    ring=outlines[np.flatnonzero(cross['ids']==CROSSING).item()]
    centre=np.array(g.Polygon(ring).centroid.coords[0])
    corners=g.get_coordinates(ring)[:-1]
    north,south=sorted(corners[:,1])[:2],sorted(corners[:,1])[-2:]
    observed=np.mean(south)-np.mean(north)
    assert 26.<observed<30.
    keys=[np.flatnonzero((roads.tile=='-1_-1')&(roads.way==key)).item() for key in WAYS]
    way0,way1,way2,way3=[g.get_coordinates(roads.lines[k]) for k in keys]
    sections=[(int(roads.order[k]),len(q)-1 if i==2 else 1,len(q)-1)
              for i,(k,q) in enumerate(zip(keys,[way0,way1,way2,way3]))]
    # Every member must point in the same direction as the corresponding stream.
    def station(code,first,last):
        keys=[(code,n) for n in range(first,last+1)]
        start=np.array([spans[k][0] for k in keys])
        movement=np.array([spans[k][1]-spans[k][0] for k in keys])
        direction=np.array([dirs[k] for k in keys])
        sign=movement[:,0]*(direction*2-1)
        assert np.all(np.abs(movement[:,0])>np.abs(movement[:,1]))
        y=start[:,1]
        w=sign<0
        assert max(y[w])<min(y[~w])
        pitch=np.median(np.abs(np.diff(y)))
        assert 2.65<pitch<4.2
        return dict(site=code,lanes=[first,last],west=int(w.sum()),east=int((~w).sum()),
                    pitch=round(float(pitch),4),x=float(start[:,0].mean()),y=float((min(y)+max(y))*.5))
    surveys=[station(3126,61,67),station(21857,1,8),station(21857,21,28),
             station(1857,21,28),station(1857,61,69)]
    assert [(q['west'],q['east']) for q in surveys]==[(4,3),(3,5),(3,5),(3,5),(4,5)]
    # Fit a continuous envelope through the paired road axes, the shared zebra
    # and the junction arms. Keep upstream widths at the two tie-ins to the
    # old curve. The turn pockets taper within each registration interval.
    def at(line,x):
        line=line[np.argsort(line[:,0])]
        return np.interp(x,line[:,0],line[:,1])
    west=np.vstack([way0,way2[-2]])
    east=np.vstack([way1,way3[1:]])
    def axle(x):
        return (at(west,x)+at(east,x))*.5
    registration=centre[1]-axle(centre[0])
    assert abs(registration)<2.1
    x0=way0[-1,0]-.12
    x1=way2[-2,0]+.12
    # Width and centre at the crossing are fixed by its registered outline.
    # Transitions into the neighbouring survey are interpolated, not observations.
    controls=[]
    def point(x,west_lanes,east_lanes,w,centre_y):
        controls.append([x,centre_y-w*.5,centre_y-w*.5+w*west_lanes/(west_lanes+east_lanes),
                         centre_y+w*.5,west_lanes,east_lanes])
    for x,wl,el,w in [(x0,4,3,way1[0,1]-way0[-1,1]+9.60),
                     (surveys[0]['x'],4,3,25.5),
                     (spans[21857,5][-1,0],3,4,24.5),
                     (surveys[1]['x'],3,5,observed),
                     (centre[0],3,5,observed),
                     (surveys[2]['x'],3,5,observed),
                     (surveys[3]['x'],3,5,8*3.19),
                     (way0[0,0],3,5,8*3.19),
                     (surveys[4]['x'],4,5,9*3.21),
                     (way3[1,0],4,5,9*3.14),
                     (x1,3,3,way3[-1,1]-way2[-2,1]+9.6)]:
        factor=max(0.,1.-abs(x-centre[0])/68.)
        mid=axle(x)+factor*registration
        if x==x0:
            mid=(way0[-1,1]+way1[0,1])*.5
        if x==x1:
            mid=(way3[-1,1]+way2[-2,1])*.5
        point(x,wl,el,w,mid)
    control=np.array(controls)
    assert (np.diff(control[:,0])>0).all()
    cuts=[control[0]]
    for l,r in zip(control[:-1],control[1:]):
        for s in np.linspace(0.,1.,int(np.ceil((r[0]-l[0])/2.25))+1)[1:]:
            h=l+(r-l)*s
            cuts.append(h)
    data=np.array(cuts,dtype='<f4')
    assert np.min(data[:,2]-data[:,1])>8. and np.min(data[:,3]-data[:,2])>8.
    # Measured arms supply stop-line limits, including a gap through the zebra.
    limits=[surveys[0]['x'],surveys[1]['x'],surveys[2]['x'],surveys[3]['x'],surveys[4]['x'],x1-5.]
    raw=struct.pack('<IIii2f6f',0x53504B31,len(sections),*SITE,*centre,*limits)
    for way,(idx,first,last) in zip(WAYS,sections):
        raw+=struct.pack('<iiiQ',idx,first,last,way)
    raw+=struct.pack('<i',len(data))+data.tobytes()
    TILES.mkdir(exist_ok=True,parents=True)
    OUTPUT.mkdir(exist_ok=True,parents=True)
    (TILES/'Sajik.bin').write_bytes(raw)
    meta=dict(intersection='정부서울청사',crossing=CROSSING,outline=corners.round(3).tolist(),arms=surveys,
              road_ways=WAYS,sections=sections,alignment_m=round(float(registration),3),
              controls='east north_edge divider south_edge west_lanes east_lanes'.split(),
              interpolation=control.round(3).tolist())
    (OUTPUT/'Sajik.json').write_text(json.dumps(meta,ensure_ascii=False,indent=2)+'\n')
    np.save(cache/'sajik.npy',data)
    print('Sajik-ro',len(data),centre.round(3),round(observed,2),registration,flush=True)
    return data


def roadway(data):
    return g.Polygon(np.vstack([data[:,[0,1]],data[::-1][:,[0,3]]]))


if __name__=='__main__':
    import sys
    src,cache=map(Path,sys.argv[1:])
    build(src,cache,Streets(cache))
