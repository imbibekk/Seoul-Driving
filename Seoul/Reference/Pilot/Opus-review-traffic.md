# Traffic and verification review

Claude Opus 5.5 reviewed a 63-file code-only diff on 17 December 2026 KST. This second review predates the follow-up corrections. The model had no access to tools or the maps.

## CLAUDE CODE SAYS (review)

```tool-output
**[P2] Headless traffic runs hang on startup failure** — `MetroDriver.cpp:1626-1641`
`-PilotTraffic` and `-PilotFleet` never set `s.checking`. Only `pilotAudit` is OR'd in.
- On `CITY_DATA_ERROR`, `RequestExit` is gated on `checking`, so the editor never exits.
- The same happens when `jump()` fails: `ready=false`, `Tick` returns early, and nothing exits.
- `pilot_traffic.run` then blocks for its default 86 400 s per part, and a campaign stalls three workers.

Fix: add `s.checking|=s.pilotCommute;` (or exit explicitly when `pilotCommute` is set). Also exit if `!s.ready` in pilot modes.

**[P2] Traffic acceptance passes runs that crossed on red or hit guards** — `pilot_traffic.py:~129`, `pilot_campaign.py:collect`, `pilot_results.summarize`
- `run()` treats `arrived` as success, and `collect` lists only non-arrivals in `Review.txt`.
- The `red`, `vehicle_guard`, `walker_guard` and `static_guard` counters are reported but never gate anything.
- So a trip that ran a red light or was saved only by the collision callback counts as an accepted arrival.

Fix: classify `red>0` or `vehicle_guard/walker_guard>0` as a failure (or a separate "review" outcome) in `run()`, `collect()` and the summary.

**[P2] Player and coach right-of-way gaps go stale between reservations** — `MetroPilotLive.inl` `pilotSense` (grants[driverSlot]); `MetroBus.inl:313`; `MetroTraffic.inl` grant decrement
- Reservations refresh every 0.145 s.
- NPC `grants[j].gap` is reduced by `progress` each tick, but `grants[driverSlot]` and `grants[coachSlot]` are not.
- At 12–14 m/s that is up to about 2 m of overrun into a reserved conflict, which is roughly the whole 2.33 m buffer. The SAT contact guard ends up doing the yielding.

Fix: subtract distance travelled since the last `assignCrossings`, or store the reservation as an absolute path station (`gpsS`/`trip.along` + gap).

**[P3] Fleet trip outcomes depend on batch composition** — `MetroPilotLive.inl` `demoReset`
- `demoReset` resets `signalClock` and `generation` but not the scene `serial` used by `replenish`/`carStreets` seeding.
- A case's traffic therefore depends on which cases ran before it in the part, and `plan()` interleaves cases by route length.
- `--resume` or a different `--chunk` can change results while `signature()` still matches, which undermines repeatable evidence.

Fix: reseed `serial` (and any other RNG state) from the case index in `demoReset`.

**[P3] The red-light counter is measured at the vehicle centre** — `MetroPilotLive.inl` `assessTravel`
- The check compares `stop.s<=pilotControl.s` (centre) against the light at that instant.
- A car that legally entered on amber is logged as `PILOT_RED` once the light turns red before its centre passes the line.

Fix: record the lamp state when the front bumper (s+≈2.3 m) crosses, or when the car commits.

**[P3] Agent route and audit lookups skip integrity checks** — `pilot_client.py` `RouteArchive.section`/`find`
- `section` walks from `Starts.csv` `edge`/`links` without verifying `Starts.csv` against `Comparison.json` or `Report.json`.
- `find` merges `Drives`/`Positions`/`Traffic.csv` without checking `Report.json` hashes.
- A stale export can return a plausible but wrong route or audit to the MCP client.

Fix: verify `Report.json` `inputs`/`sha256` (as `pilot_results --verify` does) before serving.

**[P3] Normal-play GPS now depends on pilot data** — `MetroNavigation.inl:20-21`
- For any non-walking route, `guide()` calls `pilotLoad()`. That loads `PilotStarts.bin` and plans a full-city reverse Dijkstra on the game thread at the first GPS request.
- If the load fails, `guide()` returns false without any `flash` message.
- Each guide or reroute also allocates link-sized `following`/`seconds` vectors.

Fix: preload in `BeginPlay` (or lazily on a worker), show "No verified route" on load failure, and reuse one `Destination` for street targets.

**[P3] Diagnostic slot mapping is wrong for traffic index ≥36** — `MetroPilotLive.inl` PILOT_MOVING; `MetroTraffic.inl` interferes
- `waitFor=index+1` for traffic slots 36 and 37 decodes to `other=36/37`, which is the driver or coach intent.
- Vehicles beyond `driverSlot` also never receive intents or reservations.

Fix: cap `traffic.Num()` at 36 (or size intents dynamically) and encode the driver and coach separately.

**[P3] Missing tests for the heartbeat and failure paths**
- `pilot_protocol.py` never exercises lease expiry (heartbeat stopped → `lease_expired`/brake), command-timeout recovery (`recover` → `stop` → reconnect), or a request without a current lease.
- `pilot_flow.cpp` has no `loadSpeeds`/`loadDecks` negative cases beyond truncation.

Fix: add a live test that detaches the heartbeat during `drive` and asserts `control=='brake'` within 3.5 s; also test that `drive` is rejected after the lease goes stale.

**[P3] Spawn and drive use different island footprints** — `MetroPilot.inl` `pilotSpawn`
- Spawn validates with `islandOverlap(here(),2.37,u)`.
- `drive()` now uses `bounds.length`.
- A start can therefore pass spawn validation and then be blocked on its first step, or the reverse.

Fix: use the same chassis-derived extent in both.
```
