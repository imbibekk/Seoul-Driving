"""Measure the swept body of the Sadang probes against the local game model."""
import argparse,json,math,struct
from pathlib import Path
import numpy as np
import shapely as g
from pilot_city_nearby import unpack
from pilot_visitor_lanes import coords,digest,write
from pilot_visitor_buildings import envelope

def sweep(points,half,width):
    # The four corners move with the centre and yaw. For a 0.1 m step,
    # the convex hull of both endpoint poses plus the arc sagitta bounds
    # linear translation and the interpolated turn of all four corners.
    centre,axis=points[:,5:7],points[:,7:9]
    axis=axis/np.linalg.norm(axis,axis=1)[:,None]
    normals=np.column_stack((-axis[:,1],axis[:,0]))
    a,b=axis*half,normals*width
    corners=centre[:,None,:]+np.stack((a+b,a-b,-a-b,-a+b),axis=1)
    hull=g.convex_hull(g.multipoints(np.concatenate((corners[:-1],corners[1:]),axis=1)))
    angle=np.unwrap(np.arctan2(axis[:,1],axis[:,0]))
    error=math.hypot(half,width)*(1.-np.cos(np.diff(angle)*.5))+.00001
    return hull,error

def review(city,sites,traces,output):
    raw=sites.read_bytes()
    header,ns=struct.unpack_from('<II',raw)
    if header!=0x53544531:raise ValueError('Signal site header')
    points=np.frombuffer(raw,dtype='<2f',count=ns,offset=24).astype(float)
    ref=[-173.151,9638.1387]
    signal=points[np.linalg.norm(points-ref,axis=1)<.01]
    if signal.shape!=(1,2):raise ValueError('Check the Sadang-ro 27-gil signal')
    car=envelope()
    half,width=map(float,car[:2])
    obstacles={}
    mf=json.loads((city/'Manifest.json').read_bytes())
    for tile in ['-1_9','-1_10']:
        blocks=unpack(city/'tiles'/(tile+'.js'),tile,mf['files'][tile])[0]
        pieces=[]
        for b in blocks:
            fields=[b[6:8]]+(b[9]if len(b)>9 else [])
            poly=g.union_all([g.Polygon(*item)for item in fields])
            if g.distance(poly,g.Point(signal[0] if tile=='-1_9' else [-223.58,10111.05]))<25:
                pieces.append(poly)
        if not pieces:raise ValueError('No nearby buildings')
        obstacles[tile]=g.union_all(pieces)
    a=np.loadtxt(traces,skiprows=1,delimiter=',')
    if a.shape!=(54864,10) or not np.isfinite(a).all():raise ValueError('Expected 144 sampled trajectories')
    checks=[]
    for group in a.reshape((-1,381,10)):
        scenario,update,lane,phase=map(int,group[0,:4])
        if not np.all(group[:,:4]==group[0,:4]) or not np.allclose(np.diff(group[:,4]),.1):
            raise ValueError('Trace order')
        street=scenario==15506
        hull,err=sweep(group,half,width)
        wall=float(np.min(g.distance(hull,obstacles['-1_10' if street else '-1_9'])-err))
        post='' if street else round(float(np.min(g.distance(hull,g.Point(signal[0]))-err)-.133),4)
        if update and (wall<=0. or (not street and post<=0.)):raise ValueError((scenario,update,lane,phase,post,wall))
        checks.append(dict(start=scenario,updated=update,lane_variant=lane,phase=phase,
                           wall_margin_m=round(wall,4),signal_margin_m=post))
    combos={(r['start'],r['updated'],r['lane_variant'],r['phase']) for r in checks}
    expected={(15506,a,b,c)for a in range(2)for b in range(7)for c in range(10)}
    expected.update((i,a,0,0)for i in (15626,15643)for a in range(2))
    if combos!=expected:raise ValueError('Missing lane or traffic phase')
    output.mkdir(parents=True,exist_ok=True)
    table=output/'Sadang clearance.csv'
    write(table,checks)
    record=dict(body_m=[2*half,2*width],signal_xy=signal[0].tolist(),signal_radius_m=.133,
        signal_source=digest(sites),site_tiles={t:mf['files'][t]for t in obstacles},
        frames_per_trace=381,step_m=.1,tests_per_version=72,trace_hash=digest(traces),data=digest(table),
        review=['https://map.kakao.com/link/roadview/37.4831713,126.9744659',
                'https://map.kakao.com/link/roadview/37.4874298,126.9750278'],
        imagery='June 2026 at both intersections. Roadview informed the street review. The positions come from the project site inventory and building model.',
        limits='Margins in the game, measured in plan against the local outlines and a signal post. Negative margins flag possible contact. Traffic phase means an offset in starting position. The tests do not model every steering input.')
    for status in (0,1):
        test=[r for r in checks if r['updated']==status]
        record['new' if status else 'old']=dict(
            min_post_m=min(r['signal_margin_m']for r in test if r['start']!=15506),
            min_wall_m=min(r['wall_margin_m']for r in test if r['start']==15506),
            wall_contacts=sum(r['wall_margin_m']<=0. for r in test),
            post_contacts=sum(r['signal_margin_m']<=0. for r in test if r['start']!=15506))
    if not (record['old']['wall_contacts'] and record['old']['post_contacts']):raise ValueError('Check regression controls')
    (output/'Sadang clearance.json').write_text(json.dumps(record,ensure_ascii=False,indent=2)+'\n')
    print('Sadang probes',record['old'],record['new'])

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('city','sites','traces','output'):p.add_argument('--'+name,type=Path,required=True)
    review(**vars(p.parse_args()))
