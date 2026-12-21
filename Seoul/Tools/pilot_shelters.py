"""Reproduce eight clearance repairs on the local game's generic roof geometry.

XY distances in metres. Station names and exit numbers are checked against
the existing graph export. NGII A2 and B2 use the pinned KoreaWorld export.
No remote service, provider tiles, or network credentials are used.
"""
from pathlib import Path
import argparse,csv,json,struct,zlib,math
import mapbox_earcut
import numpy as np
import shapely as g
from pilot_visitor_lanes import Survey,digest,graph,kinds,coords,write
from pilot_visitor_dividers import load_markings
from pilot_samil import meshes

# Selected only after a review of the individual sites. These are local tile
# and building IDs. Nothing in the generation process erases a building on
# a proximity test. Two older, graded roof replacements remain untouched.
PRIOR={('6_-12',38),('6_-13',42)}
COVERS={
 ('-5_1',25):('홍대입구역','station','2026-06',(3404932011,)),
 ('-6_0',43):('가좌역','station','2025-06',(3405024658,)),
 ('-6_0',44):('가좌역','station','2025-06',(3405024659,)),
 ('0_8',3):('구반포역','paired','2025-06 and 2026-06',(3413867729,3413867730)),
 ('2_0',110):('동호로','awning','2026-07',()),
 ('2_0',109):('청계천로','awning','2026-06',()),
 ('-5_-2',43):('명지전문대','gate','2025-06 and 2026-06',()),
 ('12_-5',23):('신내동','screen','2024-03',())
}
CONTRACT='https://www.g2b.go.kr/pn/pnp/pnpe/UntyAtchFile/downloadFile.do?bidPbancNo=20240310891&bidPbancOrd=000&fileSeq=13&fileType=&prcmBsneSeCd=07'
def require(ok,msg):
    if not ok:raise ValueError(msg)

def scan(db,inputs):
    for f in sorted(db.glob('*[0-9]_*[0-9].bin')):
        require(digest(f)==inputs[f.name],'Geometry changed '+f.name)
        raw=zlib.decompress(f.read_bytes()[4:])
        n,=struct.unpack_from('<i',raw,50816)
        ix=50820
        for k in range(n):
            h,kind,nr,nv,ni=struct.unpack_from('<f4i',raw,ix)
            a=ix+20
            ix=a+4*nr+8*nv+4*ni
            if kind!=5:continue
            points=np.frombuffer(raw,'<f',2*nv,a+4*nr).reshape(-1,2).astype(float)
            ends=np.frombuffer(raw,'<i',nr,a)
            rings=np.split(points,ends[:-1])
            yield (f.stem,k),h,g.Polygon(rings[0],rings[1:]),rings

def vec(a):
    return a/np.linalg.norm(a)

def projections(roof,sv,streets,mapped,tree,edges):
    # Flag potential vertex posts individually. Custom roofs are excluded
    # downstream. The two nearest-feature tests are independent.
    xy=np.concatenate([z[3][0]for z in roof])
    ids=np.repeat(np.arange(len(roof)),[len(z[3][0])for z in roof])
    pts=g.points(xy)
    a,b=sv.index.query(pts,predicate='dwithin',distance=1.4)
    dd=g.distance(pts[a],sv.lines[b]);dmin=np.full(len(xy),999.)
    np.minimum.at(dmin,a,dd)
    a,b=tree.query(pts,predicate='dwithin',distance=16.)
    b=mapped[b];d=g.distance(pts[a],streets[b])-.5*edges['width'][b]
    ed=np.full(len(xy),99.);np.minimum.at(ed,a,d)
    joint=(dmin<1.25)&(ed<-.23)
    hits={roof[i][0]:int(np.count_nonzero((ids==i)&joint))for i in np.unique(ids[joint])}
    require(set(hits)==set(COVERS)|PRIOR,'Review new roof or lane observations')
    return hits,dict(outlines=len(roof),potential_posts=len(xy),proximity=int(sum(dmin<1.25)),road=int(sum(ed<0)),
                     candidates=int(sum(joint)),sites=len(hits),previous_custom=len(PRIOR),adjusted=len(COVERS))

