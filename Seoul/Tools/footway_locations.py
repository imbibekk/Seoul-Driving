"""Local street lookup for each previous divider conflict, including boundary cases."""
import csv
from collections import Counter
import json
from pathlib import Path
import sys

import numpy as np
import shapely as g

from field_base import metres,origin,ref
from footway_source import OUTPUT,read_index
from footway_check import original
from footway_guide import rows
from footway_space import WalkSpace


def line(geom):
    xy=(g.get_coordinates(g.simplify(geom,.11))*10.).round().astype(int)
    return 'M'+' '.join('%d,%d'%(x,y) for x,y in xy)


def sample(tree,windows,make):
    a,b=tree.query(windows,predicate='intersects')
    kept,local=np.unique(b,return_inverse=True)
    ids=[[] for _ in windows]
    for i,j in zip(a,local):
        ids[i].append(int(j))
    data=[make(int(i),tree.geometries[i]) for i in kept]
    return data,[sorted(v) for v in ids]


def generate(cache,release):
    review=rows('MedianReview.csv')
    geometry=original()[[int(v['legacy_id']) for v in review]]
    xy=np.array([[float(v['east_m']),float(v['south_m'])] for v in review])
    lonlat=xy/metres+origin
    windows=g.box(xy[:,0]-135.,xy[:,1]-90.,xy[:,0]+135.,xy[:,1]+90.)
    world=WalkSpace(cache,False)
    r=world.roads
    road_names={int(k):s for k,s in zip(r.way,r.name) if s}
    # Walkable strips and crossings are drawn from exactly the same files as
    # the packaged game. Land-use and aerial textures are deliberately absent.
    routes,_=read_index(cache/'current.npz')
    records=rows('Routes.csv')
    streets,slist=sample(world.street,windows,lambda i,obj:line(obj.exterior))
    paths,plist=sample(g.STRtree(routes),windows,lambda i,obj:[
        i,records[i]['source'],records[i]['link_or_way_ids'],line(obj)])
    before,blist=sample(g.STRtree(geometry),windows,lambda i,obj:[
        int(review[i]['legacy_id']),line(obj)])
    crossings=rows('CrossingAssignments.csv')
    shapes=[]
    for row in crossings:
        x,y,u,v,l,w=map(float,(row[k] for k in ('east','south','dx','dy','length','width')))
        p=np.array([x,y]);delta=np.array([u,v])*l*.5
        shapes.append(g.LineString([p-delta,p+delta]).buffer(w*.5,cap_style='flat'))
    stripes,zlist=sample(g.STRtree(shapes),windows,lambda i,obj:[
        crossings[i]['register'],crossings[i]['source'],line(obj.exterior)])
    junctions=json.loads((ref/'Field/Junctions.json').read_bytes())['sites']
    nearest=g.STRtree(g.points([j[6] for j in junctions])).nearest(g.points(xy))
    districts=rows('Districts.csv')
    gu={row['district']:int(row['id']) for row in districts}
    listed=[];details=[]
    audit=rows('DividerChecks.csv')
    assert len(audit)==len(review)
    retained={int(r['route']):list(map(int,r['link_or_way_ids'].split())) for r in records if int(r['enters_mapped_island'])}
    selected=json.loads((OUTPUT/'GameplaySites.json').read_bytes())
    assigned=Counter()
    for i,old in enumerate(review):
        key=int(old['legacy_id'])
        assert key in {before[k][0] for k in blist[i]}
        x,y=xy[i]
        lon,lat=lonlat[i]
        district=old['district']
        ways=list(map(int,[old['osm_way_1'],old['osm_way_2']]))
        road=next((str(road_names[w]) for w in ways if w in road_names),'')
        j=junctions[nearest[i]]
        delta=float(np.linalg.norm(j[6]-xy[i]))
        negative=int(old['explicit_no_inner_sidewalk'])
        bus=int(old['bus_corridor'])
        assigned[district]+=1
        result=audit[i]
        assert int(result['legacy_id'])==key
        nearest_path=int(result['nearest_current_route'])
        proximity=float(result['point_to_route_m'])
        marked=list(map(int,result['mapped_at_marker'].split()))
        elsewhere=list(map(int,result['mapped_in_any_section'].split()))
        sections=int(result['tested_sections'])
        assert set(marked)<=set(elsewhere)<=set(retained)
        if proximity<80.:
            assert nearest_path in {paths[k][0] for k in plist[i]}
        listed.append([key,gu.get(district,0),road,*np.rint(xy[i]*10).astype(int).tolist(),round(lat,6),round(lon,6),
                       ways,negative,bus,slist[i],plist[i],blist[i],zlist[i],j[1],j[2],round(delta),
                       sections,nearest_path,proximity,marked,elsewhere])
        details.append([key,district,road,round(lat,6),round(lon,6),*ways,negative,bus,
                        len(plist[i]),len(zlist[i]),j[1],j[2],round(delta,1),
                        sections,nearest_path,proximity,result['mapped_at_marker'],result['mapped_in_any_section'],
                        ' '.join(str(way) for route in elsewhere for way in retained[route])])
    for row in districts:
        assert assigned[row['district']]==int(row['old_candidates'])
    assert assigned['edge']==json.loads((OUTPUT/'Before.json').read_bytes())['outside']
    data=dict(retained=retained,cases=listed,streets=streets,old=before,walks=paths,marks=stripes,
              gu=['Boundary']+[row['district'] for row in districts],
              default=next(x['legacy'] for x in selected[12]['cases'] if x['road']=='사직로'))
    template=Path(__file__).with_suffix('.html').read_text()
    doc=template.replace('@@ATLAS@@',json.dumps(data,separators=(',',':'),ensure_ascii=False).replace('<','\\u003c'))
    for where,back in [('Street','index.html'),('Field','Footways.html')]:
        folder=release/where
        with (folder/'Locations.csv').open('w',encoding='utf-8-sig') as f:
            out=csv.writer(f,lineterminator='\n')
            out.writerow(['previous_route','district','road','latitude','longitude','osm_way_a','osm_way_b',
                          'explicit_no_inner_sidewalk','bus_corridor','active_walks_in_window',
                          'active_crossings_in_window','closest_junction','junction_name','junction_distance_m',
                          'divider_sections_checked','closest_current_walk','distance_to_walk_m',
                          'mapped_routes_at_marker','mapped_routes_in_any_section','mapped_island_osm_ways'])
            out.writerows(details)
        (folder/'Locations.html').write_text(doc.replace('@@BACK@@',back))
    print('All cases',len(listed),'boundary',assigned['edge'],'named',sum(bool(c[2]) for c in listed),
          'paths',len(paths),'marks',len(stripes),'bytes',len(doc.encode()))


if __name__=='__main__':
    generate(*map(Path,sys.argv[1:]))
