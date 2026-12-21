"""Extract the game's OpenStreetMap shorelines for the offline map."""
import argparse
import json
from pathlib import Path
from pilot_client import DATA


def shorelines(file, out):
    manifest = json.loads(file.read_bytes())
    rings = [dict(way_or_relation=r['id'],name=r.get('name',''),ring=r['ring'])
             for r in manifest['areas'] if r['kind']=='water' and len(r['ring'])>=3]
    if not any(r['name']=='한강' for r in rings):
        raise ValueError('Missing Han River')
    dest = dict(source=manifest['source'],url=manifest['sourceURL'],
                sha256=manifest['sha256'],water=rings)
    out.write_text(json.dumps(dest,ensure_ascii=False,separators=(',',':'))+'\n')
    print(len(rings),'mapped shorelines')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('manifest',type=Path)
    p.add_argument('--out',type=Path,default=DATA/'River.json')
    a=p.parse_args()
    shorelines(a.manifest,a.out)
