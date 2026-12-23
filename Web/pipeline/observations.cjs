// Server-only normalizers. Every outbound field is constructed from scratch.
'use strict';
const axes=['nt','ne','et','se','st','sw','wt','nw'];
const phases=new Map([['stop-And-Remain',0],['protected-clearance',1],['permissive-clearance',1],['protected-Movement-Allowed',2]]);
function signal(id,allowed,rows,now){
 if(!Array.isArray(rows)||rows.length!==1||String(rows[0]?.itstId)!==String(id))return null;
 const row=rows[0],stamp=Number(row.trsmUtcTime);
 if(!Number.isSafeInteger(stamp)||now-stamp>12000||stamp-now>1000)return null;
 const open=new Set();
 const legs=axes.map((d,i)=>{
  const label=row[d+'StsgStatNm'];
  if(!label)return null;
  const ticks=Number(row[d+'StsgRmdrCs']),phase=phases.get(label),until=stamp+100*ticks;
  if(phase===undefined||!Number.isInteger(ticks)||ticks<1||ticks>2400||until<=now+200)return [-1,0];
  if(phase>0)open.add(i%4);
  return [phase,until];
 });
 const states=[];
 for(const d of new Set(allowed)){
  if(d<0||d>3)continue;
  const pair=[legs[d],legs[d+4]].filter(Boolean),phase=pair[0]?.[0];
  if(!pair.length||phase<0||pair.some(p=>p[0]!==phase))continue;
  if(phase>0&&(pair.length<2||open.size!==1))continue;
  states.push([d,phase,Math.min(...pair.map(p=>p[1]))]);
 }
 return states.length?{id,stamp,states}:null;
}
function buses(id,rows,now){
 const positions=[],seen=new Set();
 for(const r of rows.slice(0,512)){
  const time=String(r.dataTm),lon=Number(r.gpsX),lat=Number(r.gpsY);
  if(!/^\d{14}$/.test(time)||!(lon>=126.72&&lon<=127.23&&lat>=37.38&&lat<=37.78))continue;
  const stamp=Date.parse(time.replace(/^(....)(..)(..)(..)(..)(..)$/,'$1-$2-$3T$4:$5:$6+09:00'));
  if(!(stamp<=now&&now-stamp<90000))continue;
  const x=+((lon-126.977)*111320*Math.cos(37.574*Math.PI/180)).toFixed(1);
  const z=+((37.574-lat)*111320).toFixed(1),key=x+','+z;
  if(seen.has(key))continue;
  seen.add(key);positions.push([x,z,stamp,String(r.stopFlag)==='1']);
 }
 return positions.length?{id,positions}:null;
}
function speeds(id,name,links,records,now){
 let stamp=0;
 const values=new Map();
 for(const r of records){
  if(r.HOTSPOTNM!==name||!/^\d{4}-\d\d-\d\d \d\d:\d\d(:\d\d)?$/.test(r.ROAD_TRAFFIC_TIME))continue;
  const time=Date.parse(r.ROAD_TRAFFIC_TIME.replace(' ','T')+'+09:00');
  if(!(time<=now&&now-time<600000)||time<stamp)continue;
  if(time>stamp){stamp=time;values.clear()}
  const link=Number(r.LINK_ID),v=Number(r.SPD);
  if(!links.has(link)||!(v>=.1&&v<=160))continue;
  const kph=Math.round(10*v)/10;
  values.set(link,values.has(link)&&values.get(link)!==kph?null:kph);
 }
 const rows=[...values].filter(([,v])=>v!==null);
 return rows.length?{id,stamp,rows,source:'Seoul real-time city map'}:null;
}
module.exports={signal,buses,speeds};

// The TOPIS road popup gives a current speed without a measurement time.
// Label the collection time separately and use a shorter lifetime on the client.
function corridor(id,name,allowed,parts,received){
 const values=new Map();
 for(const [direction,records] of parts)for(const r of records){
  const link=Number(r.linkId),v=Number(r.speed);
  if(String(r.axisCd)!==String(id)||r.axisName!==name||String(r.axisDirDivCd)!==String(direction)||
     !allowed.has(link)||!(v>0&&v<=160))continue;
  values.set(link,values.has(link)&&values.get(link)!==v?null:v);
 }
 const rows=[...values].filter(([,v])=>v!==null);
 return rows.length?{id,received,rows}:null;
}
module.exports.corridor=corridor;
