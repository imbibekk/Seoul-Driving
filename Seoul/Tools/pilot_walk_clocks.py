"""Match fallback pedestrian requests to surveyed approaches, using pilot_gates.

Capture its standard output with SEOUL_WALK_AUDIT=1. Only positive matches
are listed. The game's vacancy test and observed phases still take priority.
"""
from tempfile import TemporaryDirectory
import os
import subprocess
import argparse
import json
import math
from pathlib import Path
import struct

from pilot_records import load, rows, sha
from pilot_walk_sites import eligible, links, packed, paired


def sources(data):
    root=data.parents[1]
    names=('Content/Metro/Footways/Banks.bin','Content/Metro/PilotBars.bin','Content/Metro/PilotWalkSites.bin',
           'Content/Metro/PilotLanes.bin','Content/Metro/PilotCrossbars.bin','Content/Metro/PilotWalkLinks.bin',
           'Content/Metro/crossings.bin','Reference/Footways/CrossingAssignments.csv',
           'Reference/Footways/CrossingDecisions.csv','Source/Seoul/Public/StreetFlow.h',
           'Reference/Pilot/CrossingGround.json','Source/Seoul/Private/MetroCrosswalkFitData.inl')
    return {k:sha(root/k) for k in names}


def assemble(data,witnesses):
    base=data.parents[1]/'Content/Metro'
    bank=(base/'Footways/Banks.bin').read_bytes()
    magic,prior,count=struct.unpack_from('<3I',bank)
    if magic!=0x46424B31 or len(bank)!=12+12*prior+40*count:
        raise ValueError('Invalid pedestrian bank')
    bars={k:(group,mark) for k,group,_,_,_,mark,_ in
          struct.iter_unpack('<iiiQfii',(base/'PilotBars.bin').read_bytes()[12:])}
    for k,group,_,_,offset,record,prior_edge in struct.iter_unpack(
            '<iiiQfii',(base/'PilotCrossbars.bin').read_bytes()[16:]):
        if k in (370549,370584):
            if k in bars or group!=3590 or ((k,record,prior_edge) not in
                ((370549,22876,370549),(370584,22877,370586))):
                raise ValueError('Wrong Dongnam-ro signal evidence')
            bars[k]=(group,-1000002-record)
    if packed(data)!=(base/'PilotWalkSites.bin').read_bytes():
        raise ValueError('Stale crossing assignments')
    pairs=paired(data)
    if links(pairs)!=(base/'PilotWalkLinks.bin').read_bytes():
        raise ValueError('Stale crossing-approach matches')
    for record,edge,group,*_ in pairs.values():
        if edge in bars:
            raise ValueError(f'Multiple holds for edge {edge}')
        bars[edge]=(group,-1000002-record)
    fitted={r['id']:r for r in load(data/'CrossingGround.json')['cases'] if 'fit' in r}
    legacy={q[0]:q for q in eligible(data)}
    options=list(rows(data.parent/'Footways'/'CrossingDecisions.csv'))
    lookup={(r['register'],r['tile'],r['pin']):j for j,r in enumerate(options)}
    assignments={int(r['id']):lookup[r['register'],r['tile'],r['pin']]
                 for r in rows(data.parent/'Footways'/'CrossingAssignments.csv')}
    bindings=[]
    sites=set()
    for k,group,phase,site,mode in witnesses:
        # The two opposing approaches to this same measured stripe have
        # separate bars. The fallback request clock is identical.
        paired_arms=(site==2983 and group==3849 and phase==0 and k in (203870,203871))
        if site==2983 and not paired_arms:
            raise ValueError('Inconsistent two-way pedestrian phase')
        if (not 0<=site<prior+count or k not in bars or bars[k][0]!=group or
            phase not in (0,1) or (site in sites and not paired_arms) or mode not in ('divided','lane end','paint','district pin','crosswalk')):
            raise ValueError(f'Invalid pedestrian approach for edge {k}')
        if site not in assignments:
            raise ValueError('Missing crossing assignment')
        record=assignments[site]
        ref=options[record]
        geometry=ref['source']
        if ((site in pairs)!=(mode=='crosswalk') or
            (mode=='crosswalk' and (pairs[site][:3]!=(record,k,group))) or
            (mode=='district pin' and site>=prior)):
            raise ValueError('Unconfirmed crosswalk and vehicle hold')
        if site<prior and mode=='crosswalk':
            _,_,_,x,y,nx,ny,half,width=pairs[site]
            if site in legacy:
                raise ValueError('Ambiguous crossing already assigned to legacy phase')
        elif site<prior:
            if site not in legacy or record!=legacy[site][1] or mode=='divided':
                raise ValueError('Invalid signalized district pin')
            _,_,x,y,nx,ny,half,width=legacy[site]
            if site in fitted:
                row=fitted[site]
                q=row['fit']
                if (ref['register']!=row['register'] or not q['signal'] or q['id']!=site or
                    abs(q['half']-half)>.003 or math.hypot(x-q['oldX'],y-q['oldY'])>.003 or
                    q['way']<=0 or not 2.4<=q['width']<=8.25):
                    raise ValueError('Invalid fitted traffic arm')
                x,y,width=q['x'],q['y'],q['width']
                geometry='fitted B3' if row['b3'] else 'fitted A004_A'
            if mode=='district pin':
                if ((site,k) not in ((6082,370549),(6083,370584)) or
                    bars[k][1]!=-1000002-record or abs(half-(3.2 if site==6082 else 6.9))>.01):
                    raise ValueError('Incorrect matching city record')
                half=6.9
        else:
            x,y,nx,ny,half,_,_,_,signal,width=struct.unpack_from('<10f',bank,12+12*prior+40*(site-prior))
            if (signal<=1.5 or ref['signal']!='2' or ref['source'] not in ('registered','A004_A') or
                math.hypot(x-float(ref['east']),y-float(ref['south']))>.005 or
                abs(float(ref['length'])-half*2)>.002 or abs(float(ref['width'])-width)>.002 or
                abs(nx*float(ref['dx'])+ny*float(ref['dy']))>.003):
                raise ValueError(f'Invalid controlled crossing at site {site}')
        if (bars[k][1]>=0)!=(mode=='paint') or (bars[k][1]<=-1000002)!=(mode in ('district pin','crosswalk')):
            raise ValueError('Incorrect vehicle stopping method')
        compact=(k==215695 and ref['register']=='06-0000005152' and group==1157 and
                 phase==1 and abs(half-5.59657)<.003 and abs(width-6.44986)<.003)
        if mode=='divided' and ((half<7.5 and not compact) or width<4.5 or ref['match']!='both'):
            raise ValueError('Unconfirmed divided crossing')
        bindings.append(dict(edge=k,site=site,group=group,phase=phase,method=mode,
                 register=ref['register'],record=record,geometry=geometry,catalogs=ref['match'],
                 approximate=site<prior,
                 span_m=round(2*half,3),width_m=round(width,3),
                 east=round(x,3),south=round(y,3)))
        sites.add(site)
    if 2983 in sites and {r['edge'] for r in bindings if r['site']==2983}!={203870,203871}:
        raise ValueError('Missing second stop for two-way pedestrian phase')
    if not set(pairs).issubset(sites):
        raise ValueError('Missing same-record crosswalk matches')
    if not bindings or len({v['edge'] for v in bindings})!=len(bindings):
        raise ValueError('Missing or ambiguous signal approaches')
    return dict(bindings=sorted(bindings,key=lambda row:row['edge']),sources=sources(data),
            count=len(bindings),walks=len(sites),divided=sum(row['method']=='divided' for row in bindings),
            groups=len({r['group'] for r in bindings}),
            scope='Older curb-fitted crossings use estimated dimensions. Fallback pedestrian request timing for eligible registered crossings. '
                  'The phase is a simulation index. Observed signals, crossing occupancy and task overrides take priority.')


