#!/usr/bin/env python3
"""Run a local Seoul Agent session over MCP stdio, or drive one trip from the command line."""
from __future__ import annotations

import argparse
import base64
import json
import math
from pathlib import Path
import sys
import time
from pilot_controls import StreetEvidence
import pilot_reference
from pilot_client import DATA, DEFAULT_APP, Game, Places, RouteArchive

VERSIONS = ('2025-11-25', '2025-06-18', '2025-03-26', '2024-11-05')
TEXT = dict(type='string', minLength=1, maxLength=160)
PERIOD = dict(type='number', minimum=.04, maximum=2.)
SIGNED = dict(type='number', minimum=-1., maximum=1.)
SPEED = dict(type='number', minimum=0., maximum=1.)
TOOLS = {}


def tool(name, description, fields=None, required=()):
    TOOLS[name] = dict(name=name, description=description, inputSchema=dict(
        type='object', properties=fields or {}, required=list(required), additionalProperties=False))


tool('search_location', 'Find a catalog id by Korean or English name, line, district or ARS number. Includes start offset.',
     dict(query=TEXT, group=TEXT, limit=dict(type='integer', minimum=1, maximum=40)), ['query'])
tool('list_origins', 'Page through all playable origins. Filter on one group (rail, exit, bus, dong, etc.) or a district like 종로구 or Jongno-gu. Group counts cover the selected district. Pass next as start.',
     dict(group=TEXT,district=TEXT,start=dict(type='integer',minimum=0,maximum=1000000),
          limit=dict(type='integer',minimum=1,maximum=40)))
tool('inspect_coverage', 'Count in-game drives, traffic tests, missed starts and distance from station pins to actual road starts. Filter by group, district or exact service line. Use rail for official station records and district outside for pins beyond Seoul.',
     dict(group=TEXT,district=TEXT,line=TEXT,limit=dict(type='integer',minimum=1,maximum=40)))
tool('nearest_location', 'Find nearby catalog ids in WGS84 coordinates. Distances use game metres to both the facility point and actual road start.',
     dict(lat=dict(type='number',minimum=-90,maximum=90),lon=dict(type='number',minimum=-180,maximum=180),
          group=TEXT,limit=dict(type='integer',minimum=1,maximum=40),
          radius_m=dict(type='number',minimum=1,maximum=60000)),['lat','lon'])
tool('launch_game', 'Start a dedicated local Seoul game on the public road near an origin id. Defaults to Gwanghwamun.',
     dict(origin=TEXT))
tool('get_vehicle_state', 'Read live speed, location, control owner, route progress and stop reason.')
tool('get_current_location', 'Read district, latitude and longitude and the nearest road id.')
tool('get_camera_view', 'Capture the current rendered game viewport as a PNG.')
tool('look_around', 'Set camera yaw and pitch briefly. Positive yaw looks right.', dict(
    yaw=dict(type='number', minimum=-180, maximum=180), pitch=dict(type='number', minimum=-35, maximum=65),
    seconds=dict(type='number', minimum=.1, maximum=10)), ['yaw'])
tool('plan_route', 'Preview an in-game route to a catalog id. Stops automatic driving.', dict(destination=TEXT), ['destination'])
tool('drive_to', 'Engage the controller on a route to a catalog id. Defaults to Yonsei Main Gate. Poll state to check arrival.',
     dict(destination=TEXT))
tool('reroute', 'Calculate a new path from the actual current position and resume toward the last goal.')
tool('get_next_maneuver', 'Read the next turn, remaining metres and the next signal.')
tool('get_nearby_vehicles', 'Read nearby game traffic and bus positions in local metres.')
tool('get_pedestrians', 'Read the nearby active game walkers and crossing pedestrians.')
tool('get_traffic_lights', 'Read the next signal on the route, including whether its phase is simulated.')
tool('get_road_geometry', 'Read the next 90 metres of planned lane and nearby directed road segments.')
tool('inspect_intersection', 'Read nearby roads, the next signal and the surrounding moving actors.')
tool('get_obstacles', 'Read the gap, yield reason and nearby moving obstacles.')
tool('get_weather', 'Read the active archived weather sample when available.')
tool('inspect_city_block', 'Inspect game building footprints, streets, named places, crossings and directed links near a WGS84 point. Includes external Kakao Map links. No external requests or inferred matches.',
     dict(lat=dict(type='number',minimum=-90,maximum=90),lon=dict(type='number',minimum=-180,maximum=180),
          radius_m=dict(type='number',minimum=1,maximum=250),limit=dict(type='integer',minimum=1,maximum=12)),['lat','lon'])
