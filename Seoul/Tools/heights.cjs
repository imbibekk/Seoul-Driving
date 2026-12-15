const fs=require('fs')
const esbuild=require('esbuild')
const Module=require('module')
const bundle=esbuild.buildSync({entryPoints:['Reference/terrain.js'],platform:'node',bundle:true,write:false})
const mod=new Module('terrain');mod._compile(bundle.outputFiles[0].text,'terrain.cjs')
const {height}=mod.exports
let z0=height(-51.09,-59.90), rows=[]
for(let v=-500;v<=500;v+=2){
 let row=[]
 for(let u=-600;u<=600;u+=2)row.push(+((height(-51.09+.730*u+.683*v,-59.90-.683*u+.730*v)-z0)).toFixed(4))
 rows.push(row)
}
fs.writeFileSync('Reference/grade.json',JSON.stringify(rows))
