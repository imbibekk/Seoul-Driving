# Traffic signals and road levels

The reviewer received screened code diffs without city files, credentials, imagery, game sessions or runtime logs. The outside comments concern earlier revisions. Each response is followed by an assessment against the local implementation and data. Location and line numbers may have changed.

## Review K · Opus requested, model identity unavailable in retained output

### CLAUDE CODE SAYS (review)

````tool-output
# Findings

**[P2] Walk clock can be left stale on a reused junction slot** (`Source/Seoul/Private/MetroCrossing.inl:154-155`)
`j.clock` is assigned only when `z.registered && z.signal`. Nothing resets it otherwise. If this setup loop ever runs again on an existing `Junction`, the old value survives. For example, a slot re-picked on relocation, or an earlier candidate that set the clock before a later one is chosen. The slot then gates pedestrian calls with another approach's `group/phase`. That can suppress walk requests at an unrelated crossing.
Fix: assign `j.clock = {}` unconditionally before the conditional match.

**[P2] The walk-request window is an edge of about 0.85 s, sampled per frame and not latched** (`Source/Seoul/Public/StreetFlow.h` `WalkClock::request`; `MetroCrossing.inl:200-206`)
`request()` is true only while the lamp is Amber now and was Green 0.85 s ago. `pending` is cleared on every other frame. This causes two problems:
- **Skipped window.** If one tick's `dt` exceeds 0.85 s, the window is missed for a whole cycle. That happens on a hitch, level streaming, pause/resume or time dilation.
- **Possible starvation.** The diff's own comment says the crossing still needs an empty road. If `Phase::step` needs `pending` and `empty` on the same frame, walkers only get a call when the road happens to be empty during that ~0.85 s slice. Under sustained traffic they may wait indefinitely. A group whose lamp never goes Green→Amber (flashing or off modes) never gets a call at all.

`pilot_gates.cpp` only samples at a fixed 0.075 s step, so none of this is exercised.
Fix: detect the Green→Amber transition between the previous and current `signalClock`, latch it until it is consumed, and add a fallback timeout.

**[P2] Curve overlay is now a hard dependency of measured-street verification, but optional elsewhere** (`Tools/pilot_measured_records.py:87-91`)
`verified()` now calls `pilot_curve_records.verified(data, inputs)` unconditionally. If `Curves.json` or `PilotCurves.bin` is missing, `load()` raises `FileNotFoundError`, not the `ValueError` callers handle. Report inputs that predate the curve also now fail.

Other code treats the curve as optional with `is_file()` guards: `pilot_map.py:150`, `pilot_markings.py:181` and `pilot_curbs.py:56`.

`pilot_curve.py` says it must run "against the pre-curve graph with all ordinary registration applied". If that registration path reaches measured verification, a fresh build cannot produce the first `Curves.json`.
Fix: guard consistently or make it explicitly mandatory, and raise `ValueError` on missing files.

**[P3] Crossbar evidence is now mandatory in `bar_methods` and `RouteArchive.verify`** (`Tools/pilot_gate_records.py:173`, `Tools/pilot_client.py:188`)
The previous `is_file()`/inputs guard was removed. Two consequences:
- Any build step that calls `bar_methods` before `pilot_crossbars.build` has written `CrosswalkHolds.json` now fails on a clean tree. This includes after regenerating `PilotBars.bin`.
- `StreetEvidence.signal_reference` (`pilot_controls.py:461-469`) runs `archive.verify()`, then `bar_methods` (which verifies the crossbars), then verifies the crossbars a second time. That is redundant hashing on first use.

**[P3] Measurement and runtime approach lists diverge for Gwangpyeong-ro** (`Tools/pilot_decks.py:119-121`)
Way `522332649` (250.7 m) was added to `long_tie`. It has no counterpart in:
- `seochoLanding` (`CityRoutes.h`)
- `Profiles.landings` (`pilot_levels.py`)
- the `registerLandings()==6` count

