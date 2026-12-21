"""Build C-ITS junction matches and AOIs used by offline and live play. See Field.md."""
import sys
from field_base import *

from field_lanes import sector, approaches, same_leg, CODES

def signals(src):
    reference,files=approaches(src)
    nodes,links,lights=roads()
    start,end,heading,length=vectors(nodes,links)
    center=loc(lights)
    coord=loc(nodes)
    sv=audit/'Crossroads.csv'
    rows=list(csv.DictReader(sv.open(encoding='utf-8-sig')))
    xy=earth([[float(r['MAP_CTPT_INT_LOT']),float(r['MAP_CTPT_INT_LAT'])] for r in rows])
    town=district(xy)
    targets=[[] for _ in lights]
    mask=(nodes['f4'][end]>=0)&(nodes['f4'][start]!=nodes['f4'][end])&(links['f1']>=5.4)&((links['f3']&3)==0)
    for i in np.flatnonzero(mask):
        targets[nodes['f4'][end[i]]].append(int(i))
    eligible=np.asarray([i for i,t in enumerate(targets) if len(t)>=2],dtype=int)
    tree=g.STRtree(g.points(center[eligible]))
    candidates=[]
    for j,r in enumerate(rows):
        if town[j]<0: continue
        p=xy[j];idx=eligible[tree.query(g.Point(p),predicate='dwithin',distance=26.)]
        if not len(idx):continue
        dist=np.linalg.norm(center[idx]-p,axis=1)
        order=np.argsort(dist);first=order[0];group=int(idx[first])
        if dist[first]>20 or (len(idx)>1 and dist[order[1]]<dist[first]+5):continue
        edges=targets[group]
        lane=reference[int(r['ITST_ID'])]
        mask=0;inbound=[]
        radians=float(lights['f2'][group])
        axes=np.array([[math.cos(radians),math.sin(radians)],[-math.sin(radians),math.cos(radians)]])
        # Each pair of opposing through movements shares one simulated phase.
        # Compare an axis modulo 180°, so a turn indication can never drive through traffic.
        for i in edges:
            direction=heading[i]
            a=np.abs(axes@direction)
            phase=int(a[0]<.7071)
            if a[phase]<.946 or np.linalg.norm(coord[end[i]]-p)>53.:continue
            cardinal=sector(-direction)%4
            mask|=1<<phase
            inbound.append((i,phase,cardinal))
        if not mask or len(inbound)<2:continue
        phases=[]
        for phase in [0,1]:
            axis=axes[phase]
            k=sector(axis)%4
            # Exclude an oblique or split approach from live control.
            valid=any(q[1]==phase for q in inbound)
            for i in edges:
                u=heading[i]
                if int(abs(axes[0]@u)<.7071)!=phase:continue
                if abs(axis@u)<.946 or sector(-u)%4!=k or not same_leg(lane,u) or np.linalg.norm(coord[end[i]]-p)>53.:
                    valid=False
            phases.append(k if valid else -1)
        candidates.append((round(float(dist[first]),3),group,int(r['ITST_ID']),j,phases,inbound))
    chosen={};blocked=set()
    for distance,group,identifier,j,axes,inbound in sorted(candidates):
        if group in chosen:
            if distance<chosen[group][4]+4:blocked.add(group)
            continue
        chosen[group]=[group,identifier,rows[j]['ITST_NM'],int(town[j]),distance,axes,xy[j].round(3).tolist(),inbound]
    sites=[chosen[group] for group in sorted(chosen) if group not in blocked]
    assert len(set(r[1] for r in sites))==len(sites)
    assert min(counts([r[3] for r in sites]))>0
    payload=bytearray(struct.pack('<II',0x53494731,len(sites)))
    for group,id_,name,gu,dist,axes,p,edges in sites:
        payload+=struct.pack('<iii2f2i',group,id_,gu,*p,*axes)
    save('Junctions',payload,dict(sources=digest([sv,*files,db/'lanes.bin',db/'Survey/Corrections.bin']),total=len(rows),
        counts=counts([r[3] for r in sites]),eligible=counts([r[3] for r in sites if max(r[5])>=0]),
        codes=CODES,through={row[1]:dict(reference[row[1]]) for row in sites},fields='group itstId name gu offset_m phaseAxes position approaches'.split(),sites=sites))
    print('Matched',len(sites),'junctions with',sum(min(row[5])>=0 for row in sites),'dual axes')
    print('Validated axes',sum(sum(k>=0 for k in r[5]) for r in sites),'at',sum(max(r[5])>=0 for r in sites),'sites')
    print([(r[1],r[2],r[5]) for r in sites if r[1] in (20386,3633,1813,3763,2978)])

