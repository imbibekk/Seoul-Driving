"""Intersect exported game paths with the checked local city outlines.

Keep mapped underpasses, flagged levels and ordinary streets distinct. A planar
overlap is a request to inspect a place, never a reason to erase a building.
"""
from pathlib import Path
import argparse,csv,json,math,re
from collections import defaultdict,Counter
import numpy as np
import shapely as geo
from pilot_visitor_lanes import kinds,coords,digest
from pilot_city_nearby import unpack
from pilot_rules import graph

def load(p):return json.loads(p.read_bytes())
def rows(p):
    with p.open(encoding='utf-8-sig')as f:return list(csv.DictReader(f))

# The design envelope encloses every player model. Length and width in CityFleet
# are half-extents. Do not use wheelbase as the nose-to-tail length.
def envelope():
    src=Path(__file__).resolve().parents[1]/'Source/Seoul/Public/CityFleet.h'
    definition=src.read_text().split('constexpr Axles chassis[]=',1)[1].split(';',1)[0]
    values=np.asarray([list(map(float,s.split(','))) for s in re.findall(r'\{([^{}]+)\}',definition)])
    if values.ndim!=2 or values.shape[1]!=6 or len(values)<4 or not np.all(np.isfinite(values)) or np.any(values<=0):
        raise ValueError('Review CityFleet chassis definitions')
    return values[:,3:6].max(axis=0)

def toll_geometry():
    # Namsan 1 city-side plaza. The parcel remains in the original plan test.
    # For a vehicle, use the very same eight hard obstacles as samilToll.
    root=Path(__file__).resolve().parents[1]/'Source/Seoul/Private'
    src=(root/'MetroSamil.inl').read_text()
    code=src.split('bool samilToll(',1)[1].split('site.ends.Add(site.poly.Num())',1)[0]
    def basis(name):
        point=src.split('static P '+name+'(){return P(',1)[1].split(')',1)[0]
        return np.array([float(v) for v in point.split(',')])
    origin,across,along=map(basis,('plazaEdge','plazaAxis','plazaTravel'))
    xlist=[float(v) for v in code.split('for(double x:{',1)[1].split('}',1)[0].split(',')]
    offsets=[(float(a),float(b)) for a,b in re.findall(r'site.poly.Add\(ptAt\(x([+\-.\d]+),([-.\d]+)\)\)',code)]
    corners=[(float(a),float(b)) for a,b in re.findall(r'P\(([\d.]+),([\d.]+)\)',code.split('const P ring[]=',1)[1].split(';',1)[0])]
    if len(xlist)!=8 or len(offsets)!=4 or len(corners)!=4:raise ValueError('Recheck toll roof and booths')
    # The 2-D QA export contains a clipped doorway. Validate against the
    # uncut Unreal tile used in game, not that simplified road cut-out.
    from connection_build import DB,raw
    import struct
    data=raw(DB/'1_2.bin')
    pos=50816
    count,=struct.unpack_from('<i',data,pos)
    pos+=4
    if count<=135:raise ValueError('Missing canopy parcel')
    for i in range(136):
        _,_,rings,n,triangles=struct.unpack_from('<fiiii',data,pos)
        pos+=20
        if i==135:
            pts=np.frombuffer(data,'2f',n,pos+4*rings)
            if (rings,n,triangles)!=(1,4,6) or np.max(np.abs(pts-np.array(corners)))>.025:
                raise ValueError('Unreal canopy corners changed')
        pos+=4*rings+8*n+4*triangles
    if ('roof-.255' not in code or 'roof-.27' not in code):raise ValueError('Review lowest fixture')
    roof=float(code.split('constexpr double roof=',1)[1].split(';')[0])
    floor=roof-.28   # includes lights and a small allowance
    return geo.Polygon(corners),geo.MultiPolygon([
        geo.Polygon([origin+across*(x+dx)+along*dy for dx,dy in offsets]) for x in xlist]),floor