tool('inspect_kakao_route', 'Get a user-opened Kakao Map link for a drive to Yonsei. Optional zero-based offset gives a game segment pin. Pending means no verified real-world match.',
     dict(origin=TEXT, offset=dict(type='integer', minimum=0, maximum=1000000)), ['origin'])
tool('compare_map_data', 'Get the Kakao Map reference at the car. Game build inputs are diagnostic only. A link cannot confirm a match.')
tool('get_map', 'Return local paths to the searchable drive map and trip records.')
tool('inspect_traffic_events', 'Locate recorded collision interventions, red entries or early stops. Optional filters use a start id and/or an in-game edge number.',
     dict(origin=TEXT, edge=dict(type='integer', minimum=0, maximum=2147483647),
          start=dict(type='integer', minimum=0, maximum=2147483647), limit=dict(type='integer', minimum=1, maximum=40)))
tool('inspect_movements', 'Compare recorded junction crossings en route to Yonsei with Seoul T-Data. Filter by site number or match class (pair, incoming, movement, lane_note, separate, unlisted, level). Missing records do not imply a forbidden turn.',
     dict(origin=TEXT,site=dict(type='integer',minimum=0,maximum=2147483647),match=TEXT,
          start=dict(type='integer',minimum=0,maximum=30000),
          limit=dict(type='integer',minimum=1,maximum=25)), ['origin'])
tool('inspect_ramp_joins', 'Review recovered one-way ramps and withheld candidates. Filter by OSM way, route origin or added edge. Lists observed GIS context separately from modeled width and grade.',
     dict(origin=TEXT,way=dict(type='integer',minimum=1,maximum=9007199254740991),
          edge=dict(type='integer',minimum=0,maximum=2147483647)))
tool('inspect_roof_crossings', 'Show the mapped paths, service access, parking and GIS structures over a lower road. Filter by an OSM way ID. Includes the basis for the level changes and which heights are modeled.',
     dict(way=dict(type='integer',minimum=1,maximum=9007199254740991)))
tool('inspect_shared_tunnels', 'Inspect added two-way tunnel roads and their approaches. Filter by Yonsei origin or edge. Show mapped endpoints, national direction and lane evidence, estimated grades, route coverage and limitations.',
     dict(origin=TEXT,edge=dict(type='integer',minimum=0,maximum=2147483647),
          start=dict(type='integer',minimum=0,maximum=30000),limit=dict(type='integer',minimum=1,maximum=12)))
tool('inspect_covered_roads', 'Find covered roads or raised structures on a Yonsei drive or citywide. Separate mapped polygons and partial coverage from unverified tags. Modeled clearance is for the game only.',
     dict(origin=TEXT,edge=dict(type='integer',minimum=0,maximum=2147483647),
          start=dict(type='integer',minimum=0,maximum=2147483647),limit=dict(type='integer',minimum=1,maximum=30)))
tool('inspect_lane_checks', 'Check measured car positions against matched paint on level, two-way roads. Where available, include paired national road links and disagreements. The counts include coverage gaps. Review any flags as possible alignment issues, not legal conclusions.',
     dict(origin=TEXT, start=dict(type='integer',minimum=0,maximum=30000),
          limit=dict(type='integer',minimum=1,maximum=25)), ['origin'])
tool('inspect_building_changes', 'Inspect where a road overlaps an unregistered building outline. Optional route or edge filter. Includes matching road references and area retained.',
     dict(origin=TEXT, edge=dict(type='integer',minimum=0,maximum=2147483647),
          start=dict(type='integer',minimum=0,maximum=30000),limit=dict(type='integer',minimum=1,maximum=25)))
tool('inspect_bus_departures', 'Inspect corrected game bus departures beyond the last playable stop. Filter by bus number or road edge. The returned lane positions are modelled.',
     dict(line=TEXT,edge=dict(type='integer',minimum=0,maximum=2147483647)))
