"""Crosswalk the old A058_L shapes to the public Seoul facility register.

Keep historical source files unmodified. Active, displayed, surface markings
must match by ID, history, type, style, level and district. The CSV has no
line geometry. A changed length is usable only if it fits the measured
polyline. A physical line does not confer permission for a particular turn.
"""
from __future__ import annotations
from collections import Counter
from pathlib import Path
import argparse
import csv
import json
import math
import struct
import zipfile
import zlib

import numpy as np
from pilot_records import sha, load
from pilot_client import DATA

BASE='https://data.seoul.go.kr/dataList/{}/S/1/datasetView.do'
LINE='OA-15537'
MAGIC=0x314e494c
STATES=('unused','consistent','length_check','revision','absent','ambiguous','category','length_conflict')


def inventory(file, labels):
    """Active and displayed rows only. Keep duplicate identifiers ambiguous."""
    records={}
    repeat=set()
    tally=Counter()
    with file.open(encoding='cp949',newline='',errors='replace') as f:
        source=csv.reader(f)
        header=next(source)
        if not set(labels)<=set(header):
            raise ValueError('Unexpected public column layout in '+file.name)
        # The duplicate ID headings on OA-15536 and OA-15540 refer to the
        # current facility key first and its obsolete short key later.
        get=[header.index(k) for k in labels]
        for row in source:
            if len(row)!=len(header):
                raise ValueError(f'Incomplete CSV at row {source.line_num}')
            # Some free text in the sign notes cannot be decoded as CP949.
            # Refuse to infer any of the fields used to match a sign.
            if any('\ufffd' in row[k] for k in get):
                raise ValueError(f'Invalid selected data at {source.line_num}')
            tally['rows']+=1
            status,display,key,*fields=(row[k].strip() for k in get)
            if (status,display)!=('001','002') or not key:
                tally['other']+=1
                continue
            tally['displayed']+=1
            if key in records:
                repeat.add(key)
            records[key]=fields
    tally['ambiguous_ids']=len(repeat)
    if not records:
        raise ValueError('Empty inventory '+file.name)
    return records,repeat,dict(tally)


def geometry_lengths(cache,folder):
    from pilot_stripes import FILES, extract
    if not cache.exists():
        extract(folder,cache)
    pack=np.load(cache)
    if pack['stamps'].tolist()!=[sha(folder/key) for key in FILES]:
        raise ValueError('Shape and table edition changed')
    xy=pack['xy']
    n=pack['sizes']
    lengths=np.linalg.norm(np.diff(xy,axis=0,append=[[0,0]]),axis=1)
    lengths[np.cumsum(n)-1]=0
    return dict(zip(map(int,pack['lines'][:,2]),np.add.reduceat(lengths,np.r_[0,n.cumsum()[:-1]]),strict=True))


def line_register(geo, table, cache):
    from field_base import shape_reader
    lengths=geometry_lengths(cache,geo)
    cur,dup,stats=inventory(table,('상태 (공통)','표출구분 (공통)','차선관리번호',
        '차선코드대분류','차선코드중분류','고가 (공통)','이력ID','길이','구코드 (공통)'))
    records={}
    with zipfile.ZipFile(geo/'OA-15537-9.zip') as z:
        rd=shape_reader(z,'A058_L')
        state=bytearray(len(rd))
        for r in rd.iterRecords(fields=['MGRNU','A058_KND_C','A058_KND2_','HISID','LENX','GU_CDE','EVE_CDE']):
            i=r.oid
            if i not in lengths:
                continue
            key=r.MGRNU
            if not key:
                raise ValueError('Missing historical key')
            row=cur.get(key)
            if row is None:
                flag=4
            elif key in dup:
                flag=5
            elif row[:3]!=[r.A058_KND_C,r.A058_KND2_,r.EVE_CDE]:
                flag=6
            elif row[3]!=str(r.HISID) or row[5]!=r.GU_CDE:
                flag=3
            elif row[4]==str(r.LENX):
                flag=1
            elif row[4].isdigit() and abs(float(row[4])-lengths[i])<=1.+lengths[i]*.02:
                flag=2
            else:
                flag=7
            state[i]=flag
            records[i]=(key,r.HISID,int(r.A058_KND_C),int(r.A058_KND2_),r.LENX,row[4] if row else '',round(float(lengths[i]),2))
    if len(records)!=len(lengths):
        raise ValueError('Original shape table changed')
    return state,records,stats

