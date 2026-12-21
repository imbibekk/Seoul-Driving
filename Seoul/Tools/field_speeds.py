"""Use TOPIS service link IDs directly. Exclude ambiguous, underground and stacked matches."""
from field_base import *
from collections import defaultdict
import sys

def hourly(src):
    obs={}; provenance={}; header={}
    for m in range(12):
        leaf=read(src/f'speed{m+1}.json')
        provenance[f'speed{m+1}.xlsx']=leaf['sha']
        for key,(info,sums,num) in leaf['rows'].items():
            if key in header and (header[key][0]!=info[0] or abs(header[key][2]-info[2])>max(6,.02*info[2])): continue
            header[key]=info
            if key not in obs:obs[key]=np.zeros((2,12,48))
            obs[key][:,m,:]=np.asarray([sums,num]).reshape(2,48)
    return header,obs,provenance

def service(src,sv_file,header):
    vertices=defaultdict(list);parts=defaultdict(list)
    for k,n,x,y in book(src/'OA-15060-3.xlsx'):
        if k and str(k) in header: vertices[str(k)].append((n,x,y))
    for k,n,c in book(src/'OA-15061-4.xlsx'):
        if k and n and c and str(k) in vertices: parts[str(k)].append((int(n),str(c)))
    keys=sorted(set(vertices)&set(parts))
    pts=project([v[1:] for key in keys for v in sorted(vertices[key])],5181)
    lines=g.linestrings(pts,indices=np.repeat(np.arange(len(keys)),[len(vertices[k]) for k in keys]))
    # Several national segments have multiple survey parts. Keep every one of them.
    sv=defaultdict(list)
    wanted={c for k in keys for n,c in parts[k]}
    for row in sv_file.open():
        _,(c,lanes,name,limit,kind,use,date),wkb=json.loads(row)
        if c in wanted and lanes and kind=='000' and use=='0' and limit>=20:
            sv[c].append((name,g.from_wkb(wkb)))
    keep=[];surface=[];ids=[];proof=[]
    for k,line in zip(keys,lines):
        name,gu,length=header[k]
        if not name or not length or not .90<line.length/length<1.10: continue
        matched=[];geom=[]
        for n,c in sorted(parts[k]):
            for nm,seg in sv[c]:
                if name!=nm or seg.length<6: continue
                test=np.linspace(.12,.88,5)*seg.length
                mid=g.line_interpolate_point(seg,test)
                d=g.line_locate_point(line,mid)
                near=g.distance(mid,line)<22.
                if near.sum()<2 or np.ptp(test[near])<2:continue
                # Direction must agree with the standard links. Never reverse an ambiguous trace.
                if np.ptp(d[near])<.75*np.ptp(test[near]) or np.min(np.diff(d[near]))<0:continue
                matched.append(c);geom.append(seg)
        if not matched:continue
        ids.append(k);keep.append(line);surface.append(g.MultiLineString(geom))
        proof.append(list(dict.fromkeys(matched)))
    return ids,np.array(keep),np.array(surface),proof