tool('inspect_bridges', 'Inspect stacked bridges on the route to Yonsei or at a directed edge. Returns modeled surface gaps, OSM ways, levels, coordinates and matching sides.',
     dict(origin=TEXT, edge=dict(type='integer',minimum=0,maximum=2147483647),
          start=dict(type='integer',minimum=0,maximum=30000),limit=dict(type='integer',minimum=1,maximum=25)))
tool('inspect_surface_crossings', 'Compare mapped bridges with the surface streets below. Filter to a Yonsei route, directed edge or low modeled gaps. Includes reverse travel and game measurements. Set observed_only to require a recorded passage under the bridge.',
     dict(origin=TEXT, edge=dict(type='integer', minimum=0, maximum=2147483647), issues_only=dict(type='boolean'), observed_only=dict(type='boolean'),
          start=dict(type='integer', minimum=0, maximum=30000),limit=dict(type='integer', minimum=1, maximum=25)))
tool('inspect_overpasses', 'Find mapped pedestrian bridges, elevated station halls and other structures over ground links. Optionally filter by a route origin or edge id. Clearances are estimates in the game.',
     dict(origin=TEXT, edge=dict(type='integer',minimum=0,maximum=2147483647),
          start=dict(type='integer',minimum=0,maximum=30000),limit=dict(type='integer',minimum=1,maximum=25)))
tool('inspect_signal_approach', 'Look up stop distance, source data, matched pedestrian clock if available and other edges at the signal. Includes streets used by crossing traffic. An estimate does not establish signal timing.',
     dict(edge=dict(type='integer',minimum=0,maximum=2147483647)),['edge'])
tool('inspect_markings', 'Inspect mapped arrows, signs and surveyed width changes on a directed road from inspect_route. Nearby signs can belong to other streets.',
     dict(edge=dict(type='integer',minimum=0,maximum=2147483647),
          start=dict(type='integer',minimum=0,maximum=30000),
          limit=dict(type='integer',minimum=1,maximum=40)), ['edge'])
tool('inspect_turnarounds', 'Compare the chosen route from a start with the same planner without its preference for avoiding unsupported U-turns. Show remaining candidates and T-Data lane records.',dict(origin=TEXT),['origin'])
tool('inspect_route', 'Page through directed segments and source evidence between a catalog id and Yonsei without starting the game.',
     dict(origin=TEXT, start=dict(type='integer', minimum=0, maximum=30000),
          limit=dict(type='integer', minimum=1, maximum=40)), ['origin'])
tool('audit_road_connectivity', 'Retrieve the source pin, actual start, measured drive and all traffic attempts for one origin id.', dict(origin=TEXT), ['origin'])
tool('set_controls', 'Apply bounded pedals and steering for up to two seconds, then brake. Negative drive is reverse.',
     dict(drive=SIGNED, turn=SIGNED, brake=dict(type='boolean'), seconds=PERIOD), ['drive', 'turn', 'seconds'])
for name in ['accelerate', 'reverse', 'steer']:
    tool(name, 'Apply a short game input, then brake. Positive steering is right.',
         dict(amount=SIGNED if name == 'steer' else SPEED, seconds=PERIOD), ['amount', 'seconds'])
tool('stop_vehicle', 'Cancel agent control and hold the brake until handed over.')
tool('brake', 'Cancel automatic driving and hold the brake.')
tool('handover', 'Give the player immediate control, keeping navigation.')
tool('wait_for_drive', 'Wait for a terminal state or a short timeout.', dict(seconds=dict(type='number', minimum=0, maximum=20)))
tool('record_issue', 'Save a local issue with the current position, road and viewport. Does not publish anything.',
     dict(note=dict(type='string', minLength=1, maxLength=1000)))
tool('replay_drive', 'Launch a fresh game at a test origin and follow the same public route to Yonsei.', dict(origin=TEXT), ['origin'])
tool('verify_fix', 'Compare current car state with a prior game run. This checks gameplay only.')
tool('close_game', 'Close only the dedicated game started by this server.')


