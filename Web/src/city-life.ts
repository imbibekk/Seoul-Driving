import {inflate} from './city-pack';
import {Municipal,serviceWindow,timetableDate,type Trace,type Site,type Zone,type Service} from './municipal';
import {fieldLights,type Packet} from './field-light';
import type {Point} from './simulation';
import type {Atlas} from './streaming';
import {korean, onLanguageChange, switchLanguage, t as translate} from './language';
import directory from '../pipeline/topis-roads.json';
const byLink=new Map<number,{code:number;name:string}>();
for(const [code,name,ids] of directory as [number,string,number[]][]){
 const road={code,name};
 for(const id of ids)byLink.set(id,road);
}

async function dataset(name:string){
 const r=await fetch('./data/municipal/'+name+'.bin');
 if(!r.ok)throw Error('City data unavailable');
 return JSON.parse(new TextDecoder().decode(await inflate(await r.arrayBuffer())));
}
export async function municipal(){
 const [roads,buses]=await Promise.all([dataset('traffic'),dataset('buses')]);
 return new Municipal(roads,buses,Date.now());
}
type GPS=[number,number,number,boolean];
const el=<T extends HTMLElement=HTMLElement>(id:string)=>document.getElementById(id) as T;
const hhmm=(t:number)=>[Math.floor(t/60)%24,t%60].map(i=>String(i).padStart(2,'0')).join(':');
const date=(t:number)=>new Date(t+32400000).toISOString().slice(11,19);
const local=location.port==='4796'&&['localhost','127.0.0.1'].includes(location.hostname);
const hosted=location.protocol==='https:'&&(
 location.hostname==='seoul-driving.vercel.app'||
 location.hostname==='seoul-delivery-web.vercel.app'||
 /^seoul-driving-[a-z0-9-]+-bibek-side-projects\.vercel\.app$/.test(location.hostname));
