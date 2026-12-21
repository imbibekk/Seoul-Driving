"""Local session for the Seoul development game. Uses only the Python standard library."""
from __future__ import annotations

import csv
from collections import Counter
import math
import json
import os
from pathlib import Path
import secrets
import subprocess
import tempfile
import threading
import time
import unicodedata

from pilot_events import check_archive

from pilot_records import lane_rows, verify_lanes, verify_samples

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / 'Reference/Pilot'
DEFAULT_EDITOR = Path('/Users/Shared/Epic Games/UE_5.7/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor')
DEFAULT_APP = ROOT.parent / 'Seoul.app'


def normalize(value):
    return ''.join(unicodedata.normalize('NFKC', value).lower().split())


def rows(name):
    with (DATA/name).open(encoding='utf-8-sig', newline='') as f:
        return list(csv.DictReader(f))


# Local metres match the coordinate transform in the game and the
# importers. Distinguish the facility pin from the actual road start.
DEGREES_Y=111320.
DEGREES_X=DEGREES_Y*math.cos(math.radians(37.574))
DISTRICTS=dict(zip(
    '도봉구 동대문구 동작구 은평구 강북구 강동구 강남구 강서구 금천구 구로구 관악구 광진구 종로구 중구 중랑구 마포구 노원구 서초구 서대문구 성북구 성동구 송파구 양천구 영등포구 용산구'.split(),
    'Dobong Dongdaemun Dongjak Eunpyeong Gangbuk Gangdong Gangnam Gangseo Geumcheon Guro Gwanak Gwangjin Jongno Jung Jungnang Mapo Nowon Seocho Seodaemun Seongbuk Seongdong Songpa Yangcheon Yeongdeungpo Yongsan'.split()))


def district_key(value):
    value=normalize(DISTRICTS.get(normalize(value),value)).replace('-','')
    return value[:-2] if value.endswith('gu') else value


class Places:
    def __init__(self):
        self.items = rows('Origins.csv')
        self.index = {r['id']: i for i, r in enumerate(self.items)}
        self.matches = [tuple(normalize(r[k]) for k in ('id', 'name', 'alias', 'line', 'district')) for r in self.items]
        anchor_path=DATA/'PlaceAnchors.json'
        self.anchors=json.loads(anchor_path.read_bytes()) if anchor_path.exists() else {}
        for key,a in self.anchors.items():
            i=self.index[key]
            row=self.items[i]
            if row['name']!=a['name'] or a['access']!=[float(row[k]) for k in 'xy']:
                raise ValueError('Stale landmark data for '+key)
            if a['alias']:self.matches[i]+=(normalize(a['alias']),)
        self.starts = rows('Starts.csv') if (DATA/'Starts.csv').exists() else None
        if self.starts and [r['id'] for r in self.starts] != [r['id'] for r in self.items]:
            raise ValueError('Regenerate the origin and start catalog together.')

    def summary(self, i):
        row = self.items[i]
        out = {k: row[k] for k in ('id', 'type', 'name', 'line', 'alias', 'district')}
        out.update(lat=float(row['lat']), lon=float(row['lon']), outside=bool(int(row['outside'])))
        if self.starts:
            start = self.starts[i]
            out.update(start_gap_m=float(start['gap']), start_osm_way=int(start['way']))
        return out

    def location(self,i):
        item=self.summary(i)
        anchor=self.anchors.get(item['id'])
        if anchor:
            item['feature_anchor']={k:anchor[k] for k in ('feature','lat','lon','alias','comparison','geometry_verified','source','url')}
            item['access_pin']={'lat':item['lat'],'lon':item['lon']}
        if self.starts:
            a=self.starts[i]
            item['road_start']=dict(edge=int(a['edge']),lat=round(37.574-float(a['y'])/DEGREES_Y,7),
                                    lon=round(126.977+float(a['x'])/DEGREES_X,7))
        return item

    def page(self,group='',district='',start=0,limit=16):
        """Page through the actual catalog in stable index order."""
        area=district_key(district)
        hits=[]
        totals=Counter()
        for i,row in enumerate(self.items):
            if district and area!=district_key(row['district']):continue
            totals[row['type']]+=1
            if not group or row['type']==group:hits.append(i)
        end=min(start+limit,len(hits))
        return dict(total=len(hits),start=start,next=end if end<len(hits) else None,
                    group_counts=dict(sorted(totals.items())),items=[self.location(i) for i in hits[start:end]])

    def nearest(self,lat,lon,group='',limit=6,radius_m=1500.):
        """Rank by proximity to either the landmark or its catalog access pin."""
        x,y=(lon-126.977)*DEGREES_X,(37.574-lat)*DEGREES_Y
        def metres(row):
            return math.hypot(float(row['x'])-x,float(row['y'])-y)
        ranked=[]
        for i,row in enumerate(self.items):
            if group and row['type']!=group:continue
            distance=min(metres(row),metres(self.anchors.get(row["id"],row)))
            if distance<=radius_m:ranked.append((distance,i))
        items=[]
        for distance,i in sorted(ranked)[:limit]:
            item=self.location(i)
            item['distance_to_pin_m']=round(metres(self.items[i]),2)
            if 'feature_anchor' in item:item['distance_to_feature_m']=round(metres(self.anchors[item['id']]),2)
            if self.starts:item['distance_to_road_start_m']=round(metres(self.starts[i]),2)
            items.append(item)
        return dict(total=len(ranked),radius_m=radius_m,items=items,
                    basis='Game metres to the closer of feature and access pin. A vehicle departs on the matched road.')

    def search(self, query, group='', limit=12):
        raw = query = normalize(query)
        if query.endswith('역') and len(query) > 2:
            query = query[:-1]
        ranked = []
        for i, keys in enumerate(self.matches):
            if group and self.items[i]['type'] != group:
                continue
            quality = min((0 if query == v else 1 if v.startswith(query) else 2 for v in keys if query in v), default=3)
            if quality < 3:
                ranked.append((-1 if raw in keys else quality, i))
        ranked.sort()
        return [self.location(i) for _, i in ranked[:limit]]

    def resolve(self, value):
        if value in self.index:
            return self.index[value]
        aliases = {'yonsei': 1, '연세대': 1, '연세대학교': 1, '연세대학교정문': 1, 'yonseimaingate': 1,
                   'palace': 0, '광화문': 0, 'gwanghwamun': 0}
        q = normalize(value)
        if q in aliases:
            return aliases[q]
        results = self.search(q, limit=2)
        if len(results) == 1:
            return self.index[results[0]['id']]
        raise ValueError('Choose a unique id returned by search_location. Multiple lines may serve a station.')


