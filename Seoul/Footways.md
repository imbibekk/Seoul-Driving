# Sidewalks and crossings

## Visit the reported street

In the Mac release, launch [Sajik.command](../Sajik.command) to look west along 사직로 at 효자로 in Jongno-gu. You can also run `./Field.command sajik` from this directory. The intersection, adjoining roads, heading, shop blocks and minimap match the reported image. This is a visual location match. The image did not include a GPS fix.

Use [the camera comparison](../Street/index.html) to drag between captures from the earlier build and the current build. Both use the in-game camera with a recorded morning hour. **Overhead** shows lane geometry. **Green light** shows a simulated crossing. **Path map** lets you inspect the source of a walking route and compare its position with the old paths. The small white dots on this map are samples of simulated people.

[Find a flagged path](../Street/Locations.html) by district, road, old route number or OSM way. The two road IDs and location link refer to the old conflict point. The suggested game junction is the closest of 1,698 tested starting junctions by straight-line distance. Driving begins on an approach. Street names come from the road records. For a missing name the page shows “Unnamed road”. Open [the location table](../Street/Locations.csv) for the full list.

[Sidewalks.command](../Sidewalks.command) or **Seoul Routes.app → Sidewalks** opens the same guide with game buttons. Each file in [Launch](../Launch) starts a review location. `./Field.command walk 1` through `./Field.command walk 25` visit one of the former conflict areas in the district ordering used by [Districts.csv](Reference/Footways/Districts.csv). District 13 is Jongno-gu. The dedicated Sajik shortcut gives the original camera position. The optional second number selects a recorded hour.

**On foot** switches to a separate tested corner in the same district. The walking starts in [On Foot](<../On Foot>) and `./Field.command stroll 1` through `./Field.command stroll 25` use this location. Press **M** inside the game, select a district and press **L** to reach its street walk. Actual movement is simulated. In the guide, press **Replay 9 s** to see how two pedestrians pass one another. The diagram follows their local positions at the logged times without inventing positions between samples.

The [paired movement records](../Street/Passing.csv) come from 25 routes, with 55 logged pairs per location. This adds 2,750 observed game positions. The game's full 24 Hz check reports the smallest separation over 216 ticks for each pair. The street image is from tick 108. Ground material and sidewalk width remain estimates where a shared link establishes pedestrian access but lacks a measured surface. The presence of a link alone does not establish a paved sidewalk.

The [shortcut report](../Street/Starts.csv) records the player's actual starting location inside the packaged game. A walking start is measured against the player position beside the mapped corner. District drives are measured against the former conflict location and begin on a nearby drivable surface. The dedicated Jongno launch uses the fixed camera location instead. In the packaged test, the 24 other driving starts were 12.08–15.21 m from the corresponding points. All 25 on-foot starts matched the route shown in the guide.

## What changed at Sajik-ro

The earlier network could turn both inside edges of separately mapped one-way roads into apparent sidewalks. Two parallel walking paths could meet in the middle and feed pedestrians into a strip of brick between oncoming vehicles. The updated layout uses the municipal lane records for 1857, 21857 and 3126 and the measured crossing with management number `06-0000001960`. The surveyed crossing anchors the lateral fit of the two road surfaces. The lane allocation and width vary along the block. The registered crossing has three westbound and five eastbound lanes.

The ground material, traffic paths, road edges, curb suppression, painted divider, signals and vehicle stopping distances all use the revised street section here. Inspect the [fitted cross section](Reference/Footways/Sajik.json) and [crossing assignments](Reference/Footways/CrossingAssignments.csv). The pavement widths and finishes have independent district inventory support close to the junction. A width in an inventory identifies a street segment. It does not give the exact outline of every paving slab.

## How the citywide check works

