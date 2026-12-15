"""Find short unobstructed chords between docks for in-game practice rides."""
from pathlib import Path
exec(Path(__file__).with_name('stations.py').read_text().split('used=[]')[0])
report=json.loads((dest/'Stations.json').read_bytes())
active=[r for r in report['stations'] if 'rack' in r]
layout=g.STRtree([loc(np.array(r['rack']),np.array(r['dir']),np.array([-r['dir'][1],r['dir'][0]]),r['slots']*.415+.32,1.2) for r in active])
xy=np.array([r['start'] for r in active])
forbidden=g.STRtree([g.Point(x,y).buffer(d) for x,y,d in [(11086.765,6841.645,50),(992.27,2525.45,15),(-3242.255,6028.14,43),(10,-216,235)]])
trials=[[] for i in range(25)]
for j,(r,p) in enumerate(zip(active,xy)):
 i=r['district'];dists=np.linalg.norm(xy-p,axis=1)
 if not g.contains_xy(polys[i],*p):continue
 for k in np.where((dists>55)&(dists<570))[0]:
  a=xy[k];delta=(a-p)/dists[k];normal=np.array([-delta[1],delta[0]])
  for off in [0.,3.,-3.,6.,-6.,9.,-9.]:
   q=a+normal*off
   line=g.LineString([p-delta*.6,q])
   if reject(buildings,line,.86) or reject(kerb,line,1.87) or reject(obstacles,line,.67) or reject(layout,line,.36) or reject(forbidden,line,1.):continue
   if not g.covers(land,line) or not all(dry(t) for t in np.linspace(p,q,int(dists[k]/2))):continue
   b=active[k];dist=g.distance(g.Point(q),g.Point(b['rack']))
   if dist>6.6:continue
   near=rt.query(line,predicate='intersects')
   broad=sum(width[id]>5 for id in near)
   score=dists[k]-.52*abs(off)-broad*54-len(near)*7-abs(1-delta@r['dir'])*18-(r['shift_m']+b['shift_m'])*4
   query=dict(district=i,origin=r['id'],target=b['id'],end=q.tolist(),length=float(np.linalg.norm(q-p)),score=round(score,3),crossings=len(near))
   trials[i].append(query)
   break
for i,li in enumerate(trials):
 li.sort(key=lambda r:-r['score'])
 print(i,len(li),str(li[0])[:91] if li else '-',flush=True)
(dest/'PairOptions.json').write_text(json.dumps(trials,indent=1))
