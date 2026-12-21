"""Protocol, key isolation, and live control acceptance. Add --editor or --app to use Unreal."""
import argparse
import base64
import json
from pathlib import Path
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'Tools'))
from pilot_client import Places, Game, safe_environment, DEFAULT_APP
from seoul_agent import TOOLS, rpc, validate, Service


def reject_invalid_measurements():
    from pilot_traffic import assessment, CHECKS
    from pilot_client import RouteArchive
    # Positive exposure counts do not mean the driver struck a barrier,
    # overran a light or touched a road user. Every counter is still required.
    record=dict.fromkeys(CHECKS,'0')
    record.update(result='arrived',bars='122',grade_samples='17',bus_seen='6',max_wait='45.25')
    assert assessment(record)=='clean'
    assert assessment(dict(record,red='1',static_guard='2'))=='red+static_guard'
    for name, bad in [('vehicle_guard',''),('walker_guard',-1),('red','0.1'),('red','³'),
                      ('speed','NaN'),('max_wait',float('inf')),('bars',None),('bus_seen','-1')]:
        try:
            assessment(dict(record,**{name:bad}))
        except ValueError as exc:
            assert name in str(exc)
        else:
            raise AssertionError(f'{name} accepted {bad!r}')
    archive=RouteArchive(None)
    archive.verified=True
    archive.version=()
    try:
        archive.verify()
    except ValueError as exc:
        assert 'evidence changed' in str(exc)
    else:
        raise AssertionError('Stale report accepted after the first verification')


