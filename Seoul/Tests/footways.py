"""Portable integrity tests of the active game data. Only Python's standard library is needed."""
from collections import Counter, defaultdict
import csv
import hashlib
import json
import math
from pathlib import Path
import struct
import zlib

ROOT=Path(__file__).resolve().parents[1]
METRO=ROOT/'Content/Metro'
DB=METRO/'Footways'
REF=ROOT/'Reference/Footways'


def record(name):
    return json.loads((REF/(name+'.json')).read_bytes())


def routes():
    data=(DB/'Routes.bin').read_bytes()
    magic,count=struct.unpack_from('<ii',data)
    assert magic==0x46575032 and count==record('Network')['routes']
    pos=8
    for i in range(count):
        n,k,link=struct.unpack_from('<iiq',data,pos)
        pos+=16
        assert 2<=abs(n)<=20000 and 1<=k<=5 and link>0
        end=pos+12*abs(n)
        yield i,k,link,n<0,memoryview(data)[pos:end]
        pos=end
    assert pos==len(data)


def check_paths():
    stats=record('Network')
    assert hashlib.sha256((DB/'Routes.bin').read_bytes()).hexdigest()==stats['sha256']
    choices=record('Corners')
    assert len(choices)==25
    starts=0
    check={}
    for gu in choices:
        assert len(gu['corners'])==36
        for c in gu['corners']:
            check.setdefault(c['id'],[]).append(c)
            starts+=1
    kind=['','Seoul link','Seoul shared link','OSM sidewalk','OSM path','OSM sidewalk side']
    districts=Counter()
    counts=Counter()
    total=0.
    vertices=seams=islands=0
    with (REF/'Routes.csv').open(encoding='utf8') as f:
        rows=csv.DictReader(f)
        for i,k,link,circular,raw in routes():
            meta=next(rows)
            assert int(meta['route'])==i and meta['source']==kind[k]
            refs=list(map(int,meta['link_or_way_ids'].split()))
            assert refs[0]==link and min(refs)>0
            seams+=len(refs)-1
            if int(meta['enters_mapped_island']):
                assert k in (3,4)
                islands+=1
            length=0.
            nodes=list(struct.iter_unpack('<fff',raw))
            assert (nodes[0][:2]==nodes[-1][:2])==circular
            vertices+=len(nodes)
            districts[meta['district']]+=1
            counts[kind[k]]+=1
            for n,(x,y,r) in enumerate(nodes):
                assert 0<=r<=.881 and abs(x)<50000 and abs(y)<50000
                if n==0:
                    continue
                d=math.hypot(x-nodes[n-1][0],y-nodes[n-1][1])
                assert .05<d<1100
                length+=d
            assert length>7.99 and abs(length-float(meta['metres']))<.012,(i,length,meta)
            total+=length
            for turn in check.pop(i,[]):
                assert turn['link']==refs and turn['source']==kind[k]
                assert 9.48<turn['enter']<turn['leave']<length-10.48
                target=(turn['enter']+turn['leave'])*.5
                for a,b in zip(nodes,nodes[1:]):
                    d=math.dist(a[:2],b[:2])
                    if target<=d:
                        u=target/d
                        assert min(a[2],b[2])>.524
                        assert math.dist([a[j]*(1-u)+b[j]*u for j in (0,1)],turn['at'])<.09
                        break
                    target-=d
                else:
                    raise AssertionError(i)
        assert next(rows,None) is None
    assert not check and counts==stats['sources'] and len(districts)==25
    assert vertices==stats['vertices'] and islands==stats['registered_island_routes'] and seams==stats['seam_joins']
    assert abs(total/1000-stats['km'])<.009
    print(f'{len(districts)} districts, {sum(counts.values())} routes, {vertices} knots, {starts} turns, {total/1000:.2f} km')


