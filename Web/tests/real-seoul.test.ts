import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync,readdirSync} from 'node:fs';
import {replacementHeights} from '../src/landmarks';
// Quantitative comparison with real Seoul: published structural heights (CTBUH / operators) and summit elevations (National Geographic Information Institute).
const tiles=readdirSync(new URL('../public/data/seoul/',import.meta.url)).filter(f=>/^-?\d+_-?\d+\.json$/.test(f));
const buildings:{name:string;height:number}[]=[];for(const f of tiles)for(const b of JSON.parse(readFileSync(new URL(`../public/data/seoul/${f}`,import.meta.url),'utf8')).buildings)if(b.height>=150)buildings.push(b);
test('the skyline matches published tower heights within 5 %',()=>{
 const published:[string,number][]=[['파크원 타워1',333],['Three IFC',284],['목동 하이페리온 A',256],['NH금융타워(타워2)',256],['전경련회관',245],['트레이드타워',228],['강남파이낸스센터',206]];
 for(const [name,real] of published){const b=buildings.find(x=>x.name===name);assert.ok(b,`${name} is mapped`);assert.ok(Math.abs(b!.height-real)/real<.05,`${name}: ${b!.height} m vs ${real} m`);}
 assert.equal(replacementHeights['w914963586-0'],555,'Lotte World Tower');assert.ok(Math.abs(replacementHeights['w64989671-0']-249)/249<.05,'63 Building');
 assert.ok(buildings.length>80,'Seoul has a dense high-rise skyline');
});
test('mountain summits match their surveyed elevations within 1 %',()=>{
 const t=JSON.parse(readFileSync(new URL('../public/data/seoul/terrain.json',import.meta.url),'utf8'));const SX=111320*Math.cos(37.574*Math.PI/180);
 const peak=(lat:number,lon:number)=>{const x=(lon-126.977)*SX,z=-(lat-37.574)*111320;let best=-Infinity;for(let j=0;j<t.rows;j++){const zz=t.z0+j*t.step;if(Math.abs(zz-z)>600)continue;for(let i=0;i<t.cols;i++){const xx=t.x0+i*t.step;if(Math.abs(xx-x)<=600)best=Math.max(best,t.values[j*t.cols+i]);}}return best;};
 for(const [name,lat,lon,real] of [['Bugaksan',37.5933,126.9735,342],['Inwangsan',37.5847,126.9578,338],['Namsan',37.5512,126.9882,270.85],['Baegundae',37.6588,126.9779,836],['Gwanaksan',37.4447,126.9638,632],['Dobongsan Jaunbong',37.6997,127.0157,740],['Suraksan',37.6983,127.0817,638]] as [string,number,number,number][]){
  const h=peak(lat,lon);assert.ok(Math.abs(h-real)/real<.01,`${name}: ${h} m vs ${real} m`);}
});
import {facadeProfile} from '../src/facade-profile';
test('Gangnam offices read as glass curtain wall, as in Teheran-ro photographs, while apartments stay residential',()=>{
 const offices:any[]=[],flats:any[]=[];for(const k of ['5_8','6_8','7_7','6_7','7_8'])for(const b of JSON.parse(readFileSync(new URL(`../public/data/seoul/${k}.json`,import.meta.url),'utf8')).buildings){if(b.height>35&&['office','commercial'].includes(b.type))offices.push(b);if(b.type==='apartments'&&b.height>35)flats.push(b);}
 const glass=offices.filter(b=>facadeProfile(b).family==='curtain').length/offices.length;assert.ok(glass>.6&&glass<.95,String(glass));
 assert.ok(flats.every(b=>facadeProfile(b).family==='residential'));
});
test('downtown streets sit at street level, not on SRTM rooftops, while park hills keep their height',()=>{
 const t=JSON.parse(readFileSync(new URL('../public/data/seoul/terrain.json',import.meta.url),'utf8'));const SX=111320*Math.cos(37.574*Math.PI/180);
 const at=(lat:number,lon:number)=>{const i=Math.round(((lon-126.977)*SX-t.x0)/t.step),j=Math.round((-(lat-37.574)*111320-t.z0)/t.step);return t.values[j*t.cols+i];};
 const top=(lat:number,lon:number)=>{let m=-Infinity;for(let dj=-5;dj<=5;dj++)for(let di=-5;di<=5;di++){const i=Math.round(((lon-126.977)*SX-t.x0)/t.step)+di,j=Math.round((-(lat-37.574)*111320-t.z0)/t.step)+dj;m=Math.max(m,t.values[j*t.cols+i]);}return m;};
 assert.ok(at(37.5620,126.9760)<50,`Sejong-daero by Sungnyemun: ${at(37.5620,126.9760)} m (street ≈30 m; the radar surface read 71 m)`);
 assert.ok(at(37.5116,127.0595)<40,`COEX, Samseong: ${at(37.5116,127.0595)} m`);
 assert.ok(top(37.5803,127.0074)>105,`Naksan keeps its hill: ${top(37.5803,127.0074)} m`);assert.ok(top(37.5513,127.0315)>90,`Eungbongsan: ${top(37.5513,127.0315)} m`);
});
import {isHanok,isElevatedStation,buildingStyle,roofColor} from '../src/city';
test('the building register drives hanok, brick walls and roof colours',()=>{
 const m=JSON.parse(readFileSync(new URL('../public/data/seoul/manifest.json',import.meta.url),'utf8'));assert.match(m.buildingSource.licence,/KOGL Type 1/);
 const all:any[]=[];for(const k of ['1_0','0_-1','-7_2'])all.push(...JSON.parse(readFileSync(new URL(`../public/data/seoul/${k}.json`,import.meta.url),'utf8')).buildings);
 const withStruct=all.filter(b=>b.structure).length/all.length;assert.ok(withStruct>.6,`structure known for ${withStruct}`);
 // Ikseon-dong / Jongno hanok alleys: hundreds of pre-1975 wood-built houses in tile 1_0.
 const hanok=all.filter(isHanok).length;assert.ok(hanok>500,`hanok ${hanok}`);
 assert.equal(buildingStyle({id:1,name:'',en:'',ring:[],height:9,heightKnown:true,palace:false,type:'house',structure:'brick',year:1984}),0,'brick house → brick');
 assert.equal(buildingStyle({id:1,name:'',en:'',ring:[],height:80,heightKnown:true,palace:false,type:'retail',structure:'steel',year:2010}),4,'steel tower → glass');
 const roofs=new Set(all.slice(0,3000).map(roofColor));assert.ok(roofs.size>=5,'varied roofs');
});
import {complexLabel} from '../src/apartment-numbers';
test('apartment towers carry their register complex name, as painted on Seoul façades',()=>{
 assert.equal(complexLabel('대치삼성아파트'),'대치삼성');assert.equal(complexLabel('국제아파트(1동)'),'국제');assert.equal(complexLabel(''),null);
 let towers=0,named=0;for(const k of ['7_8','6_8','-7_2','3_-6'])for(const b of JSON.parse(readFileSync(new URL(`../public/data/seoul/${k}.json`,import.meta.url),'utf8')).buildings)if(b.type==='apartments'&&b.height>=25){towers++;if(complexLabel(b.complex))named++;}
 assert.ok(named/towers>.4,`${named}/${towers} towers named`);
});
import {wallTint} from '../src/city';
test('blocks of one apartment complex share a paint scheme; older buildings read weathered',()=>{
 const base={name:'',en:'',ring:[],height:60,heightKnown:true,palace:false,type:'apartments',complex:'역삼아이파크',year:2006};
 assert.deepEqual(wallTint({...base,id:1} as any,1).map(v=>+v.toFixed(1)),wallTint({...base,id:1} as any,1).map(v=>+v.toFixed(1)));
 const a=wallTint({...base,id:11} as any,1),b=wallTint({...base,id:12} as any,1);assert.ok(Math.abs(a[0]/a[2]-b[0]/b[2])<.02,'same complex, same hue');
 const old=wallTint({...base,id:3,type:'house',year:1975} as any,0),neu=wallTint({...base,id:3,type:'house',year:2018} as any,0);assert.ok(old[1]<neu[1],'1975 darker than 2018');
 assert.deepEqual(wallTint({...base,id:5} as any,4),[1,1,1],'glass untinted');
});
import {facadeGeometry} from '../src/city';
test('façade window rows equal the registered storey count',()=>{
 let checked=0,match=0;for(const b of JSON.parse(readFileSync(new URL('../public/data/seoul/6_8.json',import.meta.url),'utf8')).buildings){if(!b.floors||b.floors<3||b.height/b.floors<2.4||b.height/b.floors>6)continue;
  const uv=facadeGeometry(b.ring,b.height,b.floors).getAttribute('uv');let rows=0;for(let i=0;i<uv.count;i++)rows=Math.max(rows,uv.getY(i));checked++;if(rows===b.floors)match++;}
 assert.ok(checked>500,`checked ${checked}`);assert.equal(match,checked,`${match}/${checked} façades have one window row per registered storey`);
 const tower=facadeGeometry([[0,0],[30,0],[30,12],[0,12]],48.75,15).getAttribute('uv');let r=0;for(let i=0;i<tower.count;i++)r=Math.max(r,tower.getY(i));assert.equal(r,15,'15-storey, 48.75 m tower: 15 rows (height alone would give 14)');
});
test('aerial photos confirm hanok: Bukchon reads as clay tile, villa districts do not',()=>{
 const share=(a:number,c:number,d:number,e:number)=>{let t=0,n=0;for(const f of tiles)for(const b of JSON.parse(readFileSync(new URL(`../public/data/seoul/${f}`,import.meta.url),'utf8')).buildings){if(!b.roof)continue;const [x,z]=b.ring[0];if(x>a&&x<d&&z>c&&z<e){n++;if(b.roof==='tile')t++;}}return {t,n};};
 const buk=share(450,-1300,850,-950);assert.ok(buk.n>150&&buk.t/buk.n>.8,`Bukchon ${buk.t}/${buk.n}`);
 const eun=share(-3700,-7900,-3100,-7300);assert.ok(eun.t/eun.n>.8,`Eunpyeong Hanok Village ${eun.t}/${eun.n}`);
 assert.ok(isHanok({id:1,name:'',en:'',ring:[[0,0],[9,0],[9,9]],height:4,heightKnown:true,palace:false,type:'house',structure:'wood',roof:'other'} as any)===false,'a wood house under a coated roof is not drawn as hanok');
});
test('trees stand where the aerial photo shows canopy, not on buildings',()=>{
 const d=JSON.parse(readFileSync(new URL('../public/data/seoul/-7_2.json',import.meta.url),'utf8'));assert.ok(d.trees.length>300,`Mangwon trees ${d.trees.length}`);
 const inside=(p:number[],r:number[][])=>{let c=false;for(let i=0,j=r.length-1;i<r.length;j=i++)if((r[i][1]>p[1])!==(r[j][1]>p[1])&&p[0]<(r[j][0]-r[i][0])*(p[1]-r[i][1])/(r[j][1]-r[i][1])+r[i][0])c=!c;return c;};
 const onRoof=d.trees.slice(0,200).filter((t:number[])=>d.buildings.some((b:any)=>inside(t,b.ring))).length;assert.ok(onRoof<4,`${onRoof}/200 trees inside a footprint`);
});
test('street trees, crosswalks and bus stops come from Seoul registers',()=>{
 const m=JSON.parse(readFileSync(new URL('../public/data/seoul/manifest.json',import.meta.url),'utf8'));assert.ok(m.streetTreeSource.trees>280000);
 const d=JSON.parse(readFileSync(new URL('../public/data/seoul/5_7.json',import.meta.url),'utf8'));const sp=new Set(d.streetTrees.map((t:number[])=>t[2]));assert.ok(d.streetTrees.length>500&&sp.has(0)&&sp.size>=4,`Gangnam street trees ${d.streetTrees.length}, species ${[...sp]}`);
 const f=JSON.parse(readFileSync(new URL('../public/data/seoul-street-features.json',import.meta.url),'utf8'));const cross=f.filter((r:any[])=>r[1]==='crossing').length,stops=f.filter((r:any[])=>r[1]==='bus_stop').length;
 assert.ok(cross>40000&&stops>11000,`${cross} crosswalks, ${stops} stops`);assert.equal(f.filter((r:any[])=>r[1]==='bus_stop'&&Math.hypot(r[2]-36.73,r[3]-186.91)<32).length,1,'one registered KT stop and no duplicate pole');
});
test('arterials carry registered lanes and speed limits (국가표준노드링크)',()=>{
 const seen:Record<string,number[][]>={};for(const f of tiles)for(const r of JSON.parse(readFileSync(new URL(`../public/data/seoul/${f}`,import.meta.url),'utf8')).roads)if(r.lanes&&['올림픽대로','강남대로','테헤란로'].includes(r.name))(seen[r.name]??=[]).push([r.lanes,r.maxspeed]);
 const mode=(n:string,i:number)=>{const c:Record<number,number>={};for(const v of seen[n])c[v[i]]=(c[v[i]]||0)+1;return +Object.entries(c).sort((a,b)=>b[1]-a[1])[0][0];};
 assert.equal(mode('올림픽대로',1),80);assert.equal(mode('강남대로',1),50);assert.equal(mode('테헤란로',0),4);
});
test('mid-rise commercial blocks with generic types are never given residential brick',()=>{
 for(let id=1;id<60;id++)for(const year of [1978,1992,2008]){const b={id,name:'',en:'',ring:[],height:33,heightKnown:true,palace:false,type:'yes',structure:'rc',year};
  assert.notEqual(buildingStyle(b),0);assert.notEqual(buildingStyle(b),1);assert.notEqual(facadeProfile(b).family,'brick');assert.notEqual(facadeProfile(b).family,'residential');}
});
test('Seongsu-dong low and mid-rise buildings read as red brick, as in photographs of the quarter',()=>{
 const all:any[]=[];for(const k of ['6_2','6_3','7_2','7_3'])try{all.push(...JSON.parse(readFileSync(new URL(`../public/data/seoul/${k}.json`,import.meta.url),'utf8')).buildings);}catch{}
 const s=all.filter(b=>b.height<=30&&!['apartments','residential'].includes(b.type)&&(()=>{const n=b.ring.length;const x=b.ring.reduce((a:number,p:number[])=>a+p[0]/n,0),z=b.ring.reduce((a:number,p:number[])=>a+p[1]/n,0);return x>6300&&x<7700&&z>2700&&z<3700;})());
 assert.ok(s.length>50,String(s.length));assert.ok(s.every(b=>facadeProfile(b).brickFace));
});
test('Eunpyeong Hanok Village two-storey hanok (built 2010s, 8–11 m) are drawn as hanok',()=>{
 const d=JSON.parse(readFileSync(new URL('../public/data/seoul/-4_-8.json',import.meta.url),'utf8'));
 const wood=d.buildings.filter((b:any)=>b.structure==='wood');assert.ok(wood.filter((b:any)=>isHanok(b)).length>=60,String(wood.filter((b:any)=>isHanok(b)).length));
});
test('Konkuk Univ. station straddles Achasan-ro and is drawn as an elevated deck, not a solid block',()=>{
 const d=JSON.parse(readFileSync(new URL('../public/data/seoul/8_3.json',import.meta.url),'utf8'));
 const st=d.buildings.find((b:any)=>b.name==='건대입구');assert.ok(st&&isElevatedStation(st,d.roads));
 assert.ok(!d.buildings.filter((b:any)=>b.type==='retail').some((b:any)=>isElevatedStation(b,d.roads)));
});

test('Dogok-ro construction stays behind the carriageway and cycleways retain their own mapped widths',()=>{
 const tile=JSON.parse(readFileSync(new URL('../public/data/seoul/7_8.json',import.meta.url),'utf8'));
 const road=tile.roads.find((r:any)=>r.id===218971536);
 assert.equal(road.lanes,6);
 for(const id of [1456501659,1456501665]){
  const path=tile.roads.find((r:any)=>r.id===id);
  assert.equal(path.kind,'cycleway');assert.ok(path.width<3);assert.equal(path.lanes,undefined);
 }
 const site=tile.buildings.find((b:any)=>b.id==='w1456494787-0');
 assert.ok(site.fenceLines.length>0);
 for(const line of site.fenceLines)for(const [x,z] of line){
  for(let i=1;i<road.points.length;i++){
   const [ax,az]=road.points[i-1],[bx,bz]=road.points[i],dx=bx-ax,dz=bz-az;
   const t=Math.max(0,Math.min(1,((x-ax)*dx+(z-az)*dz)/(dx*dx+dz*dz)));
   assert.ok(Math.hypot(x-ax-dx*t,z-az-dz*t)>road.width/2+1.5);
  }
 }
});
