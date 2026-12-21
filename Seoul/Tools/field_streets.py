"""Fit public pavement and sign inventories to the corrected streamed road geometry.
Input folders: official downloads, a local survey cache, and the optional 2021 line archive.
Private keys and sign images are not inputs.
"""
from field_base import *
from collections import Counter, defaultdict
import re,sys

class RoadMap:
    def __init__(self,cache):
        changes={(r['tile'],r['index']):r['new'] for r in read(ref/'Survey/Roads.json')}
        widths=[];flags=[];names=[];lanes=[];limits=[];points=[];self.index=[]
        self.atlas=cache/'atlas-cache/roads.jsonl'
        for row in self.atlas.open():
            tile,item,way,w,n,limit,flag,kind,name,p=json.loads(row)
            if (tile,item) in changes:w,n,limit=changes[tile,item]
            if flag&3 or w<3.15 or n<1 or len(p)<2:continue
            widths.append(w);flags.append(flag);names.append(name);lanes.append(n);limits.append(limit);points.append(p)
            self.index.append((*map(int,tile.split('_')),item))
        self.name=np.asarray(names,dtype=object)
        self.width=np.array(widths);self.lanes=np.array(lanes);self.limit=np.array(limits)
        self.one=(np.array(flags)&8)>0
        pts=np.concatenate(points)
        ids=np.repeat(np.arange(len(points)),[len(p) for p in points])
        start=np.flatnonzero(ids[1:]==ids[:-1])
        start=start[np.linalg.norm(pts[start+1]-pts[start],axis=1)>.08]
        self.ids=ids[start];self.a=pts[start];self.b=pts[start+1]
        self.axis=normalized(self.b-self.a);self.right=self.axis[:,::-1]*[-1.,1.]
        self.len=np.linalg.norm(self.b-self.a,axis=1)
        self.tree=g.STRtree(g.linestrings(np.stack((self.a,self.b),axis=1)))
        self.tile=defaultdict(lambda:[[],[],[]])
        print('Surface network',len(widths),len(self.ids),flush=True)
    def candidates(self,p,radius=15.):
        i,j=self.tree.query(g.points(p),predicate='dwithin',distance=radius)
        delta=p[i]-self.a[j]
        x=(delta*self.axis[j]).sum(axis=1)
        y=(delta*self.right[j]).sum(axis=1)
        spill=np.maximum(0.,np.maximum(-x,x-self.len[j]))
        return i,j,self.ids[j],x,y,spill
    def key(self,segment):
        x,y,item=self.index[self.ids[segment]]
        return (x,y),item
    def append(self,segment,slot,data):
        key,idx=self.key(segment);self.tile[key][slot].append(struct.pack('<i',idx)+data)

def marks(src,road):
    archive=src/'OA-15535-13.zip'
    with zipfile.ZipFile(archive) as z,zipfile.ZipFile(io.BytesIO(z.read('A054_P.zip'))) as nest:
        r=shape_reader(nest,'A054_P')
        data=[]
        for index,rec in enumerate(r.iterShapeRecords()):
            a=rec.record;label=(a.CTT or '').strip()
            if (a.STAT_CDE,a.EVE_CDE,a.VIEW_CDE)!=('001','001','002'):continue
            if not rec.shape.points or a.LENX not in (3,5) or a.DRN is None or not 0<=a.DRN<=360:continue
            if not label or len(label)>8 or len(text_codes(label))<=1:continue
            if label.isdigit() and label not in {'20','30','40','50','60','70','80','90','100','110'}:continue
            if label in ('진입금지','~','기점','종점') or '시간' in label:continue
            data.append((index,rec.shape.points[0],label,a.DRN,a.LENX))
    return fitMarks(archive,road,data)

