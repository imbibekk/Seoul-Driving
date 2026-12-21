"""Optional Mac game companion. Only sanitized observations cross into the game.
No environment file is sourced, bundled, uploaded or passed to the game. Python 3.9+.
"""
from __future__ import annotations
from datetime import datetime, timedelta, timezone
from pathlib import Path
import xml.etree.ElementTree as ET
import argparse, concurrent.futures, fcntl, json, math, os, re, secrets
import shutil, struct, subprocess, sys, time, urllib.parse

ROOT=Path(__file__).resolve().parents[1]
SAVED=Path.home()/'Library/Containers/com.YourCompany.Seoul/Data/Library/Application Support/Epic/Seoul/Saved'
KST=timezone(timedelta(hours=9))
KEYS=('SEOUL_TDATA_API_KEY','VWORLD_KEY','SEOUL_OPEN_DATA_API_KEY','SEOUL_SUBWAY_KEY')
CROSS='https://t-data.seoul.go.kr/apig/apiman-gateway/tapi/v2xSignalPhaseTimingFusionCurrentInfo/1.0'
VADDRESS='https://api.vworld.kr/req/address'
CITY='https://openapi.seoul.go.kr'
TRAIN='https://swopenapi.seoul.go.kr'
CARDINAL=('nt','ne','et','se','st','sw','wt','nw')
PHASE={'stop-And-Remain':0,'protected-clearance':1,'permissive-clearance':1,'protected-Movement-Allowed':2}
WALK={**PHASE,'permissive-Movement-Allowed':2}
SAMPLE=struct.Struct('<Iiq24i')
ASK=struct.Struct('<Iiffii')
COORD=(111320*math.cos(math.radians(37.574)),-111320.)
BUDGET={'signals':900,'address':450,'crowd':450,'subway':450}

def credentials(env):
    vals={}
    if env and env.is_file():
        for raw in env.read_text(encoding='utf-8-sig').splitlines():
            name,_,val=raw.strip().removeprefix('export ').partition('=')
            if name in KEYS: vals[name]=val.strip().strip('\'"')
    return {k:v for k in KEYS if (v:=os.environ.get(k,vals.get(k,''))) and re.fullmatch('[A-Za-z0-9-]{12,120}',v)}

def get(url,params=None,xml=False):
    if params:url+='?'+urllib.parse.urlencode(params)
    if not any(url.startswith(x+('/' if x in (CITY,TRAIN) else '?')) for x in (CROSS,VADDRESS,CITY,TRAIN)):
        return None
    if any(c in url for c in '"\\\r\n '):return None
    # Use the Mac certificate store, disallow redirects, keep key-bearing URLs off argv/logs.
    try:
        raw=subprocess.run(['/usr/bin/curl','-q','--silent','--fail','--proto','=https','--max-filesize','3000000',
            '--connect-timeout','4','--max-time','7','--config','-','--write-out','%{http_code}'],
            env={'PATH':'/usr/bin:/bin','HOME':str(Path.home())},input=('url = "'+url+'"\n').encode('ascii'),
            stdout=subprocess.PIPE,stderr=subprocess.DEVNULL,timeout=9)
        if not raw.returncode and raw.stdout[-3:]==b'200' and len(raw.stdout)<3000000:
            return decode_city(raw.stdout[:-3]) if xml else json.loads(raw.stdout[:-3])
    except (OSError,ValueError,ET.ParseError,RecursionError,subprocess.TimeoutExpired):pass
    return None

def sample_trains(route):
    # Official five-row preview only. No credentials, coordinates, inbound URLs,
    # pagination, cookies, redirect following or provider error strings.
    if type(route) is not int or not 1<=route<=9:return None
    url='http://swopenapi.seoul.go.kr/api/subway/sample/json/realtimePosition/0/5/'+str(route)+'%ED%98%B8%EC%84%A0'
    try:
        reply=subprocess.run(['/usr/bin/curl','-q','--silent','--fail','--proto','=http','--max-filesize','64000',
            '--connect-timeout','3','--max-time','6','--write-out','%{http_code}',url],
            env={'PATH':'/usr/bin:/bin'},stdout=subprocess.PIPE,stderr=subprocess.DEVNULL,timeout=8)
        if reply.returncode or reply.stdout[-3:]!=b'200' or len(reply.stdout)>64003:return None
        data=json.loads(reply.stdout[:-3])
        if data['errorMessage']['code']!='INFO-000' or not 0<len(data['realtimePositionList'])<=5:return None
        return data
    except (OSError,ValueError,TypeError,KeyError,RecursionError,subprocess.TimeoutExpired):return None

