"""Inspect measured discrepancies at turns and propose revised steering fits.

The road centreline, widths, directions and legal turns stay fixed. Never
submit an unverified fit. A full, newly hashed collision run follows any edit.
"""
from __future__ import annotations
import argparse
from collections import Counter, defaultdict
import json
import math
from pathlib import Path
import subprocess

from pilot_client import DATA
from pilot_survey import sha
from pilot_results import rows, save, load


def select(folder, threshold):
    summary = load(folder/'Positions.json')
    if summary['starts']!=sha(DATA/'Starts.csv') or summary['evidence']!=sha(DATA/'Evidence.csv'):
        raise ValueError('The route set has changed')
    starts = list(rows(DATA/'Starts.csv'))
    atlas = {int(r['edge']):r for r in rows(DATA/'Evidence.csv')}
    current = {tuple(r['edges']):r for r in load(DATA/'Corners.json')}
    chosen, count, skipped = {},Counter(),Counter()
    for m in rows(folder/'Deviations.csv'):
        gap = float(m['outside_m'])
        if gap<threshold:
            continue
        n = int(m['index'])
        link = int(starts[n]['edge'])
        x,y = float(m['east']),float(m['south'])
        options = []
        while link>=0:
            a = atlas[link]
            k = int(a['next'])
            px,py = float(a['end_x']),float(a['end_y'])
            dist = math.hypot(x-px,y-py)
            if k>=0 and dist<18. and (int(a['flags'])|int(atlas[k]['flags'])) & 64 == 0:
                b = atlas[k]
                before = math.atan2(py-float(a['start_y']),px-float(a['start_x']))
                after = math.atan2(float(b['end_y'])-py,float(b['end_x'])-px)
                angle = math.degrees(math.remainder(after-before,2.*math.pi))
                if 40.<abs(angle)<153.:
                    options.append((dist-.095*abs(angle),link,k,angle,dist))
            link = k
        if not options:
            skipped['no turn']+=1
            continue
        _,a,b,angle,dist = min(options)
        pair = a,b
        if pair in current and current[pair]['reason']!='lateral':
            skipped['collision fit']+=1
            continue
        count[pair]+=1
        if pair not in chosen or chosen[pair]['peak_m']<gap:
            chosen[pair]=dict(edges=list(pair),way=int(atlas[a]['osm_way']),road=atlas[a]['road'],
                reason='lateral',approach='turn',angle_deg=round(angle,2),
                turn_distance_m=round(dist,2),east=x,south=y,origin=m['id'],sample=n,peak_m=gap)
    proposals = []
    for pair,r in chosen.items():
        r.update(observations=count[pair])
        proposals.append(r)
    file = folder/'Bends.txt'
    file.write_text(''.join(f"{r['sample']} {r['edges'][0]} {r['edges'][1]}\n" for r in proposals))
    (folder/'Bends.json').write_text(json.dumps(proposals,ensure_ascii=False,indent=2)+'\n')
    print('Inspecting',len(proposals),'turns from',sum(count.values()),'samples. Preserved',dict(skipped),flush=True)
    return file


def propose(folder, label):
    metrics = defaultdict(list)
    for r in rows(folder/'Candidates.csv'):
        metrics[int(r['before']),int(r['after'])].append(r)
    current = {tuple(r['edges']):r for r in load(DATA/'Corners.json')}
    changed, missing = [],[]
    for r in load(folder/'Bends.json'):
        key = tuple(r['edges'])
        candidates = metrics.get(key)
        if not candidates:
            missing.append(key)
            continue
        initial = candidates[0]
        if abs(float(initial['offset_m'])-current.get(key,{}).get('offset_m',0.))>.001:
            raise ValueError('Fitter and current offsets differ')
        # Prefer a smaller adjustment if it resolves the excursion. Reject
        # any option likely to create a new tracking failure.
        def score(c):
            return (float(c['outside_m'])+1.3*float(c['mean_m'])+
                    .10*float(c['peak_tracking_m'])+.06*abs(float(c['offset_m'])))
        best = min([c for c in candidates if float(c['peak_tracking_m'])<=1.96] or [initial],key=score)
        a,b = float(initial['outside_m']),float(best['outside_m'])
        if b > a-.12 or b > .91*a:
            continue
        r.update(offset_m=float(best['offset_m']),prediction_m=b,baseline_m=a)
        r['pass']=label
        changed.append(r)
        current[key]=r
    file = folder/'Corners.json'
    file.write_text(json.dumps(list(current.values()),ensure_ascii=False,separators=(',',':'))+'\n')
    print('Proposed',len(changed),'changes. Unscored',len(missing),'Predicted improvement',
          round(sum(r['baseline_m']-r['prediction_m'] for r in changed),2),'m total',flush=True)
    return changed


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('cache',type=Path)
    p.add_argument('measurements',type=Path)
    p.add_argument('--min-gap',type=float,default=.72)
    p.add_argument('--label',required=True)
    p.add_argument('--planner',type=Path,required=True)
    options=p.parse_args()
    path=select(options.measurements,options.min_gap)
    subprocess.run([options.planner.resolve(),'bends',options.cache,path,options.measurements/'Candidates.csv'],check=True)
    propose(options.measurements,options.label)