def unit(roads=False):
    reject_invalid_measurements()
    service = Service(Game())
    assert len(service.places.items) == len(service.places.index)
    assert service.places.resolve('광화문') == 0 and service.places.resolve('Yonsei') == 1
    assert service.places.search('광화문', 'rail')[0]['id'] == 'rail-2534'
    assert len({r['district'] for r in service.places.items if r['type'] == 'dong'}) == 25
    letters=service.call('list_origins',dict(group='rail',district='종로구',limit=3))
    assert letters==service.call('list_origins',dict(group='rail',district='Jongno-gu',limit=3))
    assert letters['total']>3 and letters['next']==3
    after=service.call('list_origins',dict(group='rail',district='종로구',limit=3,start=letters['next']))
    assert not {r['id'] for r in letters['items']}&{r['id'] for r in after['items']}
    assert service.call('list_origins',dict(group='rail'))['total']==401
    assert service.call('search_location',dict(query='서울역',group='rail'))[0]['name']=='서울역'
    near=service.call('nearest_location',dict(lat=37.5746378,lon=126.9771938,radius_m=2.))
    palace=near['items'][0]
    assert palace['id']=='start-palace' and palace['road_start']['edge']==285566
    assert palace['distance_to_pin_m']<.02 and abs(palace['distance_to_road_start_m']-1.94)<.02
    assert service.call('nearest_location',dict(lat=0,lon=0))['items']==[]
    for edge,kind in ((154090,'crossing'),(371931,'lane end'),(1156,'cross street'),(191683,'paint')):
        evidence=service.call('inspect_signal_approach',dict(edge=edge))
        assert evidence['method']==kind and edge not in evidence['other_approaches']
        if edge==371931:assert evidence['lane_site']==2684 and 372083 in evidence['other_approaches']
        if edge==154090:assert evidence['crossing_estimate']['register']=='06-0000026053'
    clock=service.call('inspect_signal_approach',dict(edge=389765))['pedestrian_clock']
    assert (clock['register'],clock['group'],clock['phase'])==('06-0000011197',1078,1)
    crossing=service.call('inspect_signal_approach',dict(edge=242311))
    assert crossing['crossing_estimate']['register']=='06-0000004026'
    assert abs(crossing['setback_m']-15.656)<.001 and 'pedestrian_clock' not in crossing
    gom=service.call('inspect_signal_approach',dict(edge=26548))['pedestrian_clock']
    assert gom['approximate'] and gom['register']=='06-0000039693' and gom['group']==766
    pin = service.call('audit_road_connectivity', dict(origin='rail-2534'))
    if roads:
        # The Roads edition publishes targeted journeys in the adjoining
        # map folder. It must never present a legacy archive as current.
        from pilot_client import DATA
        assert 'event_count' not in pin and not (DATA/'Report.json').exists()
        assert len(json.loads((DATA/'StreetFits.json').read_bytes())['review'])==127
        assert service.call('inspect_kakao_route',dict(origin=pin['id']))['provider']=='Kakao Map'
        try:
            service.call('inspect_traffic_events',dict(origin=pin['id']))
        except ValueError as e:
            assert 'archive' in str(e)
        else:
            raise AssertionError('Roads release exposed an absent historic archive')
    else:
        assert 'event_count' in pin, 'Install the matching drive report to test the complete service'
    if 'event_count' in pin:
        incidents = service.call('inspect_traffic_events',dict(origin=pin['id'],limit=1))
        assert incidents['total']==pin['event_count'] and len(incidents['events'])==min(pin['event_count'],1)
    assert pin['type']=='rail' and pin['start']['id']==pin['id'] and not service.game.active()
    roofs=service.call('inspect_roof_crossings',dict(way=1464128196))
    assert [r['strip'] for r in roofs['sites']]==[64,65]
    tunnels=service.call('inspect_shared_tunnels',dict(limit=1))
    assert tunnels['total']==8 and len(tunnels['records'])==1
    assert not service.call('inspect_shared_tunnels',dict(edge=0))['records']
    shelters=service.call('inspect_covered_roads',dict(limit=2))
    assert shelters['total']>=200 and len(shelters['records'])==2
    ramps=service.call('inspect_ramp_joins',{})
    assert ramps['count']==11 and len(ramps['withheld'])==13
    leg=service.call('inspect_ramp_joins',dict(way=910060853))['joins'][0]
    assert leg['anchors']==[24408,343893] and leg['continuation']==686860
    assert service.call('inspect_ramp_joins',dict(edge=leg['edges'][0]))['count']==1
    assert not service.call('inspect_ramp_joins',dict(origin='start-yonsei'))['joins']
    first = service.call('inspect_route', dict(origin=pin['id'], limit=1))
    if 'event_count' in pin:
        # OA-21232 snapshot for this release, Seoul municipal boundary.
        # A refresh requires rechecking the interchange and line counts.
        summary=service.call('inspect_coverage',dict(group='rail'))
        assert summary['counts']['starts']==401
        assert summary['counts']['distinct_names']==310
        assert len(summary['districts'])==25
        assert not summary['counts']['outside_city'] and not summary['counts']['offset_over_150m']
        rail=service.call('inspect_coverage',dict(group='rail',district='Jongno-gu',limit=2))
        assert rail['counts']['starts']==letters['total'] and len(rail['largest_offsets'])==2
        assert rail==service.call('inspect_coverage',dict(group='rail',district='종로구',limit=2))
        assert service.call('inspect_coverage',dict(group='rail',line='2호선'))['counts']['starts']==50
        assert service.call('inspect_coverage',dict(group='start'))['counts']['at_gate']==1
        movements = service.call('inspect_movements',dict(origin=pin['id'],limit=1))
        assert movements['matching']==movements['observations'] and movements['observations']>0
        assert movements['items'][0]['sequence']==0
        assert sum(movements['counts'].values())==movements['observations']
        site = movements['items'][0]['site']
        assert service.call('inspect_movements',dict(origin=pin['id'],site=site))['matching']>=1
        assert not service.call('inspect_movements',dict(origin='yonsei'))['items']
        edge=int(pin['start']['edge'])
        service.call('inspect_lane_checks',dict(origin=pin['id'],limit=1))
        signs = service.call('inspect_markings',dict(edge=edge,limit=1))
        assert signs['overhead_total']>=len(signs['overhead'])
        assert signs['adjusted_footprints_total']>=len(signs['adjusted_footprints'])
        assert len(signs['items'])==min(signs['total'],1) and 'registered_vertices' in signs
        paint=service.call('inspect_lane_checks',dict(origin=pin['id'],limit=1))
        assert paint['samples']>=paint['interior']>=paint['total_flags']==paint['left']+paint['right']
        assert paint['id']==pin['id'] and len(paint['items'])==min(1,paint['total_flags'])
        assert not service.call('inspect_lane_checks',dict(origin='yonsei'))['items']
        for fn in ('inspect_building_changes','inspect_overpasses','inspect_bridges'):
            all_items=service.call(fn,dict(limit=1))
            assert all_items['total']>0 and len(all_items['items'])==1
            route=service.call(fn,dict(origin=pin['id'],limit=1))
            assert len(route['items'])==min(route['total'],1)
            assert not service.call(fn,dict(origin='yonsei'))['items']
        for edge,side in ((156108,'upper'), (156074,'lower')):
            span=service.call('inspect_bridges',dict(edge=edge))['items'][0]
            assert (span['upper'],span['lower'])==(156108,156074)
            assert span['model_m']>12 and span['high']>span['low']
            assert span['matched']==[dict(edge=edge,level=side,route_step=None)]
        for edge in (133507,133509):
            spans=service.call('inspect_bridges',dict(edge=edge))['items']
            assert any(r['upper']==132084 and r['matched'][0]['edge']==edge for r in spans)
        crossing=service.call('inspect_bridges',dict(origin='dong-11560540'))
        assert any(r['upper']==156108 and r['matched'][0]['route_step']>=0 for r in crossing['items'])
        # Hyoryeong-ro includes both sides of Gyeongbu on one link.
        # The evidence uses the reverse, westbound arc under both roads.
        grade=service.call('inspect_surface_crossings',dict(edge=511464))
        assert grade['total']==2 and {r['upper'] for r in grade['items']}=={510118,510124}
        assert all(abs(r['model_m']-6.1)<.01 and r['matched'][0]['level']=='lower'
                   and r['matched'][0]['edge']==511464 for r in grade['items'])
        assert not service.call('inspect_surface_crossings',dict(edge=511464,issues_only=True))['items']
        # The unused reverse link under Gyeongin-ro must still be discoverable.
        reverse=service.call('inspect_surface_crossings',dict(edge=8504))['items']
        assert {r['lower'] for r in reverse}=={8503} and {r['upper'] for r in reverse}=={8604,8609}
        assert all(r['lower_reverse']==8504 for r in reverse)
        assert not service.call('inspect_surface_crossings',dict(edge=8504,observed_only=True))['items']
        bridge=service.call('inspect_surface_crossings',dict(edge=181150,observed_only=True))
        row=next(item for item in bridge['items'] if item['upper']==179419)
        assert row['national']['status']=='reviewed'
        assert row['national']['bridges'][0]['name']=='증가로차도육교'
        assert row['observed_below']['passes']>0
        assert row['observed_below']['lowest']['edge']==181150
        assert abs(row['model_m']-6.14)<.01
        review=service.call('inspect_surface_crossings',dict(issues_only=True,limit=1))
        assert review['total']==review['flagged'] and review['next']==1
        assert review['items'][0]['model_m']<review['threshold_m']
        assert review['catalog']>1000
        section=service.call('inspect_markings',dict(edge=318242,limit=1))['lane_split']
        assert section['direction']=='northbound' and section['minimum_lanes']==1
        assert section['maximum_lanes']==1 and section['paired_sections']>=20
        for edge,old,new,extent in ((190754,1,3,48.8),(191447,1,3,48.8),(370551,2,4,406.58),
                                    (370553,2,4,406.58)):
            width=service.call('inspect_markings',dict(edge=edge,limit=1))['width_review']
            assert (width['previous_lanes'],width['through_lanes'])==(old,new)
            assert abs(width['section_m']-extent)<.05 and width['vworld_zxy']
            if new==3:
                assert width['national']['links']['1130010400']==3
                assert width['national']['links']['1130042400']==1
            else:
                assert len(width['national']['approaches'])==6
                assert all(r['name']=='-' for r in width['national']['approaches'])
        local=service.call('inspect_markings',dict(edge=491610,limit=1))
        assert local['width_review']['through_lanes']==4
        assert local['width_review']['national']['painted_sections']==22
        assert local['width_review']['national']['paired_sections']==58
        assert len(local['registered_vertices'])==2
        for edge,site in ((370549,6082),(370584,6083),(215695,11278),(375542,16681)):
            clock=service.call('inspect_markings',dict(edge=edge,limit=1))['signal']['pedestrian_clock']
            assert clock['site']==site
            assert clock['method']=={11278:'divided',16681:'crosswalk'}.get(site,'district pin')
            if site==16681:
                assert not clock['approximate'] and clock['record']==23403 and clock['register']=='06-0000038021'
                assert clock['phase']==0 and clock['group']==3573
            if site==6082:
                assert clock['approximate'] and clock['span_m']==13.8
        for edge,mode,offset in ((370549,'crossing',20.284),(370553,'crossing',18.445),
                                 (370584,'crossing',24.942),(537985,'acute fork',15.201),(389765,'lane end',23.778),
                                 (1156,'cross street',13.713),(222,'crossing',18.138),(371931,'lane end',26.707),(562152,'lane end',28.156),
                                 (191683,'paint',32.285),(637681,'lane end',25.855)):
            hold=service.call('inspect_markings',dict(edge=edge,limit=1))['signal']
            assert hold['method']==mode and abs(hold['setback_m']-offset)<.01
            if edge==1156:
                assert hold['cross_street']['right']==1154 and hold['cross_street']['left']==1155
            if edge==371931:
                assert hold['paired_lane']['register']=='06-0000009941' and hold['paired_lane']['lane']==22
            if edge==222:
                assert hold['crossing_estimate']['register'] and not hold['painted_line']
            if edge==191683:
                assert int(hold['painted_line'])==231125 and int(hold['lane_end_estimate'])==3828
            if mode=='acute fork':
                assert not hold['painted_line'] and hold['geometric_fallback_m']>hold['width_baseline_m']
        buses=service.call('inspect_bus_departures',{})
        assert buses['count']==len(buses['services'])>0
        bus=buses['services'][0]
        filtered=service.call('inspect_bus_departures',dict(line=bus['line'],edge=bus['edge']))
        assert bus in filtered['services']
        local=service.call('inspect_turnarounds',dict(origin='yonsei'))
        assert local['already_at_goal'] and not local['changed']
        comparison=service.call('inspect_turnarounds',dict(origin='bus-110000172'))
        assert comparison['changed'] and comparison['comparison_reversals']
        assert not comparison['selected_reversals'] and comparison['first_change']
        assert not service.game.active()
    assert first['next_offset']==1 and first['segments'][0]['edge']==pin['start']['edge']
    last = service.call('inspect_route', dict(origin=pin['id'], start=first['total_edges']-1))
    assert last['next_offset'] is None and last['segments'][0]['next']=='-1'
    assert 'PATH' in safe_environment() and not any('KEY' in key or 'TOKEN' in key for key in safe_environment())
    assert rpc(service, dict(jsonrpc='2.0', method='notifications/initialized')) is None
    assert rpc(service, dict(jsonrpc='2.0', method='ping', id=0))['result'] == {}
    assert rpc(service, dict(jsonrpc='2.0', method='tools/call', id=1, params={'name': 'get_vehicle_state'}))['result']['isError']
    for cmd, args in [('set_controls', dict(turn=0, drive=3, seconds=.3)), ('drive_to', dict(destination=42)),
                      ('steer', dict(amount=.1, seconds=99)), ('search_location', dict(query='x', limit=True)),
                      ('get_camera_view', {'path': 'anything'}), ('launch_game', {'flags': 'x'}),
                      ('accelerate', {'amount': float('nan'), 'seconds': .2}), ('inspect_route', dict(origin='a', start=-1)),
                      ('inspect_route', dict(origin='a',limit=999)), ('inspect_turnarounds', {}),
                      ('inspect_coverage',dict(limit=-1)),('inspect_coverage',dict(line=9)),
                      ('inspect_surface_crossings',dict(observed_only=1)),
                      ('inspect_surface_crossings',dict(issues_only=1)),('inspect_surface_crossings',dict(edge=-2)),
                      ('inspect_overpasses',dict(edge=-1)),('inspect_bridges',dict(edge=-1)),('inspect_bus_departures',dict(edge=False)), ('nearest_location',dict(lat=40,lon=181)), ('nearest_location',dict(lat=float('nan'),lon=126)),
                      ('list_origins',dict(start=-1)),('inspect_signal_approach',dict(edge=False)),('other', {})]:
        try:
            validate(cmd, args)
        except ValueError as exc:
            if cmd=='inspect_bridges':
                assert str(exc)=='Invalid edge', str(exc)
            continue
        raise AssertionError(cmd)
    print('Offline validation passed', len(TOOLS), 'tools', len(Places().items), 'origins', flush=True)


