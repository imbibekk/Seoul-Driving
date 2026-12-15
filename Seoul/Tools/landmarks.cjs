// Convert only the supplied seoul-drive snapshot's procedural landmarks.
// Reuses its local Three.js installation and takes no network dependencies.
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const ref=path.resolve(process.argv[2]),read=f=>fs.readFileSync(path.join(ref,f),'utf8');
const local=require('node:module').createRequire(path.join(ref,'package.json'));
const esbuild=local('esbuild'),T=local('three');
const city=read('src/city.ts').split('\n');
const extract=(a,b)=>city.slice(a-1,b).join('\n');
const pilot=[extract(29,30),extract(216,216),extract(355,423)].join('\n').split('\n').filter(l=>!l.includes('labelMesh(')).join('\n')
const landmarks=read('src/landmarks.ts')
const digest=crypto.createHash('sha256').update(pilot+landmarks).digest('hex')
if(digest!=="bc50e8499dfec8da776fb60ffc006a934d429aa9d4867dcf4131c7519912cb7b"){console.log('Review source snapshot',digest);process.exit(1)}
const facade=read('src/sejong-facade.ts');
if(crypto.createHash('sha256').update(facade).digest('hex')!=='18de89fdb71041d6ab2dd0115a665c7e7293dcbc0ce3e43d4c1eb6d4e41516b7')throw new Error('Check Sejong geometry')
const code=landmarks+facade.split('\n').slice(2).join('\n').replace('const batch=new Batch();','const batch=globalBatch;')+`
let globalBatch;export function plaza(batch){globalBatch=batch;
const project=(lat,lon)=>({x:(lon-126.977)*111320*Math.cos(37.574*Math.PI/180),z:-(lat-37.574)*111320})
`+pilot+'\n}'
const source=esbuild.buildSync({stdin:{contents:code,loader:'ts',resolveDir:ref},write:false,bundle:true,format:'cjs',platform:'node',external:['three','three/*']}).outputFiles[0].text;
const api={};new Function('module','require',source)(api,local);
const vertex=[],blocks=[]
function encode(g,m){
 const rgb=m.color.getHex(),part=m.metalness>.35?1:0
 const pos=g.getAttribute('position'),idx=g.index
 function push(a,b,c){
  // Swap Y/Z to Unreal, retaining Three.js's front face with reversed winding.
  const id=pos.getX(a)>10000?1:pos.getX(a)<-2500?3:pos.getZ(a)>2100?2:0
  if(!blocks[id])blocks[id]=[]
  const arr=blocks[id]
  arr.push((part<<24)|rgb)
  for(let p of [a,c,b])arr.push(pos.getX(p),pos.getZ(p),pos.getY(p))
 }
 if(idx)for(let i=0;i<idx.count;i+=3)push(idx.getX(i),idx.getX(i+1),idx.getX(i+2))
 else for(let i=0;i<pos.count;i+=3)push(i,i+1,i+2)
}
const batch={
 add:encode,
 box(x,y,z,w,h,d,m,yaw=0){encode(new T.BoxGeometry(w,h,d).rotateY(yaw).translate(x,y,z),m)},
 cylinder(x,y,z,r,h,m){encode(new T.CylinderGeometry(r,r,h,12).translate(x,y,z),m)}
};
batch.flush=()=>{};
api.exports.plaza(batch);
api.exports.makeSejongFacades(JSON.parse(read('public/data/gwanghwamun.json')).buildings)
const plaza=JSON.parse(city[301].split('=')[1].split(';')[0]);
const slab=new T.Shape(plaza.map(p=>new T.Vector2(p[0],-p[1])));
encode(new T.ExtrudeGeometry(slab,{depth:.182,bevelEnabled:false}).rotateX(-Math.PI/2),new T.MeshStandardMaterial({color:0xada99c}));
const stone=new T.MeshStandardMaterial({color:0x938e82}),grass=new T.MeshStandardMaterial({color:0x526948});
for(let z=-60;z<375;z+=58){
 const x=z<190?-48:-25;batch.box(x,.275,z,8.3,.26,31,grass);batch.box(x-4.6,.27,z,1,.2,32,stone);batch.box(x,.53,z+16.25,7,.7,1.2,stone)
}
for(let z=-100;z<368;z+=4){
 const x=z<200?-54:-27;batch.box((x-6)/2,.189,z,-x-6,.021,.042,stone)
}

(async()=>{
 const group=await api.exports.makeLandmarks({height:()=>0},JSON.parse(read('public/data/landmarks.json')))
 group.traverse(mesh=>{
  if(mesh.isMesh)encode(mesh.geometry,mesh.material)
  if(mesh.isLineSegments){
   const p=mesh.geometry.attributes.position
   for(let i=0;i<p.count;i+=2){
    const a=new T.Vector3().fromBufferAttribute(p,i),b=new T.Vector3().fromBufferAttribute(p,i+1);
    if(a.distanceTo(b)<.07)continue;
    const centre=a.clone().lerp(b,.5),v=b.clone().sub(a)
    const bar=new T.BoxGeometry(.15,v.length(),.155).applyQuaternion(new T.Quaternion().setFromUnitVectors(new T.Vector3(0,1,0),v.normalize())).translate(...centre.toArray())
    encode(bar,mesh.material)
   }
  }
 })
 const chunks=blocks.map((arr,j)=>{
  let n=arr.length/10;console.log('Landmark',j,n,'triangles');const data=Buffer.alloc(4+arr.length*4);data.writeInt32LE(n)
  for(let i=0;i<arr.length;i++){
   if(!Number.isFinite(arr[i]))throw new Error('Invalid vertex')
   if(i%10===0)data.writeUInt32LE(arr[i],4+i*4)
   else data.writeFloatLE(arr[i],4+i*4)
  }return data
 })
 if(chunks.length!==4)throw new Error('Missing landmark')
 fs.writeFileSync(path.resolve(__dirname,'../Content/Metro/Landmarks.bin'),Buffer.concat(chunks))
})()
