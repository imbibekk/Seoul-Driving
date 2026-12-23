import {publicCredits} from './pipeline/credits';
import {rmSync,readdirSync,existsSync} from 'node:fs';
import {defineConfig,type Plugin} from 'vite';
/** Source records that players never download: the game reads the packages in data/city made from them (pipeline/pack_city.ts, pipeline/pack_trips.ts). */
const leaveSources=():Plugin=>({name:'leave-sources',apply:'build',closeBundle(){
 const tiles='dist/data/seoul';if(existsSync(tiles))for(const f of readdirSync(tiles))if(/^-?\d+_-?\d+\.json$/.test(f))rmSync(`${tiles}/${f}`);
 if(existsSync('dist/trips'))for(const f of readdirSync('dist/trips'))if(f!=='index.json')rmSync(`dist/trips/${f}`);
 rmSync('dist/data/seoul-pois',{recursive:true,force:true});
 rmSync('dist/data/seoul',{recursive:true,force:true});for(const f of ['seoul-skyline','seoul-street-features'])rmSync(`dist/data/${f}.json`,{force:true});
 rmSync('dist/data/seoul-edges',{recursive:true,force:true});
 rmSync('dist/materials/sky.hdr',{force:true});
}});
export default defineConfig({envDir:false,base:'./',worker:{format:'es'},plugins:[leaveSources(),publicCredits()],build:{sourcemap:false,rollupOptions:{output:{manualChunks:{three:['three']}}}}});
