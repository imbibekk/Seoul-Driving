"""Shared conversions for the Seoul municipal layers. All game coordinates are east/south metres."""
import csv, hashlib, io, json, math, struct, zipfile, zlib
from pathlib import Path
import numpy as np
import openpyxl
import pyproj
import shapefile
import shapely as g

root = Path(__file__).resolve().parents[1]
db = root / 'Content/Metro'
ref = root / 'Reference'
destination = db / 'Field'
audit = ref / 'Field'
destination.mkdir(exist_ok=True)
audit.mkdir(exist_ok=True)
read = lambda f: json.loads(f.read_bytes())
glyphs = read(ref/'Metro/Shopfronts.json')['glyphs']
regions = read(ref/'Atlas/Bounds.json')
districts = g.STRtree([g.Polygon(r['ring']).buffer(0) for r in regions])
metres = np.array([111320 * math.cos(math.radians(37.574)), -111320.])
origin = np.array([126.977,37.574])
def earth(points):
    return (np.asarray(points)-origin)*metres
def project(points, epsg=5186):
    tr=pyproj.Transformer.from_crs(epsg,4326,always_xy=True)
    return earth(np.column_stack(tr.transform(*np.asarray(points).T)))
def district(points):
    out=np.full(len(points),-1,dtype=np.int32)
    a,b=districts.query(g.points(points),predicate='intersects')
    out[a]=b
    return out
def sha(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f,'sha256').hexdigest()
def book(f,start=2):
    doc=openpyxl.load_workbook(f,read_only=True,data_only=True)
    try: yield from doc.active.iter_rows(min_row=start,values_only=True)
    finally: doc.close()
def shape_reader(archive,stem):
    return shapefile.Reader(encoding='cp949',encodingErrors='replace',
        **{ext:io.BytesIO(archive.read(stem+'.'+ext)) for ext in ('shp','shx','dbf')})
def text_codes(text):
    if not text or '\ufffd' in text or any(c not in glyphs for c in text):
        return b'\0'
    assert len(text)<64
    return struct.pack('<B%dH'%len(text),len(text),*[glyphs.index(c) for c in text])
def save(name,raw,meta):
    payload=struct.pack('<I',len(raw))+zlib.compress(raw,7)
    packed=destination/(name+'.bin')
    packed.write_bytes(payload)
    meta.update(packed=sha(packed),bytes=len(raw))
    (audit/(name+'.json')).write_text(json.dumps(meta,ensure_ascii=False,separators=(',',':'))+'\n')
    print(name,len(payload),'compressed bytes',flush=True)
def roads():
    raw=bytearray(zlib.decompress((db/'lanes.bin').read_bytes()[4:]))
    corrections=(db/'Survey/Corrections.bin').read_bytes()
    magic,towers,sections=struct.unpack_from('<3i',corrections)
    assert magic==0x53565231
    offset=12+towers*20
    for j in range(sections):
        filename,rows=struct.unpack_from('<32si',corrections,offset)
        offset+=36
        if filename.rstrip(b'\0')==b'lanes.bin':
            for k in range(rows):
                index,length,old,new=struct.unpack_from('<iiII',corrections,offset+k*16)
                assert int.from_bytes(raw[index:index+length],'little')==old
                raw[index:index+length]=new.to_bytes(length,'little')
        offset+=rows*16
    assert offset==len(corrections)
    m,n,k,c=struct.unpack_from('<4I',raw)
    assert m==0x52544531 and len(raw)==16+20*n+28*k+16*c
    nodes=np.frombuffer(raw,dtype='<f4,<f4,<f4,<i4,<i4',offset=16,count=n)
    links=np.frombuffer(raw,dtype='<i4,<f4,<f4,<i4,<i4,<u8',offset=16+20*n,count=k)
    lights=np.frombuffer(raw,dtype='<f4,<f4,<f4,<i4',offset=16+20*n+28*k,count=c)
    return nodes,links,lights
def loc(data):
    return np.column_stack([data['f0'],data['f1']]).astype(float)
def vectors(nodes,links):
    start=np.repeat(np.arange(len(nodes)),nodes['f3'])
    end=links['f0']
    p=loc(nodes)
    delta=p[end]-p[start]
    lengths=np.linalg.norm(delta,axis=1)
    return start,end,delta/lengths[:,None],lengths
def counts(ids):
    return [int(x) for x in np.bincount(ids,minlength=25)]
def digest(files):
    return {str(f.name):sha(f) for f in files}
def normalized(vectors):
    return vectors / np.maximum(1.e-6,np.linalg.norm(vectors,axis=1))[:,None]
def pick(a,b,rank):
    order=np.argsort(rank, kind="stable")
    return order[np.unique(a[order],return_index=True)[1]]

