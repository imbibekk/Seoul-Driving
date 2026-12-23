# Seoul Delivery · 서울

**English** · [한국어](README.ko.md)

Seoul Delivery is a playable 3D model of all 25 districts of Seoul. Explore familiar streets, build a delivery game, or compare how AI agents handle the same route through the city.

**[Play in your browser](https://seoul-delivery-web.vercel.app/)** · [Download the 4K video](https://github.com/imbibekk/seoul-delivery/releases/download/seoul-in-game-4k/Seoul-Modern-60s-4K.mp4) · [Get started](#get-started) · [Contribute](#help-build-seoul)

| [Play Seoul Delivery](https://seoul-delivery-web.vercel.app/) | [Seoul in Game · 4K film](https://github.com/imbibekk/seoul-delivery/releases/tag/seoul-in-game-4k) |
| --- | --- |
| <a href="https://seoul-delivery-web.vercel.app/"><img src="docs/images/browser-gwanghwamun.jpg" width="480" alt="Driving past Gwanghwamun in the browser"></a> | <a href="https://github.com/imbibekk/seoul-delivery/releases/tag/seoul-in-game-4k"><img src="docs/images/seoul-in-game.jpg" width="480" alt="Film cover with N Seoul Tower above Namsan"></a> |
| Start at Gwanghwamun in a WebGL 2 browser. | A 60-second tour filmed in the Unreal Engine edition. MP4, 177 MB. |

## Your first drive

Choose **English** or **한국어** when the game opens. You can switch languages during a drive.

1. Choose **Routes → AI drive** for the 4.35 km trip from Gwanghwamun to Yonsei Main Gate. Steer or brake to take over.
2. Open **City life** or press **V** for road speeds and signal readings. Under **Buses**, select a district and pin a route to see recent bus positions on the minimap.
3. Open **Seoul map** and find a street you know. If a turn or building looks wrong, [report the location and direction of travel](https://github.com/imbibekk/seoul-delivery/issues/new).

[Browser controls and development guide](Web/README.md) · [Run an agent](#run-an-agent)

## Data and verification

Roads, building footprints, crossings and transit routes draw on Seoul Metropolitan Government, Seoul Metro and OpenStreetMap records. Some building heights and façades are estimates. We [compare selected routes with Kakao Map](Seoul/ROUTE_REVIEW.md).

Vehicles are simulated. The browser uses recent road speeds where the road segment and direction match, and live signal phases where the junction and approach match. When observations expire, the game falls back to historical speeds where available and simulated lights.

| Browser check | Result |
| --- | --- |
| [Route replay](docs/checks/routes.csv) | The pilot completed **286 of 286 routes** across 26 origins and 11 destinations, covering 3,804 km with zero recorded contacts. |
| [Live traffic](docs/checks/districts.csv) | We sampled road speeds, bus positions and signal phases in all 25 districts. Availability varies by location and time. |
| [Additional drives](docs/checks/regressions.csv) | Seven replays used morning or weekend traffic. Five used a snapshot of measured road speeds. |

The full replay used a fixed weekday 6 p.m. traffic profile and excluded pedestrians and live feed updates. A route can pass the replay even if a turn restriction or lane layout differs from the real street.

[Tested build](https://github.com/imbibekk/seoul-delivery/commit/67928bbc6638a9732e117f3f7b7774c4aad16c89) · [Reproduce the test](Web/README.md#reproduce-the-full-traffic-check) · [Data sources and coverage](Web/DATA.md)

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

## Get started

Install Git LFS before cloning. The checkout includes prepared city data and source assets. The engine and packaged game are separate.

```sh
git lfs install
git clone https://github.com/imbibekk/seoul-delivery.git
cd seoul-delivery
git lfs pull
```

### Run the browser edition

Use Node.js 24 and open the URL printed by Vite. Local development uses historical traffic profiles and needs no API key. See the [browser guide](Web/README.md) for live feeds and agent experiments.

```sh
(cd Web && npm ci && npm run dev)
```

<details>
<summary>Explore map data and run checks with Python</summary>

With Python 3.11 or later, look up Gwanghwamun and list the agent tools. The last command checks pedestrian routes and crossings across all 25 districts.

```sh
bash Seoul/Agent.command search 광화문
bash Seoul/Agent.command tools
bash Seoul/VerifyFootways.command --data-only
```

To reproduce the [route planning reports](Seoul/Reference/Pilot/Junctions/README.md), run `bash Seoul/Tests/check_routes.sh` with Clang, C++20, and zlib. These checks compare route plans, while in-game tests measure driving behavior.

</details>

<details>
<summary>Build and play the Unreal Engine edition on macOS</summary>

Install Xcode and Unreal Engine 5.7. From the repository root, choose either command.

```sh
bash Seoul/Prepare.command    # Open the city in the editor
bash Seoul/BuildMac.command   # Package and verify a development app
```

Both scripts accept the engine directory as their first argument and default to `/Users/Shared/Epic Games/UE_5.7`. The build prints the path to `Seoul.app` under `Seoul-Builds/`. Open the app and press **F8** to choose a route, **R** to reverse it in the menu, and **Enter** to start. Drive with **WASD** or the arrow keys. **Space** brakes, **V** changes the camera, **M** opens the map, and **L** shows controls.

</details>

## Run an agent

For the browser edition, [start a drive from the console](Web/README.md#run-a-driving-experiment). The example below uses the native macOS app.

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

<details>
<summary>More driving shortcuts and checks</summary>

With `SEOUL_APP` set, run `bash Seoul/Field.command visitors` for the route menu. Replace `visitors` with `yonsei`, `return`, or `sajik-gate` for [specific routes](Seoul/Connections.md). Use `flyover` to resume near the Hyeonjeo exit, or `SEOUL_FULL_DETAIL=1 bash Seoul/Field.command flyover` for full graphics. When stopped on a GPS drive, **Shift+R** looks for a clear spot behind you and keeps the destination. **R** alone resets the drive.

Press **Shift+M** for transport, then **J** for junctions, **B** for buses, or **H** for the winter Hangang Bus schedule. See [morning commutes](Seoul/Commute.md), [skyline and river routes](Seoul/Skyline.md), [lighting and weather](Seoul/Lighting.md), and [Mac launchers](Seoul/MacLaunchers). Run `python3 Seoul/Tests/light.py` with NumPy and Pillow to check lighting across tile boundaries.

</details>

## Help build Seoul

**Know a street in Seoul?** [Report a mismatch](https://github.com/imbibekk/seoul-delivery/issues/new) in English or Korean. Include the nearest landmark or coordinates, your direction of travel, and what looks different in real life. A map link or a screenshot helps. No installation needed.

| Area | A useful first contribution |
| --- | --- |
| Local geography or GIS | Pick one [flagged junction](Seoul/Reference/Pilot/Junctions/Deck%20review.csv). Check whether a railing blocks a turn or the roads pass at different heights. Include the approach and exit IDs. |
| 3D art or architecture | Improve one storefront, station entrance, or landmark. Share a before-and-after view from the same camera and credit your references. |
| TypeScript or Three.js | Reproduce a traffic issue using a [route ID](docs/checks/routes.csv) and add a test in [Web/tests](Web/tests). |
| AI or robotics | Specify one repeatable driving task with a start, destination, traffic conditions, and a measurable failure case. |
| C++ or Unreal Engine | Reproduce a [sidewalk conflict](Seoul/Footways.md) or a [route issue](Seoul/Reference/Pilot/Junctions/README.md). Add a regression check alongside the fix. |

**Submitting a change**

1. Fork the repository, create a branch, and keep the change focused on one location or behavior.
2. For new data or assets, document the source, date, license, and transformations. Only include material you can redistribute. Leave out API keys and personal data.
3. Open a pull request against `main`. Include the location or scenario, what changed, and how you tested it.

## Source and credits

[Web source](Web/src) · [Browser credits](Web/ATTRIBUTION.md) · [Unreal project](Seoul/Seoul.uproject) · [C++ source](Seoul/Source/Seoul) · [Tools](Seoul/Tools) · [Tests](Seoul/Tests) · [Technical guide](Seoul/README.md)

Map data includes © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) and Seoul Metropolitan Government public data. See [source credits and asset licenses](Seoul/CREDITS.md) for attribution and dataset-specific terms. The repository currently has no project-wide software license.
