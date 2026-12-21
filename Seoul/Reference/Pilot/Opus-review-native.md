# Road geometry, agent verification and priority rules

The reviewer received screened code diffs without city files, credentials, imagery, game sessions or runtime logs. The outside comments concern earlier revisions. Each response is followed by an assessment against the local implementation and data. Location and line numbers may have changed.

## Review C · Claude Opus 5.5

### CLAUDE CODE SAYS (review)

````tool-output
**[P1] `RoadLevels.h:20-21`: the default `onGradeStart=0` makes sample 0 of every strip an apron.**
- `apron(k)` returns `k<=onGradeStart`. Every strip that is not a fork keeps `onGradeStart==0`, so `apron(0)` is true for all of them.
- Effect in `gradedSpan` (`MetroConnections.inl:194-205`): the first span of every viaduct and tunnel strip loses its parapets and side sheets, and is tagged kind 0.
- Effect in `confined()` and `roadClear()` (`:357,370`): these return early through `free()`, so cars and walkers can leave the deck or portal at sample 0.
- Repro: load any city without `PilotForks.bin` entries on a viaduct. Its first segment renders without walls and is not confined.
- Fix: `return (onGradeStart>0&&k<=onGradeStart)||(onGradeEnd>0&&k>=n-onGradeEnd);`, or use a −1 sentinel.

**[P1] `MetroDriver.cpp:1262-1266`: `deckProfile` drops every deck link longer than 245 m to terrain.**
- The comment targets four Seocho-daero approaches, but the gate is length alone.
- Mid-span, the result equals `landZ`. `surface()`, `motorHeight`, spawn height and `clearOfTraffic` all use it.
- Repro: any long bridge link between graph nodes, such as a Hangang span over 245 m. The player and traffic are placed at riverbed or DEM height mid-span, and walkers under the deck are blocked.
- Parity: `Network::zAt` and path `Sample.z` remain linear. `routeLevel`, `Intent.level` and `sameSurface` checks then disagree with the rendered height, so headless runs diverge from gameplay.
- Fix: whitelist the specific way IDs or add a data flag. Use the same profile in `zAt`.

**[P1] `MetroPilotLive.inl:150-153` with `leadingStation` (`:80-84`): a red bar is skipped while the car is held at it.**
- The red hold stops the centre at `distance-2.52`. The bumper sits `chassis.length` ahead.
- If `chassis.length` is about 2.4 m or more, or the controller overshoots by roughly 0.1 m, `front>=stop->s`. The red stop is then dropped, the next bar becomes the target, and the car pulls into the junction on red.
- `assessTravel` will then record a violation.
- Fix: skip a bar only if the bumper crossed it while the lamp was non-red, latched per stop index. Alternatively make the hold margin at least `chassis.length+0.3`.

**[P2] `MetroWalks.inl:56-68,139-145`: walker setback range can invert, and the spawn position is not clamped.**
- If both ends need about 2.4 m on a walkway under about 4.8 m long, `walkLast<walkFirst`. The walker is then pinned at `walkFirst` and reverses every 0.78 s.
- `placeWalker` keeps `along` outside the range. The first `Clamp` then teleports the walker up to 2.4 m in one frame.
- Fix: clamp `along` into the range at placement, and disable the setbacks when `walkLast-walkFirst<1`.

**[P2] `MetroTraffic.inl:555-558`: the creep bypass can trust an empty forecast.**
- `canPass(footprint(lead),intents[j],.22)` relies on `intents[j]`. `assignCrossings` zeroes `end` for cars that are yielding, easing back, or stationary without a vehicle wait.
- With `end==0`, the test only checks the current pose and passes trivially. The follower then gets `goal=1.05` with no `hardGap` and creeps toward the stopped car.
- The early return also skips `m.waitFor=who`, which hides the car from gridlock chain detection.
- Fix: require `intents[j].end>=6.`, and keep the `hardGap` clamp on this path.

**[P3] `CityConnections.inl:201-204`: `profiledBridge` depends on link order.**
- It queries the spatial index while links from the same file are still being indexed one by one.
- A graded replacement that appears later in the same file is not yet indexed, so the bridge trace is not superseded.
- Fix: index all new links first, then run the supersede pass and unindex the superseded ones.

