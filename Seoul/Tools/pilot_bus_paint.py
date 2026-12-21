"""Seoul A054_P bus inscriptions with complete coverage on the game pavement.

Input positions and bearings never move. City paint requires a directional road
match, clearance from other stencils and (for recovered bus lane inscriptions)
a matching nearby blue boundary from the active stripe index. The previous
set is also tested against runtime clipped geometry. A label does not change
traffic permissions, and no source data are inferred between observations.

First run --probe, compile and use -BusMarkReview -nullrhi, then pass its
Saved/StreetWords.bin to --result. The checked receipt in Reference/Pilot can reproduce
the final result without a fresh test build. A final review is mandatory when
road meshes change.
"""
import argparse
from collections import Counter
import csv
import io
import json
from pathlib import Path
import re
import struct
import zipfile
import zlib

import numpy as np
import shapely as geo
from field_base import project, district, ref, db, root, read, sha, shape_reader, glyphs
from field_streets import RoadMap
from pilot_city_model import csvrows
from pilot_markings import boxes, written_surfaces

work=ref/'Pilot'
include=root/'Source/Seoul/Private/MetroBusWords.inl'
probe=work/'BusCoverage.csv'
paint=work/'BusPaint.csv'


def source(src, meta):
    archive=src/'OA-15535-13.zip'
    if sha(archive)!=meta['pavement']['source']:raise ValueError('Wrong A054_P release')
    rows=[]
    with zipfile.ZipFile(archive) as z,zipfile.ZipFile(io.BytesIO(z.read('A054_P.zip'))) as nest:
        r=shape_reader(nest,'A054_P')
        for index in range(len(r)):
            a=r.record(index)
            label=(a.CTT or '').strip()
            if '버스' not in label or len(label)>8 or any(c not in glyphs for c in label):continue
            if (a.STAT_CDE,a.EVE_CDE,a.VIEW_CDE)!=('001','001','002'):continue
            if a.LENX not in (3,5) or a.DRN is None or not 0<=a.DRN<=360:continue
            rec=r.shape(index)
            if not rec.points:continue
            rows.append((index,rec.points[0],label,a.DRN,a.LENX,a.MGRNU))
    assert len(rows)==1378
    return rows


def surfaces(meta,indices):
    before={}
    all_words={}
    blue=[]
    boundary=[]
    mask=(db/'PilotStripes.bin').read_bytes()
    assert mask[:4]==b'LIN1' and struct.unpack_from('<i',mask,4)[0]+8==len(mask)
    plate=struct.Struct('<ii6fiB')
    stripe=struct.Struct('<ii6f4B')
    for name,checksum in sorted(meta['tiles'].items()):
        path=db/'Field/Streets'/name
        assert sha(path)==checksum
        tx,ty=map(int,path.stem.split('_'))
        raw=zlib.decompress(path.read_bytes()[4:])
        magic,n,m,k=struct.unpack_from('<4i',raw)
        assert magic==0x4d524b32
        pos=16
        for idx in range(n+m):
            row=plate.unpack_from(raw,pos)
            if idx<n:
                assert row[1] not in all_words
                codes=struct.unpack_from(f'<{row[-1]}H',raw,pos+plate.size)
                all_words[row[1]]=(tx,ty,row[0],*row[2:9],codes)
            if idx<n and row[1] in indices:
                assert row[1] not in before
                before[row[1]]=(tx,ty,row[0],*row[2:8])
            pos+=plate.size+row[-1]*2
        assert k*stripe.size==len(raw)-pos
        data=np.frombuffer(raw,dtype=[('mesh','<i4'),('num','<i4'),('p','<f4',4),
                           ('extra','<f4',2),('type','u1'),('style','u1'),('align','u1'),('pad','u1')],offset=pos)
        good=np.frombuffer(mask,dtype='u1',offset=8)[data['num']]
        assert (good>0).all()
        q=data[good<=2]
        if len(q):
            boundary.append(q['p'])
            blue.append(q[np.isin(q['type'],(5,17))]['p'])
    assert set(before)=={r[0] for r in meta['pavement']['records'] if '버스' in r[2]}
    lines=np.concatenate(blue).astype(float).reshape(-1,2,2)
    return all_words,before,geo.STRtree(geo.linestrings(lines)),geo.STRtree(geo.linestrings(np.concatenate(boundary).reshape(-1,2,2)))


