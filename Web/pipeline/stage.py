"""Stage only a clean Vite build in the Vercel Build Output format."""
import json,sys,shutil
from pathlib import Path
root=Path(sys.argv[1]).resolve()
assert (root/'.vercel/project.json').is_file()
stage=root/'.vercel/output'
assert not stage.exists(), 'Use an empty output directory for each release'
for f in Path('dist').rglob('*'):
 assert not f.is_symlink() and not f.name.startswith('.'),f
 if f.is_file():assert f.suffix in ('.json','.txt','.js','.html','.jpg','.css','.glb','.hdr','.webp'),f
shutil.copytree('dist',stage/'static')
headers={'X-Content-Type-Options':'nosniff','Referrer-Policy':'no-referrer','Permissions-Policy':'camera=(), microphone=(), geolocation=()',
 'Content-Security-Policy':"default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline' https://fonts.googleapis.com; img-src 'self' blob: data:; font-src 'self' https://fonts.gstatic.com; connect-src 'self' blob: data: https://api.open-meteo.com https://air-quality-api.open-meteo.com; worker-src 'self' blob:; object-src 'none'; base-uri 'none'; form-action 'none'"}
(stage/'config.json').write_text(json.dumps({'version':3,'routes':[
 {'src':'/(.*)','headers':headers,'continue':True},
 {'src':'/assets/(.*)','headers':{'Cache-Control':'public, max-age=31536000, immutable'},'continue':True},
 {'src':'/(materials|models|trips|data)/(.*)','headers':{'Cache-Control':'public, max-age=1800, must-revalidate'},'continue':True},
 {'handle':'filesystem'}]}))