1. **Find candidates.** Examine 124,635 previous walking routes against the gap between the inner edges of separate one-way carriageways. Keep each route once if its overlap with a sampled divider is longer than 0.5 m. The crossing point's district determines the count. [MedianReview.csv](Reference/Footways/MedianReview.csv) lists 2,807 candidates. Of those, 2,619 are in the district boundaries and 188 are at the map edge or outside. This screen includes possible real islands and does not classify every old route as wrong.
2. **Select walks from records.** The [active routes](Reference/Footways/Routes.csv) carry the source link or way numbers. Dedicated paths, municipal links, explicitly tagged sidewalk sides and shared access links are evaluated separately. A shared-access link has to be outside the game’s traffic surface. The OSM side tag can set the side of an estimated offset, never a measured curb width. Paths through a divider require dedicated map geometry and a mapped connection at both ends. A bus facility or the mere presence of two parallel roads cannot create one. Fifteen mapped routes pass that check, including two short sidewalks in Gangseo-gu.
3. **Check actual movement.** Clip paths around traffic lanes, restricted access, buildings, fences, trees, parked vehicles and safety markings. Join compatible tile seams, round walkable corners, then recheck every segment as loaded from the final binary. The smaller allowance at either end limits a person's lateral movement along a segment. The independent check covers 809,433 segments. [Checks.json](Reference/Footways/Checks.json) reports the remaining distance to each obstruction after using the full allowance. The smallest residual distance to a traffic surface was 0.32 m. These are checks of the model.
4. **Separate real crossings from misplaced paint.** Match each usable district location to its management number and pedestrian signal flag. A consistent offset between the geographic and projected inventories is used to test matches only. The measured outline stays in the original map coordinates. The road search duplicates the game's 14 m limit, tile ownership and 4 m minimum width for fallback stripes. A skipped alley no longer causes a nearby main road to receive its marking when the survey identifies the side street. See record `06-0000043631` near 왕십리로.
5. **Check both banks.** For each active crossing, test the two actual swept lines at ±0.72 m, both arrival and departure movements and the clearance at both waiting points. Reject trajectories outside the painted corridor. A measured crossing may support a short turn inside its width without establishing a path along the curb. Fourteen original mission locations retain only their signal operation where actor placement could not be validated.
6. **Render the result.** The material uses separate ground masks for divider suppression, sidewalks, selected granite and road surfaces. All 762 tile files share consistent 12 m borders across 1,442 adjacent pairs. Registered center lines and safety zones control traffic paint where coverage permits. Ink, point-derived road widths, street surfaces and character motion remain approximations.

### What happened to the flagged walks

[DividerChecks.csv](Reference/Footways/DividerChecks.csv) matches each old ID to the result of testing **all** divider sections that triggered its flag. The test reads the game's packed route vertices and includes each segment's allowed sideways movement. Ordinary street crossings are assessed separately.

[IslandConnections.csv](Reference/Footways/IslandConnections.csv) lists the supporting map feature at each end of the 15 retained paths. The final check excludes every OSM way used to build the path itself. It found 44 nearby records at the 30 endpoints, including mapped crossings and pedestrian paths. The 1.35 m search allows for positional differences between sources. Proximity is evidence of a connection and cannot establish the condition of a curb ramp.

The 2,807 old paths overlapped 109,579 distinct short sections. For 2,786 paths, every tested section was clear of current walks. For 21, one or more independently mapped walks reached the same divider. Five of the 21 had a walk in the section containing the marker. The other 16 had one elsewhere on the old route. These are counts of older routes. Several can meet the same island. Among the 2,619 affected paths within the city boundary, 2,598 had every tested section clear.

