# Bridge, crossing, intersection and traffic checks

The reviewer received screened code diffs without city files, credentials, imagery, game sessions or runtime logs. The outside comments concern earlier revisions. Each response is followed by an assessment against the local implementation and data. Location and line numbers may have changed.

## Incomplete review G · Opus requested, model identity unavailable in retained output

### CLAUDE CODE SAYS (review)

````tool-output
# Review: Seoul driving tools diff (bridge layers, bank fit, queue bars, junction holds, narrow streets, margins)

All findings below come from reading the diff alone. Line numbers are approximate where a hunk doesn't pin them down. Items marked **[verify]** depend on code the diff doesn't show.

---

## High severity

### 1. The bridge-layer solver can write a `PilotLayers.bin` that the runtime rejects, and the whole level then fails to load

`loadLevels()` returns `false` if `loadStacks` rejects anything (`MetroConnections.inl:110-111`). The Python builder applies looser checks than the C++ loader in several places.

**a. Clearance tolerance**
- C++ rejects any reviewed pair with `top-bottom<6.096` and no tolerance (`PilotLayers.inl:69`).
- `pilot_layer_records.verify` also requires `model_m>=6.096`.
- `pilot_layers.build` only requires `gaps[P.targets] >= TARGET-.003` (~`pilot_layers.py:279`).
- The LP minimises cost, so target gaps will usually sit exactly at `TARGET` (the `below` slack costs 5e4).
- Then `fit` zeroes any node delta with `|delta|<.001` (~`:262`). Heights are also cast to f32, and `t`/`s` are packed as f32. Each of these can move a gap slightly below 6.096.
- If `GOAL == 6.096` [verify], a meaningful share of pairs will fail at runtime.

**b. Pair check in the verifier**
- `pilot_layer_records.py:26` requires `model_m+.004 >= min(before_m, 6.1)`.
- The solver only guarantees `>= min(gap, TARGET)-.003`.
- A pair with `before_m>=6.1` can legally be lowered to about 6.093, which fails this check.

**c. Guro wing heights**
- C++ requires wing (non-deck) links to change by between 0 and +7.01 m (`PilotLayers.inl:36`).
- The LP bounds a wing node to `[0,7]` only when `air<.015`. Otherwise it uses `[max(-12, 1.6-air), 9]`.
- So an elevated wing node can be lowered, or raised by up to 9 m, and the runtime will reject it.

**d. Drops below −12 m**
- C++ allows a drop of more than 12 m only on three hard-coded ways (`:35`).
- The LP allows down to −19 m on any node where `egress` holds, i.e. any node inside the shelf.

**Fix:**
- Solve against `TARGET + ε` (for example +0.01 m), apply the delta zeroing before the final feasibility check, and check with zero negative tolerance.
- Better still, port `loadStacks`'s checks into `pilot_layer_records.verify` and call it from `build()` before writing. Then any mismatch fails offline rather than on a player's machine.

### 2. `loadStacks` may not bind both directions of a two-way bridge **[verify]**

- C++ requires every altered link to own at least one unique tile key: `spans.emplace(key,k)` must be unique, and `for(int k:altered) if(flags[k]!=2) return false`.
- Python's `self.single=(a<b)|oneway` shows that two-way roads are two directed links, and both end up in `P.affected`.
- `deckKey` maps each render segment to a single signed edge.
- If `tile_spans` returns one binding per render segment, the twin direction is never marked `2`, and the file is rejected.
- Nothing in the diff (and no test) exercises `loadStacks` against the real `PilotLayers.bin`.

**Fix:** add a `pilot_flow`/`pilot_gates` check that loads the shipped `PilotLayers.bin`. Also confirm that `tile_spans` guarantees coverage of twin links.

### 3. Split-junction holds can deadlock or stop-start vehicles that are already inside the box

`MetroFlow.inl` ~435-455, `StreetFlow.h` `JunctionWindow::observe`:

- `observe` can set both `occupied` (an earlier stop of group G that the vehicle has passed) and `entry` (a later stop of the same group G). This is exactly the split-junction case the comment describes.
- Two vehicles both inside the box on different phases can each hold the other at their second bar.
- The `stoppedFor>3.` escape releases both after 3 s. They then move, `stationary` resets, and on the next 0.145 s tick they are held again. The result is a stop-go oscillation inside the intersection.
- This contradicts the stated intent: "A driver who has already crossed cannot stop across the next stream."

**Fix:** in `observe`, or before `holdForCrossTraffic`, skip any `entry` whose `group == occupied.group`. A vehicle already occupying the group's box should never be held at a later bar of the same group.

### 4. Non-atomic publishing leaves the pipeline in a state where it cannot be rerun

