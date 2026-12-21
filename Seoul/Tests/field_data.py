"""Validate the packaged inputs offline. Optionally give the original Seoul download directory."""
from pathlib import Path
import struct,sys,zlib,json,hashlib,calendar
from collections import Counter,defaultdict

root=Path(__file__).resolve().parents[1]
source=root/'Reference/Field'
store=root/'Content/Metro/Field'
read=lambda n:json.loads((source/(n+'.json')).read_bytes())
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()

def get(path,expected):
    f=store/path;assert sha(f)==expected,f
    part=f.read_bytes()
    body=zlib.decompress(part[4:])
    assert len(body)==int.from_bytes(part[:4],'little'),path
    return body

def layer(name):
    obj=read(name)
    data=get(name+'.bin',obj['packed'])
    assert len(data)==obj['bytes']
    return obj,data

def cover(series):
    a=list(series);assert len(a)==25 and min(a)>0,a

def network():
    metro,_=layer('Metro');clock,rows=layer('Timetable')
    arcs=metro['arcs'];stops=metro['platforms']
    assert len(stops)==341 and len(arcs)==774 and len(clock['ids'])==len(stops)
    assert {s[0] for s in stops}==set(range(1,10))
    assert all(s[-1] for s in stops if s[4]>=0)
    assert sum(int(s[4]>=0) for s in stops)==326 and len({s[4] for s in stops if s[4]>=0})==25
    assert len(set((s[0],s[1]) for s in stops))==len(stops)
    # Verify both directions. A loop is one-way on Line 6.
    for flip in (0,1):
        edges=defaultdict(set)
        for v in arcs:edges[v[flip]].add(v[1-flip])
        todo=[0];seen=set()
        while todo:
            i=todo.pop();seen.add(i);todo.extend(edges[i]-seen)
        assert len(seen)==len(stops)
    assert struct.unpack_from('<III',rows)==(0x53434831,662,len(clock['services']))
    assert set(rows[12:379])=={0,1,2}
    assert rows[13]==2 and rows[14]==0 and rows[16]==1
    offset=379;total=0
    for index,arc in enumerate(arcs):
        i,j,d,t,record=arc
        if not record:
            assert index>=662 and d==t==0 and stops[i][0]!=stops[j][0]
            continue
        assert i!=j and min(d,t)>0 and stops[i][0]==stops[j][0]
        for pattern in range(3):
            count,=struct.unpack_from('<i',rows,offset);offset+=4;prev=0
            assert count==clock['counts'][index][pattern] and count>0
            for dep,arr,train in struct.iter_unpack('<iii',memoryview(rows)[offset:offset+12*count]):
                assert prev<=dep and 15<=arr-dep<=660 and dep>=4*3600 and arr<28*3600
                assert 0<=train<len(clock['services'])
                kind,line,_=clock['services'][train]
                assert kind==pattern and int(line)==stops[i][0]
                prev=dep
            offset+=12*count;total+=count
    assert offset==len(rows) and total==318034
    print('Rail',len(stops),'platforms',total,'scheduled segments')

