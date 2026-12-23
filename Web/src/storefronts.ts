import * as T from 'three';
import {inflate} from './city-pack';
// Real storefront names from OpenStreetMap (scripts/build_pois.py). Signs show the mapped business nearest to
// each shopfront bay; unmapped bays keep generic category signs. Brand colours are approximations in text only.
/** x, z, name, category, floor (1 street level, 2+ upper floors, -1 basement, 0 unknown; register 층정보). */
export type Poi=[number,number,string,string,number?];

export class PoiStore{
 private tiles=new Map<string,Poi[]>();private pending=new Map<string,Promise<void>>();private index?:Promise<Set<string>>;revision=0;
 constructor(private base='./data/pois/'){}
 private async rows<R>(name:string):Promise<R>{const r=await fetch(this.base+name+'.bin');return r.ok?JSON.parse(new TextDecoder().decode(await inflate(await r.arrayBuffer()))):[] as R;}
 private available(){return this.index??=this.rows<string[]>('index').then(k=>new Set(k)).catch(()=>new Set<string>());}
 /** Loads POI tiles within ~1 km; resolves true when new data arrived. */
 async ensure(x:number,z:number){const keys=await this.available();let added=false;const jobs:Promise<void>[]=[];
  for(let dx=-1;dx<=1;dx++)for(let dz=-1;dz<=1;dz++){const key=`${Math.floor(x/1000)+dx}_${Math.floor(z/1000)+dz}`;if(!keys.has(key)||this.tiles.has(key))continue;
   if(!this.pending.has(key))this.pending.set(key,this.rows<Poi[]>(key).then(rows=>{this.tiles.set(key,rows);added=true;}).catch(()=>{this.tiles.set(key,[]);}).finally(()=>this.pending.delete(key)));
   jobs.push(this.pending.get(key)!);}
  await Promise.all(jobs);if(added)this.revision++;
  for(const key of [...this.tiles.keys()]){const [i,j]=key.split('_').map(Number);if(Math.abs(i-Math.floor(x/1000))>2||Math.abs(j-Math.floor(z/1000))>2)this.tiles.delete(key);}
  return added;}
 /** Mapped businesses near the given point, nearest first. */
 near(x:number,z:number,radius:number){const out:{poi:Poi;d:number}[]=[];
  for(const [key,rows] of this.tiles){const [i,j]=key.split('_').map(Number);if(x+radius<i*1000||x-radius>(i+1)*1000||z+radius<j*1000||z-radius>(j+1)*1000)continue;
   for(const p of rows){const d=Math.hypot(p[0]-x,p[1]-z);if(d<radius)out.push({poi:p,d});}}
  return out.sort((a,b)=>a.d-b.d).map(o=>o.poi);}
}