At [old path 14043](../Street/Locations.html#14043) near the reported location, all 21 tested sections are clear. The closest current path runs 12.51 m from the marker in the game. It is route 51878, derived from municipal shared-access link 171182. The marker shows where the old path was flagged, separate from the player's camera position. Link a record to the map by adding its old route ID as the fragment after `Locations.html#`. In the map use **Closest walk** to highlight a nearby route and show its source when it is in view.

[Movement.csv](Reference/Footways/Movement.csv) contains 4,170 samples recorded by the game at one-second intervals. Each has a district number, old location ID, route, simulation tick, coordinates, distance along the route and sideways offset. Every sample matched its own route and sidestep limit. The in-game test inspected 83,400 positions and the independent check used the saved samples. The closest logged position to a traffic surface was 0.3428 m away. These coordinates use the game's local metre grid with east and south positive.

### What the counts mean

| File | Interpretation |
| --- | --- |
| [Network](Reference/Footways/Network.json) | 137,798 walking routes and 6,419.95 km of simulation paths, including shared-access links. This length is not a statistic of surveyed sidewalks. |
| [Crossing decisions](Reference/Footways/CrossingDecisions.csv) | 40,281 locations with usable coordinates. Of these, 29,303 have markings, 8,156 uncertain projections were withheld and 2,822 lacked an eligible surface. The single district row with unusable coordinates is recorded separately. |
| [Final crossing fits](Reference/Footways/CrossingFits.csv) and [primary paint](Reference/Footways/Paint.csv) | 19,474 placements in the new layer. Of these, 18,613 use a matched outline, 529 use a city crossing link and 332 use an OSM crossing way. The other 9,829 visible markings use the earlier Atlas layer or a point and the road geometry. |
| [Crossing assignments](Reference/Footways/CrossingAssignments.csv) | 12,708 active crossings. Each row identifies the painted feature and fit margins. The original IDs remain stable for service and mission references. Of the enabled routes, 9,005 use additional registered footprints, 808 of which span both directions of a divided street. |
| [Street widths](Reference/Footways/SidewalkWidths.csv) | The 5,650 inventory rows matched 245 district and street combinations. A street name by itself cannot establish a sidewalk. |
| [Projection review](Reference/Footways/ProjectionReview.csv) | Each reviewed projection records both the originally selected way and the nearest way. A withheld projection leaves its source record intact. |

These numbers describe one local data snapshot. NPCs are simulated. The game does not track individuals or claim to reproduce current street conditions. District-level source coverage varies. A missing route can mean missing geometry, a grade separation, unresolved conflicts or insufficient clearance. The data cannot prove that every walkable street has been mapped or that every crossing still looks the same.


## Data sources

These are frozen local extracts. [Sources.json](Reference/Footways/Sources.json) records the file hashes for this revision. The original downloads are in the companion **Seoul-Walk-Data** folder. Source dates differ across collections.

- Seoul Metropolitan Government, [district walking network](https://data.seoul.go.kr/dataList/OA-21208/S/1/datasetView.do) and [major-road crossings](https://data.seoul.go.kr/dataList/OA-21209/S/1/datasetView.do). These older network records include mixed-use streets. Matching the same IDs and full line coordinates in both datasets identified 11,559 crossing links. Nearly all used a different flag from the one suggested by the column heading. The importer compares the flags, keeps qualifying crossing records separate from ordinary walks and rejects ambiguous geometry.
- Seoul Metropolitan Government, [2025 sidewalk statistics](https://data.seoul.go.kr/dataList/OA-22240/F/1/datasetView.do). The district sheet includes granite paving on the approach to 효자로, including entry 2614. Width and surface are approximated between known points.
- Seoul Metropolitan Government, [district crosswalk register](https://data.seoul.go.kr/dataList/OA-22906/S/1/datasetView.do), [T-GIS junction and crossing inventory](https://data.seoul.go.kr/dataList/OA-23081/F/1/datasetView.do) and [crosswalk polygons](https://data.seoul.go.kr/dataList/OA-15554/S/1/datasetView.do). The district file has a reference date of 20 March 2026. The older hulls provide dimensions where the identifiers and locations still agree. A total of 32,534 polygon records passed the matching stage. The placement and walking tests impose additional checks.
- Seoul Metropolitan Government, [safety islands](https://data.seoul.go.kr/dataList/OA-15533/S/1/datasetView.do) and [lane markings](https://data.seoul.go.kr/dataList/OA-15537/S/1/datasetView.do). These layers constrain pedestrians and inform paint. They have different survey dates from the crossing data.
- Seoul T-Data, [intersection centres](https://t-data.seoul.go.kr/dataprovide/trafficdataviewfile.do?data_id=10144), [lane details](https://t-data.seoul.go.kr/dataprovide/trafficdataviewfile.do?data_id=10145) and [intersection geometry](https://t-data.seoul.go.kr/dataprovide/trafficdataviewfile.do?data_id=10147).
- © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/), [BBBike Seoul extract](https://download.bbbike.org/osm/bbbike/Seoul/Seoul.osm.pbf) dated 12 December 2026. The snapshot records a missing inside sidewalk and a separately mapped outside sidewalk on [way 1153283298](https://www.openstreetmap.org/way/1153283298). Tag direction follows the original way. Current online maps can differ from this snapshot.

See the [project credits](CREDITS.md) for the other layers, rights and attribution.

## Reproduce the checks

Run from the `Seoul` project directory. No API key, live request or Unreal installation is needed for the first check.

```sh
./VerifyFootways.command --data-only
```

In the complete Mac release or extracted source archive, `python3 -B Tests/footway_launch.py ..` additionally checks all district shortcuts without opening the game. Run `python3 -B Tests/footway_release.py ..` to compare the two guides, screenshots, saved starts, route IDs and movement traces against the files in this release.

The game ships with its generated data. Rebuilding the geography is optional. Use a working copy since this rewrites the data, summaries and two sets of Unreal start coordinates. The local inputs include the matching Atlas road index and cross-reference file. Use Python 3.11 or newer with NumPy, Shapely 2, pyproj, openpyxl and pyshp. Pyosmium can use a separate interpreter. A C++20 compiler is required for the crossing test.

```sh
export PYTHON=/path/to/geo-environment/bin/python
export OSM_PYTHON=/path/to/osmium-environment/bin/python
inputs=/path/to/Seoul-Walk-Data
cache="$(mktemp -d)"
Tools/rebuild_footways.sh "$inputs" "$cache"
```

The script verifies the local input checksums, builds the geometry, exports tiles, checks the packed movement data and runs the crossing simulation in both directions at multiple frame rates. It also creates a fresh [audit](Reference/Footways/Checks.json). The `gameplay` section is added when the game test log is supplied below.

### Package and capture

Use the project's Mac build instructions for Unreal Engine 5.7. The included pavement material is ready to cook. If you edit `Tools/footway_ground.ush`, first regenerate the material with the Unreal Python plugin enabled.

```sh
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.7}"
editor="$engine/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
"$editor" "$PWD/Seoul.uproject" -run=pythonscript "-script=$PWD/Tools/footway_material.py" -unattended -NoP4 -nosplash -NoSound -NullRHI
```

Run `./BuildMac.command` and place the resulting `Seoul.app` beside the project in a new release folder. For the guide, preserve the earlier captures in `../Street/Before.png` and `../Street/Before-Overhead.png`. Run the tests offscreen using Metal. Use a **new** evidence directory for each run.

```sh
evidence="$(mktemp -d)/captures"
./VerifyFootways.command --app ../Seoul.app --evidence "$evidence" --regression --encounters
cp "$evidence"/*.png ../Street/
"$PYTHON" -B Tools/footway_audit.py "$cache" "$evidence/MedianReview.log"
"$PYTHON" -B Tools/footway_guide.py "$cache" "$evidence/MedianReview.log" .. "$evidence/ShoeReview.log"
"$PYTHON" -B Tools/footway_locations.py "$cache" ..
./VerifyField.command --app ../Seoul.app --access --approaches
./BuildRoutes.command
```

`BuildRoutes.command` expects a new destination for the native map app. It signs locally and checks its permitted game actions without starting a live feed. The access sweep separately checks junction, bus, ferry, metro and destination starts. The optional 23 transit source files for `VerifyField.command --sources` are in the earlier data guide. The walking build uses the smaller companion folder described above.

### Refresh a release with earlier field observations

To keep the original live signal snapshots, start with the complete `Field` directory from the release. Collect fresh offline logs with `./VerifyField.command --app ../Seoul.app --access`. The game writes the paths to its own capture directories into the logs. Retain these files until export finishes. Use the `Field-FieldReview-…log` and `Field-DistrictTourReview-…log` from that run.

```sh
cp Saved/Access/{Driving.csv,Stops.csv,Travel.csv,Access.json} ../Field/
# Include the next copy if you ran the optional --approaches check.
cp Saved/Access/Approaches.csv ../Field/
"$PYTHON" -B Tools/footway_frames.py ../Field "$field_log" "$tour_log"
python3 -B Tests/footway_launch.py ..
python3 -B Tests/footway_spawns.py .. --output ../Street/Starts.csv
python3 -B Tests/footway_release.py ..
```

This updates the field gallery, adds the 25 updated junction views and retains the earlier visits with their original signal and timestamp data. Build the map app **after** refreshing these pages and screenshots. A source-only checkout does not include release galleries or the original survey downloads. It can still check data, build the game and run offscreen captures.
