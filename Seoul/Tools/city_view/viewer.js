import * as T from 'three'
import {MapControls} from 'three/examples/jsm/controls/MapControls.js'
const $=id=>document.getElementById(id),text=(id,s)=>$(id).textContent=s,fmt=n=>n.toLocaleString('en-US')
const pending=new Map(),loaded=new Map(),layers=['build','estimate','road','network','places']
let anchors,gateData,carPin,scene,camera,renderer,controls,meta,addresses=[],routes,selection,overlay,focus,tiles,frame=0
const vector=(p,h=0)=>new T.Vector3(p[0],h,p[1])
const error=e=>{console.error(e);$('status').hidden=false;text('status','Could not open the local city model. '+e.message)}
window.cityLoad=async(key,base)=>{
  const {resolve,reject}=pending.get(key)
  try{
    const bytes=Uint8Array.from(atob(base),c=>c.charCodeAt(0))
    resolve(await new Response(new Blob([bytes]).stream().pipeThrough(new DecompressionStream('gzip'))).json())
  }catch(e){reject(e)}
}
function load(key){
  if(pending.has(key))return pending.get(key).promise
  let resolve,reject
  const promise=new Promise((a,b)=>{resolve=a;reject=b})
  pending.set(key,{promise,resolve,reject})
  const finished=()=>pending.delete(key)
  promise.then(finished,finished)
  const tag=document.createElement('script')
  tag.src='tiles/'+key+'.js'
  tag.onerror=()=>reject(Error('Missing tile '+key))
  tag.onload=()=>tag.remove()
  document.head.append(tag)
  return promise
}
const colorCache=new Map()
function shade(token){
  if(!colorCache.has(token))colorCache.set(token,new T.Color(token))
  return colorCache.get(token)
}
class Batch{
  xyz=[];colors=[];ends=[];items=[]
  tri(a,b,c,color){
    this.xyz.push(...a,...b,...c)
    for(let i=0;i<3;i++)this.colors.push(color.r,color.g,color.b)
  }
  done(item){this.ends.push(this.xyz.length/9);this.items.push(item)}
  strip(a,b,w,h,c){
    const [x,y]=a,[z,u]=b,l=Math.hypot(z-x,u-y)
    if(!l)return
    const dx=(y-u)*w/(2*l),dy=(z-x)*w/(2*l)
    const A=[x+dx,h,y+dy],B=[x-dx,h,y-dy],C=[z+dx,h,u+dy],D=[z-dx,h,u-dy]
    this.tri(A,B,C,c);this.tri(C,B,D,c)
  }
  join(a,b,c,w,h,col){
    // Fill the wedge between two successive strips, only at shared vertices.
    const m=Math.hypot(b[0]-a[0],b[1]-a[1]),n=Math.hypot(c[0]-b[0],c[1]-b[1])
    if(!m||!n)return
    const [x,y]=b
    for(const k of [-w/2,w/2])this.tri([x,h,y],
      [x+(a[1]-y)*k/m,h,y+(x-a[0])*k/m],
      [x+(y-c[1])*k/n,h,y+(c[0]-x)*k/n],col)
  }
  solid(ring,holes,h,wall,roof,canopy=false,floor=0){
    const rings=[ring,...holes].map(r=>r.map(p=>new T.Vector2(...p)))
    const tris=T.ShapeUtils.triangulateShape(rings[0],rings.slice(1)),v=rings.flat().map(p=>[p.x,h,p.y])
    for(const [a,b,c] of tris)this.tri(v[a],v[b],v[c],roof)
    if(!wall||canopy)return
    for(const poly of rings)for(let i=0;i<poly.length;i++){
      const p=poly[i],q=poly[(i+1)%poly.length]
      const a=[p.x,floor,p.y],b=[q.x,floor,q.y],c=[p.x,h,p.y],d=[q.x,h,q.y]
      const f=.70+.26*Math.abs(q.x-p.x)/Math.max(.01,p.distanceTo(q))
      const col=wall.clone().multiplyScalar(f)
      this.tri(a,b,c,col);this.tri(c,b,d,col)
    }
  }
  mesh(group,key){
    if(!this.xyz.length)return
    const g=new T.BufferGeometry()
    g.setAttribute('position',new T.Float32BufferAttribute(this.xyz,3))
    g.setAttribute('color',new T.Float32BufferAttribute(this.colors,3))
    const obj=new T.Mesh(g,new T.MeshBasicMaterial({vertexColors:true,side:T.DoubleSide}))
    obj.userData={key,ends:this.ends,items:this.items};group.add(obj)
    return obj
  }
}
function dispose(o){
  o.removeFromParent()
  o.traverse(t=>{t.geometry?.dispose();t.material?.dispose()})
}
function addGate(group,source){
  const bytes=Uint8Array.from(atob(source),c=>c.charCodeAt(0))
  const view=new DataView(bytes.buffer),b=new Batch()
  const v=i=>[0,8,4].map(delta=>view.getFloat32(i+delta,true))
  const one=new T.Vector3(),two=new T.Vector3(),sun=new T.Vector3(.5,1,.25).normalize()
  for(let i=0;i<bytes.length;i+=40){
    const p=v(i+4),q=v(i+16),r=v(i+28)
    const normal=one.fromArray(q).sub(two.fromArray(p)).cross(two.fromArray(r).sub(new T.Vector3(...p))).normalize()
    const c=shade(view.getUint32(i,true)&0xffffff).clone().multiplyScalar(.62+.5*Math.abs(normal.dot(sun)))
    b.tri(p,q,r,c)
  }
  const a=anchors['start-palace']
  b.done([a.name,'start',a.x,a.y,'start-palace'])
  b.mesh(group,'build')
}
function widthLabel(left,right){
  const values=left.map(([x,y],j)=>Math.hypot(x-right[j][0],y-right[j][1]))
  const lo=Math.min(...values).toFixed(1),hi=Math.max(...values).toFixed(1)
  return (lo===hi?lo:lo+'–'+hi)+' m · Fitted surface'
}
function geometry(key,rows){
  const [blocks,roads,nav,places,cross]=rows
  const group=new T.Group(),base=new Batch(),uncertain=new Batch(),paths=new Batch(),links=new Batch(),dots=new Batch()
  if(key==='-1_-1')addGate(group,gateData)
  for(const [i,name,type,h,src,kind,ring,holes,at,extra=[],status] of blocks){
    const passage=meta.passages?.['b:'+key+':'+i]
    if(passage){
      if(!passage.top)continue
      uncertain.solid(ring,holes,passage.top,shade('#597473'),shade('#89aead'),false,passage.floor)
      uncertain.done([passage.name,'building',...at,'b:'+key+':'+i,passage.top+' m · Estimated · '+passage.type+' · Open underneath'])
      continue
    }
    const site=meta.sites?.['b:'+key+':'+i]
    if(site?.ramps)for(const r of site.ramps){
      paths.strip(r.deck,r.shore,2.45,.27,shade('#8b918b'))
      paths.done(['Pier access','path',...r.deck,r.way,'Mapped gangway'])
    }
    const b=src?base:uncertain
    const wall=shade(src===2?'#a4b8b9':'#c9c8bd'),roof=shade(src===2?'#e2eeec':'#fbf8ef')
    b.solid(ring,holes,h,wall,roof,kind===5)
    for(const [shell,inner] of extra)b.solid(shell,inner,h,wall,roof,kind===5)
    b.done([name||'Building '+i,'building',...at,'b:'+key+':'+i,h+' m · '+['Estimated','Source height','Register match'][src]+(type&&type!=='yes'?' · '+type:'')+(status?' · Outline '+status:'')])
  }
  for(const [i,name,kind,w,lanes,pts,at,left,right] of roads){
    const foot=/footway|path|steps|pedestrian|cycleway/.test(kind),c=shade(foot?'#c5b99e':w>=12?'#647781':'#8c9a9e')
    for(let j=1;j<pts.length;j++){
      if(left){
        const point=p=>[p[0],.165,p[1]]
        const a=point(left[j-1]),b=point(right[j-1]),d=point(left[j]),e=point(right[j])
        paths.tri(a,b,d,c);paths.tri(b,e,d,c)
        continue
      }
      paths.strip(pts[j-1],pts[j],w,foot?.10:.16,c)
      if(j>1)paths.join(pts[j-2],pts[j-1],pts[j],w,foot?.10:.16,c)
    }
    paths.done([name||'Street '+i,'road',...at,'r:'+key+':'+i,kind+' · '+(left?widthLabel(left,right):w+' m')+(lanes?' · '+lanes+' lanes':''),pts])
  }
  for(const [id,x,y,u,v,len,w] of cross){
    paths.strip([x-u*len/2,y-v*len/2],[x+u*len/2,y+v*len/2],w,.32,shade('#fff4d0'))
    paths.done(['Crossing '+id,'crossing',x,y,'c:'+id,len.toFixed(1)+' × '+w.toFixed(1)+' m'])
  }
  for(const [id,x,y,X,Y,w,n] of nav){
    links.strip([x,y],[X,Y],1.7,.48,shade('#007c7d'))
    links.done(['Driving link '+id,'network',(x+X)/2,(y+Y)/2,'edge:'+id,w+' m · '+n+' lanes'])
  }
  const titles=[]
  for(const [id,kind,name,[x,y],extra] of places){
    const item=[name||kind,kind,x,y,id,extra]
    if(name)titles.push(item)
    const r=kind==='rail'?4:kind==='trees'?1.7:2
    dots.strip([x-r,y],[x+r,y],2*r,.66,shade(kind==='trees'?'#457757':kind==='rail'?'#065866':'#ae522b'))
    dots.done(item)
  }
  base.mesh(group,'build');uncertain.mesh(group,'estimate');paths.mesh(group,'road')
  links.mesh(group,'network');dots.mesh(group,'places')
  group.userData={titles}
  scene.add(group);return group
}
function visibility(g){
  for(const o of g.children){
    const k=o.userData.key
    o.visible=$(k==='estimate'?'build':k).checked
    if(k==='estimate')o.material.color.set($('estimate').checked?'#ffac68':'white')
  }
}
const near=()=>{const p=controls.target;return [Math.floor(p.x/1000),Math.floor(p.z/1000)]}
function stream(){
  const [x,y]=near(),want=new Set()
  for(let u=x-1;u<=x+1;u++)for(let v=y-1;v<=y+1;v++){
    const key=u+'_'+v
    if(tiles.has(key))want.add(key)
  }
  for(const [k,g] of loaded)if(!want.has(k)){if(g)dispose(g);loaded.delete(k)}
  for(const k of want)if(!loaded.has(k)){
    loaded.set(k,null)
    load(k).then(rows=>{
      if(!loaded.has(k)||loaded.get(k))return
      loaded.set(k,geometry(k,rows));visibility(loaded.get(k));draw()
    }).catch(error)
  }
}
function draw(){
  if(!frame)frame=requestAnimationFrame(()=>{
    frame=0;stream()
    renderer.render(scene,camera)
    text('flat',controls.getPolarAngle()<.1?'3D':'2D')
    const labels=$('labels');labels.replaceChildren()
    const used=[]
    function label(name,p,h,hot=false){
      const v=vector(p,h).project(camera)
      if(Math.abs(v.x)>1||Math.abs(v.y)>1||v.z>1||v.z<0)return
      const x=(1+v.x)*innerWidth/2,y=(1-v.y)*innerHeight/2-(hot?25:9)
      if(!hot&&used.some(([a,b])=>Math.abs(a-x)<144&&Math.abs(b-y)<48))return
      used.push([x,y])
      const q=document.createElement('div');q.className=hot?'label hot':'label';q.textContent=name.slice(0,21)
      q.style.left=x+'px';q.style.top=y+'px';labels.append(q)
    }
    if(selection)label(selection[0],selection.slice(2,4),focus.position.y,true)
    if(carPin.visible)label('Car start',[carPin.position.x,carPin.position.z],6)
    const ready=[...loaded.values()].filter(Boolean)
    if($('places').checked){
      for(const g of ready)for(const [name,kind,x,y] of g.userData.titles){
        if(used.length>=18)break
        if(name!==selection?.[0]&&/^(rail|junction|start|landmark|heritage|front|visit)$/.test(kind))label(name,[x,y],4)
      }
    }
    text('pinStatus',ready.length===loaded.size?(ready.length?'Game geometry · '+ready.length+' nearby tiles':'Outside the game map'):'Loading game tiles…')
    const ratio=innerHeight/(2*controls.getDistance()*Math.tan(camera.fov*Math.PI/360))
    const length=[5,10,20,50,100,200,500].filter(l=>l*ratio<=100).pop()||5
    $('scale').style.width=(length*ratio)+'px';text('scale',length+' m')
    $('arrow').style.transform='rotate('+controls.getAzimuthalAngle()+'rad)'
  })
}
function marker(label,x,y){
  const safe=[...label.replace(/[,/?#%\\\x00-\x1f]+/g,' ').trim()].slice(0,54).join('')
  return [encodeURIComponent(safe||'Seoul'),(37.574-y/111320).toFixed(7),(126.977+x/(111320*Math.cos(37.574*Math.PI/180))).toFixed(7)].join(',')
}
function view(x,y,d=520,a=-.42,tilt=.82){
  controls.target.set(x,0,y)
  camera.position.set(x+Math.sin(a)*d*Math.sin(tilt),d*Math.cos(tilt),y+Math.cos(a)*d*Math.sin(tilt))
  controls.update();draw()
}
let audits=[],auditIndex=-1,ghost=null
function leaveCheck(){
  if(ghost)dispose(ghost)
  ghost=null;auditIndex=-1
  $('checkBody').hidden=true;$('openCheck').hidden=false
}
function showCheck(index){
  const row=audits[index]
  if(!row)return
  if(ghost)dispose(ghost)
  auditIndex=index
  const method={fit:'Fitted road edges',clear:'Removed obsolete solid',trim:'Trimmed outline',deck:'Open under the deck'}[row.method]
  select([row.name,'street check',row.x,row.y,'check-'+row.id,row.district+' · '+method],false)
  $('compare').href=row.map
  $('openCheck').hidden=true;$('checkBody').hidden=false
  text('checkCount','Street '+row.id+' of '+audits.length)
  text('checkNote',row.note)
  text('checkArea','Game overlap   '+row.area.toFixed(1)+' m²  →  '+row.remaining+' m²')
  const wash=new Batch()
  for(const [ring,holes] of row.previous)wash.solid(ring,holes,1.02,null,shade('#eb532a'))
  ghost=wash.mesh(scene,'prior')
  ghost.renderOrder=510
  ghost.material.transparent=true;ghost.material.opacity=.76
  ghost.material.depthTest=false;ghost.material.depthWrite=false
  ghost.visible=$('prior').checked
  view(row.x,row.y,125,-.27,.15)
}
function setupChecks(rows){
  audits=rows;$('checks').hidden=!rows.length
  $('openCheck').onclick=()=>showCheck(0)
  $('prevCheck').onclick=()=>showCheck((auditIndex+rows.length-1)%rows.length)
  $('nextCheck').onclick=()=>showCheck((auditIndex+1)%rows.length)
  $('prior').onchange=()=>{if(ghost){ghost.visible=$('prior').checked;draw()}}
  $('endCheck').onclick=()=>{
    const r=audits[auditIndex]
    if(r)select([r.name,'road',r.x,r.y,r.street,r.district],false)
    else leaveCheck()
    draw()
  }
}
let choice=0
function select(item,go=true){
  choice++
  if(item[1]!=='street check')leaveCheck()
  const a=anchors[item[4]]
  if(a)item=[a.name,item[1],a.x,a.y,item[4],['Kakao Map',a.comparison,a.alias].filter(Boolean).join(' · ')]
  if(selection?.[4]!==item[4])clearRoute()
  selection=item
  let [name,kind,x,y,id,description]=item
  text('kind',kind+' · '+id);text('title',name)
  const pin=marker(name,x,y)
  text('coords',pin.split(',').slice(1).join('   '))
  $('compare').href='https://map.kakao.com/link/map/'+pin
  $('listing').hidden=!name||!['building','start','landmark','road','front','rail','visit','exit','bus'].includes(kind)||/^(Street|Building) \d+$/.test(name)
  $('listing').href='https://map.kakao.com/link/search/'+encodeURIComponent('서울 '+(a?.alias||name))
  const start=routes?.[1][id]
  $('drive').hidden=!start||id==='start-yonsei'
  const shift=start?Math.hypot(start[1]-x,start[2]-y):0
  text('facts',[description,shift>1?'Road start '+shift.toFixed(1)+' m from pin':''].filter(Boolean).join(' · ')||'Game location · Awaiting review')
  $('carLink').hidden=!a||!start||shift<2
  carPin.visible=!$('carLink').hidden
  if(carPin.visible){
    $('carLink').href='https://map.kakao.com/link/map/'+marker('Car start',start[1],start[2])
    carPin.position.set(start[1],1.8,start[2])
  }
  const height=a?a.height:kind==='building'?parseFloat(description)||0:0
  focus.position.set(x,height+3,y)
  $('matches').hidden=true
  if(go){
    text('pinStatus','Loading game tiles…')
    clearRoute();view(x,y,Math.max(465,height*3))
  }
  draw()
}
function clearRoute(){
  if(overlay)dispose(overlay)
  overlay=null;$('routeBox').hidden=true
  draw()
}
function drive(){
  const [links,starts]=routes, [key,x,y,len,n]=starts[selection[4]],gate=starts['start-yonsei']
  const road=new Batch();let edge=key,prev=[x,y],last
  for(let j=0;j<n;j++){
    const row=links[edge]
    if(!row)throw Error('Missing game link '+edge)
    edge=row[0]
    const next=j===n-1?gate.slice(1,3):row.slice(1)
    if(last)road.join(last,prev,next,5,.99,shade('#b32561'))
    road.strip(prev,next,5,.99,shade('#b32561'));last=prev;prev=next
  }
  if(edge!==-1)throw Error('Route did not terminate')
  clearRoute();overlay=road.mesh(scene,'overlay')
  $('routeBox').hidden=false
  text('routeLength',(len/1000).toFixed(2)+' km · Yonsei')
  $('directions').href='https://map.kakao.com/link/by/car/'+marker(selection[0],x,y)+'/'+marker('연세대학교 정문',gate[1],gate[2])
  draw()
}
function inspect(event){
  const ray=new T.Raycaster()
  ray.setFromCamera(new T.Vector2(2*event.clientX/innerWidth-1,1-2*event.clientY/innerHeight),camera)
  const groups=[...loaded.values()].filter(Boolean)
  const [hit]=ray.intersectObjects(groups.flatMap(g=>g.children.filter(o=>o.visible)),false)
  if(hit){
    const {items,ends}=hit.object.userData
    const row=items[ends.findIndex(e=>e>hit.faceIndex)]
    if(row[1]==='road'){
      const chain=row[6],pin=hit.point
      let gap=Infinity,p
      for(let i=1;i<chain.length;i++){
        const seg=new T.Line3(vector(chain[i-1]),vector(chain[i]))
        const q=seg.closestPointToPoint(pin,true,new T.Vector3())
        if(q.distanceToSquared(pin)<gap){gap=q.distanceToSquared(pin);p=q}
      }
      if(p){select([row[0],row[1],p.x,p.z,row[4],row[5]],false);return}
    }
    select(row,false);return
  }
  const p=ray.ray.intersectPlane(new T.Plane(new T.Vector3(0,1,0),0),new T.Vector3())
  if(p)select(['Map point','position',p.x,p.z,'local','Selected on the ground plane'],false)
}
function lookup(){
  choice++
  const q=$('search').value.toLowerCase().trim(),list=$('matches')
  list.replaceChildren();list.hidden=!q
  if(!q)return
  let found=[]
  for(const r of addresses){
    const v=r[6]
    if(v.includes(q))found.push(r)
  }
  const score=r=>r[4]===q?-1:r[0].toLowerCase()===q?0:r[6].startsWith(q)?1:2
  found.sort((a,b)=>score(a)-score(b))
  for(const r of found.slice(0,12)){
    const button=document.createElement('button'),sub=document.createElement('small')
    button.textContent=anchors[r[4]]?.alias||r[0];sub.textContent=[r[1],r[4]].join(' · ');button.append(sub)
    button.onclick=async()=>{
      const token=++choice
      list.hidden=true
      $('search').value=''
      if(r[1]==='building'||r[1]==='road'){
        const [prefix,key,index]=r[4].split(':')
        const entry=(await load(key))[prefix==='b'?0:1].find(it=>it[0]===Number(index))
        if(token!==choice)return
        const passage=meta.passages?.[r[4]]
        if(passage)select([passage.name,r[1],r[2],r[3],r[4],passage.top+' m · Estimated · '+passage.type+' · Open underneath'])
        else select([...r.slice(0,5),prefix==='b'?entry[3]+' m · '+['Estimated','Source height','Register match'][entry[4]]:entry[2]+' · '+(entry[7]?widthLabel(entry[7],entry[8]):entry[3]+' m')])
      }else select(r)
    }
    list.append(button)
  }
  if(!found.length)list.textContent='No matches in game records'
}
async function init(){
  const bundle=await Promise.all([load('city'),load('anchors'),load('gate')])
  ;[meta,anchors,gateData]=bundle
  tiles=new Set(meta.tiles)
  scene=new T.Scene();scene.background=new T.Color('#e1e5db');scene.fog=new T.Fog('#e1e5db',880,2200)
  const canvas=$('map')
  renderer=new T.WebGLRenderer({canvas,antialias:true,alpha:false})
  renderer.setPixelRatio(Math.min(2,devicePixelRatio))
  camera=new T.PerspectiveCamera(46,1,.8,5200)
  controls=new MapControls(camera,canvas)
  controls.maxPolarAngle=1.2;controls.minDistance=45;controls.maxDistance=1380;controls.addEventListener('change',draw)
  const water=new Batch()
  for(const ring of meta.water)water.solid(ring,[],.02,null,shade('#82c4d1'))
  water.mesh(scene,'water')
  focus=new T.Mesh(new T.SphereGeometry(3.8,16,12),new T.MeshBasicMaterial({color:'#e7522c',depthTest:false}))
  carPin=new T.Mesh(new T.RingGeometry(3.5,6,36),new T.MeshBasicMaterial({color:'#006a76',side:T.DoubleSide,depthTest:false}))
  carPin.rotation.x=-Math.PI/2;carPin.visible=false;carPin.renderOrder=7;scene.add(carPin)
  focus.renderOrder=8;scene.add(focus)
  const resize=()=>{renderer.setSize(innerWidth,innerHeight);camera.aspect=innerWidth/innerHeight;camera.updateProjectionMatrix();draw()}
  window.addEventListener('resize',resize);resize()
  let at
  canvas.onpointerdown=e=>{at=[e.clientX,e.clientY];$('matches').hidden=true}
  canvas.onclick=e=>{if(at&&Math.hypot(e.clientX-at[0],e.clientY-at[1])<4)inspect(e)}
  const move=(s,a=controls.getAzimuthalAngle(),t=controls.getPolarAngle())=>view(controls.target.x,controls.target.z,controls.getDistance()*s,a,t)
  $('zoomIn').onclick=()=>move(.68);$('zoomOut').onclick=()=>move(1.48)
  $('north').onclick=()=>move(1,0)
  $('flat').onclick=()=>{const flat=controls.getPolarAngle()>.1;move(1,0,flat?.001:.82);text('flat',flat?'3D':'2D')}
  for(const id of layers)$(id).onchange=()=>{for(const g of loaded.values())if(g)visibility(g);draw()}
  $('layerButton').onclick=()=>$('layers').classList.toggle('show')
  $('drive').onclick=drive;$('clear').onclick=clearRoute
  $('about').onclick=()=>$('info').showModal()
  const t=meta.totals
  text('totals',fmt(t.buildings)+' building records, '+fmt(t.roads)+' road fragments, '+fmt(t.edges)+' directed links and '+fmt(t.points)+' points in the game inventory.')
  const opts=Object.entries(meta.index).map(([k,v])=>[...v,k])
  for(const key of meta.visits){
    const a=anchors[key]
    opts.push([a.name,'landmark',a.x,a.y,key,a.district])
  }
  opts.forEach((r,i)=>$('areas').add(new Option((i>=2?r[5]+' · ':'')+r[0],i)))
  $('areas').onchange=()=>{if($('areas').value!=='')select(opts[+$('areas').value]);$('areas').value=''}
  select(opts[0]);$('status').hidden=true
  const [book,drives,checks]=await Promise.all([load('search'),load('drives'),load('audits')])
  setupChecks(checks)
  routes=drives
  for(const [id,p] of Object.entries(meta.passages||{})){
    if(!p.top||book.some(row=>row[4]===id))continue
    const [_,key,index]=id.split(':')
    const block=(await load(key))[0].find(b=>b[0]===Number(index))
    book.push([p.name,'building',...block[8],id,p.type])
  }
  addresses=book.map(r=>[...r,[r[0],r[4],r[5],anchors[r[4]]?.alias].join(' ').toLowerCase()])
  $('search').disabled=false;$('search').oninput=lookup
  $('search').onkeydown=e=>{if(e.key==='Escape')$('matches').hidden=true;if(e.key==='Enter'&&!e.isComposing)$('matches').querySelector('button')?.click()}
  const hash=location.hash.slice(1)
  const target=addresses.find(r=>r[4]===hash&&routes[1][hash])
  if(/^check-[0-9]+$/.test(hash)&&checks.some(c=>hash==='check-'+c.id))showCheck(Number(hash.slice(6))-1)
  else select(target||selection,!!target)
}
init().catch(error)