def evidence_version():
    """Detect replacement of the local report or any cached reference file."""
    def version(p):
        st=p.stat()
        return (str(p),st.st_dev,st.st_ino,st.st_size,st.st_mtime_ns,st.st_ctime_ns)
    metro=ROOT/'Content'/'Metro'
    # Hash verification is done when reading each evidence set. Versions
    # prevent one server from mixing two revisions during a rebuild.
    return tuple(sorted(version(p) for folder in (DATA,metro,DATA.parent/'Footways') for p in folder.iterdir()
                        if p.is_file() and not p.name.startswith('.') and
                        p.suffix.lower() in ('.json','.csv','.bin','.z','.html')))


class RouteArchive:
    """Lazy, offline lookup. Cache the network compactly even on a small Mac."""
    def __init__(self, places):
        self.places = places
        self.roads = None
        self.results = {}
        self.version = evidence_version()
        self.verified = False
        self.events = None
        self.coverage_rows = None

    def ensure_current(self):
        if evidence_version()!=self.version:
            self.coverage_rows=None
            raise ValueError('Road evidence changed during this session. Reopen the tools to load this build.')

    def verify(self):
        self.ensure_current()
        if self.verified:
            return
        import hashlib
        def meta(filename):
            return json.loads((DATA/filename).read_bytes())

        def matches(filename, digest):
            if hashlib.sha256((DATA/filename).read_bytes()).hexdigest()!=digest:
                raise ValueError(f'Stale route data in {filename}. Regenerate the archive.')

        offsets = meta('Offsets.json')
        matches('Origins.csv',offsets['catalog_sha256'])
        matches('Starts.csv',offsets['starts_sha256'])
        matches('Offsets.csv',offsets['csv_sha256'])
        report = meta('Report.json') if (DATA/'Report.json').exists() else None
        comparison = meta('Comparison.json')
        matches('Evidence.csv',comparison['sha256'])
        if (DATA/'LaneSplits.json').is_file():
            registration=meta('LaneSplits.json')
            if registration['graph']!=meta('Rules.json')['graph_sha256']:
                raise ValueError('Asymmetric lane profiles use a different graph')
            from pilot_split_records import verify as check_splits
            check_splits(DATA,report['inputs'] if report else None)
        from pilot_crossbar_records import verify as check_walk_bars
        check_walk_bars(DATA,report['inputs'] if report else None)
        if comparison.get('bar_sha256'):
            matches('StopLines.csv',comparison['bar_sha256'])
        if comparison.get('lane_ends_sha256'):
            matches('LaneEnds.json',comparison['lane_ends_sha256'])
        if report:
            for name in ('Origins.csv','Starts.csv'):
                matches(name,report['inputs']['Reference/Pilot/'+name])
            if report['summary']['sources']!=comparison:
                raise ValueError('Road comparison differs from the tested export')
            for name in ('Drives.csv','Traffic.csv'):
                matches(name,report['sha256'][name])
        elif any((DATA/f).exists() for f in ('Drives.csv','Traffic.csv')):
            raise ValueError('The test report is missing')
        if report:
            self.events = check_archive(DATA,report)
        self.lanes = verify_lanes(DATA,comparison,report['inputs'] if report else None)
        if report or any((DATA/x).exists() for x in ('Positions.json','Levels.json','Positions.csv','Levels.csv')):
            verify_samples(DATA,DATA,report,comparison)
        self.ensure_current()
        self.verified = True

    def evidence(self, edge):
        if self.roads is None:
            # Verify the map export before using its successor links. Use a CSV
            # reader so multilingual names, commas and line breaks round-trip.
            self.verify()
            records = {}
            for road, lane in lane_rows(DATA,self.lanes):
                del lane['edge'],lane['osm_way'],lane['modeled_lanes']
                if not records:
                    self.labels = list(road)+list(lane)
                compact = json.dumps([*road.values(),*lane.values()], ensure_ascii=False,separators=(',',':')).encode()
                records[int(road['edge'])] = (int(road['next']),compact)
            self.roads = records
        hit = self.roads.get(edge)
        return dict(zip(self.labels, json.loads(hit[1]))) if hit else None

    def section(self, index, start=0, limit=8):
        pin = self.places.summary(index)
        route = self.places.starts[index]
        count = int(route['links'])
        if not 0 <= start < count:
            raise ValueError(f'Choose a zero-based offset below {count}.')
        edge = int(route['edge'])
        self.evidence(edge)
        for _ in range(start):
            edge = self.roads[edge][0]
        result = []
        for _ in range(min(limit, count-start)):
            row = self.evidence(edge)
            if not row:
                raise ValueError('Route export incomplete')
            result.append({k: v for k, v in row.items() if v != ''})
            edge = int(row['next'])
        end = start+len(result)
        if (edge == -1) != (end == count):
            raise ValueError('Route export does not match this start')
        return dict(origin=pin, destination='start-yonsei', total_edges=count, from_edge=start,
                    next_offset=end if end < count else None, segments=result,
                    note='Directed road plan. Metres east and south of 126.977 E, 37.574 N. '
                    'ITS is a nearby link. Plan polygons denote planned corridors. Lane evidence compares the total in the game with OSM and the matching directions in ITS.')

    def incidents(self, index=None, start=0, limit=12, edge=None):
        self.verify()
        if self.events is None:
            raise ValueError('Build the traffic archive before looking up events')
        subset = [v for v in self.events if (index is None or v['index']==str(index))
                  and (edge is None or v['edge']==str(edge))]
        chunk = []
        for row in subset[start:start+limit]:
            entry = {k:v for k,v in row.items() if v!=''}
            if row['east_m'] and row['south_m']:
                import math
                entry.update(lat=round(37.574-float(row['south_m'])/111320.,7),
                             lon=round(126.977+float(row['east_m'])/(111320*math.cos(math.radians(37.574))),7))
            road = self.evidence(int(row['edge'])) if row['edge'] else None
            if road:
                entry.update(osm_way=road['osm_way'],road=road['road'],its_link=road['its_link'])
            chunk.append(entry)
        end = start+len(chunk)
        return dict(total=len(subset),events=chunk,next_offset=end if end<len(subset) else None,
                    note='Each guard is one intervention tick. A stop marks a trip ending early. '
                    'Red entries use signal and route distance. Latitude and longitude are game coordinates. '
                    'Trial numbers refer to data rows in Traffic.csv starting at one.')

    def find(self, index):
        self.verify()
        pin = self.places.summary(index)
        if index not in self.results:
            pin['start'] = self.places.starts[index]
            for name, key in (('Drives','test'),('Offsets','access_review'),('Positions','measured'),('Levels','heights'),
                              ('Traffic','moving_attempts')):
                source = DATA/(name+'.csv')
                if not source.exists():
                    continue
                with source.open(encoding='utf-8-sig', newline='') as f:
                    for row in csv.DictReader(f):
                        if row['id'] != pin['id']:
                            continue
                        if row['index'] != str(index):
                            raise ValueError('Mismatched archive indexes')
                        if key == 'moving_attempts':
                            pin.setdefault(key, []).append(row)
                        else:
                            pin[key] = row
                            break
            if self.events is not None:
                pin['event_count'] = sum(v['index']==str(index) for v in self.events)
            self.results[index] = pin
        return self.results[index]