type Style={bg:string;fg:string;accent?:string;tag:string};
const BRANDS:[RegExp,Style][]=[
 [/^GS25|지에스25/i,{bg:'#f4f8fb',fg:'#0a7cc1',accent:'#00b3a4',tag:'GS25'}],[/^CU\b|씨유/i,{bg:'#f6f5fb',fg:'#7a3fa0',accent:'#8dc63f',tag:'CU'}],
 [/세븐일레븐|7-?ELEVEN/i,{bg:'#ffffff',fg:'#007a4e',accent:'#ee7623',tag:'7-ELEVEN'}],[/이마트24|emart24/i,{bg:'#ffd200',fg:'#2b2b2b',tag:'emart24'}],
 [/스타벅스|starbucks/i,{bg:'#00704a',fg:'#ffffff',tag:'COFFEE'}],[/이디야|ediya/i,{bg:'#1b2c5c',fg:'#ffffff',tag:'COFFEE'}],[/투썸|twosome/i,{bg:'#2a2a2a',fg:'#d71e3b',tag:'COFFEE'}],[/메가|mega ?coffee|메가MGC/i,{bg:'#ffd400',fg:'#3a2a1c',tag:'COFFEE'}],[/컴포즈|compose/i,{bg:'#ffe100',fg:'#1d1d1b',tag:'COFFEE'}],[/빽다방/i,{bg:'#ffd400',fg:'#1c3f94',tag:'COFFEE'}],
 [/파리바게|paris ?baguette/i,{bg:'#0a2a5e',fg:'#ffffff',tag:'BAKERY'}],[/뚜레쥬르/i,{bg:'#ffffff',fg:'#1f6b3a',tag:'BAKERY'}],
 [/올리브영|olive ?young/i,{bg:'#ffffff',fg:'#9bc92f',accent:'#e5007e',tag:'HEALTH & BEAUTY'}],[/다이소|daiso/i,{bg:'#e60012',fg:'#ffffff',tag:'DAISO'}],
 [/국민은행|KB ?국민|KB ?Kookmin/i,{bg:'#ffbc00',fg:'#60584c',tag:'BANK'}],[/신한/i,{bg:'#0046ff',fg:'#ffffff',tag:'BANK'}],[/우리은행/i,{bg:'#0067ac',fg:'#ffffff',tag:'BANK'}],[/하나은행|KEB/i,{bg:'#008485',fg:'#ffffff',tag:'BANK'}],[/농협|NH/i,{bg:'#ffffff',fg:'#00a651',accent:'#f2b705',tag:'BANK'}],[/기업은행|IBK/i,{bg:'#004b98',fg:'#ffffff',tag:'BANK'}],
 [/맥도날드|mcdonald/i,{bg:'#da291c',fg:'#ffc72c',tag:'FAST FOOD'}],[/롯데리아/i,{bg:'#e2231a',fg:'#ffffff',tag:'FAST FOOD'}],[/버거킹|burger king/i,{bg:'#502314',fg:'#f5ebdc',tag:'FAST FOOD'}],[/BBQ|교촌|BHC|굽네/i,{bg:'#c8102e',fg:'#ffffff',tag:'CHICKEN'}],
];
const CATEGORY:Record<string,Style>={cafe:{bg:'#3b2e27',fg:'#f2e6d3',tag:'CAFÉ'},food:{bg:'#a5302a',fg:'#fff4e6',tag:'음식점'},bar:{bg:'#1f2430',fg:'#f6c35b',tag:'호프 · BAR'},
 pharmacy:{bg:'#ffffff',fg:'#1e8a4c',accent:'#e23b2e',tag:'약국'},bank:{bg:'#24476b',fg:'#ffffff',tag:'BANK'},clinic:{bg:'#ffffff',fg:'#1f5fa8',accent:'#1f5fa8',tag:'의원'},
 convenience:{bg:'#ffffff',fg:'#1f6f5c',tag:'편의점'},market:{bg:'#f3d23c',fg:'#2a2a2a',tag:'마트'},beauty:{bg:'#f6eef0',fg:'#8a3b57',tag:'BEAUTY'},fashion:{bg:'#202020',fg:'#f0f0f0',tag:'FASHION'},
 office:{bg:'#e4e2da',fg:'#2b3a44',tag:''},service:{bg:'#2f5f8a',fg:'#ffffff',tag:''},civic:{bg:'#d7261e',fg:'#ffffff',tag:'우체국'},leisure:{bg:'#28124a',fg:'#ff5fa2',tag:''},shop:{bg:'#334a61',fg:'#ffffff',tag:''},
 academy:{bg:'#ffffff',fg:'#1d3f8f',accent:'#f2a900',tag:'학원'},realestate:{bg:'#f7f3e8',fg:'#7a2e1f',tag:'공인중개사'},motel:{bg:'#3a1f4f',fg:'#ffd36b',tag:'MOTEL'}};
export function signStyle(name:string,category:string):Style{for(const [re,s] of BRANDS)if(re.test(name))return s;return CATEGORY[category]||CATEGORY.shop;}

export const SIGN_COLS=4,SIGN_ROWS=32,SIGN_SLOTS=SIGN_COLS*SIGN_ROWS;
/** One build's real-sign texture: 128 slots of 512×128, deduplicated by name. */
export class SignAtlas{
 private slots=new Map<string,number>();private canvas?:HTMLCanvasElement;private ctx?:CanvasRenderingContext2D|null;
 slot(p:Poi){const key=p[2];if(this.slots.has(key))return this.slots.get(key)!;if(this.slots.size>=SIGN_SLOTS||typeof document==='undefined')return -1;
  if(!this.canvas){this.canvas=document.createElement('canvas');this.canvas.width=2048;this.canvas.height=4096;this.ctx=this.canvas.getContext('2d');}
  const ctx=this.ctx;if(!ctx)return -1;const i=this.slots.size,x=i%SIGN_COLS*512,y=Math.floor(i/SIGN_COLS)*128,s=signStyle(p[2],p[3]);
  ctx.fillStyle=s.bg;ctx.fillRect(x,y,512,128);if(s.accent){ctx.fillStyle=s.accent;ctx.fillRect(x,y+112,512,16);}
  ctx.fillStyle=s.fg;ctx.textAlign='center';ctx.textBaseline='middle';ctx.font=`bold ${p[2].length>9?46:58}px "Apple SD Gothic Neo","Noto Sans KR","Malgun Gothic",sans-serif`;ctx.fillText(p[2],x+256,y+(s.tag?56:64),480);
  if(s.tag){ctx.font='600 19px "Apple SD Gothic Neo","Noto Sans KR",sans-serif';ctx.globalAlpha=.8;ctx.fillText(s.tag,x+256,y+100,440);ctx.globalAlpha=1;}
  ctx.fillStyle='#00000030';ctx.fillRect(x,y+124,512,4);this.slots.set(key,i);return i;}
 get size(){return this.slots.size;}
 material(){if(!this.canvas)return undefined;const texture=new T.CanvasTexture(this.canvas);texture.colorSpace=T.SRGBColorSpace;texture.anisotropy=16;
  const m=new T.MeshStandardMaterial({map:texture,roughness:.6,side:T.DoubleSide,emissive:'#ffffff',emissiveMap:texture,emissiveIntensity:.14});m.userData.realSigns=true;return m;}
}