def fitMarks(archive,road,data):
    p=project([v[1] for v in data])
    town=district(p)
    labels=np.array([v[2] for v in data],dtype=object)
    number=np.array([int(v[2]) if v[2].isdigit() else 0 for v in data])
    # DRN is the mathematical angle from grid east. Project game Y points south.
    angle=np.radians([v[3] for v in data]);axis=np.column_stack((np.cos(angle),-np.sin(angle)))
    i,j,k,x,y,spill=road.candidates(p)
    dot=(axis[i]*road.axis[j]).sum(axis=1)
    half=road.width[k]*.5;pitch=2*half/road.lanes[k]
    edge=half-np.abs(y)
    limit=road.limit[k]
    stem=np.abs((y+half)/pitch-np.floor((y+half)/pitch)-.5)*pitch
    # Boulevard's yellow line is half a lane left of the road axis on odd-lane streets.
    divider=-.5*(road.lanes[k]%2)*pitch
    wrong=(~road.one[k])&(road.lanes[k]>=2)&((y-divider)*dot<-.08)
    numerical=number[i]>0
    ok=(town[i]>=0)&(spill<1.35)&(edge>.84)&(np.abs(dot)>.963)&(~wrong)&(~road.one[k]|(dot>0.))
    ok&=(~numerical|((limit==number[i])|((limit==0)&(number[i]<=50))))
    ok&=(~(labels[i]=='일방통행')|road.one[k])
    ok&=(stem<1.03)|(road.lanes[k]<=1)
    score=spill*2+(1.-np.abs(dot))*44+stem*.8+np.abs(y)*.08+np.where((limit>0)&numerical,0,.7)
    valid=np.flatnonzero(ok)
    chosen=valid[pick(i[valid],j[valid],score[valid])]
    # Reject crowded labels, never slide a selected observation to another address.
    buckets=defaultdict(list);sample=[];dist=[];typ=Counter();sid=[]
    for ix in chosen[np.argsort(score[chosen])]:
        n=i[ix];v=p[n];heading=axis[n];index,_,label,deg,length=data[n]
        key=tuple(np.floor(v/6).astype(int))
        h=min(float(length),4.65 if number[n] else 4.15)
        w=min(2.28,2*edge[ix]-.35,pitch[ix]*.84) if number[n] else min(2.68,.83*pitch[ix],2*edge[ix]-.26,1.12*len(label))
        # Keep all four corners in one lane. Preserve the surveyed position and bearing.
        skew=np.sqrt(max(0.,1.-dot[ix]**2))
        w=min(w,pitch[ix]-2*stem[ix]-h*skew-.28,2*edge[ix]-h*skew-.46)
        if w<max(.79,.425*len(label)) or (number[n] and w<1.44):continue
        hit=False
        for bx in range(key[0]-1,key[0]+2):
            for by in range(key[1]-1,key[1]+2):
                for at,ww,hh,u in buckets.get((bx,by),()):
                    delta=v-at
                    if abs(delta@heading)<(h+hh)*.47 and abs(delta@[-heading[1],heading[0]])<(w+ww)*.48:hit=True;break
            if hit:break
        if hit:continue
        buckets[key].append((v,w,h,heading))
        road.append(j[ix],0,struct.pack('<i6fi',index,*v,*heading,w,h,int(number[n]))+text_codes(label))
        typ[label]+=1;dist.append(town[n]);sid.append(index)
        sample.append([index,int(town[n]),label,*v.round(2),*heading.round(4),round(w,2),h])
    print('Inscribed pavement',len(sample),typ.most_common(10),counts(dist),flush=True)
    return dict(total=177175,valid=len(data),matched=len(sample),by_district=counts(dist),
                labels=dict(typ),source=sha(archive),records=sample)