def decode_city(raw):
    # OA-21285 publishes XML, while saved snapshots also exist as JSON.
    if len(raw)>3000000:return None
    text=raw.decode('utf-8-sig').strip()
    if not text.startswith('<'):return json.loads(text)
    if '<!' in text or len(text)>3000000:return None
    root=ET.fromstring(text)
    node=root if root.tag=='CITYDATA' else root.find('.//CITYDATA')
    if node is None:return None
    def fields(v):
        return {a.tag:(a.text or '').strip() for a in v if len(a)==0}
    city=fields(node)
    city['LIVE_PPLTN_STTS']=[fields(v) for v in node.iter('LIVE_PPLTN_STTS') if v.find('PPLTN_TIME') is not None]
    avg=next((v for v in node.iter('ROAD_TRAFFIC_TIME') if v.text is not None),None)
    speed=[]
    for r in node.iter():
        if r.find('LINK_ID') is not None and r.find('SPD') is not None:speed.append(fields(r))
    if avg is not None:city['ROAD_TRAFFIC_STTS']={'AVG_ROAD_DATA':{'ROAD_TRAFFIC_TIME':avg.text},'ROAD_TRAFFIC_STTS':speed}
    return {'CITYDATA':city}

def road_observation(data,poi,now):
    if not isinstance(data,dict):return None
    try:
        item=data['CITYDATA']
        if item['AREA_CD']!='POI%03d'%poi:return None
        road=item['ROAD_TRAFFIC_STTS']
        stamp=parse_kst(road['AVG_ROAD_DATA']['ROAD_TRAFFIC_TIME'])
        if not 0<=now-stamp<600:return None
        values={}
        for r in road['ROAD_TRAFFIC_STTS']:
            key=str(r.get('LINK_ID',''))
            if not re.fullmatch('[0-9]{10}',key):continue
            try:speed=float(r.get('SPD',''))
            except (TypeError,ValueError):continue
            if not .1<=speed<=160:continue
            k=int(key)
            tenth=round(speed*10)
            if k in values and values[k]!=tenth:values[k]=None
            else:values[k]=tenth
        pairs=[(k,v) for k,v in values.items() if v is not None]
        if 0<len(pairs)<=4096:
            return struct.pack('<Iiqi',0x53504432,poi,stamp,len(pairs))+b''.join(struct.pack('<qH',*pair) for pair in pairs)
    except (TypeError,ValueError,KeyError,AttributeError,OverflowError):pass
    return None

def signal(rows,site,now):
    if not isinstance(rows,list) or len(rows)!=1 or not isinstance(rows[0],dict):return None
    row=rows[0]
    try:
        if str(row['itstId'])!=str(site):return None
        stamp=int(row['trsmUtcTime'])
        age=now-stamp/1000
        if not -1<=age<=12:return None
        legs=[]
        for head in CARDINAL:
            state=row.get(head+'StsgStatNm')
            rem=row.get(head+'StsgRmdrCs')
            # Through lights only. The pedestrian signals have a separate decoding pass.
            if not state:legs.append(None);continue
            value=PHASE.get(state,-1)
            ticks=int(rem or 0)
            legs.append((value,ticks) if 0<ticks<=2400 and ticks>age*10+2 else (-1,0))
        pairs=[]
        for i in range(4):
            pair=[x for x in (legs[i],legs[i+4]) if x is not None]
            # Do not copy a lone green or contradictory readings to the opposite direction.
            if not pair or len({v for v,_ in pair})!=1 or pair[0][0]<0 or (len(pair)<2 and pair[0][0]!=0):
                pairs.extend((-1,0));continue
            pairs.extend((pair[0][0],min(t for _,t in pair)))
        open_axes={i%4 for i,v in enumerate(legs) if v and v[0] in (1,2)}
        if len(open_axes)>1:
            for i in range(0,8,2):
                if pairs[i]>0:pairs[i:i+2]=[-1,0]
        # A walk signal has a single direction code. Do not pair it with the
        # opposite approach. Never start across an active vehicle movement.
        for i,head in enumerate(CARDINAL):
            phase=WALK.get(row.get(head+'PdsgStatNm'),-1)
            ticks=int(row.get(head+'PdsgRmdrCs') or 0)
            if phase<0 or ticks<=age*10+2 or not 0<ticks<=2400:
                phase,ticks=-1,0
            elif phase==2 and (i+2)%4 in open_axes:
                phase=1  # conflicting permission is a hold, never a walk
            pairs.extend((phase,ticks))
        return SAMPLE.pack(0x50485332,site,stamp,*pairs)
    except (KeyError,TypeError,ValueError,OverflowError,struct.error):return None

