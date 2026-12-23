# Seoul Delivery in the browser

[Play in a WebGL 2 browser](https://seoul-delivery-web.vercel.app/) · [Map and asset credits](ATTRIBUTION.md)

Choose **한국어** or **English** on your first visit. The game remembers your choice in this browser. Use the language button at the top to switch while driving. Direct links open the game in [Korean](https://seoul-delivery-web.vercel.app/?lang=ko) or [English](https://seoul-delivery-web.vercel.app/?lang=en). For automated driving, pass `?lang=en` or `?lang=ko` to skip the prompt.

Start at Gwanghwamun, open **Routes** to choose an itinerary, or use **Seoul map** to travel freely. The default drive runs 4.35 km to Yonsei Main Gate. The initial scene downloads detailed city blocks, materials and models. Later blocks load while you drive.

| Control | Action |
| --- | --- |
| WASD or arrows | Accelerate, reverse and steer |
| Space | Brake |
| G | Choose a route |
| V | City life, traffic and bus maps, Gwanghwamun night market |
| C | Cycle chase, elevated and hood views |
| F / E | Enter or exit a vehicle / interact |
| M / R / Esc | Overview / reset / pause |

On touchscreens, use the controls at the bottom. In **AI drive**, steering, braking or accelerating returns control to you. **Report** saves a local JSON file with the current trip metrics. If the pilot stalls in traffic or meets a blocked lane, take over and drive past it.

## City life

Open **City life** or press **V**.

- **Traffic** compares current road speeds with 2025 profiles for the same links, month, day type and hour. TOPIS shows the fetch time. Seoul hotspot data shows the measurement time. The panel identifies the observation time and the nearest C-ITS junction. Only a verified game junction and matching direction can change a light. A monitor-only reading is informational.
- **Buses** lets you choose a district and a route. Inspect service windows, reported intervals, stops in sequence and the verified portions of the route. Coral dots show recent bus positions. Check **Show selected line and GPS on minimap** to keep following the selected service as you drive. Street buses simulate driving, queuing and boarding.
- **Night market** starts a separate walk on Gwanghwamun Square. Use E or tap Talk. Take hotteok from Mina to Jun, talk to Jun again for the lantern puzzle, and visit Ara for tuho. Use Space or tap Throw when the marker is in the gold band. Stamps stay in local browser storage. The music button enables short chimes. Choose **Drive** to return to the car. The event is fictional.

## Run locally

Use Node.js 24 and run these commands from this directory.

```sh
npm ci
npm test
npm run test:routes
npm run dev
```

To test what players will get, build a release and serve it with the production headers, then open http://127.0.0.1:4795:

```sh
npm run build
node pipeline/release.mjs release --env /path/to/.env
node pipeline/serve.mjs release
```

`release.mjs` needs an empty output folder. It scans every file for secrets, including the values in any `--env` file, and stops if it finds one. Vercel and Netlify can serve this static folder. Deploy only this output. The static site has no backend and requires no API keys. Vite reads no environment files. Do not add credentials to the browser, assets, or build configuration. Optional live weather uses public Open-Meteo endpoints. Trains, traffic lights, pedestrians and vehicles are simulated.

### Optional local observations

After building `release` as above, use Python 3.9+, Node 24 and curl on macOS. Keep the credentials in a private file outside the project. The optional file can supply `SEOUL_TDATA_API_KEY` and `SEOUL_OPEN_DATA_API_KEY`. The command takes the file path, never a key.

```sh
SEOUL_FIELD_ENV=/absolute/path/to/private.env npm run play
```

Open [the game](http://127.0.0.1:4796/) or [the night market](http://127.0.0.1:4796/?market=1). This port enables the local observation client. The server serves `release` and three rate-limited, numeric-ID, read-only observation endpoints. It shares the native game's parsers in `../Seoul/Tools/seoul_live.py`. Requests use HTTPS. The public Seoul city dashboard supplies a fallback if the keyed city service is unavailable over HTTPS. TOPIS supplies recent bus positions without an extra key. Check [data coverage](DATA.md) before interpreting any readings.

A static build runs with historical traffic and schedule data only. Keep the Python helper, local cache, credential file and Node server outside all static deployments. The loopback adapter is for a local player.

### Live traffic on Vercel

The public game uses a same-origin Node function at `/api/observations`. It accepts only numeric IDs from the packaged road, junction, area and bus lists. It returns projected positions without bus identifiers, link speeds and matched signal phases. It discards expired or conflicting readings. Vercel caches repeated requests and each running instance limits bursts. The operator's API quota is shared across players. The game falls back to historical speeds, simulated lights and scheduled buses when feeds are unavailable.

1. Set `SEOUL_TDATA_API_KEY` as a sensitive production variable in Vercel for C-ITS. The public TOPIS and city dashboard endpoints need no key. Never prefix a key with `VITE_`.
2. Run `npm run build` and check the static files with `pipeline/release.mjs` as above. Then run `python3 pipeline/stage.py /path/to/linked-vercel-directory`. This adds the function and its allowlist to the clean Build Output directory. Keep the link file outside the static site.
3. Scan the staged output, deploy from that directory with `vercel deploy --prebuilt --prod --skip-domain`, check responses and the release files, then promote the verified deployment. The client enables the function on the project domain and its held deployments. Add any new production hostname explicitly in `src/city-life.ts`.

Run `python3 pipeline/topis_roads.py` to refresh the road directory using the native speed profiles. For terrain updates, run `python3 pipeline/native_terrain.py ../Seoul` with NumPy, then `node --import tsx pipeline/build_skyline.ts` and `node --import tsx pipeline/pack_trips.ts`. The tests compare the packed terrain and skyline with their source data.

To refresh the derived assets from an existing native workspace, run `python3 pipeline/municipal.py` with the native field pipeline dependencies, and `python3 pipeline/topis_schedule.py` for the official timetable snapshot. Rebuild after refreshing.

## Run a driving experiment

After the game loads, open the browser console and use the local interface.

```js
const agent = window.SeoulAgent
const { starts, ends } = await agent.routes()
await agent.start(0, 11, true)
agent.status()
agent.field()
agent.market()
agent.manual()
agent.result()
```

The arguments are the origin ID, destination ID and whether to enable the pilot. Starting a trip places the car at a clear point near the route origin. After that the controller sends steering, throttle and brake inputs through the player physics. Status reports position in local metres (x east, z south), yaw in radians, speed and limit in m/s, elapsed simulation seconds, distance travelled, route progress and tracking error in metres, contacts and takeovers. The origin of the map is 37.574° N, 126.977° E. Use these results for simulation only.

## Data and verification

[DATA.md](DATA.md) lists what is measured and what is inferred. `pipeline/tunnels.py ../Seoul` exports road tunnels from the Unreal levels. After it, run `buried_ways.ts` (surface roads that really run underground), `viaduct_piers.ts` (metro piers clear of the lanes) and `avenue_ends.ts` (where the city-centre lanes meet the street traffic) with `node --import tsx pipeline/<name>`. `node --import tsx pipeline/drive_traffic.ts 1/40` drives a share of the 286 routes without a browser, through simulated traffic, and reports contacts and jams.

`pipeline/pack_sky.ts` packs `sky.hdr` into the smaller `sky.bin` that players download, and checks that every pixel is equal. `pipeline/drive_traffic.ts` drives routes through simulated traffic. Set `SEED` and `TRAFFIC_KST` to try other random traffic and other hours, for example `SEED=991 TRAFFIC_KST=2026-12-26T14:00:00+09:00`.

After changing tiles, routes or shop records, run `node --import tsx pipeline/pack_city.ts` and `node --import tsx pipeline/pack_trips.ts`.

WebGL 2 is the only renderer. `benchmark/` compares it with WebGPU on real tiles; WebGPU saved under 1 ms per frame at best on an Apple M4 Pro, and the custom surface shaders have no WebGPU version.

This Three.js and Vite client uses derived data from the native project at revision `374fb76`. It has its own rendering, traffic and physics. Materials, façades, vegetation, landmark geometry, tunnels, grade separation and street furniture can differ from the native build and current Seoul. Signal timing is simulated when no current, direction-matched C-ITS phase is available. The pilot can encounter discrepancies between the native paths and the browser collision geometry.

- `public/data/edition.json` records the import. The 762 tiles cover 25 districts. The import includes 50,425 height updates, 482 footprint corrections, 93 road adjustments, 208,483 pedestrian segments and 12,708 crossing records. The client selects nearby pedestrians and retains custom streetscape work in the central district.
- `pipeline/routes.py ../Seoul` run with Python 3 and a C++20 compiler rebuilds 26 × 11 paths and checks each hash and distance against the native reports. The browser reads individual routes on demand.
- `npm run test:routes` drives all paths with the vehicle dynamics, simulated stops and an empty road. It excludes parked cars, other traffic, building collisions and rendering, so a pass does not prove that a trip can be finished in the game. The production browser also needs interactive testing.
- `npm run --silent test:traffic > trips.jsonl` replays the 33 known problem routes and all 26 Yonsei origins. It checks 56 unique trips with parked cars, moving traffic and walls. Use `-- --remaining` for the other 230 or `-- --all` for all 286. Set `JOBS=2` to limit CPU use. These longer simulations use a fixed seed and omit pedestrians and the browser's refined stop bars.
- `npm run test:traffic -- --report trips.jsonl` checks saved results for missing trips, contacts and incomplete drives. Pass the same route selection when checking a report, e.g. `npm run test:traffic -- --remaining --report remaining.jsonl`. To investigate a failure, run `TRACE=1 node --import tsx pipeline/drive_traffic.ts 1/1 8-8` with the failing route ID. The first contact includes position, braking, signal and relative speed when available.
- The processed tiles in `public/` are ready to use. Recreating them from scratch with `pipeline/city.py` additionally needs the original browser base tiles and the matching native atlas input cache. Use `python3 pipeline/city.py ../Seoul /path/to/base-project /path/to/atlas-cache` followed by `node --import tsx pipeline/build_skyline.ts`. Keep these inputs separate from the output.
- Run `python3 pipeline/stage.py /path/to/linked-vercel-directory` to stage a clean build in an empty Vercel output directory. Scan the release files before publishing.


### Reproduce the full traffic check

[All 286 routes](../docs/checks/routes.csv) · [District observations](../docs/checks/districts.csv) · [Additional drives](../docs/checks/regressions.csv)

The [tested browser build](https://github.com/imbibekk/seoul-delivery/commit/67928bbc6638a9732e117f3f7b7774c4aad16c89) completed 286 routes with zero recorded contacts. Run these commands from `Web` after `npm ci` to repeat the scheduled traffic scenario.

```sh
SEED=17 TRAFFIC_KST=2026-12-23T18:00:00+09:00 npm run --silent test:traffic -- --all > all.jsonl
npm run --silent test:traffic -- --all --report all.jsonl
```

The headless check fixes the clock, traffic seed and time step. It exercises mapped speed profiles, traffic volume, scheduled stop calls, parked and moving vehicles, building collisions, tunnels and bridge separation. It uses raw signal records and excludes changing network observations, pedestrians, refined stop bars and rendering. Check live readings and keyboard or touch takeover separately in a browser.

The district check queried a road, a bus line serving each district, and a signal controller. Bus counts cover the selected line, which can cross district boundaries. Signal readings took a second attempt in Seongbuk and a different junction in Gwanak. The separate city hotspot feed matched links in 23 districts. TOPIS supplied road speeds in all 25.

The additional drives include seven scheduled replays and five replays with 626 measured link speeds held fixed. The CSV records how many of those links matched each drive. The live feeds change continuously, so the commands above reproduce only the scheduled scenario.