const nearest=<T>(rows:T[],distance:(q:T)=>number,limit=Infinity)=>{
 let hit:T|undefined;
 for(const q of rows){const d=distance(q);if(d<limit){hit=q;limit=d;}}
 return hit;
};
export class CityLife {
 readonly panel=el<HTMLDialogElement>('city-life');
 private next=new Map<string,number>();
 private zone?:Zone; private site?:Site;
 private applied=false;
 private road?:{code:number;name:string};
 private detail?:{id:number;received:number;rows:number[][]};
 private roadDue=0;
 private speeds?:{id:number;stamp:number;rows:number[][];source:string};
 private base?:{line:Service;ready:boolean;canvas:HTMLCanvasElement};
 private positions:GPS[]=[]; private line?:Service;
 private paths?:Trace[]; private loading=false;
 private pinned=false;private routePath?:Path2D;
 private last=0;private revision=-1;
 private tab='traffic';
 private gu=-1;
 private loc={x:24,z:220};
 private say=(en:string,ko:string)=>korean?ko:en;
 constructor(readonly city:Municipal,private atlas:Atlas,private refresh:()=>void,private visit:()=>void){
  fieldLights.configure(city.data.sites);
  el('city-open').onclick=()=>this.show();
  this.build();
  onLanguageChange(()=>{this.build();if(this.open){this.select(this.tab);el('language').focus()}});
 }
 get open(){return this.panel.open}
 show(){
  this.panel.showModal();this.select(this.tab);
 }
 private build(){
  const t=this.say;
  this.panel.lang=korean?'ko':'en';
  this.panel.innerHTML=`
  <div class="life-top"><b>서울 &nbsp; / &nbsp; SEOUL</b><button id="language">${t('한국어','English')}</button><button id="life-close" aria-label="${t('Close','닫기')}">×</button></div>
  <div class="life-tabs"><button data-life="traffic">${t('Traffic','교통')}</button><button data-life="bus">${t('Buses','버스')}</button><button data-life="market">${t('Night market','야시장')}</button></div>
  <section id="tab-traffic">
  <small><a href="./credits.html#traffic" target="_blank" rel="noreferrer">${t('Seoul Metropolitan Government · TOPIS · Seoul Open Data · T-Data / C-ITS','서울특별시 · TOPIS · 열린데이터광장 · T-Data / C-ITS')}</a></small>
  <h2>${t('On the road','도로 현황')}</h2><div id="road-time"></div>
  <p id="road-data"></p><div id="speed-grid"></div><div class="signal"><b id="junction"></b><p id="phase"></p></div>
  <p class="explain">${t('Road comparisons use the named road first, then the nearby area. TOPIS lookups expire in 90 seconds. Time-stamped city readings take priority for up to 10 minutes. Other links use 2025 TOPIS profiles where available. Traffic volume varies by month, day type and hour. Vehicles are simulated.','도로별 비교가 우선이며, 없으면 주변 지역을 표시합니다. TOPIS 조회값은 90초간 유효하며, 관측 시각이 있는 서울시 자료를 최대 10분간 우선 적용합니다. 그 외에는 가능한 경우 2025년 TOPIS 통계를 활용합니다. 차량은 월·요일 유형·시간대별 교통량에 따라 시뮬레이션됩니다.')}</p>
  <small>${t('C-ITS readings last at most 12 seconds. Only aligned, matched signals control the game. Readings can differ from actual conditions. For play only.','C-ITS 관측값은 최대 12초간 유효합니다. 위치와 방향이 일치하는 신호만 게임에 적용합니다. 실제 상황과 다를 수 있습니다. 실제 주행에 사용하지 마세요.')}</small></section>
  <section id="tab-bus" hidden>
  <div class="life-select"><label>${t('District','자치구')}<select id="life-gu"></select></label><label>${t('Route','노선')}<select id="life-route"></select></label></div>
  <b id="bus-title"></b><p id="hours"></p>
  <canvas id="line-map" width="960" height="456" aria-label="${t('Bus route and reported positions','버스 노선과 관측 위치')}"></canvas>
  <p id="bus-status"></p><label class="life-pin"><input type="checkbox" id="bus-pin">${t('Show selected line and GPS on minimap','선택한 노선과 GPS 위치를 미니맵에 표시')}</label><details><summary id="stop-count"></summary><ol id="bus-stops"></ol></details>
  <small><a href="./credits.html#traffic" target="_blank" rel="noreferrer">${t('Seoul TOPIS · T-Data BIS · Seoul Open Data','서울시 TOPIS · T-Data BIS · 열린데이터광장')}</a> · ${t('Service windows','운행 시간')} ${timetableDate} · ${t('Blue lines are mapped sections. Coral dots are recent GPS reports. The white ring marks you. Reports may differ from actual positions. Street buses simulate service and stops.','파란색은 확인된 구간, 주황색 점은 최근 GPS 위치, 흰 원은 내 위치입니다. 실제 위치와 다를 수 있습니다. 게임 속 버스는 운행 시간과 정류장을 기반으로 시뮬레이션됩니다.')}</small></section>
  <section id="tab-market" hidden><div class="market-art"><span>광화문광장</span><h2>${t('After sunset','해가 진 뒤')}</h2></div>
  <p>${t('Walk between the lanterns, deliver a warm hotteok and try tuho, a traditional arrow toss. Solve a lantern puzzle at the tea stall. Earn three stamps on this device.','등불 아래를 거닐며 따끈한 호떡을 배달하고 전통 투호 놀이에 도전하세요. 찻집의 등불 퍼즐도 풀고 도장 세 개를 모아 보세요.')}</p>
  <button class="visit" id="visit">${t('Visit Gwanghwamun  ↗','광화문으로 이동  ↗')}</button>
  <small>${t('Starts a new walk and ends your current drive. The market is a fictional event set on the real square.','현재 주행을 종료하고 산책을 시작합니다. 실제 광장을 배경으로 한 가상의 행사입니다.')}</small></section>`;
  const pin=el<HTMLInputElement>('bus-pin');pin.checked=this.pinned;
  pin.onchange=()=>{this.pinned=pin.checked;this.display()};
  el('life-close').onclick=()=>this.panel.close();
  el('language').onclick=switchLanguage;
  el('visit').onclick=()=>{this.panel.close();this.visit()};
  this.panel.querySelectorAll<HTMLButtonElement>('[data-life]').forEach(b=>b.onclick=()=>this.select(b.dataset.life!));
  const gu=el<HTMLSelectElement>('life-gu');
  this.city.data.districts.forEach((name,i)=>gu.add(new Option(translate(name),String(i))));
  gu.onchange=()=>this.populate(+gu.value);
  el<HTMLSelectElement>('life-route').onchange=e=>this.choose(+(e.target as HTMLSelectElement).value);
 }
 private select(tab:string){
  this.tab=tab;
  for(const key of ['market','traffic','bus'])el('tab-'+key).hidden=key!==tab;
  this.panel.querySelectorAll<HTMLButtonElement>('[data-life]').forEach(b=>b.classList.toggle('chosen',b.dataset.life===tab));
  if(tab==='bus'){
   const p=this.loc,stop=nearest(this.city.buses.stops,s=>Math.hypot(s[2]-p.x,s[3]-p.z));
   this.populate(this.gu<0?stop?.[4]??12:this.gu);
   if(!this.paths&&!this.loading){
    this.loading=true;void dataset('paths').then(a=>{this.paths=a;this.draw()}).catch(()=>{}).finally(()=>this.loading=false);
   }
  }
  this.display();
 }
 private populate(gu:number){
  const m=this.city,list=el<HTMLSelectElement>('life-route'),p=this.loc;
  el<HTMLSelectElement>('life-gu').value=String(gu);
  const available=new Map<Service,number>();
  for(const s of m.buses.stops)if(s[4]===gu)for(const line of m.atStop.get(s[0])??[]){
   const d=Math.hypot(s[2]-p.x,s[3]-p.z)+(serviceWindow(line[0],m.now)?.running?0:50000);
   available.set(line,Math.min(available.get(line)??Infinity,d));
  }
  list.replaceChildren();
  const rows=[...available.keys()].sort((a,b)=>a[1].localeCompare(b[1],'ko',{numeric:true}));
  for(const [id,name] of rows)list.add(new Option(name,String(id)));
  const line=this.gu===gu&&this.line&&available.has(this.line)?this.line:nearest(rows,l=>available.get(l)!);
  this.gu=gu;if(line)this.choose(line[0]);
 }
 private choose(id:number){
  if(this.line?.[0]!==id){this.positions=[];this.routePath=undefined}
  const line=this.city.services.get(id)!;this.line=line;
  el<HTMLSelectElement>('life-route').value=String(id);
  const stops=el('bus-stops');stops.replaceChildren();
  const names:string[]=[];
  for(const [,sid] of line[2]){
   const s=this.city.stops.get(sid);if(!s)continue;
   const item=document.createElement('li');item.textContent=s[1]+(s[5]>0?' · '+String(s[5]).padStart(5,'0'):'');
   names.push(s[1]);stops.append(item);
  }
  el('stop-count').textContent=names.length+this.say(' scheduled calls','개 정류장');
  el('bus-title').textContent=line[1]+'  ·  '+names[0]+' → '+names[names.length-1];
  this.display();
 }
 private draw(){
  const line=this.line;if(!line)return;
  const visible=el<HTMLCanvasElement>('line-map'),screen=visible.getContext('2d')!;
  const canvas=this.base?.canvas??document.createElement('canvas'),ctx=canvas.getContext('2d')!;
  const index=this.city.buses.lines.indexOf(line);

  const pts=line[2].flatMap(([,sid])=>{const s=this.city.stops.get(sid);return s?[[s[2],s[3]]]:[]});
  const a=pts.map(p=>p[0]),b=pts.map(p=>p[1]),x=Math.min(...a),z=Math.min(...b),w=Math.max(...a)-x,h=Math.max(...b)-z;
  const scale=Math.min(885/(w||1),390/(h||1));
  const xx=(n:number)=>480+(n-x-w/2)*scale,zz=(n:number)=>228+(n-z-h/2)*scale;
  const dot=(u:number,v:number,r:number,c:string,target=ctx)=>{
   target.beginPath();target.arc(xx(u),zz(v),r,0,2*Math.PI);
   target.fillStyle=c;target.fill();target.lineWidth=2;target.strokeStyle='#102f39';target.stroke();
  };
  if(this.base?.line!==line||this.base.ready!==!!this.paths){
  canvas.width=960;canvas.height=456;
  this.base={line,canvas,ready:!!this.paths};
  const rows=this.paths?.filter(q=>q[0]===index)??[];
  ctx.fillStyle='#102f39';ctx.fillRect(0,0,960,456);
  ctx.strokeStyle='#1d414a';ctx.lineWidth=1;
  for(let i=0;i<960;i+=50){ctx.beginPath();ctx.moveTo(i,0);ctx.lineTo(i,456);ctx.moveTo(0,i);ctx.lineTo(960,i);ctx.stroke()}
  function shape(points:number[][],paint:string,width=0){
   ctx.beginPath();for(const [u,v] of points)ctx.lineTo(xx(u),zz(v));
   if(width){ctx.lineWidth=width;ctx.strokeStyle=paint;ctx.stroke()}
   else {ctx.fillStyle=paint;ctx.fill()}
  }
  for(const q of this.atlas.areas)shape(q.ring,q.kind==='water'?'#18658a':'#144739');
  for(const q of this.atlas.roads)if(q.kind!=='tertiary')shape(q.points,'#42606b',1.35);
  for(const q of this.atlas.districts){
   shape(q.ring,'#85b3b855',1.4);
   const u=xx(q.center[0]),v=zz(q.center[1]);
   if(u>0&&u<935&&v>25&&v<430){
    ctx.fillStyle='#c7dddd';ctx.font='bold 18px sans-serif';ctx.fillText(translate(q.name),u-32,v);
   }
  }
  ctx.strokeStyle='#55cfff';ctx.lineWidth=5;
  this.routePath=new Path2D();
  for(const [,,xy] of rows){
   this.routePath.moveTo(xy[0]*.1,xy[1]*.1);
   for(let i=2;i<xy.length;i+=2)this.routePath.lineTo(xy[i]*.1,xy[i+1]*.1);
   ctx.beginPath();for(let i=0;i<xy.length;i+=2)ctx.lineTo(xx(xy[i]*.1),zz(xy[i+1]*.1));ctx.stroke();
  }

  for(const [u,v] of pts)dot(u,v,4,'#c2ffed');

  ctx.fillStyle='white';ctx.font='bold 22px sans-serif';ctx.fillText('↑ N',22,36);
  const unit=w>5000?1000:250;
  if(scale*unit<600){ctx.fillText(unit+' m',20,426);ctx.fillRect(20,435,unit*scale,3)}
  }
  screen.drawImage(canvas,0,0);
  for(const [u,v] of this.positions)dot(u,v,10,'#ff825d',screen);
  const me=this.loc;
  if(xx(me.x)>10&&xx(me.x)<950&&zz(me.z)>10&&zz(me.z)<446){
   dot(me.x,me.z,12,'white',screen);dot(me.x,me.z,6,'#1764bd',screen);
  }
 }
 drawTransit(ctx:CanvasRenderingContext2D){
  if(!this.pinned||!this.line)return;
  ctx.save();
  if(this.routePath){
   ctx.strokeStyle='#b44028';ctx.lineWidth=9;
   ctx.stroke(this.routePath);
  }
  const now=Date.now();
  for(const [x,z,stamp] of this.positions){
   if(stamp>now||now-stamp>=90000)continue;
   ctx.beginPath();ctx.arc(x,z,20,0,Math.PI*2);
   ctx.fillStyle='#ff7043';ctx.fill();ctx.lineWidth=6;ctx.strokeStyle='#41242a';ctx.stroke();
  }
  ctx.restore();
 }
 private request<T extends {id:number}>(kind:string,id:number,delay:number,accept:(q:T)=>void){
  if((!hosted&&!local)||document.hidden||Date.now()<(this.next.get(kind)??0))return;
  this.next.set(kind,Date.now()+delay);
  const url=hosted?'/api/observations?kind='+kind+'&id='+id:'/field/'+kind+'/'+id;
  void fetch(url,{cache:'no-store',signal:AbortSignal.timeout(26000)})
   .then(r=>r.ok?r.json():null).then(q=>{if(q?.id===id)accept(q)}).catch(()=>{});
 }
 update(p:Point){
  const now=Date.now();
  if(now-this.last<500)return;
  this.last=now;this.loc={...p};
  const m=this.city;m.clock(now);
  if(this.revision!==m.revision){this.refresh();this.revision=m.revision}
  if(hosted){
   this.road=byLink.get(m.nearestProfile(p));
   if(this.road&&(this.detail?.id!==this.road.code||this.roadDue<=now)){
    this.request<NonNullable<typeof this.detail>>('axis',this.road.code,12000,q=>{
     m.clock(Date.now());m.ingestRoad(q.received,q.rows);
     if(this.road?.code===q.id){this.detail=q;this.roadDue=Date.now()+45000}
    });
   }
  }
  this.zone=nearest(m.data.zones,q=>Math.hypot(q[3]-p.x,q[4]-p.z),1800);
  if(this.zone)this.request<NonNullable<typeof this.speeds>>('road',this.zone[0],80000,q=>{
   m.clock(Date.now());m.ingest(q.stamp,q.rows);if(q.id===this.zone?.[0])this.speeds=q;
  });
  const match=fieldLights.nearby(p.x,p.z);
  this.site=match??nearest(m.data.sites,q=>Math.hypot(q[3]-p.x,q[4]-p.z),320);
  this.applied=!!match;
  if(this.site)this.request<Packet>('signal',this.site[0],9000,q=>{if(this.site?.[0]===q.id)fieldLights.set(q)});
  this.positions=this.positions.filter(row=>now>=row[2]&&now-row[2]<90000);
  if((this.pinned||this.open&&this.tab==='bus')&&this.line)this.request<{id:number;positions:GPS[]}>('bus',this.line[0],21000,q=>{
   if(q.id===this.line?.[0])this.positions=q.positions.filter(r=>Date.now()>=r[2]&&Date.now()-r[2]<90000);
  });
  this.display();
 }
 status(){
  const now=Date.now(),s=this.speeds,l=fieldLights.reading(now);
  const road=this.detail;
  const roadLinks=road&&road.id===this.road?.code&&road.received<=now&&now-road.received<90000?road.rows.length:0;
  return {slot:this.city.slot,links:new Set([...this.city.current.keys(),...this.city.recentRoads.keys()]).size,
   road:this.road?.name,roadLinks,area:this.zone?.[1],areaLinks:s&&s.id===this.zone?.[0]&&s.stamp<=now&&now-s.stamp<600000?s.rows.length:0,
   site:this.site?.[1],matched:this.applied,signal:l&&l.id===this.site?.[0]?l.states.filter(r=>r[2]>now):[],route:this.line?.[1],pinned:this.pinned,positions:this.positions.length};
 }
 private display(){
  const s=this.status(),now=Date.now(),t=this.say;
  const phases=s.signal.map(([d,v,end])=>['N/S','NE/SW','E/W','SE/NW'][d]+' '+[t('Red','적색'),t('Amber','황색'),t('Green','녹색')][v]+' '+Math.ceil((end-now)/1000)+t('s','초')).join('  ·  ');
  const tag=el('mini-line');
  tag.textContent=this.pinned&&this.line?'● '+this.line[1]+(s.positions?' GPS':''):'N ↑';
  tag.classList.toggle('tracking',this.pinned);
  const chip=el('signal-feed');
  chip.hidden=!phases||!s.matched;
  if(!chip.hidden)chip.textContent=s.site+'  ·  '+phases;
  if(!this.open)return;
  if(this.tab==='traffic'){
   el('road-time').textContent=date(now)+' KST   /   '+(s.areaLinks||s.roadLinks?t('Recent observations','최근 관측'):t('Historical patterns','과거 통계'));
   const area=s.areaLinks?s.area+' · '+date(this.speeds!.stamp)+' KST · '+s.areaLinks+t(' road links','개 구간')+' · '+this.speeds!.source:
    '';
   const road=s.roadLinks?'TOPIS · '+s.road+' · '+s.roadLinks+t(' links · fetched ','개 구간 · 조회 ')+date(this.detail!.received)+' KST':'';
   el('road-data').textContent=[road,area].filter(Boolean).join('  /  ')||
    t('No fresh speed readings for this area.','이 지역의 최신 속도 정보가 없습니다.');
   const grid=el('speed-grid'),m=this.city;
   const sample=s.roadLinks?this.detail!.rows:s.areaLinks?this.speeds!.rows:[];
   const comparable=sample.flatMap(([id,k])=>{
    const index=m.index.get(id);
    if(index===undefined)return [];
    const typical=m.speeds[index*576+m.slot]*.5;
    return typical?[[k,typical]]:[];
   });
   grid.replaceChildren();
   if(comparable.length)for(const [i,label] of [t('Observed mean','평균 관측 속도'),t('Typical · same links','동일 구간 평시 속도')].entries()){
    const item=document.createElement('div');item.textContent=label;
    const value=document.createElement('b');value.textContent=(comparable.reduce((v,r)=>v+r[i],0)/comparable.length).toFixed(1)+' km/h';
    item.append(value);grid.append(item);
   }
   el('junction').textContent=s.site??t('No nearby controller','근처 신호기 없음');
   el('phase').textContent=phases?'C-ITS · '+phases+' · '+(s.matched?t('Matched junction','연동 교차로'):t('Monitor only','조회 전용')):t('Simulated signals','모의 신호');
  }
  if(this.tab==='bus'&&this.line){
   const a=serviceWindow(this.line[0],now);
   el('hours').textContent=a&&a.start>=0&&a.end>=0&&a.start!==a.end?
    a.type+' · '+hhmm(a.start)+' – '+hhmm(a.end)+' KST'+(a.gap?' · ~'+a.gap+t(' min','분'):'')+(a.running?'':t(' · Outside service',' · 운행 시간 외')):t('No schedule for this day','오늘의 운행 정보 없음');
   el('bus-status').textContent=this.positions.length?'TOPIS · '+this.positions.length+t(' recent positions','대 관측')+' · '+date(Math.max(...this.positions.map(q=>q[2])))+' KST':t('No fresh GPS reports. Showing mapped stops.','최신 GPS 정보가 없어 정류장만 표시합니다.');
   this.draw();
  }
 }
}