def address(response,x,y,glyphs):
    # A road point may return just a parcel. Never turn a parcel into a street number.
    if not isinstance(response,dict):return None
    r=response.get('response',{})
    if not isinstance(r,dict) or r.get('status')!='OK' or not isinstance(r.get('result'),list):return None
    for kind in ('road','parcel'):
        for result in r['result']:
            if not isinstance(result,dict) or result.get('type')!=kind:continue
            name=result.get('text')
            if not isinstance(name,str) or not name.startswith('서울특별시 '):continue
            name=name.removeprefix('서울특별시 ').split('(')[0].strip()
            if not re.fullmatch('[가-힣0-9 .-]{3,35}',name) or any(ch not in glyphs for ch in name):continue
            return struct.pack('<Iffii%dH'%len(name),0x41444431,x,y,int(kind=='road'),len(name),*(glyphs.index(c) for c in name))
    return None

def write_safe(path,raw):
    tmp=path.with_suffix('.part')
    with tmp.open('wb') as f:f.write(raw)
    tmp.replace(path)

def allow(directory,kind):
    # Count attempts in KST. A lock serializes simultaneous game sessions.
    with (directory/'quota.lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX)
        now=time.time();day=datetime.fromtimestamp(now,KST).strftime('%Y-%m-%d')
        path=directory/'quota.json'
        ledger=json.loads(path.read_bytes()) if path.exists() else {}
        if ledger.get('day')!=day:ledger={'day':day}
        value=ledger.get(kind,0)
        if value>=BUDGET[kind] or now-ledger.get(kind+'_at',0)<{'signals':8,'address':15,'crowd':60,'subway':25}[kind]:return False
        ledger[kind]=value+1;ledger[kind+'_at']=now
        write_safe(path,json.dumps(ledger).encode())
        return True

class Companion:
    def __init__(self,folder,keys,imports=None,preview=False,checking=False):
        self.folder=folder;self.keys=keys;self.imports=imports
        field=ROOT/'Reference/Field'
        self.junctions={v[1]:v[6] for v in json.loads((field/'Junctions.json').read_bytes())['sites']}
        self.places={v[0]:v[1] for v in json.loads((field/'Places.json').read_bytes())['zones']}
        self.glyphs=json.loads((ROOT/'Reference/Metro/Shopfronts.json').read_bytes())['glyphs']
        self.secure=set();self.unavailable=set();self.preview=preview
        self.test_sites={x['site'] for x in json.loads((field/'Districts.json').read_bytes())['visits']} if checking else None
        self.requested=set()
        self.last_address=(-1e5,-1e5)
        self.next_at={};self.active={};self.count={}
    def fetch(self,kind,query):
        site,x,y,poi,route=query
        if kind=='signals':
            if site not in self.junctions or math.dist(self.junctions[site],(x,y))>270:return
            data=get(CROSS,dict(itstId=site,type='json',numOfRows=1,pageNo=1,apikey=self.keys[KEYS[0]]))
            return signal(data,site,time.time())
        if kind=='address':
            point='%.7f,%.7f'%(126.977+x/COORD[0],37.574+y/COORD[1])
            data=get(VADDRESS,dict(service='address',request='getAddress',version='2.0',crs='epsg:4326',
                                   point=point,format='json',type='both',key=self.keys[KEYS[1]]))
            return address(data,x,y,self.glyphs)
        return self.city(kind,poi,route)
    def submit(self,pool,kind,query,interval,enabled=True):
        if kind in self.active:return
        if self.test_sites is not None:
            if kind not in ('signals','address') or query[0] not in self.test_sites or (kind,query[0]) in self.requested:return
        now=time.monotonic()
        if not enabled or self.next_at.get(kind,0)>now:return
        imported=bool(self.imports and kind in ('crowd','subway'))
        if not imported and not allow(self.folder.parent,kind):
            self.next_at[kind]=now+4;return
        if self.test_sites is not None:
            self.requested.add((kind,query[0]))
            interval=8.5 if kind=='signals' else 15.2
        self.next_at[kind]=now+interval
        self.active[kind]=(pool.submit(self.fetch,kind,query),query)
    def update(self,pool):
        for kind,(task,q) in list(self.active.items()):
            if not task.done():continue
            del self.active[kind]
            try:packet=task.result()
            except Exception:packet=None # Never log a provider exception containing credentials.
            if packet:
                for layer,raw in (packet.items() if isinstance(packet,dict) else [(kind,packet)]):
                    if raw and layer in ('subway','crowd','speeds','signals','address'):
                        write_safe(self.folder/(layer+'.bin'),raw)
                        self.count[layer]=self.count.get(layer,0)+1
                if kind=='address':self.last_address=q[1:3]
            elif kind in ('crowd','subway') and not self.imports:self.next_at[kind]=max(self.next_at[kind],time.monotonic()+90)
        try:
            raw=(self.folder/'request.bin').read_bytes()
            magic,site,x,y,poi,route=ASK.unpack(raw)
        except (OSError,struct.error):return
        if magic!=0x52515331 or not (-22000<x<22000 and -18000<y<20000):return
        query=(site,x,y,poi,route)
        self.submit(pool,'signals',query,8.5,site in self.junctions and KEYS[0] in self.keys)
        self.submit(pool,'address',query,18.,KEYS[1] in self.keys and math.dist((x,y),self.last_address)>85.)
        self.submit(pool,'crowd',query,15 if self.imports else 180,poi in self.places and (self.imports or KEYS[2] in self.keys))
        self.submit(pool,'subway',query,8 if self.imports else 45,1<=route<=9 and (self.imports or self.preview or KEYS[3] in self.keys))
    def city(self,kind,poi,route):
        city=kind=='crowd'
        suffix='/xml/citydata/1/5/POI%03d'%poi if city else '/json/realtimePosition/0/100/'+urllib.parse.quote(str(route)+'호선')
        server=CITY if city else TRAIN+'/api/subway'
        source=0
        if self.imports:
            f=self.imports/('POI%03d.json'%poi if city else 'line%d.json'%route)
            if city and not f.is_file():f=f.with_suffix('.xml')
            if not f.is_file() or f.stat().st_size>3000000:return None
            data=decode_city(f.read_bytes()) if city else json.loads(f.read_bytes())
            source=1
        else:
            # Never transmit a key to an HTTP server. Verify the service over TLS before
            # using a credential and make at most one transport probe per run.
            token=self.keys.get(KEYS[2 if city else 3])
            if token and kind not in self.secure and kind not in self.unavailable:
                probe=get(server+'/sample'+suffix.replace('/0/100/','/0/5/'),xml=city)
                if isinstance(probe,dict) and ('CITYDATA' if city else 'realtimePositionList') in probe:self.secure.add(kind)
                else:self.unavailable.add(kind)
            if token and kind in self.secure:
                data=get(server+'/'+token+suffix,xml=city)
            elif not city and self.preview:
                data=sample_trains(route);source=2
            else:
                self.next_at[kind]=float('inf')
                return None
        now=time.time()
        if city:
            layers={'crowd':observation(data,poi,True,now),'speeds':road_observation(data,poi,now)}
            return layers if any(layers.values()) else None
        return observation(data,route,False,now,source)

def parse_kst(value):
    return int(datetime.fromisoformat(value).replace(tzinfo=KST).timestamp())

def observation(data,key,city,now,source=0):
    if not isinstance(data,dict):return None
    try:
        if city:
            root=data['CITYDATA']
            item=root['LIVE_PPLTN_STTS'][0]
            code='POI%03d'%key
            if item.get('AREA_CD',root.get('AREA_CD'))!=code or root.get('AREA_CD',code)!=code or item.get('REPLACE_YN','N')!='N':return None
            stamp=parse_kst(item['PPLTN_TIME'])
            level=('여유','보통','약간 붐빔','붐빔').index(item['AREA_CONGEST_LVL'])
            if 0<=now-stamp<1200:return struct.pack('<Iiqi',0x43524431,key,stamp,level)
        else:
            out=[]
            for item in data['realtimePositionList']:
                if int(item['subwayId'])!=1000+key:continue
                stamp=parse_kst(item['recptnDt'])
                if not 0<=now-stamp<90:continue
                state=int(item['trainSttus'])
                if state not in (0,1,2,3):continue
                name=item['statnNm'].split('(')[0].strip().encode('utf-8')
                if 0<len(name)<64:out.append(struct.pack('<qii',stamp,state,len(name))+name)
            if 0<len(out)<=100:return struct.pack('<Iiii',0x54524e32,key,len(out),source)+b''.join(out)
    except (ValueError,TypeError,IndexError,KeyError,AttributeError,OverflowError):pass
    return None

def main():
    args=argparse.ArgumentParser(description='Run Seoul with optional HTTPS observations.')
    args.add_argument('--app',type=Path,default=ROOT.parent/'Seoul.app')
    args.add_argument('--env',type=Path,default=Path(os.environ.get('SEOUL_ENV_FILE',ROOT/'.env')))
    args.add_argument('--imports',type=Path,help='Directory with recent city and train JSON responses')
    args.add_argument('--public-trains',action='store_true',help='Use the public five-record subway sample over HTTP if authenticated HTTPS is unavailable. This sends only the line number.')
    modes=args.add_mutually_exclusive_group()
    modes.add_argument('--review',action='store_true')
    modes.add_argument('--review-districts',action='store_true',help='Take one game capture per district with at most 25 signal checks and 25 address checks')
    args.add_argument('--crossing',type=int,default=151,help='Initial T-Data intersection ID, default Ihwa in Jongno')
    args.add_argument('--link',type=int,help='Optional TOPIS service link on the selected junction')
    args.add_argument('--hour',type=int,default=3056,help='Replay hour in 2025, from 0 through 8759')
    args.add_argument('--map',choices=('metro','bus','ferry','areas','junctions','districts'),help='Open a city map on start')
    opts=args.parse_args()
    path=opts.app/'Contents/MacOS/Seoul'
    if not path.is_file():raise SystemExit('Choose a packaged Seoul.app with --app.')
    os.umask(0o077)
    code=secrets.token_hex(16)
    folder=SAVED/'CityFeed'/code
    folder.mkdir(parents=True,mode=0o700)
    game=None
    try:
        helper=Companion(folder,credentials(opts.env),opts.imports,opts.public_trains,opts.review_districts)
        if opts.crossing not in helper.junctions:args.error('Choose a junction in Reference/Field/Junctions.json')
        if opts.link is not None:
            meta=ROOT/'Reference/Field'
            indices=json.loads((meta/'Roads.json').read_bytes())['approaches'].get(str(opts.crossing),[])
            profiles=json.loads((meta/'Speeds.json').read_bytes())['profiles']
            if opts.link not in {int(profiles[i][0]) for _,i in indices}:
                args.error('Select a recorded speed link for the chosen junction')
        if not 0<=opts.hour<8760:args.error('Choose an hour between 0 and 8759')
        if not helper.keys:print('No local API keys found. Offline data and selected previews remain available.',flush=True)
        if opts.public_trains:print('Public train preview enabled. May send the selected line number over HTTP without a key.',flush=True)
        launch=[str(path.resolve()),'-SeoulLive='+code,'-nosplash','-NoP4','-windowed','-ResX=1440','-ResY=810']
        if opts.review_districts:
            launch+=['-DistrictTourReview','-unattended','-NoSound','-RenderOffscreen','-stdout','-FullStdOutLogOutput','-ExecCmds=t.MaxFPS 15']
        elif not opts.review:
            launch+=['-NoScreenMessages','-Crossing='+str(opts.crossing),'-SeoulHour='+str(opts.hour)]
            if opts.link is not None:launch.append('-SeoulLink='+str(opts.link))
            if opts.map=='districts':launch+=['-JunctionMap','-DistrictTour']
            elif opts.map:launch.append({'metro':'-MetroMap','bus':'-BusMap','ferry':'-RiverBus','areas':'-Areas','junctions':'-JunctionMap'}[opts.map])
        if opts.review:launch+=['-FieldReview','-unattended','-NoSound','-stdout','-FullStdOutLogOutput']
        env={k:v for k,v in os.environ.items() if k not in KEYS and not k.endswith(('_API_KEY','_TOKEN')) and k!='SEOUL_ENV_FILE'}
        # Keep real credentials out of both the child environment and its argv.
        for name in list(env):
            if any(secret in env[name] for secret in helper.keys.values()):del env[name]
        game=subprocess.Popen(launch,env=env)
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            while game.poll() is None:
                helper.update(pool)
                time.sleep(.24)
        print('Seoul session ended. Accepted packets',helper.count)
        return game.returncode
    finally:
        if game is not None and game.poll() is None:game.terminate()
        shutil.rmtree(folder,ignore_errors=True)
if __name__=='__main__':sys.exit(main())