**[P3] Hot-path linear scans.**
- `CityRoutes.h:134` (`laneAt`) and `PilotPockets.inl:95` (`profileFor`) scan the profile list on every lane sample.
- `trace()` also calls `profileFor` per link, and `turnPocket` is a linear scan per segment.
- Fix: precompute a link→profile map.

**[P3] Missing tests for the new behaviour.**
- No tests cover:
  - `apron()` on strips without forks
  - `deckProfile` on links over 245 m
  - the `readBusDepartures`, `readServiceBends` and `bendService` round trip, including stop invariance
  - walker setbacks on short paths
  - the `leadingStation` stop-skip while held at a red
- Each of the faults above would have been caught by one of these.
````

### Assessment

The changes limit the long-deck landing adjustment to the Seocho approaches, register both ends and use valid segment indices for aprons. The runtime samples a leading bumper before the lamps advance. A stopped car must have real future geometry before a clearance test can release a hold. Native fixtures cover the crossings, long ramps and grade transitions. The reviewer did not see the survey data that distinguish the Seocho landings from elevated roads elsewhere.

## Review D · Claude Opus 5.5

### CLAUDE CODE SAYS (review)

````tool-output
**[P2] `Tools/pilot_controls.py` `markings()`: crashes if `inspect_lane_checks` runs first.** `lane_checks()` sets `self.registered` and `self.choices`. `self.turn_fits` and `self.turnback_index` are created only inside `if self.registered is None:` in `markings()`. To reproduce, start a fresh `Service`, call `inspect_lane_checks(origin=X)`, then `inspect_markings(edge=E)`. The second call raises `AttributeError: turn_fits`. The unit test misses this because it calls the tools in the opposite order. Fix: give the turnback/tangent loading its own `None` sentinel, or initialize these attributes in `__init__` and load them lazily.

**[P2] `Tools/seoul_agent.py` `inspect_bus_departures`: skips the tested-build check.** It calls `verify(DATA)` with `inputs=None`. That skips the `PilotCoaches.bin` vs `Report.json` comparison and also skips `archive.verify()`, unlike every other tool. A rebuilt coach binary with a matching `BusAlignment.json` would be reported as tested evidence. Separately, `doc['method']` and `doc['counts']` are never validated by `pilot_bus_records.verify`, so a document without them raises `KeyError`. The tool also re-hashes and re-decodes everything on each call. Fix: call `self.archive.verify()`, pass `load(DATA/'Report.json')['inputs']`, validate the required keys, and cache the result.

**[P2] `Tools/pilot_controls.py` `turnarounds()`: invents a "no change" result for missing rows.** `comparisons()` never checks that `TurnComparison.csv` covers every non-local start (`assessed=len(starts)` is reported regardless). An absent non-local origin falls back to `changed=False`, `control_route_found=True` and `difference_m=0`. That claims a control comparison that never ran. Fix: require `set(cases)` to equal the set of non-local indices in `comparisons()`, or return `control_route_found=None` for missing rows.

**[P2] `Tests/pilot_protocol.py` `unit()`: new tool tests can silently skip.** The whole new block is gated on `'event_count' in pin`. Without `Report.json` or events, every new tool check is skipped and the test still passes. Fix: assert the archive is present, or explicitly `skip` with a reported reason. Also add tests for call-order independence (see the first finding) and for each tool's stale-hash rejection.

**[P2] `Tools/pilot_traffic.py` `assessment()`: can crash or under-report.** `int(row[key])` fails on blank cells. `pilot_campaign.collect` already guards against these with `int(r['red'] or 0)`, which suggests blank cells occur. The function also ignores other `CHECKS` fields such as `bars` and the grade fields. An arrived run with those flags is labelled `clean`, and `run()` now treats `clean` as the pass criterion. Fix: use `int(row[key] or 0)` and decide explicitly which `CHECKS` count as safety failures.