def verify(data,inputs=None):
    name='Reference/Pilot/WalkClocks.json'
    path=data/'WalkClocks.json'
    if inputs is not None and inputs.get(name)!=sha(path):
        raise ValueError('Changed pedestrian phase assignments')
    doc=load(path)
    if doc!=assemble(data,[(r['edge'],r['group'],r['phase'],r['site'],r['method']) for r in doc['bindings']]):
        raise ValueError('Inconsistent pedestrian timing evidence')
    return {r['edge']:r for r in doc['bindings']}


def build(data,log):
    proof=[]
    for line in log.read_text().splitlines():
        if not line.startswith('MATCHED '):
            continue
        _,site,x,y,half,width,group,phase,prior,k,mark=line.split()
        mode=(('crosswalk' if int(prior)==-3 else 'district pin') if int(mark)<=-1000002 else 'paint' if int(mark)>=0 else
              'divided' if int(prior)==-1 else 'lane end')
        proof.append((int(k),int(group),int(phase),int(site),mode))
    doc=assemble(data,proof)
    if (doc['count'],doc['walks'],doc['divided'],doc['groups'])!=(1779,1778,55,1359):
        raise ValueError('Check the captured gate test output and the Banks.bin revision')
    (data/'WalkClocks.json').write_text(json.dumps(doc,ensure_ascii=False,separators=(',',':'))+'\n')
    print('Validated',len(verify(data)),'approach matches for',doc['walks'],'walks in',doc['groups'],'groups including',doc['divided'],'divided-road approaches')


def capture(data):
    """Regenerate with the same C++ matcher used by this build, in a clean directory."""
    root=data.parents[1]
    with TemporaryDirectory(prefix='seoul-walk-') as directory:
        binary=Path(directory)/'pilot_gates'
        output=Path(directory)/'sites.txt'
        subprocess.run([os.environ.get('CXX','clang++'),'-std=c++20','-O2',
                        '-ITests','-ISource/Seoul/Public','Tests/pilot_gates.cpp',
                        '-lz','-o',str(binary)],cwd=root,check=True)
        with output.open('wb') as stream:
            subprocess.run([str(binary)],cwd=root,check=True,stdout=stream,
                           env=dict(os.environ,SEOUL_WALK_AUDIT='1'))
        build(data,output)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    command=parser.add_mutually_exclusive_group(required=True)
    command.add_argument('log',type=Path,nargs='?',help='Existing full SEOUL_WALK_AUDIT log')
    command.add_argument('--capture',action='store_true',help='Rebuild and run the C++ proof from this checkout')
    args=parser.parse_args()
    data=Path(__file__).resolve().parents[1]/'Reference/Pilot'
    if args.capture:
        capture(data)
    else:
        build(data,args.log)