Every other long tie maps to a runtime landing profile. This one relies on the runtime's default >245 m profile, which the diff never checks. The crossing clearance measured for it may not match the in-game grade.

**[P3] "Reverse travel" matching only covers route edges** (`Tools/pilot_deck_records.py:62-64`, `seoul_agent.py` tool description)
`route_geometry` indexes only `Evidence.csv`. For an `edge=` query on an off-route link, the match falls back to the survey's single stored direction. The reverse arc is silently absent, even though the tool description promises reverse travel.

**[P3] Hardcoded and duplicated constants**
- `pilot_map.py:154` hardcodes "236 samples … Median error 0.19 m" instead of reading `scores['169059']`. `check()` allows the median to reach 0.29, so the text can drift from the data.
- Lat/lon conversion uses `111320` / `cos(37.574°)` in `pilot_deck_records.inspect` but `DEGREES_X/Y` in `signal_reference`. The same point can be reported at different coordinates by different tools.
- `StripeHold::motor` hardcodes `2.52` and `4.98`, duplicating the nose/buffer offsets used in `MetroTraffic.inl` and `JunctionWindow::observe`.

**[P3] Missing tests for new behaviour**
- **Name-extension pass in `pilot_separation.py`.** It resets `seen`, joins different ways at a 0.98 tangent and splits fragments with the `mismatched way endpoint` check. There is no unit test.
- **`PilotPassages.inl` narrow 3.84 m exception.** No accept or reject test, including the case where the link width differs.
- **`RoadLevels.h` raised `maps` limit (256).** No test.
- **`MetroCrossing` integration.** Nothing covers the blending/live branch, `nextRequest` together with the clock, or the stale-clock reset.
- **`LaneFixture.h` overlay chaining (`earlier` map).** The test re-implements chaining itself rather than exercising the runtime reader. A divergence in `MetroSurvey.inl`'s handling of the second overlay on node 51933's tile fields would not be caught.
````

### Assessment

Every reused junction was already zeroed before installation. The assignment now resets the walk clock explicitly. The existing phase machine latches requests before the crossing is clear. Tests exercise both ordinary ticks and the longest allowed time step. The overlay, reverse directions and painted hold records are now required inputs. Rebuild an older archive before trying to mix it with current road geometry. Registration tests cover missing and duplicate evidence. The map tool distinguishes a link in the planned route from an actual vehicle passage. The geometry check uses both directions, including the unused reverse of a one-way trip. Stop distances and the latitude conversion now share their definitions.

## Review L · Opus requested, model identity unavailable in retained output

### CLAUDE CODE SAYS (review)

````tool-output
# Review findings

**[P2] `Source/Seoul/Public/StreetFlow.h`, `WalkClock::match`: estimated holds now drive walk clocks across the whole network, not just at Moraenae-ro.**
- The early return for `bar->second.mark<0` is gone. Any hold with `mark <= -3` and a valid `upstream` can now share a vehicle clock, as long as it passes the generic geometry checks.
- That includes T-Data estimates (e.g. `-3933`) and crosswalk-derived crossbar estimates (`mark <= firstCrossbar`).
- The comment says "A different branch, deck or phase cannot grant this match", but nothing ties the branch to the reviewed site (no way, edge or record guard). Compare `reviewedApproach` in `CityConnections.inl`, which does pin its site.
- Risk: walk phases change silently at other junctions, which is exactly the Banghwa-style regression this clock was built to avoid.
- The new tests in `Tests/pilot_gates.cpp` only cover the one site (three negative cases).
- Fix: restrict this branch to lane-end marks or to the reviewed edge. Add a test asserting that the global count of matched clocks is unchanged.