def attach(header,ids,lines,surface,atlas):
    ns,ls,_=roads();a,b,u,length=vectors(ns,ls);xy=loc(ns)
    names={};roadset={header[k][0] for k in ids}
    for row in atlas.open():
        _,_,way,_,_,_,_,kind,name,coords=json.loads(row)
        if name in roadset and kind not in ('service','living_street','footway','cycleway'):
            names[way]=name
    eligible=np.flatnonzero(((ls['f3']&3)==0)&(ls['f1']>=4.5)&np.isin(ls['f5'],np.array(list(names),dtype=np.uint64)))
    labels=np.array([header[k][0] for k in ids],dtype=object)
    edge_name=np.array([names[ls['f5'][i]] for i in eligible],dtype=object)
    mid=(xy[a[eligible]]+xy[b[eligible]])*.5
    i,j=g.STRtree(lines).query(g.points(mid),predicate='dwithin',distance=18.)
    ok=(labels[j]==edge_name[i])
    edges=eligible[i[ok]];j=j[ok]
    midpoint=g.points(mid[i[ok]])
    correct=g.distance(surface[j],midpoint)<19.
    edges=edges[correct];j=j[correct];midpoint=midpoint[correct]
    roads_xy=lines[j];center=g.line_locate_point(roads_xy,midpoint)
    sample=lambda d:g.get_coordinates(g.line_interpolate_point(roads_xy,np.maximum(0,center+d)))
    along=normalized(sample(5)-sample(-5))
    alignment=(along*u[edges]).sum(axis=1)
    error=g.distance(midpoint,roads_xy)
    span=(length[edges]*.32)[:,None]*u[edges]
    p=g.get_coordinates(midpoint)
    side=np.maximum(g.distance(g.points(p+span),roads_xy),g.distance(g.points(p-span),roads_xy))
    threshold=np.minimum(17.,ls['f1'][edges]*.48+7.5)
    ok=(side<threshold)&(error<threshold)&(alignment>.92388)
    edges=edges[ok];j=j[ok];error=error[ok];alignment=alignment[ok]
    cost=error+(1.-alignment)*55.+.4*side[ok]
    chosen=pick(edges,j,cost)
    alt=np.full(len(ls),np.inf)
    remaining=np.ones(len(edges),bool);remaining[chosen]=False
    np.minimum.at(alt,edges[remaining],cost[remaining])
    chosen=chosen[cost[chosen]+2.0<alt[edges[chosen]]]
    e=edges[chosen]
    gu=district((xy[a[e]]+xy[b[e]])*.5)
    chosen=chosen[gu>=0];gu=gu[gu>=0]
    e=edges[chosen]
    print('Measured road edges',len(e),len(set(j[chosen])),counts(gu),flush=True)
    assert min(counts(gu))>0
    return e,j[chosen],gu,error[chosen],alignment[chosen],length[e]

def speeds(src,cache):
    sv_file=cache/'sv-cache/roads.jsonl';atlas=cache/'atlas-cache/roads.jsonl'
    headers,data,xls=hourly(cache/'pulse-data/traffic')
    ids,r,s,proof=service(src,sv_file,headers)
    print(len(ids),'verified service geometries',flush=True)
    e,j,gu,dist,align,metres_=attach(headers,ids,r,s,atlas)
    chosen,pr=np.unique(j,return_inverse=True)
    payload=bytearray(struct.pack('<III',0x53504431,len(chosen),len(e)))
    catalog=[];coverage=0
    for index in chosen:
        k=ids[index];sums,obs=data[k]
        # Missing monthly values stay missing. The game can use a coarser local model.
        series=np.where(obs>0,np.clip(np.rint(2*sums/np.maximum(1,obs)),1,254),0).astype('u1')
        coverage+=np.count_nonzero(series)
        payload+=struct.pack('<q',int(k))+series.tobytes()
        catalog.append([k,*headers[k],proof[index],int(obs.sum()),int(np.count_nonzero(series))])
    payload+=np.column_stack((e,pr)).astype('<i4').tobytes()
    info=dict(sources=digest([src/'OA-15060-3.xlsx',src/'OA-15061-4.xlsx',sv_file,db/'lanes.bin',db/'Survey/Corrections.bin']),
        atlas=sha(atlas),traffic=xls,verified=len(ids),counts=counts(gu),metres=round(float(metres_.sum()),1),
        error_m=np.quantile(dist,[.5,.95,1]).round(3).tolist(),min_cosine=round(float(align.min()),6),
        series='month,weekday/weekend,hour in KST, units 0.5 km/h, 0 means unavailable',
        fields='service_id name district length_m standard_links observations valid_slots'.split(),
        profiles=catalog,edges=len(e),valid=int(coverage))
    save('Speeds',payload,info)
    print('directed km',round(info['metres']/1000,1),'errors',info['error_m'],'coverage',round(coverage/len(chosen)/576,4))
if __name__=='__main__':speeds(Path(sys.argv[1]),Path(sys.argv[2]))
