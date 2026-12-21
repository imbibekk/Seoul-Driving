"""Rebuild venue geometry from existing game footprints and reviewed identities.

Only the selected parcel numbers can change. The full vertex and triangle data
also support the coarser band, which otherwise has only a rotated bounding box.
"""
from pathlib import Path
import argparse
import math
import numpy as np
import shapely as geo
from pilot_city_model import P, ROOT, read, lines, sha
from pilot_landmarks import triangles
from pilot_heights import distant_box

HEIGHTS = {'ground':0.,'climb':17.3,'stadium':49.4,'bowl':29.5,'marina':3.2,'span':6.6}

def height(row):
    if row['model']=='river':
        return 3.75*row['levels']+.44
    return HEIGHTS[row['model']]

def active():
    return {r['id']:r for r in read(P/'TerrainEvidence.json')['checks']
            if r['model'] not in ('keep','hold')}

def coords(p):
    return ','.join(str(round(float(x),5)) for x in np.asarray(p).ravel())

def deck(shape):
    c=shape.minimum_rotated_rectangle
    pts=np.asarray(c.exterior.coords)
    d=np.diff(pts,axis=0)
    u=d[np.argmax(np.linalg.norm(d,axis=1))]
    if u[0]<0:u=-u
    u=u/np.linalg.norm(u)
    v=np.array([-u[1],u[0]])
    centre=np.asarray(c.centroid.coords[0])
    dims=np.max((pts-centre)@np.stack([u,v],axis=1),axis=0)
    # Set the upper storeys back. The pontoon itself follows the exact ring.
    for shrink in np.arange(.98,.55,-.01):
        w,h=dims*shrink
        interior=geo.Polygon([centre+i*u*w+j*v*h for i,j in ((-1,-1),(1,-1),(1,1),(-1,1))])
        if shape.covers(interior):return [*centre,*u,2*w,2*h]
    raise ValueError('Cannot fit cabin within pontoon')

def build(atlas):
    evidence=read(P/'TerrainEvidence.json')
    assert evidence['footprints_sha256']==sha(atlas/'blocks.jsonl')
    selection=active()
    found={}
    for t,i,tag,h,kind,levels,_,name,usage,outline,holes in lines(atlas/'blocks.jsonl'):
        uid=f'b:{t}:{i}'
        if uid not in selection:continue
        row=selection[uid]
        assert row['source']==tag and row['was']==h and row['note'] and row['link'].startswith('https://map.kakao.com/link/map/')
        rings=[outline]+holes
        pts=np.concatenate(rings)
        shape=geo.Polygon(outline,holes)
        assert shape.is_valid and shape.area>100.
        bounds=shape.bounds
        far=distant_box(t,dict(bounds=bounds,previous_m=h,xy=shape.centroid.coords[0],id=uid)) or [1.e7,1.e7]
        found[uid]=(row,t,i,kind,rings,pts,shape,bounds,far)
    assert found.keys()==selection.keys()
    out=['// Generated from Reference/Pilot/TerrainEvidence.json by Tools/pilot_venues.py',
         'namespace SeoulVenues {',
         'enum Type {GroundOnly,Climb,Bowl,Stadium,Span,River,Marina};',
         'struct Ramp {double x0,y0,x1,y1;};',
         'struct Site {int tx,ty,id,kind,n,outer;Type type;double x0,y0,x1,y1,before,height,cx,cy;',
         ' const SeoulPlaces::Pin* ring;const int* faces;int count;double x,y,ux,uy,w,d;',
         ' SeoulPlaces::Caption caption;int floors,tint,nRamps;Ramp ramps[2];};']
    # Sample the game's surveyed stadium perimeter at equal azimuths.
    pitch=np.array(evidence['perimeters']['w168102975'][:4])
    origin=pitch.mean(axis=0)
    right=pitch[0]-pitch[1]
    right/=np.linalg.norm(right)
    down=np.array([-right[1],right[0]])
    perim=geo.Polygon(evidence['perimeters']['w168102974'])
    assert perim.contains(geo.Polygon(pitch))
    rim=[]
    for theta in np.arange(128)*2*math.pi/128:
        vec=math.cos(theta)*right+math.sin(theta)*down
        ray=geo.LineString([origin,origin+vec*210])
        end=ray.intersection(perim.boundary)
        assert end.geom_type=='Point' and 120<end.distance(geo.Point(origin))<175
        rim.append(end.coords[0])
    out+=['inline constexpr SeoulPlaces::Pin centre={'+coords(origin)+'},axis={'+coords(right)+'};',
          'inline constexpr SeoulPlaces::Pin lip[]={'+','.join('{'+coords(p)+'}' for p in rim)+'};']
    rows=[]
    ways=set()
    for idx,(uid,(row,t,i,kind,rings,pts,shape,bounds,far)) in enumerate(sorted(found.items())):
        name='r'+str(idx)
        model=row['model']
        use='GroundOnly' if model=='ground' else model.capitalize()
        out.append('inline constexpr SeoulPlaces::Pin '+name+'[]={'+','.join('{'+coords(p)+'}' for p in pts)+'};')
        faces=[]
        if model in ('river','marina','span','climb'):
            for tri in triangles(shape):
                for v in tri:
                    j,=np.flatnonzero(np.all(pts==v,axis=1))
                    faces.append(str(j))
            assert len(faces)==(len(pts)-2)*3
            out.append('inline constexpr int f'+name+'[]={'+','.join(faces)+'};')
        ramps=[]
        for bridge in row.get('ramps',[]):
            assert bridge['way'] not in ways
            ways.add(bridge['way'])
            # Apgujeong bridge paths continue 18 and 66 cm onto the landing.
            assert shape.distance(geo.Point(bridge['deck']))<.02
            assert shape.boundary.distance(geo.Point(bridge['deck']))<.7
            assert 7<math.dist(bridge['deck'],bridge['shore'])<68
            ramps.append('{'+coords([bridge['deck'],bridge['shore']])+'}')
        if model=='river':assert row['levels'] in (1,3) and len(ramps) in (1,2)
        frame=deck(shape) if model in ('river','marina') else [0.]*6
        values=[*t.split('_'),i,kind,len(pts),len(rings[0]),use,*bounds,row['was'],round(height(row),2),*far,
                name,'f'+name if faces else 'nullptr',len(faces),coords(frame),
                'SeoulPlaces::'+row.get('name','BoatBus'),row.get('levels',0),hex(row.get('roof',0)),len(ramps),
                '{'+','.join(ramps)+'}']
        rows.append('{'+','.join(map(str,values))+'},')
    out.extend(['inline constexpr Site sites[]={',*rows,'};','}'])
    (ROOT/'Source/Seoul/Private/MetroVenueData.inl').write_text('\n'.join(out)+'\n')
    print(len(found),'footprints and',len(ways),'access ramps verified.')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('atlas',type=Path)
    build(parser.parse_args().atlas)
