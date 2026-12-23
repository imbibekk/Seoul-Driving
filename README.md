# Seoul Delivery · 서울

**English** · [한국어](README.ko.md)

**Drive through all 25 districts of Seoul in your browser.**

[Play now](https://seoul-delivery-web.vercel.app/) · [Help build Seoul](#help-build-seoul) · [Browser source and agent controls](Web/README.md) · [Run an agent](#run-an-agent)

Seoul Delivery is a playable 3D model of Seoul for games, urban simulation, and AI agent evaluation. Build a delivery mission across the Han River, then use the same streets to test whether a driving agent takes the right ramp.

[![A browser drive from Gwanghwamun toward Yonsei Main Gate](docs/images/browser-gwanghwamun.jpg)](https://seoul-delivery-web.vercel.app/)

## Your first drive

1. Choose **Routes → AI drive** for the 4.35 km trip from Gwanghwamun to Yonsei Main Gate. Steer or brake to take over.
2. Open **City life** or press **V** for road speeds and signal readings. Under **Buses**, select a district and pin a route to see recent bus positions on the minimap.
3. Open **Seoul map** and find a street you know. If a turn or building looks wrong, [send us the location and a screenshot](https://github.com/imbibekk/seoul-delivery/issues/new).

**How does live traffic work?** Vehicles are simulated. They use recent Seoul traffic speeds where the road segment and direction match. When readings expire, the game falls back to historical profiles where available. A live signal can affect a light only when the junction and approach match. [See sources and coverage](Web/DATA.md).

## Browser verification

The pilot completed **286 of 286 routes** on the [tested build](https://github.com/imbibekk/seoul-delivery/commit/67928bbc6638a9732e117f3f7b7774c4aad16c89), covering 3,804 km with zero recorded contacts across 26 origins and 11 destinations.

The full replay used a fixed weekday 6 p.m. traffic profile and excluded pedestrians and live feed updates. Separately, we sampled road speeds, bus positions and signal phases in all 25 districts and replayed five drives with a snapshot of measured speeds.

[Route results](docs/checks/routes.csv) · [District samples](docs/checks/districts.csv) · [Additional drives](docs/checks/regressions.csv) · [Reproduce the test](Web/README.md#reproduce-the-full-traffic-check)

## Unreal Engine edition

<p>
  <img src="docs/images/namsan.jpg" width="49%" alt="N Seoul Tower above the forested slopes of Namsan in the game">
  <img src="docs/images/line-2.jpg" width="49%" alt="A green Line 2 train crossing the Han River in the game">
</p>

The city runs offline in Unreal Engine 5.7 and streams **762 map tiles across all 25 districts**.

| Explore | What you can try |
| --- | --- |
| [Streets and landmarks](Seoul/Visitor%20drives.md) | Pick a start from 26 locations and a destination from 11 options. Compare the outbound and return routes through one-way streets and tunnels. |
| [Neighborhoods](Seoul/Neighborhoods.md) | Walk through 425 administrative neighborhoods with over 700,000 building footprints within Seoul. |
| [Transit](Seoul/Field.md) | Find a bus stop, follow a mapped bus route, or plan a metro journey using timetable data. |
| [Gameplay](Seoul/Rider.md) | Take a scooter shift with a café stop in each district or explore Hongdae on foot. |
| [Agent tools](Seoul/Tools/seoul_agent.py) | Search locations, inspect nearby traffic, plan a route, and track a simulated drive from Python or an MCP client. |

### How closely does it match Seoul?

Street geometry, building footprints, crossings, and transit data draw on Seoul Metropolitan Government, Seoul Metro, and OpenStreetMap records. Some building heights and façades are estimates. Traffic, pedestrians, and weather are simulated.

We [check selected routes against Kakao Map](Seoul/ROUTE_REVIEW.md). A route can pass a driving test and still be wrong on the ground. Local knowledge helps us find those gaps.

## Help build Seoul

**Know a street in Seoul?** [Report a mismatch](https://github.com/imbibekk/seoul-delivery/issues/new) in English or Korean. Include the nearest landmark or coordinates, your direction of travel, and what looks different in real life. A map link or a screenshot helps. No installation needed.

한국어로도 제보해 주세요. 위치와 이동 방향, 게임 속 모습이 실제 서울과 어떻게 다른지 알려 주시면 됩니다.

| If you work with… | A useful first contribution |
| --- | --- |
| Local geography or GIS | Pick one [flagged junction](Seoul/Reference/Pilot/Junctions/Deck%20review.csv). Check whether a railing blocks a turn or the roads pass at different heights. Include the approach and exit IDs. |
| 3D art or architecture | Improve one storefront, station entrance, or landmark. Share a before-and-after view from the same camera and credit your references. |
| TypeScript or Three.js | Reproduce a traffic issue using a [route ID](docs/checks/routes.csv) and add a test in [Web/tests](Web/tests). |
| AI or robotics | Specify one repeatable driving task with a start, destination, traffic conditions, and a measurable failure case. |
| C++ or Unreal Engine | Reproduce a [sidewalk conflict](Seoul/Footways.md) or a [route issue](Seoul/Reference/Pilot/Junctions/README.md). Add a regression check alongside the fix. |

**Submitting a change**

1. Fork the repository, create a branch, and keep the change focused on one location or behavior.
2. For new data or assets, document the source, date, license, and transformations. Only include material you can redistribute. Leave out API keys and personal data.
3. Target `web-realism` for changes to the live browser edition and `main` for native-only changes. Include the location or scenario, what changed, and how you tested it.

## Try the project

Install Git LFS before cloning. The checkout includes prepared city data and source assets. The engine and packaged game are separate.

```sh
git lfs install
git clone --branch web-realism https://github.com/imbibekk/seoul-delivery.git
cd seoul-delivery
git lfs pull
```

### Run the browser edition

Use Node.js 24 and open the URL printed by Vite. Local development uses historical traffic profiles and needs no API key. See the [browser guide](Web/README.md) for live feeds and agent experiments.

```sh
(cd Web && npm ci && npm run dev)
```

### Explore without Unreal

With Python 3.11 or later, look up Gwanghwamun and list the agent tools. The last command checks pedestrian routes and crossings across all 25 districts.

```sh
bash Seoul/Agent.command search 광화문
bash Seoul/Agent.command tools
bash Seoul/VerifyFootways.command --data-only
```

To reproduce the [route planning reports](Seoul/Reference/Pilot/Junctions/README.md), run `bash Seoul/Tests/check_routes.sh` with Clang, C++20, and zlib. These checks compare route plans, while in-game tests measure driving behavior.

### Build and play on macOS

Install Xcode and Unreal Engine 5.7. From the repository root, choose either command.

```sh
bash Seoul/Prepare.command    # Open the city in the editor
bash Seoul/BuildMac.command   # Package and verify a development app
```

Both scripts accept the engine directory as their first argument and default to `/Users/Shared/Epic Games/UE_5.7`. The build prints the path to `Seoul.app` under `Seoul-Builds/`. Open the app and press **F8** to choose a route, **R** to reverse it in the menu, and **Enter** to start. Drive with **WASD** or the arrow keys. **Space** brakes, **V** changes the camera, **M** opens the map, and **L** shows controls.

## Run an agent

<p>
  <img src="docs/images/gangnam.jpg" width="49%" alt="An agent driving through Gangnam with recorded speed and throttle displayed">
  <img src="docs/images/teheran-ro.jpg" width="49%" alt="A car on Teheran-ro in simulated rain">
</p>

Try a drive from **Gwanghwamun (광화문) to Yonsei Main Gate (연세대학교 정문)**. Replace the path below with the app path printed by the Mac build.

```sh
export SEOUL_APP="/absolute/path/to/Seoul.app"
bash Seoul/Agent.command --app "$SEOUL_APP" drive start-palace start-yonsei
```

The agent reports speed, remaining distance, and signal state. For a Model Context Protocol (MCP) client, run `bash Seoul/Agent.command --app "$SEOUL_APP" serve` over stdio from the repository root.

The `coverage` command requires `Seoul/Reference/Pilot/Drives.csv`, a separate archive omitted from this checkout.

### A first evaluation to build together

Can an agent complete the same trip in morning and evening traffic without human intervention? Record arrivals, red-light violations, and takeovers alongside the build commit, route IDs, and conditions. The goal is a repeatable benchmark across districts.

<details>
<summary>More driving shortcuts and checks</summary>

With `SEOUL_APP` set, run `bash Seoul/Field.command visitors` for the route menu. Replace `visitors` with `yonsei`, `return`, or `sajik-gate` for [specific routes](Seoul/Connections.md). Use `flyover` to resume near the Hyeonjeo exit, or `SEOUL_FULL_DETAIL=1 bash Seoul/Field.command flyover` for full graphics. When stopped on a GPS drive, **Shift+R** looks for a clear spot behind you and keeps the destination. **R** alone resets the drive.

Press **Shift+M** for transport, then **J** for junctions, **B** for buses, or **H** for the winter Hangang Bus schedule. See [morning commutes](Seoul/Commute.md), [skyline and river routes](Seoul/Skyline.md), [lighting and weather](Seoul/Lighting.md), and [Mac launchers](Seoul/MacLaunchers). Run `python3 Seoul/Tests/light.py` with NumPy and Pillow to check lighting across tile boundaries.

</details>

## Source and credits

[Unreal project](Seoul/Seoul.uproject) · [C++ source](Seoul/Source/Seoul) · [Tools](Seoul/Tools) · [Tests](Seoul/Tests) · [Technical guide](Seoul/README.md)

Map data includes © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) and Seoul Metropolitan Government public data. See [source credits and asset licenses](Seoul/CREDITS.md) for attribution and dataset-specific terms. The repository currently has no project-wide software license.