**[P3] `Tools/pilot_span_samples.py` `measure()`: clearance is off by the wheel datum.** `minimum_m` subtracts raw `data['z']`. `pilot_levels.deviations` treats that same field as wheel height plus 0.137 m. Clearance is therefore understated by 0.137 m and is inconsistent with `Levels.csv`, even though the note says "road elevation". Fix: subtract `.137`, ideally via a shared constant.

**[P3] `Tests/pilot_protocol.py` `lease_checks`: the stale-lease check can false-pass.** Any `ValueError` from `drive` counts as "refused stale lease", including argument or protocol errors. Fix: assert on the error message or status code, and check `state['status']=='lease_expired'` after the refusal.

**[P3] `Tools/pilot_controls.py` `markings()`: nested results are silently truncated.** It embeds `crossings(edge=edge)['items']` (12 items max) and `building_changes(edge=edge, limit=4)['items']`, but drops the `total` and `next` fields. Agents can't tell that more structures exist. Fix: include the totals or a pagination hint.

**[P3] `Tools/pilot_client.py` `RouteArchive.verify`: verification is cached for the process lifetime.** `verified=True` persists for the whole session, and `StreetEvidence` caches each archive separately. If files are regenerated during a long agent session, the tools serve mixed old and new evidence that was never re-hashed. Fix: record the `Report.json` digest at verification time and re-verify when it changes.

**Missing context.** `pilot_events`, `pilot_pocket_records`, `pilot_span_records`, `pilot_lot_records`, `pilot_measured_records`, `pilot_corridor_records` and `pilot_register` are imported but are not in this diff. `pilot_client` imports `pilot_events` at module level, so if that file is absent from the baseline, the agent and every tool fail at import. I couldn't verify whether these files exist.
````

### Assessment

Markings and lane checks now use independent loading state. The tool checks the bus and turn evidence against the tested inputs, rejects stale archives, reports pagination and requires the measurement columns. The offline protocol tests now require the drive report. The bridge analysis accounts for the wheel datum in road height comparisons. An analysis of vehicle-centre clearance cannot certify a real vehicle envelope.

## Review E · Claude Opus 5.5

### CLAUDE CODE SAYS (review)

````tool-output
**[P1] Stop-entry index may carry over between routes and skip red lights**
`Source/Seoul/Public/PilotDriver.h:19-27`, `Source/Seoul/Private/MetroPilotLive.inl:132-138, 159-163`
- `enteredStops` is only set by its default initializer. Nothing in this diff resets it in `begin()`, on reroute, or in `demoReset`.
- **Repro:** finish or abandon a route after passing 5 stops, then start a new route on the same `pilotControl`. Stops 0–4 on the new route count as already entered. `pilotSense` skips their red check and drives through.
- **Fix:** reset `enteredStops` wherever `gps` is replaced. Add a test that calls `begin` twice.

**[P2] Bus pass permission survives the car's slot being reused**
`Source/Seoul/Private/MetroBus.inl:32-39`
- `passingCoach` checks only the slot number, `live`, and `along<coachPassEnd`.
- **Repro:** car `j` retires within the 11 s window and a new car spawns into slot `j` with `along≈0`.
  - The new car inherits the bus-follow bypass in `MetroTraffic.inl:578`.
  - The bus stays held at gap 0 for an unrelated car.
- **Fix:** clear `coachPassing` in `retire()`, or store a spawn generation and compare it.

**[P2] Car can stop inside the junction after overrunning a red line**
`Source/Seoul/Private/MetroPilotLive.inl:159-163`
- The loop now stops at a red stop whose position is at or behind the front bumper (`s<=front`).
- **Repro:** the bumper passes the line by 0.3 m in the same frame the lamp turns red. That stop becomes the target with negative distance, so the car brakes in the crosswalk until green.
- **Fix:** ignore unentered stops more than a small tolerance behind `front`. Alternatively, record entry using the lamp state from the previous frame.

