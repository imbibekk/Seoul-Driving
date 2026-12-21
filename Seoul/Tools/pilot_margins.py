"""Register short, consecutive road arcs against consistent Seoul paint.

A road can be represented by many short chords. A fit that only admits a
long, independently straight stretch on BOTH sides of each vertex misses
the bends. Inspect up to 24 m of actual, paired observations on each arc.
Require two approaches in agreement, or one continuous approach measured
to its end and no competing junction. Regularise against the prior map.
Protect original buildings and intersections, then recheck in the game.
"""
import argparse
from collections import defaultdict
from pathlib import Path
import json
import math
import struct
import numpy as np

from pilot_fit import alignment,land,placement,restrict,raw
from pilot_records import load,sha
from pilot_rules import graph,METRO,OUTPUT


def stations(cache,prior,profile):
    v=np.load(profile)
    if (not v['city'] or str(v['graph'])!=sha(prior/'graph.bin') or
            str(v['register'])!=sha(OUTPUT/'CurrentLines.csv')):
        raise ValueError('Wrong paint profiles')
    ref,z=v['ref'],v['sections']
    n,e=graph(cache)
    n0,e0=graph(prior)
    if (not np.array_equal(n0,n) or not np.array_equal(e0[['a','b','way','flags']],e[['a','b','way','flags']])):
        raise ValueError('Apply before changing the road vertices')
    tag=load(cache/'matched.json')
    observed=defaultdict(dict)
    # Query all measured two-way roads in one direction. The same
    # transverse sections support the opposing road and its surface.
    pairs=np.flatnonzero((z['mid']>=0)&(z['l_id']>=0)&(z['r_id']>=0))
    available=np.flatnonzero(ref['count'])
    group=available[np.searchsorted(ref['first'][available],pairs,'right')-1]
    for k in np.unique(group):
        q=ref[k]
        r=e[k]
        way=int(r['way'])
        name=tag.get(str(way),{}).get('name')
        width=float(r['width'])
        lanes=int(r['lanes'])
        step=float(q['step'])
        length=float(q['length'])
        if not name or lanes not in (2,4) or not 4.3<length<245. or width<5.95 or width>14.7:
            continue
        sl=z[q['first']:q['first']+q['count']]
        dist=step*(np.arange(len(sl))+.5)
        left=sl['centre']-sl['left']
        right=sl['right']-sl['centre']
        valid=(sl['mid']>=0)&(sl['l_id']>=0)&(sl['r_id']>=0)
        if lanes==2:
            valid&=(np.minimum(left,right)>2.59)&(np.maximum(left,right)<4.87)&(abs(left-right)<1.26)
        else:
            valid&=(np.minimum(left,right)>5.38)&(np.maximum(left,right)<8.33)&(abs(left-right)<1.64)
        valid&=(abs(sl['centre'])<5.46)
        positions=np.flatnonzero(valid)
        if len(positions)<3:continue
        a,b=int(r['a']),int(r['b'])
        u=q['direction'].astype(float)
        for backwards in [False,True]:
            i,j=(b,a) if backwards else (a,b)
            near=positions[::-1] if backwards else positions
            at=(length-dist if backwards else dist)[near]
            if at[0]>12.1:continue
            count=np.flatnonzero((at>24.)|(np.diff(at,prepend=at[0])>4.56))
            take=int(count[0]) if len(count) else len(at)
            if take<3:continue
            pts=sl[near[:take]]
            # The registered yellow line locates the divider. The opposing
            # margins independently bound the estimate on each section.
            offset=pts['centre']*.75+(pts['left']+pts['right'])*.125
            med=float(np.median(offset))
            if np.max(abs(offset-med))>.9 or abs(med)>5.30:continue
            normal=(u[::-1]*[-1.,1.]).round(8).tolist()
            cuts=[[round(float(x),4),int(t['l_id']),int(t['mid']),int(t['r_id']),
                   *(round(float(t[key]),4)for key in ('left','centre','right'))]
                  for x,t in zip(at[:take],pts,strict=True)]
            observed[i][j]=dict(edge=int(k),normal=normal,offset=round(med,4),
                                name=name,lanes=lanes,cuts=cuts)
    return n,e,tag,observed