def signs(src,road):
    raw=src/'OA-15017-4.csv'
    obs=list(csv.DictReader(raw.open(encoding='cp949',errors='replace')))
    good=[]
    for index,row in enumerate(obs):
        name=re.search(r'\[([^]]+)\]',row['표지일련번호'])
        if not name or not row['경도'] or not row['위도']:continue
        if '방향' not in row['표지종별']:continue
        label=name[1].strip()
        if len(label)>15 or len(text_codes(label))<=1:continue
        try:good.append((index,label,float(row['경도']),float(row['위도'])))
        except ValueError:continue
    points=earth([v[2:] for v in good]);gu=district(points)
    label=np.array([v[1] for v in good],dtype=object)
    i,j,k,x,y,spill=road.candidates(points,22.)
    half=road.width[k]*.5
    # Reject a mismatched name even if a different road is physically nearer.
    curb=np.abs(y)-half
    ok=(label[i]==road.name[k])&(gu[i]>=0)&(spill<3.)&(curb>=-.25)&(curb<5.2)&(half>=2.7)
    ok&=(~road.one[k])|(y>0.)
    valid=np.flatnonzero(ok)
    score=np.abs(curb-1.)+spill*2.+(road.width[k]<8)
    chosen=valid[pick(i[valid],j[valid],score[valid])]
    kept=[];bins=defaultdict(list);seen=set()
    for ix in chosen[np.argsort(score[chosen])]:
        n=i[ix];index,name,_,_=good[n];point=points[n];ident=obs[index]['표지일련번호']
        if ident in seen:continue
        d=road.axis[j[ix]]*(1. if y[ix]>0 else -1.)
        key=np.floor(point/40).astype(int)
        if any(np.linalg.norm(point-at)<32 and q@d>.48 for a in range(-1,2) for b in range(-1,2)
               for q,at in bins.get((key[0]+a,key[1]+b),())):continue
        bins[tuple(key)].append((d,point));seen.add(ident)
        kind=obs[index]['표지종별']
        road.append(j[ix],1,struct.pack('<i6fi',index,*point,*d,half[ix],float(curb[ix]),int('도로명' in kind))+text_codes(name))
        kept.append([index,int(gu[n]),name,*point.round(2),*d.round(5),kind])
    dcounts=counts([r[1] for r in kept])
    print('Road panels',len(kept),dcounts,flush=True)
    return dict(total=len(obs),source=sha(raw),by_district=dcounts,matched=len(kept),records=kept)


# The 24-hour list comes from Seoul Notice 2025-499, pp. 23–25. For an NPC
# reservation the line must also be classified as median both in 2021 and 2023.
# Exclude mixed and one-way corridors when direction is not explicit in the geometry.
allDay=set('도봉로 동소문로 왕산로 송파대로 강남대로 신반포로 동작대로 과천대로 시흥대로 여의대방로 한강대로 노량진로 경인로 마포대로 양화로 신촌로 충정로 공항로 수색로 성산로 통일로 새문안로 종로 헌릉로'.split())
blue=('청색실선','청색점선','청색복선실선','청색복선점선')
rules={
    1:('중앙선',('황색실선','황색점선','황색복선')),
    4:('일시정지선',('백색실선',)),
    5:('버스전용차선(가로)',blue),
    6:('차선',('백색실선','백색점선')),
    7:('가장자리구역선',('백색실선',)),
    8:('진로변경제한선',('백색실선',)),
    9:('주차금지',('황색점선',)),
    10:('주정차금지',('황색실선',)),
    17:('버스전용차선(중앙)',blue)
}
def observedLines(workbook,archive):
    starts=defaultdict(set);raw=0
    for _,seq,gu,kind,paint,rd,x,y in book(workbook,5):
        if not seq or x is None or y is None:continue
        raw+=1
        starts[kind,paint].add((x,y))
    found=Counter();lists=[]
    with zipfile.ZipFile(archive) as z:
        reader=shape_reader(z,'A058_L')
        for j,v in enumerate(reader.iterShapeRecords()):
            a=v.record
            if (a.STAT_CDE,a.VIEW_CDE,a.EVE_CDE)!=('001','002','001'):continue
            kind=int(a.A058_KND_C or 0);typ=int(a.A058_KND2_ or 0)
            if kind not in rules or not 1<=typ<=len(rules[kind][1]):continue
            if len(v.shape.parts)!=1 or len(v.shape.points)<2:continue
            key=(rules[kind][0],rules[kind][1][typ-1])
            if tuple(v.shape.points[0]) not in starts[key]:continue
            found[kind]+=1;lists.append((kind,typ,j,np.array(v.shape.points)))
    print('Inventory',raw,'starts match',found,flush=True)
    return raw,lists