def protocol(args):
    line = [sys.executable, str(ROOT/'Tools/seoul_agent.py')]
    if args.editor:
        line.append('--editor')
    if args.app:
        line.extend(['--app', str(args.app)])
    live = args.editor or args.app
    line += ['--render', args.render, 'serve']
    with subprocess.Popen(line, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True) as server:
        token = 0
        def call(method, params):
            nonlocal token
            token += 1
            print(json.dumps(dict(jsonrpc='2.0', id=token, method=method, params=params)), file=server.stdin, flush=True)
            reply = json.loads(server.stdout.readline())
            assert reply['id'] == token and 'error' not in reply
            return reply['result']
        def tool(name, **kwargs):
            response = call('tools/call', dict(name=name, arguments=kwargs))
            assert not response['isError'], response
            block = response['content'][0]
            if block['type'] == 'image':
                return base64.b64decode(block['data'], validate=True)
            return json.loads(block['text'])
        def until(predicate, seconds=12.):
            limit = time.monotonic()+seconds
            while time.monotonic()<limit:
                state = tool('get_vehicle_state')
                if predicate(state):
                    return state
                time.sleep(.12)
            raise AssertionError(state)
        try:
            init = call('initialize', dict(protocolVersion='2025-11-25', capabilities={}, clientInfo=dict(name='smoke', version='1')))
            assert init['protocolVersion'] == '2025-11-25'
            print(json.dumps(dict(jsonrpc='2.0', method='notifications/initialized')), file=server.stdin, flush=True)
            assert len(call('tools/list', {})['tools']) == len(TOOLS)
            assert tool('search_location', query='홍대입구', group='rail')
            assert tool('list_origins',group='rail',limit=1)['total']==401
            assert tool('nearest_location',lat=37.5746378,lon=126.9771938,limit=1)['items'][0]['id']=='start-palace'
            assert tool('inspect_signal_approach',edge=562152)['lane_site']==2349
            if live:
                vehicle = tool('launch_game', origin='광화문')['vehicle']
                assert vehicle['available'] and vehicle['control'] == 'human'
                assert tool('inspect_intersection')['roads']
                assert tool('plan_route', destination='yonsei')['route_m'] > 3500
                assert tool('drive_to')['control'] == 'route'
                until(lambda s: s['distance_m'] > .2 or s['status'] in ('signal', 'yielding'), 40.)
                if args.render != 'null':
                    picture = tool('get_camera_view')
                    assert picture.startswith(b'\x89PNG') and len(picture) > 10000
                    if args.image:
                        args.image.write_bytes(picture)
                assert tool('stop_vehicle')['control'] == 'brake'
                until(lambda s: abs(s['kmh']) < .5)
                assert tool('set_controls', drive=.3, turn=0., seconds=.2)['control'] == 'pulse'
                until(lambda s: s['control'] == 'brake')
                assert tool('handover')['control'] == 'human'
                assert tool('close_game')['closed']
            print('MCP session passed', args.render if live else 'offline', flush=True)
        finally:
            server.stdin.close()
            server.wait(timeout=25.)