def field():
    cross,data=layer('Junctions');cover(cross['counts'])
    signals=cross['sites']
    assert len(signals)==len(set(v[0] for v in signals))==len(set(v[1] for v in signals))==1698
    assert len(data)==8+len(signals)*28
    cover(cross['eligible'])
    assert sum(cross['eligible'])==1325
    assert sum(sum(i>=0 for i in v[5]) for v in signals)==1701
    for v in signals:
        assert v[4]<=20.01 and max(v[5])<=3 and min(v[5])>=-1
        if max(v[5])>=0:assert v[5][0]!=v[5][1]
        lanes=cross['through'][str(v[1])]
        for axis in v[5]:
            if axis>=0:assert str(axis) in lanes or str(axis+4) in lanes
    walk,pack=layer('Walking')
    cover(walk['counts'])
    assert walk['codes']==[10,50,20,60,30,70,40,80]
    assert struct.unpack_from('<3i',pack)==(0x574c4b32,len(signals),819)
    assert len({v[1] for v in walk['records']})==543
    offset=12
    for v in signals:
        code,n=struct.unpack_from('<iB',pack,offset)
        assert v[1]==code and 0<n<=48
        offset+=5+2*n
    assert len(walk['records'])==len({v[0] for v in walk['records']})==len({tuple(v[1:3]) for v in walk['records']})==819
    stripes=(store.parent/'crossings.bin').read_bytes()
    for z,site,ordinal,mgmt,p,residual,gap in walk['records']:
        assert (z,site,ordinal)==struct.unpack_from('<iii',pack,offset)
        assert 0<=ordinal<8 and residual<=7.5 and 8<=gap<=46 and mgmt
        assert struct.unpack_from('<f',stripes,8+36*z+32)[0]==2
        offset+=12
    assert len(pack)==offset
    print('Walk',len(walk['records']),'crosswalks')
    index,rd=layer('Roads');cover(index['counts'])
    assert len(index['approaches'])==1382 and sum(len(v) for v in index['approaches'].values())==2471
    assert (284515,99) in map(tuple,index['approaches']['1813'])
    assert struct.unpack_from('<3i',rd)==(0x524f4431,4472,1698)
    p=12;traffic,target=layer('Speeds')
    matches=dict(struct.iter_unpack('<2i',target[12+584*4472:]))
    for link in traffic['profiles']:
        key,count=struct.unpack_from('<qB',rd,p)
        assert int(link[0])==key and count==len(link[1])
        p+=9+2*count
    for v in signals:
        junction,n=struct.unpack_from('<ii',rd,p)
        assert v[1]==junction and n==len(index['approaches'].get(str(junction),[]))
        p+=8
        for k in range(n):
            edge,feature=struct.unpack_from('<ii',rd,p);p+=8
            assert matches[edge]==feature
    assert p==len(rd)
    places,_=layer('Places')
    assert len(places['zones'])==len(places['access'])==121 and [k for k,v in places['access'].items() if not v]==['100']
    streets,index=layer('Streets')
    for k in ('pavement','panels','lines'):cover(streets[k]['by_district'])
    total=Counter()
    for x,y in struct.iter_unpack('<2i',index[8:]):
        k=f'{x}_{y}.bin';d=get('Streets/'+k,streets['tiles'][k])
        magic,n,m,paths=struct.unpack_from('<4i',d)
        assert magic==0x4d524b32 and min(n,m,paths)>=0
        off=16
        for i in range(n+m):
            glyphs=d[off+36]
            assert 1<=glyphs<=48
            off+=37+2*glyphs
        assert len(d)==off+paths*36
        total.update(pavement=n,panels=m,pieces=paths)
    assert total['pavement']==streets['pavement']['matched'] and total['panels']==streets['panels']['matched']
    assert total['pieces']==streets['lines']['pieces']
    print('Streets',len(signals),'junctions',len(streets['tiles']),'tiles',dict(total))

def traffic():
    speeds,raw=layer('Speeds');cover(speeds['counts'])
    magic,n,edges=struct.unpack_from('<iii',raw)
    assert magic==0x53504431 and n==len(speeds['profiles']) and edges==speeds['edges']
    keys=[int(v[0]) for v in speeds['profiles']]
    assert len(set(keys))==n
    assert [struct.unpack_from('<q',raw,12+i*584)[0]for i in range(n)]==keys
    mapped=dict(struct.iter_unpack('<ii',raw[12+n*584:]))
    assert len(mapped)==edges and min(mapped)>=0 and min(mapped.values())==0 and max(mapped.values())==n-1
    clock=read('Hours');first=0;obs=0;header=struct.pack('<%dq'%n,*keys)
    for m,item in enumerate(clock['months'],1):
        size=calendar.monthrange(2025,m)[1]*24
        data=get(f'Hours/{m:02}.bin',item['packed'])
        assert struct.unpack_from('<4i',data)==(0x48525331,first,size,n)
        assert data[16:16+8*n]==header and len(data)==16+8*n+2*size*n
        arr=memoryview(data)[16+8*n:].cast('H')
        assert max(arr)<=16000 and len(arr)-sum(x==0 for x in arr)==item['observations']
        obs+=item['observations']
        if m==5:
            i=struct.unpack_from('<H',data,16+8*n+2*((3056-first)*n+mapped[284514]))[0]
            assert i==833
        first+=size
    assert first==8760 and obs==clock['observations']
    print('Traffic',edges,'directed road sections',obs,'hourly observations')

