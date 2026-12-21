"""Run each release shortcut offscreen. Compare actual player positions in the
Development build with the drive and walking records. No gameplay test mode is
enabled. Unreal prints just the player's root component and exits on startup.
"""
import argparse
import csv
import math
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile

from footways import ROOT, record, routes


def point(nodes,s):
    for a,b in zip(nodes,nodes[1:]):
        length=math.dist(a,b)
        if s<=length:
            return tuple(x+(y-x)*s/length for x,y in zip(a,b))
        s-=length
    raise ValueError('Outside the route')


def walking_starts(corners):
    selected={turn['id'] for d in corners for turn in d['corners']}
    lines={}
    for i,_,_,_,raw in routes():
        if i in selected:
            lines[i]=[(x,y) for x,y,_ in struct.iter_unpack('<fff',raw)]
    assert len(lines)==len(selected)
    observed=[]
    for d in corners:
        alternatives=[]
        for turn in d['corners']:
            mid=turn['leave']+.72
            line=lines[turn['id']]
            x,y=point(line,mid)
            p,q=point(line,mid+2.)
            length=math.hypot(p-x,q-y)
            u,v=(p-x)/length,(q-y)/length
            for side in (1.37,-1.37):
                alternatives.append((turn['id'],(x+3.68*u-v*side,y+3.68*v+u*side)))
        observed.append(alternatives)
    return observed


def run(release,output):
    app=release/'Seoul.app/Contents/MacOS/Seoul'
    assert app.is_file()
    sites=record('GameplaySites')
    corners=record('Corners')
    starts=walking_starts(corners)
    with tempfile.TemporaryDirectory(prefix='Seoul boot ') as work:
        work=Path(work)
        probe=work/'Review.app'
        script=probe/'Contents/MacOS/Seoul'
        script.parent.mkdir(parents=True)
        script.write_text('''#!/bin/bash
exec "$GAME_UNDER_TEST" "$@" -RenderOffscreen -unattended -NoSound -stdout -FullStdOutLogOutput "-ExecCmds=getall SceneComponent RelativeLocation NAME=Centre,Quit"
''')
        script.chmod(0o755)
        env={k:v for k,v in os.environ.items() if k in ('PATH','HOME','USER','LANG','LOGNAME','TMPDIR')}
        env.update(SEOUL_APP=str(probe),GAME_UNDER_TEST=str(app))
        def boot(file):
            result=subprocess.run([str(file)],cwd=work,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=600)
            text=result.stdout.decode(errors='replace')
            assert result.returncode==0 and not re.search(r'CITY_DATA_ERROR|CITY_TILE_BAD|PAVEMENT_ERR|Fatal error:',text),file
            assert 'FOOTWAY_CROSSINGS {active} active, {additions} registered additions'.format(**record('Banks')) in text,file
            match=re.findall(r'MetroDriver_\d+\.Centre\.RelativeLocation = \(X=([-\d.]+),Y=([-\d.]+),Z=([-\d.]+)\)',text)
            assert len(match)==1,(file,match)
            return tuple(float(v)/100. for v in match[0][:2]),text

        output.parent.mkdir(parents=True,exist_ok=True)
        with output.open('w',encoding='utf-8-sig',newline='') as f:
            w=csv.writer(f,lineterminator='\n')
            w.writerow(['district','start','old_route_or_current_walk','player_east_m','player_south_m','target_distance_m'])
            for i in [12,*range(12),*range(13,25)]:
                name=sites[i]['name']
                assert name==corners[i]['name']
                file=f'{i+1:02d} {name}.command'
                xy,text=boot(release/'On Foot'/file)
                error,key=min((math.dist(xy,pos),k) for k,pos in starts[i])
                assert error<.01,(name,'walk',key,error)
                w.writerow([name,'on foot',key,*map(lambda x:round(x,4),xy),round(error,4)])
                print('On foot',name,key,'placement error',round(error,5),'m',flush=True)
                xy,text=boot(release/'Launch'/file)
                if i==12:
                    label='Sajik-ro'
                    old=sites[i]['cases'][0]['legacy']
                    dist=math.dist(xy,(-237.29,-197.98))
                    assert dist<.01,(name,label,xy)
                else:
                    label='drive'
                    match=re.search(r'MEDIAN_SITE (\d+) (\d+) ',text)
                    assert match and int(match[1])==i,name
                    old=int(match[2])
                    dest=next(v['point'] for v in sites[i]['cases'] if v['legacy']==old)
                    dist=math.dist(xy,dest)
                    assert dist<=47.02,(name,dist)
                w.writerow([name,label,old,*map(lambda x:round(x,4),xy),round(dist,4)])
                f.flush()
                print('Drive',name,old,'target distance',round(dist,3),'m',flush=True)
    print('All 50 installed shortcut positions verified.')


if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('release',type=Path,nargs='?',default=ROOT.parent)
    p.add_argument('--output',type=Path,default=ROOT/'Saved/Access/Walking.csv')
    args=p.parse_args()
    run(args.release.resolve(),args.output.resolve())