**[P2] Landing grades may block passage loading, depending on load order**
`Source/Seoul/Public/PilotPassages.inl:14-31`, `Source/Seoul/Private/MetroConnections.inl:112`
- `registerLandings` fills `approachGrades`.
- `loadPassages` returns false if `!approachGrades.empty()`.
- If passages load after `loadLevels`, level loading fails.
- **Fix:** keep landing grades in a separate map, or call `registerLandings` after `loadPassages`. Add an ordering test.

**[P2] `throughPlan` only enforces the lookahead when the cut falls on the last link**
`Source/Seoul/Public/StreetFlow.h:52-70`
- **Repro:** the walk reaches `request` at link `i` and dead-ends 40 m later (`total<request+tail`). The plan is truncated at `i` and accepted, so the convoy can still be stranded.
- When `request` is never reached, the short plan is also returned unchecked.
- **Fix:** reject, or retry with another seed, whenever `total+.001<request+tail`.

**[P2] Overhead-pass rename leaves stale evidence and unchanged readers**
`Tools/pilot_span_samples.py:83`
- Output now goes to `OverheadPasses.json`, but `verify_passes` (in `pilot_span_records`, not in this diff) and any `crossings()` reader may still open `Underpasses.json`.
- The old file stays on disk with the old `minimum_m` values (no wheel datum), so verification can pass against stale data.
- **Fix:** update the readers and verifier, delete or reject `Underpasses.json`, and test that the verifier reads the new file.

**[P2] `verify` call signature changed but its module was not updated**
`Tools/seoul_agent.py:169-170`
- `verify(DATA, inputs)` is called, but `pilot_bus_records.py` is unmodified.
- If `verify` still takes one argument, `inspect_bus_departures` raises `TypeError`. No protocol test covers it.
- **Fix:** confirm the signature and add a call in `pilot_protocol.unit()`.

**[P3] `profileIndex` overflows above 255 profiles**
`Source/Seoul/Public/PilotPockets.inl:95, 157-160`
- `uint8_t(j+1)` wraps, so `profileFor` returns the wrong profile, or none when the value wraps to 0.
- **Fix:** use `int32_t`/`uint32_t`, or reject more than 255 profiles in `loadProfiles`.

**[P3] Deck-exit fix is skipped when original routes are used**
`Source/Seoul/Private/MetroTraffic.inl:381-383`
- `bridgeEnds.build` only runs when `!originalRoutes`. With `originalRoutes` set, `support()` always returns `s.id`, so the Susaek/Sachon height bug remains.
- **Fix:** build `bridgeEnds` once at network load.

**[P3] Test and summary integrity**
- `Tests/PilotBends.inl:196` — `cornerFit.erase(key)` deletes a production fit loaded from a v8 Rules file. Later rows sharing that key are then evaluated without it. Fix: save and restore the prior value.
- `Tools/pilot_turn_records.py:68-70` — local rows (`route_m==0`) are appended to `changes`. This inflates `matched_comparisons` and sets `shortest_change_m=0` even though `control_route_found=False`. Fix: skip `changes.append` when `local`.
````

### Assessment

The route reset clears the observed stop position and the traffic reset clears coach-passing permissions. The revised lookahead checks the complete requested distance and its continuation before trimming the path. The road loader and tests use the same order for the landings, profiles and passages. The tool reports overhead segments separately from route clearance. Several proposed failures involved files outside the submitted diff. Native and packaged tests are the deciding evidence for those paths.

## Review F · Claude Opus 5.5

### CLAUDE CODE SAYS (review)

````tool-output
**[P2] Reloading stop bars disables all bus bar matching** — `Source/Seoul/Public/CityConnections.inl:300`
- **Problem:** `controlledApproaches` is only ever added to, never cleared.
- **Reproduce:** Call the stop-bar loader twice on the same `Network` (level reload, hot reload, or a fixture re-running `bars(net)`). Every edge is then listed twice. In `matchCoachBars` (~line 334), the second copy of the same `k` hits `if(selected>=0){selected=-1;break;}`. Every pole stays at `mark==-1`, so buses silently fall back to the 8.4 m junction stop.
- **Fix:** Build a local map, then assign it together with `stopBars`. Or clear it before the loop.