def lease_checks(args):
    game = Game(args.app or DEFAULT_APP, args.editor, args.render, test=True)
    try:
        game.start(0)
        assert game.command('drive', destination=1)['control']=='route'
        # Stop only the heartbeats and retain the same session for observation.
        game.detach()
        deadline=time.monotonic()+4.5
        while True:
            state=game.command('state')
            if state['status']=='lease_expired':
                break
            assert time.monotonic()<deadline, state['status']
            time.sleep(.06)
        assert state['control']=='brake'
        try:
            game.command('drive', destination=1)
        except ValueError as error:
            assert str(error)=='Unavailable, unsafe, invalid arguments or no connected public route'
            state=game.command('state')
            assert state['status']=='lease_expired' and state['control']=='brake'
        else:
            raise AssertionError('Game accepted a stale lease')
        game._connect()
        assert game.command('drive', destination=1)['control']=='route'
        try:
            game.command('state',timeout=0.)
        except TimeoutError:
            assert game.recover and game.thread is None
        else:
            raise AssertionError('Expected the artificial command timeout')
        state=game.command('state')
        assert not game.recover and game.thread.is_alive() and state['control']=='brake'
        assert game.command('drive',destination=1)['control']=='route'
        print('Lease expiry, refused stale input and timeout recovery passed',flush=True)
    finally:
        if game.active():
            game.close()


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('--editor', action='store_true')
    p.add_argument('--app', type=Path)
    p.add_argument('--image', type=Path)
    p.add_argument('--render', choices=['offscreen', 'null', 'window'], default='offscreen')
    p.add_argument('--roads',action='store_true',help='Test the Roads edition with a separate, targeted traffic report')
    args = p.parse_args()
    unit(roads=args.roads)
    protocol(args)
    if args.editor or args.app:
        lease_checks(args)