- **`pilot_narrow.apply`** (~163-176) writes `METRO/PilotLanes.bin`, `NarrowStreets.json` and `Restriping.json`, and only then calls `verify(OUTPUT)`.
  - `verify` adds checks the generator doesn't enforce, e.g. `r['width_m']<9.` and `paired<5 or paired<.28*total`.
  - On failure the binary and JSON files are already overwritten.
  - A rerun is then refused by `'width_review' in doc` / `sha(src)!=doc['after_sha']` (if `prior` is the output tree).
- **`pilot_margins.publish`** writes `METRO/PilotAlignment.bin` before the duplicate-junction check and before `StreetAlignment.json` is updated.
  - A raise at that point leaves the binary and the survey inconsistent.
  - The next run fails `survey['sha256']!=sha(baseline)`.

**Fix:**
- Build everything in memory.
- Run verification against temp files.
- Then `os.replace` all outputs together.
- Move the `width_m>=9` and paired-count rules into the generator.

---

## Medium severity

### 5. Missing optional artifacts now crash validation and signing (backward/package compatibility)

- `pilot_survey.signature()` lists `PilotLayers.bin` unconditionally. Other files in that list are guarded by `.exists()`, so `sha` on a missing file raises.
- `verify_lanes` calls `verify_layers` unconditionally. That function reads `BridgePairs.json` and `PilotLayers.bin` directly.
- `lane_rows` calls `verify_widths(data)` unconditionally. That needs `NarrowStreets.json` and `book['width_review']`, and raises `'Missing through lane checks'` when no sections exist.
- `pilot_controls.load_markings`, by contrast, treats `NarrowStreets.json` as optional.
- `pilot_street_records.updates` always calls `verify_margins`. That raises `'Incomplete margin update'` (or a `KeyError` on `margin_nodes`) for any dataset built before margins existed.
- At runtime, `loadLevels` now hard-requires `PilotLayers.bin`. Older content packages will no longer load.

**Fix:** decide explicitly whether each new file is required.
- If required, fail early with a clear message and bump a content version.
- If optional, guard every consumer consistently.

### 6. `queueBar` changes runtime stop positions with no held-out validation

- `pilot_gates.py` still computes `baseline_m` with the `basicBar` formula. The held-out error statistics therefore compare estimates and paint against the old baseline, not the new runtime `queueBar` (`CityConnections.inl` ~344-367).
- The constants (3.42, 4.98, 14.5, 29, the angle window) have only point checks on two edges.
- This matters because `queueBar` can push the bar back by up to about 24 m.

**Fix:** mirror `queueBar` in Python and report its error on painted approaches that satisfy its geometric filter. Also surface the runtime value in the `signal.setback_m` evidence, which today shows the Python estimate rather than what the game uses.

### 7. Courtesy and merge gaps skip the remaining pairwise checks

`MetroFlow.inl` ~462-484:
- Both `waitingToMerge(...)` and the driver courtesy branch `continue` after setting a hold.
- That skips `adjacentSwing` and the later conflict logic for that `(j,k)` pair, including whatever would make the *waiting* party yield.
- The comment says "The waiting driver still observes the actual car", but that now depends entirely on the physical guards elsewhere.
- `waitingToMerge` also doesn't check that `motor.waitFor-1 == secondSlot`. A vehicle waiting on something unrelated can still force a gap.

**Fix:**
- Apply the gap hold, then fall through rather than `continue`.
- Gate on `traffic[prioritySlot].waitFor-1==secondSlot`.

### 8. `pilotStatus==TEXT("yielding")` couples traffic logic to a UI string

`MetroFlow.inl:366`: if the status text is renamed or localised, courtesy silently stops working. Use an enum or state flag instead.

### 9. Human-mode driver is invisible to cross-phase protection

- `openings[driverSlot]` is only observed when `routing() && pilotMode==Route`.
- In Human mode, AI vehicles will not hold for the player clearing a split junction.
- If this is intended, add a comment. Otherwise derive `occupied` from the player's position relative to `net.lights`.

### 10. `or None` erases valid zero values

`pilot_controls.py` ~466-469: `group=road.get('signal_group') or None` turns signal group `0` into `None`, and does the same to a `0.0` setback. The C++ treats `group>=0` as valid.

**Fix:** use `road.get(...)` and convert only missing keys.

### 11. Uninitialised attributes in `StreetEvidence`

- `self.openings` is only set by `load_advice()`. It is read at ~263, guarded only by the `self.part is None` initialisation path. If `part` is populated another way, this raises `AttributeError`.
- `self.widths` likewise only exists after `load_markings()`.
- **Fix:** initialise both in `__init__`.

### 12. Empty or degenerate cases crash with unhelpful errors in `pilot_layers.build`