def third_geometry():
    # Read the hard obstacles from the game. Validate the complete original
    # canopy before treating the polygon as an overhead feature.
    root=Path(__file__).resolve().parents[1]/'Source/Seoul/Private'
    src=(root/'MetroNamsan.inl').read_text()
    code=src.split('bool namsanToll(',1)[1].split('site.ends.Add(site.poly.Num())',1)[0]
    def vectors(token):
        return np.array([tuple(map(float,hit))for hit in re.findall(r'P\(([-.\d]+),([-.\d]+)\)',token)])
    bases=vectors(src.split('static P thirdGate(',1)[1].split(';',1)[0])
    heading=vectors(src.split('static P thirdFlow(',1)[1].split(';',1)[0])
    outline=vectors(code.split('const P outline[]=',1)[1].split(';',1)[0])
    corners=np.array([(float(a),float(b)) for a,b in re.findall(r'site.poly.Add\(spot\(x([+\-.\d]+),([-.\d]+)\)\)',code)])
    if (bases.shape!=(2,2) or heading.shape!=(2,2) or outline.shape!=(4,2) or corners.shape!=(4,2)
        or 'int index=-2;index<=2' not in code or 'const double x=index*3.76' not in code):
        raise ValueError('Review the Namsan 3 gates')
    islands=[]
    for origin,along in zip(bases,heading):
        side=np.array([-along[1],along[0]])
        for i in range(-2,3):
            ring=[origin+side*(3.76*i+x)+along*y for x,y in corners]
            islands.append(geo.Polygon(ring))
    # Sensor casings sit below the soffit. Include a 5 cm reserve.
    if 'piece(Slate,x,face,4.99' not in src or 'baseZ=21.537' not in code:
        raise ValueError('Re-evaluate minimum fixture height')
    return geo.Polygon(outline),geo.union_all(islands),21.537+4.99-.05

def vehicle_sweep(raw,indices):
    # Translate a full rectangle between each pair of trace vertices. Include
    # the yaw change at the start of each span, even across clipping bins.
    delta=np.diff(raw,axis=0)
    norm=np.linalg.norm(delta,axis=1)
    if not np.all(np.isfinite(raw)) or not np.any(norm>1e-6):raise ValueError('Empty centreline')
    good=np.flatnonzero(norm>1e-6)
    u=delta[good]/norm[good,None]
    prev=np.maximum(0,np.arange(len(good))-1)
    theta=np.arctan2(u[:,1],u[:,0])
    diff=(theta-theta[prev]+np.pi)%(2*np.pi)-np.pi
    for a,b in indices:
        start,end=np.searchsorted(good,[a,b])
        yield raw[good[start:end]],raw[good[start:end]+1],theta[start:end],diff[start:end]

def sweep_polygons(chunk,half,width):
    a,b,theta,delta=chunk
    if not len(theta):return geo.GeometryCollection()
    def rectangles(front,back,angle,extra=0.):
        axis=np.column_stack([np.cos(angle),np.sin(angle)])
        lateral=np.column_stack([-axis[:,1],axis[:,0]])*(width+extra)
        nose=front+axis*(half+extra)
        tail=back-axis*(half+extra)
        return geo.polygons(np.stack((nose+lateral,nose-lateral,tail-lateral,tail+lateral),axis=1))
    covers=[rectangles(b,a,theta)]
    # Include rotation about the centre. For each angular interval the
    # midpoint envelope is dilated by an upper bound on corner travel.
    bends=np.flatnonzero(np.abs(delta)>1e-7)
    if len(bends):
        slices=np.ceil(np.abs(delta[bends])/math.radians(2)).astype(int)
        mark=np.repeat(bends,slices)
        phase=(np.arange(len(mark))-np.repeat(np.cumsum(slices)-slices,slices)+.5)/np.repeat(slices,slices)
        mid=theta[mark]-delta[mark]*(1.-phase)
        extra=(math.hypot(half,width)*np.abs(delta[mark])/np.repeat(slices,slices)*.5)[:,None]
        covers.append(rectangles(a[mark],a[mark],mid,extra))
    return geo.union_all(np.concatenate(covers))