def safe_environment():
    # The game needs no map credentials. Do not pass along the agent's environment.
    return {k: v for k, v in os.environ.items() if k in {
        'USER', 'LOGNAME', 'PATH', 'HOME', 'TMPDIR', 'LANG', 'LC_ALL', 'SHELL', '__CF_USER_TEXT_ENCODING',
        'XPC_FLAGS', 'XPC_SERVICE_NAME', 'TERM', 'TZ', 'DEVELOPER_DIR'
    }}


def game_args(app, editor=False, render='window', test=False, *, fleet=False):
    if editor:
        args = [str(DEFAULT_EDITOR), str(ROOT/'Seoul.uproject'), '/Game/Seoul/City', '-game']
    else:
        args = [str(app/'Contents/MacOS/Seoul'), '/Game/Seoul/City']
    if not Path(args[0]).is_file():
        raise FileNotFoundError('Missing the Seoul development game or UE editor. Use --app or --editor.')
    args += ['-FieldData', '-SeoulHour=3056', '-NoP4', '-NoScreenMessages', '-nosplash',
             '-FullStdOutLogOutput', '-stdout', '-NoLoadingScreen', '-NoAnalytics', '-NoLiveCoding']
    if render == 'null':
        if not editor and not (test and fleet):
            raise ValueError('Packaged null rendering requires a batch traffic test.')
        # Multi-process audits never consume Insights traces. On Mac, UE 5.7
        # TraceLog's background writer can log before the LLM allocator starts.
        args += ['-nullrhi', '-notracethreading', '-traceautostart=false', '-notraceserver']
    else:
        args += ['-windowed', '-ResX=1280', '-ResY=720']
        if render == 'offscreen':
            args += ['-RenderOffscreen']
    if test or render != 'window':
        args += ['-unattended', '-NoSound', '-NoPause', '-NoCrashDialog']
    return args


