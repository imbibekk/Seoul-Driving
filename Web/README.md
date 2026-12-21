# Seoul Delivery in the browser

[Play in a WebGL 2 browser](https://seoul-delivery-web.vercel.app/) · [Map and asset credits](ATTRIBUTION.md)

Start at Gwanghwamun, open **Routes** to choose an itinerary, or use **Seoul map** to travel freely. The default drive runs 4.35 km to Yonsei Main Gate. The initial scene downloads detailed city blocks, materials and models. Later blocks load while you drive.

| Control | Action |
| --- | --- |
| WASD or arrows | Accelerate, reverse and steer |
| Space | Brake |
| G | Choose a route |
| C | Cycle chase, elevated and hood views |
| F / E | Enter or exit a vehicle / interact |
| M / R / Esc | Overview / reset / pause |

On touchscreens, use the controls at the bottom. In **AI drive**, steering, braking or accelerating returns control to you. **Report** saves a local JSON file with the current trip metrics. If the pilot stalls in traffic or meets a blocked lane, take over and drive past it.

## Run locally

Use Node.js 24 and run these commands from this directory.

```sh
npm ci
npm test
npm run test:routes
npm run dev
```

Run `npm run build` and `npm run preview` to test the production bundle. Deploy only the output in `dist/`. The static site has no backend and requires no API keys. Vite reads no environment files. Do not add credentials to the browser, assets, or build configuration. Optional live weather uses public Open-Meteo endpoints. Trains, traffic lights, pedestrians and vehicles are simulated.

## Run a driving experiment

After the game loads, open the browser console and use the local interface.

```js
const agent = window.SeoulAgent
const { starts, ends } = await agent.routes()
await agent.start(0, 11, true)
agent.status()
agent.manual()
agent.result()
```

The arguments are the origin ID, destination ID and whether to enable the pilot. Starting a trip places the car at a clear point near the route origin. After that the controller sends steering, throttle and brake inputs through the player physics. Status reports position in local metres (x east, z south), yaw in radians, speed and limit in m/s, elapsed simulation seconds, distance travelled, route progress and tracking error in metres, contacts and takeovers. The origin of the map is 37.574° N, 126.977° E. Use these results for simulation only.

## Data and verification

This Three.js and Vite client uses derived data from the native project at revision `374fb76`. It has its own rendering, traffic and physics. Materials, façades, vegetation, landmark geometry, tunnels, grade separation and street furniture can differ from the native build and current Seoul. Signal timing is simulated. The pilot can encounter discrepancies between the native paths and the browser collision geometry.

- `public/data/edition.json` records the import. The 762 tiles cover 25 districts. The import includes 50,425 height updates, 482 footprint corrections, 93 road adjustments, 208,483 pedestrian segments and 12,708 crossing records. The client selects nearby pedestrians and retains custom streetscape work in the central district.
- `pipeline/routes.py ../Seoul` run with Python 3 and a C++20 compiler rebuilds 26 × 11 paths and checks each hash and distance against the native reports. The browser reads individual routes on demand.
- `npm run test:routes` drives all paths with the vehicle dynamics, simulated stops and an empty road. It excludes occupied lanes, building collisions and rendering. The production browser also needs interactive testing.
- The processed tiles in `public/` are ready to use. Recreating them from scratch with `pipeline/city.py` additionally needs the original browser base tiles and the matching native atlas input cache. Use `python3 pipeline/city.py ../Seoul /path/to/base-project /path/to/atlas-cache` followed by `node --import tsx pipeline/build_skyline.ts`. Keep these inputs separate from the output.
- Run `python3 pipeline/stage.py /path/to/linked-vercel-directory` to stage a clean build in an empty Vercel output directory. Scan the release files before publishing.
