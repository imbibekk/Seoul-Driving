"""Create a self-contained interface to the release's registered data. No credentials or feed files."""
from pathlib import Path
import field_bus_guide
import field_transport
from collections import Counter
import csv,shutil,struct,zlib,json,sys,re
from datetime import datetime,timedelta,timezone

base=Path(__file__).resolve().parents[1]
field=base/'Reference/Field'
content=base/'Content/Metro/Field'
def read(what):
    return json.loads((field/(what+'.json')).read_bytes())

def samples(report,visits):
    if not report:return []
    parsed=[]
    for line in report.read_text(errors='replace').splitlines():
        match=re.search(r'TOUR_STOP (\d+ \d+ \d+ -?\d+ \d+ \d+ \d+ \d+ \d+)\s*$',line)
        if not match:continue
        gu,pin,active,profile,packet,axes,walk,address,stamp=map(int,match[1].split())
        assert gu==len(parsed) and pin==visits[gu]['site'] and pin==active
        assert axes<=2 and walk<=visits[gu]['walks'] and ((not axes and not walk) or packet)
        at=datetime.fromtimestamp(stamp,timezone(timedelta(hours=9))).strftime('%Y-%m-%d %H:%M:%S') if stamp else ''
        parsed.append([at,profile,packet,axes,walk,address])
    if len(parsed)!=25:raise ValueError('Need 25 captures from the same district run')
    return parsed

def render(dest,data):
    rows=data['sites']
    # Treat each profile as a distinct choice, even for consecutive links with one road name.
    # Cache only the result of a complete package sweep. The game always checks the current lane.
    approach_file=dest/'Approaches.csv'
    if approach_file.is_file():
        with approach_file.open(encoding='utf-8-sig',newline='') as handle:
            table={(int(r['site']),r['selected_id']):r for r in csv.DictReader(handle)}
        assert len(table)==sum(len(s['r']) for s in rows)==2471
        for s in rows:
            for j,r in enumerate(s['r']):
                test=table[s['id'],str(r[0])]
                s['r'][j]=[*r[:3], [int(test['exact']),test['start_name'],test['start_id'],float(test['from_junction_m'])]]
            s['x']=sum(r[3][0] for r in s['r'])
            s['r'].sort(key=lambda r:not r[3][0])
    refresh=dest/'Current.json'
    revised=json.loads(refresh.read_bytes()) if refresh.is_file() else {}
    for i,town in enumerate(data['towns'],1):
        town.pop('revised',None)
        if revised:
            assert revised['junctions'][i-1]==town['site']
            assert (dest/f'Current_{i:02d}.png').is_file()
            town['revised']=True
    emit=json.dumps(data,ensure_ascii=False,separators=(',',':')).replace('<',r'\u003c')
    template=(base/'Tools/field_guide.html').read_text()
    (dest/'index.html').write_text(template.replace('__FIELD_DATA__',emit))


