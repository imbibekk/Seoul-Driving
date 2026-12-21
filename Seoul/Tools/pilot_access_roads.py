"""Check unusually broad service roads against the original tags and review notes.

The lanes printed on a neighbouring expressway are not a measured width for
a car park below it. Retain the parking filter, preserve the routing topology
and retain every unconfirmed street in the public audit.
"""
import json
import math
from pathlib import Path

import numpy as np
import shapely as g
from footway_roads import Streets
from pilot_visitor_lanes import write, digest

REVIEW={
    46620928:["hold","Open forecourt and a car park. The driveway and the full apron are different surfaces.","2026-06","https://map.kakao.com/link/roadview/37.5137389,127.0563848",168,"https://map.kakao.com/link/roadview/37.5143016,127.0562354"],
    173925500:["narrow","A constrained access strip by an elevated structure. Imagery is older. No numerical speed sign added.","2023-09","https://map.kakao.com/link/roadview/37.4884971,126.9142840",52,"https://map.kakao.com/link/roadview/37.4884971,126.914284"],
    220313332:["retain","Broad six-lane one-way arrivals road. Original six lanes agree.","2026-07","https://map.kakao.com/link/roadview/37.5603868,126.8023639",135,"https://map.kakao.com/link/roadview/37.5603868,126.8023639"],
    220313357:["retain","Open apron on a wide airport approach. Keep the seven tagged lanes.","2026-07","https://map.kakao.com/link/roadview/37.5620566,126.8001295",138,"https://map.kakao.com/link/roadview/37.5620566,126.8001295"],
    255867474:["narrow","Parking aisle behind the main road. Keep the access filter. The aerial view distinguishes the forecourt from the adjacent through lanes.","2026-07","https://map.kakao.com/link/roadview/37.5255526,126.8716288",341,"https://map.kakao.com/link/roadview/37.5255526,126.8716288"],
    264039962:["airport","Airport terminal approach fans out. Keep the six tagged lanes along these pieces.","2026-07","https://map.kakao.com/link/roadview/37.5617891,126.8060999",99,"https://map.kakao.com/link/roadview/37.5617891,126.8060999"],
    264040011:["airport","Five lanes including the bus edge at the covered terminal.","2026-07","https://map.kakao.com/link/roadview/37.5593761,126.8036305",135,"https://map.kakao.com/link/roadview/37.5593761,126.8036305"],
    344269413:["narrow","Single painted entrance continues the narrow side road across the tile seam.","2026-07","https://map.kakao.com/link/roadview/37.4841172,126.9303256",164,"https://map.kakao.com/link/roadview/37.4838847,126.9304352"],
    378663562:["narrow","One stream-side strip beneath the expressway. Autumn 2022 view shows a restricted width. No motorway speed applied.","2022-11","https://map.kakao.com/link/roadview/37.5829374,126.9367265",153,"https://map.kakao.com/link/roadview/37.5827142,126.9368695"],
    380628636:["hold","Roadview can show the parallel carriageway. Keep until the fence line is resolved.","2026-06","https://map.kakao.com/link/roadview/37.6556466,127.0551021",170,"https://map.kakao.com/link/roadview/37.6556466,127.0551021"],
    380677244:["narrow","Short section between unmarked narrow segments at a viaduct. Retain the neighbouring width.","2026-06","https://map.kakao.com/link/roadview/37.6548392,127.0553774",113,"https://map.kakao.com/link/roadview/37.6550875,127.0569635"],
    468199876:["airport","Terminal kerb and bus markings. Five tagged lanes through this section.","2026-07","https://map.kakao.com/link/roadview/37.5592304,126.8038166",135,"https://map.kakao.com/link/roadview/37.5592305,126.8038166"],
    468199884:["airport","Covered drop-off with five lanes, in line with both adjacent pieces.","2026-07","https://map.kakao.com/link/roadview/37.5590826,126.8040039",135,"https://map.kakao.com/link/roadview/37.5590827,126.8040039"],
    468199885:["airport","Bus lanes and the terminal kerb. Five tagged lanes continue.","2026-07","https://map.kakao.com/link/roadview/37.5586984,126.8044873",135,"https://map.kakao.com/link/roadview/37.5586984,126.8044873"],
    469900276:["hold","A long changing approach. Three plus two lanes are tagged. Check turn pockets before changing.","2026-07","https://map.kakao.com/link/roadview/37.5525503,126.8121397",315,"https://map.kakao.com/link/roadview/37.5525503,126.8121396"],
    601312747:["two","Car park entrance with a small booth beside the raised road.","2026-06","https://map.kakao.com/link/roadview/37.5078283,127.0678721",182,"https://map.kakao.com/link/roadview/37.5078283,127.0678722"],
    601312752:["narrow","Tagged parking aisle with spaces along both sides. Keep its original access filter.","2026-06","https://map.kakao.com/link/roadview/37.5089775,127.0681328",353,"https://map.kakao.com/link/roadview/37.5089776,127.0681328"],
    601312755:["narrow","Short return at the end of the same parking aisle. The road camera at this pin lands on the deck above. Use the parking tag and the adjoining aisle view.","2026-06","https://map.kakao.com/link/roadview/37.5089775,127.0681328",353,"https://map.kakao.com/link/roadview/37.5083343,127.0678693"],
    614147219:["hold","Parked cars beside a divided street. No separate access profile resolved.","2026-07","https://map.kakao.com/link/roadview/37.5759986,126.9983866",83,"https://map.kakao.com/link/roadview/37.5759986,126.9983866"],
    615838645:["hold","Department store frontage, adjacent bus lane and a side entrance.","2026-06","https://map.kakao.com/link/roadview/37.5636802,126.9822880",15,"https://map.kakao.com/link/roadview/37.5638613,126.9823503"],
    664565816:["narrow","A short spur to the parking point under the Mokdong bridge.","2026-07","https://map.kakao.com/link/roadview/37.5387859,126.8848512",18,"https://map.kakao.com/link/roadview/37.5388764,126.8849401"],
    910812595:["narrow","One constrained lane with two yellow edges between wall and hedge.","2026-07","https://map.kakao.com/link/roadview/37.5066113,126.8758191",134,"https://map.kakao.com/link/roadview/37.5066113,126.8758191"],
    910812596:["narrow","One narrow lane and yellow edges along the fence and trees.","2026-07","https://map.kakao.com/link/roadview/37.5062560,126.8757951",134,"https://map.kakao.com/link/roadview/37.506256,126.875795"],
    1313988785:["hold","Mixed-width airport perimeter road with three plus two lanes tagged.","2026-07","https://map.kakao.com/link/roadview/37.5573006,126.8068042",353,"https://map.kakao.com/link/roadview/37.5573006,126.8068042"],
    1320743226:["retain","Original six one-way lanes at arrivals.","2026-07","https://map.kakao.com/link/roadview/37.5595086,126.8034635",135,"https://map.kakao.com/link/roadview/37.5595086,126.8034636"],
    1415849476:["hold","Observation shows an eight-lane divided arterial.","2026-07","https://map.kakao.com/link/roadview/37.4872717,126.9326877",291,"https://map.kakao.com/link/roadview/37.4872718,126.9326876"],
    1442137506:["hold","River bridge above the mapped access road.","2026-07","https://map.kakao.com/link/roadview/37.5469031,126.8879883",25,"https://map.kakao.com/link/roadview/37.5469031,126.8879883"],
    1495048733:["hold","The side access is masked by stacked roads next to a tunnel mouth.","2026-06","https://map.kakao.com/link/roadview/37.4623291,127.0183193",297,"https://map.kakao.com/link/roadview/37.4623291,127.0183193"],
    1133042770:["two","Two turning lanes pass beneath the bridge. Keep the mapped one-way turn.","2026-07","https://map.kakao.com/link/roadview/37.5388247,126.8848687",327,""],
}
def need(ok,why):
    if not ok:raise ValueError(why)

