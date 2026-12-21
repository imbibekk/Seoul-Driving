"""Audit withheld graph links against a newer split of the same street.

Reports only. Endpoint identity alone cannot confirm access, lane layout or
a turn. Source coordinates and game coordinates share the local metre frame.
The companion LinkChecks program reads the actual compiled road overlays.
"""
import argparse, collections, csv, json, math, subprocess
from pathlib import Path
import numpy as np
from pilot_rules import graph, classify, EXCLUDED, REVERSE, UNCERTAIN, HAZARD
from pilot_passages import National
from pilot_visitor_lanes import Survey, write, digest, coords, PIN

TOL = .025

def orientation(tags):
    default='yes' if tags.get('junction') in {'roundabout','circular'} or tags['highway']=='motorway' else 'no'
    return tags.get('oneway:motorcar',tags.get('oneway:motor_vehicle',tags.get('oneway',default)))

def eligible(tags,forward):
    value=orientation(tags)
    if value in ('no','0','false'):return True
    if value in ('yes','1','true'):return forward
    if value in ('-1','reverse'):return not forward
    return False

def scan(cache, expanded, report, native, official, hd, manifest, output):
    alignment=report/'Alignment.json'
    rows=json.loads(alignment.read_bytes())['withheld']
    n,arcs=graph(expanded)
    ids={i for i,k,_ in rows}
    if not ids or len(ids)!=len(rows):raise ValueError('Duplicate or empty review set')
    readout=subprocess.run([str(native.resolve())],input=''.join(f'{j}\n' for j in sorted(ids)),
        stdout=subprocess.PIPE,text=True,check=True)
    current={int(x['id']):{k:int(v)for k,v in x.items()} for x in csv.DictReader(readout.stdout.splitlines())}
    if set(current)!=ids:raise ValueError('Incomplete lane fixture')
    baseline={k for _,k,_ in rows}
    starts=collections.defaultdict(list)
    for i,k,_ in rows:
        edge=arcs[i]
        if (current[i]['way'],current[i]['from_node'],current[i]['to_node'])!=(k,edge['a'],edge['b']) or edge['way']!=k:
            raise ValueError(f'Edge {i} no longer represents the original way')
        x,y=n[edge['a']]['p']
        for a in range(round(x-TOL),round(x+TOL)+1):
            for b in range(round(y-TOL),round(y+TOL)+1):starts[a,b].append(i)
    source={}
    candidates=collections.defaultdict(list)
    with (cache/'ways.jsonl').open() as ways,(cache/'refs.jsonl').open() as refs:
        for raw,ref in zip(ways,refs,strict=True):
            k,t,xy=json.loads(raw)
            if k in baseline:source[k]=t
            for p,(x,y) in enumerate(xy):
                for i in starts.get((round(x),round(y)),()):
                    if math.dist(xy[p],n[arcs[i]['a']]['p'])>TOL:continue
                    for q in (p-1,p+1):
                        if q<0 or q>=len(xy) or math.dist(xy[q],n[arcs[i]['b']]['p'])>TOL:continue
                        way,vertices=json.loads(ref)
                        if way!=k or len(vertices)!=len(xy):raise ValueError('OSM index mismatch')
                        candidates[i].append((k,t,q>p,vertices[p],vertices[q]))
    if set(source)!=baseline:raise ValueError('Missing original IDs')
    restricted=collections.defaultdict(set)
    for rid,_,members,*_ in json.loads((cache/'tags.json').read_bytes())['turns']:
        for role,kind,key in members:restricted[kind,key].add(rid)
    national=National(official)
    survey=Survey(hd,manifest)
    isu=json.loads((report/'Seoripul.json').read_bytes())['isu']
    deployed=set(isu['edges'])
    out=[]
    for i,k,delta in rows:
        edge=arcs[i];old=source[k];live=current[i]
        a,b=n[edge['a']]['p'],n[edge['b']]['p']
        length=math.dist(a,b)
        lat,lon=coords(*((a+b)*.5))
        hits=candidates[i]
        result='ambiguous' if hits else 'no exact segment'
        decision=[]
        way=name=typ=oneway=lanes=direction=start=end=survey_n=same_n=its_n=its_total=links=relations=''
        if len(hits)==1:
            way,t,forward,start,end=hits[0]
            name=t.get('name','');typ=t['highway']
            oneway=orientation(t);lanes=t.get('lanes','')
            direction='forward' if forward else 'reverse'
            rels=restricted['w',k]|restricted['w',way]|restricted['n',start]|restricted['n',end]
            relations=' '.join(str(z)for z in sorted(rels))
            if not eligible(t,forward) or live['properties']&REVERSE:decision.append('one-way check')
            if classify(t)&(EXCLUDED|UNCERTAIN) or live['properties']&(EXCLUDED|HAZARD):decision.append('access or clearance')
            if rels:decision.append('turn relation')
            if not name or name!=old.get('name') or typ!=old['highway']:decision.append('identity')
            if any(t.get(s,'')!=old.get(s,'')for s in ('bridge','tunnel','layer')):decision.append('level change')
            if lanes and str(edge['lanes'])!=lanes:decision.append('lane count')
            u=(b-a)/length
            p=a+np.linspace(.02,.98,max(7,int(np.ceil(length/2))))[:,None]*(b-a)
            same,_=survey.check(p,np.tile(u,(len(p),1)))
            survey_n=len(p);same_n=int(np.sum(same<=6.))
            record=national.check(t,np.array([a,b]))
            its_n=record['matched'];its_total=record['samples']
            links=' '.join(x['id'] for x in record['links'])
            if same_n!=survey_n:decision.append('A2 incomplete')
            if (its_n!=its_total or not name or not links or any(x['name']!=name for x in record['links'])):
                decision.append('national links incomplete')
            result='review' if not decision else 'hold'
            if i in deployed:
                if (k,way)!=(isu['parent'],isu['way']) or start not in isu['refs'] or end not in isu['refs']:
                    raise ValueError('Seoripul overlay no longer matches the Isu split')
                result='reopened at Isu'
        if bool(live['accepted'])!=(i in deployed) or (i in deployed and result!='reopened at Isu'):
            raise ValueError(f'Review changed status of {i}')
        out.append(dict(edge=i,original_way=k,original_name=old.get('name',''),original_offset_m=delta,
            length_m=round(length,3),matches=len(hits),current_way=way,current_name=name,road_type=typ,
            start_osm_node=start,end_osm_node=end,orientation=direction,oneway=oneway,
            signed_lanes=lanes,game_lanes=int(edge['lanes']),turn_relations=relations,
            directed_a2_within_6m=same_n,a2_samples=survey_n,national_matches=its_n,national_samples=its_total,
            national_links=links,game_accepts=live['accepted'],status=result,flags=' | '.join(decision),
            review=f'https://map.kakao.com/link/roadview/{lat:.7f},{lon:.7f}'))
    output.mkdir(exist_ok=True,parents=True)
    table=output/'Alignment review.csv'
    write(table,out)
    matches=[r for r in out if r['matches']==1]
    counts=collections.Counter(x['status'] for x in out)
    audit=dict(edges=len(rows),source_ways=len(baseline),cases=len(matches),
        different_ids=sum(r['current_way']!=r['original_way']for r in matches),
        pairs=len({(r['original_way'],r['current_way'])for r in matches}),statuses=dict(counts),
        flags=dict(collections.Counter(f for x in matches for f in x['flags'].split(' | ') if f)),
        executable_test='Tests/LinkChecks.cpp',sources={x.name:digest(x) for x in (
            alignment,expanded/'graph.bin',manifest,cache/'ways.jsonl',cache/'refs.jsonl',cache/'tags.json',
            official/'roads.jsonl',report/'Seoripul.json',table)},survey_revision=PIN,
        method='Both endpoints must match one adjacent pair of source vertices within 25 mm each. Directed A2 screen within 6 m and 20 degrees. MOCT_LINK is a separate plan-view screen. The Isu deployment additionally requires the full block, lane and turn checks in pilot_seoripul.py.',
        limits='Directed links can count the same road twice. The candidate list grants no driving permissions. No exact segment can also mean a different subdivision. Roadview links are for inspection, not proof of a review.')
    (output/'Alignment review.json').write_text(json.dumps(audit,ensure_ascii=False,indent=2)+'\n')
    print(audit['edges'],audit['cases'],audit['pairs'],audit['statuses'],audit['flags'])

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('cache','expanded','report','native','official','hd','manifest','output'):
        p.add_argument('--'+name,type=Path,required=True)
    scan(**vars(p.parse_args()))
