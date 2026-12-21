"""Build a directed service graph, including the Eungam one-way loop, and bind the game's 3D rail cuts."""
import sys,itertools
from collections import defaultdict
from field_base import *
from field_timetable import schedules,route
# Incoming row for each branch is relative to its junction, not the preceding terminus.
branch={(2,'용답'):'성수',(2,'도림천'):'신도림',(5,'둔촌동'):'강동'}
alias={'당고개':'불암산','신내역':'신내'}
def metro(src,cache):
    csvfile=src/'OA-12034-9.csv';osm=cache/'seoul-subway.json';doors=cache/'exits.json'
    old=ref/'Pulse/Stations.json';rail=ref/'Metro/Rail.json'
    known={(int(r['line']),r['name']):r for r in read(old)}
    lines=read(osm)['lines']
    station={};transfer=defaultdict(list);arcs=[];place=[]
    loop=True
    for serial,line,nm,t,d,_ in list(csv.reader(csvfile.open(encoding='cp949')))[1:]:
        name=alias.get(nm.strip(),nm.strip());key=(int(line),name)
        if key not in station:
            record=known.get(key)
            p=record['xy'] if record else lines[line]['stations'][name]
            station[key]=len(place)
            transfer['이수' if name=='총신대입구' else name].append(len(place))
            place.append([int(line),name,p,record['code'] if record else -1])
        mm,ss=map(int,t.split(':'));duration=mm*60+ss
        if duration:
            start=(key[0],branch[key]) if key in branch else prev
            assert start[0]==key[0]
            i=station[start];j=station[key]
            metres_=int(round(float(d)*1000))
            assert duration>0 and metres_>0
            arcs.append([i,j,metres_,duration,int(serial)])
            if line!='6' or not loop:arcs.append([j,i,metres_,duration,int(serial)])
            if line=='6' and name=='응암':loop=False
        prev=key
    assert len(station)==277 and len(known)==269 and set(known).issubset(station)
    timetable=src/'OA-22522-1.csv'
    schedules(timetable,lines,place,station,transfer,arcs)
    for group in transfer.values():
        for i,j in itertools.permutations(group,2):
            if math.dist(place[i][2],place[j][2])<650:arcs.append([i,j,0,0,0])
    # Keep entrances near their platform centre. Far outside the map we allow only through travel.
    ent=read(doors);exits=np.array([v[1:3] for v in ent])
    xy=np.array([p[2] for p in place]);home=district(xy);gu=district(exits)
    ix=g.STRtree(g.points(xy)).nearest(g.points(exits))
    out=defaultdict(list);tot=0
    for idx,i in enumerate(ix):
        if gu[idx]<0 or np.linalg.norm(exits[idx]-xy[i])>260:continue
        out[int(i)].append(idx);tot+=1
    data=bytearray(struct.pack('<III',0x524c5932,len(place),len(arcs)))
    for i,p in enumerate(place):
        line,name,pos,code=p
        # A station complex can share doors across lines. This does not infer gate counts.
        opts=[j for k in transfer['이수' if name=='총신대입구' else name] for j in out[k] if math.dist(exits[j],pos)<300]
        opts=sorted(opts,key=lambda idx:math.dist(exits[idx],pos))[:12]
        district_id=int(home[i])
        if district_id<0 and opts:district_id=int(gu[opts[0]])
        if district_id>=0 and not opts and home[i]<0:district_id=-1
        assert len(text_codes(name))>1
        label=name.encode()
        data+=struct.pack('<iii2fi',line,code,district_id,*pos,len(label))+label+text_codes(name)+struct.pack('<i',len(opts))
        for idx in opts:data+=struct.pack('<2f',*exits[idx])
        p.extend([district_id,[ent[x][0] for x in opts]])
    data+=np.array(arcs,dtype='<i4').tobytes()
    # Store OSM paths for the map. Keep short station offsets separate from the published distances.
    links_drawn=0
    for i,j,d,seconds,record in arcs:
        if not d:
            data+=struct.pack('<i',0);continue
        line,name,pos,*_=place[i]
        trace=route(lines,line,name,place[j][1])
        path=np.array(trace)[:,:2]
        assert max(math.dist(path[0],pos),math.dist(path[-1],place[j][2]))<=200
        path=np.array(g.LineString(path).simplify(7.).coords)
        data+=struct.pack('<i',len(path))+path.astype('<f4').tobytes()
        links_drawn+=1
    assert links_drawn==662
    timings=[]
    for cut in read(rail)['corridors']:
        line=int(cut['line'])
        stops=cut['stops']
        for a,b in zip(stops,stops[1:]):
            source=station[line,a['name']];target=station[line,b['name']]
            x,y,d,sec,num=next(row for row in arcs if row[:2]==[source,target])
            dist=abs(a['chainage']-b['chainage'])
            assert abs(dist-d)<max(.28*d,150)
            timings.append([source,target,d,sec,num,round(dist,2)])
            data+=struct.pack('<4i',source,target,d,sec)
    assert len(timings)==10
    print('Platforms by district',counts([p[4] for p in place if p[4]>=0]))
    print('Station doors',tot,'valid pairs',len(arcs),'outside',[p[1] for p in place if p[4]<0])
    print('Elevated',[v[2:] for v in timings])
    save('Metro',data,dict(sources=digest([csvfile,osm,doors,old,rail,timetable]),platforms=place,
        fields='line name xy pulse_code gu osm_entrance_ids'.split(),arcs=arcs,
        arc_fields='from to distance_m seconds csv_row'.split(),elevated=timings,mapped=links_drawn))
if __name__=='__main__':metro(Path(sys.argv[1]),Path(sys.argv[2]))
