"""Join Seoul's bus-stop sequence to the active BIS node, section, and directed
link inventories. Render only independently corroborated sections of a route.
No API keys or inferred straight connections between missing traces.
"""
from collections import Counter,defaultdict
import sys
from shapely.ops import substring
from field_base import *

def bis(src,number):
    with (src/f'TData-{number}.csv').open(encoding='utf-8-sig',newline='') as f:
        reader=csv.reader((v.replace('\ufeff','') for v in f))
        next(reader)
        yield from reader

def leg_file():
    records=(db/'services.txt').read_text().splitlines()
    payload=zlib.decompress((db/'transit.bin').read_bytes()[4:])
    assert struct.unpack_from('<ii',payload)==(0x53425431,len(records))
    paths={};offset=8
    for i,rec in enumerate(records):
        route,_,seq,first,last,*rest=rec.split('|')
        n,m,a,b=struct.unpack_from('<iiff',payload,offset);offset+=16
        xy=np.frombuffer(payload,'<f4',2*n,offset).reshape(-1,2);offset+=8*n+m*12
        paths[int(route),int(seq),int(first),int(last)]=(i,substring(g.LineString(xy),a+4.56,b+4.56),int(rest[-2]))
    assert len(paths)==len(records) and offset==len(payload)
    return paths

def linework(src,keys):
    # An ID may describe a short piece in #52 and its unsplit predecessor in #63.
    # Never concatenate the two vocabularies into a single stop-to-stop shape.
    networks={}
    for num in (52,63):
        traces={};nodes={}
        networks[num]=(traces,nodes)
        for row in bis(src,num):
            key=int(row[0])
            if key not in keys or key in traces or row[17]!='1':continue
            try:
                # The source stores |lon.whole.lonfraction.lat.whole.latfraction|
                pts=(v.split('.') for v in row[16].split('|') if v)
                p=earth([[float(a+'.'+b),float(c+'.'+d)] for a,b,c,d in pts])
                if len(p)<2 or not np.isfinite(p).all() or np.max(abs(p))>120000:continue
                if math.dist(p[0],p[-1])<.1:continue
                traces[key]=p;nodes[key]=tuple(row[1:3])
            except (TypeError,ValueError):continue
    return networks

def candidates(points,sections):
    # The link recorded at the stop can be the first or the last short link
    # at a junction. Use directed section rows to fill gaps, and bound detours.
    def unique(seq):
        v=[]
        for k in seq:
            if not v or k!=v[-1]:v.append(k)
        return tuple(v)
    direct=unique(v[4] for v in points)
    if direct:yield direct
    alt=[]
    for record in points[1:]:
        span=sections.get(record[3],())
        if not span or len(span)>30:break
        alt.extend(q[1] for q in span)
    else:
        curve=unique(alt)
        if curve!=direct:yield curve
    span=sections.get(points[-1][5],())
    if 0<len(span)<=50:
        curve=unique(q[1] for q in span)
        if curve!=direct:yield curve

def observed(network,keys,x,y,metres):
    trace,nodes=network
    if any(k not in trace for k in keys):return 'missing'
    pieces=[trace[k] for k in keys]
    for m,n in zip(keys,keys[1:]):
        gap=math.dist(trace[m][-1],trace[n][0])
        common=nodes[m][1]==nodes[n][0] and nodes[n][0] not in ('','-','0')
        if gap>(13.5 if common else 3.5):return 'gap'
    full=g.LineString(np.concatenate(pieces))
    a,b=full.project(x),full.project(y)
    if b-a<12:return 'direction'
    if abs(b-a-metres)>max(16.,metres*.095):return 'distance'
    if max(full.distance(x),full.distance(y))>23:return 'offset'
    sub=substring(full,a,b)
    if max(sub.distance(x),sub.distance(y))>23:return 'projection'
    lengths=[g.LineString(v).length for v in pieces]
    # Include only portions of a record between the two projected stops.
    kept=[];start=0.
    for j,(key,size) in enumerate(zip(keys,lengths)):
        if j:start+=math.dist(pieces[j-1][-1],pieces[j][0])
        section=min(start+size,b)-max(a,start)
        if section>.1:kept.append((key,round(section,1)))
        start+=size
    if not kept:return 'empty'
    return sub,kept

def strip_label(s):
    return ' '.join(str(s).replace('(',' ').replace(')',' ').replace(',',' ').replace('?',' ').split())[:46]

