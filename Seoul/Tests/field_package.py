"""Run the packaged game without credentials and inspect gameplay, including optional long travel sweeps."""
from pathlib import Path
import argparse,os,subprocess,re,tempfile,time,sys

root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser()
parser.add_argument('--app',type=Path,default=root.parent/'Seoul.app')
parser.add_argument('--sources',type=Path,help='Optional directory of original Seoul downloads')
parser.add_argument('--approaches',action='store_true',help='Test every selectable road profile and compare the actual driving start')
parser.add_argument('--access',action='store_true',help='Also drive every junction and walk each bus stop, metro and city area')
args=parser.parse_args()
exe=args.app.resolve()/'Contents/MacOS/Seoul'
if not exe.is_file():raise SystemExit('Select a packaged Seoul.app using --app')
logs=root/'Saved/Logs'
logs.mkdir(parents=True,exist_ok=True)

def check(mode,end,token=None,n=None,flags=()):
    logfile=logs/('Field-'+mode+'-'+time.strftime('%Y%m%d-%H%M%S')+'.log')
    print(mode,logfile,flush=True)
    extra=['-RenderOffscreen','-windowed']+(['-ResX=1440','-ResY=810'] if mode in ('FieldReview','DistrictTourReview') else ['-ResX=448','-ResY=252'])
    option='SiteReview' if mode=='ApproachReview' else mode
    cmd=[str(exe),'-'+option,*flags,'-unattended','-NoP4','-NoSound','-nosplash','-stdout','-FullStdOutLogOutput',
         '-ExecCmds=r.SkyLight.RealTimeReflectionCapture.TimeSlice 0',*extra]
    env={k:v for k,v in os.environ.items() if not k.endswith(('_KEY','_TOKEN','_ENV_FILE'))}
    with logfile.open('wb') as f:
        run=subprocess.run(cmd,stdout=f,stderr=subprocess.STDOUT,env=env)
    text=logfile.read_text(errors='replace')
    if run.returncode or end not in text or re.search(r'(FIELD|BOARD|SITE|TRAVEL)_ERR|CITY_DATA_ERROR|Fatal error:|Failed to compile Material',text,re.I):
        raise SystemExit(f'{mode} failed. See {logfile}')
    if token and text.count(token)!=n:raise SystemExit(f'Unexpected count for {token}. See {logfile}')
    if mode=='FieldReview':
        folder=Path(re.search(r'FIELD_END .*?  (/.+)',text).group(1).strip())
        for i in (*range(16),17,18,19,20):
            if not (folder/('Crossing_%02d.png'%i)).is_file():raise SystemExit('Missing screenshot '+str(i))
        if 'FIELD_VISIT 99 speed 8.33' not in text:raise SystemExit('Unexpected Gwanghwamun speed')
        print('Captures',folder)
    if mode=='DistrictTourReview':
        if 'TOUR_SITE_MISMATCH' in text:raise SystemExit('Unexpected junction during tour')
        folder=Path(re.search(r'TOUR_END .*?  (/.+)',text).group(1).strip())
        if len(list(folder.glob('District_*.png')))!=25:raise SystemExit('Missing district frames')
    if mode=='BusAccessReview' and 'ROUTES_VALID 37404' not in text:raise SystemExit('Bus selection regression')
    if mode=='TravelReview' and 'TRAVEL_PLANS 1625 across 5 clocks' not in text:raise SystemExit('Timetable regression')
    return logfile

with tempfile.TemporaryDirectory(prefix='seoul-tests-') as tmp:
    for unit in ('field_signals','metro_schedule','hangang_schedule'):
        output=Path(tmp)/unit
        subprocess.run(['clang++','-std=c++20','-Wall','-Wextra','-Werror',str(root/'Tests'/(unit+'.cpp')),'-o',str(output)],check=True)
        subprocess.run([str(output)],check=True)
    for test in ('field_live.py','field_data.py'):
        args_=([str(args.sources)] if args.sources and test=='field_data.py' else [])
        subprocess.run([sys.executable,'-B',str(root/'Tests'/test),*args_],check=True)
check('FieldReview','FIELD_END','FIELD_GAME ',20)
if args.access:
    check('DistrictTourReview','TOUR_END 25 sites','TOUR_STOP ',25)
    travel=check('TravelReview','TRAVEL_END exits 326 areas 120','TRAVEL_OK ',446)
    sites=check('SiteReview','SITE_END visits 1698 pass 1698','SITE_OK ',1698)
    stops=check('BusAccessReview','BOARD_END visits 11101 pass 11101 street 11009 ferry 8 virtual 84','BOARD_OK ',11101,('-CheckBoardingIds',))
    sys.path.insert(0,str(root/'Tools'))
    from field_access import export
    export(root/'Saved/Access', [travel,sites,stops])
if args.approaches:
    report=check('ApproachReview','SITE_END visits 2471 pass 2471','PROFILE_TEST ',2471,('-ReviewApproaches',))
    sys.path.insert(0,str(root/'Tools'))
    from field_approaches import report as export_approaches
    export_approaches(report,root/'Saved/Access')
print('All requested checks passed.')
