import * as T from 'three';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';
let foliage:T.MeshStandardMaterial|undefined,foliageTint='#cbd3b9',bare=false,leafMap:T.Texture|undefined,bareMap:T.Texture|undefined;
// Seoul's street trees are mostly ginkgo, plane and zelkova: yellow in autumn, thin and brown-grey in winter.
/** Ginkgo, plane and zelkova are leafless from December until leaf-out in early April. */
/** True while the city's deciduous trees are bare (winter months), as set by setFoliageSeason. */
export function foliageBare(){return bare;}
export function isLeafless(month:number){return month===12||month<=3;}
export function foliageTintFor(month:number){return isLeafless(month)?'#8c8279':month<=4?'#eef2e4':month<=9?'#dfe4d4':month===10?'#ece4d2':'#f4ecdc';}
export function setFoliageSeason(month:number){foliageTint=foliageTintFor(month);bare=isLeafless(month);leafSeason=leafSeasonFor(month);if(foliage){leafMap=leafTexture(leafSeason);foliage.color.set(foliageTint);foliage.map=bare?bareTexture():leafMap;foliage.alphaTest=bare?.3:.45;foliage.needsUpdate=true;}}
/** Bare crown: forking twigs, thick near the trunk and fine at the tips, with open sky between. */
function bareTexture(){if(bareMap)return bareMap;const canvas=document.createElement('canvas');canvas.width=canvas.height=512;const c=canvas.getContext('2d')!;let seed=911;const rand=()=>{seed=(seed*16807)%2147483647;return seed/2147483647;};c.lineCap='round';
 const branch=(x:number,y:number,a:number,len:number,w:number,depth:number)=>{if(depth>4||len<6)return;const x2=x+Math.cos(a)*len,y2=y+Math.sin(a)*len;c.strokeStyle=`hsl(30 ${6+rand()*8}% ${40+rand()*14}%)`;c.lineWidth=w;c.beginPath();c.moveTo(x,y);c.quadraticCurveTo((x+x2)/2+(rand()-.5)*len*.25,(y+y2)/2,x2,y2);c.stroke();const n=depth<2?3:2;for(let i=0;i<n;i++)branch(x2,y2,a+(rand()-.5)*1.25,len*(.62+rand()*.18),Math.max(1,w*.6),depth+1);};
 for(let k=0;k<3;k++)branch(256+(rand()-.5)*40,500,-Math.PI/2+(rand()-.5)*.9,120+rand()*40,5,0);
 bareMap=new T.CanvasTexture(canvas);bareMap.colorSpace=T.SRGBColorSpace;bareMap.anisotropy=8;return bareMap;}
// Leaf colour by month: fresh light green in spring, deep green in summer, turning in October, ginkgo gold and zelkova
// russet in November (hue, saturation %, lightness range, hue spread).
const LEAF:Record<string,[number,number,number,number,number]>={spring:[88,40,30,30,18],summer:[84,32,20,27,22],october:[64,40,26,28,26],november:[44,62,34,26,22]};
const leafMaps=new Map<string,T.Texture>();let leafSeason='summer';
const leafSeasonFor=(month:number)=>month<=5?'spring':month<=9?'summer':month===10?'october':'november';
function leafTexture(season:string){let map=leafMaps.get(season);if(map)return map;const [hue,sat,l0,l1,spread]=LEAF[season];
 const canvas=document.createElement('canvas');canvas.width=canvas.height=256;const c=canvas.getContext('2d')!;let seed=3217;const rand=()=>{seed=(seed*16807)%2147483647;return seed/2147483647;};
 // Branchlets carry leaves in groups. Empty notches separate them even
 // after mipmapping, so backlight can show through at driving distance.
 const stem=(ax:number,ay:number,bx:number,by:number,width:number)=>{
  c.strokeStyle='#665c45';c.lineWidth=width;c.beginPath();c.moveTo(ax,ay);c.lineTo(bx,by);c.stroke();
 };
 c.lineCap='round';
 stem(128,246,128,56,2.4);
 for(let sprig=0;sprig<11;sprig++){
  const base=220-sprig*15,side=sprig%2?1:-1,reach=(36+74*Math.sin((sprig+1)*Math.PI/13))*(.78+rand()*.2);
  const dx=side*reach,dy=-(19+rand()*29),x0=128+(rand()-.5)*12;
  stem(x0,base,x0+dx,base+dy,1.65);
  for(let k=1;k<=5;k++){
   const t=k/5,x=x0+dx*t,y=base+dy*t,shade=l0+l1*(.15+.29*t+rand()*.37);
   for(let j=0;j<6;j++){
    const a=j*2.399+rand()*.8,r=4+rand()*12,l=7+rand()*6;
    c.save();c.translate(x+Math.cos(a)*r,y+Math.sin(a)*r);c.rotate(a);
    c.fillStyle=`hsl(${hue-spread*.5+rand()*spread} ${sat+rand()*8}% ${shade+rand()*7}%)`;
    c.beginPath();c.moveTo(-l,0);c.quadraticCurveTo(-l*.12,-l*.80,l,0);c.quadraticCurveTo(l*.18,l*.70,-l,0);c.fill();c.restore();
   }
  }
 }
 map=new T.CanvasTexture(canvas);map.colorSpace=T.SRGBColorSpace;map.anisotropy=8;leafMaps.set(season,map);return map;}
// Autumn per species (street-tree register codes): ginkgo gold, plane tree brown, zelkova russet-orange, cherry red,
// fringe tree yellow-brown, pine stays green, others mixed. Multiplies the season's leaf texture; null outside autumn.
const AUTUMN:[number,number,number][]=[[1.12,1.04,.7],[.82,.62,.42],[1.02,.56,.34],[1.06,.46,.38],[.95,.8,.5],[.42,.72,.42],[.95,.72,.48],[1,.90,.60],[.96,.88,.58],[1.08,.43,.29],[.95,.87,.61]];
export function autumnTint(species:number):[number,number,number]|null{if(leafSeason==='summer'||leafSeason==='spring'||bare)return null;const t=AUTUMN[species]??AUTUMN[6];return leafSeason==='october'?[(t[0]+1)/2,(t[1]+1)/2,(t[2]+1)/2]:t;}
export function foliageMaterial(){if(foliage)return foliage;leafMap=leafTexture(leafSeason);
 foliage=new T.MeshStandardMaterial({map:bare?bareTexture():leafMap,alphaTest:bare?.3:.45,side:T.DoubleSide,alphaToCoverage:true,vertexColors:true,roughness:1,color:foliageTint});// These normals describe the crown volume. Turning a leaf card over in
 // screen space must not flip which side of the tree faces the sun.
 foliage.onBeforeCompile=shader=>{
  shader.fragmentShader=shader.fragmentShader.replace('#include <normal_fragment_begin>',
   '#include <normal_fragment_begin>\n normal *= faceDirection;');
 };
 foliage.userData.sharedFoliage=true;return foliage;
}
export function foliageGeometry(){const parts:T.BufferGeometry[]=[];let seed=749;const rand=()=>{seed=(seed*16807)%2147483647;return seed/2147483647;};for(let i=0;i<38;i++){const a=rand()*Math.PI*2,r=Math.sqrt(rand())*.72,h=rand()*1.5-.55,size=.65+rand()*.6,g=new T.PlaneGeometry(size,size);g.rotateY(a);g.rotateX((rand()-.5)*1.3);g.translate(Math.cos(a)*r,h,Math.sin(a)*r);parts.push(g);}const g=mergeGeometries(parts);parts.forEach(p=>p.dispose());return g;}
