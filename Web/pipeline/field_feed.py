"""Server-only, one validated Seoul observation. Never proxy arbitrary URLs or log responses."""
import sys,os,subprocess,json,time,math,urllib.parse,gzip,struct,tempfile,http.cookiejar,urllib.request
from pathlib import Path
from datetime import datetime
web=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(web.parent/'Seoul/Tools'))
import seoul_live as api

def package(name):
    return json.loads(gzip.decompress((web/'public/data/municipal'/(name+'.bin')).read_bytes()))
def fresh(rows,rid,now):
    # Do not retain operator names, plates or vehicle IDs.
    seen=set()
    result=[]
    for r in rows[:512]:
        try:
            stamp=datetime.strptime(str(r['dataTm']),'%Y%m%d%H%M%S').replace(tzinfo=api.KST).timestamp()
            lon,lat=float(r['gpsX']),float(r['gpsY'])
            if not (0<=now-stamp<90 and 126.72<=lon<=127.23 and 37.38<=lat<=37.78):continue
            x,z=round((lon-126.977)*api.COORD[0],1),round((lat-37.574)*api.COORD[1],1)
            if (x,z) in seen:continue
            seen.add((x,z))
            result.append([x,z,int(stamp)*1000,str(r.get('stopFlag'))=='1'])
        except (KeyError,ValueError,TypeError):continue
    return dict(id=rid,positions=result) if result else None

def public(*args):
    r=subprocess.run(['/usr/bin/curl','-q','-fsS','--proto','=https','--connect-timeout','3','--max-time','7',
          '--max-filesize','3000000',*args],capture_output=True,timeout=8,env={'PATH':'/usr/bin:/bin'})
    if r.returncode or len(r.stdout)>3000000:raise ValueError()
    return r.stdout

def dashboard(name):
    # Public city traffic map, with the session cookie created by its landing page.
    host='https://data.seoul.go.kr/SeoulRtd/'
    with tempfile.TemporaryDirectory() as tmp:
        jar=tmp+'/seoul'
        public('-c',jar,host)
        data=json.loads(public('-b',jar,'-H','Accept: application/json','-e',host,host+'api/road?'+urllib.parse.urlencode({'hotspotNm':name})))
    rows=[r for r in data['row'] if r.get('HOTSPOTNM')==name]
    stamp=max(r['ROAD_TRAFFIC_TIME'] for r in rows)
    return (stamp,[r for r in rows if r['ROAD_TRAFFIC_TIME']==stamp])

def fetch(kind,key):
    if kind=='bus':
        if not any(r[0]==key for r in package('buses')['lines']):return
        d=json.loads(public('-e','https://topis.seoul.go.kr/map/openBusMap.do','--data',
            'url=%2FgetBusPosByRtidDetourAt&routId='+str(key),'https://topis.seoul.go.kr/map/busMap/getBusPosition.do'))
        return fresh(d['rows'],key,time.time())
    keys=api.credentials(Path(os.environ['SEOUL_FIELD_ENV']) if os.environ.get('SEOUL_FIELD_ENV') else None)
    meta=package('traffic')
    quota=Path(os.environ.get('SEOUL_QUOTA_DIR',web/'node_modules/.cache/municipal'))
    quota.mkdir(parents=True,exist_ok=True,mode=0o700)
    if kind=='signal' and api.KEYS[0] in keys:
        site=next(r for r in meta['sites'] if r[0]==key)
        if not api.allow(quota,'signals'):return
        a=api.get(api.CROSS,dict(itstId=key,type='json',numOfRows=1,pageNo=1,apikey=keys[api.KEYS[0]]))
        data=api.signal(a,key,time.time())
        if not data:return
        _,_,stamp,*pairs=api.SAMPLE.unpack(data)
        states=[[axis,pairs[axis*2],stamp+100*pairs[axis*2+1]] for axis in site[5:] if axis>=0 and pairs[axis*2]>=0]
        if states:return dict(id=key,stamp=stamp,states=states)
    if kind=='road':
        name=next(r[1] for r in meta['zones'] if r[0]==key)
        # Some Seoul deployments only advertise HTTP. A key is sent solely
        # when the official host answers the keyless sample over verified TLS.
        suffix='/xml/citydata/1/5/POI%03d'%key
        source='Seoul Open Data'
        packet=None
        if api.KEYS[2] in keys and api.allow(quota,'crowd'):
            probe=api.get(api.CITY+'/sample'+suffix,xml=True)
            if isinstance(probe,dict) and 'CITYDATA' in probe:
                data=api.get(api.CITY+'/'+keys[api.KEYS[2]]+suffix,xml=True)
                packet=api.road_observation(data,key,time.time())
        if not packet:
            stamp,rows=dashboard(name)
            data={'CITYDATA':{'AREA_CD':'POI%03d'%key,'ROAD_TRAFFIC_STTS':{'AVG_ROAD_DATA':{'ROAD_TRAFFIC_TIME':stamp},'ROAD_TRAFFIC_STTS':rows}}}
            packet=api.road_observation(data,key,time.time())
            source='Seoul real-time city map'
        if packet:
            _,_,stamp,n=struct.unpack_from('<Iiqi',packet)
            valid=set(meta['ids'])
            speeds=[[i,v/10] for i,v in struct.iter_unpack('<qH',packet[20:]) if i in valid]
            if speeds:return dict(id=key,stamp=stamp*1000,rows=speeds,source=source)
if __name__=='__main__':
    try:result=fetch(sys.argv[1],int(sys.argv[2]))
    except Exception:result=None
    print(json.dumps(result,allow_nan=False,separators=(',',':')))