def atomic(path, data):
    tmp = path.with_suffix('.' + secrets.token_hex(8) + '.tmp')
    fd = os.open(tmp, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600)
    with os.fdopen(fd, 'wb') as stream:
        stream.write(data)
    os.replace(tmp, path)


class Game:
    def __init__(self, app=DEFAULT_APP, editor=False, render='window', test=False):
        self.app = Path(app).resolve()
        self.editor, self.render, self.test = editor, render, test
        self.directory = None
        self.process = None
        self.thread = None
        self.lock = threading.Lock()
        self.done = threading.Event()
        self.output = None
        self.recover = False
        self.last_origin = None
        self.last_goal = 1

    def active(self):
        return self.process is not None and self.process.poll() is None

    def start(self, origin):
        if self.active():
            raise RuntimeError('An agent game is already open. Use its controls or close that session first.')
        self.detach()
        self.directory = None
        self.recover = False
        self.done = threading.Event()
        key = secrets.token_hex(16)
        self.output = Path(tempfile.mkdtemp(prefix='SeoulPilot-'))
        log = self.output / 'game.log'
        args = game_args(self.app, self.editor, self.render, self.test)
        args += [f'-PilotSession={key}', f'-PilotOrigin={origin}']
        with log.open('xb') as stream:
            self.process = subprocess.Popen(args, cwd=ROOT, env=safe_environment(), stdin=subprocess.DEVNULL,
                                            stdout=stream, stderr=subprocess.STDOUT, start_new_session=True)
        with log.open(encoding='utf-8', errors='replace') as reader:
            deadline = time.monotonic()+125
            while time.monotonic() < deadline:
                line = reader.readline()
                if not line:
                    if not self.active():
                        break
                    time.sleep(.07)
                    continue
                if 'PILOT_START_FAILED' in line:
                    break
                if 'PILOT_READY ' in line:
                    d = Path(line.split('PILOT_READY ', 1)[1].strip()).resolve(strict=True)
                    if d.name != key or d.parent.name != 'Pilot' or not d.is_dir() or d.stat().st_uid != os.getuid():
                        break
                    d.chmod(0o700)
                    self.directory = d
                    self.last_origin = origin
                    self.last_goal = 1
                    self._connect()
                    return self.command('state', timeout=18.)
        self._end_child()
        raise RuntimeError(f'Game could not initialize this start. See the local log at {log}.')

    def _end_child(self):
        if not self.active():
            return
        self.process.terminate()
        try:
            self.process.wait(timeout=8.)
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.process.wait(timeout=5.)

    def _connect(self):
        self.detach()
        self.done = threading.Event()
        self.heartbeat()
        self.thread = threading.Thread(target=self._watch, name='SeoulPilotLease', daemon=True)
        self.thread.start()

    def _timeout(self, request):
        self.detach()
        self.recover = True
        request.unlink(missing_ok=True)

    def heartbeat(self):
        atomic(self.directory/'lease', secrets.token_hex(16).encode('ascii'))

    def _watch(self):
        while not self.done.wait(.45) and self.active():
            try:
                self.heartbeat()
            except OSError:
                break

    def detach(self):
        self.done.set()
        if self.thread:
            self.thread.join(1.)
            self.thread = None

    def command(self, op, timeout=12., **fields):
        # After a timeout, verify the game has held the brake before renewing its lease.
        if self.recover and op not in ('stop', 'quit'):
            self.command('stop')
        with self.lock:
            if not self.active() or self.directory is None:
                raise RuntimeError('Use launch_game first.')
            tag = secrets.token_hex(16)
            request = self.directory/'request.json'
            response = self.directory/(tag+'.json')
            if request.exists():
                raise RuntimeError('A previous request is still pending.')
            data = json.dumps(dict(id=tag, op=op, **fields), allow_nan=False, separators=(',', ':')).encode()
            if len(data) > 2048:
                raise ValueError('Oversized command')
            atomic(request, data)
            deadline = time.monotonic()+timeout
            while time.monotonic() < deadline:
                if response.is_file():
                    result = json.loads(response.read_bytes())
                    response.unlink()
                    if result.get('id') != tag:
                        raise RuntimeError('Unexpected game response')
                    del result['id']
                    if not result.pop('ok', False):
                        raise ValueError(result.get('error', 'Command refused'))
                    if self.recover and op == 'stop':
                        self._connect()
                        self.recover = False
                    if op in ('plan', 'drive'):
                        self.last_goal = fields['destination']
                    return result
                if not self.active():
                    raise RuntimeError('The game has closed.')
                time.sleep(.022)
            self._timeout(request)
            raise TimeoutError(f'No reply to {op}. Driver lease released.')

    def screenshot(self):
        # Only a game-initiated PNG in this private session can become an image result.
        with self.lock:
            if not self.active() or self.directory is None:
                raise RuntimeError('Use launch_game first.')
            tag = secrets.token_hex(16)
            target = self.directory/(tag+'.png')
            reply = target.with_suffix('.json')
            request = self.directory/'request.json'
            if request.exists():
                raise RuntimeError('A previous request is still pending.')
            atomic(request, json.dumps({'op': 'camera', 'id': tag}).encode())
            ok = False
            deadline = time.monotonic()+18
            while time.monotonic() < deadline and self.active():
                if not ok and reply.is_file():
                    answer = json.loads(reply.read_bytes())
                    reply.unlink()
                    if not answer.get('ok') or answer.get('id') != tag:
                        raise RuntimeError('Enable rendering for a camera view.')
                    ok = True
                if ok and target.is_file() and not target.is_symlink() and target.stat().st_size < 24*1024*1024:
                    data = target.read_bytes()
                    if data.startswith(b'\x89PNG\r\n\x1a\n') and data.endswith(b'IEND\xaeB\x60\x82'):
                        return target
                time.sleep(.05)
            self._timeout(request)
            raise TimeoutError('Game screenshot timed out.')

    def close(self):
        try:
            if self.active():
                try:
                    self.command('quit')
                    self.process.wait(timeout=35.)
                except (subprocess.TimeoutExpired, TimeoutError, RuntimeError):
                    self._end_child()
        finally:
            self.detach()
        return {'closed': True}

    def wait(self, seconds, record=None):
        deadline = time.monotonic()+seconds
        while True:
            state = self.command('state')
            if record:
                record(state)
            if state['control'] not in ('route', 'pulse') or time.monotonic() >= deadline:
                return state
            time.sleep(.38)
