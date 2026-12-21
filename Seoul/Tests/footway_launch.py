"""Exercise the 25 Finder shortcuts against a stand-in executable, offline."""
from pathlib import Path
import csv
import os
import subprocess
import sys
import tempfile

project=Path(__file__).resolve().parents[1]
out=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else project.parent
with tempfile.TemporaryDirectory(prefix='Seoul walk test ') as temp:
    bundle=Path(temp)/'Seoul test.app'
    binary=bundle/'Contents/MacOS/Seoul'
    binary.parent.mkdir(parents=True)
    binary.write_text('#!/bin/bash\nprintf "%s\\n" "$@"\n')
    binary.chmod(0o755)
    env={'PATH':'/usr/bin:/bin','SEOUL_APP':str(bundle)}
    def run(file,*args,invalid=False):
        assert file.is_file() and os.access(file,os.X_OK)
        outcome=subprocess.run([str(file),*args],env=env,cwd=temp,capture_output=True,text=True)
        assert outcome.returncode==(2 if invalid else 0),(file,args,outcome.stderr[:200])
        return outcome.stdout.splitlines()
    with (project/'Reference/Footways/Districts.csv').open(encoding='utf8') as f:
        districts=list(csv.DictReader(f))
    assert len(districts)==len(list((out/'Launch').glob('*.command')))==25
    for gu in districts:
        k=int(gu['id'])
        file=out/'Launch'/f"{k:02} {gu['district']}.command"
        assert run(file)[-2:]==['-Sajik' if k==13 else f'-WalkDistrict={k}','-SeoulHour=3056']
        if (out/'On Foot').is_dir():
            assert run(out/'On Foot'/file.name)[-2:]==[f'-StreetWalk={k}','-SeoulHour=3056']
        assert run(out/'Seoul/Field.command','stroll',str(k),'3070')[-2:]==[f'-StreetWalk={k}','-SeoulHour=3070']
        assert run(out/'Walk District.command',str(k))[-2:]==[f'-WalkDistrict={k}','-SeoulHour=3056']
    assert run(out/'Sajik.command')[-2:]==['-Sajik','-SeoulHour=3056']
    assert run(out/'Walk District.command')[-2]=='-WalkDistrict=13'
    for bad in ('0','26','-1','01','1 2','1;2'):
        run(out/'Walk District.command',bad,invalid=True)
        run(out/'Seoul/Field.command','stroll',bad,invalid=True)
    run(out/'Seoul/Field.command','walk',invalid=True)
    run(out/'Seoul/Field.command','stroll',invalid=True)
    if (out/'On Foot').is_dir():
        assert len(list((out/'On Foot').glob('*.command')))==25
        print('25 on-foot shortcuts passed')
    print('25 district drives, 50 numeric starts, 2 defaults and 14 invalid selections passed')