def protection(prior):
    meta=load(prior/'StreetAlignment.json')
    registered={v['node'] for v in meta['updates']}
    for label in ('AlignmentVeto','LaneVeto'):
        registered.update(i for h in load(OUTPUT/(label+'.json'))['collisions'] for i in h['nodes'])
    registered.update(i for h in load(OUTPUT/'ContinuityVeto.json')['issues'] for i in h['nodes'])
    registered.update(v['node'] for v in load(OUTPUT/'Measured.json')['updates'])
    registered.update(v['index'] for v in load(OUTPUT/'Registration.json')['points'])
    for label,table in [('Pockets','approaches'),('CurbProfiles','profiles')]:
        registered.update(i for rec in load(OUTPUT/(label+'.json'))[table] for i in rec['nodes'])
    return registered


def choose(n,e,t,observed,prior):
    used=protection(prior)
    ids=list(observed)
    adj=defaultdict(lambda:defaultdict(list))
    for j in np.flatnonzero(np.isin(e['a'],ids)|np.isin(e['b'],ids)):
        a,b=int(e[j]['a']),int(e[j]['b'])
        adj[a][b].append(int(j))
        adj[b][a].append(int(j))
    selected={}
    base=raw(METRO/'lanes.bin')
    for k,options in observed.items():
        neighbours=sorted(adj[k])
        if k in used or len(neighbours)<2 or len(neighbours)>4:continue
        keys=sorted(j for h in neighbours for j in adj[k][h])
        if (e['flags'][keys]&(2|8|32|64|128)).any():continue
        ways=sorted(set(map(int,e['way'][keys])))
        tags=[t.get(str(way),{})for way in ways]
        if any(r.get('layer','0')!='0' or r.get('bridge','no')!='no' or
               r.get('tunnel','no')!='no' for r in tags):
            continue
        a=n[k]['p']
        if (struct.unpack_from('<fff',base,16+20*k)!=(*a,n[k]['z']) or
                abs(land(a)-n[k]['z'])>.005 or n[k]['signal']>=0):continue
        vectors=n['p'][neighbours]-a
        lengths=np.linalg.norm(vectors,axis=1)
        if np.min(lengths)<3.95:continue
        vec=vectors/lengths[:,None]
        pairs=[]
        for ix,i in enumerate(neighbours):
            for iy in range(ix+1,len(neighbours)):
                j=neighbours[iy]
                if vec[ix]@vec[iy]>-.925 or len(adj[k][i])!=2 or len(adj[k][j])!=2:continue
                labels=[t.get(str(e[adj[k][p][0]]['way']),{}).get('name') for p in (i,j)]
                if not labels[0] or labels[0]!=labels[1]:continue
                reports=[options[h]for h in [i,j]if h in options]
                if not reports or not all(r['name']==labels[0]for r in reports):continue
                if len(reports)==1:
                    # No extrapolation from a single unbounded stub at an intersection.
                    cuts=reports[0]['cuts']
                    if (len(neighbours)!=2 or len(cuts)<8 or cuts[0][0]>10.6 or
                            (cuts[0][0]>3.51 and cuts[-1][0]-cuts[0][0]<12.)):
                        continue
                if sum(len(r['cuts'])for r in reports)<8:continue
                fitted=np.array([np.array(r['normal'])*r['offset']for r in reports])
                if len(fitted)==2 and np.linalg.norm(fitted[0]-fitted[1])>1.46:continue
                avg=np.mean(fitted,axis=0)
                norm=np.linalg.norm(avg)
                if norm<.62:continue
                # Strong independent observations on both sides carry more
                # weight than a section terminating near a minor street.
                travel=min(2.44,norm*(.79 if len(reports)==2 else .65))
                target=avg*travel/norm
                pairs.append((labels[0],target,[i,j],reports))
        if len(pairs)!=1:continue
        road,vector,guides,reports=pairs[0]
        selected[k]=dict(node=int(k),road=road,ways=ways,edges=keys,neighbours=neighbours,
                         guides=guides,margin_fit=reports,before=a.tolist(),desired=vector.tolist())
    return selected