**[P2] `Source/Seoul/Private/MetroBus.inl` (`setupBuses`) vs `Tests/pilot_gates.cpp`: the game and the test run `fitService` in a different order, and the game ignores the result.**
- The game calls `fitService` after `bendService` and `matchCoachBars`. The test calls it on the raw path, before `matchCoachBars`, and never runs `bendService`.
- `fitService` silently returns `{}` if any track vertex has `id != 0`. So if either earlier step stamps or inserts vertices, grading is disabled in the game only, and the bus drops back to terrain inside the trench (the car-under-bus problem returns). The test would still pass.
- Fix: test the same order the game uses. Either assert or log a non-empty report for the three known legs (1824, 2449, 3464), or at least log zero-fit cases.

**[P2] `Tools/pilot_layer_records.py` and `Tools/pilot_survey.py`: older archives will fail verification.**
- `verify` now raises whenever `inputs` lacks `Reference/Pilot/NationalBridges.json`. That is true of every drive recorded before this change.
- `signature()` now also requires the file to exist.
- If `archive.verify()` (called from `seoul_agent get_map`) runs against existing archives, they will all be rejected as "Mismatched national bridge inventory".
- Fix: only check the key when it is present, or document a forced re-record.

**[P3] `Source/Seoul/Public/RoadLevels.h`, `servicePavement`: the conflicting-height check only compares against the current best.**
- Example: an earlier candidate at 0.0, then a better-ranked candidate at +0.4 becomes best, then a later candidate at +0.8 is accepted.
- The 0.0 and +0.8 strips differ by more than 0.42, yet no rejection happens.
- Fix: track the min and max height across all accepted strips.

**[P3] `Source/Seoul/Private/MetroTraffic.inl`: the "turning" flag only checks speed.**
- The flag is `car.speed<2.5`. It never checks steering, contrary to the comment.
- A negative (reversing) speed of any magnitude also qualifies.
- Effect: any slow or reversing player car gets the 0.34–0.68 m buffer.
- Fix: use `std::abs(car.speed)`, plus a steering or yaw-rate condition.

**[P3] `Tools/pilot_decks.py`: the node 50102 unanchoring fails silently.**
- If any of its guards (node count, position, way 622322702) stops matching, the code just skips the change.
- The other reviewed exceptions in this diff raise instead.
- Result: the Yongsan parking deck profile can change silently. Raising on mismatch would be consistent.

**[P3] `Tools/pilot_passages.py`: the bike-667 lookup parses `stations.bin` fragilely.**
- It uses `struct.iter_unpack('<4i6f', …[108:])` with a fixed offset, so any trailing section or header change raises `struct.error` or misparses.
- Meanwhile, the C++ change in `MetroCycles.inl` mirrors `q.start` for rack 667, but nothing in Python or the tests checks the new dismount point.

**[P3] Missing tests for the Python tooling:**
- `pilot_bridge_register.links` and `verify`, including the `CHECKED` witness failure path.
- `reviewed_arms` and `corroborated` in `pilot_crossbars.py` and `pilot_crossbar_records.py`.
- The Insu profile override in `pilot_separation.py`, which replaces the cap/floor envelope.

Only the C++ consumers are exercised in-game, so a regression in these generators would only show up indirectly.
````

### Assessment

The clock extension now requires the one verified approach from the Seoul lane data. A network-wide test compares it with the previous matching rule across the registered signalized crossings. Only the intended crossing changes. The bus test matches the order used by the game. All three Hyoryeong sections share the road profile in both paths. Conflicting decks now use the entire height range. The service adjustment is a speed test. The code checks absolute speed and does not imply that speed proves a turn.

The Seoul records and meshes travel together. Old archives lacking the bridge register are deliberately rejected to prevent stale clearances from appearing in current results. The tests now check Seoul bridge inventory matches, directions, duplicate observations, bus profiles, the bicycle stand and Insu's surveyed portal geometry. A changed Yongsan terminal or a changed inventory format stops the corresponding builder. Heights between measured landmarks remain game estimates.

## Review M · Opus requested, model identity unavailable in retained output

### CLAUDE CODE SAYS (review)

````tool-output
## Findings

