"""Replay the old and current graphs and optionally check a local Mac package."""
import argparse
import csv
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
REF = ROOT / 'Reference/Connections'
DB = ROOT / 'Content/Metro'
env = {k: v for k, v in os.environ.items() if not k.endswith(('_KEY', '_TOKEN', '_ENV_FILE'))}


def check_files():
    info = json.loads((REF / 'Checks.json').read_bytes())
    for name, digest in info['sources'].items():
        file = (REF if name.endswith('.json') else DB) / name
        assert hashlib.sha256(file.read_bytes()).hexdigest() == digest, name
    for name in ['Connections.bin', 'GradedRoads.bin']:
        assert hashlib.sha256((DB / name).read_bytes()).hexdigest() == info[name], name
    source = json.loads((REF / 'Source.json').read_bytes())
    assert len(source['ways']) == 79 and len(source['national']) == 41 and len(source['tunnels']) == 4
    assert source['gate'][1]['name'] == '연세대 정문'
    assert source['junctions']['1813'][0] == '광화문' and source['junctions']['2459'][0] == '연세대'
    nodes = {k: {p[0] for p in v['nodes']} for k, v in source['ways'].items()}
    count = 0
    for pair, joins in source['joins'].items():
        a, b = pair.split('/')
        common = nodes[a] & nodes[b]
        assert common == set(joins if isinstance(joins, list) else [joins]), pair
        count += len(common)
    assert count == 81 and len(info['tie_points']) == 18
    assert all(max(delta) < 40 for _, _, *delta in info['opening_matches'])
    with (REF / 'Links.csv').open(encoding='utf-8-sig', newline='') as table:
        links = list(csv.DictReader(table))
    # The opposing centre lanes at Sajik share one rendered passage.
    assert len(links) == 49 and info['road_strips'] == 48
    assert sum(r['type'] in ('tunnel', 'underpass', 'rail') for r in links) == info['bores'] + 1 == 8
    assert {key for row in links for key in row['national'].split()} == set(source['national'])
    for row in links:
        assert row['way'] in nodes and int(row['way']) != 464156013
        assert set(row['national'].split()).issubset(source['national'])
        if row['national']:
            assert float(row['its_mean_gap_m']) < 10 and float(row['its_max_gap_m']) < 21
            assert int(row['kmh']) == min(int(row['its_kmh']), int(row['osm_kmh'] or 200))
        assert float(row['max_offset_m']) < 2.36
    print('Checked 81 shared OSM nodes across 79 ways, 41 national links and four inventory records.', flush=True)


def replay(dest):
    with tempfile.TemporaryDirectory(prefix='seoul-drive-') as d:
        tmp = Path(d)
        exe = tmp / 'connections'
        subprocess.run(['clang++', '-std=c++20', '-Wall', '-Wextra', '-Werror', '-O2',
                        '-ISource/Seoul/Public', 'Tests/connections.cpp', '-lz', '-o', exe],
                       check=True, cwd=ROOT, env=env)
        run=subprocess.run([exe, dest / 'compare.csv'], check=True, cwd=ROOT, env=env,stdout=subprocess.PIPE,text=True)
        print(run.stdout,end='',flush=True)
        core=re.search(r'ROAD_CORE 4248 positions 8496 ends \d+ above \d+ below',run.stdout).group()
        sweep=re.search(r'Independent sweep (\d+) positions (\d+) ends (\d+) above (\d+) high (\d+) low',run.stdout)
        samples,pairs,roofs,high,low=map(int,sweep.groups())
        assert pairs==2*samples and samples==61029 and (roofs,high,low)==(6828,6830,364)
        assert core=='ROAD_CORE 4248 positions 8496 ends 529 above 364 below'
        game = tmp / 'Seoul.app/Contents/MacOS/Seoul'
        game.parent.mkdir(parents=True)
        game.write_text('#!/bin/bash\nprintf "%s\\n" "$@"\n')
        game.chmod(0o700)
        options = ('-Yonsei', '-ToGwanghwamun', '-Sajik')
        for mode, expected in [('yonsei', [options[0]]), ('return', [options[1]]),
                               ('sajik-gate', [options[2], options[0]])]:
            args = subprocess.check_output([ROOT / 'Field.command', mode], text=True,
                                           env=dict(env, SEOUL_APP=str(tmp / 'Seoul.app'))).splitlines()
            assert [a for a in args if a in options] == expected
            assert '-FieldData' in args and '-SeoulHour=3056' in args
    with (dest / 'compare.csv').open() as table:
        lengths = {(int(r['trip']), int(r['patched'])): float(r['m']) for r in csv.DictReader(table)}
    assert [round(lengths[i, j], 1) for i in range(3) for j in range(2)] == [
        5864.5, 4355.8, 8156.1, 4226.8, 5625.4, 4018.9]
    for i, m in enumerate((4354.843, 4226.881, 4018.572)):
        assert abs(lengths[i, 2] - m) < .02
    return lengths,(core,samples,roofs,high,low)