def cross_sections(roof,sv,markings):
    # The route planner is clipped at the city limits. Check all rendered
    # carriageways, including the through motorway that crosses the boundary.
    tile=meshes('12_-5')
    roads=[26,72,74]
    streets={j:g.LineString(tile[j][3][:,:2])for j in roads}
    require(all(tile[j][2]==3 for j in roads),'Sinnae road layout')
    # Korean Public Procurement Service 20240310891-000, file 13.
    # Sheets 2-001..003. STA 5+960 at north, 5+810 at south.
    raw=np.array(roof.exterior.coords)[:-1]
    require(raw.shape==(8,2),'Sinnae footprint')
    u=vec(raw[3]-raw[2])
    n=np.array([-u[1],u[0]])
    origin=np.array(roof.centroid.coords[0])
    require(u[1]>.96 and abs((np.ptp(raw@u))-150.)<2,'Interchange direction')
    mark=markings[(np.linalg.norm(markings[:,:2]-origin,axis=1)<120)&(markings[:,4]==501)]
    marks=g.linestrings(mark[:,:4].reshape(-1,2,2))
    divider=markings[(np.linalg.norm(markings[:,:2]-origin,axis=1)<124)&(markings[:,4]==503)]
    paint=g.linestrings(divider[:,:4].reshape(-1,2,2))
    refs=[];extra=[]
    splits=[];ramp_sep=[];deviation=[]
    main=meshes('12_-5')
    for ix in (72,74,75):
        w,fl,l,pts=main[ix]
        require(len(pts)==2 and (fl,l)=={72:(8,3),74:(12,3),75:(8,1)}[ix],('approach',ix))
    def sample_xy(p,location):return list(p+n*location)
    # The pavement seams at the two portals are in the game mesh.
    # Compute those from the driving layer, independently of the roof.
    p0=main[74][3][0,:2]
    p1=main[74][3][1,:2]
    apron_a=main[72][3][0,:2]
    apron_b=main[75][3][1,:2]
    require(abs((p0-origin)@u+75.5)<.18 and abs((p1-origin)@u-75.5)<.18 and
            abs((apron_b-origin)@u-118.9)<.16 and abs((apron_a-p0)@u)<.008,'Unexpected portal coverage')
    clearances=[];shifts=[]
    for i in range(51):
        offset=i*3.
        p=origin+(offset-75.)*u
        line=g.LineString([p+n*28,p-n*28])
        def loc(v):return float((np.array(v.intersection(line).coords[0])-p)@n)
        cuts=sorted([loc(w) for w in marks if w.intersects(line) and -14.<loc(w)<-6.])
        require(len(cuts)==2 and 2.45<cuts[1]-cuts[0]<3.9,('B2 median',offset,cuts))
        centre=sum(cuts)*.5
        # Taper over STA 5+810 to 5+880. The north 80 m is constant.
        w=24.89316+(27.61963-24.89316)*max(0.,offset-80.)/70.
        right=centre+w
        measure=sv.index.query(line,predicate='intersects')
        positive=[loc(sv.lines[j])for j in measure if sv.directions[j]@u>.93 and -15.<loc(sv.lines[j])<18.]
        negative=[loc(sv.lines[j])for j in measure if sv.directions[j]@u<-.93 and -21.<loc(sv.lines[j])<3.]
        require(len(positive)>=4 and len(negative)>=2,('A2 cross section',offset))
        require(max(negative)<centre<min(positive) and max(positive)<right,'Median side')
        road_sides=[]
        for j in roads:
            if not streets[j].intersects(line):continue
            v=loc(streets[j])
            if -24<v<20:road_sides.append(v)
        require(len(road_sides)>=3,('No road link under the roof',i))
        # The game's straight southbound mesh can overrun the measured
        # median by half a metre on the inside of the curve. Keep the
        # posts in the measured median while clearing that surface.
        cross=sorted(road_sides)
        require(len(cross)==3,'Recheck the opposite carriageway')
        original=centre
        centre=min(centre,cross[1]-5.11)
        right=centre+w
        shifts.append(abs(centre-original))
        require(cuts[0]+.25<centre<cuts[1]-.25,'Conflict between road meshes')
        clearances.append([min(min(positive)-centre,centre-max(negative)),right-max(positive),
                           min(min(abs(r-centre),abs(r-right))for r in road_sides)])
        left=p+n*centre
        # The two measured interior stripes and the median delineation
        # define the three traffic lanes. Ramp edges come from A2 axes
        # because B2 does not include both ramp boundaries here.
        div=sorted([loc(v)for v in paint if v.intersects(line)and -7.<loc(v)<7.])
        require(len(div)==2 and 3.36<div[1]-div[0]<3.95,'B2 separators')
        ax=sorted(positive)
        require(len(ax)in (4,5) and ax[3]-ax[2]>6.85,('ramp',i,ax))
        border=ax[2]+.5*(div[1]-div[0])
        lane_edges=np.array([cuts[1],*div,border])
        dev=np.max(abs(.5*(lane_edges[1:]+lane_edges[:-1])-ax[:3]))
        deviation.append(dev)
        require(dev<.35,('A2/B2 differ',dev,i))
        # Fit the three lanes to the current joins over the final 12 m.
        # Preserve measured values for the remainder of the span.
        blend=max(0.,1.-min(i,50-i)*.25)
        blend=blend*blend*(3.-2.*blend)
        aligned=cross[1]+np.array([-4.6,-1.6,1.6,4.6])
        stripe=lane_edges*(1.-blend)+blend*aligned
        r0,r1=ax[3],ax[-1]
        # The entry to the existing single-lane slip is 1.4 m east of A2.
        # Ease that shift back to data over the first four stations.
        if i<4:r0=r1=r0*(1.-blend)+cross[2]*blend
        gutter=.5*(border+ax[3]-1.82)
        middle=.5*(r0+r1)
        require(centre+.29<stripe[0] and stripe[-1]+.6<gutter<r0-2.26 and r1+2.1<right,('shoulder',i))
        require(abs(cross[2]-gutter)>1.31 and abs(cross[1]-gutter)>5.35,'ramp path')
        sep=r1-r0
        if sep>=3.:splits.append(i)
        ramp_sep.append(sep)
        refs.append([*sample_xy(p,centre),float(w),*(stripe-centre),gutter-centre,r0-centre,r1-centre])
    # The old one-lane link around the south portal ends inside a wide
    # fork. Continue both surveyed trajectories to that same fork.
    t_end=(apron_b-origin)@u
    for along in np.linspace(75.,t_end,16)[1:]:
        p=origin+along*u
        line=g.LineString([p+n*17,p+n*2.])
        ix=sv.index.query(line,predicate='intersects')
        lanes=sorted(loc(sv.lines[j])for j in ix if sv.directions[j]@u>.93)
        require(len(lanes)==2 and 3.5<lanes[1]-lanes[0]<4.4,('exit',along,lanes))
        extra.append([float(p[0]),float(p[1]),*lanes])
    require(splits and splits==list(range(min(splits),51)),('non-continuous widening',splits))
    closest=np.min(clearances,axis=0)
    require(min(closest)>2.26 and closest[2]>=5.09,closest)
    # B2 intersections can have sub-decimetre rounding noise. Keep the
    # original coordinates for position, then interpolate the thin panels.
    params=dict(start_station=5810,end_station=5960,length_m=150,width_m=[24.89316,27.61963],
        taper_m=70,profile_height_m=10.,radii_m=[150.,5.],frame_interval_m=3.,purlin_pitch_m=2.,frames=len(refs),
        minimum_axis_separation_m=dict(zip(['median_a2','outside_a2','game_axis'],np.round(closest,3).tolist())),
        max_median_shift_m=round(float(max(shifts)),3),source=CONTRACT,document_sha256='2da022afcd7fe2bb2399004d842bd2b54451157811cb671918564c91061e2361',
        sheets=['2-001','2-002','2-003'],orientation='Guri-bound, increasing game south. Stationing decreases along travel.')
    params.update(three_lane_samples=51,ramp_sample_count=51+len(extra),
          a2_vs_b2_estimated_max_centre_delta_m=round(float(max(deviation)),3),
          first_ramp_divider_m_from_north=3*min(splits),last_section_separation_m=round(ramp_sep[-1],3),
          fit='Three mainline lanes. Two B2 stripes at all 51 sections. End tapers blend over 12 m. The adjacent single lane forks as A2 separates by 3 m. Shoulder widths, painted dash phase, post sizes, vertical alignment and 1.5% crossfall are estimates.')
    return refs,extra,params
