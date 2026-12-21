"""Read Seoul T-GIS direction arrows and reference U-turn markings.

Coordinates are in the same east/south frame as the road graph. Direction code
meanings are from the accompanying A055_P dictionary. Only shown, undamaged,
above-ground records are candidates. The permissions of a whole intersection
cannot be inferred from a single painted arrow.
"""
from __future__ import annotations
from collections import Counter, defaultdict
import argparse
import csv
import io
import json
import math
from pathlib import Path
import struct
import zipfile

import numpy as np
import shapefile
import shapely as g

from field_base import project, book, shape_reader
from pilot_records import sha
from pilot_client import DATA

# Bit 1 straight, 2 left, 4 right, 8 U-turn. Keep prohibitions separate.
ALLOW={5:2,6:4,7:1,8:3,9:5,10:8,11:10,13:6,14:7,15:9}
DENY={1:4,2:1,3:6,4:8,12:2,16:9,17:5,18:3,24:10}


def arrows(source:Path, register=None):
    if register is not None:
        from pilot_register import inventory
        current,repeat,_=inventory(register,('상태 (공통)','표출구분 (공통)','방향표시관리번호',
            '방향코드','고가 (공통)','각도','길이','이력ID'))
    with zipfile.ZipFile(source) as z:
        def entry(ext):
            keys=[p for p in z.namelist() if Path(p).name.lower() in {'a055_p.'+ext,'a055_p.'+ext+'.'+ext}]
            if len(keys)!=1:
                raise ValueError('Ambiguous archive member '+ext)
            return io.BytesIO(z.read(keys[0]))
        if b'KGD2002_Central_Belt_2010' not in entry('prj').getvalue():
            raise ValueError('Unrecognized projection')
        reader=shapefile.Reader(dbf=entry('dbf'),shp=entry('shp'),shx=entry('shx'),encoding='cp949')
        raw=[]
        codes=Counter()
        for v in reader.iterShapeRecords():
            r=v.record
            status=(r.STAT_CDE,r.VIEW_CDE,r.EVE_CDE)
            if status!=('001','002','001'):
                codes['other_status']+=1
                continue
            kind=int(r.A055_KND_C or 0)
            if kind not in ALLOW and kind not in DENY:
                codes[f'other_code_{kind}']+=1
                continue
            if not r.MGRNU or r.DRN is None or not 0<=r.DRN<=360 or len(v.shape.points)!=1:
                codes['incomplete']+=1
                continue
            if register is not None:
                row=current.get(r.MGRNU)
                if not row or r.MGRNU in repeat:
                    codes['missing_or_ambiguous_in_update']+=1
                    continue
                if (row[0]!=r.A055_KND_C or row[1]!=r.EVE_CDE or row[4]!=str(r.HISID) or
                        not row[2] or (float(row[2])-r.DRN)%360!=0 or
                        float(row[3] or 0.)!=(r.LENX or 0.)):
                    codes['changed_in_update']+=1
                    continue
            raw.append((r.MGRNU,kind,r.DRN,r.LENX or 0.,*v.shape.points[0]))
            codes[f'code_{kind:02}']+=1
        data=np.array(raw,dtype=[('id','U20'),('kind','i4'),('angle','f8'),('length','f8'),('x','f8'),('y','f8')])
        p=project(np.column_stack((data['x'],data['y'])))
        data['x'],data['y']=p.T
        if len(data)+sum(v for k,v in codes.items() if not k.startswith('code_'))!=len(reader):
            raise ValueError('Unaccounted direction markings')
        return data,dict(codes)


def returns(source):
    # Use the July inventory to identify the historical features. Never
    # promote a nearby yellow dash on a different road to a turning window.
    combined={}
    for _,seq,gu,kind,paint,rd,x,y in book(source/'OA-15537-11.xlsx',5):
        if not seq or x is None or y is None or kind!='유턴구역선':
            continue
        combined[x,y]=(seq,gu,paint)
    codes=Counter()
    matches=[]
    with zipfile.ZipFile(source/'OA-15537-9.zip') as z:
        reader=shape_reader(z,'A058_L')
        for j,v in enumerate(reader.iterShapeRecords()):
            r=v.record
            if (r.STAT_CDE,r.VIEW_CDE,r.EVE_CDE)!=('001','002','001'):
                continue
            pts=v.shape.points
            if len(pts)<2 or len(v.shape.parts)!=1 or tuple(pts[0]) not in combined:
                continue
            seq,gu,label=combined[tuple(pts[0])]
            codes[(int(r.A058_KND_C or 0),int(r.A058_KND2_ or 0),label)]+=1
            matches.append((j,seq,gu,label,r.A058_KND_C,r.A058_KND2_,np.asarray(pts)))
    return combined,codes,matches