**[P2] `agreedExit` accepts reversing vehicles** (`Source/Seoul/Public/StreetFlow.h:~352-357`)
- The speed checks are signed: `leaving.speed<=1.25` and `waiting.speed<.04`.
- A leaving car reversing at any speed passes. So does a "waiting" car reversing at any speed.
- `parallelWait` uses `std::abs`, so the two helpers are inconsistent.
- `goingFirst` (`MetroFlow.inl:~533`) checks `easeBack<=0` only for the waiting member, not the leaving one. The releaseGridlock assignment (`MetroFlow.inl:~182`) checks neither.
- A reversing pair can therefore drop out of `SeoulFlow::reserve`.
- Fix: use `std::abs(leaving.speed)<=1.25` and `std::abs(waiting.speed)<.04`, and add negative-speed cases to `pilot_flow.cpp`.

**[P2] The paired driver-courtesy path weakens the physical check, despite its comment** (`Source/Seoul/Private/MetroFlow.inl:~420-422`)
- When `paired` is true, both the `canPass(occupied,player,.25)` and the `.27` checks are skipped.
- `occupied` is `footprint(m)`, the occupied body. `parallelWait` instead tests `intents[j].shape` at a looser `.21` margin.
- So for a paired NPC, the check that the player can actually get past the NPC's body uses a different shape and a smaller margin.
- The comment says "Physical, crossing and light checks remain active", which is not quite true.
- Fix: keep `canPass(occupied,player,.25)` mandatory and bypass only the `.27` "NPC could already leave" check.

**[P2] The new post-line hold is untested in-engine, and its `walk<=.60` branch ignores light and stripe identity** (`Source/Seoul/Private/MetroTraffic.inl:~563-571`, `StreetFlow.h:~587-592`)
- With `zebraLimit<=.60`, any stopped car 0–1.5 m past any stop line with a light 12–48 m ahead gets `waitFor=-2` and `hardGap=0`.
- This happens even on green and without a prior hold on that stripe (`same` is only needed in the `walk>.60` case).
- That is broader than the "hold that same light" intent. It can freeze queued traffic that merely crept past the bar behind a leader on green.
- In the `walk>.60` case, release depends only on `observedLight(...)==Lamp::Green`.
- `pilot_gates.cpp` covers the predicate only. Nothing covers the integration (Green release, Amber, the `-2`/`-3` transition), which the description says is testable only in Unreal.
- Fix: confirm the intended scope, or require `same` in both cases. Add an in-game scenario for the Jongno 3-ga case.

**[P3] Stale `courtesyFrom` after slot recycle** (`MetroTraffic.inl:~508`, `MetroFlow.inl:~185`)
- Recycling clears `courtesyFrom` only on the recycled slot.
- A partner whose `courtesyFrom` points at that slot keeps the agreement until `crawlUntil` expires.
- If the new occupant gets a `yieldUntil` within 4.2 s (for example from the driver-courtesy path setting +8 s), `goingFirst` can skip reservation against an unrelated vehicle. Only the geometric `agreedExit` check would remain.
- Fix: clear `courtesyFrom`/`crawlUntil` on any vehicle referencing the slot on recycle or `retire()`, or store the partner's serial too.

**[P3] `test_stadium` skips the west-end ground-to-deck segment it claims to verify** (`Tests/pilot_surfaces.py:~119-124`)
- The test asserts that 127253 is not in `points`.
- The slope loop skips arcs whose endpoint is missing, so the ring interval from the ground junction 127253 to the first raised node is never slope-checked.
- That is the steepest and most important segment of the "continuous ramp at the west end".
- Fix: check that arc against the junction's ground height.

**[P3] Coverage tool robustness and cost** (`Tools/pilot_coverage.py:~15-24, 45-50`)
- `check()` validates attempts and offsets but not `interventions`. A blank or non-integer value surfaces later as an unexplained `int()` `ValueError` in `totals` or `needs_attention`.
- Every `inspect_coverage` call reruns `archive.verify()` and rereads `Drives.csv`, which is expensive for repeated agent queries.
- The CLI `coverage` subcommand has no `--limit` option.

