# Driving from 광화문 to 연세대 정문

In the Mac release, open [Yonsei.command](../Yonsei.command) for the westbound drive or [Return.command](../Return.command) for the return. [Sajik to Yonsei](<../Sajik to Yonsei.command>) begins at 사직로 and 효자로. The [interactive map](../Field/Connections.html) compares the previous and current GPS traces. The desktop version in [Route Map.command](<../Route Map.command>) can also start the game.

In free driving, use **F7** to set the university entrance as your destination and **Shift + F7** for Gwanghwamun. These commands keep the car where it is. **T** cancels the trip. The shortcuts start a new drive at the selected end of the corridor. Both modes use the ordinary car controls and navigation system.

## What caused the gap

The original city importer discarded ways tagged `tunnel=yes`. The network builder then kept the largest group of roads with paths in both directions. That disconnected approach roads and parts of the flyovers from the GPS even where asphalt remained visible. The terrain data also describes the surface of the hill. Drawing a road on top of it could never reproduce the passage below.

The original GPS could reach the area by going south. From the same start and end lanes the new route follows 사직로 through 사직터널, crosses 통일로 on 현저고가도로, passes through 금화터널 and takes 봉원고가도로 toward 성산로 and the university. The traffic directions use their own approaches. The endpoint is on the public carriageway near the gate. The game does not route a car along the pedestrian path inside campus.

| Drive | Earlier GPS | Current GPS |
| --- | ---: | ---: |
| 광화문 to 연세대 정문 | 5,864.5 m | 4,355.8 m |
| 연세대 정문 to 광화문 | 8,156.1 m | 4,226.8 m |
| 사직로 at 효자로 to 연세대 정문 | 5,625.4 m | 4,018.9 m |

The numbers are measured along the game’s lane paths. [Download the six GPS traces](../Field/Yonsei.geojson) for use in a GIS. The file uses longitude and latitude in WGS84, sampled about every 4 m. Directions, turn costs and approach lanes account for the different lengths. For the first trip, turn left at the junction about 70 m ahead, then use the mint line and the keep-left and keep-right prompts at the splits. Two additional crossings near the ends of the trip, 중앙지하보차도 under 세종대로 and 신촌굴다리 under the railway, have independent entrances and can be driven both ways. The direct route does not have to pass through either.

## What the map records support

