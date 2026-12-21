import * as T from 'three';
// Korean apartment towers carry their block number (동 번호) painted large near the top of the façade, e.g. "101동".
// OSM names 14,861 Seoul apartment blocks this way ("101동", "101", "A동").
export function blockNumber(name:string){const m=name.trim().match(/^(?:제\s*)?([0-9]{1,4}|[A-Z가-힣])\s*동$|^([0-9]{3,4})$/);return m?(m[1]??m[2]):null;}
const COLS=4,ROWS=16;
export class NumberAtlas{
 private slots=new Map<string,number>();private canvas?:HTMLCanvasElement;private ctx?:CanvasRenderingContext2D|null;readonly cols=COLS;readonly rows=ROWS;
 slot(label:string){if(this.slots.has(label))return this.slots.get(label)!;if(this.slots.size>=COLS*ROWS||typeof document==='undefined')return -1;
  if(!this.canvas){this.canvas=document.createElement('canvas');this.canvas.width=2048;this.canvas.height=2048;this.ctx=this.canvas.getContext('2d');}
  const c=this.ctx!,i=this.slots.size,x=(i%COLS)*512,y=Math.floor(i/COLS)*128;c.save();c.translate(x+256,y+64);c.fillStyle='#4f5559';c.textBaseline='middle';
  c.font='800 112px "Pretendard","Apple SD Gothic Neo","Noto Sans KR",sans-serif';const big=c.measureText(label).width;c.font='700 62px "Pretendard","Apple SD Gothic Neo","Noto Sans KR",sans-serif';const small=c.measureText('동').width;
  const total=big+12+small;c.textAlign='left';c.font='800 112px "Pretendard","Apple SD Gothic Neo","Noto Sans KR",sans-serif';c.fillText(label,-total/2,4);c.font='700 62px "Pretendard","Apple SD Gothic Neo","Noto Sans KR",sans-serif';c.fillText('동',-total/2+big+12,22);c.restore();
  this.slots.set(label,i);return i;}
 material(){const map=new T.CanvasTexture(this.canvas!);map.colorSpace=T.SRGBColorSpace;map.anisotropy=8;const m=new T.MeshStandardMaterial({map,transparent:true,alphaTest:.35,roughness:.9,polygonOffset:true,polygonOffsetFactor:-2,polygonOffsetUnits:-2});m.userData.realSigns=true;m.userData.blockNumbers=true;return m;}
}

/** Complex name painted under the block number, e.g. "은마아파트" → "은마". The register (GIS건물통합정보 A24) supplies it;
 * "아파트" and bracketed suffixes are dropped as on the real façades, which show the complex or brand name alone. */
export function complexLabel(name:string|undefined){if(!name)return null;let t=name.replace(/\(.*?\)|\[.*?\]/g,'').replace(/\s*(아파트|APT|apt)\s*$/,'').replace(/[0-9]+\s*동$/,'').trim();if(t.length<2||t.length>10)return null;return t;}
export class NameAtlas{
 private slots=new Map<string,number>();private canvas?:HTMLCanvasElement;private ctx?:CanvasRenderingContext2D|null;readonly cols=2;readonly rows=16;
 slot(label:string){if(this.slots.has(label))return this.slots.get(label)!;if(this.slots.size>=this.cols*this.rows||typeof document==='undefined')return -1;
  if(!this.canvas){this.canvas=document.createElement('canvas');this.canvas.width=2048;this.canvas.height=2048;this.ctx=this.canvas.getContext('2d');}
  const c=this.ctx!,i=this.slots.size,x=(i%this.cols)*1024,y=Math.floor(i/this.cols)*128;if(label==='\u0000'){c.fillStyle='#dcdcd6';c.fillRect(x+4,y+4,1016,120);this.slots.set(label,i);return i;}c.save();c.fillStyle='#4f5559';c.textAlign='center';c.textBaseline='middle';
  let size=104;c.font=`800 ${size}px "Pretendard","Apple SD Gothic Neo","Noto Sans KR",sans-serif`;const w=c.measureText(label).width;if(w>960){size=Math.floor(size*960/w);c.font=`800 ${size}px "Pretendard","Apple SD Gothic Neo","Noto Sans KR",sans-serif`;}
  c.fillText(label,x+512,y+66);c.restore();this.slots.set(label,i);return i;}
 material(){const map=new T.CanvasTexture(this.canvas!);map.colorSpace=T.SRGBColorSpace;map.anisotropy=8;const m=new T.MeshStandardMaterial({map,transparent:true,alphaTest:.35,roughness:.9,polygonOffset:true,polygonOffsetFactor:-2,polygonOffsetUnits:-2});m.userData.realSigns=true;m.userData.blockNumbers=true;return m;}
}