# Archive tools may also be called from a shell without launching a game.
ARCHIVE_TOOLS=frozenset(name for name in TOOLS if
    (name.startswith('inspect_') and name!='inspect_intersection') or
    name in ('get_map','audit_road_connectivity','search_location','list_origins','nearest_location'))


def validate(name, args):
    if name not in TOOLS or not isinstance(args, dict):
        raise ValueError('Unknown tool or invalid arguments.')
    schema = TOOLS[name]['inputSchema']
    fields = schema['properties']
    if set(schema['required']) - args.keys() or args.keys()-fields.keys():
        raise ValueError('Unexpected or missing arguments.')
    for k, value in args.items():
        spec = fields[k]
        if spec['type'] == 'string':
            valid = isinstance(value, str) and spec['minLength'] <= len(value) <= spec['maxLength'] and value.strip()
        elif spec['type'] == 'boolean':
            valid = type(value) is bool
        else:
            valid = (type(value) in ((int,) if spec['type'] == 'integer' else (float, int))
                     and spec['minimum'] <= value <= spec['maximum'] and math.isfinite(value))
        if not valid:
            raise ValueError(f'Invalid {k}')


def pick(state, fields):
    return {k: state[k] for k in fields.split() if k in state}


class Service:
    def __init__(self, game):
        self.game = game
        from pilot_client import evidence_version
        version=evidence_version()
        self.places = Places()
        self.archive = RouteArchive(self.places)
        if self.archive.version!=version:
            raise ValueError('Road archive is being updated. Reopen the tools when it is ready.')
        self.street = StreetEvidence(DATA,self.archive)

    def result(self, index):
        return self.archive.find(index)

    def call(self, name, args):
        validate(name, args)
        # Never restrict braking, manual takeover, observation or shutdown
        # if an offline report is being replaced.
        evidence = name in ARCHIVE_TOOLS or name=='compare_map_data'
        if evidence or name in ('plan_route','drive_to','reroute','launch_game','replay_drive'):
            self.archive.ensure_current()
        result=self._dispatch(name,args)
        if evidence:
            self.archive.ensure_current()
        return result

    def _dispatch(self, name, args):
        g = self.game
        if name == 'inspect_coverage':
            from pilot_coverage import coverage
            return coverage(self.archive,**args)
        if name == 'list_origins':
            return self.places.page(**args)
        if name == 'inspect_city_block':
            from pilot_city_nearby import nearby
            return nearby(**args)
        if name == 'nearest_location':
            return self.places.nearest(**args)
        if name == 'search_location':
            return self.places.search(**args)
        if name in ('launch_game', 'replay_drive'):
            i = self.places.resolve(args.get('origin', 'start-palace'))
            start = g.start(i)
            if name == 'replay_drive':
                start = g.command('drive', destination=1)
            return dict(origin=self.places.summary(i), vehicle=start)
        if name == 'get_map':
            self.archive.verify()
            return {x: str(DATA/x) for x in ('Drives.html', 'Drives.csv', 'Origins.csv', 'Traffic.csv', 'Events.csv', 'Evidence.csv', 'LaneAudit.csv', 'Positions.csv', 'Levels.csv', 'Report.json', 'Movements.json', 'MovementIndex.csv', 'Markings.csv', 'Signs.csv', 'StreetChecks.csv', 'StreetExceptions.csv', 'DirectionChecks.json', 'StreetAlignment.json', 'CurrentLines.csv', 'ThroughLanes.csv', 'LaneChoices.json', 'Spans.json', 'Canopies.json', 'SharedPassages.json', 'RoofCrossings.json', 'CoveredAccess.json', 'OverheadPasses.json', 'TurnComparison.csv', 'CurbProfiles.json', 'StopProfiles.json', 'BusAlignment.json', 'CrosswalkHolds.json', 'WalkClocks.json', 'BarMethods.csv', 'LaneEnds.json', 'StopLines.csv', 'LaneSplits.json','Decks.csv','DeckDirections.csv','NationalBridges.json','BridgePairs.json') if (DATA/x).exists()}
        if name == 'inspect_movements':
            return self.street.movements(self.places.resolve(args['origin']),args.get('start',0),
                                         args.get('limit',12),args.get('site'),args.get('match'))
        if name == 'inspect_ramp_joins':
            from pilot_join_records import inspect
            origin=self.places.resolve(args['origin']) if 'origin' in args else None
            return inspect(self.archive,origin,args.get('way'),args.get('edge'))
        if name == 'inspect_roof_crossings':
            self.archive.verify()
            from pilot_rooftops import inspect
            return inspect(args.get('way'))
        if name == 'inspect_shared_tunnels':
            from pilot_shared_passages import inspect
            origin=self.places.resolve(args['origin']) if 'origin' in args else None
            return inspect(self.archive,origin,args.get('edge'),args.get('start',0),args.get('limit',12))
        if name == 'inspect_covered_roads':
            from pilot_canopies import inspect
            origin=self.places.resolve(args['origin']) if 'origin' in args else None
            return inspect(self.archive,origin,args.get('edge'),args.get('start',0),args.get('limit',12))
        if name == 'inspect_lane_checks':
            return self.street.lane_checks(self.places.resolve(args['origin']),args.get('start',0),args.get('limit',12))
        if name == 'inspect_building_changes':
            i = self.places.resolve(args['origin']) if 'origin' in args else None
            return self.street.building_changes(i,args.get('edge'),args.get('start',0),args.get('limit',12))
        if name == 'inspect_bus_departures':
            from pilot_bus_records import verify
            self.archive.verify()
            doc=verify(DATA,json.loads((DATA/'Report.json').read_bytes())['inputs'])
            rows=[{k:v for k,v in item.items() if k not in ('before','after')}
                  for item in doc['services']
                  if ('line' not in args or item['line']==args['line']) and
                     ('edge' not in args or item['edge']==args['edge'])]
            return dict(method=doc['method'],source_counts=doc['counts'],count=len(rows),services=rows)
        if name == 'inspect_bridges':
            i = self.places.resolve(args['origin']) if 'origin' in args else None
            return self.street.bridge_checks(i,args.get('edge'),args.get('start',0),args.get('limit',12))
        if name == 'inspect_surface_crossings':
            i = self.places.resolve(args['origin']) if 'origin' in args else None
            return self.street.surface_crossings(i, args.get('edge'), args.get('issues_only', False),
                                                args.get('start', 0), args.get('limit', 12),args.get('observed_only',False))
        if name == 'inspect_overpasses':
            i = self.places.resolve(args['origin']) if 'origin' in args else None
            return self.street.crossings(i,args.get('edge'),args.get('start',0),args.get('limit',12))
        if name == 'inspect_signal_approach':
            return self.street.signal_approach(args['edge'])
        if name == 'inspect_markings':
            return self.street.markings(**args)
        if name == 'inspect_traffic_events':
            i = self.places.resolve(args['origin']) if 'origin' in args else None
            return self.archive.incidents(i, args.get('start',0), args.get('limit',12), args.get('edge'))
        if name == 'inspect_turnarounds':
            return self.street.turnarounds(self.places.resolve(args['origin']))
        if name == 'inspect_kakao_route':
            return pilot_reference.review(self.places,self.places.resolve(args['origin']),self.archive,args.get('offset'))
        if name == 'inspect_route':
            return self.archive.section(self.places.resolve(args['origin']), args.get('start', 0), args.get('limit', 8))
        if name == 'audit_road_connectivity':
            return self.result(self.places.resolve(args['origin']))
        if name == 'get_camera_view':
            return g.screenshot()
        if name == 'close_game':
            return g.close()
        if name == 'wait_for_drive':
            return g.wait(args.get('seconds', 5))
        if name == 'look_around':
            return g.command('look', yaw=args['yaw'], pitch=args.get('pitch', 0), seconds=args.get('seconds', 4))
        if name in ('plan_route', 'drive_to', 'reroute'):
            idx = g.last_goal if name == 'reroute' else self.places.resolve(args.get('destination', 'yonsei'))
            return g.command('plan' if name == 'plan_route' else 'drive', destination=idx)
        if name in ('stop_vehicle', 'brake', 'handover'):
            return g.command('handover' if name == 'handover' else 'stop')
        if name == 'set_controls':
            return g.command('pulse', **{'brake': False, **args})
        if name in ('steer', 'accelerate', 'reverse'):
            gas = {'accelerate': 1, 'reverse': -1, 'steer': 0}[name]*args['amount']
            return g.command('pulse', drive=gas, turn=args['amount'] if name == 'steer' else 0,
                             seconds=args['seconds'], brake=False)
        details = {
            'get_nearby_vehicles': 'nearby_vehicles', 'get_pedestrians': 'nearby_pedestrians',
            'get_obstacles': 'yield_to clearance_m nearby_vehicles nearby_pedestrians',
            'get_road_geometry': 'edge osm_way width_m lanes flags planned_lane roads',
            'inspect_intersection': ''
        }
        compact = {
            'get_current_location': 'lat lon east_m south_m z_m district bearing_deg edge osm_way',
            'get_next_maneuver': 'turn_in_m turn_deg_clockwise signal_m light remaining_m',
            'get_traffic_lights': 'signal_group signal_m light phase_source line_source a058_row',
            'get_weather': 'weather_hour temperature_c rain_mm wind_mps'
        }
        state = g.command('observe' if name in details else 'state')
        if name == 'record_issue':
            item = dict(state=state, note=args.get('note', ''), epoch=time.time())
            if g.render != 'null':
                item['png'] = str(g.screenshot())
            f = g.output / f'issue-{time.time_ns()}.json'
            f.write_text(json.dumps(item, indent=2, ensure_ascii=False))
            return dict(saved=str(f), **item)
        if name == 'compare_map_data':
            result = pick(state, 'edge osm_way public_route width_m lanes limit_kmh')
            if (DATA/'Evidence.csv').is_file():
                match = self.archive.evidence(state.get('edge'))
                if match:
                    result['evidence'] = match
                    if (DATA/'Report.json').is_file():
                        result['surface_crossings'] = self.street.surface_crossings(edge=state['edge'], limit=4)
                        result['stacked_bridges'] = self.street.bridge_checks(edge=state['edge'],limit=4)
                    else:
                        result['archive_status']='Full drive report unavailable for this edition'
            result['build_inputs'] = result.pop('evidence', None)
            from pilot_city_nearby import CITY, nearby
            if (CITY/'Manifest.json').exists():
                from pilot_client import DEGREES_X, DEGREES_Y
                result['block']=nearby(37.574-state['south_m']/DEGREES_Y,
                                       126.977+state['east_m']/DEGREES_X,45,3)
            result['map_reference'] = dict(provider=pilot_reference.PROVIDER, status='pending', automatic_edits=False,
                url=pilot_reference.BASE+'map/'+pilot_reference.marker('Seoul', (state['east_m'], state['south_m'])))
            return result
        if name == 'verify_fix':
            return dict(current=state, baseline=self.result(state['origin_index']))
        fields = details.get(name) or compact.get(name)
        return pick(state, fields) if fields else state


