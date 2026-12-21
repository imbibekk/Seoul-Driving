"""Offline service-day lookup. Add only directly connected local services found in
both the timetable and the mapped rail traces. No skipped express stops inferred."""
from field_base import *
from collections import defaultdict,Counter
from datetime import date,timedelta
from statistics import median

days=['DAY','SAT','END']
# Dates when a normal weekly replay should select the Sunday/public-holiday pattern.
# Special-event schedules are outside this release. See Field.md.
holidays={101,127,128,129,130,301,303,505,506,603,606,815,1003,1005,1006,1007,1008,1009,1225}

def week(day):
    d=date(2025,1,1)+timedelta(days=day)
    return 2 if d.month*100+d.day in holidays or d.weekday()==6 else int(d.weekday()==5)

def sec(s):
    if not s:return None
    hr,minute,second=map(int,s.split(':'))
    assert 0<=hr<28 and 0<=minute<=59 and 0<=second<=59
    return hr*3600+minute*60+second

def name_key(n):return {'서울역':'서울','자양':'뚝섬유원지'}.get(n,n)
def route(lines,line,a,b):
    aa,bb=name_key(a),name_key(b)
    traces=lines[str(line)]['links']
    return traces[aa+'|'+bb] if aa+'|'+bb in traces else traces[bb+'|'+aa][::-1]

def schedules(file,lines,place,station,transfer,arcs):
    for tag in ('1','9'):
        for nm,p in lines[tag]['stations'].items():
            name='서울역' if nm=='서울' else nm
            key=(int(tag),name)
            if district([p])[0]<0 or key in station:continue
            station[key]=len(place);transfer[name].append(len(place))
            place.append([int(tag),name,p,-1])
    rows=defaultdict(list);codes=defaultdict(set);stats=Counter()
    with file.open(encoding='utf-8-sig') as f:
        inp=csv.reader(f);next(inp)
        for idx,tag,code,nm,day,direction,fast,no,arrive,leave,start,end in inp:
            stats['rows']+=1;key=(int(tag),nm.strip())
            if code:codes[key].add(int(code))
            if day not in days:stats['unknown_day']+=1;continue
            if fast!='0' or not no:stats['not_local']+=1;continue
            a,b=sec(arrive),sec(leave)
            if a is None and b is None:continue
            rows[days.index(day),tag,no,start,end].append((a if a is not None else b,int(idx),station.get(key,-1),a,b))
    for (line,name),i in station.items():
        assert len(codes[line,name])==1,(line,name,codes[line,name])
        if place[i][3]>=0:assert place[i][3] in codes[line,name],place[i]
    pairs=defaultdict(list);services=[]
    for key,trip in sorted(rows.items()):
        r=sorted(trip);service=len(services)
        services.append(key[:3])
        for a,b in zip(r,r[1:]):
            if a[2]<0 or b[2]<0 or a[2]==b[2] or a[4] is None or b[3] is None:continue
            elapsed=b[3]-a[4]
            if 15<=elapsed<=660:pairs[a[2],b[2]].append((key[0],a[4],b[3],service))
    old={(i,j) for i,j,*_ in arcs};assert old.issubset(pairs)
    for i,j in sorted(set(pairs)-old):
        obs=pairs[i,j];hist=Counter(r[0] for r in obs)
        line,name=place[i][:2]
        if line not in (1,9) or min(hist[i] for i in range(3))<10:continue
        trace=route(lines,line,name,place[j][1])
        length=round(g.LineString(np.asarray(trace)[:,:2]).length)
        assert 200<=length<6000
        arcs.append([i,j,length,round(median(rec[2]-rec[1] for rec in obs)),-1])
    assert len(arcs)==662 and len(place)==341
    data=bytearray(struct.pack('<III',0x53434831,len(arcs),len(services)))
    data+=bytes(week(i) for i in range(-1,366))
    blocks=[]
    for i,j,d,t,r in arcs:
        records=sorted(pairs[i,j])
        by_day=[]
        for day in range(3):
            values=[v[1:] for v in records if v[0]==day and max(15,t*.36)<=v[2]-v[1]<=min(660,t*2.5)]
            # A compact suffix lookup may skip a slower earlier train but must never leave before arrival.
            assert values,(i,j,day)
            data+=struct.pack('<i',len(values))
            data+=np.asarray(values,dtype='<i4').tobytes()
            by_day.append(len(values))
            stats[days[day]]+=len(values)
        blocks.append(by_day)
    save('Timetable',data,dict(file=file.name,source=sha(file),observations=dict(stats),weekday=days,
          calendar='2025 KST, first entry Dec 31 2024',holiday_mmdd=sorted(holidays),service_fields=['day','line','train_number'],
          services=services,counts=blocks,ids=[next(iter(codes[v[0],v[1]])) for v in place]))
    print('Time table',stats, 'edges',len(arcs),flush=True)