def conflicts():
    q=np.asarray([[float(r[k]) for k in ('east','south','dx','dy','length','width')]
                  for r in csvrows(ref/'Footways/CrossingDecisions.csv') if float(r['length'])>0])
    z=np.asarray([[float(r[k]) for k in ('east','south','ux','uy','half','width')]
                  for r in csvrows(ref/'Footways/ExtraCrossings.csv')])
    a=np.asarray([[float(r[k]) for k in ('x','y','ux','uy','length_m')]
                  for r in csvrows(work/'Markings.csv')])
    return geo.STRtree(np.concatenate((
        boxes(q[:,:2],q[:,2:4],q[:,4]*.5+.11,q[:,5]*.5+.13),
        boxes(z[:,:2],z[:,2:4],z[:,4]+.11,z[:,5]*.5+.13),
        boxes(a[:,:2],a[:,2:4],a[:,4]*.5+.11,.84))))


def matching_border(lineIndex,p,u):
    q=geo.Point(p)
    for j in lineIndex.query(q,predicate='dwithin',distance=6.):
        s,t=np.array(lineIndex.geometries[j].coords)
        delta=t-s
        if abs(delta@u)<np.linalg.norm(delta)*.982:continue
        normal=abs((s-p)@[-u[1],u[0]])
        if .985<normal<2.45:return True
    return False


def select(cache,src):
    meta=read(ref/'Field/Streets.json')
    rows=source(src,meta)
    p=project([r[1] for r in rows])
    angle=np.radians([r[3] for r in rows])
    u=np.column_stack([np.cos(angle),-np.sin(angle)])
    gu=district(p)
    all_words,old,blue,lines=surfaces(meta,{r[0] for r in rows})
    occupied=written_surfaces()
    other=conflicts()
    road=RoadMap(cache)
    if sha(road.atlas)!=meta['geometry']:raise ValueError('Wrong surface mesh edition')
    i,j,k,x,y,spill=road.candidates(p)
    half=road.width[k]*.5
    pitch=2*half/road.lanes[k]
    dot=(road.axis[j]*u[i]).sum(axis=1)
    shoulder=half-np.abs(y)
    divider=-.5*(road.lanes[k]%2)*pitch
    side=(y-divider)*np.sign(dot)
    one=road.one[k]
    lane=np.floor((y+half)/pitch)
    stem=np.abs((y+half)/pitch-lane-.5)*pitch
    score=spill*4+(1.-np.abs(dot))*92+stem+np.abs(y)*.036
    good=(gu[i]>=0)&(np.abs(dot)>.978)&(spill<.8)&(shoulder>.81)&(road.lanes[k]>=2)
    good&=(pitch>=2.56)&(pitch<=4.95)&(stem<1.)&np.where(one,dot>0.,side>.81)
    options=[[] for _ in rows]
    for n in np.flatnonzero(good):options[i[n]].append(n)
    selected={}
    summary={}
    accepted=[]
    for h,(idx,_,txt,degrees,length,number) in enumerate(rows):
        x0,y0=p[h]
        ux,uy=u[h]
        line=dict(source=idx,register=number,district=int(gu[h]),label=txt,east=round(x0,5),
                  south=round(y0,5),ux=round(ux,8),uy=round(uy,8),source_angle=degrees,
                  source_length=length,decision='unresolved lane',mesh='',width='',length='')
        summary[idx]=line
        if idx in old:
            tx,ty,item,xx,yy,ax,ay,w,l=old[idx]
            assert np.linalg.norm([xx-x0,yy-y0])<.003 and np.linalg.norm([ax-ux,ay-uy])<.0001
            line.update(decision='retained',mesh=f'{tx}_{ty}:{item}',width=round(w,5),length=round(l,5))
            selected[idx]=(tx,ty,item,xx,yy,ax,ay,w,l,txt,True)
            continue
        if not options[h]:continue
        if txt not in ('버스','버스전용','노선버스','중앙버스'):
            line['decision']='other use'
            continue
        if not matching_border(blue,p[h],u[h]):
            line['decision']='no matching blue boundary'
            continue
        line['decision']='lane clearance'
        for n in sorted(options[h],key=lambda c:(score[c],j[c])):
            skew=np.sqrt(max(0.,1.-dot[n]**2))
            cap=2*min(shoulder[n],shoulder[n] if one[n] else side[n])-.34
            l=min(4.15,float(length))
            # The same bounding quad as measuredPaint, including the glyph bleed.
            # The photographed blue boundary can corroborate an offset lane.
            w=min(2.58,pitch[n]*.825,len(txt)*1.17,cap-l*skew,pitch[n]-1.18*stem[n]-.20-l*skew)
            if w<max(1.1,.42*len(txt)):continue
            clear=False
            while w>=max(1.1,.42*len(txt)):
                box=boxes(p[h:h+1],u[h:h+1],l*.5+.046,w*.5+.108)[0]
                if any(len(t.query(box,predicate='intersects')) for t in (lines,occupied,other)) or any(
                    box.intersects(v) for v in accepted):
                    w-=.08
                    line['decision']='occupied pavement'
                else:
                    clear=True
                    break
            if not clear:continue
            (tx,ty),item=road.key(j[n])
            line.update(decision='recovered',mesh=f'{tx}_{ty}:{item}',width=round(w,5),length=l)
            selected[idx]=(tx,ty,item,x0,y0,ux,uy,w,l,txt,False)
            accepted.append(box)
            break
    print('Surface tests',Counter(r['decision'] for r in summary.values()))
    return selected,summary,all_words

