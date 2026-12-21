"""Index only the measured TOPIS links on surveyed approaches to a mapped site."""
from field_base import *

def build():
    meta=read(audit/'Speeds.json')
    sites=read(audit/'Junctions.json')['sites']
    profiles=meta['profiles']
    rows=zlib.decompress((destination/'Speeds.bin').read_bytes()[4:])
    links=dict(struct.iter_unpack('<2i',rows[12+584*len(profiles):]))
    raw=bytearray(struct.pack('<III',0x524f4431,len(profiles),len(sites)))
    for no,name,*_ in profiles:
        text=text_codes(name)
        assert 1<len(text)<=97
        raw+=struct.pack('<q',int(no))+text
    nodes,edges,lights=roads()
    a,b,heading,length=vectors(nodes,edges)
    group=nodes['f4']
    coords=loc(nodes)
    valid=(edges['f1']>=5.4)&((edges['f3']&3)==0)
    approaches=[[] for _ in lights]
    for j in np.flatnonzero(valid&(group[b]>=0)&(group[a]!=group[b])):
        approaches[group[b[j]]].append(int(j))
    # On curved approaches the TOPIS link can end several graph segments
    # before the game light, as at Gwanghwamun. Stop at forks or another light.
    ids=np.argsort(b,kind='stable')
    first=np.searchsorted(b[ids],np.arange(len(nodes)+1))
    def approach(edge,centre):
        travelled=0.
        seen=set()
        while travelled<85 and edge not in seen:
            seen.add(edge)
            if np.linalg.norm(coords[b[edge]]-centre)>96.:break
            d=centre-coords[a[edge]]
            if edge in links and np.dot(d,heading[edge])>.67*np.linalg.norm(d):
                yield edge
            if group[a[edge]]>=0:break
            travelled+=length[edge]
            near=ids[first[a[edge]]:first[a[edge]+1]]
            options=[int(j) for j in near if valid[j] and a[j]!=b[edge] and np.dot(heading[edge],heading[j])>.82]
            if len(options)!=1:break
            edge=options[0]
        return None
    mapped={}
    for item in sites:
        records=[]
        for id_ in approaches[item[0]]:
            # A second directional service ID may meet the first one just
            # before the stop line. Keep both available to the chart.
            for edge in approach(id_,item[6]):
                if links[edge] not in [r[1] for r in records]:records.append((edge,links[edge]))
        records.sort(key=lambda v:int(profiles[v[1]][0]))
        raw+=struct.pack('<ii',item[1],len(records))
        for pair in records:raw+=struct.pack('<ii',*pair)
        if records:mapped[item[1]]=records
    save('Roads',raw,dict(sources=digest([destination/'Speeds.bin',destination/'Junctions.bin']),approaches=mapped,
         counts=counts([s[3] for s in sites if s[1] in mapped])))
    print(len(mapped),'junctions with measured approaches',sum(map(len,mapped.values())),'direction profiles')
if __name__=='__main__':
    build()
