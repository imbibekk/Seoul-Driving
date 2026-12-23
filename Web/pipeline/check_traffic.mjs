// Original problem cases + every origin to Yonsei. --remaining selects the complement.
import {gunzipSync} from 'node:zlib';
import {availableParallelism} from 'node:os';
import {readdirSync,readFileSync} from 'node:fs';
import {spawn} from 'node:child_process';
import {createInterface} from 'node:readline';

const regressions=[
 '0-5','1-5','3-8','3-10','4-3','4-5','4-11','6-1','8-8','9-10','10-9','10-10',
 '11-7','11-9','12-3','12-7','14-3','15-2','15-10','16-3','16-5','16-7','17-5',
 '18-1','18-2','18-10','18-11','21-9','22-5','23-10','24-3','24-11','25-5',
];
const all=process.argv.includes('--all'),remaining=process.argv.includes('--remaining');
if(all&&remaining)throw Error('Pick --remaining or --all');
const focused=new Set([...regressions,...Array.from({length:26},(_,i)=>i+'-11')]);
const directory='public/data/trips';
const routes=new Set(readdirSync(directory).filter(f=>f.endsWith('.bin')).map(f=>f.slice(0,-4)));
for(let from=0;from<26;from++)for(let to=1;to<=11;to++){
 const key=from+'-'+to;
 if(!routes.has(key))throw Error('Missing game route '+key);
}
if(routes.size!==286||focused.size!==56)throw Error('Unexpected route count');
const expected=all?routes:remaining?new Set([...routes].filter(k=>!focused.has(k))):focused;
function mappedDistance(key){
 // Read the SDT1 header without decoding the arrays of sampled positions.
 const bytes=gunzipSync(readFileSync(directory+'/'+key+'.bin'));
 if(bytes.toString('ascii',0,4)!=='SDT1')throw Error('Unknown trip format for '+key);
 const {trip}=JSON.parse(bytes.toString('utf8',8,8+bytes.readUInt32LE(4)));
 return Math.round(trip.length);
}
const seen=new Set(),issues=[];
function check(line){
 const r=JSON.parse(line);
 if(!expected.has(r.key)||seen.has(r.key))throw Error('Unexpected or duplicate route '+r.key);
 seen.add(r.key);
 if(r.result!=='arrived'||r.contacts!==0||r.firstContact||r.hit||
    r.of!==mappedDistance(r.key)||!Number.isFinite(r.metres)||Math.abs(r.of-r.metres)>6||
    !Number.isFinite(r.seconds)||r.seconds<=0||!Number.isFinite(r.longestWait)||r.longestWait>240)issues.push(r);
}
async function run(shard){
 const child=spawn(process.execPath,['--import','tsx','pipeline/drive_traffic.ts',shard,...expected],
  {stdio:['ignore','pipe','inherit'],env:{...process.env,TRACE:''}});
 const done=new Promise(resolve=>child.once('close',resolve));
 for await(const line of createInterface({input:child.stdout})){check(line);console.log(line);}
 if(await done!==0)throw Error('Failed traffic simulation '+shard);
}
const report=process.argv.indexOf('--report');
if(report>=0){
 for(const line of readFileSync(process.argv[report+1],'utf8').split(/\r?\n/))if(line.trim())check(line);
}else{
 const jobs=Number(process.env.JOBS??Math.min(6,availableParallelism()));
 if(!Number.isInteger(jobs)||jobs<1||jobs>expected.size)throw Error('Invalid JOBS');
 await Promise.all(Array.from({length:jobs},(_,i)=>run((i+1)+'/'+jobs)));
}
const missing=[...expected].filter(k=>!seen.has(k));
console.error(JSON.stringify({expected:expected.size,clean:seen.size-issues.length,missing,issues}));
if(issues.length||missing.length)process.exitCode=1;
