# Seoul Delivery · Streets and transit

## Sidewalks and crossings

Use **Seoul Routes → Sidewalks** to visit the corrected view on 사직로 or one of the former divider conflicts in each district. [Compare the camera captures](../Street/index.html), [locate a flagged route](../Street/Locations.html) or [check the source records](Footways.md). Choose the dedicated [Sajik shortcut](../Sajik.command) for the camera position that matches the reported screenshot.

The district tour now opens on **Updated street**, a fresh offline capture from this build. **First** and **Second** show the two earlier observations. Each keeps its original clock and signal readings. The optional train sample also comes from an earlier session. Open [Current.json](../Field/Current.json) for the 25 junction IDs and the image digests.

## Start with the Mac launcher

[Seoul Routes](<../Seoul Routes.app>) opens an offline map. The desktop buttons pass a selection to the packaged game and return to the map after play. Choose **Drive at 광화문** for a local replay or **Live at 이화사거리** for current signal and address requests. The standalone [junction map](../Field/index.html), [bus finder](../Field/Buses.html) and [trip planner](../Field/Transport.html) work in an ordinary browser and show the commands to run from the release folder.

The junction picker uses the actual TOPIS service ID. A series can be valid on a short approach with no room for a driving start. The browser indicates where an offline test found a different link at the starting position. Select **Matched driving starts** to see only junctions with at least one tested start on its measured link. The bus finder uses the city's route ID and sequence, including repeat visits to a single stop. The metro picker uses line-specific platform positions in the included dataset. The calendar and typed departure time use KST. The official city area IDs include **POI088** at 광화문광장.

## Start at a real junction

Open **Field.command** in the project folder. The launchers assume that Seoul.app is next to the Seoul folder. You start near 광화문 at 08:00 KST on 8 May 2025. Press **F6** to show or hide the local data panel. It identifies the selected signal site, recorded road speed when a link matches, and local estimates elsewhere. The date at the top belongs to the replay. An observation labelled in seconds or minutes comes from a separate session clock.

Drive with **W A S D**, brake with **Space**, press **E** at rest to get out and **V** to change the view. **M** opens the district map. **Shift + M** opens transport and junctions in free roam. Exit a delivery or vehicle service before switching.

| View | How to explore |
|---|---|
| Metro | Left and right change district. Up and down change platform. Brackets change departure by 15 minutes. Shift plus brackets moves a day. **Enter** follows the accelerated trip to a walkable exit. **I** visits the selected concourse. **R** returns to the last one you visited. |
| **J** junctions | Type a site number or click a pin. **F** filters the map by walk links or recorded speeds. **T** opens the 25-district tour and the arrows change districts. Left and right cycle districts. Up and down cycle sites. **R** changes approach road. Click a bar or use brackets to choose a replay hour. Shift plus brackets moves a day. **Enter** starts a drive. |
| **B** buses | Left and right change route. Up and down change stop. Type a route number or five-digit ARS stop code. **R** finds the next matched 3D leg. **Enter** starts the displayed action. **W** visits a street stop and **D** drives a supported leg. Virtual points skip to the next street stop. Enter on an older river record opens the winter timetable. |
| **H** Hangang Bus | Choose departure pier with left and right, destination with up and down, sailing with **[ ]**. You can also click a destination or Shift-click a departure. **Enter** plays a trip on the map, skips to arrival or plans the return. At either end **B** shows the nearest bus stop, **W** puts you on foot there and **V** launches your own boat offshore. |
| **Tab** city areas | Click a boundary or use arrows to select an area. Left and right skip ten entries. **Enter** places you on foot inside the area. Seoul Grand Park is outside the city mesh and supports preview only. |

### Walk through a metro station

Choose a station with **Shift + M**, then press **I**. On foot, **Shift + E** also works beside a mapped entrance when there is a clear approach and you have no active trip. Walk with **W S**, turn with **A D**, and sidestep with the arrow keys. **M** opens the planner with that station as your origin. **E** does the same past the gates. **Escape** takes you back to the street. **B** hides the overlay and **N** toggles sound.

Each visit uses the station's mapped entrance and service connections. The concourse is a shared interpretation of a station interior. Its depth, gates, furniture and pedestrian movements are modeled. The board advances through the timetable in real time within the selected replay. Measured passenger totals for the arrival hour determine the small crowd. A missing reading leaves the room empty. Visit counts and the most recent station stay on this computer in `Saved/SaveGames/SeoulStations1.dat`.