**[P2] Two right-turn channels can share a first link and abort the rules build** — `Tools/pilot_channels.py:~144`
- **Problem:** `choices` is keyed by corner `(left,right)`, not by `via[0]`. A slip lane that splits (`split=True`), or two branches from the same `start`, can produce two records with the same `first` but different end nodes and corners.
- **Effect:** `encode_channels` raises "Invalid right-turn evidence" (`via[0] in used`). The C++ side can only store one channel per first link anyway (`channels.emplace(first,…)`). So `pilot_rules.write --junctions` fails on real data.
- **Fix:** After scoring, dedupe by `path[0]` and keep the best score.

**[P3] An empty evidence set aborts the whole rules build** — `Tools/pilot_channel_records.py:15` and `:~68`
- **Problem:** Both encoders require `0<len(...)`, and `loadLeft`/`loadChannels` reject `count==0`.
- **Reproduce:** Add a site to `OPENINGS` that removes the last advisory left, or rebuild a region with no slip lanes. `pilot_rules.write` then raises even though "no advice" is a valid outcome.
- **Fix:** If the list is empty, omit the section and leave the magic at PLR8/PLR9.

**[P3] Calibration step crashes when no lane-end estimate overlaps painted paint** — `Tools/pilot_gates.py:~146`
- **Problem:** With `check==[]`, `np.array([])` has shape `(0,)`, so `deltas[:,column]` raises `IndexError`. `np.percentile` on an empty array would also fail.
- **Fix:** Use `np.empty((0,2))` and emit null stats. Better, refuse to publish estimates when calibration `n==0`.

**[P3] Channel penalty applies when the destination is on the last main-road link** — `Source/Seoul/Public/PilotChannel.inl:72-74`
- **Problem:** When `following[via.back()]<0` (trip ends partway along `via.back()`), the turn check is skipped and 8 is still added.
- **Effect:** The channel rejoins at `via.back().b`, past the destination, so it is not a real alternative. The only correct route is penalised and the planner is biased toward detours.
- **Fix:** `if(out<0)return 0.;`. Update the `pilot_gates.cpp` `next` helper, which currently relies on `-1` meaning "continue".

**[P3] Bend check misses coach-length vehicles** — `Source/Seoul/Public/StreetFlow.h:~385`
- **Problem:** `size2()>30.` skips any sample whose centre is more than 5.48 m from the stopped car. A coach with a 5.38 m half-length can pinch the stopped car with its rear or front corner while its centre sits 6–8 m away.
- **Context:** `MetroFlow.inl:383` runs this for every vehicle in `intents`, including buses.
- **Fix:** Derive the cutoff from both bodies' half-length and half-width plus margin.

**[P3] Python validation does not match the C++ loader, so one mismatch rejects the whole rules file** — `Tools/pilot_rules.py:~305-325` vs `PilotChannel.inl:43-46,10-14`
- **Problem:** At runtime the loader also requires:
  - `properties[id]&NoStart` on direct links;
  - `accepts()`;
  - `turn()`, which presumably includes way-chain restrictions as well as `banned`.
- **Effect:** Python only checks connectivity, `banned` and flags. Any mismatch makes `Rules::load` reject all of `PilotRules.bin` at game start, not just that one channel.
- **Fix:** Mirror the NoStart, accepts and chain checks in `pilot_rules.py`, or run a loader readback as part of the build.

**[P3] Missing tests for several new behaviours** — `Tests/pilot_gates.cpp`
- `advisoryLeft` contents and the 105 cost in `turnCost` are untested. The truncation test only touches the last pair.
- `matchCoachBars` is validated only on paths before `bendService`. `MetroBus.inl:213` runs it after bends.
- Nothing checks that loading twice is idempotent (see the first finding).
- There is no route test showing that `running()` plus `channelCost` actually selects the channel.
- **Fix:** Add these cases.
````

### Assessment

The reload path rebuilds the bus approach index. Shared opening links and empty selections are checked when writing the lane choices. The cost of a channel no longer penalizes a route ending on the main link. An insufficient paint sample produces an explicit error and the published data stay intact. Long coaches use a separate swept-tail and turn check.
