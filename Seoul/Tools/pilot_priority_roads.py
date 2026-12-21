"""Match the Korean pedestrian-priority street register to Seoul's built roads.

The published end points define a search, not a straight line to be drawn.
Use the actual named road geometry and the measured length. Never infer travel
direction from the order of the register's end points. A match does not by
itself authorize a turn, widen an alley or draw traffic paint.
"""
from pathlib import Path
from collections import Counter,defaultdict
import argparse
import math
import json
import re
import unicodedata

import networkx as nx
import numpy as np
import shapely as g
from shapely.ops import substring
from field_base import earth
from footway_roads import Streets
from pilot_visitor_lanes import digest,coords,write,Survey

URL='https://www.data.go.kr/data/15028202/standard.do'
def need(ok,why):
    if not ok:raise ValueError(why)
def clean(s):
    return re.sub('[^가-힣0-9]+','',unicodedata.normalize('NFC',s))
def kpoint(xy):
    lat,lon=coords(*xy)
    return f'{lat},{lon}'
def standard(row):
    return np.asarray([float(row[k]) for k in ('START_LONGITUDE','START_LATITUDE','END_LONGITUDE','END_LATITUDE')]).reshape(2,2)
def stems(r):
    title=r['PDSTRN_PRIOR_ROAD_NM']
    head=r['SIGNGU_NM']
    parts=[title]
    for part in re.findall(r'\(([^()]+)\)',title):parts.append(part)
    parts.append(re.sub(r'\([^()]*\)','',title))
    out=set()
    for z in parts:
        z=z.strip()
        for prefix in (head+' ',head[:-1]+' '):
            if z.startswith(prefix):z=z[len(prefix):]
        for name in re.split(r'[,~/+·]',z):
            label=clean(name)
            if label.endswith(('길','로','가')):out.add(label)
    return out

def trace(roads,idx,xy):
    # Split the two matched fragments at the exact projected stations.
    # A geometric intersection alone is never a node in this search.
    if not idx:return None,'name'
    dist=np.asarray([g.distance(g.Point(q),roads.lines[idx]) for q in xy])
    if np.max(dist.min(axis=1))>28.:return None,'outside'
    offset={}
    for i,j in enumerate(dist.argmin(axis=1)):
        k=idx[j]; line=roads.lines[k]
        offset[i]=(k,line.project(g.Point(xy[i])))
    def node(p):return tuple(round(float(t),3)for t in p)
    network=nx.Graph()
    loc=[None,None]
    for col,k in enumerate(idx):
        if dist[:,col].min()>1200.:continue
        line=roads.lines[k]
        stops=sorted(set([0.,line.length]+[s for a,s in offset.values() if a==k]))
        for i,(other,s) in offset.items():
            if other==k:loc[i]=node(line.interpolate(s).coords[0])
        for a,b in zip(stops,stops[1:]):
            part=substring(line,a,b)
            for begin,end in zip(part.coords,list(part.coords)[1:]):
                u,v=node(begin),node(end)
                if u==v:continue
                low=max(a,min(b,line.project(g.Point(begin))))
                high=max(a,min(b,line.project(g.Point(end))))
                network.add_edge(u,v,mesh=k,start=u,lo=low,hi=high,weight=math.dist(u,v))
    try:steps=nx.shortest_path(network,*loc,weight='weight')
    except (nx.NetworkXNoPath,nx.NodeNotFound):return None,'split'
    if len(steps)<2:return None,'same point'
    geo=g.LineString(steps)
    runs=[]
    for a,b in zip(steps,steps[1:]):
        item=network[a][b]
        k=item['mesh']
        direct=1 if item['start']==a else -1
        lo,hi=item['lo'],item['hi']
        if runs and runs[-1][0]==k and runs[-1][3]==direct:
            old=runs[-1]
            runs[-1]=(k,min(lo,old[1]),max(hi,old[2]),direct)
        else:runs.append((k,lo,hi,direct))
    return (geo,runs,dist.min(axis=1)),''