def sublines(rows):
    kinds,types,ids,pts=zip(*rows)
    xy=project(np.vstack(pts));key=np.repeat(np.arange(len(rows)),list(map(len,pts)))
    i=np.flatnonzero((key[:-1]==key[1:])&(np.linalg.norm(np.diff(xy,axis=0),axis=1)>.12))
    n=np.ceil(np.linalg.norm(xy[i+1]-xy[i],axis=1)/3.8).astype(int)
    index=np.repeat(i,n)
    offsets=np.arange(len(index))-np.repeat(n.cumsum()-n,n)
    delta=(xy[index+1]-xy[index])/np.repeat(n,n)[:,None]
    a=xy[index]+delta*offsets[:,None];b=a+delta
    cumulative=np.r_[0.,np.cumsum(np.linalg.norm(delta,axis=1))]
    records=key[index]
    chain=cumulative[:-1]-np.repeat(cumulative[np.r_[0,np.flatnonzero(np.diff(records))+1]],np.unique(records,return_counts=True)[1])
    return (a,b,chain,*(np.asarray(x)[records] for x in (kinds,types,ids)))

def paintLines(raw,rows,road):
    seen=set();total=Counter();meters=Counter();districts_=Counter()
    busCount=Counter();candidates=[];nMeasured=0;goodCount=0
    for start in range(0,len(rows),1300):
        a,b,chain,kind,form,num=sublines(rows[start:start+1300])
        nMeasured+=len(a)
        tangent=normalized(b-a);halfLength=np.linalg.norm(b-a,axis=1)*.5;mid=(a+b)*.5
        i,j,k,x,y,spill=road.candidates(mid,17.)
        one=road.one[k];width=road.width[k];n=road.lanes[k]
        span=width*.5;pitch=width/n
        align=(road.axis[j]*tangent[i]).sum(axis=1)
        normal=(road.right[j]*tangent[i]).sum(axis=1)
        stripe=kind[i];bus=(stripe==5)|(stripe==17)
        stop= (stripe==4)
        edge=(stripe==7)|(stripe==9)|(stripe==10)
        centre=stripe==1
        internal=((stripe==6)|(stripe==8)|bus)
        # Match the survey to an actual lane boundary. The physical positions are never stretched.
        ordinal=np.rint((span+y)/pitch).astype(int)
        refBoundary=ordinal*pitch-span
        delta=np.abs(y-refBoundary)
        eligible=(spill<.56)&(np.abs(y)+np.abs(normal)*halfLength[i]<span-.13)
        eligible&=np.where(stop,np.abs(align)<.44,np.abs(align)>.951)
        eligible&=np.where(stop,True,((pitch>=2.35)&(pitch<=5.4))|edge)
        eligible&=(~edge)|(np.abs(np.abs(y)-(span-.57))<.51)
        eligible&=(~centre)|((~one)&(n>=2)&(ordinal==n//2)&(delta<.62))
        eligible&=(~internal)|((n>=2)&(ordinal>0)&(ordinal<n)&(one|(ordinal!=n//2))&(delta<np.where(bus,.95,.68)))
        eligible&=(~bus)|(width>=6.1)
        eligible&=(~stop)|(width>=4.8)
        eligible&=(~centre)|(np.abs(y)+.27<span)
        cost=spill*3.+np.where(stop,np.abs(align)*11+np.abs(y)*.1,(1-np.abs(align))*90.+np.where(edge,np.abs(np.abs(y)-(span-.57)),delta))
        pickable=np.flatnonzero(eligible)
        chosen=pickable[pick(i[pickable],j[pickable],cost[pickable])]
        gu=district(mid[i[chosen]])
        for pos,ix in enumerate(chosen):
            if gu[pos]<0:continue
            r=i[ix];code=int(kind[r]);style=int(form[r]);piece=k[ix]
            bdy=0 if stop[ix] else (8 if y[ix]>0 else 0) if edge[ix] else int(ordinal[ix])
            segment=int(j[ix]);identifier=int(num[r])
            claim=0.;name=road.name[piece]
            if code==17 and name in allDay and n[ix]>=3 and 2.7<pitch[ix]<4.4:
                # Mark only the innermost traffic lane on the median side of its blue boundary.
                if one[ix] and bdy==1:claim=-pitch[ix]*.5
                if not one[ix] and n[ix]%2==0 and abs(bdy-n[ix]//2)==1:claim=math.copysign(pitch[ix]*.5,-y[ix])
                if claim:
                    if align[ix]<0:claim=-claim
                    busCount[name]+=float(halfLength[r]*2)
            road.append(segment,2,struct.pack('<i6f4B',identifier,*a[r],*b[r],float(chain[r]),claim,code,style,bdy,0))
            if code in (1,4,5,6,17) and ((len(candidates)<160 and code==17) or np.linalg.norm(mid[r])<350.):
                candidates.append([identifier,code,style,name,*mid[r].round(2),*tangent[r].round(4),round(claim,2)])
            total[code]+=1;meters[code]+=float(halfLength[r]*2);districts_[int(gu[pos])]+=1
            seen.add(identifier);goodCount+=1
        if start%26000==0:print('Matched',goodCount,'at',start,'of',len(rows),flush=True)
    print('Verified line features',len(seen),goodCount,dict(total),flush=True)
    print('Median bus boundaries (km)',round(sum(busCount.values())/1000,2),len(busCount),flush=True)
    return dict(checked=raw,corroborated=len(rows),candidates=nMeasured,matched=len(seen),pieces=goodCount,by_type=total,
                length_m={k:round(v,1) for k,v in meters.items()},median_m={k:round(v,1) for k,v in busCount.items()},
                by_district=[districts_[i] for i in range(25)],examples=candidates)

def persist(road,src,archive,m,s,lines):
    files=[src/'OA-15537-11.xlsx',src/'OA-12871-5.pdf',archive,ref/'Survey/Roads.json',ref/'Metro/Shopfronts.json']
    assert min(m['by_district']) and min(s['by_district']) and min(lines['by_district'])
    header=bytearray(struct.pack('<Ii',0x53545232,len(road.tile)))
    directory=destination/'Streets'
    directory.mkdir(exist_ok=True)
    checksums={}
    for key,items in sorted(road.tile.items()):
        filename=directory/('%d_%d.bin'%key)
        raw=struct.pack('<4i',0x4d524b32,*[len(v) for v in items])+b''.join(b''.join(v) for v in items)
        filename.write_bytes(struct.pack('<I',len(raw))+zlib.compress(raw,7))
        checksums[filename.name]=sha(filename)
        header+=struct.pack('<ii',*key)
    print('Tile MB',round(sum((directory/f).stat().st_size for f in checksums)/1e6,2))
    save('Streets',header,dict(sources=digest(files),geometry=sha(road.atlas),tiles=checksums,
         pavement=m,panels=s,lines=lines,allDay=sorted(allDay)))

if __name__=='__main__':
    src,cache,archive=map(Path,sys.argv[1:])
    road=RoadMap(cache)
    m=marks(src,road);s=signs(src,road)
    lines=paintLines(*observedLines(src/'OA-15537-11.xlsx',archive),road)
    persist(road,src,archive,m,s,lines)

