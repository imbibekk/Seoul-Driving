# Seoul Rider · 서울 배달

Open **Rider.command** to begin in Hongdae. Take a case of audio cables to the B1 sound desk before the show. The next job starts in Dobong. There are 25 district café jobs and one live-house job, spanning 12.043 km of scooter routes plus the walks.

## A first shift

1. Press **E** to accept. Hold **Space** to follow the route, including the walk. Release Space to coast. For manual riding, use **W** for power, **A/D** to steer and **S** or **Left Shift** to brake. Traffic, crossings and signals can stop the scooter. Use **V** for the handlebar or side cameras and drag with the left mouse button to look around.
2. Stop by the drop-off and press **E** to unload. Use **W/S** and the mouse or **A/D** to walk. At the Hongdae doors press **E** and descend the stairs. District deliveries use the café door and counter.
3. At the desk, press **E** to hand over the parcel. After the exchange, press **E** for the next job or **R** to replay. One star is for completing the job, one for at least 88% parcel condition and one for meeting the target. Best results persist in the game's Saved/SaveGames/SeoulRider1.dat file.
4. During a job, **R** recovers the scooter on the route at a four-point cost or resets your walk. **B** hides or shows the HUD. **N** toggles spoken Korean where macOS has a Korean speech voice. English captions remain available. **Esc** exits to free roam.

In free roam open the **M** map, select a district and press **Z**. **Shift+Z** starts the Hongdae delivery. For an unhurried visit start **RedRoad.command**, which opens on foot inside one of the mapped 레드로드 plazas.

## Choose a job

Run `./Rider.command 13` for Jongno or `./Rider.command 26 2967` for Hongdae in daylight. The optional second number is the zero-based hour of 2025 in Korea. The launcher's default is 2971, May 4 at 19:00 KST. See [the district list](Reference/Cafes/Places.json) and [all route endpoints](Source/Seoul/Private/CurbRoutes.inl).

## What is measured

* The existing street graph supplies direction, lane position, speed estimates and turns. Each route stores its start and end links, distances along them and a reference length. The game rebuilds the path and checks that length. Jobs, customers, parcels, deadlines and assisted steering are designed for play. The time and weather replay uses historical inputs, with simulated individuals, light cycles and vehicle motion. The spawner avoids introducing long overlapping queues on the active job lane.
* The 25 café sites use business points, district polygons, shop labels and building edges. A business point can refer to a building rather than its door. The largest distance between the stored point and the fitted entrance is 13.508 m. Room layouts and business activity are fictional.
* [MUSINSA GARAGE](https://locations.musinsa.com/ko/mssgg) lists B1 of Seomun Building, 32 Jandari-ro. The city's [building data](https://data.seoul.go.kr/dataList/OA-22424/S/1/datasetView.do) connects the address to tile -6_2, block 230, source row 533604 and a 28.9 m building height. The exact doorway, flight of stairs, stage, desk and lighting are interpretations. The enclosed playable B1 room is placed below the terrain and entered through a transition during job 26.
* The [street inventory](Reference/Streets/Field.json) contains 2,080 tagged OSM point candidates in the tiled region. The renderer skips obstructed or conflicting points. Instances use inferred orientation and dimensions. Coverage varies by street. The five Red Road polygons come from named OSM ways. Their paving colors and banding are an artistic treatment. Close shop displays, signs of activity and utility details use the recorded shop category where available. They do not establish current opening hours or precise merchandise.
* See [credits](CREDITS.md) for map attribution, licenses and source dates. The street-level design takes inspiration from [B-Side Seoul](https://bsideseoul.com/). The scooter, jobs, dialogue, sound design and basement environment were built for this game.

The offline gallery in Shift/index.html shows north-up route maps. Green marks the start and orange marks the stop before unloading. The maps use the actual simulated lane paths with the nearby road network. In Reference/Streets/Rides.json, each links entry pairs a network link index with the source way ID. Points are local metres east and south of 126.977° E, 37.574° N. Regenerate from the project directory with `clang++ -std=c++20 -ISource/Seoul/Public Tools/shift_map.cpp -lz -o /tmp/seoul-shift-map` and `/tmp/seoul-shift-map > Reference/Streets/Rides.json`.

## Build and verify

Keep the launch scripts under Seoul alongside the project files, with Seoul.app in the parent folder. Use **BuildMac.command** for a UE 5.7 Mac rebuild. All generated game inputs are included.

* With Python 3 and Pillow, run `bash VerifyRider.command ../Seoul.app ../Shift`. It replays the directed rides through simulated traffic and walks the parcels to the counters. It checks steering, stopping, rejection of an early unload, recovery, receipts, the Red Road start, 106 distinct frames and three stereo samples. The test accelerates simulation, samples pedestrian animation at reduced frequency between captures and disables persistent scores and macOS speech. Individual manual runs may encounter different traffic.
* Use `python3 Tests/coffee.py /path/to/seoul-drive` with NumPy and Shapely for the original points and room footprints. Omit the path to use the built-in references. **VerifyCity.command** checks normal free roam.
* For new geographic inputs run `python3 Tools/street_fixtures.py Seoul.osm.pbf sites.jsonl` with pyosmium and the matching atlas cache. Use `python3 Tools/scooter.py` with NumPy to solve the moving and stopped poses on the existing courier topology.
* To refit routes, compile Tools/curb_routes.cpp with C++20 and Source/Seoul/Public on the include path. Feed it the zlib-decoded payload of Content/Metro/lanes.bin after skipping the 4-byte length header. Use its output as candidate CurbRoutes.inl, rebuild and run the app with `-CurbProbe -stdout -FullStdOutLogOutput`. Pass the resulting log to Tools/curb_finish.py. It requires 26 obstruction-free results before writing the validated endpoints. Rebuild and run the full verification again.
