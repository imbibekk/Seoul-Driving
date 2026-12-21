# Seoul Pilot review

Claude Opus 5.5 reviewed an isolated 19-file code diff on 17 December 2026 KST. The reviewer received no map files, credentials or tool access. This is the initial review before corrections.

## CLAUDE CODE SAYS (review)

```tool-output
**[P2] Tools/pilot_client.py:256, Tools/seoul_agent.py:208: an uncaught exception kills the MCP server**
`close()` calls `self.process.wait(timeout=35.)`, which can raise `subprocess.TimeoutExpired`. The `start()` fallback at line 173 can raise it too. `rpc` only catches `ValueError/TypeError/OSError/RuntimeError/OverflowError`, and `TimeoutExpired` is none of these. A `KeyError` from CSV-backed tools also escapes, for example `record['edge']` or `row['id']`. In each case `serve` exits, which drops the session.
Fix: on timeout, kill the process and wait again. In `tools/call`, catch `Exception` and return `isError`.

**[P2] Tools/pilot_client.py:199,221: one command timeout permanently breaks the session**
On timeout, `command()` calls `detach()`, which stops the heartbeat thread for good. It also leaves `request.json` on disk. After that:
- `drive`, `plan` and `pulse` fail, because `currentLease` is false.
- Every later command fails with "previous request still pending" if the game never consumed the request.
- `start()` refuses to run, because the process is still active.
Only `close_game` can recover the session, and that can also fail.
Fix: unlink the stale request on timeout. Restart the watcher after the next successful reply, or force a relaunch.

**[P2] Source/Seoul/Private/MetroPilotLive.inl:250-256, 133: pulse controls have no speed or obstacle limits**
Pedals mode passes raw inputs straight through and skips `pilotSense()`. The only bound is 2 s per pulse, so an agent can chain pulses to reach any speed. It can also run red lights and drive into pedestrians.
Fix: in Pedals mode, apply the `pilotSense()` gap and limit, and cap speed by `roadLimit`. Release to Hold when the gap falls below the braking distance.

**[P2] Tests/LaneFixture.h:31,46, Tests/pilot_plan.cpp:24-28: test setup runs inside `assert`**
`uncompress`, `network.load`, `loadConnections`, `rules.load` and `city.plan` are all called inside `assert`. In an `NDEBUG` build those calls are compiled out, and the tests run on empty data.
Fix: make each call first, then check its result with an always-on check that aborts.

**[P2] Tests/pilot_plan.cpp:98-131,143: the `test` mode cannot fail**
`simulate` writes `off_path`, `timeout` and `stalled` results to CSV, but `main` still returns 0. `car.Step` also runs with a lambda that always allows movement, so collisions are never checked. As a result, it does not validate that each station and district can reach Yonsei.
Fix: count results that are not `arrived` or `local`, and return non-zero when any occur. Name the mode clearly as a kinematic-only check.

**[P2] Tools/pilot_rules.py:161: barriers are only matched at edge endpoints**
A barrier is only matched to an edge if it lies within 0.28 m of that edge's start or end node. A bollard in the middle of an edge is silently missed, so routes pass through it. `barriers` counts matches but never reports misses.
Fix: use point-to-segment distance, and record unmatched barriers in `Rules.json`.

**[P3] Source/Seoul/Public/PilotDriver.h:47, Tools/pilot_survey.py:99: an 8 m off-path tolerance can hide lane departures**
`offPath` only triggers when the car is more than 8 m from the route. A drive that crosses into the oncoming lane or clips corners still counts as `arrived`. The survey never checks `peak_error`.
Fix: tighten the tolerance, for example to about 2 m, or flag arrivals whose peak error exceeds a lane-width threshold.

**[P3] Source/Seoul/Private/MetroPilotLive.inl:50-52: route planning stalls the game thread**
Every `plan` or `drive` to a goal other than Yonsei builds a new `Destination`. That rebuilds `index()` over all links and runs Dijkstra on the game thread, which causes a hitch with each request.
Fix: cache `Destination` objects per goal and share the in-edge index.

**[P3] Tests/pilot_protocol.py:75,83: the live checks are timing-dependent**
Checking `distance_m > .2` after 2 s fails if the car starts at a red light near Gwanghwamun. Checking `kmh < .5` 1.4 s after `stop` depends on the speed at that moment.
Fix: poll each condition until a deadline, or accept `status` values of `signal`/`yielding`.

**[P3] Tools/pilot_rules.py:171: `ways[a]` is indexed before `a` is bounds-checked**
A negative edge in `Clearance.json` silently indexes from the end of the list and can pass the check.
Fix: check `0 <= a < len(ways)` (and `b`) before indexing, and use explicit exceptions rather than `assert`.
```
