"""Pack the reported speeds for the exact local hour into twelve small random-access game files."""
from field_base import *
import sys,calendar,concurrent.futures

def archive(item):
    src,mo=item
    prev=read(audit/'Speeds.json')
    ids=[int(v[0]) for v in prev['profiles']];index={k:i for i,k in enumerate(ids)}
    assert len(ids)==len(index)
    f=src/f'speed{mo}.xlsx'
    assert sha(f)==prev['traffic'][f.name]
    month_hours=24*calendar.monthrange(2025,mo)[1]
    start=sum(24*calendar.monthrange(2025,i)[1] for i in range(1,mo))
    array=np.zeros((len(ids),month_hours),dtype='<u2')
    x=openpyxl.load_workbook(f,read_only=True,data_only=True)
    try:
        sheet=x.worksheets[0]
        rows=sheet.iter_rows(values_only=True)
        header=next(rows)
        key=header.index('링크아이디');first=header.index('~01시')
        assert header[first+23]=='~24시'
        valid=changed=0
        for row in rows:
            if not row[0] or not row[key]:continue
            ix=index.get(int(row[key]))
            if ix is None:continue
            day=int(str(row[0])[:8])
            assert day//100==202500+mo and 1<=day%100<=month_hours//24
            meta=prev['profiles'][ix]
            if row[2]!=meta[1] or abs(float(row[7])-meta[3])>max(6,.02*meta[3]):
                changed+=1;continue
            offset=24*(day%100-1)
            values=[round(v*100) if isinstance(v,(float,int)) and 0<v<=160 else 0 for v in row[first:first+24]]
            assert len(values)==24 and not np.any(array[ix,offset:offset+24])
            array[ix,offset:offset+24]=values;valid+=1
    finally:x.close()
    count=int(np.count_nonzero(array))
    assert count>month_hours*len(ids)*.80
    # The extra identifiers let the runtime verify profile order before using the matrix.
    raw=struct.pack('<4i',0x48525331,start,month_hours,len(ids))+np.array(ids,dtype='<i8').tobytes()+array.T.tobytes()
    out=destination/'Hours'/('%02d.bin'%mo)
    out.write_bytes(struct.pack('<i',len(raw))+zlib.compress(raw,5))
    print(mo,valid,'link days,',changed,'changed,',count,'observations',flush=True)
    return dict(month=mo,file=f.name,source=prev['traffic'][f.name],packed=sha(out),first=start,hours=month_hours,
                days=valid,changed=changed,observations=count,profiles=len(ids),max_kph=int(array.max())*.01)

if __name__=='__main__':
    src=Path(sys.argv[1])
    (destination/'Hours').mkdir(exist_ok=True)
    with concurrent.futures.ProcessPoolExecutor(max_workers=3) as pool:
        tables=list(pool.map(archive,[(src,i) for i in range(1,13)]))
    out=dict(months=tables,observations=sum(v['observations'] for v in tables),
             available=sum(v['profiles']*v['hours'] for v in tables),basis='2025 KST. 0.01 km/h. Zero marks an unavailable observation.')
    print('Year',out['observations'],out['available'])
    (audit/'Hours.json').write_text(json.dumps(out,indent=2)+'\n')