**[P3] Drive timeout raised from 1.5 h to 4 h without justification** (`Tools/seoul_agent.py:~347`)
- A hung or stalled game run now takes 4 h to fail in unattended runs.
- Consider keeping the old default and passing `--timeout` explicitly for long routes.

**[P3] Brittle hard-coded counts in the protocol test** (`Tests/pilot_protocol.py:~76-85`)
- The test hard-codes 401 starts, 310 names and 50 starts for line 2.
- Any catalog refresh breaks it with no explanation.
- Fix: add a comment naming the source snapshot, or derive the values from the archive.
````

### Assessment

The revised turn check rejects reverse speed and any active reversing manoeuvre. The path sweep now checks a full vehicle footprint before granting motion. Reused traffic slots clear both ends of a yielding relationship. The stop tests distinguish the held approach from another phase. The stadium test now probes the west end and the coverage tests reject missing or invalid observations. Catalog totals are deliberate regression fixtures for this dated release. Each CLI drive can set a shorter timeout with --timeout.

## Review N · Claude Opus 5.5

### CLAUDE CODE SAYS (review)

````tool-output
## Findings

**[P2] Post-line red hold no longer applies at most signalized crosswalks**
`Source/Seoul/Public/StreetFlow.h` (`StripeHold::afterLine`), `Source/Seoul/Private/MetroTraffic.inl:~567`

- The `-2` latch now starts only when `governing` matches the pole's group and phase.
- `governing` comes from `j.clock`. That clock is set only for registered stripes or `siteRecord>=0` stripes that `WalkClock::match` binds (641 bindings).
- On every other signalized crosswalk, the old rule (`walk<=.60` latches) is gone. A car that stops 0–1.5 m past the bar for walkers now gets `0`. Once the walkers clear, it can enter the box on red.
- The new test `!empty.afterLine(...,{},Lamp::Red)` asserts this behaviour. That test cannot tell an unbound stripe on this approach from an unrelated stripe.
- Fix: keep the old latch when `governing` is empty and the limiting stripe belongs to this approach, or add a test showing the unbound case is safe.

**[P2] One bad walk-site record disables every crosswalk, and the generator does not check the loader's rules**
`Source/Seoul/Private/MetroCrossing.inl:29-53`, `Tools/pilot_walk_sites.py`

- Any mismatch in `PilotWalkSites.bin` makes the whole footway database load `return false`.
- The C++ loader requires:
  - `width==3.12`
  - `siteRecord<40281`, a hard-coded row count
  - `actors&&signal`
  - `half` matching to 1 mm
- `eligible()` writes `float(ref['width'])` directly. It allows `registered`/`A004_A` sources, which carry real widths, and it never checks the record count limit.
- So regenerating after a CSV change can ship a file that silently turns off all pedestrian crossings. Only `pilot_gates` would catch it, by asserting `sites==1509`.
- Fix: enforce the same rules in `packed()`, and derive the 40281 limit from the data rather than a constant.

**[P2] `acrossStreet` now covers one-way approaches across the whole city**
`Source/Seoul/Public/CityConnections.inl:410-416`

- Masking `8` out of `excluded` lets every one-way link with 2–4 lanes into the cross-street bar logic. The only condition is that it feeds a signal between two wide two-way legs.
- Only edge 616100 is tested. Other one-way approaches may get moved stop bars without review.
- Fix: scope the change to the reviewed approach(es), or add a count or diff check on the affected edges.

**[P2] The coverage cache is never invalidated**
`Tools/pilot_coverage.py:55-68`, `Tools/pilot_client.py:158`

- `coverage_rows` is set only in `__init__`. Nothing in the diff clears it when `ensure_current()` sees a new evidence version, so updated `Drives.csv` content is never re-read or re-checked.
- `pins` is captured before `ensure_current()` runs. If that call reloads `places`, the cache has been validated against the old pins.
- The cached `keep` tuple drops `traffic_arrived`. Any later reader of that field (for example `totals`) would hit a `KeyError`.
- The test mocks `ensure_current` as a no-op, so none of this is exercised.

