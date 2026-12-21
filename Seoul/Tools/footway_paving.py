"""Ground coverage for observed paths and registered sidewalk sections.
The workbook contains street descriptions, not GIS polygons. Never place
walkers from it. Intersect the conservative street widths with mapped links.
"""
import csv
import json
from collections import defaultdict
from pathlib import Path

import numpy as np
import openpyxl
import shapely as g

from field_base import district, regions, sha
from footway_roads import right, size, unit
from footway_source import OUTPUT, SHARED, SIDEWALK, OSM_PATH, CITY, TAG, read_index


DISTRICTS='도봉 동대문 동작 은평 강북 강동 강남 강서 금천 구로 관악 광진 종로 중 중랑 마포 노원 서초 서대문 성북 성동 송파 양천 영등포 용산'.split()
assert len(DISTRICTS)==len(regions) and regions[DISTRICTS.index('종로')]['name']=='Jongno-gu'


def inventory(source):
    wb=openpyxl.load_workbook(source,read_only=True,data_only=True)
    sheet=wb.worksheets[1]
    it=iter(sheet.values)
    assert tuple(next(it)[2:8])==('관리기관','노선명','방향','구간(위치)','연장(m)','폭(m)')
    rows={}
    index=defaultdict(list)
    for row in it:
        if not isinstance(row[0],int) or not row[3]:
            continue
        n,_,owner,street,direction,location,length,width,area,material,drain,year,section=row[:13]
        owner=str(owner).strip()
        gu=owner[:-1]
        if gu not in DISTRICTS or not owner.endswith('구'):
            continue
        d=DISTRICTS.index(gu)
        try:
            w=float(width)
        except (ValueError,TypeError):
            w=0
        record=dict(id=n,street=street.strip(),district=d,width=w,material=str(material).strip(),
                    direction=str(direction).replace(' ',''),location=str(location).strip(),cross_section=str(section).strip())
        rows[n]=record
        index[d,record['street']].append(record)
    wb.close()
    catalog={}
    for key,group in index.items():
        # Direction names are not coordinates. For an unresolved block use
        # only the lower bound common to both directions of the same street.
        if len({v['direction'] for v in group})<2:
            continue
        width=min(v['width'] for v in group)
        if not 1.<=width<=12. or any('보도' not in v['cross_section'] for v in group):
            continue
        finishes={v['material'] for v in group}
        surface='granite' if finishes=={'화강판석'} else 'block' if all('블록' in m for m in finishes) else 'mixed'
        catalog[key]=(min(5.,width),surface,[v['id'] for v in group])
    return rows,catalog


def sajik(rows,cache):
    # Hyoja-ro entrance separates the ornamental section east of the junction
    # from the granite westbound frontage. The eastbound survey gives a 4 m
    # granite cross-section in both adjacent ranges. Retain the mapped road
    # opening, and let building geometry clip the outside of the paving.
    entries=[rows[i] for i in [2612,2614,2621,2622]]
    assert all(v['street']=='사직로' for v in entries)
    assert [v['width'] for v in entries]==[4.,5.,4.,4.]
    assert '효자로입구' in rows[2614]['location'] and rows[2614]['material']=='화강판석'
    assert all(rows[i]['material']=='화강판석' for i in [2621,2622])
    data=np.load(cache/'sajik.npy')
    west,east=json.loads((OUTPUT/'Sajik.json').read_text())['arms'][-2:]
    granite=[];ornament=[]
    for i,j in zip(data[:-1],data[1:]):
        x=(i[0]+j[0])*.5
        if x<west['x'] or x>east['x']:
            for north,row in [(True,2614 if x<west['x'] else 2612),(False,2622)]:
                col=1 if north else 3
                delta=rows[row]['width']*(-1. if north else 1.)
                p=i[[0,col]].astype(float);q=j[[0,col]].astype(float)
                a=p+[0.,delta];b=q+[0.,delta]
                patch=g.Polygon([p,q,b,a]).buffer(.1)
                (ornament if row==2612 else granite).append(patch)
    return granite,ornament,entries


def groups(source,space,cache):
    rows,catalog=inventory(source)
    streets=space.roads
    paths,attrs=read_index(cache/'current.npz')
    grant=attrs['source']!=SHARED
    near=space.street.query(paths,predicate='dwithin',distance=6.)[0]
    keep=np.zeros(len(paths),bool)
    keep[near]=True
    # Preserve separately mapped sidewalks, even if a tree or a short block
    # made the walkable part too short to host ambient foot traffic.
    sidewalk=space.osm[space.o['source']==SIDEWALK]
    mapped=np.r_[g.buffer(paths[grant&keep],1.18,quad_segs=2),
                 g.buffer(sidewalk,1.17,quad_segs=2),space.area.geometries]
    shared=g.buffer(paths[~grant&keep],1.68,quad_segs=2)
    seg=streets.ids
    centres=(streets.a+streets.b)*.5
    keys=np.flatnonzero(~streets.blocked[seg].astype(bool)&(streets.name[seg]!='')&(streets.width[seg]>=4.5))
    towns=district(centres[keys])
    w=np.zeros(len(seg));finished=np.zeros(len(seg),'i1')
    used={}
    for i,d in zip(keys,towns):
        key=int(d),str(streets.name[seg[i]])
        if key not in catalog:
            continue
        w[i],surface,ids=used[key]=catalog[key]
        finished[i]=1 if surface=='granite' else 2 if surface=='block' else 3
    bands=[];materials=[]
    for sign,side in [(-1,streets.left),(1,streets.right)]:
        # Without an explicit inside tag, never copy an outside sidewalk
        # to the left side of a one-way carriageway.
        selected=(w>0.)&(side[seg]>=0)
        if sign<0:
            selected &= (~streets.one[seg]|(side[seg]>0))
        k=np.flatnonzero(selected)
        normal=right(streets.axis[k])*sign
        inset=normal*(streets.half[seg[k],None]-.12)
        outer=inset+normal*(.12+w[k,None])
        a=streets.a[k];b=streets.b[k]
        bands.extend(g.polygons(np.stack((a+inset,b+inset,b+outer,a+outer,a+inset),axis=1)))
        materials.extend(finished[k])
    mats=np.asarray(materials)
    granite,ornament,explicit=sajik(rows,cache)
    with (OUTPUT/'SidewalkWidths.csv').open('w',encoding='utf8') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow(['district','street','corroboration_width_m','finish_group','inventory_ids'])
        for (d,street),(width,surface,rids) in sorted(used.items()):
            out.writerow([regions[d]['name'],street,width,surface,' '.join(map(str,rids))])
    meta=dict(file=source.name,sha256=sha(source),district_inventory_rows=len(rows),matched_streets=len(used),
              districts=len(set(d for d,s in used)),sajik=explicit)
    (OUTPUT/'Inventory.json').write_text(json.dumps(meta,indent=2,ensure_ascii=False)+'\n')
    print('Street inventory',meta['matched_streets'],meta['districts'],'mapped paths',len(mapped),flush=True)
    return [g.STRtree(v) for v in (mapped,shared,np.array(bands)[mats==1],np.array(bands)[mats!=1],
                                     granite,ornament,np.r_[space.area.geometries,g.buffer(paths[grant&keep],1.18,quad_segs=2)])]