def rpc(service, message):
    if not isinstance(message, dict) or message.get('jsonrpc') != '2.0' or not isinstance(message.get('method'), str):
        return dict(jsonrpc='2.0', id=None, error=dict(code=-32600, message='Invalid request'))
    if 'id' not in message:
        return None
    out = dict(jsonrpc='2.0', id=message['id'])
    params = message.get('params', {})
    method = message['method']
    if not isinstance(params, dict):
        out['error'] = dict(code=-32602, message='Expected named arguments')
    elif method == 'initialize':
        version = params.get('protocolVersion')
        out['result'] = dict(protocolVersion=version if version in VERSIONS else VERSIONS[0],
                             capabilities=dict(tools=dict(listChanged=False)),
                             serverInfo=dict(name='seoul-pilot', version='1.0.0'))
    elif method == 'ping':
        out['result'] = {}
    elif method == 'tools/list':
        out['result'] = dict(tools=list(TOOLS.values()))
    elif method == 'tools/call':
        try:
            value = service.call(params.get('name'), params.get('arguments', {}))
            if isinstance(value, Path):
                block = dict(type='image', mimeType='image/png', data=base64.b64encode(value.read_bytes()).decode('ascii'))
            else:
                block = dict(type='text', text=json.dumps(value, ensure_ascii=False, allow_nan=False))
            out['result'] = dict(content=[block], isError=False)
        except Exception as exc:  # Report one failed tool without killing the stdio session.
            out['result'] = dict(content=[dict(type='text', text=str(exc))], isError=True)
    else:
        out['error'] = dict(code=-32601, message='Method not found')
    return out