# Each street is checked against a particular named row and a dated public
# Roadview observation. An updated register must be reconciled explicitly.
# Colours and motifs are visual interpretations, not per-brick survey data.
VIEWS={
    19:["중랑구 상봉중앙로8나길","2026-06","verge","Green edge by a fence, yellow edge and hump.","https://map.kakao.com/link/roadview/37.6013315,127.0910376",172],
    20:["중랑구 면목로48길","2026-07","rose","Red patterned surface, yellow and white hump.","https://map.kakao.com/link/roadview/37.5820644,127.0907852",95],
    23:["디지털로32길","2026-07","market","Red blocks, blue cross bands, a green shoulder.","https://map.kakao.com/link/roadview/37.4835427,126.9010099",33],
    25:["구로중앙로7길","2026-07","brick","Red blocks with pale spots beside the market.","https://map.kakao.com/link/roadview/37.4911177,126.8911639",54],
    31:["오류동 텃골(경인로15길)","2026-07","rose","Red surface, green kerb and yellow hump.","https://map.kakao.com/link/roadview/37.4953882,126.8389239",110],
    37:["곰달래로49길","2026-07","grey","Pale blocks, dark diagonal bands and a yellow edge.","https://map.kakao.com/link/roadview/37.5333024,126.8576433",331],
    40:["등촌로53길","2026-07","grey","Grey blocks with broken edge markings beside the school.","https://map.kakao.com/link/roadview/37.5494977,126.8624071",285],
    44:["초록마을로","2026-08","red","Muted red pavement, narrow yellow edges.","https://map.kakao.com/link/roadview/37.5421430,126.8496010",106],
    49:["까치산로24길","2026-08","grey","Grey block paving, yellow edges.","https://map.kakao.com/link/roadview/37.5492044,126.8525052",124],
    55:["위례성대로20길","2026-06","green","Green blocks edged in yellow, grey side pavement.","https://map.kakao.com/link/roadview/37.5089216,127.1271969",27],
    56:["양재대로72길","2026-06","green","Green paving and circular ironwork at the junction.","https://map.kakao.com/link/roadview/37.5092428,127.1285762",119],
    58:["송파대로38길(2구간)","2026-06","blue","Blue paving, pale chevrons and yellow edges beside the park.","https://map.kakao.com/link/roadview/37.5004520,127.1120446",142],
    61:["오금로68길","2026-06","diamond","Ochre and red geometric treatment on a steep street.","https://map.kakao.com/link/roadview/37.4911599,127.1494812",214],
    62:["성내천로29길","2026-06","grey","Grey patterned blocks with yellow borders.","https://map.kakao.com/link/roadview/37.5016309,127.1529670",42],
    64:["백제고분로7길","2026-06","ochre","Orange blocks, green accents near the stream.","https://map.kakao.com/link/roadview/37.5108362,127.0832250",268],
    65:["독산로64길","2026-08","mint","Mint and grey paving with yellow edges.","https://map.kakao.com/link/roadview/37.4656656,126.9044076",51],
    66:["시흥대로50길","2026-08","ochre","Orange and grey zones. Alternating white and yellow hump.","https://map.kakao.com/link/roadview/37.4514396,126.9030113",73],
    72:["강남구 삼성로85길","2026-06","slate","Slate grey pavers, ochre bands and edge stripes.","https://map.kakao.com/link/roadview/37.5045505,127.0546628",68],
    73:["강남구 선릉로86길","2026-06","plain","Faded grey treatment with a narrow coloured edge.","https://map.kakao.com/link/roadview/37.5035453,127.0515779",67],
    76:["강남구 테헤란로1길","2026-06","teheran","Yellow checker and fine crosses at the intersection.","https://map.kakao.com/link/roadview/37.4996468,127.0276866",333],
    78:["(신월3동) 가로공원로61길(양원초교 어린이보호구역)","2026-07","school","Orange bands and blue paint at a school gate.","https://map.kakao.com/link/roadview/37.5361584,126.8268281",349],
    79:["(신월3동) 남부순환로30길(양원초교 어린이보호구역)","2026-07","school","20 posted beside school, amber patches on grey.","https://map.kakao.com/link/roadview/37.5387238,126.8247737",88],
    80:["(신정3동) 신정로11길(지향초교 어린이보호구역)","2026-07","schoolRed","Red centre broken into grey paving by the school wall.","https://map.kakao.com/link/roadview/37.5118056,126.8381171",339],
    81:["(목2동) 목동중앙로13길(다솜어린이집 어린이보호구역)","2026-07","schoolGold","Ochre centre broken into slate blocks near the nursery.","https://map.kakao.com/link/roadview/37.5448983,126.8821173",329],
    83:["광진 아차산로30길","2026-06","weave","Diagonal ochre bands on grey blocks, blue at the junction.","https://map.kakao.com/link/roadview/37.5398842,127.0674865",203],
    84:["광진 광나루로50길","2026-06","mint","Green band across grey blocks, yellow edges and 30 sign.","https://map.kakao.com/link/roadview/37.5422760,127.0936399",231],
    85:["광진 천호대로129길","2026-06","plain","Grey asphalt by the shopfronts with a yellow edge.","https://map.kakao.com/link/roadview/37.5532789,127.0914827",42],
    86:["광진 뚝섬로32길","2026-06","plain","Narrow asphalt, yellow edge and striped hump.","https://map.kakao.com/link/roadview/37.5344731,127.0669497",23],
    87:["광진 광나루로19길","2026-06","brick","Clay pavers in broad sections with contrasting grey blocks.","https://map.kakao.com/link/roadview/37.5486130,127.0732519",3],
    90:["광진 군자로3길","2026-06","weave","Green and pale pink geometric bands on grey paving.","https://map.kakao.com/link/roadview/37.5445691,127.0705239",233],
    92:["광진 능동로17길","2026-06","plain","Asphalt and short edge lines along the slope.","https://map.kakao.com/link/roadview/37.5467635,127.0712032",276],
    94:["광진 능동로19길","2026-06","circle","Green circle and ochre band at a junction on grey.","https://map.kakao.com/link/roadview/37.5472011,127.0722954",282],
    95:["광진 자양로15길","2026-06","green","Turquoise-green block paving between shops.","https://map.kakao.com/link/roadview/37.5355777,127.0818779",252],
    96:["광진 능동로36길","2026-06","chevron","Pale diagonals on dark grey, yellow edge.","https://map.kakao.com/link/roadview/37.5560618,127.0801799",116],
    99:["광진 아차산로55길","2026-06","chevron","Grey with pale chevrons and yellow edges.","https://map.kakao.com/link/roadview/37.5377381,127.0865741",176],
    100:["광진 아차산로53길","2026-06","chevron","Pale blue-grey crossed stripes on asphalt.","https://map.kakao.com/link/roadview/37.5375685,127.0859824",167],
    101:["광진 아차산로51길","2026-06","chevron","Narrow lane, pale angular bands and a yellow edge.","https://map.kakao.com/link/roadview/37.5374112,127.0853378",163],
    103:["광진 자양로50길","2026-06","chevron","Diagonal white strips and bright edges between shops.","https://map.kakao.com/link/roadview/37.5521414,127.0937389",74],
    104:["광진 능동로10길","2026-06","grey","Cool grey paving with narrow yellow lines between trees.","https://map.kakao.com/link/roadview/37.5357908,127.0745310",117],
    105:["광진 동일로22길","2026-06","weave","Multicoloured geometric paving on grey.","https://map.kakao.com/link/roadview/37.5422869,127.0656236",293],
    106:["성덕정17길","2026-07","ochre","Worn ochre and grey, yellow sides and a marked hump.","https://map.kakao.com/link/roadview/37.5379584,127.0552721",357],
    111:["서오릉로20길","2026-06","weave","Orange angled bands on light grey blocks.","https://map.kakao.com/link/roadview/37.6163072,126.9092177",26],
    116:["연서로21길","2026-06","ochre","Criss-cross ochre, grey and orange paving at the junction.","https://map.kakao.com/link/roadview/37.6148034,126.9163016",299],
    117:["서대문 증가로10길","2026-07","grey","Crossed grey blocks and yellow edges beside red section.","https://map.kakao.com/link/roadview/37.5781920,126.9232676",47],
    118:["서대문 세검정로1길","2026-07","blue","Blue zigzags and 30 marking on grey paving.","https://map.kakao.com/link/roadview/37.5952915,126.9462666",359],
    119:["서대문 홍연길","2026-06","grey","Small light grey blocks with yellow edges.","https://map.kakao.com/link/roadview/37.5766497,126.9310698",56],
    124:["서대문 연세로4길","2026-06","sinchon","Light grey small blocks and yellow parking edge.","https://map.kakao.com/link/roadview/37.5571875,126.9378200",48],
    125:["서대문 연세로5가길","2026-07","sinchon","Grey pavers and scattered colour tiles, narrow yellow edge.","https://map.kakao.com/link/roadview/37.5573190,126.9360358",270],
    126:["서대문 연세로7안길","2026-06","sinchon","Grey pavers with bright square insets.","https://map.kakao.com/link/roadview/37.5581024,126.9360735",270],
    127:["서대문 연세로9길","2026-06","sinchonDark","Darker pavers, small colour squares and broken yellow edge.","https://map.kakao.com/link/roadview/37.5585244,126.9360783",270],
    128:["서대문 명지대2길","2026-06","plain","Coarse grey pavement and gutter.","https://map.kakao.com/link/roadview/37.5825876,126.9254073",195],
}
EXTRA_CHECKS={101:"https://map.kakao.com/link/roadview/37.5371258,127.0854504", 124:"https://map.kakao.com/link/roadview/37.5576951,126.9385040", 125:"https://map.kakao.com/link/roadview/37.5573177,126.9355946", 126:"https://map.kakao.com/link/roadview/37.5581059,126.9356771", 127:"https://map.kakao.com/link/roadview/37.5585263,126.9356927", 76:"https://map.kakao.com/link/roadview/37.4996950,127.0274837"}
def approve(table,evidence,output):
    profiles=sorted({v[2] for v in VIEWS.values()})
    for r in table:
        r.update(in_game='no',treatment='',view_month='',view='',bearing='',seen='',active_limit='',extra_view='')
    pieces=[]
    by_id={r['id']:r for r in evidence}
    counts=Counter()
    for i,view in VIEWS.items():
        name,date,style,observation,url,bearing=view
        row=table[i]
        need(row['id']==i and name==row['name'] and row['match']=='candidate',
             f'Check the new street entry for {name}')
        line=g.LineString(by_id[i]['xy'])
        lat,lon=map(float,url.split('/')[-1].split(','))
        pos=earth(np.array([[lon,lat]]))[0]
        need(line.distance(g.Point(pos))<15.,f'Check eye point on {name}')
        raw=int(float(row['limit_kmh']))
        limits=set()
        base=0.
        for part in by_id[i]['runs']:
            tx,ty=map(int,part['tile'].split('_'))
            old=part['limit']
            now=min(raw,old) if old>0 else raw
            limits.add(now)
            lo,hi=part['lo'],part['hi']
            need(0.<=lo<hi and hi<=part['total']+.001 and raw in (20,30) and not part['flags']&3,name)
            a,b=line.interpolate(base+(hi-lo)*.5).coords[0]
            pieces.append((tx,ty,part['mesh'],i,part['flags'],old,now,'Pattern::'+style,lo,hi,part['total'],part['width'],
                           round(base if part['orientation']>0 else base+hi-lo,4),part['orientation'],round(a,3),round(b,3)))
            base+=hi-lo
        counts[style]+=1
        row.update(in_game='yes',treatment=style,view_month=date,view=url,bearing=bearing,seen=observation,
                   active_limit='/'.join(map(str,sorted(limits))),extra_view=EXTRA_CHECKS.get(i,''))
    hold=table[102]
    need(hold['name']=='광진 아차산로49길' and hold['match']=='candidate','Review held street')
    hold.update(view_month='2026-06',view='https://map.kakao.com/link/roadview/37.5374526,127.0845413',
                extra_view='https://map.kakao.com/link/roadview/37.5370974,127.0846296',
                seen='Middle view opens at an arterial. Posts visible at a narrow entrance. Verify access and current finish.')
    need(len(set(r[:3] for r in pieces))==len(pieces),'check overlapping priority records')
    lines=['// Generated with Tools/pilot_priority_roads.py','#pragma once','namespace SeoulPriority {',
           'enum class Pattern {'+', '.join(profiles)+'};',
           'struct Zone {int tx,ty,road,id,flags,prior,limit;Pattern style;double lo,hi,total,width,start;int sense;double x,y;};',
           'inline constexpr Zone entries[]={']
    for r in sorted(pieces):
        lines.append(' {'+','.join(map(str,r))+'},')
    lines+=['};',f'inline constexpr int roads={len(VIEWS)};', '}','']
    (output/'MetroPriorityData.inl').write_text('\n'.join(lines))
    rows=[r for r in table if r['in_game']=='yes']
    return dict(count=len(rows),parts=len(pieces),held=len(table)-len(rows),
        length_m=round(sum(r[9]-r[8]for r in pieces),2),
        districts=sorted({r['district']for r in rows}),styles=dict(counts),
        posted_20=sum(r['limit_kmh']=='20' for r in rows),
        retained_10=sum('10' in r['active_limit']for r in rows),
        associated_probes=sum(r['hd_associated']for r in rows),sampled_m=sum(r['hd_probes']for r in rows),
        notes='Street name, continuity, end points, length, width and one-way status screen each road. Dated visual samples inform the finish only. An existing lower posted value wins. No new turns, pavements beyond the carriageway, bumps or signs are inferred.')