def check_evidence():
    """Cross-check the published marker results and actual movement without GIS libraries."""
    checks=record('Checks')
    summary=checks['routes']['old_dividers']
    assert checks['routes']['sha256']==record('Network')['sha256']
    assert hashlib.sha256((REF/'DividerChecks.csv').read_bytes()).hexdigest()==summary['sha256']
    def rows(name):
        with (REF/(name+'.csv')).open(encoding='utf8') as f:
            yield from csv.DictReader(f)
    historic={int(r['legacy_id']):r for r in rows('MedianReview')}
    assert len(historic)==record('Before')['candidates']==summary['reviewed']
    supports=checks['routes']['endpoints']
    assert hashlib.sha256((REF/'IslandConnections.csv').read_bytes()).hexdigest()==supports['sha256']
    island_sources={v['route']:[str(k) for k in v['osm']] for v in checks['routes']['median_links']}
    mapped=set(island_sources)
    endpoints=Counter()
    for item in rows('IslandConnections'):
        k=int(item['route'])
        assert item['osm_way_ids'].split()==island_sources[k]
        assert item['support_id'] and 0<=float(item['gap_m'])<=1.3521
        if item['support_type'].startswith('OSM'):
            assert item['support_id'] not in island_sources[k]
        endpoints[k,item['end']]+=1
    assert set(endpoints)=={(k,end) for k in mapped for end in ('start','end')}
    assert len(endpoints)==supports['endpoints'] and sum(endpoints.values())==supports['records']
    assert not supports['missing']
    print(f'{len(mapped)} mapped island paths with separate map support at all {len(endpoints)} ends')
    nearby=defaultdict(list)
    seen=set()
    in_boundaries=any_count=at_count=0
    referenced=set()
    for result in rows('DividerChecks'):
        old=int(result['legacy_id'])
        assert old not in seen and int(result['tested_sections'])>0
        seen.add(old)
        source=historic[old]
        in_boundaries+=source['district']!='edge'
        some=set(map(int,result['mapped_in_any_section'].split()))
        at=set(map(int,result['mapped_at_marker'].split()))
        assert at<=some<=mapped
        referenced.update(some)
        at_count+=bool(at)
        any_count+=bool(some)
        nearby[int(result['nearest_current_route'])].append((float(source['east_m']),float(source['south_m']),
                                                             float(result['point_to_route_m'])))
    assert seen==set(historic) and in_boundaries==checks['routes']['candidates_in_districts']
    assert summary['all_sections_clear']==len(seen)-any_count
    assert summary['mapped_at_marker']==at_count and summary['mapped_in_any_section']==any_count
    assert sorted(referenced)==summary['mapped_routes'] and summary['unchecked']==0
    assert not checks['routes']['unverified_median_entries']
    movement=defaultdict(list)
    if 'gameplay' in checks:
        proof=checks['gameplay']
        sites=record('GameplaySites')
        assert hashlib.sha256((REF/'Movement.csv').read_bytes()).hexdigest()==proof['movement_sha256']
        counts=Counter()
        for line in rows('Movement'):
            district=int(line['district_id'])-1
            legacy=int(line['legacy_id'])
            assert 0<=district<25 and any(legacy==r['legacy'] for r in sites[district]['cases'])
            counts[district,int(line['tick'])]+=1
            movement[int(line['route'])].append(tuple(float(line[k]) for k in
                                                      ('east_m','south_m','along_path_m','offset_m')))
        assert set(counts)=={(d,t) for d in range(25) for t in range(20,201,20)}
        assert sum(counts.values())==proof['position_log_points']==proof['independently_matched']
        assert len(movement)==proof['route_ids'] and not proof['traffic_intrusions']
    # Recalculate distances and sidestep bounds directly on the packed floats.
    # Each logged coordinate or measure was rounded to four decimals by Unreal.
    for i,_,_,_,raw in routes():
        if i not in movement and i not in nearby:
            continue
        nodes=list(struct.iter_unpack('<fff',raw))
        segments=[]
        s=0.
        for a,b in zip(nodes,nodes[1:]):
            length=math.dist(a[:2],b[:2])
            segments.append((a,b,length,s))
            s+=length
        for x,y,d in nearby.pop(i,[]):
            best=math.inf
            for (px,py,_),(qx,qy,_),length,_ in segments:
                dx,dy=qx-px,qy-py
                u=max(0.,min(1.,((x-px)*dx+(y-py)*dy)/(length*length)))
                best=min(best,math.hypot(x-px-u*dx,y-py-u*dy))
            assert abs(d-best)<.0051,(i,d,best)
        for x,y,pos,delta in movement.pop(i,[]):
            for (px,py,pl),(qx,qy,ql),length,start in segments:
                if not start-.0001<=pos<=start+length+.0001:
                    continue
                t=min(1.,max(0.,(pos-start)/length))
                offset=math.hypot(x-px-(qx-px)*t,y-py-(qy-py)*t)
                if offset<=min(pl,ql)+.0003 and abs(offset-delta)<.00021:
                    break
            else:
                raise AssertionError((i,pos,delta))
    assert not nearby and not movement
    print(f'{len(seen)} divider checks, {any_count} overlaps with supported walks, {at_count} at marker')
    if 'gameplay' in checks:
        print(f"{proof['independently_matched']} game positions checked against route and sidestep limits")


