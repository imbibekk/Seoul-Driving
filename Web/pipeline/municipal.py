"""Export the audited Seoul native layers in browser coordinates. No credentials."""
import base64, gzip, json, struct, sys, zlib
from pathlib import Path
from collections import Counter
web=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(web.parent/'Seoul/Tools'))
from field_base import roads, vectors, loc, read, db, glyphs, audit, np

out=web/'public/data/municipal'
out.mkdir(exist_ok=True)
def pack(name,data):
    raw=json.dumps(data,separators=(',',':'),ensure_ascii=False,allow_nan=False).encode()
    b=gzip.compress(raw,compresslevel=7,mtime=0)
    (out/(name+'.bin')).write_bytes(b)
    print(name,len(b),flush=True)
def load(name):
    compressed=(db/'Field'/(name+'.bin')).read_bytes()
    raw=zlib.decompress(compressed[4:])
    assert len(raw)==struct.unpack_from('<I',compressed)[0]
    return raw
def encode(b):return base64.b64encode(b).decode()
def traffic():
    raw=load('Speeds')
    magic,n,k=struct.unpack_from('<III',raw)
    assert magic==0x53504431
    profiles=read(audit/'Speeds.json')
    ids=[int(r[0]) for r in profiles['profiles']]
    assert n==len(ids) and ids==[struct.unpack_from('<q',raw,12+i*584)[0] for i in range(n)]
    speeds=b''.join(raw[20+i*584:12+(i+1)*584] for i in range(n))
    pairs=np.frombuffer(raw,'<i4',offset=12+584*n).reshape((k,2))
    nodes,links,_=roads()
    a,b,directions,_=vectors(nodes,links)
    xy=loc(nodes)
    edges=[]
    for edge,index in pairs:
        x,z=(xy[a[edge]]+xy[b[edge]])*.5
        u,v=directions[edge]
        edges.append([int(links['f5'][edge]),round(x),round(z),round(100*u),round(100*v),int(index)])
    counts=(db/'Pulse/Traffic.bin').read_bytes()
    magic,total=struct.unpack_from('<ii',counts)
    assert magic==0x544f5031
    volumes=[[round(x),round(z),encode(counts[i+8:i+584])] for i in range(16,16+584*total,584) for x,z in [struct.unpack_from('<ff',counts,i)]]
    # Use only physically validated through axes. The game controller IDs
    # are a different namespace from T-Data's intersection numbers.
    sites=[[site,name,gu,round(x,1),round(z,1),*axes] for _,site,name,gu,_,axes,(x,z),_ in read(audit/'Junctions.json')['sites'] if max(axes)>=0]
    zones=[[code,name,en,*center] for code,name,en,_,center,_ in read(audit/'Places.json')['zones']]
    districts=[q['name'] for q in read(db.parents[1]/'Reference/Atlas/Bounds.json')]
    assert len(districts)==25 and min(profiles['counts'])>0 and len(set(q[2] for q in sites))==25
    print('traffic',n,k,total,len(sites),len(zones))
    pack('traffic',dict(ids=ids,speeds=encode(speeds),edges=edges,volumes=volumes,sites=sites,zones=zones,districts=districts,coverage=profiles['counts']))
def buses():
    raw=load('Bus')
    i=0
    def take(fmt):
        nonlocal i
        s=struct.Struct('<'+fmt)
        data=s.unpack_from(raw,i);i+=s.size
        return data
    def label():
        return ''.join(glyphs[k] for k in take('%dH'%take('B')[0]))
    magic,count=take('ii')
    assert magic==0x42555333
    names={id:name for id,name,*_ in read(audit/'Bus.json')['lines']}
    stops={};lines=[];traces=[];served=Counter()
    for _ in range(count):
        rid,size,length=take('iii');i+=length
        label()
        name=names[rid]
        visits=[]
        for n in range(size):
            seq,sid,ars,gu,x,z,leg,metres,flags,section,m=take('iiiiffiiiii')
            station=label()
            path=np.frombuffer(raw,'<f4',2*m,i).reshape(-1,2)
            i+=8*m
            tags=take('i')[0];i+=12*tags
            if name.startswith('한강버스'):continue
            passenger=not flags&24
            if passenger:
                served[gu]+=1
                stops.setdefault(sid,[sid,station,round(x,1),round(z,1),gu,ars])
            visits.append([seq,sid if passenger else 0,metres])
            if m>=2:
                traces.append([len(lines),seq,np.rint(path*10).astype('i4').reshape(-1).tolist()])
        if visits:lines.append([rid,name,visits])
    assert i==len(raw) and len(served)==25
    print('buses',len(lines),len(stops),len(traces),sorted(served))
    pack('buses',dict(lines=lines,stops=list(stops.values())))
    pack('paths',traces)
if __name__=='__main__':
    traffic()
    buses()