def build(dest,captures,report=None,revisits=None,again=None):
    dest.mkdir(parents=True,exist_ok=True)
    streets,traffic,maps,road,rail,lines,walk=map(read,('Streets','Speeds','Junctions','Roads','Metro','Bus','Walking'))
    towns=json.loads((base/'Reference/Atlas/Bounds.json').read_bytes())
    trains=Counter(p[4] for p in rail['platforms'] if p[4]>=0)
    zebra=Counter(x[1] for x in walk['records'])
    rows=[]
    # One real day is exported for the field guide. All 8,760 hours live in the game.
    source=zlib.decompress((content/'Hours/05.bin').read_bytes()[4:])
    _,begin,count,n=struct.unpack_from('<4I',source)
    assert begin<=3048<begin+count-23 and n==4472
    day=16+8*n+(3048-begin)*n*2
    profiles={}
    for i,(key,name,*_) in enumerate(traffic['profiles']):
        assert struct.unpack_from('<q',source,16+8*i)[0]==int(key)
        speeds=[struct.unpack_from('<H',source,day+2*(h*n+i))[0] for h in range(24)]
        profiles[i]=[key,name,speeds]
    assert profiles[99][2][8]==833
    for _,site,name,town,d,axis,pos,_ in maps['sites']:
        ids=[i for _,i in road['approaches'].get(str(site),[])]
        # Start the guide on the same road as the Gwanghwamun demo.
        if site==1813:ids.sort(key=lambda i:i!=99)
        rows.append(dict(id=site,n=name,g=town,x=round(pos[0]),y=round(pos[1]),a=sum(k>=0 for k in axis),
                         w=zebra[site],r=[profiles[i] for i in ids]))
    rows.sort(key=lambda item:(item['g'],item['n'],item['id']))
    districts=[]
    for j,town in enumerate(towns):
        values=[maps['counts'][j],maps['eligible'][j],walk['counts'][j],traffic['counts'][j],
                lines['by_district'][j],lines['fitted'][j],trains[j],streets['pavement']['by_district'][j],
                streets['panels']['by_district'][j]]
        assert min(values)>0
        districts.append(dict(n=town['name'],v=values))
    with (dest/'Districts.csv').open('w',encoding='utf-8-sig',newline='') as f:
        writer=csv.writer(f)
        writer.writerow(['district','junctions','eligible_traffic_sites','walk_links','directed_speed_segments','bus_traces',
                         'matched_3d_rides','playable_line_platforms','pavement_inscriptions','road_signs'])
        for obj in districts:writer.writerow([obj['n'],*obj['v']])
    visits=read('Districts')['visits']
    sampled=samples(report,visits)
    ids={v['site'] for v in visits}
    preferred={v['site']:profiles[v['preferred']][0] for v in visits}
    for item in rows:
        item['t']=int(item['id'] in ids)
        if item['t']:item['r'].sort(key=lambda r:r[0]!=preferred[item['id']])
    def export_tour(sampled,frames,filename,prefix,slot):
        with (dest/filename).open('w',encoding='utf-8-sig',newline='') as f:
            writer=csv.writer(f)
            writer.writerow(['district','junction','site','walk_links','speed_profiles']+(
                ['capture_kst','recorded_speed_link','recent_packet','vehicle_axes_at_capture','walk_links_at_capture','address_at_capture'] if sampled else []))
            for i,item in enumerate(visits):
                snap=sampled[i] if sampled else []
                if snap:
                    snap=snap.copy()
                    snap[1]=profiles[snap[1]][0] if snap[1]>=0 else ''
                writer.writerow([item['district'],item['name'],item['site'],item['walks'],len(item['profiles']),*snap])
                districts[i]['site']=item['site']
                districts[i][slot]=snap
                if sampled:
                    file=f'District_{i+1:02d}.png'
                    shutil.copyfile(frames/file,dest/(prefix+file[8:]))
    export_tour(sampled,captures,'Tour.csv','District','sample')
    if again and revisits:
        second=samples(again,visits)
        assert sampled and all(a[0]<b[0] for a,b in zip(sampled,second))
        export_tour(second,revisits,'Tour2.csv','Revisit','second')
    gallery=[
       (15,'Sajik-ro','Gwanghwamun · 광화문','The morning speed comes from the recorded hour on this approach. Local logic runs the lights.'),
       (12,'Ihwa','Jongno · 이화사거리','Four registered crosswalks meet here. A session can receive separate walk and vehicle signals.'),
       (13,'Traffic','Road records · 사직로','Change a road or hour in the junction browser, then drive into the scene.'),
       (5,'Bus 273','Hongik Univ. Station · 홍대입구역','The selected stop has ARS code 14015. The next 544 metres follow the verified BIS corridor.'),
       (6,'Boarding','Mapo · 마포구','Board at the open door. Riders, vehicles and their exact timing are simulated.'),
       (7,'Transfer','Gwanghwamun to Yeouido · 여의도','Station times come from local service tables. Changing lines includes an estimated walk.'),
       (4,'City areas','Central Seoul · 광화문광장','The outline marks a named city data area. The walkable entry is selected from the game streets.'),
       (10,'Bus island','Yeongdeungpo · 영등포역','The starting lane leaves room for a median bus island. The shelter layout uses an estimated footprint.'),
       (8,'Rain','Gwanghwamun · 광화문','A change of weather and hour changes the driving scene on the same road.'),
       (9,'Evening','Gangnam Station · 강남역','A second rush hour on a broad junction with matched through lanes.'),
       (11,'Night','Hongdae · 홍대입구역','Night lighting and pedestrian movement are simulated.'),
    ]
    if (captures/'Crossing_19.png').is_file():
        gallery.insert(6,(19,'Offshore','Jamsil · 잠실','This is the player’s launch in the game channel. Use V on the ferry map to try it near a selected pier.'))
    if (captures/'Crossing_17.png').is_file():
        gallery.insert(6,(17,'Hangang Bus','Magok to Jamsil · 한강버스','Eight registered piers and the winter timetable from December 2026 through February 2027. The course follows the simulated channel.'))
    if (captures/'Crossing_16.png').is_file():
        gallery.insert(6,(16,'Train reports','Seoul Metro · 지하철','The green marks identify stations from the optional sample. The timetable uses its own replay date.'))
    for i,*_ in gallery:
        shutil.copyfile(captures/('Crossing_%02d.png'%i),dest/('%02d.png'%i))
    shutil.copyfile(field/'TransportBase.png',dest/'map.png')
    has_reports=all((dest/f).is_file() for f in ('Driving.csv','Approaches.csv','Stops.csv','Travel.csv'))
    data=dict(sites=rows,towns=districts,shots=gallery,hasReports=has_reports)
    render(dest,data)
    field_bus_guide.build(dest)
    field_transport.build(dest)
    print(len(rows),'sites',len(districts),'districts',len(gallery),'renders')
if __name__=='__main__':
    if len(sys.argv) not in (3,4,6):
        raise SystemExit("Usage: field_guide.py OUTPUT CAPTURES [LOG [MORE_CAPTURES MORE_LOG]]")
    build(*map(Path,sys.argv[1:]))
