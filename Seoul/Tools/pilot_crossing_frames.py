"""Reproduce before and after frames with the packaged Mac game and verify camera identity."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import uuid

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def select(study,sites):
    fitted=[c for c in study['cases'] if c['status']=='applied']
    if len(fitted)!=study['count']:raise ValueError('Incorrect crossing count')
    if sites:
        rows={c['id']:c for c in fitted}
        return [rows[int(s)]for s in sites]
    def change(c):
        return c['fit']['before']-c['fit']['after']
    return [max((c for c in fitted if c['district']==d),key=change) for d in sorted({c['district']for c in fitted})]

def frames(app,study,output,sites,street=False,resume=False):
    trial=app.resolve()/'Contents/MacOS/Seoul'
    if not trial.is_file():raise FileNotFoundError(trial)
    output=output.resolve()
    output.mkdir(parents=True,exist_ok=True)
    data=json.loads(study.read_bytes())
    sequence=select(data,sites)
    job=uuid.uuid4().hex
    sandbox=Path.home()/'Library/Containers/com.YourCompany.Seoul/Data/Library/Application Support/Epic/Seoul/Saved'/'GroundFrames'/job
    sandbox.mkdir(parents=True)
    shots=[]
    proof_file=output/'Frames.json'
    if resume and proof_file.exists():
        proof=json.loads(proof_file.read_bytes())
        if (proof['executable']!=digest(trial) or proof['study']!=digest(study)
                or proof['hour']!=3056):
            raise ValueError('The capture source changed')
        shots=proof['frames']
        if [c['id']for c in sequence[:len(shots)]]!=[r['id']for r in shots]:
            raise ValueError('Different site list')
        for r in shots:
            if (r['mode']=='street')!=street:raise ValueError('Different camera mode')
            for phase in ('old','fit'):
                if digest(output/f"Site-{r['id']}-{phase}.png")!=r[phase]:
                    raise ValueError('Earlier frame changed')
        print('Resuming after',len(shots),'completed pairs',flush=True)
    for c in sequence[len(shots):]:
        if shutil.disk_usage(output).free<448*1024**2:raise RuntimeError('Insufficient room for the next render')
        index=c['id']
        pair=dict(id=index,district=c['district'],street=c['fit']['street'],mode='street'if street else 'overhead')
        for phase in ('old','fit'):
            label=f'Site-{index}-{phase}'
            home=sandbox/label
            home.mkdir()
            log=output/(label+'.log')
            argv=[str(trial),'/Game/Seoul/City','-game','-FieldData','-SeoulHour=3056','-NoP4','-NoScreenMessages',
                '-nosplash','-FullStdOutLogOutput','-stdout','-NoLoadingScreen','-NoAnalytics','-NoLiveCoding',
                '-notracethreading','-traceautostart=false','-notraceserver','-unattended','-NoSound','-NoPause',
                '-NoCrashDialog',f'-UserDir={home}','-RenderOffscreen','-windowed','-ResX=1440','-ResY=810',
                '-ForceRes','-NoVSync','-UseFixedTimeStep','-fps=30',f'-CrossingFrame={index}']
            if phase=='old':argv.extend(['-BaselineCrossings','-OriginalUtilityPoles','-PriorRoadPaint'])
            if street:argv.append('-EyeLevel')
            with log.open('wb')as f:
                subprocess.run(argv,check=True,stdout=f,stderr=subprocess.STDOUT,timeout=240)
            lines=log.read_text(errors='replace')
            match=re.search(r'CROSSING_CAMERA id=(\d+) (eye=\S+ look=\S+) output=(.+)',lines)
            if not match or int(match[1])!=index or re.search(r'LogTemp: Error|_FAIL|Fatal error',lines):
                raise RuntimeError(log)
            if not re.search(r'CROSSING_GROUND_LOADED '+str(data['count']if phase=='fit'else 0)+r'\b',lines):
                raise ValueError('Different crossing data in '+label)
            image=Path(match[3].strip()).resolve()
            if not image.is_relative_to(home) or image.name!=label+'.png' or image.stat().st_size<32000:
                raise ValueError('Missing or stale capture '+label)
            if pair.setdefault('camera',match[2])!=match[2]:
                raise ValueError('Camera moved at '+label)
            outfile=output/image.name
            if outfile.exists():raise FileExistsError(outfile)
            shutil.move(image,outfile)
            pair[phase]=digest(outfile)
        if pair['old']==pair['fit']:raise RuntimeError('No visible change at '+str(index))
        shots.append(pair)
        proof=dict(executable=digest(trial)if len(shots)==1 else proof['executable'],
                   study=digest(study),hour=3056,frames=shots)
        (output/'Frames.json').write_text(json.dumps(proof,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
        print('Crossing',index,c['district'],c['fit']['street'],len(shots),'/',len(sequence),flush=True)

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--app',type=Path,required=True)
    cli.add_argument('--study',type=Path,default=Path(__file__).resolve().parents[1]/'Reference/Pilot/CrossingGround.json')
    cli.add_argument('--output',type=Path,required=True)
    cli.add_argument('--resume',action='store_true')
    cli.add_argument('--street',action='store_true')
    cli.add_argument('site',type=int,nargs='*',help='Default is the largest improvement in each district')
    args=cli.parse_args()
    frames(args.app,args.study,args.output,args.site,args.street,args.resume)