def access_roads(nodes,edges,source,walk,access,output):
    raw=json.loads(access.read_bytes())
    tags=json.loads((source/'matched.json').read_bytes())
    typed=np.asarray([int(k)for k,v in tags.items()if v.get('highway')=='service'],dtype='u8')
    service=np.isin(edges['way'],typed)
    flagged=set(map(int,np.unique(edges['way'][service&(edges['lanes']>=6)])))
    need(flagged==set(REVIEW)-{1133042770},'Recheck unusually broad services in this extract')
    need(raw['nodes']['6218236534'].get('amenity')=='parking' and
         raw['ways']['664565816']['nodes'][-1]==6218236534,'Mokdong access pin changed')
    need(raw['ways']['1432508676']['tags']['lanes:backward']=='1' and
         raw['ways']['1432508676']['tags']['lanes:forward']=='2','Approach split changed')
    streets=Streets(walk)
    pieces=[];links=[];rows=[]
    for way,(kind,note,month,url,bearing,mid) in REVIEW.items():
        eids=np.flatnonzero(edges['way']==way)
        items=np.flatnonzero(streets.way==way)
        info=raw['ways'][str(way)]
        road=info['tags']
        need(len(items)>0 and len(eids)>0 and road.get('highway')==tags[str(way)].get('highway'),way)
        wkt='https://www.openstreetmap.org/way/'+str(way)
        lanes=int(road.get('lanes',0))
        known=kind in ('two','narrow','airport')
        narrow=kind=='narrow'
        one=road.get('oneway')=='yes'
        if kind=='airport':need(5<=lanes<=6 and one,way)
        if narrow:need(not one and not lanes,way)
        replacement=1 if narrow else lanes if kind=='airport' else 2 if kind=='two' else 0
        # 3.84 m is the game's nominal undivided access width. The 6.4 m
        # two-lane turn and 3.2 m airport lanes likewise are modeled widths.
        width=3.84 if narrow else 3.2*replacement
        parking=road.get('service')=='parking_aisle'
        clear=known and kind!='airport' and way!=1133042770
        if parking:need(narrow,way)
        wanted=[];changes=[]
        for x in items:
            tx,ty=map(int,str(streets.tile[x]).split('_'))
            f=int(streets.flags[x]);old=float(streets.width[x]);posted=int(streets.limit[x])
            u=streets.lines[x]
            old_lanes=sorted({int(edges['lanes'][k])for k in eids if abs(edges['width'][k]-old)<.03})
            need(len(old_lanes)==1 and bool(f&8)==one and not f&3,(way,old_lanes))
            before=old_lanes[0]
            do=known and before>replacement
            now=0 if do and clear else posted
            eye=np.array(u.interpolate(.43,normalized=True).coords[0])
            if do:
                changes.append(x)
                pieces.append((tx,ty,int(streets.order[x]),way,f,before,replacement,posted,now,
                    round(old,3),round(width,3),round(u.length,4),
                    *np.round(u.coords[0],3),*np.round(u.coords[-1],3),*np.round(eye,3)))
                wanted.append(u)
            rows.append(dict(way=way,kind=road['highway'],name=road.get('name',''),tile=str(streets.tile[x]),
                mesh=int(streets.order[x]),length_m=round(u.length,3),prior_lanes=before,
                now_lanes=replacement if do else before,prior_width_m=round(old,2),
                model_width_m=round(width if do else old,2),prior_hud=posted or '',hud=now or '',source_lanes=lanes or '',
                decision='fit' if do else 'review' if kind=='hold' else 'keep',parking_aisle=parking,
                direction='one-way' if one else 'existing two-way',date=month,view=url,bearing=bearing,
                center_view=mid,reference=wkt,tag_date=info['date'],reason=note))
        need(bool(changes)==known,(way,changes))
        if not known:continue
        for k in eids:
            edge=edges[k];before=int(edge['lanes'])
            if before<=replacement:continue
            old=float(edge['width'])
            need(not int(edge['flags'])&2 and bool(edge['flags']&8)==one,way)
            # Check both ends against the addressed part of the way. A
            # shared ID never authorizes the unrelated part across a seam.
            for vertex in ('a','b'):
                q=g.Point(nodes['p'][edge[vertex]])
                need(min(u.distance(q) for u in wanted)<.03,(way,k,vertex,q))
            cap=13 if narrow else 20 if clear else 0
            links.append((int(k),way,before,replacement,cap,round(old,3),round(width,3)))
            edge['width']=width
            edge['lanes']=replacement
            if cap:edge['speed']=min(float(edge['speed']),cap/3.6)
    need(len(set(r[:3] for r in pieces))==len(pieces),'Two access widths on one road')
    lines=['// Generated by Tools/pilot_access_roads.py','#pragma once','namespace SeoulAccess {',
        'struct Arc {int id;unsigned long long way;int prior,lanes,cap;double orig,width;};',
        'struct Surface {int tx,ty,road;unsigned long long way;int flags,prior,lanes,before,limit;double orig,width,total,x,y,ex,ey,cx,cy;};',
        'inline constexpr Arc arcs[]={']
    for row in sorted(links):lines.append(' {'+','.join(map(str,row))+'},')
    lines+=['};','inline constexpr Surface surfaces[]={']
    for row in sorted(pieces):lines.append(' {'+','.join(map(str,row))+'},')
    lines+=['};','}','']
    output.mkdir(exist_ok=True,parents=True)
    (output/'MetroAccessData.inl').write_text('\n'.join(lines))
    write(output/'Service access.csv',rows)
    meta=dict(extract_sha256=digest(access),services=len(typed),flagged=len(flagged),
        held=sum(v[0]=='hold' for v in REVIEW.values()),retained=sum(v[0]=='retain'for v in REVIEW.values()),
        service_corrections=len({v[3] for v in pieces if v[3] in flagged}),adjoining_turns=1,mesh_parts=len(pieces),
        length_m=round(sum(v[11]for v in pieces),3),directed=len(links),
        clear_hud=sum(int(v[7]>0 and not v[8])for v in pieces),
        method='The screen counts any service way with at least one fragment of six or more lanes. The access at Mokdong ends at parking point 6218236534. A separate two-lane turn crosses below the bridge. Retain all existing direction and access filters. Circulation widths and 13 or 20 km/h simulation caps are modeled. They are not posted restrictions. Unreliable inherited limits are cleared from the HUD.')
    (output/'Service access.json').write_text(json.dumps(meta,ensure_ascii=False,indent=2)+'\n')
    print('Service streets',meta['service_corrections'],len(pieces),len(links),meta['length_m'])
    return meta