def limited(n,proposal):
    # Preserve each junction bearing. For two adjacent corrected nodes,
    # limit the DIFFERENCE in their movement. Two short chords can move
    # together without a sharp kink. An unsupported endpoint stays fixed.
    items=proposal.copy()
    while items:
        move={k:np.array(r['desired'])for k,r in items.items()}
        for _ in range(54):
            changed=False
            for k in sorted(items):
                for j in items[k]['neighbours']:
                    limit=.066*np.linalg.norm(n['p'][j]-n['p'][k])
                    delta=move[k]-move.get(j,0.)
                    h=np.linalg.norm(delta)
                    if h<=limit+.0002:continue
                    if j in items and np.linalg.norm(move[j])>np.linalg.norm(move[k]):continue
                    move[k]*=max(.2, limit/h)
                    changed=True
            if not changed:break
        drops=set()
        for i,v in items.items():
            p=n[i]['p']
            shift=move[i]
            after=(p+shift).astype('f4').astype(float)
            if (np.linalg.norm(shift)<.42 or np.any(p//1000!=after//1000) or
                    abs(land(after)-land(p))>.42):
                drops.add(i)
                continue
            v['after']=after.tolist()
            v['moved_m']=round(float(np.linalg.norm(p-after)),4)
        if not drops:break
        items={k:v for k,v in items.items()if k not in drops}
    return items


def attach(n,e,s,atlas,blocks):
    rem=placement(s,atlas)
    for _ in range(8):
        sized=limited(n,rem)
        if not sized:raise ValueError('No eligible margin fits')
        kept=restrict(n,e,sized,blocks,approaches=True)
        if len(kept)==len(sized):return kept
        rem=kept
    raise ValueError('Unstable street registration')


def crosscheck(n,e,rem,profile):
    d=np.load(profile)
    ref,z=d['ref'],d['sections']
    single=defaultdict(list)
    for k,r in rem.items():
        for edge in r['edges']:
            if ref[edge]['count']>0:single[edge].append(k)
    rejected=set()
    delta=[]
    for j,ids in single.items():
        q=ref[j]
        k,l=map(int,(e[j]['a'],e[j]['b']))
        half=float(e[j]['width'])*.5
        arr=z[q['first']:q['first']+q['count']]
        low=arr['centre']-arr['left']
        high=arr['right']-arr['centre']
        at=np.flatnonzero((arr['mid']>=0)&(arr['l_id']>=0)&(arr['r_id']>=0)&
                          (np.abs(low-half)<1.56)&(np.abs(high-half)<1.56)&(np.abs(low-high)<1.71))
        if len(at)<3:continue
        u=q['direction']
        d=u[::-1]*[-1.,1.]
        f=(at+.5)/q['count']
        def displacement(i):
            if i not in rem:return 0.
            return float((np.asarray(rem[i]['after'])-n['p'][i])@d)
        moved=displacement(k)*(1.-f)+displacement(l)*f
        marks=arr['centre'][at]
        before=np.abs(marks)
        after=np.abs(marks-moved)
        gain=np.mean(before-after)
        if (gain<-.10 or np.max(after-before)>.87 or
                np.count_nonzero((after-before>.46)&(before<1.)&(after>1.3))>2):
            rejected.update(ids)
        delta.append((j,len(at),round(float(before.mean()),4),round(float(after.mean()),4)))
    return rejected,delta


def propose(cache,prior,profile,atlas,blocks):
    n,e,t,observed=stations(cache,prior,profile)
    fit=choose(n,e,t,observed,prior)
    print('Initial vertex fits',len(fit),flush=True)
    fitted=attach(n,e,fit,atlas,blocks)
    veto=OUTPUT/'MarginVeto.json'
    if veto.is_file():
        report=load(veto)
        if report['prior']!=sha(prior/'PilotAlignment.bin') or report['profile']!=sha(profile):
            raise ValueError('Incompatible clearance survey')
        for rec in report['excluded']:
            for i in rec['nodes']:
                if i not in fitted or rec['edge']not in fitted[i]['edges'] or not rec['reason']:
                    raise ValueError('Unexpected route exception')
        rejected={k for rec in report['excluded']for k in rec['nodes']}
        fitted={k:v for k,v in fitted.items()if k not in rejected}
    for _ in range(8):
        for _ in range(10):
            bad,compare=crosscheck(n,e,fitted,profile)
            if not bad:break
            fitted=limited(n,{k:v for k,v in fitted.items() if k not in bad})
        if bad:raise ValueError('Inconsistent centre lines')
        final=restrict(n,e,fitted,blocks,approaches=True)
        if len(final)==len(fitted):return final,compare
        fitted=limited(n,final)
    raise ValueError('Unresolved street conflicts')


def publish(prior,profile,atlas,blocks,items,compare):
    survey=load(prior/'StreetAlignment.json')
    baseline=prior/'PilotAlignment.bin'
    if (survey['sha256']!=sha(baseline) or 'margin_nodes'in survey or
            sha(atlas)!=survey['atlas_sha256'] or sha(blocks)!=survey['blocks_sha256']):
        raise ValueError('Incompatible pre-survey road or building data')
    blob=alignment(baseline.read_bytes(),items)
    if not items or not compare:
        raise ValueError('No verified margin adjustments')
    test=np.array(compare)
    if test.ndim!=2 or test.shape[1]!=4 or not np.all(np.isfinite(test)) or test[:,1].sum()<=0:
        raise ValueError('Insufficient margin measurements')
    items={k:{name:v for name,v in detail.items() if name!='desired'} for k,detail in items.items()}
    patches=survey['updates']+list(items.values())
    if len(patches)!=len({v['node']for v in patches}):
        raise ValueError('Two positions for the same junction')
    from pilot_publish import staged
    from pilot_margin_records import verify
    with staged(OUTPUT,METRO,['StreetAlignment.json'],['PilotAlignment.bin'],
                ['CurrentLines.csv','ContinuityVeto.json','MarginVeto.json']) as (data,metro):
        dest=metro/'PilotAlignment.bin'
        dest.write_bytes(blob)
        survey.update(margin_nodes=len(items),margin_base=sha(baseline),margin_graph=sha(prior/'graph.bin'),
                      margin_scan=sha(profile),margin_offsets=compare,
                      margin_method='Use up to 24 m of measured yellow line with margins on both sides. '
                      'Preserve the topology, terrain, earlier fits and original building envelopes. '
                      'Limit marginal changes to 2.44 m and the difference in adjacent shifts to 6.6 percent '
                      'of the chord. Compare against the registered line across affected adjacent roads.',
                      updates=patches,sha256=sha(dest),nodes=len(patches),
                      max_move=max(v['moved_m']for v in patches),roads=len({v['road']for v in patches}),
                      edges=len({k for v in patches for k in v['edges']}))
        (data/'StreetAlignment.json').write_text(json.dumps(survey,ensure_ascii=False,indent=1)+'\n')
        verify(data,survey)
    print('New positions',len(items),'roads',len({v['road'] for v in items.values()}))
    print('Measured sections',int(test[:,1].sum()),'mean distance from centre line before/after',
          np.average(test[:,2:],weights=test[:,1],axis=0))


def build(cache,prior,profile,atlas,blocks):
    items,compare=propose(cache,prior,profile,atlas,blocks)
    publish(prior,profile,atlas,blocks,items,compare)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('cache','prior','profile','atlas','blocks'):
        parser.add_argument(name,type=Path)
    build(**vars(parser.parse_args()))