def placements(cache,a):
    """Return one candidate per eligible street and explicitly reject uncertainty."""
    from pilot_rules import graph, METRO, EXCLUDED, REVERSE, UNCERTAIN, HAZARD
    n,e=graph(cache)
    props=np.fromfile(METRO/'PilotRules.bin','u1',offset=20,count=len(e))
    x=n['p'][e['a']]
    y=n['p'][e['b']]
    length=np.linalg.norm(y-x,axis=1)
    one=e['flags']&8!=0
    lanes=e['lanes']
    spacing=e['width'].astype(float)/np.maximum(1,lanes)
    good=((e['flags']&(2|32|64|128))==0)&(props&(EXCLUDED|REVERSE|UNCERTAIN|HAZARD)==0)
    good&=(one|(lanes%2==0))&(lanes>=1)&(lanes<=10)&(spacing>=2.58)&(spacing<5.4)&(length>5.4)
    # Avoid strip levels and bus-only corridors. Parallel traffic has its
    # own directional match even when the asphalt shares a single OSM way.
    j=np.flatnonzero(good)
    tree=g.STRtree(g.linestrings(np.stack([x[j],y[j]],axis=1)))
    p=np.column_stack((a['x'],a['y']))
    direction=np.stack([np.cos(np.radians(a['angle'])),-np.sin(np.radians(a['angle']))],axis=1)
    log=Counter()
    counts=np.zeros(len(p),dtype='i4')
    ii,jj=tree.query(g.points(p),predicate='dwithin',distance=17.5)
    keep=[]
    # Work in blocks so a dense road network does not require hundreds of
    # megabytes of transient copies for scalar projections.
    for first in range(0,len(ii),160000):
        i=ii[first:first+160000]
        k=j[jj[first:first+160000]]
        d=p[i]-x[k]
        u=(y[k]-x[k])/length[k,None]
        v=u[:,::-1]*[-1,1]
        def dot(a,b):
            return np.sum(a*b,axis=1)
        along=dot(d,u)
        side=dot(d,v)
        cos=dot(direction[i],u)
        # The permitted half of a two-way strip is on the right.
        lane=np.floor((side+e['width'][k]*.5)/spacing[k]).astype(int)
        cross=(lane+.5-lanes[k]*.5)*spacing[k]
        delta=cross-side
        accept=(cos>=math.cos(math.radians(13)))&(along>=2.78)&(along<=length[k]-2.78)
        accept&=(lane>=np.where(one[k],0,lanes[k]//2))&(lane<lanes[k])&(abs(delta)<=1.18)
        mask=np.flatnonzero(accept)
        if len(mask):
            ia,ka=i[mask],k[mask]
            np.add.at(counts,ia,1)
            centre=p[ia]+delta[mask,None]*v[mask]
            number=lane[mask]+1-np.where(one[ka],0,lanes[ka]//2)
            keep.append(np.column_stack([ia,ka,number,centre,u[mask],delta[mask],np.degrees(np.arccos(np.clip(cos[mask],-1,1))),along[mask]]))
    if not keep:
        raise ValueError('No matching road markings')
    k=np.vstack(keep)
    log['no_lane_fit']=int((counts==0).sum())
    log['multiple_road_fits']=int((counts>1).sum())
    k=k[counts[k[:,0].astype(int)]==1]
    # Different letters in the same place are a conflict. Identical duplicate
    # observations of one marking are folded into a single representation.
    stable=k[:,0].astype(int)
    unique,count=np.unique(a['id'],return_counts=True)
    err=np.isin(a['id'][stable],unique[count>1])
    log['non_unique_id']=int(err.sum())
    k=k[~err]
    return k,log,n,e


def tile_bindings(atlas,marks,n,e,cache):
    # Bind to the very same road strip, never to a global XY projection
    # that could accidentally put a mark on a bridge or across a median.
    required=defaultdict(list)
    for r in marks:
        j=int(r[1]);required[int(e[j]['way'])].append(j)
    bound={}
    def pack(p):
        return tuple(map(round,p))
    pending=defaultdict(lambda:defaultdict(list))
    binding=n['p'].copy()
    widths=json.loads((DATA/'Restriping.json').read_bytes())
    if 'uicheon' in widths:
        from pilot_uicheon_records import check
        for change in check(DATA,widths,DATA.parents[1]/'Content/Metro')['updates']:
            k=change['node']
            if np.linalg.norm(binding[k]-change['after'])>.001:
                raise ValueError('Stale Uicheon-ro graph')
            binding[k]=change['before']
    curves=DATA/'Curves.json'
    # The curve is a second overlay on one of the ordinary fits.
    # Reverse the two in game load order before finding tile IDs.
    from pilot_curve_records import verified as check_curve
    check_curve(DATA)
    for item in json.loads(curves.read_bytes())['updates']:
        if np.linalg.norm(binding[item['node']]-item['after'])>.001:
            raise ValueError('Stale curve graph')
        binding[item['node']]=item['before']
    if (DATA/'StreetAlignment.json').is_file():
        # Bind to the original road's tile index. The loaded mesh and the
        # arrow position both use the registered coordinates at runtime.
        info=json.loads((DATA/'StreetAlignment.json').read_bytes())
        if sha(DATA.parents[1]/'Content/Metro/PilotAlignment.bin')!=info['sha256']:
            raise ValueError('Registration and mesh overlay differ')
        for site in info['updates']:
            idx=site['node']
            if np.linalg.norm(binding[idx]-site['after'])>.001:
                raise ValueError(f'Wrong graph at registered vertex {idx}')
            binding[idx]=site['before']
    for key,ids in required.items():
        for j in set(ids):
            a,b=pack(binding[e[j]['a']]),pack(binding[e[j]['b']])
            pending[key][a,b].append(j)
    for s in atlas.open():
        tile,num,key,_,_,_,flags,_,_,points=json.loads(s)
        if key not in pending or flags&3:
            continue
        block=pending[key]
        row=(*map(int,tile.split('_')),int(num))
        for a,b in zip(points,points[1:]):
            for start,finish in ((a,b),(b,a)):
                for j in block.get((pack(start),pack(finish)),()):
                    if math.dist(start,n['p'][e[j]['a']])>.021 or math.dist(finish,n['p'][e[j]['b']])>.021:
                        continue
                    if j in bound and row!=bound[j]:bound[j]=None
                    else:bound[j]=row
    return bound


def boxes(p,u,x,y):
    v=u[:,::-1]*[-1.,1.]
    return g.polygons(np.stack([p+u*(a*np.asarray(x))[...,None]+v*(b*np.asarray(y))[...,None]
                                for a,b in [(-1.,-1.),(1.,-1.),(1.,1.),(-1.,1.)]],axis=1))


def written_surfaces():
    """Reserve the existing words, speeds, stop lines and zebra crossings."""
    import zlib
    from pilot_rules import METRO, OUTPUT
    labels,stop=[],[]
    meta=json.loads((OUTPUT.parent/'Field/Streets.json').read_bytes())
    plate=struct.Struct('<ii6fiB')
    stripe=struct.Struct('<ii6f4B')
    for file,expected in sorted(meta['tiles'].items()):
        path=METRO/'Field/Streets'/file
        if sha(path)!=expected:
            raise ValueError('Changed paint '+str(path))
        b=zlib.decompress(path.read_bytes()[4:])
        magic,n,signs,k=struct.unpack_from('<4i',b)
        if magic!=0x4d524b32:
            raise ValueError('Unrecognised street paint')
        pos=16
        for j in range(n+signs):
            row=plate.unpack_from(b,pos)
            if j<n:
                labels.append(row[2:8])
            pos+=plate.size+2*row[-1]
        if len(b)-pos!=k*stripe.size:
            raise ValueError('Mismatched street paint')
        for row in stripe.iter_unpack(memoryview(b)[pos:]):
            if row[8]==4:
                stop.append(row[2:6])
    marks=np.array(labels)
    walks=json.loads((OUTPUT.parent/'Atlas/Crosswalks.json').read_bytes())['rows']
    lines=np.array([[*r[5],*r[6],r[7],r[8]] for r in walks])
    return g.STRtree(np.concatenate([boxes(marks[:,:2],marks[:,2:4],marks[:,5]/2+.17,marks[:,4]/2+.10),
                        boxes(lines[:,:2],lines[:,2:4],lines[:,4]/2+.08,lines[:,5]/2+.08),
                        g.linestrings(np.asarray(stop).reshape(-1,2,2))]))


def separate(m,ids,a,log):
    # At most one inventory record occupies a point on the pavement.
    # Reject both conflicting directions. Coalesce duplicate observations.
    def filter_by(bad,name):
        nonlocal m,ids
        log[name]+=int(bad.sum())
        m,ids=m[~bad],ids[~bad]
    filter_by(ids[:,2]<0,'no_unique_mesh')
    symbol=boxes(m[:,3:5],m[:,5:7],2.58,.84)
    busy,_=written_surfaces().query(symbol,predicate='intersects')
    filter_by(np.isin(np.arange(len(m)),busy),'existing_road_mark')
    s=m[:,0].astype(int)
    # Respect a prohibition occupying an overlapping footprint even if a
    # second, unlike mark for that lane also survived the pose checks.
    footprint=boxes(m[:,3:5],m[:,5:7],2.56,.81)
    i,j=g.STRtree(footprint).query(footprint,predicate='intersects')
    mask=i<j;i,j=i[mask],j[mask]
    same=(a['kind'][s[i]]==a['kind'][s[j]])&(m[i,1]==m[j,1])
    prefer=(np.abs(m[i,7])+.08*m[i,8])<=(np.abs(m[j,7])+.08*m[j,8])
    drop=np.concatenate([i[~same],j[~same],np.where(prefer,j,i)[same]])
    log['opposed_or_conflicting_pairs']=int((~same).sum())
    filter_by(np.isin(np.arange(len(m)),drop),'overlapping_records')
    check=boxes(m[:,3:5],m[:,5:7],2.56,.81)
    if g.STRtree(check).query(check,predicate='intersects').shape[1]!=len(m):
        raise ValueError('Mutual overlap')
    return m,ids


def colour_marks(m,ids,a):
    # The data have a length of zero on many records. The nominal 5 m
    # pattern uses the proportions of Annex 6 figures 510–514 and 537–539.
    kind=a['kind'][m[:,0].astype(int)]
    masks=[ALLOW.get(int(k),-DENY.get(int(k),0)) for k in kind]
    return kind,np.asarray(masks,dtype=int)


def save_marks(m,ids,a,log,e,atlas,source,raw,cache,out=None,register=None):
    from pilot_rules import METRO, OUTPUT
    kind,masks=colour_marks(m,ids,a)
    src=m[:,0].astype(int)
    order=np.lexsort((src,m[:,1],ids[:,2],ids[:,1],ids[:,0]))
    result=bytearray(struct.pack('<II',0x31574f52,len(m)))
    record=struct.Struct('<5i5f')
    table=out or OUTPUT
    table.mkdir(parents=True,exist_ok=True)
    target=table/'Markings.csv'
    counts=Counter()
    # The ID is in the CSV. The compact runtime stores a stable row
    # number for every symbol and identifies its owning road and tile.
    with target.open('w',encoding='utf-8-sig',newline='') as f:
        writer=csv.writer(f,lineterminator='\n')
        writer.writerow('row id code edge way lane tile_x tile_y road_mesh signed_mask length_m source_length_m source_x source_y source_angle x y ux uy shift_m angle_error_deg'.split())
        for row,h in enumerate(order):
            j=int(m[h,1]);i=src[h]
            _,_,number,x,y,ux,uy,shift,angle,_=m[h]
            length=float(a['length'][i])
            span=length if 4.0<=length<=5.0 else 5.
            q=ids[h]
            counts[int(kind[h])]+=1
            writer.writerow([row,a['id'][i],kind[h],j,int(e[j]['way']),int(number),*q,masks[h],span,length,
                             round(a['x'][i],3),round(a['y'][i],3),a['angle'][i],
                             round(x,3),round(y,3),round(ux,7),round(uy,7),round(abs(shift),3),round(angle,3)])
            result.extend(record.pack(*q,row,masks[h],x,y,ux,uy,span))
    pack=(out or METRO)/'PilotArrows.bin'
    pack.write_bytes(result)
    if len(m)+sum(v for k,v in log.items() if k!='opposed_or_conflicting_pairs')!=len(a):
        raise ValueError('Incomplete marking inventory')
    stats=dict(source='Seoul OA-15536/15 · A055_P · 2026-09-10',url='https://data.seoul.go.kr/dataList/OA-15536/S/1/datasetView.do',
               plan='Korean markings, Road Traffic Act rules Annex 6, drawings 510–514 and 537–539. Shape and wear are modelled.',
               orientation='DRN counterclockwise from east in the source. Axis follows the matched road. Directions refer to the lane, not blanket legal turn restrictions.',
               archive=sha(source),atlas=sha(atlas),graph=sha(cache/'graph.bin'),inventory=sum(raw.values()),read_categories=raw,
               candidates=len(a),exclusions=dict(log),retained=len(m),prohibitions=int((masks<0).sum()),classes=dict(sorted(counts.items())),
               edges=len(set(map(int,m[:,1]))),tiles=len(set(map(tuple,ids[:,:2]))),
               length_defaulted=int(((a['length'][src]<4)|(a['length'][src]>5)).sum()),
               lateral_m_p50_p95_max=np.round(np.percentile(abs(m[:,7]),[50,95,100]),4).tolist(),
               angular_deg_p50_p95_max=np.round(np.percentile(m[:,8],[50,95,100]),4).tolist(),
               files={f.name:sha(f) for f in [target,pack]})
    if register is not None:
        stats['source']+=' · current OA-15536 status, history, grade, direction and length'
        stats['register']=sha(register)
    (table/'Markings.json').write_text(json.dumps(stats,ensure_ascii=False,indent=2)+'\n')
    print('Direction paint',stats['retained'],stats['prohibitions'],'prohibitions',stats['tiles'],'tiles',stats['lateral_m_p50_p95_max'])


def paint(cache,atlas,archive,out=None,register=None):
    a,codes=arrows(archive,register)
    m,log,n,e=placements(cache,a)
    t=tile_bindings(atlas,m,n,e,cache)
    ids=np.array([t.get(int(row[1])) or [-50,-50,-1] for row in m])
    m,ids=separate(m,ids,a,log)
    save_marks(m,ids,a,log,e,atlas,archive,codes,cache,out,register)



def screen(table,receipt,out=None):
    """Release only glyphs fully covered by the correct streamed street.

    The headless geometry pass marks each ID once if summed stencil area is
    within 3% of the design. This also excludes heavily overdrawn face seams.
    """
    import zlib
    from pilot_rules import METRO,OUTPUT
    meta=json.loads((table/'Markings.json').read_bytes())
    pack=table/'PilotArrows.bin'
    index=table/'Markings.csv'
    if sha(pack)!=meta['files'][pack.name] or sha(index)!=meta['files'][index.name] or 'screen' in meta:
        raise ValueError('Requires the original unscreened edition')
    raw=pack.read_bytes()
    marker,total=struct.unpack_from('<2I',raw)
    flags=receipt.read_bytes()
    width=40
    if marker!=0x31574f52 or total!=meta['retained'] or len(flags)!=total or \
        len(raw)!=8+total*width or not set(flags)<={0,1} or not any(flags):
        raise ValueError('Invalid coverage receipt')
    blob=bytearray(struct.pack('<II',marker,sum(flags)))
    target=(out or OUTPUT)/index.name
    release=(out or METRO)/pack.name
    if target.resolve()==index.resolve() or release.resolve()==pack.resolve():
        raise ValueError('Candidate and release folders must differ')
    target.parent.mkdir(exist_ok=True,parents=True)
    source=target.parent/'StencilChecks.z'
    source.write_bytes(zlib.compress(flags,9))
    attr=Counter()
    edges=set()
    tiles=set()
    denials=defaults=0
    lateral,angle=[],[]
    with index.open(encoding='utf-8-sig') as src,target.open('w',encoding='utf-8-sig',newline='') as dst:
        rows=csv.DictReader(src)
        writer=csv.DictWriter(dst,fieldnames=rows.fieldnames,lineterminator='\n')
        writer.writeheader()
        j=0
        for i,(row,ok) in enumerate(zip(rows,flags,strict=True)):
            offset=8+i*width
            if i!=int(row['row']) or i!=struct.unpack_from('<I',raw,offset+12)[0]:
                raise ValueError('Invalid marking order')
            if not ok:continue
            row['row']=j
            writer.writerow(row)
            blob.extend(raw[offset:offset+12]+struct.pack('<i',j)+raw[offset+16:offset+width])
            attr[int(row['code'])]+=1
            edges.add(row['edge']);tiles.add((row['tile_x'],row['tile_y']))
            denials+=int(row['signed_mask'])<0
            defaults+=float(row['source_length_m'])!=float(row['length_m'])
            lateral.append(float(row['shift_m']));angle.append(float(row['angle_error_deg']))
            j+=1
    release.write_bytes(blob)
    meta['screen']=dict(checked=total,pass_fraction=.97,maximum_overdraw=1.03,
                        unscreened_sha256=meta['files'][pack.name],coverage_sha256=sha(receipt))
    meta['exclusions']['clipping_or_excess_overlap']=total-j
    meta.update(retained=j,prohibitions=denials,edges=len(edges),tiles=len(tiles),classes=dict(sorted(attr.items())),
                length_defaulted=defaults,lateral_m_p50_p95_max=np.round(np.percentile(lateral,[50,95,100]),3).tolist(),
                angular_deg_p50_p95_max=np.round(np.percentile(angle,[50,95,100]),3).tolist(),
                files={f.name:sha(f) for f in [target,release,source]})
    (target.parent/'Markings.json').write_text(json.dumps(meta,ensure_ascii=False,indent=2)+'\n')
    print('Retained',j,'prohibitions',denials,'edges',len(edges),'tiles',len(tiles))


# Directional and entry controls from the sign register. DRN_CDE is
# retained as supplied. Many entries have no value or 0/180 and cannot
# establish which carriageway a sign faces. Keep them as point evidence.
SIGN_NAMES = {
    '211': 'no entry', '212': 'no straight ahead', '213': 'no right turn',
    '214': 'no left turn', '216': 'no U-turn', '305': 'straight',
    '306': 'right', '307': 'left', '308': 'straight or right',
    '309': 'straight or left', '309-2': 'left or U-turn',
    '310': 'left or right', '311': 'U-turn',
}


def signs(source: Path, out: Path):
    """Keep original sign points, never infer a ban from a nearby pole."""
    table, counts = [], Counter()
    with zipfile.ZipFile(source) as z:
        if b'KGD2002_Central_Belt_2010' not in z.read('A064_P.prj'):
            raise ValueError('Unrecognized sign projection')
        reader = shape_reader(z, 'A064_P')
        total = len(reader)
        for item in reader.iterShapeRecords():
            record = item.record
            if record.STAT_CDE != '001' or record.VIEW_CDE != '002':
                counts['status_or_visibility'] += 1
                continue
            code = record.MRK_NUM
            if code not in SIGN_NAMES:
                counts['other_kinds'] += 1
                continue
            if not record.MGRNU or len(item.shape.points) != 1:
                counts['missing_position_or_id'] += 1
                continue
            table.append((record.MGRNU, code, record.DRN_CDE or '', *item.shape.points[0]))
    if total != len(table)+sum(counts.values()) or not table:
        raise ValueError('Sign register count changed')
    if len({row[0] for row in table}) != len(table):
        raise ValueError('Non-unique sign identifiers')
    table.sort()
    xy = project(np.array([r[-2:] for r in table]))
    if not np.isfinite(xy).all() or np.abs(xy).max()>50000:
        raise ValueError('Off-map sign coordinates')
    out.mkdir(exist_ok=True,parents=True)
    target = out/'Signs.csv'
    with target.open('w',encoding='utf-8-sig',newline='') as f:
        writer = csv.writer(f,lineterminator='\n')
        writer.writerow(['id','code','meaning','direction_raw','east','south'])
        for (key,code,angle,*_), (x,y) in zip(table,xy,strict=True):
            writer.writerow([key,code,SIGN_NAMES[code],angle,round(float(x),3),round(float(y),3)])
    direction = [r[2] for r in table]
    report = dict(source='Seoul OA-15540/14 · A064_P · 2026-02-13',
                  url='https://data.seoul.go.kr/dataList/OA-15540/S/1/datasetView.do',
                  source_sha256=sha(source), sha256=sha(target), inventory=total,
                  retained=len(table), classifications=dict(Counter(r[1] for r in table)),
                  excluded=dict(counts), missing_direction=direction.count(''),
                  axial_or_default=sum(k in ('0','180') for k in direction),
                  scope='Visible records, STAT 001 and VIEW 002. Point proximity only. Direction and affected lanes are unconfirmed. No automated restrictions or mesh placement based on proximity.')
    (out/'Signs.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
    print('Signs',len(table),'of',total,'missing direction',report['missing_direction'])


def current_signs(register: Path, out: Path):
    """Use current projected coordinates from the safety-sign export (OA-15540).

    The first sign key is the current facility ID. MRK_NUM is the sign
    index. The adjacent field called sign code is a broader category.
    """
    from pilot_register import inventory
    items,duplicates,inventory_counts=inventory(register,(
        '상태 (공통)','표출구분 (공통)','표지관리번호','표지인덱스','각도 (공통)',
        'X좌표','Y좌표','이력ID'))
    rejected=Counter()
    selected=[]
    for k,r in sorted(items.items()):
        code,direction,sx,sy,version=r
        if code not in SIGN_NAMES:
            rejected['unrelated']+=1
            continue
        if k in duplicates:
            rejected['ambiguous']+=1
            continue
        try:
            x,y=float(sx),float(sy)
        except ValueError:
            rejected['missing_point']+=1
            continue
        if not (170000<=x<=230000 and 525000<=y<=580000):
            rejected['unverified_point']+=1
            continue
        selected.append((k,code,direction,version,x,y))
    if not selected or len(selected)+sum(rejected.values())!=len(items):
        raise ValueError('Unaccounted sign record')
    xy=project(np.array([r[4:]for r in selected]))
    if not np.isfinite(xy).all() or np.abs(xy).max()>50000:
        raise ValueError('Unconfirmed point projection')
    out.mkdir(exist_ok=True,parents=True)
    file=out/'Signs.csv'
    with file.open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.writer(f,lineterminator='\n')
        w.writerow(['id','code','meaning','direction_raw','east','south','history'])
        for (key,code,direction,version,*_),point in zip(selected,xy,strict=True):
            w.writerow([key,code,SIGN_NAMES[code],direction,*point.round(3),version])
    summary=dict(source='Seoul OA-15540 safety sign register · facility coordinates',
                 url='https://data.seoul.go.kr/dataList/OA-15540/S/1/datasetView.do',
                 source_sha256=sha(register),sha256=sha(file),inventory=inventory_counts['rows'],
                 point_selection=inventory_counts,retained=len(selected),excluded=dict(rejected),
                 classifications=dict(Counter(r[1] for r in selected)),
                 missing_direction=sum(not r[2] for r in selected),
                 axial_or_default=sum(r[2] in ('0','180')for r in selected),
                 scope='Displayed records with a control index and a KGD2002 Easting/Northing. A nearby sign does not uniquely identify the affected road, traffic direction or lanes.')
    (out/'Signs.json').write_text(json.dumps(summary,ensure_ascii=False,indent=2)+'\n')
    print('Signs',len(selected),'of',summary['inventory'],rejected)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='task',required=True)
    generate = commands.add_parser('paint',help='Build candidate glyphs for an isolated survey copy')
    generate.add_argument('cache',type=Path)
    generate.add_argument('atlas',type=Path,help='Atlas roads.jsonl')
    generate.add_argument('archive',type=Path,help='A055_P archive')
    generate.add_argument('out',type=Path)
    generate.add_argument('--register',type=Path,help='OA-15536 sheet export for the chosen edition')
    approve = commands.add_parser('screen',help='Filter candidates against the geometry coverage receipt')
    approve.add_argument('candidates',type=Path)
    approve.add_argument('receipt',type=Path,help='Painted.bin from Unreal -PilotSpace')
    approve.add_argument('--out',type=Path,help='Default stages the release in the project')
    sign = commands.add_parser('signs',help='Extract registered sign positions for inspection')
    sign.add_argument('archive',type=Path)
    sign.add_argument('--out',type=Path,default=DATA)
    current=commands.add_parser('current-signs',help='Use the full Seoul safety sign CSV with its updated X and Y coordinates')
    current.add_argument('register',type=Path)
    current.add_argument('--out',type=Path,default=DATA)
    arg = parser.parse_args()
    if arg.task=='paint':
        paint(arg.cache,arg.atlas,arg.archive,arg.out,arg.register)
    elif arg.task=='screen':
        screen(arg.candidates,arg.receipt,arg.out)
    elif arg.task=='current-signs':
        current_signs(arg.register,arg.out)
    else:
        signs(arg.archive,arg.out)


if __name__=='__main__':
    main()
