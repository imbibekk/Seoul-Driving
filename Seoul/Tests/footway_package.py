"""Exercise the Mac game without contacting a server. Save the captures and gameplay logs."""
from pathlib import Path
import argparse
import os
import re
import shutil
import subprocess
import time

from footways import ROOT,check_banks,check_assignments,check_paths,check_tiles,check_evidence,record

parser=argparse.ArgumentParser()
parser.add_argument('--app',type=Path,default=ROOT.parent/'Seoul.app')
parser.add_argument('--evidence',type=Path,help='Optional new folder to receive the captures and movement log')
parser.add_argument('--data-only',action='store_true')
parser.add_argument('--encounters',action='store_true',help='Save a close-up pedestrian encounter at a mapped corner in each district')
parser.add_argument('--regression',action='store_true',help='Also exercise all 25 bends, crosswalks and courier shifts')
args=parser.parse_args()
check_paths()
check_evidence()
check_banks()
check_assignments()
check_tiles()
if args.data_only:
    raise SystemExit(0)
exe=args.app.resolve()/'Contents/MacOS/Seoul'
if not exe.is_file():
    raise SystemExit('Select Seoul.app using --app or pass --data-only.')
dest=args.evidence or ROOT/'Saved/FootwayReview'/time.strftime('%Y%m%d-%H%M%S')
dest.mkdir(parents=True,exist_ok=False)
print('Test output',dest,flush=True)


def run(mode,ending):
    extra=['-ResX=1440','-ResY=810'] if mode in ('PavementReview','MedianReview','ShoeReview') else ['-ResX=704','-ResY=396']
    if mode=='ShoeReview':
        extra.append('-CrowdReview')
    cmd=[str(exe),'-'+mode,'-unattended','-NoP4','-RenderOffscreen','-windowed','-NoSound','-nosplash',
         '-NoScreenMessages','-stdout','-FullStdOutLogOutput','-ExecCmds=r.SkyLight.RealTimeReflectionCapture.TimeSlice 0',*extra]
    env={k:v for k,v in os.environ.items() if not k.endswith(('_KEY','_TOKEN','_ENV_FILE'))}
    logfile=dest/(mode+'.log')
    print(mode,'running',flush=True)
    with logfile.open('wb') as f:
        result=subprocess.run(cmd,env=env,stdout=f,stderr=subprocess.STDOUT,timeout=1500)
    text=logfile.read_text(errors='replace')
    assert result.returncode==0 and not re.search(r'PAVEMENT_ERR|_FAIL |CITY_DATA_ERROR|CITY_TILE_BAD|Fatal error:|Failed to compile Material',text,re.I),logfile
    assert ending in text,logfile
    assert 'CROWD_NET {routes} {vertices}'.format(**record('Network')) in text
    assert 'FOOTWAY_CROSSINGS {active} active, {additions} registered additions'.format(**record('Banks')) in text
    return text


def copy(source,name):
    file=dest/name
    shutil.copyfile(source,file)
    assert file.stat().st_size>50000 and file.read_bytes()[:8]==b'\x89PNG\r\n\x1a\n'


scene=run('PavementReview','PAVEMENT_END')
directory=Path(re.search(r'PAVEMENT_END (/.+)',scene).group(1).strip())
for i,s in enumerate(('After.png','After-Overhead.png','Crossing.png')):
    copy(directory/('Footway_%02d.png'%i),s)
assert 'SAJIK_WALK ' in scene and len(re.findall('PAVEMENT_VIEW ',scene))==3
gaps=[float(gap) for gap in re.findall(r'SAJIK_STOP [.\d-]+ [.\d-]+ ([.\d-]+)',scene)]
assert gaps and all(x>2.65 for x in gaps),gaps
print('Sajik crossing, vehicle centre to stop bar (m)',gaps,flush=True)
tour=run('MedianReview','MEDIAN_END 25 ')
count,dist,folder=re.search(r'MEDIAN_END 25 (\d+) ([\d.]+) (/.+)',tour).groups()
assert int(count)>20000 and float(dist)>500
seen=set()
for gu,code in re.findall(r'MEDIAN_SITE (\d+) (\d+) ',tour):
    game=record('GameplaySites')[int(gu)]
    assert any(r['legacy']==int(code) for r in game['cases'])
    seen.add(int(gu))
assert seen==set(range(25))
for i in range(1,26):
    name='District_%02d.png'%i
    copy(Path(folder.strip())/name,name)
print('Districts',len(seen),'positions',count,'distance (m)',dist,flush=True)
if args.regression:
    assert 'SIDEWALK_OK' in run('CrossReview','SIDEWALK_OK')
    assert run('CrowdReview','CROWD_OK 25').count('CROWD_PASS ')==25
    assert 'SHIFT_OK' in run('ShiftReview','SHIFT_OK')
if args.encounters:
    closeup=run('ShoeReview','CROWD_OK 25')
    assert closeup.count('CROWD_PASS ')==25 and closeup.count('CONTACT_TEST ')==25
    assert closeup.count('SHOE_VIEW ')==100 and closeup.count('SOLE_CONTACT ')==100
    assert 'SHOE_MATERIAL_MISSING' not in closeup
    folder=Path(re.search(r'CROWD_OK 25 (/.+)',closeup).group(1).strip())
    for i in range(25):
        for shot in ('Turn','Pass','Above','After'):
            assert (folder/f'{shot}_{i:02}.png').stat().st_size>50000
    print('25 encounters, 100 street-level views, 25 contact checks passed',flush=True)
print('All requested walking checks passed',flush=True)