# IDs refer to the existing, drawn road polylines. The mask is local:
# don't infer that an exit, transit way and every lane nearby have the same grade.
CROSS={
 ('-5_1',25):[4,65],
 ('-6_0',43):[142],
 ('-6_0',44):[142,53],
 ('0_8',3):[1,174],
 ('2_0',110):[177],
 ('2_0',109):[177,456],
 ('-5_-2',43):[0,150],
}
def local_mask(key,shape,sv,streets,road_hit,edges):
    tile=meshes(key[0])
    surfaces=[]
    for j in CROSS[key]:
        width,flags,lanes,points=tile[j]
        surfaces.append(g.LineString(points[:,:2]).buffer(width*.5+.34))
    surfaces.extend(streets[j].buffer(edges[j]['width']*.5+.34)for j in road_hit)
    mask=g.union_all(surfaces)
    its=sv.index.query(shape,predicate='dwithin',distance=10.)
    lane=g.union_all(sv.lines[its])
    return mask.union(lane.buffer(1.76)),lane

def school_access(root,walk,official,hd,manifest):
    # At Myongji College the registered paint fans out towards Gajwa-ro.
    # B3 is only a box. Preserve the municipal polygon's four actual corners.
    from field_base import book,project
    from pilot_crossing_ground import b3_rectangles
    token='06-0000019144'
    city=official/'OA-23081-1.xlsx'
    require(digest(city)==json.loads(manifest.read_bytes())['input_sha256'][city.name],'Register snapshot')
    rec=[v for v in book(city)if v[2]==token]
    require(len(rec)==1 and rec[0][5:7]in (('무','명지전문대'),['무','명지전문대']),'Gate identity')
    origin=np.array([-4629.,-1135.])
    axis=vec(np.array([.81,-.586]))
    n=np.array([-axis[1],axis[0]])
    loc=project([rec[0][7:9]])[0]
    z=np.load(walk/'A004_A.npz');ids=z['ids'].tolist()
    require(ids.count(token)==1,'Mixed gate IDs')
    i=ids.index(token);pts=z['xy'][z['starts'][i]:z['starts'][i+1]].astype(float)
    require(len(pts)==5 and np.array_equal(pts[0],pts[-1]),'Crossing shape')
    corners=pts[:4]
    ring=g.Polygon(corners)
    rect,keys=b3_rectangles(hd,manifest)
    hits=np.flatnonzero(np.linalg.norm(rect.mean(1)-loc,axis=1)<3.)
    require(len(hits)==1 and keys[hits[0]]=='-3_-1:208' and ring.contains(g.Point(loc)),'Gate corroboration')
    widths=np.linalg.norm(corners[[1,2]]-corners[[0,3]],axis=1)
    d=(corners-origin)@axis;v=(corners-origin)@n
    require(10.<widths[0]<12. and 15.<widths[1]<16. and v[0]<-5.<5.<v[1] and d[0]-d[3]>3.9,'Width check')
    fit=root/'Reference'/'Footways'/'CrossingFits.csv'
    with fit.open(encoding='utf-8-sig')as f:prior=[row for row in csv.reader(f)if row[:3]==['-5_-2','18',token]]
    require(len(prior)==1 and abs(float(prior[0][10])-3.9)<.05,'Earlier compressed paint')
    width=meshes('-5_-2')[150]
    require(width[1]==0 and len(width[3])==30 and np.linalg.norm(width[3][1,:2]-origin)<6.,'Road changed')
    return corners,dict(id=token,school=rec[0][6],signal=rec[0][5],source='OA-23081 + A004_A',
        corroboration=keys[hits[0]],prior_length_m=float(prior[0][10]),
        new_edges_m=np.round(widths,3).tolist(),area_m2=round(ring.area,2),corners=np.round(corners,6).tolist(),
        site='https://map.kakao.com/link/roadview/37.5840068,126.9242798',checked='2026-06',
        note='Hand-off between the school and Gajwa-ro. The opening uses the four vertices of the same registered crossing, verified against B3. Paint pitch and the taper into the campus are estimates.')