def scan(city,cache,source,report,study,output,sinwol=None,seoripul=None,namsan=None,nodeul=None,connectors=None,olympic=None):
    mf=load(city/'Manifest.json')
    root=load(report/'Samil.json')
    current=digest(cache/'graph.bin')
    expected=root['after_sha256']
    count=mf['totals']['edges']+root['added_edges']
    third=False
    for name,custom in [('Sinwol',sinwol),('Seoripul',seoripul),('Namsan',namsan),('Nodeul',nodeul),('Surface links',connectors),('Olympic',olympic)]:
        supplement=custom or report/(name+'.json')
        if custom or (current!=expected and supplement.is_file()):
            extra=load(supplement)
            if extra['source_graph']!=expected or extra['graph']['edges']!=count:
                raise ValueError(name+' supplement is for a different base graph')
            if name=='Namsan':third=True
            expected=extra['expanded_sha256']
            count+=extra['graph']['added_edges']
    if root['graph_sha256']!=mf['graph_sha256'] or expected!=current:
        raise ValueError('City and road graph versions do not match')
    shells=load(report/'Shelter checks.json')
    replacements={f"b:{v['tile']}:{v['building']}":geo.Polygon(v['outline']) for v in shells['sites'] if 'outline' in v}
    if len(replacements)!=7:raise ValueError('Station and gate repair file changed')
    raised={'b:6_-12:38','b:6_-13:42','b:12_-5:23'}
    routes=load(study/'RouteStudy.json')['routes']
    nodes,roads=graph(cache)
    kind=kinds(roads,load(cache/'matched.json'))
    flags=[r for r in rows(city/'StreetChecks.csv') if r['status']=='needs review']
    if len(roads)!=count:raise ValueError('Unknown street versions')
    def road_key(i):
        row=roads[i]
        return int(row['way']),min(int(row['a']),int(row['b'])),max(int(row['a']),int(row['b']))
    seen=set()
    line=[];paths=[];names={}
    half,half_width,tall=map(float,envelope())
    plazas={'b:1_2:135':(*toll_geometry(),493.57,'Namsan 1')}
    if third:plazas['b:0_1:1400']=(*third_geometry(),382.16,'Namsan 3')
    profile=[];roof_tests=[];checked_toll=set()
    radius=math.hypot(half,half_width)*(1+math.sqrt(2.)*math.radians(1))+.01
    sweeps=[];probed={};candidates=set();closest={};outline_failures=[]
    for step in routes:
        i,j=int(step['from_no']),int(step['to_no'])
        label=f'{i}-{j}'
        if label in names:raise ValueError('Repeated itinerary')
        expected=source/f'Visitor-{i:02}-{j:02}.csv'
        if digest(expected)!=step['trace_sha256']:raise ValueError('Trace mismatch')
        raw=np.loadtxt(expected,skiprows=1,delimiter=',')
        edges=raw[:-1,4].astype(int)
        seen.update(map(int,np.unique(edges)))
        names[label]=step['origin']+' → '+step['destination']
        if raw.shape[1]!=5 or not np.all(np.isfinite(raw)) or np.any(edges<0) or np.any(edges>=len(roads)):
            raise ValueError('Invalid trace '+label)
        ground=kind[edges]
        bins=raw[:-1,3]//65.
        breaks=np.flatnonzero((np.diff(bins)!=0)|(np.diff(ground)!=0))+1
        bounds=list(zip(np.r_[0,breaks],np.r_[breaks,len(edges)]))
        sweeps.extend(vehicle_sweep(raw[:,:2],bounds))
        for a,b in bounds:
            line.append(geo.LineString(raw[a:b+1,:2]))
            profile.append(float(raw[a:b+1,2].max()))
            paths.append((label,int(ground[a]),raw[a,3],int(edges[a])))
    if len(names)!=286:raise ValueError('Missing routes')
    starts={road_key(i) for i in seen}
    live=[]
    for row in flags:
        edge=int(row['edge'])
        if int(roads[edge]['way'])!=int(row['way']):raise ValueError('Reindexed city graph')
        if road_key(edge)in starts:live.append(row)
    print('Route segments',len(paths),len(seen),'prior raw flags',len(flags),'exact segment matches',len(live),flush=True)
    tree=geo.STRtree(line)
    # Query each tile's true bounds, including projecting wings and other extensions.
    # Test all rings of each building, preserving courtyards and repaired parts.
    previous=[];near={};checks=Counter();data=defaultdict(list);by_site={};seen_tiles=0
    def safe(a):return ("'" + a) if a.startswith(('=','+','-','@'))else a
    for tile,box in mf['bounds'].items():
        if not len(tree.query(geo.box(*box),predicate='dwithin',distance=radius)):continue
        blocks=unpack(city/'tiles'/(tile+'.js'),tile,mf['files'][tile])[0]
        seen_tiles+=1
        shapes=[];records=[]
        for block in blocks:
            fid='b:'+tile+':'+str(block[0])
            fields=[block[6:8]]+(block[9]if len(block)>9 else [])
            polys=[geo.Polygon(*a) for a in fields]
            if len(polys)==1:p=polys[0]
            else:p=geo.union_all(polys)
            if fid in plazas:
                toll_outline,booths,under,area,plaza=plazas[fid]
                if fid in checked_toll or p.difference(toll_outline).area>.04 or abs(p.area-area)>.08:
                    raise ValueError('Revisit the Namsan canopy parcel')
                checked_toll.add(fid)
                for seg in tree.query(toll_outline,predicate='dwithin',distance=radius):
                    label,lev,start,edge=paths[seg]
                    if seg not in probed:probed[seg]=sweep_polygons(sweeps[seg],half,half_width)
                    vehicle=probed[seg]
                    if not vehicle.intersects(toll_outline):continue
                    gap=vehicle.distance(booths)
                    # Conservative full-span maximum plus allowance for render offset.
                    head=under-profile[seg]-.20-tall
                    roof_tests.append(dict(route=label,level=lev,from_m=round(start,2),
                        canopy_overlap_m2=round(geo.intersection(vehicle,toll_outline).area,4),
                        island_gap_m=round(gap,4),height_reserve_m=round(head,4),
                        status='review' if gap<=1.e-6 or head<=0 else 'clear'))
                    if third:roof_tests[-1]['plaza']=plaza
            if fid in replacements:
                checks['checked_replacements']+=1
                if abs(p.area-next(v['prior_area_m2']for v in shells['sites']if f"b:{v['tile']}:{v['building']}"==fid))>.18:
                    raise ValueError('Recheck roof geometry '+fid)
                for seg in tree.query(p,predicate='intersects'):
                    route,level,distance,edge=paths[seg]
                    if level==0:previous.append((fid,route,round(float(line[seg].intersection(p).length),3)))
                p=replacements[fid]
            shapes.append(p)
            records.append((fid,block[1],block[2],block[3],block[4]))
        checks['outlines']+=len(shapes)
        if not shapes:continue
        shapes=np.array(shapes,dtype='object')
        invalid=~geo.is_valid(shapes)
        if np.any(invalid):shapes[invalid]=geo.buffer(shapes[invalid],0)
        ix,iy=tree.query(shapes,predicate='dwithin',distance=radius)
        for idx,seg in zip(ix,iy):
            fid,name,group,height,src=records[idx]
            label,lev,start,edge=paths[seg]
            if lev or fid in mf['passages'] or fid in raised or group=='roof':continue
            if fid in plazas:continue  # separately swept at both road levels above
            candidates.add(fid)
            if seg not in probed:probed[seg]=sweep_polygons(sweeps[seg],half,half_width)
            shape=probed[seg]
            if shape.is_empty:continue
            gap=float(shape.distance(shapes[idx]))
            if fid in closest and gap>=closest[fid]['gap_m'] and gap>0:continue
            a,b=geo.get_coordinates(geo.shortest_line(shape,shapes[idx]))
            loc=geo.Point(a)
            lat,lon=coords(*a)
            record=dict(building=fid,route=label,at_m=round(start+line[seg].project(loc),2),name=safe(name),
                        gap_m=round(gap,5),overlap_m2=round(float(geo.intersection(shape,shapes[idx]).area),5) if gap<.0001 else 0,
                        roadview=f'https://map.kakao.com/link/roadview/{lat:.7f},{lon:.7f}')
            if gap<=1.e-6:outline_failures.append(record)
            if fid not in closest or gap<closest[fid]['gap_m']:closest[fid]=record
        ix,iy=tree.query(shapes,predicate='dwithin',distance=.95)
        for idx,seg in zip(ix,iy):
            fid,name,group,height,src=records[idx]
            label,lev,start,edge=paths[seg]
            if lev or fid in mf['passages'] or fid in raised or group=='roof':continue
            gap=line[seg].distance(shapes[idx])
            if fid in near and gap>=near[fid]['centre_gap_m']:continue
            segline=geo.shortest_line(line[seg],shapes[idx])
            nearest=geo.get_point(segline,0)
            lat,lon=coords(nearest.x,nearest.y)
            near[fid]=dict(building=fid,route=label,name=safe(name),type=group,at_m=round(start+line[seg].project(nearest),2),
                 centre_gap_m=round(gap,4),lat=lat,lon=lon,roadview=f'https://map.kakao.com/link/roadview/{lat:.7f},{lon:.7f}')
        ix,iy=tree.query(shapes,predicate='intersects')
        for block,seg in zip(ix,iy):
            path=line[seg]
            cut=geo.intersection(path,shapes[block])
            l=cut.length
            if l<.001:continue
            place=geo.line_interpolate_point(cut,.5,normalized=True) if cut.geom_type in ('LineString','MultiLineString') else cut.point_on_surface()
            label,lev,start,edge=paths[seg]
            fid,name,group,height,src=records[block]
            cat='overhead' if lev==0 and fid in raised else 'open'if fid in mf['passages']else ['surface','bridge','tunnel','graded'][lev]
            key=(label,fid,cat)
            position=start+path.project(place)
            data[key].append((l,position,place.x,place.y))
            by_site[fid]=(name,group,height,src)
    result=[]
    for (label,fid,cat),items in data.items():
        total=sum(i[0]for i in items)
        if total<.01:continue
        _,pos,x,y=max(items)
        lat,lon=coords(x,y)
        name,group,height,src=by_site[fid]
        item=dict(route=label,trip=safe(names[label]),building=fid,name=safe(name),type=group,level=cat,
                inside_m=round(total,2),at_m=round(pos,2),height=height,height_source=src,
                lat=lat,lon=lon,roadview=f'https://map.kakao.com/link/roadview/{lat:.7f},{lon:.7f}')
        result.append(item)
    result.sort(key=lambda v:(v['level']!='surface',-v['inside_m'],v['building'],v['route']))
    if len(probed)==0 or not closest:raise ValueError('Empty body sweep')
    checks['tiles']=seen_tiles
    checks['exact_pairs']=len(live)
    checks['edges']=len(seen)
    checks['traces']=len(names)
    checks['raw_prior']=len(flags)
    checks['surface_wall_radius_m']=.95
    if checked_toll!=plazas.keys() or not roof_tests:raise ValueError('Missing toll geometry')
    if third:
        for *_,which in plazas.values():
            tested={r['route'] for r in roof_tests if r['plaza']==which}
            if not tested:raise ValueError('No drives for '+which)
            checks[which.replace(' ','_').lower()+'_routes']=len(tested)
    roof_tests.sort(key=lambda r:(r['route'],r['from_m']))
    with (output/'Toll clearance.csv').open('w',encoding='utf-8-sig',newline='')as f:
        w=csv.DictWriter(f,fieldnames=list(roof_tests[0]))
        w.writeheader();w.writerows(roof_tests)
    checks.update({'toll_routes':len(set(r['route'] for r in roof_tests)),
                   'toll_lowest_reserve_m':min(r['height_reserve_m']for r in roof_tests),
                   'toll_booth_gap_m':min(r['island_gap_m']for r in roof_tests),
                   'toll_conflicts':sum(r['status']=='review'for r in roof_tests),
                   'body_height_m':tall,'body_length_m':2*half,'body_width_m':2*half_width,
                   'envelope_candidates':len(candidates),'envelope_segments':len(probed),
                   'envelope_contacts':len(outline_failures),'closest_surface_model_m':min(x['gap_m'] for x in closest.values())})
    with (output/'Body clearance.csv').open('w',encoding='utf-8-sig',newline='')as f:
        w=csv.DictWriter(f,fieldnames='building route at_m name gap_m overlap_m2 roadview'.split())
        w.writeheader()
        w.writerows(sorted(closest.values(),key=lambda r:r['gap_m']))
    with (output/'Body contacts.csv').open('w',encoding='utf-8-sig',newline='')as f:
        w=csv.DictWriter(f,fieldnames='building route at_m name gap_m overlap_m2 roadview'.split())
        w.writeheader();w.writerows(outline_failures)
    checks['near_walls']=len(near)
    checks['old_roof_intersections']=len({(row[0],row[1])for row in previous if row[2]>.01})
    checks['old_roof_intersection_m']=round(sum(row[2]for row in previous),2)
    summary=dict(checks=checks,kinds={})
    for cat in ['surface','bridge','tunnel','graded','open','overhead']:
        r=[row for row in result if row['level']==cat]
        summary['kinds'][cat]=dict(places=len({a['building']for a in r}),route_pairs=len(r),
            longest_m=max((a['inside_m']for a in r),default=0),over_1m=len({a['building']for a in r if a['inside_m']>=1}))
    print(summary,flush=True)
    output.mkdir(parents=True,exist_ok=True)
    summary['graph_sha256']=current
    summary['shelters']=digest(report/'Shelter checks.json')
    summary['city']=digest(city/'Manifest.json')
    summary['traces']=digest(study/'RouteStudy.json')
    summary['comment']='The XY driving trace is compared to planar game outlines. Open or elevated sites and other levels remain separate. A separate 0.95 m check tests surface centre paths against solid wall outlines. The body test sweeps the maximum chassis half-extents along each ground-level path and encloses rotations at trace vertices. Only outlines within the bounding radius are candidates. This is a conservative simulation check. The Namsan canopy is checked separately against the modelled booth islands and lowest fitting. Dynamic steering drift, other overhead structures and street objects are outside this test.'
    (output/'Building screening.json').write_text(json.dumps(summary,ensure_ascii=False,indent=2)+'\n')
    for fname,table,fields in [('Outline intersections.csv',result,'route,trip,building,name,type,level,inside_m,at_m,height,height_source,lat,lon,roadview'.split(',')),
                               ('Close walls.csv',sorted(near.values(),key=lambda a:(a['centre_gap_m'],a['building'])),'building,route,name,type,at_m,centre_gap_m,lat,lon,roadview'.split(',')),
                               ('Earlier segments.csv',live,flags[0].keys())]:
        with (output/fname).open('w',encoding='utf-8-sig',newline='')as f:
            w=csv.DictWriter(f,fieldnames=fields);w.writeheader();w.writerows(table)
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ['city','cache','source','report','study','output']:parser.add_argument('--'+key,type=Path,required=True)
    parser.add_argument('--olympic',type=Path,help='Manifest for Olympic-daero eastbound lanes')
    parser.add_argument('--nodeul',type=Path,help='Manifest for the Nodeul-ro merge')
    parser.add_argument('--connectors',type=Path,help='Manifest for the verified surface turns')
    parser.add_argument('--namsan',type=Path,help='Manifest for the Noksapyeong-daero overlay')
    parser.add_argument('--seoripul',type=Path,help='Manifest for the Seocho-daero overlay')
    parser.add_argument('--sinwol',type=Path,help='Manifest for the second tunnel overlay')
    scan(**vars(parser.parse_args()))
