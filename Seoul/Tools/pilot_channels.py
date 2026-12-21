"""Find mapped surface right-turn lanes with an equivalent path via the central junction.

The input is the projected city graph plus the OSM road attributes, access rules
and T-Data lane geometry. The scan is independent of any destination or trip.
"""
from collections import defaultdict
import json
import math

import numpy as np
from pilot_movements import Junctions


def cross(a,b):
    return a[0]*b[1]-a[1]*b[0]


def discover(nodes,edges,tags,permits,bans,junctions):
    a,b=edges['a'].tolist(),edges['b'].tolist()
    osmid=edges['way'].tolist()
    origin=nodes['p'][a]
    target=nodes['p'][b]
    vec=target-origin
    length=np.linalg.norm(vec,axis=1)
    unit=vec/np.maximum(.01,length[:,None])
    city=defaultdict(list)
    branch=defaultdict(list)
    classes={int(k):r['highway'] for k,r in tags.items()
             if r.get('junction') not in ('roundabout','circular') and
             r.get('bridge','no')=='no' and r.get('tunnel','no')=='no' and
             r.get('covered','no')=='no' and 'access:conditional' not in r}
    surface=np.flatnonzero(((edges['flags']&(2|32|64|128))==0)&
                           ((np.frombuffer(permits,dtype='u1')&163)==0)&(length>.09))
    for k in surface.tolist():
        kind=classes.get(osmid[k])
        if kind in ('primary','secondary','tertiary','trunk') and edges[k]['width']>=5.4:
            city[a[k]].append(k)
        elif kind in ('primary_link','secondary_link','tertiary_link','trunk_link') and (
                edges[k]['flags']&8 and edges[k]['width']>=3.1 and
                tags[str(osmid[k])].get('oneway') in ('yes','1','true','-1','reverse')):
            branch[a[k]].append(k)

    def connects(i,k):
        return (i,k) not in bans and a[i]!=b[k] and unit[i]@unit[k]>-.57

    # Some mapped bypasses split. Check branches independently, retaining
    # only the one which rejoins the same outbound carriageway. Require
    # explicit T-Data lane evidence at any such split.
    def channel(k):
        stack=[([k],float(length[k]),{a[k]},False)]
        for _ in range(192):
            if not stack:break
            ids,path,used,split=stack.pop()
            j=ids[-1]
            if path>150. or b[j] in used:continue
            if b[j] in city:
                if path>=13.:yield ids,path,split
                continue
            if len(ids)>=48:continue
            choices=[i for i in branch.get(b[j],()) if connects(j,i)]
            for i in sorted(choices):
                if unit[j]@unit[i]>=.38:
                    stack.append((ids+[i],path+length[i],used|{b[j]},split or len(choices)>1))

    def central(first,goal,limit):
        stack=[([first],float(length[first]),{a[first],b[first]})]
        for _ in range(320):
            if not stack:break
            path,d,seen=stack.pop()
            last=path[-1]
            if b[last]==goal:
                if len(path)>1:yield path,d
                continue
            if len(path)>28:continue
            for k in city.get(b[last],()):
                if b[k] in seen or not connects(last,k) or d+length[k]>limit:continue
                if unit[first]@unit[k]<-.53 or cross(unit[first],unit[k])<-.32:continue
                if cross(unit[last],unit[k])<-.29 or unit[last]@unit[k]<-.53:continue
                stack.append((path+[k],d+length[k],seen|{b[k]}))

    service=junctions
    sites=list(service.sites)
    locations=np.array([service.sites[k][1] for k in sites])
    def witness(pt,arc):
        d2=np.sum((locations-pt)**2,axis=1)
        sid=sites[int(np.argmin(d2))]
        distance=math.sqrt(d2.min())
        if distance>48:return None
        def gap(line,enter):
            # T-Data positions run outward from the stop bar in both
            # directions. Measure the endpoints, never an approach line
            # extrapolated into the centre of the junction.
            point=line[0]
            along=np.clip(np.sum((point-origin[arc])*unit[arc],axis=1),0.,length[arc])
            dist=np.linalg.norm(point-origin[arc]-unit[arc]*along[:,None],axis=1)
            direction=line[1]-line[0]
            heading=direction*( -1. if enter else 1.)/max(np.linalg.norm(direction),.01)
            quality=unit[arc]@heading
            return round(float(np.min(np.where(quality>.70,dist,1.e4))),2)
        choices=[]
        for f in service.by_site[sid,0]:
            for g in service.by_site[sid,1]:
                for first,last,kind,code in service.allowed.get((f,g),()):
                    if kind!='right':continue
                    u=gap(service.geometry[sid,first],True)
                    v=gap(service.geometry[sid,last],False)
                    if max(u,v)<=6.5:
                        choices.append(dict(entry=first,exit=last,offsets=[u,v]))
        return dict(site=sid,name=service.sites[sid][0],distance=round(distance,2),connections=sorted(choices,key=lambda q:(q['entry'],q['exit'])))

    choices={}
    for start,branches in branch.items():
        for k in branches:
            for arc,run,split in channel(k):
                end=b[arc[-1]]
                for first in city.get(start,()):
                    if cross(unit[first],unit[k])<-.16 or unit[first]@unit[k]<.19:continue
                    for path,d in central(first,end,min(run+95.,201.)):
                        if d<=run+4.:continue
                        last=path[-1]
                        u,v=unit[first],unit[last]
                        if cross(u,v)<.60 or u@v<-.48 or v@unit[arc[-1]]<.20:continue
                        pivots=[(cross(unit[q],unit[r]),q,r)for q,r in zip(path,path[1:])]
                        turn,left,right=max(pivots)
                        if turn<.48:continue
                        if any(osmid[edge]==osmid[arc[0]] for edge in path):continue
                        if len(set(osmid[i] for i in path))>5:continue
                        # The smaller road lies inside the right turn on the
                        # side of the carriageways which avoids the junction.
                        pt=target[left]
                        dv=(pt-origin[arc])
                        gap=np.min(np.linalg.norm(dv-unit[arc]*np.clip(np.sum(dv*unit[arc],axis=1),0.,length[arc])[:,None],axis=1))
                        if gap<5. or gap>66:continue
                        if min(cross(u,target[j]-origin[first]) for j in arc)<-4.:continue
                        if min(cross(v,origin[j]-target[last]) for j in arc)<-4.:continue
                        confirm=witness(pt,arc)
                        if not confirm or (split and not confirm['connections']):continue
                        join=left,right
                        ways=list(dict.fromkeys(osmid[q]for q in arc))
                        record=dict(branched=split,corner=[left,right],channel=arc,via=path,ways=ways,classes=[classes[r]for r in ways],
                                    direct_m=round(run,2),central_m=round(d,2),offset_m=round(float(gap),2),
                                    angle=round(math.degrees(math.acos(float(np.clip(u@v,-1,1)))),1),**confirm)
                        score=(not confirm['connections'],run,d,arc)
                        if join not in choices or score<choices[join][0]:
                            choices[join]=score,record
    return select_starts(choices)


def select_starts(choices):
    # Several diverging right-turn branches can share one central
    # approach. Keep one alternative per lookup key, with stable ties.
    preferred={}
    for turn in sorted(choices,key=lambda k:(choices[k][0],k)):
        record=choices[turn][1]
        preferred.setdefault(record['via'][0],record)
    return sorted(preferred.values(),key=lambda row:tuple(row['corner']))


def rebuild(directory,src,nodes,edges,tags,permits,bans,osm,graph,access):
    junctions=Junctions(src)
    rows=discover(nodes,edges,{str(k):v for k,v in tags.items()},permits,bans,junctions)
    doc=dict(method=1,graph_sha256=graph,osm_sha256=osm,access_sha256=access,
             sources=junctions.sources,turns=rows)
    (directory/'Channels.json').write_text(json.dumps(doc,ensure_ascii=False,indent=1)+'\n')
