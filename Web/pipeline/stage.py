"""Stage only a clean Vite build in the Vercel Build Output format."""
import json,sys,shutil
from pathlib import Path
root=Path(sys.argv[1]).resolve()
assert (root/'.vercel/project.json').is_file()
stage=root/'.vercel/output'
assert not stage.exists(), 'Use an empty output directory for each release'
for f in Path('dist').rglob('*'):
 assert not f.is_symlink() and not f.name.startswith('.'),f
 if f.is_file():assert f.suffix in ('.json','.txt','.js','.html','.jpg','.png','.css','.glb','.hdr','.webp','.woff2','.bin'),f
shutil.copytree('dist',stage/'static')
rules=json.loads((Path(__file__).parent/'headers.json').read_text());headers=rules['all']
(stage/'config.json').write_text(json.dumps({'version':3,'routes':[
 {'src':'/(.*)','headers':headers,'continue':True},
 {'src':'/assets/(.*)','headers':{'Cache-Control':rules['immutable']},'continue':True},
 {'src':'/(materials|models|trips|data)/(.*)','headers':{'Cache-Control':rules['content']},'continue':True},
 {'handle':'filesystem'}]}))

# Only public map identifiers go into the function. Production secrets are
# injected by Vercel at runtime, never by Vite or this packaging step.
import gzip
def dataset(name):
 return json.loads(gzip.decompress((Path('public/data/municipal')/(name+'.bin')).read_bytes()))
traffic=dataset('traffic')
catalog={'roads':json.loads((Path(__file__).parent/'topis-roads.json').read_text()),'sites':[[s[0],s[5:]] for s in traffic['sites']],
         'zones':[s[:2] for s in traffic['zones']],
         'links':traffic['ids'],'routes':[r[0] for r in dataset('buses')['lines']]}
fn=stage/'functions/api/observations.func'
fn.mkdir(parents=True)
for src,dst in [('live-function.cjs','index.js'),('observations.cjs','observations.cjs')]:
 shutil.copyfile(Path(__file__).parent/src,fn/dst)
(fn/'catalog.json').write_text(json.dumps(catalog,separators=(',',':')))
(fn/'.vc-config.json').write_text(json.dumps({'runtime':'nodejs24.x','handler':'index.js',
 'launcherType':'Nodejs','shouldAddHelpers':False,'maxDuration':20,'regions':['icn1']}))