def track_match(ref_path,fitted):
    # Only attribute links to 3D rides that follow the observed corridor and direction.
    if abs(ref_path.length-fitted.length)>max(11.,.09*ref_path.length):return
    ratio=np.linspace(0,1,48)
    v=g.line_interpolate_point(ref_path,ratio,normalized=True)
    u=g.line_interpolate_point(fitted,ratio,normalized=True)
    dev=g.distance(u,v)
    dot=np.sum(np.diff(g.get_coordinates(v),axis=0)*np.diff(g.get_coordinates(u),axis=0),axis=1)
    if np.median(dev)>10 or np.max(dev)>19 or np.min(dot)<=0.:return
    return np.round([np.median(dev),np.max(dev)],2).tolist()

def build(src):
    file=src/'OA-1095-20261102.xlsx'
    sequences=defaultdict(list);titles={};board=[];labels={};kinds={}
    engines=leg_file()
    for route,name,seq,node,ars,title,lon,lat in book(file):
        if None in (route,seq,node,lon,lat):continue
        titles[int(route)]=str(name)
        # BIS also identifies non-passenger timing points and Hangang Bus landings.
        # Road stops named after a nearby landing still belong to the street network.
        kind=8 if '(가상)' in str(title) else 16 if str(title).startswith('한강버스.') else 0
        assert kinds.setdefault(int(node),kind)==kind
        assert (kind==16)==str(name).startswith('한강버스')
        sequences[int(route)].append((int(seq),int(node),len(board)))
        board.append((lon,lat));labels[len(board)-1]=(str(ars or ''),strip_label(title))
    places=earth(board);town=district(places)
    stops=defaultdict(list);routes=defaultdict(list);needed=set();keys=set()
    for row in bis(src,58):
        route=int(row[0])
        if route not in titles or row[-1]!='1':continue
        value=tuple(int(row[i]) for i in (1,14,3,4,7,5))+(float(row[11]),)
        routes[route].append(value)
        needed.update(value[i] for i in (3,5));keys.add(value[4])
    for route,items in routes.items():
        items.sort()
        for i,item in enumerate(items):stops[route,item[2]].append(i)
    sections=defaultdict(list)
    for row in bis(src,62):
        code=int(row[0])
        if code in needed:sections[code].append((int(row[1]),int(row[2])));keys.add(int(row[2]))
    for s in sections.values():s.sort()
    central={(int(v[0]),int(v[1])) for v in bis(src,55) if v[2]=='1'}
    networks=linework(src,keys)
    speeds=read(audit/'Speeds.json')['profiles']
    by_link=defaultdict(list)
    for i,profile in enumerate(speeds):
        for key in profile[4]:by_link[int(key)].append(i)
    print('Source',len(routes),'lines',[len(traces) for traces,_ in networks.values()],'links',len(engines),'3D rides',flush=True)
    stats=Counter();cases=[];matched=[];attributed=[];summary=[];sites=set()
    payload=bytearray(struct.pack('<ii',0x42555333,0))
    order=sorted(sequences,key=lambda r:(len(titles[r]),titles[r],r))
    for route in order:
        source=sorted(sequences[route])
        visits=[];corridor=routes[route];rollup=Counter()
        for idx,(seq,first,home) in enumerate(source):
            hint=-1;last=-1;path=None;links=[];fit=None;metres=0;tags=[];bis_id=0;provider=0
            if idx+1<len(source):
                seq2,last,away=source[idx+1]
                hint,base,origin_gu=engines.get((route,seq,first,last),(-1,None,-1))
            gu=int(town[home])
            if gu<0 and hint>=0:gu=origin_gu
            if gu<0:continue
            if hint>=0 and (kinds[first] or kinds.get(last)):
                stats['suppressed']+=1;hint=-1
            sites.add(first)
            ars,name=labels[home]
            if last>=0 and seq2==seq+1:
                options=[(a,b) for a in stops[route,first] for b in stops[route,last] if
                         0<b-a<=48 and corridor[b][1]==corridor[a][1]+1]
                if len(options)>1:options=[(a,b) for a,b in options if corridor[a][1]==seq]
                reason='ambiguous' if options else 'changed'
                if len(options)==1:
                    m,n=options[0];run=corridor[m:n+1]
                    reason='no_link';length=run[-1][6];bis_id=run[-1][5]
                    if 12<=length<=8000:
                        x,y=g.Point(places[home]),g.Point(places[away])
                        for ids in candidates(run,sections):
                            for version,network in networks.items():
                                found=observed(network,ids,x,y,length)
                                if isinstance(found,str):reason=found;continue
                                path,links=found;metres=round(length);provider=version;break
                            if provider:break
                    if path is None:bis_id=0
                if path is None:stats[reason]+=1
            traced=path is not None
            if traced:
                rollup['links']+=1;stats['traced']+=1;stats['metres']+=metres
                matched.append(gu)
                if hint>=0:fit=track_match(path,base)
                if fit is not None:attributed.append(gu)
            if hint>=0:stats['ride']+=1
            flags=kinds[first]
            if flags==8:stats['virtual_calls']+=1
            if flags==16:stats['ferry_calls']+=1
            if fit is not None:flags|=1
            if any((route,k) in central for k,_ in links):
                flags|=2;stats['median']+=1
            if last!=-1 and town[away]<0:flags|=4
            coords=np.asarray(path.simplify(.65).coords) if traced else np.empty((0,2))
            # Region-specific commercial names sometimes contain unsupported punctuation.
            # Keep the original node number and ARS identifier as the fallback.
            station=text_codes(name)
            if len(station)==1:station=text_codes(ars or str(first));stats['numeric_label']+=1
            assert len(station)>1 and len(coords)<2000 and 0<=gu<25
            code=int(ars) if ars.isdigit() and len(ars)<=5 else -1
            visits.append(struct.pack('<iiiiffiiiii',seq,first,code,gu,*places[home],hint,metres,flags,bis_id,len(coords))+
                          station+coords.astype('<f4').tobytes())
            # Profiles use the same national link ID and a single unambiguous TOPIS service.
            # The simulated driver still follows road width, collision and corner constraints.
            if fit is not None:
                total=sum(d for k,d in links);cursor=0.
                for k,d in links:
                    if len(by_link[k])==1:
                        tags.append((round(cursor/total,5),round((cursor+d)/total,5),by_link[k][0]))
                    cursor+=d
            visits[-1]+=struct.pack('<i',len(tags))+b''.join(struct.pack('<ffi',*v) for v in tags)
            if tags:stats['profile']+=1
            if traced or hint>=0:
                cases.append([route,seq,first,last,bis_id,metres,gu,hint,fit,flags,links,tags,provider])
            rollup['rides']+=int(hint>=0)
        if not visits:continue
        label=text_codes(strip_label(titles[route]))
        if len(label)==1:label=text_codes(str(route));stats['numeric_route']+=1
        num=''.join(ch for ch in titles[route] if ch.isdigit())
        query=(num or str(route)).encode('ascii')
        payload+=struct.pack('<iii',route,len(visits),len(query))+query+label+b''.join(visits)
        summary.append([route,titles[route],len(visits),rollup['links'],rollup['rides']])
    struct.pack_into('<i',payload,4,len(summary))
    stats.update(dict(routes=len(summary),stops=len(sites),positions=sum(v[2] for v in summary),fit3d=len(attributed)))
    special={i:kinds[i] for i in sorted(sites) if kinds[i]}
    stats.update(waypoints=sum(v==8 for v in special.values()),terminals=sum(v==16 for v in special.values()),
                 street_stops=len(sites)-len(special),ferry_lines=sum(row[1].startswith('한강버스') for row in summary))
    links_used={k for v in cases for k,d in v[10]}
    stats['directed_links']=len(links_used)
    print(stats,flush=True)
    print('observed',counts(matched),'3D',counts(attributed),flush=True)
    print('Example at Hongik Univ.',[r[:10]for r in cases if r[7]==1394],flush=True)
    assert stats['ride']+stats['suppressed']==len(engines) and len(set(attributed))==25
    save('Bus',payload,dict(sources=digest([file,db/'transit.bin',db/'services.txt',audit/'Speeds.json']+
        [src/f'TData-{n}.csv' for n in [52,55,58,62,63]]),counts=dict(stats),by_district=counts(matched),
        fitted=counts(attributed),special=special,lines=summary,fields='route sequence origin destination section distance_m district game_leg fit_median_max flags links profiles shape_source'.split(),
        routes=cases,by_source=dict(Counter(v[12] for v in cases if v[12]))))
if __name__=='__main__':build(Path(sys.argv[1]))