def serve(service):
    try:
        for line in sys.stdin:
            try:
                if len(line) > 65536:
                    raise ValueError('Oversize')
                result = rpc(service, json.loads(line))
            except (ValueError, RecursionError):
                result = dict(jsonrpc='2.0', id=None, error=dict(code=-32700, message='Parse error'))
            if result is not None:
                print(json.dumps(result, ensure_ascii=False, allow_nan=False), flush=True)
    finally:
        service.game.detach()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--app', type=Path, default=DEFAULT_APP)
    p.add_argument('--editor', action='store_true', help='Use the local UE 5.7 development project')
    p.add_argument('--render', choices=['window', 'offscreen', 'null'], default='window')
    sub = p.add_subparsers(dest='cmd', required=True)
    sub.add_parser('serve')
    catalogue=sub.add_parser('tools',help='List tools or print their JSON schemas')
    catalogue.add_argument('--json',action='store_true')
    query=sub.add_parser('inspect',help='Query recorded drives or map evidence without launching the game')
    query.add_argument('tool',choices=sorted(ARCHIVE_TOOLS))
    query.add_argument('arguments',nargs='?',default='{}',metavar='JSON',help='Arguments as a JSON object')

    metrics = sub.add_parser('coverage')
    metrics.add_argument('--group', default='')
    metrics.add_argument('--district', default='')
    metrics.add_argument('--line', default='')
    metrics.add_argument('--limit', type=int, default=5)
    search = sub.add_parser('search')
    search.add_argument('name')
    search.add_argument('--group', default='')
    audit = sub.add_parser('audit')
    audit.add_argument('origin')
    ride = sub.add_parser('drive')
    ride.add_argument('origin', nargs='?', default='start-palace')
    ride.add_argument('destination', nargs='?', default='start-yonsei')
    ride.add_argument('--timeout', type=float, default=14400., help='Maximum real seconds to wait for a drive (default 4 hours)')
    ride.add_argument('--close', action='store_true')
    args = p.parse_args()
    if args.cmd=='tools':
        print(json.dumps(list(TOOLS.values()),ensure_ascii=False,indent=2) if args.json else '\n'.join(TOOLS))
        return
    if args.cmd=='drive' and not 0<args.timeout<float('inf'):
        p.error('Set a finite positive timeout in seconds.')
    if args.cmd=='inspect':
        try:
            fields=json.loads(args.arguments)
            validate(args.tool,fields)
        except (TypeError,ValueError) as problem:
            p.error(str(problem))
    game = Game(args.app, args.editor, args.render)
    service = Service(game)
    if args.cmd == 'serve':
        return serve(service)
    if args.cmd == 'inspect':
        print(json.dumps(service.call(args.tool,fields),ensure_ascii=False,indent=2))
    elif args.cmd == 'coverage':
        filters={k:getattr(args,k) for k in ('group','district','line') if getattr(args,k)}
        filters['limit']=args.limit
        print(json.dumps(service.call('inspect_coverage', filters), ensure_ascii=False, indent=2))
    elif args.cmd == 'audit':
        print(json.dumps(service.result(service.places.resolve(args.origin)), ensure_ascii=False, indent=2))
    elif args.cmd == 'search':
        print(json.dumps(service.places.search(args.name, args.group), ensure_ascii=False, indent=2))
    else:
        outcome = None
        try:
            print(service.call('launch_game', dict(origin=args.origin)), flush=True)
            service.call('drive_to', dict(destination=args.destination))
            def report(state):
                print(json.dumps(pick(state, 'status east_m south_m kmh remaining_m light yield_to edge elapsed_s'), ensure_ascii=False), flush=True)
            outcome = game.wait(args.timeout, report)
            print(json.dumps(outcome, ensure_ascii=False), flush=True)
            if outcome['status']=='manual' and outcome['control']=='human':
                print('You have control.',flush=True)
            elif outcome['status'] != 'arrived':
                raise SystemExit(1)
        finally:
            game.detach()
            if args.close and game.active():
                game.close()


if __name__ == '__main__':
    main()
