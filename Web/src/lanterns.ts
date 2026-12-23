import * as T from 'three';
import {Batch} from './city';
import {boxObstacle} from './world';
import type {Point,Obstacle} from './simulation';
export const stalls=[-26,-20,-14],row=180;
const palette=['#ff653f','#ffc762','#62dedc'];
const code=[2,0,1,0];
const stampKey='seoul.lanterns.1';
const at=(id:string)=>document.getElementById(id)!;
export function lanternMarket(scene:T.Scene,walls:Obstacle[],people:{x:number;y:number;z:number;yaw:number}[]){
 const group=new T.Group(),b=new Batch();
 const wood=new T.MeshStandardMaterial({color:'#935234'}),canvas=new T.MeshStandardMaterial({color:'#efce94'}),lacquer=new T.MeshStandardMaterial({color:'#421c15'});
 const light=new T.MeshBasicMaterial({color:'#ffdb82'}),red=new T.MeshBasicMaterial({color:'#fc6030'});
 for(const [i,x] of stalls.entries()){
  const fabric=new T.MeshStandardMaterial({color:['#96361d','#23564f','#233653'][i]});
  const z=row;
  walls.push(boxObstacle(x,z,4,2.6,3));
  people.push({x,y:.29,z:z+.12,yaw:Math.PI});
  for(const dx of [-1.85,1.85])for(const dz of [-1,1])b.box(x+dx,1.68,z+dz,.13,2.82,.13,wood);
  b.box(x,1.52,z-1,3.7,2.44,.06,fabric);
  b.box(x,.76,z+.9,3.8,.97,.55,wood);
  b.box(x,1.25,z+.9,3.93,.1,.72,lacquer);
  for(let j=-8;j<=8;j++)b.box(x+j*.215,.76,z+1.19,.04,.95,.065,lacquer);
  for(let j=-4;j<=4;j++)b.box(x+j*.45,3,z,.452,.16,2.8,j%2?canvas:fabric);
  for(const dx of [-1.57,1.57]){
   b.cylinder(x+dx,2.5,z+1.16,.18,.52,red);
   for(let j=-2;j<=2;j++)b.cylinder(x+dx,2.5+j*.115,z+1.16,.19,.018,light);
   b.cylinder(x+dx,2.16,z+1.16,.035,.19,canvas);
  }
  for(let j=0;j<7;j++)b.cylinder(x+(j-3)*.29,1.32,z+.9,.125,.055,canvas);
  if(i===2)for(const dx of [-1,1]){
   b.cylinder(x+dx,1.49,z+.94,.15,.39,wood);b.cylinder(x+dx,1.72,z+.94,.08,.14,canvas);
   for(let j=0;j<3;j++)b.cylinder(x+dx+.04*j,1.94+j*.06,z+.94,.014,.53,red);
  }
  const c=document.createElement('canvas');c.width=768;c.height=136;
  const pen=c.getContext('2d')!;pen.fillStyle=['#752e22','#104239','#162842'][i];pen.fillRect(0,0,768,136);
  pen.textAlign='center';pen.fillStyle='#ffe6a9';pen.font='bold 70px sans-serif';
  pen.fillText(['호떡   HOTTEOK','찻집   TEA','투호   TUHO'][i],384,94);
  const tex=new T.CanvasTexture(c);tex.colorSpace=T.SRGBColorSpace;
  const sign=new T.Mesh(new T.PlaneGeometry(2.62,.47),new T.MeshBasicMaterial({map:tex}));sign.position.set(x,2.66,z+1.38);group.add(sign);
  const lamp=new T.PointLight(0xffb968,7,5);lamp.position.set(x,2.5,z+.9);group.add(lamp);
 }
 // The four lit paper lanterns above Jun's counter are the puzzle clue.
 for(const [i,k] of code.entries()){
  const x=stalls[1]+(i-1.5)*.72;
  b.cylinder(x,3.52,row+1.18,.21,.45,new T.MeshBasicMaterial({color:palette[k]}));
  for(const h of [3.27,3.77])b.cylinder(x,h,row+1.18,.16,.045,lacquer);
 }
 for(let j=0;j<=40;j++){
  const x=-28+j*.4,y=3.6+.36*Math.cos(j*Math.PI/10);
  if(j<16||j>24)b.cylinder(x,y,row+1.1,.065,.135,j%3?light:red);
  if(j%20===0)b.cylinder(x,2.1,row+1.1,.045,3.75,wood);
  if(j<40)b.box(x+.2,y,row+1.1,.41,.025,.025,lacquer);
 }
 // A thrown tuho arrow follows a ballistic arc from the player's hand.
 const dart=new T.Group();
 const shaft=new T.Mesh(new T.CylinderGeometry(.024,.024,.65,8),light);dart.add(shaft);
 const tail=new T.Mesh(new T.CylinderGeometry(.054,.042,.17,8),red);tail.position.y=.27;dart.add(tail);
 dart.visible=false;group.add(dart);
 b.flush(group);scene.add(group);return {group,dart};
}
export class Market {
 private step=0;private stamps=0;private near=-1;
 private throwing=false;private offset=0;private since=0;private note='';
 private sound?:AudioContext;
 private ui=at('market-walk');
 private puzzle=false;private entry=0;
 private flight?:{t:number;x:number;z:number;goal:number};
 private position:Point={x:stalls[0],z:row+4};
 constructor(private ko:boolean,private dart:T.Group,private exit:()=>void){
  try{this.stamps=Number(localStorage.getItem(stampKey))&7}catch{}
  this.ui.hidden=false;
  const keys=at('lantern-code');keys.replaceChildren();
  for(const [i,c] of palette.entries()){
   const key=document.createElement('button');
   key.style.background=c;
   key.onclick=()=>{
    if(!this.puzzle)return;
    if(i===code[this.entry]){
     this.entry++;
     if(this.entry===code.length){
      this.puzzle=false;this.award(4);
      this.note=this.ko?'준  ·  맞았어요! 등불 도장을 받아 가세요.':'Jun  ·  You lit the street! Here’s a lantern stamp.';
     }else this.note=(this.ko?'등불  ·  ':'Lanterns  ·  ')+this.entry+'/4';
    }else{this.entry=0;this.note=this.ko?'다시 왼쪽부터 등불의 색을 눌러 보세요.':'Try again. Read the lanterns above Tea from left to right.'}
    this.render();
   };
   keys.append(key);
  }
  at('leave-market').onclick=()=>{this.finish();exit()};
  at('market-action').onclick=()=>this.act();
  at('market-sound').onclick=()=>{
   if(this.sound){void this.sound.close();this.sound=undefined;}else{this.sound=new AudioContext();this.chime()}
   at('market-sound').textContent=this.sound?'♫ ✓':'♫';
  };
  this.setLanguage(ko);
 }
 setLanguage(ko:boolean){
  this.ko=ko;
  this.note='';
  const colors=ko?['빨강','금색','청록']:['Red','Gold','Teal'];
  at('lantern-code').querySelectorAll('button').forEach((b,i)=>b.textContent=colors[i]);
  at('leave-market').textContent=ko?'운전하기':'Drive';
  this.render();
 }
 private chime(){
  if(!this.sound)return;
  const c=this.sound;
  for(const [i,hz] of [392,440,587,659,784].entries()){
   const o=c.createOscillator(),g=c.createGain(),t=c.currentTime+i*.135;
   o.type='sine';o.frequency.value=hz;g.gain.setValueAtTime(.06,t);g.gain.exponentialRampToValueAtTime(.0001,t+.7);
   o.connect(g).connect(c.destination);o.start(t);o.stop(t+.73);
  }
 }
 finish(){this.ui.hidden=true;void this.sound?.close();this.sound=undefined}
 status(){return {step:this.step,near:this.near,stamps:this.stamps,throwing:this.throwing,meter:this.offset,puzzle:this.puzzle}}
 private award(stamp:number){
  this.stamps|=stamp;
  try{localStorage.setItem(stampKey,String(this.stamps))}catch{}
  this.chime();
 }
 face(p:Point){
  return this.near<0?undefined:Math.atan2(stalls[this.near]-p.x,p.z-row);
 }
 update(p:Point,visible:boolean,now:number){
  this.position=p;
  if(this.flight){
   const a=this.flight,t=Math.max(0,(now-a.t)/1000),u=Math.min(1,t/.8);
   this.dart.position.set(a.x+(a.goal-a.x)*u,1.68+.15*u+4.905*.8*.8*u*(1-u),a.z+(row+.94-a.z)*u);
   this.dart.quaternion.setFromUnitVectors(new T.Vector3(0,-1,0),new T.Vector3(a.goal-a.x,.15+4.905*.8*.8*(1-2*u),row+.94-a.z).normalize());
   if(t>1){this.dart.visible=false;this.flight=undefined}
  }
  this.ui.hidden=!visible;if(!visible)return;
  const near=stalls.findIndex(x=>Math.hypot(p.x-x,p.z-row-1.2)<3.05);
  if(this.near!==near){this.near=near;this.throwing=false;this.puzzle=false;this.entry=0;this.note='';this.render()}
  if(this.throwing){
   this.offset=Math.sin((now-this.since)*.0038);
   at('dart').style.left=(50+48*this.offset)+'%';
  }
 }
 act(){
  if(this.ui.hidden||this.near<0)return false;
  const t=(a:string,b:string)=>this.ko?b:a;
  if(this.near===0){
   this.note=t('Mina  ·  Could you take this warm hotteok to Jun at the tea stall?','미나  ·  옆 찻집 준이에게 따뜻한 호떡을 전해 줄래요?');
   this.step=1;this.chime();
  }else if(this.near===1){
   if(this.step===2&&!(this.stamps&4)){
    this.puzzle=true;this.entry=0;
    this.note=t('Jun  ·  Match the four lanterns above Tea, left to right.','준  ·  찻집 위 등불 네 개의 색을 왼쪽부터 맞춰 보세요.');
   }else if(this.step===1){
    this.note=t('Jun  ·  Still warm! Here’s a stamp. Talk again for a puzzle or try tuho next door.','준  ·  아직 따뜻하네요! 도장 찍어 드릴게요. 다시 말을 걸어 퍼즐을 풀거나 옆에서 투호에 도전하세요.');
    this.step=2;this.award(1);
   }else this.note=t('Jun  ·  Mina makes the best hotteok at the west end.','준  ·  서쪽 끝 미나네 호떡이 정말 맛있어요.');
  }else if(!this.throwing){
   this.throwing=true;this.offset=-1;this.since=performance.now()+Math.PI/.0076;
   this.note=t('Ara  ·  Throw when the arrow is inside the gold band.','아라  ·  화살이 금색 구간에 들어오면 던지세요.');
  }else{
   this.throwing=false;
   this.flight={t:performance.now(),x:this.position.x+.32,z:this.position.z,goal:stalls[2]+1+this.offset*.45};this.dart.visible=true;
   if(Math.abs(this.offset)<=.25){this.award(2);this.note=t('Ara  ·  Right in the jar! You earned a tuho stamp.','아라  ·  명중! 투호 도장을 받았어요.')}
   else this.note=t('Ara  ·  Just outside the jar. Try again!','아라  ·  아깝네요. 다시 도전하세요!');
  }
  this.render();return true;
 }
 private render(){
  const t=(a:string,b:string)=>this.ko?b:a;
  at('stamp-text').textContent=t('Gwanghwamun  ·  ','광화문  ·  ')+((this.stamps&1)+((this.stamps>>1)&1)+(this.stamps>>2))+'/3 '+t('stamps','도장');
  const target=(this.stamps&3)===3?t('Tea','찻집'):this.step===0?t('Hotteok','호떡'):this.step===1?t('Tea','찻집'):t('Tuho','투호');
  at('market-text').textContent=this.note||(this.stamps===7&&this.step!==1?t('All three stamps collected. Enjoy the night!','도장 세 개를 모았어요. 즐거운 밤 보내세요!'):
   t('Walk to ','이동할 곳 · ')+target+'  ·  WASD / ↑ ← ↓ →');
  at('meter').hidden=!this.throwing;
  at('lantern-code').hidden=!this.puzzle;
  const action=at('market-action');action.hidden=this.near<0||this.puzzle;
  action.textContent=this.throwing?t('Throw · Space','던지기 · Space'):t('Talk','대화')+' · '+(this.ko?['미나','준','아라']:['Mina','Jun','Ara'])[this.near]+'  [E]';
 }
}