def run(exe, dest, mode, render=False):
    options = (['-RenderOffscreen', '-windowed', '-ResX=1440', '-ResY=810', '-RoadHUD',
                '-ExecCmds=r.SkyLight.RealTimeReflectionCapture.TimeSlice 0'] if render else
               ['-RenderOffscreen', '-windowed', '-ResX=704', '-ResY=396', '-NoPause', '-NoLoadingScreen'])
    cmd = [exe, '-' + mode, '-FieldData', '-NoSound', '-unattended', '-NoP4',
           '-NoScreenMessages', '-nosplash', '-NoCrashDialog', '-notracethreading',
           '-traceautostart=false', '-notraceserver', '-FullStdOutLogOutput', '-stdout', *options]
    if mode == 'ConnectionSurvey':
        cmd.append('-InspectBores')
    log = dest / (mode + '.log')
    print('Running', mode, flush=True)
    with log.open('wb') as f:
        result = subprocess.run(cmd, stdout=f, stderr=subprocess.STDOUT, cwd=ROOT, env=env, timeout=900)
    text = log.read_text(errors='replace')
    assert result.returncode == 0 and not re.search(
        r'CONNECTION_ERROR|ROAD_BAD_|CITY_DATA_ERROR|CITY_TILE_BAD|Fatal error:|Failed to compile Material', text, re.I), log
    assert 'ROAD_CONNECTIONS 435 strips 714016 lanes 368646 vertices' in text, log
    assert 'ROAD_LANDINGS 117 superseded 91' in text, log
    return text


def verify(app, dest, lengths, views):
    lengths,(core,samples,roofs,high,low)=lengths
    exe = app.resolve() / 'Contents/MacOS/Seoul'
    if not exe.is_file():
        raise SystemExit('Select a packaged game with --app or pass --data-only.')
    sweep = run(exe, dest, 'ConnectionSurvey')
    assert core in sweep
    assert re.search(r'ROAD_TERMINAL 43 segments [0-9]+ positions 0 blocked',sweep)
    assert 'ROAD_ACCESS 653 positions 1959 contacts 0 blocked' in sweep
    assert 'ROAD_BINDS 0 missing 0 grade 0 roofs' in sweep
    expected = f'ROAD_AUDIT {samples} positions {2*samples} ends {roofs} above 0 centres 0 noses 0 wheels 0 walls'
    screen = re.search(r'BORE_SCREEN (\d+) vertices (\d+) flags (\d+) tiles', sweep)
    assert screen and int(screen[1])>=4_500_000 and int(screen[2])==0 and int(screen[3])>=386, 'Roadway scenery intrusion'
    faces = re.search(r'BORE_FACES (\d+) triangles (\d+) flags', sweep)
    assert faces and int(faces[1])>=500_000 and int(faces[2])==0, 'Roadway mesh intrusion'
    print(screen[0], faces[0])
    assert expected in sweep and f'CONNECTION_SWEEP {samples}' in sweep
    assert f'ROAD_GPS_LEVELS {high} above {low} below' in sweep
    step, hub = re.search(r'([\d.]+) max ([\d.]+) hubs', sweep.split(expected)[1]).groups()
    assert float(step) < .10 and float(hub) < .31
    print(expected)
    drive = run(exe, dest, 'ConnectionReview')
    results = re.findall(r'ROAD_FINISH (\d+) gps ([\d.]+) drove ([\d.]+) goal ([\d.]+) vertical ([\d.]+)', drive)
    assert [int(r[0]) for r in results] == list(range(7)) and 'CONNECTION_END ' in drive
    for index, gps, travelled, goal, jump in results:
        if int(index) < 3:
            assert abs(lengths[int(index), 2] - float(gps)) < .02
        assert float(travelled) > float(gps) - 18 and float(goal) <= 13.1 and float(jump) < .30
        print('Drive', index, 'GPS', gps, 'm, drove', travelled, 'm, finish within', goal, 'm')
    if views:
        visual = run(exe, dest, 'ConnectionViews', True)
        distance, where = re.search(r'CONNECTION_VIEWS ([\d.]+) ([^\r\n]+)', visual).groups()
        assert float(distance) > 0
        shots = sorted(Path(where.strip()).glob('Drive_*.png'),key=lambda p:int(p.name.split('_')[1]))
        assert len(shots) == 124
        for i, file in enumerate(shots):
            assert file.name.startswith('Drive_%02d_' % i) and file.stat().st_size > 50000
            with file.open('rb') as fp:
                header = fp.read(24)
            assert header[:8] == b'\x89PNG\r\n\x1a\n' and struct.unpack('>II', header[16:24]) == (1440, 810)
            shutil.copyfile(file, dest / file.name)
        print('124 gameplay views captured. Simulated traffic travelled', distance, 'm across all graded views.')


def main():
    if not __debug__:
        raise SystemExit('Run without Python optimizations to enable all checks.')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--app', type=Path, default=ROOT.parent / 'Seoul.app')
    parser.add_argument('--evidence', type=Path, help='New folder for before and after routes, logs and captures')
    parser.add_argument('--data-only', action='store_true', help='Only run the offline data, graph and launcher checks')
    parser.add_argument('--views', action='store_true', help='Additionally render and save 124 game views with traffic')
    args = parser.parse_args()
    if args.views and args.data_only:
        parser.error('--views requires the game')
    check_files()
    dest = args.evidence or ROOT / 'Saved/ConnectionReview' / time.strftime('%Y%m%d-%H%M%S')
    dest.mkdir(parents=True, exist_ok=False)
    print('Test output', dest, flush=True)
    lengths = replay(dest)
    if not args.data_only:
        verify(args.app, dest, lengths, args.views)


if __name__ == '__main__':
    main()