def seams(cache,old):
    # The road writer splits a named street at both tile and way boundaries.
    # Accept a unique through movement on identical endpoints, compatible
    # road type, grade, direction and lane design. Never bridge a gap.
    from collections import defaultdict
    ends=defaultdict(list)
    geometry={}
    for row in (cache/'atlas-cache/roads.jsonl').open():
        key,item,way,width,lanes,speed,flags,category,name,p=json.loads(row)
        if flags&3 or len(p)<2:continue
        tx,ty=map(int,key.split('_'))
        ident=(tx,ty,item)
        geometry[ident]=(way,width,lanes,speed,flags,category,name,p)
        for side in (0,-1):
            ends[tuple(p[side])].append((ident,side))
    pairs={}
    for i,record in old.items():
        ident=record[:3]
        if ident not in geometry:continue
        way,width,lanes,speed,flags,category,name,p=geometry[ident]
        point=np.array(record[3:5])
        options=[]
        for side in (0,-1):
            joint=p[side]
            if np.linalg.norm(point-joint)>width*.55+4:continue
            primary=np.array(p[1 if not side else -2])-joint
            if np.linalg.norm(primary)<.08:continue
            if abs((point-joint)@primary)>np.linalg.norm(primary)*3.2:continue
            for dest,other in ends[tuple(joint)]:
                if dest==ident:continue
                a,w,n,s,f,c,t,pts=geometry[dest]
                if (w,n,s,f)!=(width,lanes,speed,flags):continue
                if a!=way and (not name or name!=t or category!=c):continue
                if other==side and (flags&8 or a==way):continue
                adjacent=np.array(pts[1 if not other else -2])-joint
                if np.linalg.norm(adjacent)<.08:continue
                if primary@adjacent>-.985*np.linalg.norm(primary)*np.linalg.norm(adjacent):continue
                options.append((dest,str(way) if a==way else f'{way} / {a}'))
        if len(options)==1:pairs[i]=options[0]
    print('Possible shared inscriptions',len(pairs))
    return pairs


def bind(cache,src):
    selected,summary,old=select(cache,src)
    # Mesh, position, direction, width, height, speed kind, glyph indices.
    for k,(tx,ty,item,x,y,ux,uy,w,h,text,before) in selected.items():
        if not before:
            old[k]=(tx,ty,item,x,y,ux,uy,w,h,0,tuple(glyphs.index(c) for c in text))
    return selected,summary,old,seams(cache,old)


def emit(actions,mode):
    text=['// Compiled by pilot_bus_paint.py. Register positions and angles unchanged.',
          'namespace BusStencil {',
          'struct Row {int tx,ty,mesh,id,action;double x,y,ax,ay,w,h;int kind,n,codes[8];};',
          'inline constexpr bool probe='+('true;' if mode else 'false;'),
          'inline constexpr Row rows[]={']
    for k,a,row in actions:
        x,y,mesh,*dims,kind,codes=row
        assert 1<=len(codes)<=8
        fields=[x,y,mesh,k,a,*[round(float(t),10) for t in dims],kind,len(codes)]
        text.append('{'+','.join(map(str,fields))+',{'+','.join(map(str,codes))+'}},')
    text+=['};','}']
    include.write_text('\n'.join(text)+'\n')


def write_probe(cache,src):
    selected,summary,records,pairs=bind(cache,src)
    actions=[(k,1,records[k]) for k,r in selected.items() if not r[-1]]
    for k,(destination,way) in pairs.items():
        actions.append((k,2,(*destination,*records[k][3:])))
    emit(sorted(actions),True)
    print(len(actions),'actions')