def build(root,cache,hd,manifest,walk,official,output):
    gateCorners,entrance=school_access(root,walk,official,hd,manifest)
    db=root/'Content/Metro'
    inputs=json.loads((root/'Reference/Atlas/Inputs.json').read_bytes())['files']
    roofs=list(scan(db,inputs))
    sv=Survey(hd,manifest)
    nodes,edges=graph(cache)
    levels=kinds(edges,json.loads((cache/'matched.json').read_bytes()))
    streets=g.linestrings(np.stack([nodes['p'][edges['a']],nodes['p'][edges['b']]],axis=1))
    active=np.flatnonzero(levels==0)
    tree=g.STRtree(streets[active])
    doors=json.loads((cache/'tags.json').read_bytes())['entrances']
    hits,counts=projections(roofs,sv,streets,active,tree,edges)
    vertices=[];faces=[];sites=[];summary=[];old=[];dropped=0
    heights={'screen':10.,'gate':5.8,'station':3.3,'paired':3.3,'awning':3.3}
    for tag,(key,(name,style,dated,gate_ids))in enumerate(COVERS.items()):
        (tile,k),height,shape,rings=next(z for z in roofs if z[0]==key)
        require(len(rings)==1 and shape.is_valid and abs(height-3.3)<.05,('roof',key))
        points=rings[0]
        x,y=map(int,tile.split('_'))
        mid=np.mean(points,axis=0)
        lat,lon=coords(*mid)
        chosen=[]
        for node in gate_ids:
            pt,num=doors[str(node)]
            require(shape.distance(g.Point(pt))<.1,'Check mapped station exit')
            chosen.append(dict(osm_node=node,reference=num))
        item=dict(tile=tile,building=k,location=name,kind=style,prior_area_m2=round(shape.area,2),
              sites_flagged=hits[key],exits=chosen,visual_check=dated,
              reference=f'https://map.kakao.com/link/roadview/{lat:.7f},{lon:.7f}')
        i0=len(vertices);f0=len(faces);p0=len(old);old.extend(points)
        if style=='screen':
            sections,extra,params=cross_sections(shape,sv,load_markings(hd,manifest))
        else:
            road_hit=active[tree.query(shape,predicate='dwithin',distance=17.)]
            mask,lane=local_mask(key,shape,sv,streets,road_hit,edges)
            item['old_axis_cut_m']=round(shape.intersection(lane).length,2)
            # Choose the first setback that clears both the measured lanes
            # and the game surfaces. Only Gajwa 2 needs a narrower shade
            # to fit between the station wall and the edge of the lane.
            if style=='station':
                d=np.diff(np.vstack([points,points[0]]),axis=0)
                axis=vec(d[np.argmax(np.linalg.norm(d,axis=1))])
                if axis[0]<0:axis*=-1
                out=np.array([axis[1],-axis[0]])*(-1 if k==25 else 1)
                fit=None
                for j in range(97):
                    offset=.05*j
                    candidate=points+out*offset
                    if key==('-6_0',43):
                        lateral=(candidate-mid)@out
                        candidate-=np.maximum(0.,lateral-4.39)[:,None]*out
                    poly=g.Polygon(candidate)
                    if not poly.intersects(mask):
                        fit=candidate
                        item['roadside_setback_m']=round(offset,2)
                        break
                require(fit is not None and poly.area>shape.area*.63,('No clear position',key))
                along=(fit-mid)@axis
                across=(fit-mid)@out
                # Start the sloping canopy at the tagged end of the stairs.
                invert=1 if (np.array(doors[str(gate_ids[0])][0])-mid)@axis<0 else -1
                x1,x2=sorted([along.min(),along.max()],reverse=invert<0)
                y1,y2=across.min(),across.max()
                fit=np.array([mid+axis*s+out*t for s,t in ((x1,y1),(x1,y2),(x2,y2),(x2,y1))])
            elif style=='gate':
                # Existing arched passage. Preserve the outline overhead
                # and put its supporting piers outside the street.
                fit=points
            else:
                rem=shape.difference(mask.buffer(.075))
                largest=max(g.get_parts(rem),key=lambda v:v.area,default=g.Polygon())
                require(largest.area>2,('No retained overhang',key,largest.area))
                kept=largest.simplify(.035)
                fit=np.asarray(kept.exterior.coords)[:-1]
            revised=g.Polygon(fit)
            require(revised.is_valid and revised.area>2. and (style=='gate'or revised.disjoint(mask)),('Overhang',key))
            use=[]
            for point in fit:
                ok=g.Point(point).disjoint(mask)
                if style=='gate' and ok:
                    lateral=(point-np.array([-4629.,-1135.]))@np.array([.586,.81])
                    if -8.2<lateral<9.7:ok=False
                if style=='gate' and ok and any(np.linalg.norm(other-point)<3. for other in use):ok=False
                if ok:use.append(point)
                vertices.append([*point,int(ok)])
            require(len(use)>=2,('No clear piers',key))
            tris=mapbox_earcut.triangulate_float64(fit,np.array([len(fit)],dtype=np.uint32))
            require(len(tris)==3*len(fit)-6,('Triangles',key))
            faces.extend(np.asarray(tris,dtype=int)+i0)
            minpost=min(g.Point(point).distance(lane) for point in use)
            require(minpost>1.72,'Lane gap')
            item.update(outline=np.round(fit,5).tolist(),post_points=np.round(np.array(use),5).tolist(),area_m2=round(revised.area,2),posts=len(use),nearest_post_to_survey_m=round(minpost,2),
                new_axis_cut_m=round(revised.intersection(lane).length,2),height_m=heights[style])
        sites.append([x,y,k,tag,p0,len(points),i0,len(vertices)-i0,f0,len(faces)-f0])
        summary.append(item)
    output.mkdir(parents=True,exist_ok=True)
    record=dict(campus=entrance,counts=counts,sites=summary,noise_enclosure=params,
      inputs={'graph':digest(cache/'graph.bin'),'station_access':digest(cache/'tags.json'),'hd':digest(manifest),'polygons':digest(walk/'A004_A.npz'),'register':digest(official/'OA-23081-1.xlsx')},
      method='Individual game roofs checked against OSM station exits, city surfaces, NGII A2 and B2, and dated external visual references. City-wide screen thresholds are 1.25 m to A2 and 0.23 m inside a mapped road.',
      estimates='Game DEM, station widths, ramp transitions, material colours and entrance structure heights are approximate. Guri-bound enclosure profile follows public drawings. Its alignment interpolates B2 measurements. Surface road links are unchanged.')
    (output/'Shelter checks.json').write_text(json.dumps(record,ensure_ascii=False,indent=2)+'\n')
    with (output/'MetroShelterData.inl').open('w')as f:
        f.write('// Generated by Tools/pilot_shelters.py. NGII / VWorld via KoreaWorld, OSM contributors.\n')
        def table(header,rows):
            f.write('inline constexpr '+header+'[]={\n')
            for row in rows:f.write(' {'+','.join(str(v)if isinstance(v,(int,np.integer))else f'{v:.6f}'for v in row)+'},\n')
            f.write('};\n')
        f.write('struct Site {int x,y,block,code,source,n,corner,corners,face,indices;};\n')
        table('Site sites',sites)
        f.write('struct Point {double x,y;}; struct Vertex {double x,y;int post;};\n')
        table('Point campus',gateCorners)
        table('Point original',old);table('Vertex outline',vertices)
        f.write('inline constexpr int indices[]={'+','.join(map(str,faces))+'};\n')
        f.write('struct Frame {double x,y,w,left,d1,d2,right,divider,inside,outer;};\n')
        table('Frame frames',sections)
        f.write('struct Branch {double x,y,inside,outer;};\n')
        table('Branch forkLane',extra)
    print(counts,len(sections),'portal frames')
if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    for k in ['root','cache','hd','manifest','walk','official','output']:ap.add_argument('--'+k,type=Path,required=True)
    build(**vars(ap.parse_args()))