def generate(official,walk,cache,hd,manifest,output):
    full=json.loads(official.read_bytes())
    city=[r for r in full if r['CTPRVN_NM']=='서울특별시']
    need(len(city)>0,'No Seoul entries')
    tile=Streets(walk)
    tags=json.loads((cache/'matched.json').read_bytes())
    byname=defaultdict(list)
    for j,w in enumerate(tile.way):
        name=clean(tags.get(str(w),{}).get('name','') or str(tile.name[j]))
        if name and not tile.flags[j]&2:byname[name].append(j)
    survey=Survey(hd,manifest)
    table=[];evidence=[]
    for i,r in enumerate(city):
        xy=earth(standard(r));length=float(r['ET']);width=float(r['ROAD_BT'])
        labels=stems(r)
        cand=sorted({j for t in labels for j in byname[t]})
        way1=r['ONSD_PASNG_YN']=='Y'
        dto=dict(id=i,district=r['SIGNGU_NM'],name=r['PDSTRN_PRIOR_ROAD_NM'],date=r['REFERENCE_DATE'],
                 length_m=length,width_m=width,limit_kmh=r['OPRAT_LMTT_VE'] if float(r['OPRAT_LMTT_VE'])>0 else '',
                 one_way=r['ONSD_PASNG_YN'],road_parking=r['STKLT_YN'],match='',game_m='',start_m='',end_m='',
                 model_width_m='',prior_direction='',printed_marker='',hd_probes='',hd_associated='',ways='',
                 start='https://map.kakao.com/link/roadview/'+kpoint(xy[0]),end='https://map.kakao.com/link/roadview/'+kpoint(xy[1]))
        table.append(dto)
        data,why=trace(tile,cand,xy)
        if not data:dto['match']=why;continue
        line,runs,gaps=data
        directional=[];widths=[];items=[]
        for j,lo,hi,sign in runs:
            w=int(tile.way[j]);t=tags.get(str(w),{})
            cur=t.get('oneway:motorcar',t.get('oneway:motor_vehicle',t.get('oneway','')))
            direction=('forward' if sign>0 else 'reverse') if cur in ('yes','1','true') else (
                    ('reverse' if sign>0 else 'forward') if cur=='-1' else 'both')
            directional.append(direction)
            widths.append(round(float(tile.width[j]),2))
            items.append(dict(tile=str(tile.tile[j]),mesh=int(tile.order[j]),way=w,lo=round(lo,4),hi=round(hi,4),
                total=round(tile.lines[j].length,4),flags=int(tile.flags[j]),width=widths[-1],limit=int(tile.limit[j]),
                orientation=sign,direction=direction))
        direction=directional[0] if len(set(directional))==1 else 'mixed'
        pts=np.arange(.5,line.length,1.)
        def at(t):return g.get_coordinates(g.line_interpolate_point(line,t))
        delta=at(np.minimum(pts+.39,line.length))-at(np.maximum(pts-.39,0.))
        u=delta/np.maximum(.00001,np.linalg.norm(delta,axis=1))[:,None]
        if len(pts):
            xypts=at(pts)
            margin=(xypts-survey.offset)/survey.scale
            valid=np.ones(len(pts),bool)
            for shift in ((-14,-14),(-14,14),(14,-14),(14,14)):
                ix=(margin+shift)//2000
                valid&=np.isin(ix[:,0]*1000+ix[:,1],list(survey.present))
            _,in_line=survey.check(xypts[valid],u[valid])
            supported=int(np.sum(in_line<=6.))
        else:supported=0
        status='candidate'
        if max(gaps)>14.:status='endpoint'
        elif abs(length-line.length)>max(9.,length*.16):status='length'
        elif any(abs(width-x)>max(1.8,width*.38) for x in widths):status='width'
        elif direction=='mixed' or way1!=(direction!='both'):status='direction'
        elif any(abs((hi-lo)-float(substring(tile.lines[j],lo,hi).length))>.01 for j,lo,hi,_ in runs):status='stations'
        elif abs(sum(hi-lo for _,lo,hi,_ in runs)-line.length)>.08:status='geometry'
        elif not dto['limit_kmh']:status='no posted limit'
        dto.update(match=status,game_m=round(line.length,2),start_m=round(gaps[0],2),end_m=round(gaps[1],2),
            model_width_m='/'.join(str(w) for w in sorted(set(widths))),prior_direction=direction,
            printed_marker='/'.join(map(str,sorted(set(int(tile.limit[j]) for j,*_ in runs)))),
            hd_probes=len(pts),hd_associated=supported,ways=' '.join(map(str,sorted(set(i['way']for i in items)))))
        shape=np.asarray(line.coords).round(3).tolist()
        evidence.append(dict(id=i,runs=items,xy=shape))
    output.mkdir(exist_ok=True,parents=True)
    counts=Counter(v['match']for v in table)
    applied=approve(table,evidence,output)
    print('Runtime',applied)
    facts=dict(approved=applied,source=URL,source_sha256=digest(official),national=len(full),seoul=len(city),
        districts=sorted(set(v['district']for v in table)),screen=dict(counts),traces=evidence,
        note='Pins label corridors. Speed zero is treated as unspecified. A direction conflict is held for review. NGII proximity is independent horizontal evidence only.')
    write(output/'Priority roads.csv',table)
    (output/'Priority roads.json').write_text(json.dumps(facts,ensure_ascii=False,indent=2)+'\n')
    print('Priority roads',len(city),len(facts['districts']),counts)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('official','walk','cache','hd','manifest','output'):p.add_argument('--'+k,type=Path,required=True)
    generate(**vars(p.parse_args()))