The [entrance checks](Reference/Field/Station%20halls.csv) cover 326 in-city platforms on lines 1–9. The 15 external platforms remain in the planner. The file records the selected OSM node, distance from that door to a walkable point, next station, seconds after midnight and the recorded 08:00 KST hour on 8 May 2025. Empty counts mean no matched record. See [rail and passenger data credits](CREDITS.md).

### Map controls

Use the mouse wheel or **+ / −** to zoom the street and rail maps. The ferry view keeps all eight piers in frame. **Escape** closes the browser. A selected road sets the preferred approach. If that approach has no suitable starting lane, the car starts nearby and the driving panel reports the actual road under it.

### District tour

Open **Districts.command** for the offline tour or **Live Districts.command** with optional signal and address updates. Both are beside the game. You can also press **T** on the junction map. This view keeps one start per district. Each site has a measured approach wide enough for a driving start, at least one matched through axis and a linked pedestrian crossing. In a tie, selection favors a second matched axis, more linked walks, more speed profiles, then the smaller difference between the two mapped centres. The [site list](Reference/Field/Districts.json) includes the preferred profile and number of alternatives in each district. A filtered site is eligible for a live signal. An actual reading depends on the provider and can expire. In the desktop guide the two time buttons switch between captures from the same junction. Matching counts describe the mapped directions with usable observations at those instants.

### Places to try

| ID | Field check |
|---|---|
| **1813** · 광화문 | Compare the incoming TOPIS links. At replay hour 3056 사직로 link `1000012100` records 8.33 km/h. The intersection is a complex curve. Through lights use the local cycle. |
| **151** · 이화사거리 | Four registered pedestrian crossings and two matched through axes. Launch **Live.command** to request recent indications. |
| **1863** · 종로3가 | Use **R** to compare directional profiles on 종로 and 돈화문로. |
| **2978** · 강남역 | Compare 강남대로, 서초대로 and 테헤란로. |
| **20386** · 망원역(연등) | One surveyed vehicle axis. A reported pedestrian group may have no linked pair of walkers. |
| **3633** · 홍대입구역 | Try **B** and route 273 at ARS 14015. The verified next stop section is 544 m long. |

## How to read the evidence

The game combines releases from different years. Geographic matches describe the published records and the game geometry. They leave gaps where the street has changed since a survey.

