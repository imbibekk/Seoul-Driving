"""Capture the 37 selected road starts in the signed game via its local driving agent."""
from pathlib import Path
from hashlib import sha256
import argparse, json, time, struct
from pilot_client import Game

def record(app,output,reference,start=0,stop=37):
    output.mkdir(parents=True,exist_ok=True)
    model=json.loads(reference.read_bytes())
    source=sha256(reference.read_bytes()).hexdigest()
    exe=sha256((app/'Contents/MacOS/Seoul').read_bytes()).hexdigest()
    entries=list(model['places'])+[model['campus']]+list(model['origins'])
    if len(entries)!=37:raise ValueError('Check city approach list')
    for idx,site in enumerate(entries[start:stop],start):
        origin=site['index']
        label=('Approach' if idx<11 else 'District')+'-'+str(site['number'])
        flat=output/(label+'.json')
        shot=output/(label+'.png')
        if flat.exists() and shot.exists():
            chk=json.loads(flat.read_bytes())
            if chk['app']==exe and chk['model']==source and chk['sha256']==sha256(shot.read_bytes()).hexdigest():continue
            raise ValueError('Use a new output folder')
        print(label,origin,flush=True)
        game=Game(app,render='offscreen',test=True)
        try:
            game.start(origin)
            # Let detailed tiles, moving traffic, textures and exposure settle.
            game.command('stop',timeout=45.)
            time.sleep(2.65)
            p=game.command('state',timeout=45.)
            if p['origin_index']!=origin:raise ValueError('Unexpected spawn')
            fields=('origin_index','east_m','south_m','z_m','bearing_deg','lat','lon')
            entry={k:p[k]for k in fields}
            frame=game.screenshot()
            raw=frame.read_bytes()
            w,h=struct.unpack_from('>II',raw,16)
            if w<1080 or h<600 or len(raw)<80000:raise ValueError('Check display configuration')
            q=game.command('state',timeout=45.)
            if abs(p['east_m']-q['east_m'])+abs(p['south_m']-q['south_m'])>.3:raise ValueError('Camera moved')
            entry.update(shot=shot.name,sha256=sha256(raw).hexdigest(),model=source,app=exe,
                latitude_reference=round(entry['lat'],7),longitude_reference=round(entry['lon'],7),
                url='https://map.kakao.com/link/roadview/%.7f,%.7f'%(entry['lat'],entry['lon']))
            shot.write_bytes(raw)
            flat.write_text(json.dumps(entry,ensure_ascii=False,indent=2)+'\n')
            print('OK',w,h,round(entry['bearing_deg'],1),flush=True)
        finally:game.close()
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ('app','output','reference'):parser.add_argument('--'+key,type=Path,required=True)
    parser.add_argument('--start',type=int,default=0)
    parser.add_argument('--stop',type=int,default=37)
    record(**vars(parser.parse_args()))