def places(src):
    file1=src/'OA-21285-23.xlsx';file2=src/'OA-21285-24.zip'
    places={id_:(name,latin) for cat,n,id_,name,latin,*_ in book(file1) if id_}
    with zipfile.ZipFile(file2) as z:
        stem=next(n[:-4] for n in z.namelist() if n.endswith('.shp'))
        shapes=shapefile.Reader(**{ex:io.BytesIO(z.read(stem+'.'+ex)) for ex in ('shp','shx','dbf')})
        result=[]
        ns,ls,_=roads();aa,bb,head,sizes=vectors(ns,ls)
        anchor=loc(ns)
        mask=(ls['f3']&3==0)&(ls['f1']<=12.)&(sizes>=9.)
        base=(anchor[aa[mask]]+anchor[bb[mask]])*.5
        tangent=head[mask];side=np.column_stack((-tangent[:,1],tangent[:,0]))*(ls['f1'][mask]*.5+1.12)[:,None]
        options=np.vstack((base+side,base-side))
        towns=district(options)
        seeds=g.STRtree(g.points(options))
        access={}
        for item in shapes.iterShapeRecords():
            key=item.record.AREA_CD
            name,latin=places[key]
            assert item.record.AREA_NM==name and key.startswith('POI')
            region=g.transform(g.shape(item.shape.__geo_interface__) if hasattr(g,'shape') else g.from_geojson(json.dumps(item.shape.__geo_interface__)),earth)
            if not region.is_valid:region=region.buffer(0)
            center=region.representative_point()
            parts=[list(ring.coords)[:-1] for poly in g.get_parts(region) for ring in g.get_rings(poly)]
            idx=seeds.query(region,predicate='contains')
            idx=idx[towns[idx]>=0]
            selected=[]
            for j in idx[np.argsort(np.linalg.norm(options[idx]-[center.x,center.y],axis=1))]:
                q=options[j].round(2)
                if selected and np.linalg.norm(np.array(selected)-q,axis=1).min()<21:continue
                selected.append(q.tolist())
                if len(selected)==18:break
            if not selected and district([[center.x,center.y]])[0]>=0:selected=[[center.x,center.y]]
            access[int(key[3:])]=selected
            result.append((int(key[3:]),name,latin,round(region.area,2),[round(center.x,2),round(center.y,2)],parts))
    assert len(result)==len(places)==121
    result.sort(key=lambda row:row[3]) # Prefer the most specific area at overlapping stops.
    payload=bytearray(struct.pack('<II',0x41524531,len(result)))
    for num,name,latin,area,p,parts in result:
        name_en=latin.encode('utf-8')
        payload+=struct.pack('<I2fII',num,*p,len(parts),len(name_en))+name_en
        ko=text_codes(name.replace('(',' ').replace(')',' ').strip())
        assert len(ko)>1
        payload+=ko+struct.pack('<I',len(access[num]))+np.array(access[num],dtype='<f4').tobytes()
        for part in parts:
            payload+=struct.pack('<I',len(part))+np.array(part,dtype='<f4').tobytes()
    save('Places',payload,dict(sources=digest([file1,file2]),fields='id name en square_m center rings'.split(),
        access=access,zones=[[n,s,e,a,p,[np.array(r).round(2).tolist() for r in polys]] for n,s,e,a,p,polys in result]))
    print('Areas with no city access',[(n,s) for n,s,*_ in result if not access[n]])
    print(len(result),'places',sum(len(r) for *_,parts in result for r in parts),'vertices')

if __name__=='__main__':
    signals(Path(sys.argv[1]))
    places(Path(sys.argv[1]))