**[P3] A leaving car moving backward can still get a turn**
`Source/Seoul/Public/StreetFlow.h:~429`, `Source/Seoul/Private/MetroFlow.inl` (`clearMotorTurn`)

- `agreedExit` now uses `abs(leaving.speed)<=1.25`, so a leaving motor reversing at up to 1.25 m/s still qualifies.
- `clearMotorTurn` checks `easeBack` and the other car's speed, but never `motor.speed`. Its sweep only covers the forward path.
- The test only covers -2 m/s. Requiring `motor.speed>=-.01` would close this.

**[P3] The Sinnae taper rule is broad and does not record its shift**
`Source/Seoul/Public/PilotLane.inl:268-302`

- `taperInCut` matches any graded, signal-free, straight 6→4 seam, not just Sinnae 1 Bridge.
- That branch moves `points[l]` and then `continue`s without updating `adjust[l]`. A nearby enclosure or lip seam could shift the same samples a second time.

**[P3] Dongnam build does not check that the parallel stage ran first**
`Tools/pilot_dongnam.py:build`, `Tools/pilot_width_records.py:before_dongnam`

- `before_dongnam` reads `book['parallel']['national']`.
- `pilot_dongnam.build` never checks that `'parallel'` is in `book`. Running it out of order fails inside `staged` with a `KeyError` instead of a clear message.

**[P3] Walk-clock evidence is fragile**
`Tools/pilot_walk_clocks.py:sources`, `Tools/pilot_controls.py:~516`

- `sources()` hashes `StreetFlow.h`. Any edit to that file, even a comment, invalidates `WalkClocks.json`. `inspect_signal_approach` and `inspect_markings` then raise until someone regenerates it from a game test log.
- `ledger[approach]` raises a bare `KeyError` if a clock's edge has no hold entry.

**[P3] Test gaps**
- `Tests/pilot_surfaces.py`: `REVIEWED` gained 370549, 370553 and 370584, but `ARMS` and the expected set leave them out. The new 13.8 m span override in `reviewed_arms` and its `ValueError` path are never exercised.
- `Tools/pilot_coverage.py:select`: the `district=outside` filter only works if `district_key('outside')` returns `'outside'`. If it returns something falsy, the filter matches everything. No test covers this.

**[P3] Drive timeout cut with no explanation**
`Tools/seoul_agent.py:348`: the default `--timeout` drops from 14400 s to 5400 s. Long drives that passed before may now time out.
````

### Assessment

A controlled, unassigned crossing can now initiate the hold only if the vehicle approaches its painted width on the correct heading and has yet to enter it. The earlier stop cross-check only considered 45 approaches with comparable references. The new whole-graph check finds 244 one-way geometric candidates. Existing evidence takes precedence at 90. It tests the actual vehicle clearance in every lane selector for all 154 remaining cases. The taper is restricted to the two directions of the verified Sinnae seam and records its shift. Reverse motion, build order, Dongnam spans and the outside filter have regression tests.

The original cache already rejected any replacement through its file version check. It now also drops the cached observations, retains the arrival counts and has a real replacement test. The command line allows up to four hours for a slow rendered trip. That limit does not change the watchdog on active commands. A malformed crossing archive blocks startup. It now names the failing data layer. Both the writer and loader validate the original snapshot and geometry. The clock ledger keeps the source fingerprint deliberately. A single --capture operation recompiles the matching code and refreshes the ledger.

## Review O · Claude Opus 5.5

### CLAUDE CODE SAYS (review)