def tour():
    visits,data=layer('Districts')
    validate=[((store if k.endswith('.bin') else source)/k,code) for k,code in visits['sources'].items()]
    assert all(sha(f)==digest for f,digest in validate)
    code,n,*values=struct.unpack('<52i',data)
    pins=values[::2]
    assert code==0x544f5532 and n==len(set(pins))==len(visits['visits'])==25
    records={s[1]:s for s in read('Junctions')['sites']}
    walks=Counter(x[1] for x in read('Walking')['records'])
    roads=read('Roads')['approaches']
    for i,key in enumerate(pins):
        v=visits['visits'][i]
        assert records[key][3]==i and key==v['site'] and v['walks']==walks[key]>0
        assert set(v['profiles'])=={item[1] for item in roads[str(key)]}
        assert v['axes']==sum(i>=0 for i in records[key][5])>=1 and values[2*i+1]==v['preferred'] in v['profiles']
    print('District visits',n,'with vehicle axes, crossings and measured approaches')

def bus():
    routes,data=layer('Bus');cover(routes['fitted']);cover(routes['by_district'])
    memo=routes['counts'];assert memo['routes']==len(routes['lines'])==715
    assert struct.unpack_from('<2i',data)==(0x42555333,memo['routes'])
    special={int(k):v for k,v in routes['special'].items()}
    assert Counter(special.values())=={8:84,16:8}
    assert {i for i,k in special.items() if k==16}=={115000952,113000513,118000622,122000752,103000517,103000519,104000315,123000689}
    assert memo['ferry_lines']==3 and memo['street_stops']==11009
    cities=set();calls=Counter();cursor=8;included=set()
    # Parse every sequence record, including waypoints without a mapped shape.
    def unpack(fmt):
        nonlocal cursor
        v=struct.unpack_from('<'+fmt,data,cursor);cursor+=struct.calcsize('<'+fmt);return v
    for no,title,total,_,_ in routes['lines']:
        index,n,skip=unpack('iii');assert index==no and n==total
        cursor+=skip
        size,=unpack('B');cursor+=2*size
        for _ in range(n):
            seq,node,ars,town,x,y,leg,m,flags,bis,k=unpack('4i2f5i')
            kind=flags&24
            assert kind==special.get(node,0) and (kind==16)==title.startswith('한강버스')
            assert 0<=town<25 and (not kind or leg<0)
            if leg>=0:included.add(leg)
            cities.add(node);calls[kind]+=1
            size,=unpack('B');cursor+=2*size+k*8
            size,=unpack('i');cursor+=12*size
    assert cursor==len(data) and len(cities)==11101 and len(cities-special.keys())==11009
    assert calls=={8:551,16:23,0:37404}
    records=(store.parent/'services.txt').read_text().splitlines()
    disabled={i for i,row in enumerate(records) if any(int(n) in special for n in row.split('|')[3:5])}
    assert len(disabled)==memo['suppressed']==47 and included==set(range(4340))-disabled
    ids=set();spans=0;confirmed=0
    for no,seq,first,last,section,metres,gu,leg,fit,flags,links,profiles,version in routes['routes']:
        if leg>=0:
            assert leg not in ids;ids.add(leg)
        assert 0<=gu<25 and 0<=flags<24
        assert leg<0 or (first not in special and last not in special)
        if version:
            assert version in (52,63) and links and metres>0
            spans+=1
        else:assert not (links or profiles or fit or metres)
        if flags&1:
            assert leg>=0 and fit and fit[0]<=10 and fit[1]<=19
            confirmed+=1
        if leg==1394:assert section==113702227 and flags&3==3 and metres==544 and no==100100049
        for start,end,profile in profiles:assert 0<=start<end<=1 and 0<=profile<4472
    assert ids==included and len(ids)==memo['ride']==4293 and spans==memo['traced'] and confirmed==memo['fit3d']
    assert confirmed==3818 and memo['profile']==3391
    print('Bus',spans,'mapped sections',confirmed,'matched 3D legs')

def inputs(folder):
    expected={}
    for tag in ('Places','Streets','Bus','Metro','Junctions','Walking','Speeds'):
        for n,digest in read(tag)['sources'].items():
            if n.startswith(('OA-','TData-')):expected[n]=digest
    expected.update({'OA-15535-13.zip':read('Streets')['pavement']['source'],'OA-15017-4.csv':read('Streets')['panels']['source'],
                     'TData-10144.csv':read('Junctions')['sources']['Crossroads.csv']})
    for name,code in expected.items():assert sha(folder/name)==code,name
    print('Verified',len(expected),'Seoul municipal source checksums')

if __name__=='__main__':
    network();field();traffic();bus();tour()
    if len(sys.argv)>1:inputs(Path(sys.argv[1]))
