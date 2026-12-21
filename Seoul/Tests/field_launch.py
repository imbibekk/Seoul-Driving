"""Check the launchers in isolation and, with --app, in the real packaged game.
This test does not read any credential files or make any feed requests.
"""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CASES = [
    ("play 1813 3056 1000012100", "-SeoulLink=1000012100", "ROUTES_ROAD 1813 profile 99 hour 3056"),
    ("play 151 3056 1000012100", "-SeoulLink=1000012100", "ROUTES_ROAD 151 profile -1 hour 3056"),
    ("stop 100100049 57", "-BoardSequence=57", "ROUTES_BUS 100100049 seq 57 node 113000422 leg 1394"),
    ("stop 100100407 7", "-BoardRoute=100100407", "ROUTES_BUS 100100407 seq 7 node 106000186 leg 3035"),
    ("stop 100100407 119", "-BoardSequence=119", "ROUTES_BUS 100100407 seq 119 node 106000186 leg 3091"),
    ("stop 100100001 1", "-BoardRoute=100100001", "ROUTES_BUS 100100001 seq 1 node 101000331 leg -1"),
    ("metro 144 317 3056 15", "-TransitMinute=15", "ROUTES_RAIL 144 to 317 minute 183375 steps 8"),
    ("areas 88", "-PlaceCode=88", "ROUTES_AREA 88 points 18")
]


def check(app):
    with tempfile.TemporaryDirectory(prefix="Seoul game test ") as temp:
        tmp = Path(temp)
        mock = tmp/"Seoul.app"
        exe = mock/"Contents/MacOS/Seoul"
        exe.parent.mkdir(parents=True)
        env = {key: v for key,v in os.environ.items() if key in {"PATH","TMPDIR","LANG","USER","HOME","LOGNAME"}}
        env.update(SEOUL_APP=str(mock), SEOUL_ENV_FILE=str(tmp/"empty"), PYTHON=sys.executable)
        # Inspect arguments without printing or saving connection identifiers.
        exe.write_text("""#!/bin/bash
[[ -z "${SEOUL_ENV_FILE:-}" && -z "${SEOUL_TDATA_API_KEY:-}" ]] || [[ "$1" != -SeoulLive=* ]] || exit 3
for item in "$@"; do if [[ "$item" != -SeoulLive=* ]]; then echo "$item"; fi; done
""")
        exe.chmod(0o755)
        def run(script, args, correct=True):
            p = subprocess.run([str(ROOT/script),*args.split()],cwd=tmp,env=env,stdout=subprocess.PIPE,
                               stderr=subprocess.STDOUT,timeout=100)
            if (p.returncode==0) != correct:
                raise RuntimeError(f"{script} returned {p.returncode} for {args}")
            return p.stdout.decode(errors="replace")

        cases = CASES + [
            ("districts", "-DistrictTour", ""), ("ferry","-RiverBus",""), ("bus","-BusStop=14015",""),
            ("junctions","-JunctionMap",""), ("play","-Crossing=1813","")
        ]
        for args,flag,_ in cases:
            assert flag in run("Field.command", args).splitlines()
        for args in ("stop 44", "stop x 41", "metro -3 27", "play 151 77;3"):
            run("Field.command",args,False)
        live = "--crossing 1813 --hour 3056 --link 1000012100"
        assert "-SeoulLink=1000012100" in run("Live.command",live)
        run("Live.command","--crossing 151 --link 1000012100",False)
        assert "-DistrictTour" in run("Live.command","--map districts")
        print("Validated 13 selections, 4 malformed commands and 3 companion cases without network access.",flush=True)
        if app is None:
            return
        env["GAME_CHECK"] = str(app.resolve()/"Contents/MacOS/Seoul")
        exe.write_text("""#!/bin/bash
exec "$GAME_CHECK" "$@" -RenderOffscreen -unattended -NoSound -stdout -FullStdOutLogOutput -ExecCmds=Quit
""")
        for args,_,expected in CASES:
            data = run("Field.command",args)
            if expected not in data or "Fatal error:" in data:
                raise RuntimeError("Unexpected game selection for " + args)
            print(expected,flush=True)
        proc = subprocess.run([env["GAME_CHECK"],"-BusAccessReview","-CheckBoardingIds","-BusPlace=113000422",
            "-RenderOffscreen","-unattended","-NoP4","-NoSound","-nosplash","-stdout","-FullStdOutLogOutput",
            "-windowed","-ResX=448","-ResY=252"],cwd=tmp,env=env,stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,check=True,timeout=120)
        assert b"ROUTES_VALID 37404" in proc.stdout and b"BOARD_ERR" not in proc.stdout
        assert b"BOARD_END visits 1 pass 1" in proc.stdout
        print("The game resolved all 37,404 street calls and excluded non-street nodes.")

if __name__ == "__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--app",type=Path)
    check(parser.parse_args().app)