def inspect_tiles(metro, meta, records):
    uses=Counter()
    reserved=Counter()
    stripe=struct.Struct('<ii6f4B')
    for name,expected in sorted(meta['tiles'].items()):
        f=metro/'Field/Streets'/name
        if sha(f)!=expected:
            raise ValueError('Street archive changed')
        v=zlib.decompress(f.read_bytes()[4:])
        magic,_,_,n=struct.unpack_from('<4i',v)
        if magic!=0x4d524b32 or n<0 or len(v)<16+n*stripe.size:
            raise ValueError('Corrupt stripe file')
        if n:
            for row in stripe.iter_unpack(v[-stripe.size*n:]):
                k=row[1]
                if records[k][2:4]!=row[8:10]:
                    raise ValueError(f'Category mismatch at {k}')
                uses[k]+=1
                if row[7]:
                    reserved[k]+=1
    types=Counter()
    for i,n in uses.items():
        types[str(records[i][2])]+=n
    if types!=Counter(meta['lines']['by_type']):
        raise ValueError('Missing original markings')
    return uses,reserved


def build(geo,registers,cache,out=DATA):
    metro=DATA.parents[1]/'Content/Metro'
    meta=load(DATA.parent/'Field/Streets.json')
    table=registers/(LINE+'.csv')
    state,records,stats=line_register(geo,table,cache)
    uses,claims=inspect_tiles(metro,meta,records)
    path=out/'CurrentLines.csv'
    out.mkdir(parents=True,exist_ok=True)
    file=(metro if out.resolve()==DATA.resolve() else out)/'PilotStripes.bin'
    file.write_bytes(struct.pack('<II',MAGIC,len(state))+state)
    with path.open('w',encoding='utf-8-sig',newline='') as f:
        rows=csv.writer(f,lineterminator='\n')
        rows.writerow('shape id history kind style old_length_m length_m measured_m status pieces reservations'.split())
        for k,r in records.items():
            rows.writerow([k,*r,STATES[state[k]],uses[k],claims[k]])
    keep=Counter()
    omit=Counter()
    totals=Counter()
    for k,n in uses.items():
        tally=keep if state[k] in (1,2) else omit
        tally[str(records[k][2])]+=n
        totals[STATES[state[k]]]+=1
    info=dict(url=BASE.format(LINE),source='Seoul OA-15537 A058_L, 2021 geometry and 2023 workbook',
            note='The new CSV has facility identifiers but no polyline coordinates. Retained lines have matching identities and classifications. If the recorded length changed, it must agree with the surveyed shape within 1 m plus 2 percent. The base rendering can still represent unobserved boundaries procedurally.',
            inventory=stats,shape_count=len(state),records=len(records),used=len(uses),classification=totals,
            kept=sum(v in (1,2) for v in (state[k] for k in uses)),segments=keep,excluded_segments=omit,
            excluded_reservations=sum(1 for k in claims if state[k] not in (1,2)),
            field=sha(DATA.parent/'Field/Streets.json'),register=sha(table),sha256=sha(file),csv_sha256=sha(path))
    (out/'CurrentLines.json').write_text(json.dumps(info,ensure_ascii=False,indent=1)+'\n')
    print('Retained',info['kept'],'of',len(uses),'current matches',totals,
          'suppressed bus rows',info['excluded_reservations'],flush=True)


def accepted(metro,out):
    info=load(out/'CurrentLines.json')
    binary=metro/'PilotStripes.bin'
    if sha(binary)!=info['sha256']:
        raise ValueError('Use matching line update')
    data=binary.read_bytes()
    magic,n=struct.unpack_from('<II',data)
    if magic!=MAGIC or n!=len(data)-8 or n!=info['shape_count'] or max(data[8:])>=len(STATES):
        raise ValueError('Corrupt marking update')
    return [v in (1,2) for v in data[8:]],info


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('geo',type=Path)
    p.add_argument('registers',type=Path)
    p.add_argument('cache',type=Path)
    p.add_argument('--out',type=Path,default=DATA)
    arg=p.parse_args()
    build(arg.geo,arg.registers,arg.cache,arg.out)

