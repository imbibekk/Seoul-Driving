"""Check the installed Mac shortcut arguments. Optionally run the exact scenes offscreen."""
from pathlib import Path
import argparse, os, secrets, shutil, tempfile, subprocess, sys

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Tools'))
from pilot_client import safe_environment

TESTS=[('Yonsei',[],'-Yonsei'),('Landmarks',[],'-Place=1'),('Civic tour',['10'],'-Civic=10'),('Seasons',[],'-SeasonTrip=1')]


def check(folder,save=None):
    app=folder/'Seoul.app'
    binary=app/'Contents/MacOS/Seoul'
    assert os.access(binary,os.X_OK)
    if save:save.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory() as raw:
        # First record the arguments assembled by the real command files.
        fake=Path(raw)/'Contents/MacOS/Seoul'
        fake.parent.mkdir(parents=True)
        fake.write_text('#!/bin/bash\nprintf "%s\\n" "$@"\n')
        fake.chmod(0o700)
        env=dict(safe_environment(),SEOUL_APP=raw)
        for index,(name,argv,expected) in enumerate(TESTS):
            launcher=folder/(name+'.command')
            assert os.access(launcher,os.X_OK)
            flag=subprocess.check_output([launcher,*argv],env=env,text=True).splitlines()
            assert expected in flag and '-FieldData' in flag and '-windowed' in flag
            assert all(s.startswith('-') for s in flag)
            print(name,*flag,flush=True)
            if not save:continue
            tag='SeoulLaunch'+secrets.token_hex(8)
            options=['-RenderOffscreen','-unattended','-NoSound','-NoPause','-NoCrashDialog',
                '-NoAnalytics','-NoLiveCoding','-FullStdOutLogOutput','-stdout','-ForceRes',
                '-benchmark','-FPS=30','-seconds=2','-ExecCmds=Shot showui filename='+tag+' -nosuffix']
            log=save/(name+'.log')
            with log.open('wb') as stream:
                result=subprocess.run([binary,*flag,*options],cwd=folder/'Seoul',env=safe_environment(),
                            stdin=subprocess.DEVNULL,stdout=stream,stderr=subprocess.STDOUT,timeout=90)
            text=log.read_text(errors='replace')
            assert not result.returncode and 'CITY_DATA_ERROR' not in text and 'LogTemp: Error' not in text
            assert 'LoadMap Load map complete /Game/Seoul/City' in text
            if index==0:assert 'WEST_ROUTE 0' in text
            saved=Path.home()/'Library/Containers/com.YourCompany.Seoul/Data/Library/Application Support/Epic/Seoul/Saved'
            matches=list((saved/'Screenshots').glob('**/'+tag+'*.png'))
            if matches:
                assert len(matches)==1
                shutil.copyfile(matches[0],save/(name+'.png'))
            print('Loaded',name,len(matches),'captures',flush=True)
        for mode,value in [('places','22'),('civic','0'),('seasons','9'),('places','-nosplash')]:
            process=subprocess.run([folder/'Seoul/Field.command',mode,value],env=env,stdout=subprocess.PIPE)
            assert process.returncode==2
    print('Shortcut modes and bounds checked')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    p.add_argument('--capture',type=Path)
    args=p.parse_args()
    check(args.folder.resolve(),args.capture)
