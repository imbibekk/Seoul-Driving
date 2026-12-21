"""Drive a rendered Seoul game and save the original viewport with nearby telemetry.

Run in a development build. This tool owns one new offscreen process and closes
only that game. Frames span the time between the two surrounding state readings.
"""
from __future__ import annotations
import argparse
import json
import math
from pathlib import Path
import shutil
import struct
import time

from pilot_client import DEFAULT_APP, Game, atomic
from seoul_agent import Service

FIELDS=('status control origin_index goal_index lat lon east_m south_m z_m district '
        'bearing_deg kmh elapsed_s progress_m remaining_m gate_gap_m edge osm_way '
        'width_m lanes flags public_route signal_m signal_group light phase_source '
        'line_source signal_stops yield_stops yield_to clearance_m').split()


def concise(state):
    return {k:state[k] for k in FIELDS if k in state}


def run(args):
    if not 0<args.timeout<math.inf or not 25<=args.spacing<=5000 or not 2<=args.frames<=250:
        raise ValueError('Check the time limit, frame spacing and maximum frame count')
    service=Service(Game(args.app,args.editor,'offscreen',test=True))
    call=service.call
    places=service.places
    first=places.resolve(args.origin)
    last=places.resolve(args.destination)
    if first==last:
        raise ValueError('Choose distinct locations')
    folder=args.output.resolve()
    folder.mkdir(mode=0o700,parents=True,exist_ok=False)
    record=dict(origin=places.summary(first),destination=places.summary(last),
                note='Original viewport captures from this local game. State was read before and after each capture. Traffic, pedestrians and signals are simulated.',
                frames=[],status='starting')
    def save():
        atomic(folder/'Journey.json',(json.dumps(record,ensure_ascii=False,allow_nan=False,indent=1)+'\n').encode())
    def state():
        return concise(call('get_vehicle_state',{}))
    def capture(phase):
        index=len(record['frames'])
        before=state()
        path=call('get_camera_view',{})
        after=state()
        filename=f'{index:03d}.png'
        with path.open('rb') as source:
            hdr=source.read(24)
            if hdr[:8]!=b'\x89PNG\r\n\x1a\n':
                raise ValueError('Camera did not provide a PNG')
            width,height=struct.unpack('>2I',hdr[16:])
        shutil.copyfile(path,folder/filename)
        actors=call('inspect_intersection',{})
        record['frames'].append(dict(image=filename,width=width,height=height,
            phase=phase,before=before,after=after,scene=concise(actors),
            vehicles=len(actors.get('nearby_vehicles',[])),people=len(actors.get('nearby_pedestrians',[]))))
        save()
        print(filename,phase,round(after.get('progress_m',0)),after.get('edge'),after.get('status'),flush=True)
        return after
    try:
        save()
        call('launch_game',dict(origin=args.origin))
        call('plan_route',dict(destination=args.destination))
        # Let streamed materials and exposure settle before the first frame.
        time.sleep(3.)
        capture('departure')
        launched=call('drive_to',dict(destination=args.destination))
        record['status']='running'
        record['planned_m']=launched.get('remaining_m')
        save()
        t0=time.monotonic()
        target=args.spacing
        prior=launched
        report=t0
        with (folder/'States.jsonl').open('x') as stream:
            while True:
                sample=state()
                stream.write(json.dumps(sample,ensure_ascii=False,allow_nan=False)+'\n')
                now=time.monotonic()
                if sample['control']!='route' or now-t0>args.timeout:
                    record['finish']=sample
                    record['status']=sample['status'] if sample['control']!='route' else 'timeout'
                    break
                if now-report>=30:
                    print(sample.get('status'),round(sample.get('remaining_m',0)),sample.get('edge'),flush=True)
                    report=now
                    stream.flush()
                pos=sample.get('progress_m',0)
                close=sample.get('remaining_m',0)<35
                change=(sample.get('flags',0)^prior.get('flags',0))&(32|64)
                if len(record['frames'])<args.frames-1 and not close and (pos>=target or
                                 (change and target-pos<args.spacing*.70)):
                    sample=capture('road level' if change else 'route')
                    target=sample.get('progress_m',pos)+args.spacing
                prior=sample
                time.sleep(.52)
        record['wall_s']=round(time.monotonic()-t0,3)
        if record['status']=='timeout':
            call('brake',{})
        capture('arrival' if record['status']=='arrived' else 'end')
        if record['status']!='arrived' or record['finish'].get('goal_index')!=last:
            raise RuntimeError('Drive stopped before arrival. See the recorded states.')
        print('Arrived',len(record['frames']),'frames',record['finish'].get('gate_gap_m'),'m to target')
    except Exception as exc:
        record['error']=type(exc).__name__
        save()
        raise
    finally:
        if service.game.active():
            service.game.close()


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('output',type=Path,help='New folder for frames and measurements')
    p.add_argument('--origin',default='start-palace')
    p.add_argument('--destination',default='start-yonsei')
    p.add_argument('--app',type=Path,default=DEFAULT_APP)
    p.add_argument('--editor',action='store_true')
    p.add_argument('--timeout',type=float,default=14400,help='Real seconds after departure')
    p.add_argument('--spacing',type=float,default=220.,help='Approximate metres between frames')
    p.add_argument('--frames',type=int,default=48)
    run(p.parse_args())

