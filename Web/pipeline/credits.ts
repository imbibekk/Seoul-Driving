import {readFileSync,readdirSync,statSync} from 'node:fs';
import type {Plugin} from 'vite';

// Keep the public credits available without GitHub access. Publish only the
// named documents and codecs below, never the repository or filesystem root.
const read = (path:string) => readFileSync(path,'utf8');
function notices() {
  const files = ['city','pois','trips','wide'].flatMap(dir =>
    readdirSync('public/data/'+dir).filter(name=>name.endsWith('.bin')).sort()
      .map(name=>'data/'+dir+'/'+name));
  files.push('data/gwanghwamun.json','data/landmarks.json','data/seoul-corridor.json',
    'data/seoul-subway.json','data/seoul-landmark-pois.json','trips/index.json');
  for(const file of files) if(!statSync('public/'+file).size) throw Error('Empty data file '+file);
  const index = {
    credits: '© OpenStreetMap contributors · https://www.openstreetmap.org/copyright',
    license: 'OSM-derived database · https://opendatacommons.org/licenses/odbl/1-0/',
    otherSources: 'credits.html',
    instructions: [
      'Resolve each file relative to this index. JSON is plain text. Decompress .bin files with gzip first.',
      'pois and wide contain JSON. For city and trips, download the matching decoder, remove the .txt suffix and run your .mjs script with node --experimental-transform-types (Node.js 24).',
      'Call unpackTile (city) or unpackTrip (trips) with the decompressed Uint8Array.',
      '목록의 상대 경로로 파일을 받고 .bin은 gzip으로 압축을 푸세요. city와 trips는 아래 코덱으로 읽습니다. Node.js 24에서 --experimental-transform-types 옵션을 사용하세요.'
    ],
    decoders:{city:'licenses/city-pack.ts.txt',trips:'licenses/trip-pack.ts.txt'},
    files
  };
  const assets:Record<string,string> = {
    'map-data.json': JSON.stringify(index,null,2),
    'licenses/browser.txt': [read('ATTRIBUTION.md'),read('node_modules/three/LICENSE'),
      read('src/fonts/DMSans-OFL.txt'),read('src/fonts/Manrope-OFL.txt'),
      read('public/licenses/tokyo-MIT.txt'),read('public/models/people/ROCKETBOX-LICENSE.txt')].join('\n\n'),
    'licenses/native.txt': read('../Seoul/CREDITS.md'),
    'licenses/city-pack.ts.txt': read('src/city-pack.ts'),
    'licenses/trip-pack.ts.txt': read('src/trip-pack.ts')
  };
  return assets;
}

export function publicCredits():Plugin {
  return {
    name:'public-credits',
    generateBundle(){
      for(const [fileName,source] of Object.entries(notices()))
        this.emitFile({type:'asset',fileName,source});
    },
    configureServer(server){
      const assets=notices();
      server.middlewares.use((req,res,next)=>{
        const path=req.url?.split('?')[0].slice(1) ?? '';
        if(!Object.hasOwn(assets,path))return next();
        res.setHeader('Content-Type',(path.endsWith('.json')?'application/json':'text/plain')+'; charset=utf-8');
        res.end(assets[path]);
      });
    }
  };
}
