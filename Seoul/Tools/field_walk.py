"""Register signalised Seoul crosswalks with simulated pairs of commuters."""
from collections import Counter
import sys
from field_lanes import *

def build(src):
    register=src/'OA-23081-1.xlsx'
    # The numeric junction ID in OA-23081 and T-Data's ITST_ID are unrelated.
    # Confirm the Korean name, proximity and lack of an equally near junction.
    roads=read(audit/'Junctions.json')
    sites=roads['sites']
    index={s[1]:i for i,s in enumerate(sites)}
    all_sites=list(csv.DictReader((audit/'Crossroads.csv').open(encoding='utf-8-sig')))
    centres=earth([[float(r['MAP_CTPT_INT_LOT']),float(r['MAP_CTPT_INT_LAT'])] for r in all_sites])
    junctions=g.STRtree(g.points(centres))
    register_rows=[r for r in book(register) if r[5]=='유' and r[7] and r[8] and r[6] and r[2]]
    points=project([r[7:9] for r in register_rows])
    zebras=np.fromfile(db/'crossings.bin','<f4',offset=8).reshape(-1,9)
    stripes=g.STRtree(g.points(zebras[:,:2]))
    controls=g.STRtree(g.points(points))
    candidates=[]
    arms=Counter()
    for k,(row,p) in enumerate(zip(register_rows,points)):
        near=junctions.query(g.Point(p),predicate='dwithin',distance=52.)
        if not len(near):continue
        nearest=np.linalg.norm(centres[near]-p,axis=1)
        rank=np.argsort(nearest)
        gap=nearest[rank[0]]
        if not 8.<=gap<=46. or (len(rank)>1 and nearest[rank[1]]<gap+6.):continue
        j=near[rank[0]]
        site=int(all_sites[j]['ITST_ID'])
        if site not in index or all_sites[j]['ITST_NM'].strip()!=row[6].strip():continue
        radial=p-centres[j]
        direction=sector(radial)
        # T-Data direction PDF assigns the crossing on a driver's right.
        # Example: the west arm is assigned to vehicles from the north.
        ped=(direction+2)%8
        # Use both arrow-marked and unmarked zebras. Count all registrations
        # on this arm before filtering geometry to exclude split crossings.
        arms[site,ped]+=1
        if not str(row[4]).startswith(('일단','이단')):continue
        q=stripes.nearest(g.Point(p))
        z=zebras[q]
        diff=np.linalg.norm(z[:2]-p)
        if diff>7.5 or z[8]!=2:continue
        # Require a reciprocal nearest match and leave split carriageways out.
        ordered=controls.query(g.Point(z[:2]),predicate='dwithin',distance=diff+2.)
        if len(ordered)!=1 or ordered[0]!=k:continue
        if abs(np.dot(z[2:4],radial))/gap<.925:continue
        if sector(z[:2]-centres[j])!=direction or sector(z[2:4])%4!=direction%4:continue
        candidates.append([int(q),site,ped,row[2],p.round(3).tolist(),round(float(diff),3),round(float(gap),3)])
    ids=Counter(v[0] for v in candidates)
    selected=sorted(v for v in candidates if ids[v[0]]==arms[v[1],v[2]]==1)
    payload=bytearray(struct.pack('<III',0x574c4b32,len(sites),len(selected)))
    for _,site,name,*_ in sites:
        text=text_codes(name.replace('(',' ').replace(')',' ').replace('#',' ').strip())
        assert 1< len(text)<=97
        payload+=struct.pack('<i',site)+text
    for zebra,site,ped,*_ in selected:
        payload+=struct.pack('<iii',zebra,site,ped)
    save('Walking',payload,dict(sources=digest([register,destination/'Junctions.bin',db/'crossings.bin',src/'TData-10000.pdf']),
        counts=counts([sites[index[r[1]]][3] for r in selected]),codes=CODES,controlled=len(points),
        fields='stripe itstId signalIndex managementId registerXY separation_m radius_m'.split(),records=selected))
    print('Pedestrian matches',len(selected),'at',len(set(v[1] for v in selected)),'junctions')
    best=sorted(Counter(v[1] for v in selected if max(sites[index[v[1]]][5])>=0).items(),key=lambda it:-it[1])[:9]
    print([(s,sites[index[s]][2],n) for s,n in best])
if __name__=='__main__':
    build(Path(sys.argv[1]))
