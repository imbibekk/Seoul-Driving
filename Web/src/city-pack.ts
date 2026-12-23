import type {TileData} from './streaming';
/**
 * Compact city packages. A tile holds the mapped records themselves (footprints, heights, roads, areas, trees, lot edges), not meshes: workers build those.
 * Layout before gzip: "SDC1", u32 header length, JSON header, then byte columns. Numbers are whole hundredths, delta and zigzag coded as varints.
 * Any value that hundredths cannot hold exactly is listed separately as a double, so unpacking returns the source records bit for bit.
 */
export const PACK_VERSION=1;
type Num=number[];
class Out{
 private b=new Uint8Array(1<<16);n=0;
 byte(v:number){if(this.n===this.b.length){const c=new Uint8Array(this.b.length*2);c.set(this.b);this.b=c;}this.b[this.n++]=v;}
 uint(v:number){while(v>=128){this.byte(v%128+128);v=Math.floor(v/128);}this.byte(v);}
 int(v:number){this.uint(v<0?-v*2-1:v*2);}
 done(){return this.b.slice(0,this.n);}
}
class In{
 at=0;constructor(private b:Uint8Array){}
 uint(){let v=this.b[this.at++];if(v<128)return v;v-=128;let m=128;for(;;){const c=this.b[this.at++];if(c<128)return v+c*m;v+=(c-128)*m;m*=128;}}
 int(){const v=this.uint();return v%2?-(v+1)/2:v/2;}
}
const exact=(v:number)=>Math.round(v*100)/100===v&&!Object.is(v,-0)&&Math.abs(v)<4e13;
type Column={name:string;bytes:Uint8Array};/** Position and value; JSON has no negative zero, so null stands for it. */
type Rare={[column:string]:[number[],(number|null)[]]};
export type PackHeader={v:number;key:string;bounds:number[];columns:[string,number][];strings:number;rare:Rare;extra:Record<string,[number,Record<string,unknown>][]>;fields:string[]};
/** Each number is stored as the difference from the one `stride` places earlier. */
function numbers(name:string,v:Num,stride:number,rare:Rare):Column{const o=new Out(),q:number[]=[];v.forEach((x,i)=>{let k=Math.round(x*100);if(!exact(x)){(rare[name]??=[[],[]])[0].push(i);rare[name][1].push(Object.is(x,-0)?null:x);if(!Number.isFinite(k))k=0;}q.push(k);o.int(k-(i>=stride?q[i-stride]:0));});return {name,bytes:o.done()};}
const whole=(name:string,v:Num):Column=>{const o=new Out();for(const x of v)o.uint(x);return {name,bytes:o.done()};};
const steps=(name:string,v:Num):Column=>{const o=new Out();let last=0;for(const x of v){o.int(x-last);last=x;}return {name,bytes:o.done()};};
const BUILDING=['name','en','complex','type','color','structure','roof'] as const,ROAD=['name','kind'] as const,AREA=['name','kind'] as const;
const KNOWN={buildings:new Set<string>([...BUILDING,'id','height','heightKnown','palace','overpass','year','floors','ring','holes']),roads:new Set<string>([...ROAD,'id','width','oneway','bridge','layer','lanes','maxspeed','points']),areas:new Set<string>([...AREA,'id','ring','holes'])};
type Row=Record<string,any>;
export function packTile(tile:TileData,edges:[number,number,number[]][]=[]):Uint8Array{
 const strings=new Map<string,number>(),columns:Column[]=[],rare:Rare={},extra:PackHeader['extra']={},t=tile as unknown as Row;
 const word=(s:string|undefined)=>{if(s===undefined)return 0;let i=strings.get(s);if(i===undefined)strings.set(s,i=strings.size+1);return i;};
 const add=(...c:Column[])=>columns.push(...c);
 /** Rings: point counts, then the points. A ring starts from the first point of the ring before it. */
 const lines=(name:string,all:number[][][])=>{const flat:number[]=[],o=new Out();let sx=0,sz=0;const exc=(i:number,x:number)=>{(rare[name]??=[[],[]])[0].push(i);rare[name][1].push(Object.is(x,-0)?null:x);};
  for(const ring of all){let px=sx,pz=sz;ring.forEach((p,i)=>{if(p.length!==2)throw Error('Point with '+p.length+' numbers in '+tile.key);const x=Math.round(p[0]*100),z=Math.round(p[1]*100);if(!exact(p[0]))exc(flat.length,p[0]);if(!exact(p[1]))exc(flat.length+1,p[1]);flat.push(x,z);o.int(x-px);o.int(z-pz);px=x;pz=z;if(!i){sx=x;sz=z;}});}
  add(whole(name+'.n',all.map(r=>r.length)),{name,bytes:o.done()});};
 const optional=(name:string,rows:Row[],key:string)=>add(numbers(name+'.'+key,rows.map(r=>r[key]??0),1,rare),whole(name+'.'+key+'?',rows.map(r=>r[key]===undefined?0:1)));
 const rest=(name:'buildings'|'roads'|'areas',rows:Row[])=>rows.forEach((r,i)=>{const more=Object.entries(r).filter(([k])=>!KNOWN[name].has(k));if(more.length)(extra[name]??=[]).push([i,Object.fromEntries(more)]);});
 const words=(name:string,rows:Row[],keys:readonly string[])=>{for(const k of keys)add(whole(name+'.'+k,rows.map(r=>word(r[k]))));};
 const B=t.buildings as Row[],ids=B.map(b=>/^([a-z]+)(0|[1-9]\d{0,14})-(0|[1-9]\d{0,8})$/.exec(b.id));
 add(whole('b.source',B.map((b,i)=>word(ids[i]?ids[i]![1]:b.id)*2+(ids[i]?1:0))),steps('b.number',ids.map(m=>m?+m[2]:0)),whole('b.part',ids.map(m=>m?+m[3]:0)));
 words('b',B,BUILDING);add(numbers('b.height',B.map(b=>b.height),1,rare),whole('b.flags',B.map(b=>(b.heightKnown?1:0)+(b.palace?2:0)+(b.overpass===undefined?0:b.overpass?4:8))));optional('b',B,'year');optional('b',B,'floors');
 lines('b.ring',B.map(b=>b.ring));add(whole('b.holes',B.map(b=>b.holes===undefined?0:b.holes.length+1)));lines('b.hole',B.flatMap(b=>b.holes??[]));rest('buildings',B);
 const R=t.roads as Row[];add(steps('r.id',R.map(r=>r.id)));words('r',R,ROAD);add(whole('r.flags',R.map(r=>(r.oneway?1:0)+(r.bridge===undefined?0:r.bridge?2:4))));for(const k of ['width','layer','lanes','maxspeed'])optional('r',R,k);lines('r.points',R.map(r=>r.points));rest('roads',R);
 const A=t.areas as Row[];add(steps('a.id',A.map(a=>a.id)));words('a',A,AREA);lines('a.ring',A.map(a=>a.ring));add(whole('a.holes',A.map(a=>a.holes===undefined?0:a.holes.length+1)));lines('a.hole',A.flatMap(a=>a.holes??[]));rest('areas',A);
 const fields:string[]=[];
 for(const k of ['trees','streetTrees','walks','zebras']){const rows=t[k] as number[][]|undefined;if(!rows)continue;fields.push(k);const width=rows[0]?.length??0,even=rows.every(r=>r.length===width);add(whole(k+'.n',even?[width,rows.length]:[0,rows.length,...rows.map(r=>r.length)]),numbers(k,rows.flat(),even?Math.max(1,width):1,rare));}
 add(whole('e.kind',edges.map(e=>e[0])),numbers('e.width',edges.map(e=>e[1]),1,rare));lines('e.points',edges.map(e=>{const p:number[][]=[];for(let i=0;i<e[2].length;i+=2)p.push([e[2][i],e[2][i+1]]);return p;}));
 const unknown=Object.keys(t).filter(k=>!['key','bounds','buildings','roads','areas','trees','streetTrees','walks','zebras'].includes(k));if(unknown.length)throw Error(`Tile ${tile.key} has unknown fields ${unknown}`);
 const text=[...strings.keys()];if(text.some(s=>s.includes('\0')))throw Error('Text contains a separator');const words8=new TextEncoder().encode(text.join('\0'));
 const header:PackHeader={v:PACK_VERSION,key:tile.key,bounds:tile.bounds,columns:columns.map(c=>[c.name,c.bytes.length]),strings:words8.length,rare,extra,fields},head=new TextEncoder().encode(JSON.stringify(header));
 const size=8+head.length+words8.length+columns.reduce((n,c)=>n+c.bytes.length,0),out=new Uint8Array(size);out.set([83,68,67,49]);new DataView(out.buffer).setUint32(4,head.length,true);out.set(head,8);let at=8+head.length;out.set(words8,at);at+=words8.length;for(const c of columns){out.set(c.bytes,at);at+=c.bytes.length;}return out;
}
/** Records of a package, exactly as they were packed. */
export function unpackTile(bytes:Uint8Array):TileData{
 if(bytes[0]!==83||bytes[1]!==68||bytes[2]!==67||bytes[3]!==49)throw Error('Not a city package');
 const size=new DataView(bytes.buffer,bytes.byteOffset).getUint32(4,true),utf=new TextDecoder(),h=JSON.parse(utf.decode(bytes.subarray(8,8+size))) as PackHeader;if(h.v!==PACK_VERSION)throw Error('City package version '+h.v);
 let at=8+size;const text=[undefined,...(h.strings||h.columns.length?utf.decode(bytes.subarray(at,at+h.strings)).split('\0'):[])];at+=h.strings;
 const spans=new Map<string,[number,number]>();for(const [name,length] of h.columns){spans.set(name,[at,at+length]);at+=length;}if(at!==bytes.length)throw Error('City package is cut short');
 const open=(name:string)=>{const s=spans.get(name);if(!s)throw Error('Missing column '+name);return new In(bytes.subarray(...s));};
 const whole=(name:string,n:number)=>{const r=open(name),v=new Array<number>(n);for(let i=0;i<n;i++)v[i]=r.uint();return v;},length=(name:string)=>{const [a,b]=spans.get(name)!;let n=0;for(let i=a;i<b;i++)if(bytes[i]<128)n++;return n;};
 const steps=(name:string,n:number)=>{const r=open(name),v=new Array<number>(n);let last=0;for(let i=0;i<n;i++)v[i]=last+=r.int();return v;};
 const numbers=(name:string,n:number,stride:number)=>{const r=open(name),q=new Float64Array(n),v=new Array<number>(n);for(let i=0;i<n;i++){q[i]=r.int()+(i>=stride?q[i-stride]:0);v[i]=q[i]/100;}const odd=h.rare[name];odd?.[0].forEach((i,k)=>v[i]=odd[1][k]??-0);return v;};
 const lines=(name:string)=>{const total=length(name+'.n'),counts=whole(name+'.n',total),r=open(name),all=new Array<number[][]>(total);let sx=0,sz=0;
  for(let k=0;k<total;k++){const n=counts[k],ring=new Array<number[]>(n);let x=sx,z=sz;for(let i=0;i<n;i++){x+=r.int();z+=r.int();if(!i){sx=x;sz=z;}ring[i]=[x/100,z/100];}all[k]=ring;}
  const odd=h.rare[name];if(odd){let k=0,base=0;odd[0].forEach((i,j)=>{while(i>=base+counts[k]*2)base+=counts[k++]*2;all[k][(i-base)>>1][(i-base)&1]=odd[1][j]??-0;});}return all;};
 const n=length('b.source'),source=whole('b.source',n),number=steps('b.number',n),part=whole('b.part',n),W=BUILDING.map(k=>whole('b.'+k,n)),height=numbers('b.height',n,1),flags=whole('b.flags',n),year=numbers('b.year',n,1),hasYear=whole('b.year?',n),floors=numbers('b.floors',n,1),hasFloors=whole('b.floors?',n),rings=lines('b.ring'),holeCount=whole('b.holes',n),holes=lines('b.hole');
 let hole=0;const buildings=new Array<Row>(n);for(let i=0;i<n;i++){const s=source[i],label=text[s>>1],b:Row={id:s&1?label+String(number[i])+'-'+part[i]:label,height:height[i],heightKnown:(flags[i]&1)===1,palace:(flags[i]&2)===2,ring:rings[i]};
  for(let k=0;k<BUILDING.length;k++)if(W[k][i])b[BUILDING[k]]=text[W[k][i]];if(flags[i]&12)b.overpass=(flags[i]&4)===4;if(hasYear[i])b.year=year[i];if(hasFloors[i])b.floors=floors[i];if(holeCount[i]){b.holes=holes.slice(hole,hole+holeCount[i]-1);hole+=holeCount[i]-1;}buildings[i]=b;}
 const m=length('r.flags'),rid=steps('r.id',m),RW=ROAD.map(k=>whole('r.'+k,m)),rf=whole('r.flags',m),opt=['width','layer','lanes','maxspeed'].map(k=>[k,numbers('r.'+k,m,1),whole('r.'+k+'?',m)] as const),points=lines('r.points');
 const roads=new Array<Row>(m);for(let i=0;i<m;i++){const r:Row={id:rid[i],oneway:(rf[i]&1)===1,points:points[i]};ROAD.forEach((k,j)=>{if(RW[j][i])r[k]=text[RW[j][i]];});if(rf[i]&6)r.bridge=(rf[i]&2)===2;for(const [k,v,has] of opt)if(has[i])r[k]=v[i];roads[i]=r;}
 const an=length('a.holes'),aid=steps('a.id',an),AW=AREA.map(k=>whole('a.'+k,an)),aring=lines('a.ring'),ah=whole('a.holes',an),ahole=lines('a.hole');hole=0;
 const areas=new Array<Row>(an);for(let i=0;i<an;i++){const a:Row={id:aid[i],ring:aring[i]};AREA.forEach((k,j)=>{if(AW[j][i])a[k]=text[AW[j][i]];});if(ah[i]){a.holes=ahole.slice(hole,hole+ah[i]-1);hole+=ah[i]-1;}areas[i]=a;}
 const sets:Row={buildings,roads,areas};for(const [name,rows] of Object.entries(h.extra))for(const [i,more] of rows)Object.assign(sets[name][i],more);
 const tile:Row={key:h.key,bounds:h.bounds,buildings,roads,areas};
 for(const k of h.fields){const c=whole(k+'.n',length(k+'.n')),sizes=c[0]?null:c.slice(2),count=c[1],total=sizes?sizes.reduce((a,b)=>a+b,0):c[0]*count,flat=numbers(k,total,Math.max(1,c[0])),rows=new Array<number[]>(count);let o=0;for(let i=0;i<count;i++){const w=sizes?sizes[i]:c[0];rows[i]=flat.slice(o,o+=w);}tile[k]=rows;}
 const en=length('e.kind'),kind=whole('e.kind',en),width=numbers('e.width',en,1),ep=lines('e.points');if(en)tile.edges=kind.map((k,i)=>[k,width[i],ep[i].flat()]);
 return tile as unknown as TileData;
}
/** Unzips with the browser's own decoder, or with a small one where that is missing. */
export async function inflate(zipped:ArrayBuffer|Uint8Array<ArrayBuffer>):Promise<Uint8Array>{
 const bytes=zipped instanceof Uint8Array?zipped:new Uint8Array(zipped);if(bytes[0]!==31||bytes[1]!==139)return bytes;// A host may already have unzipped it.
 if(typeof DecompressionStream!=='undefined')return new Uint8Array(await new Response(new Blob([bytes]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer());
 return (await import('three/addons/libs/fflate.module.js')).gunzipSync(bytes);
}