def stripe_data():
    backup=(METRO/'crossings.bin').read_bytes()
    data=(DB/'Banks.bin').read_bytes()
    magic,n,additional=struct.unpack_from('<III',data)
    assert magic==0x46424B31 and struct.unpack_from('<II',backup)==(0x53435731,n)
    assert len(backup)==8+36*n and len(data)==12+12*n+40*additional
    for i in range(n):
        x,y,a,b,h,d,_,_,tag=struct.unpack_from('<9f',backup,8+i*36)
        good,finish1,finish2=struct.unpack_from('<iff',data,12+i*12)
        assert good in (0,1)
        yield i,good,(x,y,a,b,h,d,finish1,finish2,tag,3.12)
    for i in range(additional):
        yield i+n,1,struct.unpack_from('<10f',data,12+n*12+i*40)


def check_banks():
    stats=record('Banks')
    raw=stats['banks']
    active=0
    added=0
    with (REF/'ExtraCrossings.csv').open(encoding='utf8') as f:
        extras={int(v['id']):v for v in csv.DictReader(f)}
    hits=[]
    for i,good,row in stripe_data():
        x,y,a,b,h,d,u,v,signal,width=row
        active+=good
        assert all(map(math.isfinite,row)) and abs(math.hypot(a,b)-1.)<.001
        assert 2.4<=h<d<=28. and 3.1<=width<60. and signal in (1,2)
        if good:
            assert 1.03<=abs(u)<=18.1 and 1.03<=abs(v)<=18.1
        if i>=raw:
            src=extras.pop(i)
            assert abs(float(src['east'])-x)<.002 and abs(float(src['width'])-width)<.001
            if src['mgmt']==record('Sajik')['crossing']:
                hits.append(i)
                assert d>14.5 and 28.<2*h<29. and 8.<width<9. and abs(a)>.99
            added+=1
    assert not extras and len(hits)==1
    assert active==stats['active'] and added==stats['additions'] and raw+added-active==stats['inactive']
    print(f'{active} usable crossing routes, {added} registered additions, {stats["inactive"]} unavailable for AI')


def check_assignments():
    stats=record('Banks')
    places={}
    with (REF/'CrossingDecisions.csv').open(encoding='utf8') as f:
        for row in csv.DictReader(f):
            key=(row['tile'],int(row['pin']))
            assert key not in places
            places[key]=row
    assert len(places)==len({p['register'] for p in places.values()})==stats['pin_ids']
    counts=Counter(r['source'] for r in places.values())
    assert counts.pop('no surface')==stats['without_surface'] and counts==stats['paint_types']
    assert counts['unresolved']==record('Surface')['withheld']
    # The side-road record at Wangsimni-ro used to paint half the through road.
    narrow=places['5_3',6]
    assert narrow['register']=='06-0000043631' and narrow['source']=='A004_A'
    assert 3.8<float(narrow['length'])<4.2 and abs(float(narrow['dy']))>.94
    assert abs(float(narrow['east'])-5982.354)<.02
    assert places['5_3',13]['source']=='unresolved'
    assert places['-1_-1',66]['register']==record('Sajik')['crossing']
    with (REF/'ProjectionReview.csv').open(encoding='utf8') as f:
        for row in csv.DictReader(f):
            marker=places[row['tile'],int(row['pin'])]
            assert row['decision']==marker['source']
    file=REF/'CrossingAssignments.csv'
    assert hashlib.sha256(file.read_bytes()).hexdigest()==stats['assignments_sha256']
    with file.open(encoding='utf8') as f:
        proof={int(r['id']):r for r in csv.DictReader(f)}
    assert len(proof)==len({r['register'] for r in proof.values()})==stats['active']
    total=0
    for i,good,row in stripe_data():
        if not good:
            assert i not in proof
            continue
        item=proof.pop(i)
        marker=places[item['tile'],int(item['pin'])]
        assert marker['source'] not in ('unresolved','no surface') and marker['match']!='conflict'
        for k in ('register','source','east','south','dx','dy','length','width'):
            assert marker[k]==item[k]
        x,y,a,b,h,depth,finish1,finish2,tag,pitch=row
        assert int(marker['signal'])==tag
        px,py,dx,dy,l,w=(float(item[k]) for k in ('east','south','dx','dy','length','width'))
        # Check all vertices of the two swept lines in the rendered paint frame.
        # Both bounds are linear, so this proves containment between endpoints.
        across=along=0.
        for offset in (-.72,.72):
            for t in (-h,h):
                u=x+a*offset-b*t-px
                v=y+b*offset+a*t-py
                across=max(across,abs(u*dy-v*dx))
                along=max(along,abs(u*dx+v*dy))
        assert w*.5-across>=.199 and l*.5-along>-.011
        assert abs(float(item['inside_edge_m'])-(w*.5-across))<.0003
        assert abs(float(item['end_margin_m'])-(l*.5-along))<.0003
        total+=1
    assert not proof
    print(f'{len(places)} unique municipal IDs, {total} crossings checked against their own paint on both sides')



