from roofsites import *
def publish(plan,options,d):
 dest.mkdir(exist_ok=True);meta.mkdir(exist_ok=True)
 focus=[r.split('|') for r in (metro/'index.txt').read_text().splitlines()[:25]]
 ds={k['name']:sh.Polygon(k['ring']).buffer(0) for k in read(d/'seoul/manifest.json')['districts']}
 for poly in ds.values():sh.prepare(poly)
 aims={6:(11086,6841),12:(0,-200),13:(992,2525),15:(-3560,5730),21:(11086,6841),23:(-3450,4100),24:(992,2525)}
 sites=[];selected={};codes=[];counts=Counter();anchor=[];files={}
 points=sh.points([(r[3],r[4]) for r in options])
 for ix,(label,x0,y0,_) in enumerate(focus):
  x0=float(x0);y0=float(y0)
  aim=aims.get(ix,(0,0))
  def rank(j):
   key,i,h,x,y,u,v,k,ring=options[j]
   dist=math.hypot(x-x0,y-y0)
   return min(103,h)*6.-abs(h-82)*1.7-dist*.166+(54 if k in (1,2) else 0)-(350 if math.hypot(x-aim[0],y-aim[1])<320 else 0)
  choices=sorted(np.flatnonzero(sh.contains(ds[label],points)),key=rank,reverse=True)
  for j in choices:
   key,i,h,x,y,u,v,k,ring=options[j]
   if abs(int(key.split('_')[0])*1000+500-x)>780 or abs(int(key.split('_')[1])*1000+500-y)>780:continue
   if (x-80)**2+(y-336)**2<128**2:continue
   rows=read(d/'seoul'/(key+'.json'))['buildings']
   if key in ('0_0','-1_0','-1_-1','0_-1'):rows+=read(d/'gwanghwamun.json')['buildings']
   prop=next((b for b in rows if np.array(b['ring'],'<f4').tobytes()==ring),None)
   if prop is None or prop['type'] in ('hospital','church','cathedral','temple','school','stadium','industrial','construction','train_station'):continue
   u,v=(u,v) if (aim[0]-x)*u+(aim[1]-y)*v>0 else (-u,-v)
   fitBox=box(np.array([[x,y]]),np.array([[u,v]]),23,16)[0]
   if any(h2>=h-1 and slot!=i and sh.intersects(sh.Polygon(np.frombuffer(other,'<f4').reshape(-1,2)),fitBox) for slot,h2,_,nr,other in buildings(key)):continue
   break
  else:raise ValueError(label)
  selected[(key,i)]=ix
  row=dict(district=label,key=key,index=i,record=str(prop['id']),name=prop.get('name',''),en=prop.get('en',''),tagged=bool(prop.get('heightKnown')),usage=prop['type'],height=h,at=[x,y],direction=[u,v],ring=np.frombuffer(ring,'<f4').reshape(-1,2).tolist())
  sites.append(row)
  print(ix,label,prop.get('name',''),prop['type'],round(h),key,i)
  codes.append(' {'+','.join([key.replace('_',','),str(i)]+[format(t,'.10f') for t in (x,y,u,v,h)])+'},')
 from roofedge import move
 move(plan,sites)
 codes=[]
 for r in sites:
  codes.append(' {'+','.join([r['key'].replace('_',','),str(r['index'])]+[format(t,'.10f') for t in (*r['at'],*r['direction'],r['height'])])+'},')
 for key,items in plan.items():
  a=bytearray(struct.pack('<ii',0x524f4632,len(items)))
  for i,x,y,u,v,level,seed,shade,plant in items:
   if plant:anchor.append(dict(key=key,index=i,colour=hex(shade),height=plant))
   if (key,i) in selected:
    u,v=sites[selected[key,i]]['direction'];level=4
   counts[level]+=1
   a+=record.pack(i,x,y,u,v,level,seed,shade,plant)
  (dest/(key+'.bin')).write_bytes(a);files[key]=hashlib.sha256(a).hexdigest()
 (root/'Source/Seoul/Private/MetroRoofList.inl').write_text('\n'.join(codes)+'\n')
 data=dict(sites=sites,tiles=files,counts=counts,anchors=anchor)
 (meta/'Roofs.json').write_text(json.dumps(data,ensure_ascii=False,indent=1)+'\n')
 print(counts,sum(counts.values()))