````tool-output
**[P2] `Tests/pilot_protocol.py:165` expects the wrong method for site 16681, so the protocol test will likely fail.**
- `pilot_gates.cpp` emits site 16681 from the registered-additions loop (`j+n==16681`), with prior `-3`.
- `pilot_walk_clocks.build` therefore classifies it as `'crosswalk'`.
- `assemble` explicitly rejects `'district pin'` for any `site>=prior`.
- The loop still asserts `clock['method']==('divided' if site==11278 else 'district pin')`. For `(375542,16681)` this fails, assuming `inspect_markings` returns the `WalkClocks.json` method. If it does, `pilot_controls` could be making the same `'district pin'` assumption elsewhere.
- Fix: expect `'crosswalk'` for 16681, and check that any consumer of `pedestrian_clock['method']` handles the new value.

**[P3] `MetroCrossing.inl:140-145` / `MetroTraffic.inl:552` – the `ourStripe` wiring is untested.**
- `atUnboundStripe` and the `afterLine(...,ourStripe)` overload are covered in `pilot_gates.cpp`.
- Nothing covers `stopBeforeStripes` itself:
  - The flag should only be set for the limiting junction when `gap<=.60`.
  - It should be cleared on an equal-gap tie.
  - It should stay false when `governing` resolves to a bound clock.
- In the tie branch, `*ourStripe=false` only runs when `governing` is non-null. A caller passing only `ourStripe` would keep a stale `true` from an earlier stripe. Current callers pass both, so this is latent, but the API makes the misuse easy.

**[P3] `Tools/pilot_walk_sites.py` and `Tools/pilot_walk_clocks.py` – no Python tests for the new 876-link path.**
- No test covers the round trip of `paired()` → `links()`, i.e. that the `<4i6f` layout matches `WalkAssignment::read`.
- The new rejection branches in `assemble` are also untested:
  - `'Unconfirmed crosswalk and vehicle hold'`
  - `'Multiple holds for edge'`
  - `'Missing same-record crosswalk matches'`
  - `'district pin'` at `site>=prior`
- Today only the hard-coded totals `(1517,55,1189)` and `remaining==876` catch drift. A wrong record/edge pairing that keeps the same counts would get through.
- `paired()` also skips checks that C++ `bind()` enforces:
  - `activeLink`
  - `nodes[link.b].signal==group`
  - excluded flags `2|covered|graded`
  - stop-bar mark equal to `firstCrossbar-source`
- So a Python-valid pack can still make `readZebras` refuse all crossings at game startup. That fails closed, but you only find out in Unreal unless `--capture` is run. Mirroring those checks in `paired()` would surface the problem at pack time.
````

### Assessment

The registered crossing at site 16681 now has a specific protocol expectation for district record 06-0000038021, group 3573 and phase 0. The game and unit test use the same structure to choose the closest active crossing. Tests cover equal-distance conflicts, replacement of a bound by an unbound crossing and the reverse. Tests read all 876 binary records, replay their joins, and reject wrong, missing and duplicate assignments. The builder also verifies graph endpoints, signal groups, source IDs, road levels and matching approach holds before publishing.

## Review P · Claude Opus 5.5

### CLAUDE CODE SAYS (review)

````tool-output
# Review findings

**[P2] Key-name mismatch between the flag producer and `attach` will likely raise on every flagged sample.** In `Tools/pilot_stripes.py` (the `measurements` exceptions dict), each flag row is written with `east=` and `south=`. `Tools/pilot_direction_checks.py` (`attach`) reads `v['east_m']` and `v['south_m']`.

- Unless the `Checks` loader renames these columns (not shown in the diff), any survey with national flags hits a `KeyError`. Because the call is made in `Tools/pilot_street_records.py` during `Checks` construction, this breaks `inspect_lane_checks`.
- If the flags are loaded from `StreetExceptions.csv` as strings, `v['edge']!=k` and `gap-v['beyond_m']` also fail. The first raises a false "Unknown or duplicated" error; the second is a `TypeError`.
- Fix: confirm the loader's key names and types. Add a round-trip test from `measurements(..., national=...)` through `Checks`. No test in the diff exercises `attach` at all.

**[P2] A stale `DirectionChecks.json` blocks normal reruns.** `Tools/pilot_stripes.py` writes `DirectionChecks.json` only when `--national` is passed. It never removes an existing copy.