def coverage(capture):
    # Each UV triangle is converted to a polygon within its unit glyph.
    # Use a geometric union, not a sum: adjacent faces overlap at seams.
    raw=np.fromfile(capture,dtype=[('id','<i4'),('char','<i4'),('uv','<f4',(3,2))])
    assert len(raw)>30000 and np.isfinite(raw['uv']).all()
    assert raw['uv'].min()>-.001 and raw['uv'].max()<1.001
    key=np.where(raw['id']<0,-1-raw['id'],raw['id'])*10+raw['char']
    order=np.argsort(key)
    start=np.flatnonzero(np.r_[True,np.diff(key[order])!=0])
    unique=key[order[start]]
    groups=np.split(order,start[1:])
    from collections import defaultdict
    data=defaultdict(dict)
    poly=geo.polygons(raw['uv'].clip(0.,1.).astype(float))
    extra=raw['id']<0
    for k,idx in zip(unique,groups):
        a=geo.union_all(poly[idx[~extra[idx]]]).area
        b=geo.union_all(poly[idx]).area if np.any(extra[idx]) else a
        data[int(k//10)][int(k%10)]=(a,b)
    return data


def sizes(samples,k,rec):
    n=1 if rec[-2] else len(rec[-1])
    row=[samples.get(k,{}).get(i,(0.,0.)) for i in range(n)]
    return tuple(round(min(col),7) for col in zip(*row))


def evaluate(records,selected,capture):
    data=coverage(capture)
    assert set(data).issubset(records)
    rows=[]
    for k,r in sorted(records.items()):
        a,b=sizes(data,k,r)
        assert a<=b
        if k not in selected and a>=.999:continue
        rows.append([k,a,b])
    return rows


def run(cache,src,samples=None,final=None):
    selected,summary,records,pairs=bind(cache,src)
    if samples:
        rows=evaluate(records,selected,samples)
        with probe.open('w',newline='') as f:
            w=csv.writer(f)
            w.writerow(['source','single','joined'])
            w.writerows(rows)
    else:
        rows=[(int(r['source']),float(r['single']),float(r['joined'])) for r in csvrows(probe)]
    results={k:(a,b) for k,a,b in rows}
    assert set(selected).issubset(results)
    actions=[]
    report=[]
    bound=set()
    for k,(a,b) in results.items():
        entry=records[k]
        new=k in selected and not selected[k][-1]
        added=k in pairs and a<.999 and b>=.999
        if a<.999 and not added:
            outcome='withhold' if not new else 'reject'
            if not new:actions.append((k,-1,entry))
            if k in summary:summary[k]['decision']='incomplete '+('probe' if new else 'before')
        else:
            if new:actions.append((k,1,entry))
            if added:
                actions.append((k,2,(*pairs[k][0],*entry[3:])))
                bound.add(k)
            outcome='join' if added else 'new' if new else 'keep'
        if a<.999 or new:
            txt=''.join(glyphs[q] for q in entry[-1])
            dest,way=pairs.get(k,([],None))
            report.append([k,txt,outcome,a,b,*entry[:3],way,':'.join(map(str,dest)),
                           *[round(float(v),6) for v in entry[3:9]]])
    if final:
        check=coverage(final)
        withheld={k for k,a,e in actions if a<0}
        skipped={k for k,_,status,*_ in report if status=='reject'}
        assert set(check)==set(records)-withheld-skipped
        residual=[(k,sizes(check,k,records[k])) for k in check if sizes(check,k,records[k])[1]<.999]
        print('Final visible',len(check),'residual',len(residual),residual[:4])
        assert not residual
        assert all(sizes(check,k,records[k])[0]<.999 for k in bound)
        return
    with paint.open('w',encoding='utf-8-sig',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=list(next(iter(summary.values()))))
        writer.writeheader()
        writer.writerows(summary.values())
    with (work/'PaintContinuity.csv').open('w',encoding='utf-8-sig',newline='') as f:
        writer=csv.writer(f)
        writer.writerow(['source','label','action','previous','test','tx','ty','mesh','way','extra_mesh',
                         'east','south','ux','uy','width','length'])
        writer.writerows(report)
    emit(sorted(actions),False)
    print('Runtime',Counter(v['decision'] for v in summary.values()))
    print('Actions',Counter(v[2] for v in report))
    print('Bus joins',[k for k in sorted(bound) if k in selected])


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('official',type=Path)
    cli.add_argument('work',type=Path)
    stage=cli.add_mutually_exclusive_group()
    stage.add_argument('--probe',action='store_true')
    stage.add_argument('--result',type=Path)
    stage.add_argument('--verify',type=Path)
    opt=cli.parse_args()
    if opt.probe:write_probe(opt.work,opt.official)
    else:run(opt.work,opt.official,opt.result,opt.verify)