- A target pair with no `deck_squares` sample makes `min(samples)` raise on an empty sequence. This can happen when every same-way neighbour hits `abs(det)<.27` or the `fi`/`fj` window.
- Zero targets makes `min(s for … in width)` raise.
- `pilot_margins.publish` with zero accepted items makes `test[:,1]` raise `IndexError`.

**Fix:** check for these explicitly with meaningful messages. Per-target zero samples should raise, since the runtime and the verifier both require `samples>0`.

### 13. `controlledApproaches.clear()` may wipe other writers **[verify]**

`CityConnections.inl:301`: this is correct if `loadBars` is the only producer of `controlledApproaches`. If any loader (for example pockets) appends to it before `loadBars`, those entries are now lost.

### 14. Embankment applies to every terrain query in the box, not just roads

- `bankFit` lowers `joinTerrain` everywhere inside the Hangang rectangle: spawns, pedestrians, landings and props.
- The Python "only five ways" check only samples road footprints.
- **[verify]** Is the visual terrain mesh lowered the same way? If not, cars will drive below visible ground.
- Separately, the shelf constants now exist in three copies (`RoadLevels.h`, `pilot_layers.py`, `pilot_levels.py`). Move the Python copies into one module and add a parity test against the C++.

---

## Low severity / maintainability

- **`pilot_rules.py`:** `left_bytes` and `channel_bytes` are not defined in the visible diff. Confirm they exist on every path, including `bootstrap=True`, or this raises `NameError`. **[verify]**
- **`lane_rows` width check:** it requires `Evidence.csv` `width_m==6.4` and `LaneAudit.csv` `lane_basis==BASIS` for the narrowed edges. `pilot_narrow` updates neither CSV. Confirm another step regenerates them. **[verify]**
- **`waitOutsideBend` reach:** it now sums *full* diagonals rather than half-diagonals. That roughly doubles the scan length and the `gap()` calls per pair on every reservation tick, and it can produce an earlier hold point than intended.
- **`entersPastStop`:** the `ahead>39` cutoff assumes `barDistance+4.98 < 39`. A registered setback over 34 m would be missed. The 4.98 constant is also duplicated with `queueBar`.
- **`leaveGap` array bounds:** it indexes `future[1..9]`/`axis[1..9]`. Confirm that `Intent` arrays always hold at least 10 entries. **[verify]**
- **`limited()` in `pilot_margins`:** it stops after 54 iterations without checking that the 6.6% adjacent-shift constraint holds. `check_site` doesn't verify it either, even though `margin_method` documents it.
- **`check_site` tolerance:** `math.dist(after,predicted)>.0016` is close to the f32 rounding of coordinates above 8192 m (ulp about 0.001). Consider .003.
- **Resource use:** `np.load(profile)` opens the NPZ up to 80 times in `crosscheck`, and the handle is never closed. The local variable `d` also shadows it.
- **Reproducibility:** `pilot_layers` relies on behaviour from shapely ≥2 and on HiGHS, and the LP is degenerate (zero-cost node variables). Different scipy versions can produce different heights, and therefore a different signature. Pin versions in the tool requirements, or add a small tie-break cost on `|delta|` (the `q` term exists, but cost ties remain).
- **Hard-coded identifiers:** OSM way IDs (Guro, Hangang, the riverbank `affected` set), test edge IDs, and an exact set-equality check will break on any OSM refresh. Keep them, but centralise them with comments.
- **C++20 lambda:** `[&]<class T>(T& v)` is C++20. Confirm the standalone `Tests/` build flags use C++20.
- **`select_starts`:** now keeps a single record per `via[0]`, so `turn_advice`'s `alternatives` key is misleading.

---

## Missing tests

- `loadStacks`: the real file loads; truncated or corrupted header, NaN, out-of-range values, and double load are all rejected; a twin-direction link is bound.
- `embankment`/`joinTerrain` parity with Python `shelf`.
- `JunctionWindow::observe`, especially a vehicle that is both occupied and has an entry in the same group.
- Queue-courtesy and `waitingToMerge` integration. These are currently untested outside Unreal.
- Python round trips: `pilot_layers` output → `pilot_layer_records.verify` → a Python port of the C++ checks; `pilot_narrow` → `verify_widths`; `pilot_margins` → `verify_margins`.
- Rejection paths in the gates `reciprocal` validation.

---

## Conclusion

**Not ready to merge as-is.** The blocking issues are:

1. The solver and runtime disagree on validation (#1, and possibly #2). This can stop the level from loading.
2. The same-group hold logic can deadlock or oscillate vehicles inside split junctions (#3).
3. Non-atomic publishing in `pilot_narrow` and `pilot_margins` (#4) can leave the pipeline unable to rerun.

After those, sort out the required-versus-optional status of the new artifacts (#5) and add held-out validation for `queueBar` (#6). The remaining items are lower-risk cleanups.
CLAUDE_CODE_ERROR: missing severity or explicit no-findings conclusion; missing outside coverage
````

### Assessment

The runner rejected this reply because it did not contain one of its severity markers. It is included for traceability, with no successful review credit. I checked the bridge profiles, fallback queue positions, cross-phase holds, driver takeover, validation and publication issues it raised. Existing and new fixtures test failed data loads and route choice. Geometric comparisons remain estimates wherever an independently surveyed line is unavailable.

## Incomplete review H · Opus requested, model identity unavailable in retained output

### CLAUDE CODE SAYS (review)

````tool-output
# Review: Seoul pilot tools diff (stop lines, yielding, bridges, publication)

I reviewed only the supplied diff. Findings marked **[Conditional]** depend on code that is not in the diff. Severity runs from high to low.

---

## High

### 1. A pedestrian hold now masks a red light in `holdCoach`, and possibly in the pilot

- **`MetroBus.inl` (definite):** `holdCoach(d,-2)` now runs before the red/amber check. `holdCoach` only updates when `gap<limit` (strict).
  - At a red light where `waitAtStripe` also fires, the red hold uses the same `d`, so it cannot replace the pedestrian hold.
  - `coachBlock` stays `-2` (pedestrian) instead of `-4` (red).
  - Any logic keyed on `coachBlock==-4` will misclassify the bus at that red light, such as release cycles, wait accounting or telemetry.
- **`MetroPilotLive.inl` (`pilotSense`) [Conditional on `v.limit` keeping the first cause on ties]:** the `Person` limit at `distance-2.52` is registered before the `Signal` limit at the same distance.
  - The cause then becomes `Person`, so `pilotYielding=true` and the status is `"yielding"` at a red light.
  - That enables `testCrawl` after 7.5 s, `requestTurningRoom`, `releaseDriverCycle` and queue courtesy, none of which should run at a red.
  - It also miscounts `pilotTrafficStops` and `pilotQueueStops`.
- **Fix:** evaluate the signal hold first, or make ties prefer `Signal`/`-4`. Add a test with a red light and a closed crosswalk at the same bar that checks the reported cause.

### 2. `waitAtStripe` has no stopping-feasibility check

- `waitAtStripe` moves the hold up to 9.5 m closer than the crosswalk limit. It never checks whether the vehicle can still stop there.
- When a pedestrian appears while a car is at 10 m/s and `toBar` is about 1 m, traffic gets `hardGap` of about 0. That forces an emergency stop or an overrun, followed by a release on the next tick once `toBar<-.05`.
- A stop that was comfortable at the crosswalk becomes infeasible at the bar. This contradicts the stated intent ("while that is still possible").
- **Fix:** only pull back to the bar when `toBar >= v²/(2·a_comfort)` (or reuse the amber `mustStop` logic). Otherwise keep `pedestrianLimit`. Test at speed, not only at static distances.

### 3. Float32 rounding can make `check_for_engine` reject valid bridge builds (`pilot_layers.py`)

- `changed=np.flatnonzero(P.z!=fitted)` compares against the float64 LP output, but `result[changed]` is cast to `<f4`.
- LP noise smaller than the float32 resolution (common with HiGHS, for example 1e-10 on pinned vertices) gives `changed` entries whose stored shift is exactly 0.
- `check_for_engine` then raises `'Invalid crossing vertex'` (`shift[changed]==0`). The `affected`/`actual` comparison can also raise `'Missing incident edge'`, because `P.affected` was computed before the cast.
- **Fix:** cast first (`f=fitted.astype('<f4'); changed=np.flatnonzero(P.z!=f)`), then recompute `affected` from the cast result.

### 4. The `inspect_bridges` protocol tests depend on agent wiring that is not in the diff **[Conditional]**

- `bridge_checks` is new in `pilot_controls.py`, but `seoul_agent.py` (`TOOLS`, `validate`, `Service`) does not appear as modified.
- If `inspect_bridges` is not registered, every positive `service.call('inspect_bridges',…)` fails.
- The negative case `('inspect_bridges',dict(edge=-1))` passes vacuously, because unknown commands also raise `ValueError` (see `('other',{})`).
- `reject_invalid_measurements` has the same problem: it relies on `pilot_traffic.assessment` raising name-specific errors and on `RouteArchive.verified`/`.version`/`verify()`. Neither `pilot_traffic.py` nor `pilot_client.py` is in the diff.
- **Fix:** include the wiring. Make negative tests check the message, for example `'edge' in str(exc)`, so they fail for unknown-tool errors.

---

## Medium

### 5. `staged()` hardlinks dependencies, so a write in the staging area changes live files (`pilot_publish.py`)

- `snapshot()` uses `os.link` for dependencies, so `ref/'CurrentLines.csv'` and similar files share an inode with the live file.
- Any writer or validator inside the `with` block that opens a dependency with `'w'` truncates and rewrites the live file, before validation and without rollback. This defeats the staging guarantee.
- **Fix:** copy dependencies with `shutil.copyfile` (backups can stay hardlinked), or `chmod` the snapshots read-only.
- **[Conditional]** Staged validators that resolve sibling paths will hit `FileNotFoundError` and block every publication. Examples: `data/'Report.json'`, `data.parent/'Field/…'`, or Metro binaries other than the staged one through `data.parents[1]/'Content/Metro'`. Check `pilot_narrow.verify(data)` and `pilot_margin_records.verify(data,survey)` against what is actually staged.
- **Crash consistency:** a hard kill between `os.replace` calls leaves mixed live files. SHA cross-checks catch this later, so it fails loudly rather than silently. Document it, or write a marker or journal file.

### 6. The `pilot_gates` publication does not run its own validator

- `pilot_margins`, `pilot_narrow` and `pilot_layers` validate inside `staged()`. `pilot_gates.build` does not call `verify_gates`/`verify_ink` before replacing `PilotBars.bin`, `LaneEnds.json` and `StopLines.json`.
- So a missing stripe in the engine tiles, or a `confirmed` count mismatch, is only found later in `pilot_results`, after live files were replaced.
- **Fix:** call `verify_gates(data,metro)` inside the block. This also needs `Field/Streets.json` reachable from the staged layout, or an explicit path parameter.

### 7. `verify_ink` compares exact 3-decimal rounding between float32 tiles and float64 cache

- `round(a,3)` on float32 tile coordinates is compared with endpoints rounded from `<f8` segments. At coordinate magnitudes of a few thousand metres, float32 spacing is about 2.4e-4 to 9.8e-4. Values near a .0005 boundary can round differently.
- The result is a spurious `'Missing stop line in engine tiles'`. Whether it happens depends on whether `marks` came from float32 data originally.
- **Fix:** match by mark id, then compare endpoints with a tolerance (for example 2e-3 m).

### 8. Two extended candidates can claim the same T-Data lane and abort the build (`pilot_gate_wide.extend`)

- `linked` is built from `found` only and never updated as `selected` grows. Two extended candidates can share a `(site, lane)` pair.
- Both are accepted, and `encode_gates` then raises `'Invalid T-Data approach'` on its `seen` check. That breaks the whole build instead of skipping one.
- **Fix:** add each selected candidate's `(site, lane)` pairs to `linked`, with a deterministic tie-break such as the smallest `axis_gap` or `register`.
- **[Conditional]** `owners` is keyed by `a058_row`, while `evidence['mark']` is a tile `shape` id. If these are different id spaces, the competing-signal check never sees conflicts with original paint.

### 9. Removing the merge and courtesy `continue`s may bring back mutual holds (`MetroFlow.inl`) **[Conditional]**

- Before, after `waitingToMerge` or queue courtesy granted a gap, the pair skipped the remaining pairwise tests. Now execution falls through to the `k<driverSlot…` swing and reservation checks.
- If those checks hold `prioritySlot` against `secondSlot`'s body, neither vehicle moves, which is the 12 s standoff this code was meant to break. A later `grants[j].set` can also overwrite the courtesy grant.
- **Fix:** add a simulation test of a blocked merge that runs more than 12 s and asserts that the priority vehicle actually departs.

### 10. `pilotYielding` duplicates `pilotStatus` without a single writer

- Before, the flag was derived from status. Now it is set at four sites. Any other `pilotStatus=` assignment that keeps `PilotMode::Route` (stuck, off-route, arrival) can leave `pilotYielding` stale.
- **Fix:** use a single setter (`setPilotStatus(why, yielding)`), or derive the flag from a cause enum.

### 11. `bridge_checks` is not tied to the report's evidence (replay)

- It calls `verify(self.data)` with `inputs=None`, so `BridgePairs.json` and `PilotLayers.bin` are checked against each other but not against the archived report hashes. `pilot_map` does pass `stats['inputs']`.
- A rebuilt bridge set will be served next to an older drive report.
- **Fix:** pass the archive's inputs.
- The `_bridges` cache also never invalidates when the archive version changes. Today `archive.verify()` only runs on the first call.

### 12. The `signature()` hard requirement can deadlock fresh builds **[Conditional]**

- It now raises unless 25 files exist. These include `BarMethods.csv` and `BarCheck.csv` (written by the `pilot_plan` test binary), `Tangents.json` and `Clearance.json`.
- If any tool that produces one of these imports `signature()` (for example `pilot_levels`), a clean checkout cannot bootstrap.
- `bar_methods` also requires `BarMethods.csv` to match the report hash exactly. `pilot_plan models` (no `p.read()`) and `pilot_plan bars` (after `p.read()`) both write it. If `read()` touches `net`, the two commands give different hashes.
- **Fix:** document the build order, or allow a bootstrap mode. Make `models` call `p.read()` if `bars` does.

---

## Lower

13. **Validation loosened for original paint.** `loadBars` now accepts any `mark>=0` (original A058 paint) up to 42 m instead of 34 m. Only supplemental entries needed the wider range. Keep 34.001 for original marks, or tie the 42 m limit to a supplement flag.

14. **Constants duplicated across C++ and Python.** The limits 42/45/46 appear as literals in `pilot_gates`, `pilot_gate_wide`, `encode_gates` and `bar_methods`, while C++ uses `maxHoldMetres`. Export one constant, or add a check that `max(setback) <= maxHoldMetres`.

15. **Stale corridor records pass validation.** `pilot_corridor_records` accepts `item.get('osm_lanes')` equal to `None`, so records without the new field pass silently. Require `'osm_lanes' in item`.

16. **Holdout claim.** The `reliable()` thresholds (0.24/0.15/42 m) and the edge-specific test assertions look tuned on the same painted overlap cohort used for the "held out" calibration. The reported `extended` median and p95 are then in-sample. Either freeze the thresholds and evaluate on a disjoint region or tile split, or state in `method` that the statistics are not an independent holdout.

17. **`pilot_bars` scratch runs break the real pipeline.** A scratch run (`out=…`) still overwrites `cache/stop_ink.npz`, so the next real `pilot_gates` run fails on the digest mismatch. Write the cache only when `out is None`, or key it by output.

18. **`inspect_markings` hard-fails per edge.** It raises `'Inconsistent approach'` whenever the road CSV's `signal_group` and `BarMethods.csv` disagree. It also changes `group` from a string to an int in the response, which matters for protocol clients.

19. **Possible undefined names [Conditional].**
    - `hashlib`, `load` and `sha` are used in `pilot_gate_records`.
    - `math` is used in `pilot_controls.bridge_checks`.
    - `spans` is passed to `check_for_engine` before the hidden lines where it may be defined.
    - `deltas` is used in `pilot_gates.build`.

    Confirm each is imported or defined before use.

20. **`insideByPosition` also covers `Hold` and `Pedals` modes, not only human driving.**
    - It uses a ±8 m lateral band around `net.lights[group].p` and an along-track window of −7.5 to `length`+6. A human driver on a parallel service road or the near corner could be treated as inside the box. The deck question is deferred to `holdForCrossTraffic`.
    - The tests cover only the centre case and one 19 m lateral offset. Add boundary cases: along −7.6 and +6.1, lateral 7.9 and 8.1.

---

## Missing tests (summary)

- A red light combined with a crosswalk hold, checking the cause and `coachBlock`.
- `waitAtStripe` triggered at speed, checking deceleration stays within bounds.
- `staged()`:
  - rollback when a later `os.replace` fails;
  - live files left untouched when the validator raises;
  - no changes to dependencies.
- `check_for_engine` with sub-float32 LP noise.
- Rejection branches in `bar_methods` and `verify_ink`.
- `extend` with two candidates on one lane.
- A merge standoff that runs more than 12 s.
CLAUDE_CODE_ERROR: missing severity or explicit no-findings conclusion; missing outside coverage
````

### Assessment

The runner also rejected this reply for missing severity markers. It is not a completed review. I used the suggestions to check red-light precedence, temporary publication, lane ownership, float precision and the integrity of bridge evidence. Rebuilding with copied dependencies prevents a failed staged write from mutating the live source through a hard link.

## Review I · Opus requested, model identity unavailable in retained output

### CLAUDE CODE SAYS (review)

````tool-output
# Review findings

**[P2] The new stripe hold is classed as `Person`, so it turns on yielding behaviour.**
Files: `Source/Seoul/Private/MetroPilotLive.inl:174`, `MetroPilotLive.inl:449-451`, `MetroPilotCrawl.inl:67`, `MetroFlow.inl:263,329,365,381,395`

- The `waitAtStripe` branch in `pilotSense` calls `v.limit(..., Sensors::Person)`.
- `pilotControlTick` maps every stopped, non-`Signal` cause to `setPilotStatus("yielding", true)`. That sets `pilotYielding=true`.
- At a green light with pedestrians still on a crosswalk just past the line, this enables:
  - `testCrawl` after 7.5 s
  - `requestTurningRoom`
  - `releaseDriverCycle`
  - queue courtesy
  - the non-zeroed `player.end`
- Each of these can move or claim space past the stop line. That is the straddle this change is meant to prevent.
- These stops are also counted in `pilotQueueStops` instead of as signal stops, which skews the recorded assessments.
- The new comment in `PilotDriver.h` says courtesy manoeuvres must not start at a signal hold. It only covers equal-distance ties, not this path.
- Fix: use a distinct cause, or map stripe waits to `Signal`, and keep `pilotYielding` false. Add a test for it.

**[P2] `waitAtStripe` has no latch, so a committed stop can be dropped mid-approach.**
Files: `Source/Seoul/Public/StreetFlow.h` (`waitAtStripe`), callers in `MetroTraffic.inl:548`, `MetroBus.inl:478`, `MetroPilotLive.inl:174`

- The test `max(0,toBar) >= v*v/7` is re-run every tick.
- Any vehicle braking harder than about 3.5 m/s² in its final approach fails the test. This includes NPC `hardGap` stops and coach holds.
- When it fails, the hold is released and the vehicle rolls on to `pedestrianLimit`, up to 9.5 m further. That is the original "straddle the line, then leave on red" failure.
- Fix: latch the hold once it is accepted (per vehicle or approach) until the crossing clears or the light changes.

**[P3] `threeLanes()` flips orientation, but `across()` and `at()` do not.**
File: `Source/Seoul/Public/PilotPockets.inl:20-22`

- `threeLanes` samples `at(orientation>0?along:length-along)`, while `across()` uses `at(along)`.
- `MetroDriver.cpp:800,894` pass the same `x` to both.
- With an `orientation==-1` part, which `loadSplits` accepts, the lane count and material registration are mirrored relative to the geometry.
- Current data only emits `orientation=1`, so this is latent. Either use one convention or reject `-1` in `loadSplits`.

**[P3] `PilotSplits.bin` is now required at level load, but `loadSplits` has no C++ test and one fragile check.**
Files: `MetroConnections.inl:120-121`, `PilotPockets.inl` (`loadSplits`)

- Any rejection fails `loadLevels` entirely.
- `cuts!=int(std::ceil(length))+1` recomputes the cut count from the float32 `length`. Python derives `len(shape)` from the double, so a length just above an integer can be rejected.
- Prefer trusting `cuts` and bounding it by `|cuts-ceil(length)-1|<=1`.
- Add a fixture to `Tests/pilot_gates.cpp` or `pilot_plan.cpp` that loads the shipped split. It should assert seam continuity, and exercise `threeLanes` and `across(driving,q<0)`.

**[P3] `pilot_gate_wide.confirmation` reads `v['continuation_m']`, which `infer(broad=True)` never adds.**
File: `Tools/pilot_gate_wide.py:21`

- The broad pass adds `lead=float(before)`, but `extend()` only strips that key and never reads it.
- If the base row lacks `continuation_m`, `pilot_gates.build` raises `KeyError`.
- If the base row has it, `lead` is dead code.
- Confirm which key is intended. `test_lane_ownership` passes `edges=None` and never reaches `confirmation`, so no test covers this.

**[P3] `verify_ink`'s 2 mm tolerance can fail at larger coordinates.**
File: `Tools/pilot_gate_records.py` (`verify_ink`)

- Engine tiles store float32 coordinates and the survey rounds to 1 mm.
- Beyond |32768| m, the float32 step is 3.9 mm. Rounding error can then exceed `.002` and raise a false "Missing stop line".
- The test only uses x≈14684.
- Scale the tolerance to the float32 step, e.g. `max(.002, 1.5*np.spacing(np.float32(a)))`.

**[P3] Misleading tuple unpacking in `describe()`.**
File: `Tools/pilot_split_records.py:131-132`

- `for lo,hi,_ in item['curve']` actually binds `(low, middle)`. So `hi-lo` is the single-lane-side width.
- The result is correct, but the names invite a wrong "fix".
- Rename to `lo,mid,_` and use `mid-lo`.
````

### Assessment

The signal hold now persists once the driver can stop before a crossing. The controller prioritizes the stop bar and remembers which approach it belongs to. The directional split and high-coordinate precision checks include both axes and the native float representation. The continuation field already existed in the complete importer. Single-file omissions in a diff were checked against the project.

## Review J · Claude Opus 5.5

### CLAUDE CODE SAYS (review)

````tool-output
# Review findings

**[P2] Crossbar baseline uses the wrong edge's width, which can block level loading**
`Tools/pilot_crossbars.py` (`sections`, `baseline_m=...np.clip(w*.51+3.,7.,13.)`) vs `Source/Seoul/Public/CityConnections.inl` (`loadCrossbars`, `distance>=basicBar(k)+2.498`).
- In Python, `w` is the width of `crossing_edge` (`k`, the upstream link where the crossing was matched). The runtime checks against `basicBar` of the approach edge.
- The walk-back allows these widths to differ by up to 0.85 m, so the baselines can differ by up to about 0.43 m.
- `compare()` and `encode()` both screen with the Python baseline. A hold can therefore pass the Python checks and still fail the C++ check.
- If that happens, `loadCrossbars` rejects the entire file. `loadLevels` (`MetroConnections.inl`) then returns false and no levels load.
- Fix: compute `baseline_m` from `edges['width'][i]` (the approach edge), not from `w`.

**[P2] Runtime requires `PilotCrossbars.bin`, but the Python checks of it are optional**
`Source/Seoul/Private/MetroConnections.inl`; `Tools/pilot_client.py` (`RouteArchive`); `Tools/pilot_gate_records.py` (`bar_methods`).
- At runtime, a missing or malformed crossbar file now makes `loadLevels` fail outright.
- `pilot_client` and `bar_methods` only run `pilot_crossbar_records.verify` if `CrosswalkHolds.json` exists or the report lists it.
- So a stale or unpaired binary without its JSON ledger loads unverified. A missing JSON is not flagged on the client side; only `pilot_survey.signature` catches it.
- Fix: make the check unconditional wherever `PilotCrossbars.bin` is shipped.

**[P3] `build()` crashes on a hard-coded edge**
`Tools/pilot_crossbars.py` (`build`): `print('Tojeong-ro',rows[154090][...])` sits inside the `staged(...)` publish block.
- If edge 154090 is not among the selected holds, this raises `KeyError` and aborts the publish.
- The tests refer to Tojeong-ro as edge 153722 (`pilot_gates.cpp`) and use edge 222 in `pilot_protocol.py`, so 154090 looks inconsistent with them.
- Fix: use `.get()`, or assert on the edge the tests actually use.

**[P3] The crossing inventory is hashed two different ways**
`Tools/pilot_gates.py` stores `crossings_sha256=digest(CROSSINGS)` (from `pilot_rules`). `Tools/pilot_gate_records.py` (`check_pins`) compares it to `sha(book)` (from `pilot_records`).
- If `digest` and `sha` are not byte-identical functions, every build with pins fails verification.
- `pilot_crossbars.compare` uses `sha(CROSSINGS)` for the same file. Use one function in both places.

**[P3] `check_pins` dereferences `evidence` without a guard**
`Tools/pilot_gate_records.py` (`verify_gates`): `evidence` defaults to `None`. `check_pins` calls `evidence.parent` whenever pins exist, which raises `AttributeError`. It also runs before `verify_ink`, so any `None` handling in `verify_ink` never gets a chance to apply.

**[P3] `struct` may not be imported**
`Tools/pilot_curb_records.py` and `Tools/pilot_split_records.py` now call `struct.pack/unpack`. The diff adds no `import struct` to either file. Please confirm it is already imported, or these paths raise `NameError`.

**[P3] Missing tests**
- `loadCrossbars` has no rejection-path tests. Untested cases include bad magic, a size mismatch, out-of-order edges, a duplicate record, a way/prior mismatch, overlap with an existing `stopBars` entry, and the width-baseline boundary from the first finding.
- Nothing exercises how `StripeHold` is wired into `MetroTraffic.inl` (the else-if after red/amber, and `m.waitFor=-2` feeding `preservePassage`).
- Nothing exercises the driver queue-courtesy release in `MetroFlow.inl` (`driverWaiting>4.2 && pilotYielding && stackedBehind`). That release is the deadlock fix, and it is only covered through the unit predicate `stackedBehind`.
````

### Assessment

The crossing baseline now uses the final approach width, even when a crossing falls on a narrower upstream link. The importer no longer assumes one specific street is present. The agent requires the stop ledger, crossing table and runtime binaries together. A fresh computation reproduced all 1,291 records byte for byte and all 693 calibration comparisons. Both original hash functions used SHA-256. The supplementary generator now uses the same helper as the verifier. The default evidence folder was already selected before pin validation and both geometry modules already imported struct.

I added tests for unequal widths, absent evidence, repeated crossing identifiers, reversed order, an unrelated upstream link, registration overlap and a short setback. Existing fixtures covered malformed headers, lengths and rejected road references. The end-to-end tests replayed access-12-8, exit-3401335735 and exit-3401296549. In an isolated replay of the earlier intersection data, the new crosswalk hold cleared the Jongno delay while the Cheongnyangni-area approach still needed its corrected lane-end registration. The current build reached Yonsei from all three.