* **Road speed.** The map offers 2,471 directional profiles at 1,382 junctions. Seoul TOPIS provides 39,080,541 valid hourly speed readings for 4,472 directed service IDs in 2025. Service and standard link tables tie 37,497 directed game segments to those IDs across 25 districts. The distance sum counts both directions and totals 1,326 km. The median registration residual is 4.9 m. The chart uses observed hours and leaves missing bars empty. Vehicle pace uses a fresh matching area-reading first, then the recorded hour, a same-month weekday or weekend hourly mean, then local traffic. A driver's actual speed depends on other road users, visibility and collisions.
* **Junctions.** Of 2,779 C-ITS reference points, 1,698 pass the position, separation and road tests. At 1,325 of these, 1,701 through axes also agree with the permitted lanes, local tangent or lane mouth, and the city's direction guide. The two opposing directions share a simulated phase. A lone green, conflicting indications, ambiguous geometry and expired reports cannot initiate a measured green. The transition preserves amber and an all-red interval.
* **Crossings.** There are 819 qualifying pedestrian links at 543 junctions, across all 25 districts. The crossing register's intersection number and T-Data's ITST_ID belong to distinct numbering systems. The join requires the exact Korean junction name, an unambiguous location 8–46 m from the centre, a reciprocal nearest signalised crossing within 7.5 m, a compatible road axis and one registration on that arm. A crossing on a driver's right gets the corresponding approach group. A valid stop or insufficient remaining time holds waiting walkers. They still wait for an empty crossing and can finish once started. Scripted delivery crossings retain their own timing. All pedestrians are simulated.
* **Paint.** The 605 street tiles include 35,106 pavement inscriptions, 2,791 road-name panels and 64,729 matched line features cut into 488,887 pieces. The line geometry comes from an older archive corroborated against a newer point inventory. Adjacent areas retain procedural markings. About 15.56 km of selected all-day median lane segments are reserved for buses in the simulation. The sign inventory indicates physical locations. Panel design, heights and typography are approximations.
* **Metro.** The planner covers lines 1–9, 341 line-specific platforms, 662 directed service links and 112 transfer links. It uses 318,034 scheduled local-service segments across weekday, Saturday and holiday patterns. The September 2025 timetable is applied to the whole replay year. Pattern changes include a fixed Korean holiday calendar, with no event extras or inferred express skips. Walking between lines takes an estimated three minutes. The planner permits overnight journeys. It compresses waits and motion for play while preserving itinerary times. It offers 326 playable platform destinations. The other 15 support route continuity outside the city. The viaduct tours use 3D trains and physically bounded speeds. Elsewhere the trip animates on the map.
* **Buses.** The November workbook has 712 street route records and three earlier river records in the game. Its 37,978 calls include 37,404 at street stops, 551 at virtual waypoints and 23 at piers. There are 11,009 distinct street stops, 84 virtual nodes and eight piers. Bus traces cover 32,958 sections. Gaps stay open. Of 4,340 stored road segments, 47 have a virtual endpoint and are excluded from boarding, arrivals and bus duties. Of the 4,293 playable segments, 3,818 pass the corridor alignment checks and 3,391 have compatible speed profiles. Remaining paths follow the local road graph. Waiting times, running times and all bus movements are simulated.
* **Hangang Bus.** The [winter notice](https://scpm.seoul.go.kr/seoul-policy/evt0324) and [timetable](https://scpm.seoul.go.kr/grip/rest/image/70ad018b6237693c448aedb0c3225ed2/18431) apply from 1 December 2026 through 28 February 2027. They supersede the older alternating routes in the workbook. The map pairs eight sailings each way on the two branches. The Yeouido arrival is inferred from the published 18-minute transfer. Intermediate times are scheduled departure events. The clock is separate from the road replay. The simulated route connects actual landing coordinates to the game's Han River channel. **V** starts a personal boat on that channel. Use **Space** for cruise, **V** to change view, **R** to restart offshore and **E** to return to shore. Street stop distances use straight-line geometry. The model does not track vessels, disruptions or temporary dock closures.
* **Areas.** The official area layer contains 121 named boundaries. The smallest containing area wins in an overlap. A usable crowd packet changes aggregate demand there. Models for nearby people and vehicles continue where observations are missing.

## Optional observations on macOS

**Live.command** runs the game and a Python companion, which reads named values from environment variables or a local file selected by `SEOUL_ENV_FILE`. The local release launcher can point to a separate Seoul Drive file. For the source project the default file is `Seoul/.env`. Only the following keys are recognized.

| Key | Function |
|---|---|
| `SEOUL_TDATA_API_KEY` | Read a recent indication from Seoul T-Data service 10381 for a nearby registered junction. |
| `VWORLD_KEY` | Retrieve a road or parcel address near the virtual player. |
| `SEOUL_OPEN_DATA_API_KEY` | Request a matching area record if the official city service supports a validated HTTPS connection. |
| `SEOUL_SUBWAY_KEY` | Request selected-line train reports if the subway service supports a validated HTTPS connection. |

The game receives small data files in a session-specific folder. A junction ID, the simulated location, city area code or selected train line can be sent to the corresponding provider. The helper excludes the credentials from the game command, environment and packet files. It removes the session directory when play ends. Local request counters are shared between sessions. The local daily ceilings are 900 signal requests and 450 per other service in KST. The provider can impose tighter limits.

Signal packets must arrive within 12 seconds and remain within the reported residual interval. The displayed signal can lag during an amber or all-red transition. Seoul and C-ITS provide reference data that can differ from actual site conditions. Use the game for simulation only. Do not use it for real-world driving, crossing or travel decisions.

The authenticated city and subway endpoints did not pass the HTTPS checks during development. The companion makes one keyless transport probe per service per run and withholds the key on failure. The optional `--public-trains` flag allows an unauthenticated HTTP preview from Seoul's public sample service. The preview sends a line number without a key. It supplies at most five reports for that line, each under 90 seconds old. These are station indications on the map. A dot does not represent an exact train coordinate.

A user with a trusted data exporter can run `./Live.command --imports /path/to/folder`. This replaces the two city feeds with recent local snapshots. Use `POI088.xml` or `POI088.json` for the Gwanghwamun area, and `line2.json` for Line 2. The reader checks area and service link identifiers, timestamps, replacement flags, duplicate speeds and train status codes. Crowds expire after 20 minutes, speeds after ten minutes and station reports after 90 seconds. The downloadable files work without any credentials. National portal access is optional and was not used.

## Build and verify

The UE 5.7 C++ project contains the cooked-input assets, reference tables and preprocessed binaries needed for play. Build the Mac app with **BuildMac.command** and place it next to the project directory. `SEOUL_APP` can point at a different local package. The source zip excludes the engine, original bulk download caches and any local credential files. If the Unreal Build Accelerator fails on this Mac, the tested settings for the editor build are `-NoUBA -MaxParallelActions=4`. Pass the same settings to BuildCookRun with `-ubtargs="-NoUBA -MaxParallelActions=4"`.

```bash
./Field.command play 1813 3056 1000012100
./Field.command junctions 1863 3330
./Field.command metro 144 317 3056 15
./Field.command bus 273 14015
./Field.command stop 100100049 57
./Field.command areas 88
./Field.command districts
./Field.command ferry
./Field.command areas
./Live.command --crossing 151 --hour 3056
./Live.command --map districts
./Live.command --crossing 1813 --hour 3056 --link 1000012100
./Live.command --public-trains --map metro
./VerifyField.command --app ../Seoul.app
```

The verification command uses the Mac C++ compiler and Python 3.9 or later. It checks compressed assets, timetables, signal transitions, live parsers with synthetic data and the rendered game. Add `--access` to walk every playable metro and city area entry, drive every map site and test all 11,009 street stop arrivals, eight terminal launches and 84 virtual-node exclusions. Add `--sources` followed by the directory of 23 original downloads to compare their checksums. Use `--approaches` to try each of the 2,471 junction and road pairs. The program checks that each selection has room to drive and records the service ID actually associated with the starting lane. Test logs stay in `Saved/Logs` and complete sweeps export to `Saved/Access`.

### Rebuild the optional launcher

The portable archive includes the generated Field pages, captures and local launcher scripts. Unpack to a writable folder, build Seoul.app as described above and place it next to the Seoul folder. On an Apple silicon Mac with Xcode, run the following from the Seoul project directory.

```bash
./BuildRoutes.command
python3 -B Tests/field_launch.py --app ../Seoul.app
python3 -B Tests/field_planner.py
```

The first command uses the native WebKit framework and compiles `Tools/FieldLauncher.swift` for macOS 14 or later. The build places the map resources inside the signed app. It checks all three pages with synthetic clicks and disables game launches for that check. To build into a separate empty folder, pass a destination followed by the Field directory and Seoul.app path. The second command verifies the command-line selectors. The third also needs Node and checks the offline planner against the game's C++ planner for 2,254 journeys.

To refresh the standalone maps after an access sweep, copy the verification CSVs from `Saved/Access` to the Field directory. Then run `python3 -B Tools/field_guide.py ../Field CAPTURES` with the directory of Crossing PNGs produced by the game. The optional third argument is the district companion log and requires the matching 25 District PNGs in CAPTURES. To compare two live visits at each junction, append a second district capture directory and its corresponding log. The generator exports selected statistics only. Refresh the launcher after regenerating pages.

For an optional online check, the companion accepts `--review-districts`. It requests at most one signal sample and one address per tour site and records an in-game image at each. Both checks use the same daily limits as regular play. The two checks use the corresponding providers only. No other network sources are used by the companion during this review.

### Recomputing the joins

Only data maintainers need the original survey caches. The `Reference/Field` JSON tables identify the inputs, checksums, field definitions and retained records. For example, [Walking](Reference/Field/Walking.json) records the crosswalk management number, ITST_ID, municipal position and residual distance. [Roads](Reference/Field/Roads.json) gives the exact edge and service profile behind each chart. See [credits](CREDITS.md) for source catalogues.

Use a Python 3.11+ environment with NumPy, Shapely 2, pyproj, openpyxl, pyshp and Pillow. Set `SRC` to the Seoul download folder and `CACHE` to the existing survey workspace. It contains `atlas-cache/roads.jsonl`, `sv-cache/roads.jsonl`, `pulse-data/seoul-subway.json`, `pulse-data/exits.json` and monthly TOPIS workbooks in `pulse-data/traffic`. The retained copy of T-Data 10144 is `Reference/Field/Crossroads.csv`.

```bash
python3 Tools/field_join.py "$SRC"
python3 Tools/field_walk.py "$SRC"
python3 Tools/field_speeds.py "$SRC" "$CACHE"
python3 Tools/field_hours.py "$CACHE/pulse-data"
python3 Tools/field_roads.py
python3 Tools/field_tour.py
python3 Tools/field_metro.py "$SRC" "$CACHE/pulse-data"
python3 Tools/field_streets.py "$SRC" "$CACHE" "$SRC/OA-15537-9.zip"
python3 Tools/field_bus.py "$SRC"
python3 Tests/field_data.py "$SRC"
```

`Tools/field_atlas.py` takes the Seoul Drive municipal manifest and atlas road cache to draw the transport base. The imported base, field paint material and boulevard mask are already present. When regenerating them, run `Tools/field_texture.py` with the full Unreal Editor and `Tools/field_material.py` in the editor Python environment before the next cook.