- `attach` raises `'Unbound direction observations'` when `'directions'` is missing from the metadata but the file exists on disk.
- So re-running `measurements` without `--national` after any national run makes lane checks unloadable until someone deletes the file by hand.
- Fix: delete or overwrite the file in the non-national path, or stage it together with `StreetChecks.json`.

**[P2] The direction comparison only counts sections where the sources already agree, so its agreement rate can be misread.** Both `DirectionSurvey.__init__` and `attach` in `Tools/pilot_direction_checks.py` drop any section unless `l<divider<h`, meaning the painted divider must lie between the two national directions.

- Sections where paint and ITS disagree on the divider side are silently excluded. They don't appear in `paired_its`, `compared_sections` or `flags`.
- `divider_within_75cm/paired_its` is therefore biased upward. It will look like independent confirmation of the paint.
- The new `seoul_agent.py` tool description ("against matched paint and paired national road links") reinforces that reading. It also applies even when `meta` has no `directions` block.
- Fix: count the excluded or disagreeing sections and expose them. Alternatively, state the exclusion in `SCOPE`.

**[P3] `previous()` does not fully undo the Uicheon revision.** `Tools/pilot_uicheon_records.py` (`previous`) rolls back `sections`, `links` and `selected`. It leaves `bases[CURRENT['basis']]`, `after_sha` (now the post-Uicheon hash) and the `uicheon` key in `prior`.

- `build` in `Tools/pilot_uicheon.py` sets all of these.
- If `before_dongnam` or `original_widths` checks `bases` against `selected`, or reads `after_sha`, the reconstructed post-Dongnam book is not the original.
- Fix: restore those fields symmetrically.

**[P3] `validate_graph` silently tolerates duplicate holds per edge.** In `Tools/pilot_walk_sites.py`, `holds={r[0]:r ...}` keeps only the last `PilotCrossbars.bin` record for each edge.

- A conflicting second hold on the same edge is never seen, which is the case the clocks code treats as "Multiple holds".
- `validate_graph` also has no test. `Tests/pilot_walk_data.py` regenerates `links(...)` without calling it.

**[P3] Missing tests.**
- `pilot_direction_checks.py`: no tests for `DirectionSurvey`, `compare`, or any of `attach`'s rejection paths.
- `LaneFixture.h`: the Uicheon corruption loop flips only header and link-id bytes (0, 8, 52, 64, 112). It never flips arc endpoints (for example 56 or 60), so it doesn't show that an altered `a`/`b` is rejected. The `PilotSections.inl` Uicheon branch checks only `k` against `ids[j]`.
- Given that tests run only in the Unreal game, the new Python checks (`pilot_walk_data.py`, the additions to `pilot_protocol.py`) won't run in that harness. Their protection depends on someone running them separately.

The C++ `StripeHold::Limit` refactor (`StreetFlow.h`, `MetroCrossing.inl`, `MetroTraffic.inl`) behaves the same as the old inline logic, and the tie and threshold cases in `pilot_gates.cpp` match it. The `PilotUicheon.bin` load order matches between `MetroSurvey.inl` and `LaneFixture.h`.
````

### Assessment

The street reader already converts east and south to numbers with metre suffixes and decodes the edge and offset. A new round-trip test feeds a synthetic road through the measurement writer, the national geometry index and the agent reader. It checks both sides, duplicates, changed data and a deliberately inconsistent divider. Rebuilding without the national layer now clears the obsolete generated comparison. The comparison includes dividers outside the pair, with separate counts of samples and sections and explicit geometric selection criteria. A midpoint remains an estimate.

The common C++ reader already matches both endpoints against the road graph. Tests now corrupt every endpoint and id in the six-link Uicheon section. Restoring the previous book also restores its basis counts, previous digest and keys. The graph builder rejects duplicate holds. A fixture exercises duplicate, stale and grade-separated approaches, and the full city check ran separately against the matching graph. Python tests run outside Unreal.
