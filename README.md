<p align="center">
  <a href="https://seoul-driving.vercel.app/"><img src="Web/public/seoul-driving-game.png" width="180" alt="Play Seoul Driving Game"></a>
</p>

<h1 align="center">Seoul Driving Game</h1>

<p align="center"><strong>A playable 3D replica of Seoul, built from real-world data.</strong></p>

<p align="center">
  🎮 <a href="https://seoul-driving.vercel.app/"><strong>Play online</strong></a> ·
  🎬 <a href="https://github.com/imbibekk/Seoul-Driving/releases/tag/seoul-in-game-4k">Watch the 4K cinematic</a> ·
  <a href="README.ko.md">한국어</a>
</p>

## The vision

We're building a virtual Seoul that anyone can explore, experiment with, and contribute to. Our goal is a shared 3D environment for games, AI agents, simulation, and urban research.

| 25 | 425 | 700,000+ | 286 |
|:---:|:---:|:---:|:---:|
| Districts | Neighborhoods | Building footprints | [Tested driving routes](docs/guide.md#data-and-verification) |

[![Watch the 60-second 4K tour of Seoul, filmed in the Unreal Engine edition](docs/images/seoul-in-game.jpg)](https://github.com/imbibekk/Seoul-Driving/releases/tag/seoul-in-game-4k)

## Built from real-world data

```mermaid
flowchart TD
    A["OpenStreetMap"] --> D["3D Seoul"]
    B["Seoul Open Data"] --> D
    C["Traffic & Transit Data"] --> D
    D --> E["Browser · Three.js"]
    D --> F["Unreal Engine 5"]
    E --> G["Games · AI Agents · Simulation"]
    F --> G
```

We use geographic data to model roads, buildings, terrain, crossings, and transit routes. The simulation uses live traffic observations where available. Some building heights, façades, and traffic patterns are estimates.

## What can you build?

| Area | Project ideas |
|---|---|
| 🎮 Games | Delivery missions, neighborhood tours, or multiplayer drives |
| 🤖 AI agents | Tests of navigation, driving, and spatial reasoning |
| 🚦 Simulation | Traffic flow, pedestrian movement, and public transport |
| 🏙️ Urban research | Studies of street accessibility and infrastructure |

## Get started

Install Node.js 24 and Git LFS. Local play requires no API keys.

```bash
git lfs install
git clone https://github.com/imbibekk/Seoul-Driving.git
cd Seoul-Driving/Web
npm ci
npm run dev
```

[Browser guide](Web/README.md) · [Unreal Engine](docs/guide.md#unreal-engine-edition) · [AI agents](docs/guide.md#run-an-agent) · [Data sources](Web/DATA.md)

## Help us build Seoul

We welcome developers, 3D artists, GIS specialists, AI researchers, and anyone who knows Seoul.

Found a road, building, or landmark that looks wrong? Send a screenshot with the location and what you expected to see. English and Korean are both welcome.

**[Report an issue](https://github.com/imbibekk/Seoul-Driving/issues/new)** · **[Contribute code](docs/guide.md#help-build-seoul)**

---

Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) and Seoul Metropolitan Government. [Browser credits](Web/ATTRIBUTION.md) · [Unreal and film credits](Seoul/CREDITS.md).