* **Source geometry.** The [Seoul extract from BBBike](https://download.bbbike.org/osm/bbbike/Seoul/Seoul.osm.pbf) dated 12 December 2026 supplied OSM way order, road classifications, one-way tags, underground sections, access restrictions, turns and the [main gate](https://www.openstreetmap.org/node/5799952872). © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). The editable derived network and extracts are included under ODbL.
* **Road links.** The [National Transport Information Center standard node and link dataset](https://www.its.go.kr/opendata/opendataList?service=nodelink), MOCT_LINK dated 1 December 2026, supplied directional geometry, lane counts and speeds for 41 national links. The [street table](Reference/Connections/Links.csv) records the IDs, reference lane counts and per-section separation between game stations and national centre lines. The sources split roads at different points. Adjacent links cover the same carriageway through a fork. In the 43 matched sections the largest mean horizontal difference is 9.3 m and the largest individual difference is 20.51 m. These centre-line differences cannot establish surveyed lane accuracy.
* **Tunnel records.** [국토교통부 전국도로터널정보표준데이터](https://www.data.go.kr/data/15081955/fileData.do) from the Ministry of Land, Infrastructure and Transport, dated 31 December 2025, [KOGL Type 1](https://www.kogl.or.kr/info/licenseType1.do). The extract contains four records covering old and new Sajik, Geumhwa and Jungang. They supply independent portal coordinates, dimensions and lane totals. The geometry follows the mapped mouths. The inventory sometimes measures approaches as part of a facility. The largest difference between a mapped mouth and its paired inventory position is 33.71 m. The Sinchon railway underpass comes from OSM and the national roads layer.
* **Junctions.** [Seoul T-Data 교차로 MAP 정보](https://t-data.seoul.go.kr/dataprovide/trafficdataviewfile.do?data_id=10144) supplies the reference junctions, including 1813 광화문 and 2459 연세대. The car spawns and finishes on usable lanes offset from the junction centres.

[Source.json](Reference/Connections/Source.json) contains the selected records, original input hashes, 79 ways and 81 shared-node matches. Coordinates use local metres east and south of 126.977° E, 37.574° N. [Checks.json](Reference/Connections/Checks.json) contains network attachment points, turn restrictions, terrain changes, facility comparisons and the output hashes.

## Implementation and limits

The additional graph keeps all 341,065 original nodes and 683,589 original directed link IDs stable. Its 2,452 extra points and 2,884 short directed segments join at 18 existing graph vertices. Subdivision points are for driving and rendering. They do not create new junctions where lines cross. The road surfaces replace 53 ranges of the earlier mesh. There are 49 source sections and 48 rendered strips because two opposing Sajik lanes share one passage.

The GPS skips 2,211 existing bus-only arcs for passenger cars. Two complete turn relations at 경복궁역 prohibit left turns. Incomplete restrictions are left unresolved. For two-way covered sections, the search keeps the direction of arrival so it can return through an entrance instead of reversing in the passage. GPS progress, traffic and collision queries distinguish the heights of stacked roads.

Heights, vertical curves, exact widths, lane offsets, wall profiles, materials and lighting are fitted for the game. The existing terrain samples are 50 m apart. The rendered slopes are estimates. Main-road samples stay within 1.55 m of their OSM centre lines. Local corners use up to 2.35 m of adjustment for clearance. Most vehicle lanes use 3.2 m. The new Sajik passage uses the two lanes in the Ministry inventory even where a national link describes only one lane. Where an OSM speed is lower than the official road-link speed, the simulation uses the lower value. The six narrow side streets without a national match use a 15 km/h simulation setting.

One northern alley, [way 464156013](https://www.openstreetmap.org/way/464156013), conflicts with a building in the city model. It stays out of the routing graph. A service drive and a parking aisle retain their actual dead ends. The geometry work concentrates on this corridor. Other tunnels in the original city import may still be missing. Use this as a game map only.

## Rebuild and verify

From this project directory with Python 3, the macOS command-line tools and the supplied data, run the following commands.

```sh
./VerifyConnections.command --data-only
./VerifyConnections.command --app ../Seoul.app --views --evidence Saved/YonseiCheck
```

Use a fresh evidence directory. The first command checks the source joins, hashes, launch arguments, earlier graph and new car routes. The second also runs the packaged game offscreen using Metal. It writes GPS traces, road and driving logs, and 32 fixed-camera views with simulated traffic. The continuous driving tests use the game’s steering, accelerator, brake, collision checks and streamed city. They isolate road geometry from other moving vehicles. The camera views are a separate check.

The preprocessed inputs are included. To recompile them with Python 3.11 or newer, NumPy and Shapely 2, run `python3 Tools/connection_build.py` before rebuilding the game with `./BuildMac.command`. To regenerate the map from a verified package, use `python3 Tools/connection_guide.py Saved/YonseiCheck ../Field` followed by `./BuildRoutes.command` in a clean release folder. Re-extracting the records is optional. With pyosmium installed, run the following using the same snapshots.

```sh
python3 Tools/connection_source.py /path/to/Seoul-Walk-Data /path/to/survey-cache/roads.jsonl /path/to/MO-15081955.csv
```

The first folder supplies `Seoul.osm.pbf`, `Atlas/roads.jsonl` and `TData-10144.csv`. The national road cache is the local-coordinate output of `Tools/survey_sources.py`. The last file is the Ministry inventory in UTF-8. The bulk downloads are excluded from the portable project.
