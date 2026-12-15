// Generate the sign atlas using the local Korean fonts. Top row carries the supplied game's original poetry panel.
const fs=require('node:fs'),path=require('node:path');
const {chromium}=require('playwright-core');
(async()=>{
 const browser=await chromium.launch({channel:'chrome',headless:true});
 try{
  const p=await browser.newPage();
  const file=await p.evaluate(()=>{
   const c=document.createElement('canvas');c.width=c.height=2048;
   const ctx=c.getContext('2d');ctx.scale(2,2);
   ctx.fillStyle='#191917';ctx.fillRect(0,0,1024,1024);
   const sky=ctx.createLinearGradient(0,0,0,384);
   sky.addColorStop(0,'#d1dfd9');sky.addColorStop(.65,'#f0e7cc');sky.addColorStop(1,'#d7d4b9');
   ctx.fillStyle=sky;ctx.fillRect(0,0,1024,384);
   for(const [y,color,amp,phase] of [[305,'#a7b6a3',32,.6],[345,'#7e9b88',25,2.2],[364,'#587968',18,.3]]){
    ctx.fillStyle=color;ctx.beginPath();ctx.moveTo(0,384);
    for(let x=0;x<=1024;x+=4)ctx.lineTo(x,y+amp*(Math.sin(x*.009+phase)*.65+Math.sin(x*.017+phase)*.35));
    ctx.lineTo(1024,384);ctx.closePath();ctx.fill();
   }
   ctx.fillStyle='#354842';ctx.textAlign='center';ctx.font='500 57px serif';
   ctx.fillText('길을 건너면',510,145);ctx.fillText('또 한 장의 서울',520,222);
   ctx.font='21px sans-serif';ctx.textAlign='left';ctx.fillText('광화문글판',32,44);
   ctx.textAlign='center';ctx.textBaseline='middle';
   for(const [y,h,text,bg,fg,font] of [[384,240,'殿 碑 念 紀','#302b27','#d6b574','bold 158px serif'],[624,270,'門   化   光','#181714','#dbb45d','bold 188px serif'],[894,130,'교 보 생 명','#354049','#fffdf3','bold 103px sans-serif']]){
    ctx.fillStyle=bg;ctx.fillRect(0,y,1024,h);ctx.fillStyle=ctx.strokeStyle=fg;ctx.lineWidth=4;
    if(y<894)ctx.strokeRect(14,y+12,996,h-24);
    ctx.font=font;ctx.fillText(text,512,y+h/2+4,945);
   }
   return c.toDataURL()
  })
  fs.writeFileSync(path.join(__dirname,'../Content/Seoul/Data/CornerType.png'),Buffer.from(file.split(',')[1],'base64'))
 }finally{await browser.close()}
})()
