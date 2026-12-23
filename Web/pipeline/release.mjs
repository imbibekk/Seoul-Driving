// node pipeline/release.mjs [out=release] [--env file]…: checks dist and copies it to a folder that Vercel and Netlify both serve as it is.
// Files given with --env are only read to make sure none of their values were published. Values are never printed.
import {readFileSync,writeFileSync,readdirSync,lstatSync,existsSync,cpSync,mkdirSync} from 'node:fs';
import {join,extname,dirname} from 'node:path';
import {fileURLToPath} from 'node:url';
import {gunzipSync} from 'node:zlib';
const here=dirname(fileURLToPath(import.meta.url)),args=process.argv.slice(2),env=[];let out='release';
for(let i=0;i<args.length;i++)args[i]==='--env'?env.push(args[++i]):out=args[i];
if(existsSync(out)&&readdirSync(out).length)throw Error(`${out} is not empty. Use a new folder for each release.`);
const files=d=>readdirSync(d,{withFileTypes:true}).flatMap(f=>f.isDirectory()?files(join(d,f.name)):[join(d,f.name)]),list=files('dist');
const TYPES=new Set(['.json','.txt','.js','.html','.jpg','.png','.css','.glb','.hdr','.webp','.woff2','.bin']);
const PATTERNS={'private key':/-----BEGIN [A-Z ]*PRIVATE KEY-----/,'Google key':/AIza[\w-]{35}/,'AWS key':/\bAKIA[A-Z0-9]{16}\b/,'GitHub token':/\bgh[pousr]_[A-Za-z0-9]{36}/,'secret key':/\bsk[-_](?:live|proj|ant|test)?[-_]?[A-Za-z0-9_-]{24,}/,'Slack token':/xox[abpr]-[\w-]{10,}/,'signed token':/eyJ[\w-]{15,}\.eyJ[\w-]{15,}\.[\w-]{15,}/,'key in address':/[?&](?:api_?key|serviceKey|confmKey|access_token|authKey)=[\w%-]{8,}/i,'home folder':/\/Users\/[a-z]|\/home\/[a-z]+\/|[A-Z]:\\Users\\/,'source map':/sourceMappingURL=(?!data:)/};
const secrets=env.flatMap(f=>readFileSync(f,'utf8').split('\n').map(l=>/^\s*(?:export\s+)?([\w.]+)\s*=\s*["']?(.*?)["']?\s*$/.exec(l)).filter(m=>m&&m[2].length>=8&&!/^https?:\/\/[^?@]*$/.test(m[2])).flatMap(m=>[[m[1],m[2]],[m[1],encodeURIComponent(m[2])]]));
const problems=[];let bytes=0,unzipped=0;
for(const f of list){const s=lstatSync(f);if(s.isSymbolicLink()||f.split('/').some(p=>p.startsWith('.')))problems.push(f+': hidden file or link');if(!TYPES.has(extname(f)))problems.push(f+': unexpected file type');
 let b=readFileSync(f);bytes+=b.length;if(b[0]===31&&b[1]===139){b=gunzipSync(b);unzipped++;}const text=b.toString('latin1');
 // Pictures and models are scanned for the known values only: random bytes can look like a pattern.
 if(['.js','.json','.html','.css','.txt','.bin'].includes(extname(f)))for(const [name,re] of Object.entries(PATTERNS))if(re.test(text))problems.push(`${f}: looks like a ${name}`);
 for(const [name,value] of secrets)if(text.includes(Buffer.from(value).toString('latin1')))problems.push(`${f}: contains the value of ${name}`);}
if(problems.length){console.error(problems.join('\n'));process.exit(1);}
mkdirSync(out,{recursive:true});cpSync('dist',out,{recursive:true});
const rules=JSON.parse(readFileSync(join(here,'headers.json'),'utf8')),groups=[['/assets/',rules.immutable],...['materials','models','trips','data'].map(d=>[`/${d}/`,rules.content])];
writeFileSync(join(out,'_headers'),`/*\n${Object.entries(rules.all).map(([k,v])=>`  ${k}: ${v}`).join('\n')}\n`+groups.map(([p,v])=>`${p}*\n  Cache-Control: ${v}\n`).join(''));
writeFileSync(join(out,'vercel.json'),JSON.stringify({$schema:'https://openapi.vercel.sh/vercel.json',framework:null,buildCommand:null,installCommand:null,outputDirectory:'.',headers:[{source:'/(.*)',headers:Object.entries(rules.all).map(([key,value])=>({key,value}))},...groups.map(([p,value])=>({source:p+'(.*)',headers:[{key:'Cache-Control',value}]}))]},null,1));
console.log(`${list.length} files, ${(bytes/1e6).toFixed(1)} MB in ${out}. Looked inside ${unzipped} compressed files for ${Object.keys(PATTERNS).length} kinds of secret and ${secrets.length/2} known values: none found.`);
