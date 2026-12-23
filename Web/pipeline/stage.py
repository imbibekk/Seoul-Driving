"""Stage only a clean Vite build in the Vercel Build Output format."""
import json,sys,shutil
from pathlib import Path
root=Path(sys.argv[1]).resolve()
assert (root/'.vercel/project.json').is_file()
stage=root/'.vercel/output'
assert not stage.exists(), 'Use an empty output directory for each release'
for f in Path('dist').rglob('*'):
 assert not f.is_symlink() and not f.name.startswith('.'),f
 if f.is_file():assert f.suffix in ('.json','.txt','.js','.html','.jpg','.css','.glb','.hdr','.webp','.woff2','.bin'),f
shutil.copytree('dist',stage/'static')
rules=json.loads((Path(__file__).parent/'headers.json').read_text());headers=rules['all']
(stage/'config.json').write_text(json.dumps({'version':3,'routes':[
 {'src':'/(.*)','headers':headers,'continue':True},
 {'src':'/assets/(.*)','headers':{'Cache-Control':rules['immutable']},'continue':True},
 {'src':'/(materials|models|trips|data)/(.*)','headers':{'Cache-Control':rules['content']},'continue':True},
 {'handle':'filesystem'}]}))
