"""Select district visits with a linked walk, vehicle signal and measured approach."""
from field_base import *
from collections import Counter,defaultdict

def build():
    sites=read(audit/'Junctions.json')['sites']
    walks=Counter(row[1] for row in read(audit/'Walking.json')['records'])
    approaches=read(audit/'Roads.json')['approaches']
    nodes,edges,_=roads()
    a,b,heading,length=vectors(nodes,edges)
    coords=loc(nodes)
    by_profile=defaultdict(list)
    raw=zlib.decompress((destination/'Speeds.bin').read_bytes()[4:])
    count=struct.unpack_from('<I',raw,4)[0]
    for edge,profile in struct.iter_unpack('<2i',raw[12+584*count:]):
        if edges['f1'][edge]>=5.4 and length[edge]>=7 and not edges['f3'][edge]&3:
            by_profile[profile].append(edge)
    def usable(profile,centre):
        # Same directed-segment and approach tests as fieldStart. The game
        # additionally checks physical clearance against its streamed fixtures.
        for k in by_profile[profile]:
            delta=centre-coords[a[k]]
            depth=np.clip(np.dot(delta,heading[k])-48,2,length[k]-2)
            offset=delta-heading[k]*depth
            d=np.linalg.norm(offset)
            if 28.<d<68. and np.dot(offset,heading[k])>.64*d:return True
        return False
    candidates=[[] for _ in range(25)]
    for group,site,name,gu,gap,axes,xy,edges in sites:
        records=approaches.get(str(site),[])
        if max(axes)<0 or not walks[site] or not records:continue
        profiles=[p for _,p in records]
        recommended=next((p for p in profiles if usable(p,np.array(xy))),None)
        if recommended is None:continue
        candidates[gu].append(dict(site=site,name=name,district=regions[gu]['name'],walks=walks[site],
           profiles=profiles,preferred=recommended,axes=sum(v>=0 for v in axes),gap=gap))
    choices=[max(items,key=lambda i:(i['axes'],i['walks'],len(i['profiles']),-i['gap'],-i['site'])) for items in candidates]
    assert len(choices)==len(set(i['site'] for i in choices))==25
    raw=struct.pack('<2i',0x544f5532,25)+b''.join(struct.pack('<2i',i['site'],i['preferred']) for i in choices)
    save('Districts',raw,dict(sources=digest([audit/p for p in ['Junctions.json','Walking.json','Roads.json']]+
          [destination/'Speeds.bin']),candidates=[len(v) for v in candidates],visits=choices))
    print([(i['site'],i['axes'],i['preferred']) for i in choices])
if __name__=='__main__':build()