def check_tiles():
    stats=record('Surface')
    with (REF/'Paint.csv').open(encoding='utf8') as f:
        marks={(item['tile'],int(item['index'])):item for item in csv.DictReader(f)}
    with (REF/'CrossingFits.csv').open(encoding='utf8') as f:
        for row in csv.DictReader(f):
            key=(row['tile'],int(row['pin']))
            assert key not in marks
            marks[key]=dict(east=row['x'],south=row['y'],source=row['source'])
    assert sum(v.get('source')=='unresolved' for v in marks.values())==stats['withheld']
    assets={f.stem:f for f in (DB/'Surface').glob('*.bin')}
    assert len(marks)==stats['replaced_marks'] and len(assets)==stats['tiles']==len(stats['counts'])
    assert assets.keys()=={f.stem for f in METRO.glob('*[0-9]_*[0-9].bin')}
    sides={}
    for key,path in assets.items():
        tile=tuple(map(int,key.split('_')))
        buf=path.read_bytes()
        raw=zlib.decompress(buf[4:])
        assert len(raw)==struct.unpack_from('<I',buf)[0]
        magic,n,m=struct.unpack_from('<III',raw)
        assert magic==0x46535732 and [n,m]==stats['counts'][key][-2:]
        assert len(raw)==12+28*n+20*m+4*131072
        for j in range(n):
            pin,x,y,dx,dy,length,width=struct.unpack_from('<i6f',raw,12+j*28)
            reg=marks.pop((key,pin))
            assert math.hypot(x-float(reg['east']),y-float(reg['south']))<.003
            if reg.get('source')=='unresolved':
                assert length==width==0.
            else:
                assert abs(math.hypot(dx,dy)-1.)<.001 and 0<length<100. and 0<width<60.
        for x,y,u,v,style in struct.iter_unpack('<4fi',raw[12+n*28:12+n*28+20*m]):
            assert 1<=style<=4 and .01<math.hypot(x-u,y-v)<2.56
        # Compare every single overlapping apron cell in the four channels.
        masks=raw[12+28*n+20*m:]
        for k in range(4):
            field=masks[k*131072:(k+1)*131072]
            for side in (0,1):
                a=125*side
                side_x=hashlib.sha256(b''.join(field[y+a:y+a+3] for y in range(0,len(field),128))).digest()
                side_y=hashlib.sha256(field[128000*side:128000*side+3072]).digest()
                sides[tile[0],tile[1],k,side]=side_x
                sides[tile[0],tile[1],k,2+side]=side_y
    seams=0
    for x,y in (tuple(map(int,k.split('_'))) for k in assets):
        for a,b,axis in ((1,0,0),(0,1,2)):
            if (x+a,y+b,0,axis) not in sides:
                continue
            for k in range(4):
                assert sides[x,y,k,axis+1]==sides[x+a,y+b,k,axis],(x,y,k,axis)
            seams+=1
    assert not marks
    print(f'{len(assets)} ground tiles, {seams} matching seams, {stats["painted"]} mapped zebra placements, {stats["withheld"]} unverified projections withheld')


if __name__=='__main__':
    check_paths()
    check_evidence()
    check_banks()
    check_assignments()
    check_tiles()
