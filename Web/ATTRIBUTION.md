# Data and asset attribution

[Bilingual in-game credits](https://seoul-driving.vercel.app/credits.html) · [Downloadable map index and decoders](https://seoul-driving.vercel.app/map-data.json) · [Native and film sources](../Seoul/CREDITS.md)

## OpenStreetMap

© OpenStreetMap contributors. Original and derived map data are made available under the Open Database License (ODbL) 1.0.

- https://www.openstreetmap.org/copyright
- https://opendatacommons.org/licenses/odbl/1-0/
- Downloaded from the public Overpass API. Main snapshot timestamp: 2026-12-03T10:00:47Z. Bounding box: 37.567,126.970,37.582,126.984.
- Derived database: `public/data/gwanghwamun.json`, also available through the game's help dialog.
- This project is not endorsed by OpenStreetMap, Seoul Metropolitan Government, or the referenced inspiration projects.

## Road tunnels

- Mapped ways: OpenStreetMap contributors (ODbL, above). Portal positions, dimensions and lane counts were checked in the native project against 국토교통부 전국도로터널정보표준데이터 (Ministry of Land, Infrastructure and Transport), https://www.data.go.kr/data/15081955/fileData.do, 31 December 2025, KOGL Type 1 (공공누리 제1유형: 출처표시).
- Derived file: `public/data/seoul/tunnels.json`. Floor heights and clearances are model estimates.

## Building footprints and heights (Seoul)

Source: 국토교통부 GIS건물통합정보 (Ministry of Land, Infrastructure and Transport, GIS integrated building data, AL_D010), Seoul file of 2026-11-09, via V-World / 공공데이터포털.
Licence: 공공누리 제1유형 (Korea Open Government License Type 1, attribution).

- https://www.data.go.kr/data/15029175/standard.do
- Raw file stays outside the repository (`work/gis-building-raw/`). Merge: `scripts/merge_gis_buildings.py` (run after `scripts/build_seoul.py`).
- Footprints, storey counts, registered heights, use and block names come from this data. Buildings with a checked OSM height, palaces, city gates and modelled landmarks keep their OSM geometry.

## Ground and roofs

The browser build draws mapped surfaces with local materials. V-World was used as a visual reference for selected central sites. The browser does not request aerial tiles.

## Lanes and speed limits

Source: 국가표준노드링크 (national standard node-link network, MOCT_LINK, 2026-12-01), ITS 국가교통정보센터,
https://www.its.go.kr/opendata/opendataList?service=nodelink. Lane counts (LANES) and speed limits (MAX_SPD) matched onto the
motor-vehicle roads by `scripts/merge_nodelink.py`. Pedestrian and cycling segments retain their OSM widths. After merging roads and buildings, run `python scripts/build_site_fences.py` to rebuild construction boundaries with road and sidewalk clearance. Source files are kept in work/opendata/nodelink/ outside the repository.

## Street trees, crosswalks and bus stops

Source: 서울 열린데이터광장 (Seoul Open Data Plaza). We match and simplify these records for gameplay. Each linked dataset lists its terms.
- 서울시 가로수 위치정보 ([OA-23040](https://data.seoul.go.kr/dataList/OA-23040/S/1/datasetView.do), 2026): 287,635 registered street trees with species — `scripts/merge_street_trees.py`
- 서울시 자치구 횡단보도 정보 ([OA-22906](https://data.seoul.go.kr/dataList/OA-22906/S/1/datasetView.do), 2026): 40,281 crosswalks with pedestrian-signal flags — `scripts/merge_crosswalks_busstops.py`
- 서울시 버스정류소 위치정보 ([OA-15067](https://data.seoul.go.kr/dataList/OA-15067/S/1/datasetView.do), 2026-11): 11,215 bus stops with names and types — same script
Source files are kept in work/opendata/ outside the repository.

## Shop signs (storefront names and floors)

- 소상공인시장진흥공단 상가(상권)정보 (data.go.kr 15083033, 2026-09, 이용허락범위 제한 없음): 430,598 Seoul businesses with names,
  categories and registered floor (층정보) — `scripts/build_stores.py`. Street-level bays show ground-floor tenants; upper-floor
  tenants get window-band signs on their storey. Back-office trades without a shopfront are left out.
- OpenStreetMap shops (ODbL) are kept where the register has no similar name within 30 m (banks, chains, civic offices).

## Subway simulation

- Train positions and departures are simulated locally. No real-time feed is bundled.
- Track, stations and viaducts: OpenStreetMap contributors (ODbL), route=subway relations for Lines 1–9 — `scripts/build_subway.py`.

## Reference photographs

Visual comparison (not bundled) used Wikimedia Commons photographs, including "Sejong Center and MOFA along Sejong-daero in 2020" by 서울연구원 (CC BY 4.0).

## Live weather and air quality

Live Seoul mode requests current conditions for Seoul City Hall (37.5665 N, 126.978 E) from Open-Meteo's keyless public APIs at runtime; nothing is bundled.

- Weather data by [Open-Meteo.com](https://open-meteo.com/), licensed under CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/).
- Air quality (PM2.5/PM10) via the Open-Meteo Air Quality API, based on [Copernicus Atmosphere Monitoring Service (CAMS)](https://atmosphere.copernicus.eu/) forecasts. The game converts readings to visibility, haze and precipitation effects. [Open-Meteo air quality attribution](https://open-meteo.com/en/docs/air-quality-api).
- Sun position is computed locally with the NOAA solar-position equations; no service is used.

## Original artwork and code

The team created the game interface, engine sounds and procedural architecture. The asset sections below identify third-party models, textures, fonts and adapted software. No models, code, imagery, or textures were extracted from Anywhere, GTA Lisbon, Seoul Atlas, Google Maps, Naver, or Seoul S-Map.

## Libraries and fonts

- Three.js: MIT license. https://threejs.org/
- Vite: MIT license. https://vite.dev/
- TypeScript: Apache-2.0 license. https://www.typescriptlang.org/
- DM Sans and Manrope: Google Fonts, SIL Open Font License. Font loading is optional; system fallbacks are supplied.

## Visual and geographic references

- Anywhere Gwanghwamun demo: https://x.com/Nal_uh/status/2128170800398418315
- Seoul's official Gwanghwamun Square site: https://uri.seoul.go.kr/ghm-eng/main.do
- Seoul Atlas: https://seoul-3d-atlas.synabreu.chatgpt.site/

References guide interpretation only; they are not incorporated asset sources.

## City-wide expansion

Seoul boundary, 25 district polygons, additional roads/buildings and land-use geometry are derived from the Geofabrik South Korea OpenStreetMap extract, downloaded 2026-12-03: https://download.geofabrik.de/asia/south-korea.html. © OpenStreetMap contributors, ODbL 1.0. Original PBF SHA-256 is preserved in `public/data/seoul/manifest.json`. The OSM-derived database is available under ODbL 1.0. The website serves compressed tiles, route data, an index and decoding instructions. Separate provider terms apply to other inputs. No claim of exhaustive physical-building coverage is made.

Terrain Tiles accessed 2026-12-03 from https://registry.opendata.aws/terrain-tiles/. Mapzen Terrain Tiles; global GMTED2010 and SRTM terrain data courtesy of the U.S. Geological Survey; global ETOPO1 terrain data from the U.S. National Oceanic and Atmospheric Administration. Attribution reference: https://github.com/tilezen/joerd/blob/master/docs/attribution.md. Twelve Terrarium tiles at zoom 11 were decoded and sampled onto a 50 m grid; the core plaza is deliberately flattened.


## Street material and sky assets (realism pass)

CC0 assets from Poly Haven, served locally. Original map URLs are recorded in `public/materials/sources.json`.
- [Asphalt 02](https://polyhaven.com/a/asphalt_02), Rob Tuytel: diffuse, normal and roughness textures.
- [Concrete Pavement](https://polyhaven.com/a/concrete_pavement): diffuse, normal and roughness textures.
- [Kloofendal 48d Partly Cloudy (Pure Sky)](https://polyhaven.com/a/kloofendal_48d_partly_cloudy_puresky), Poly Haven, CC0: sky-only lighting environment. The game turns it so its sun matches the scene sun and softens its blue. This is a generic sky environment, not imagery of Seoul.
- [CC0 asset license](https://polyhaven.com/license).

### Vehicles and shaders from the native build

The models in public/models/fleet are exported from this project's Unreal build and compressed for the web. The fastback, silver sedan and taxi adapt [Mint](https://mint.gg/free-3d-models) models marked [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/); the crossover, hatch and truck are project models. See ../Seoul/CREDITS.md. Registration numbers are generated and do not refer to real vehicles.

Distant versions are baked by pipeline/bake_far_cars.mjs. The King Sejong and Admiral Yi Sun-sin monuments are original interpretations generated by pipeline/sculpt_statues.mjs, not scans of the real statues.

The walking people, their clothes, bags and gaits come from the native game (public/models/people, baked by pipeline/bake_citizens.mjs). Their source meshes are CC0 models from Mint (https://mint.gg/free-3d-models): Korean man in casual clothes, Korean woman in casual clothes, Realistic young man in hoodie, Tourist with camera, Walking pedestrian man, Walking pedestrian woman, Woman in winter coat and Woman with shopping bags; see the native game's Seoul/CREDITS.md. Three of them only stand still in the native game; their walks are made by pipeline/walk_more_citizens.py with the native gait. The seated bus and taxi passengers and the bus driver (public/models/bus-riders.glb, public/materials/bus-riders.webp) are cut from the same models by pipeline/bake_seated.mjs.

Eleven more townspeople (person8 to person18) and their recorded walks come from the Microsoft Rocketbox Avatar Library (https://github.com/microsoft/Microsoft-Rocketbox), Copyright (c) 2020 Microsoft, MIT License; the licence text is in public/models/people/ROCKETBOX-LICENSE.txt. Posed by pipeline/pose_townspeople.py, textured by pipeline/dress_townspeople.py and packed by pipeline/bake_citizens.mjs: simplified, scaled slightly, some clothes recoloured and some heads exchanged between avatars.

The driver's cabin (public/models/cockpit.glb, packed by pipeline/bake_cockpit.mjs), its instruments and the rain on its windscreen come from the native game.

Window interiors, street reflections and standing water adapt the project's own Seoul/Tools/facade.ush and boulevard.ush.

Distant skyline massing derives from the same OSM snapshot as the street tiles. Nearby geometry remains authoritative; distant buildings use simplified bounds.


Landmark interpretations use OSM footprint locations. Lotte World Tower is modeled at 555 m ([Lotte Construction](https://www.lottecon.co.kr/Medias/tower_intro_design)); N Seoul Tower at 236.7 m, comprising 135.7 m body and 101 m steel tower ([tower operator](https://www.nseoultower.co.kr/eng/global/intro2.asp)). The 63 Building uses its OSM 252 m height. These are authored geometric interpretations, not architectural surveys or scans.

## Façade and streetscape pass (0.4)

Additional locally served Poly Haven CC0 materials: [Brick Wall 001](https://polyhaven.com/a/brick_wall_001), [Concrete Wall 006](https://polyhaven.com/a/concrete_wall_006), and [Pavement 03](https://polyhaven.com/a/pavement_03). Source download URLs and license labels are in `public/materials/sources.json`. Brick/concrete diffuse and normal maps are mapped in world metres; concrete is recolored for façade variation. These are material references, not photographs of the particular Seoul buildings.

Bus-stop positions, names and recorded shelter tags are derived from the same OSM extract (9,763 bus-stop nodes, 1,054 tagged `shelter=yes`; these are mapped features, not an assertion of current exhaustive coverage). A nearby road projection places each rendered sign outside the carriageway. Shelter geometry is interpretive and generated only where the shelter tag is affirmative. Store names, storefront interiors, awnings, air conditioners, benches, bins, utility boxes, supplemental street trees and leaf textures are authored/procedural illustrative details, not surveyed business or furniture records.

GTA Lisbon / Sete Colinas (https://gtalisbon.vercel.app/) was visually consulted for street-level material depth, shadows and restrained HUD. No code, models, images or textures were copied from that game.

## Gwanghwamun heritage surfaces

The Uijeongbu court and its visible foundation markers were traced from V-World aerial imagery and interpreted using Seoul Metropolitan Government's site plan and photographs. The palace terrace and court use locally processed CC0 sand and grass detail maps. [Seoul Metropolitan Government](https://mediahub.seoul.go.kr/archives/2011469) · [V-World](https://www.vworld.kr/) · [Coast Sand 05](https://polyhaven.com/a/coast_sand_05) · [Grass Ground](https://polyhaven.com/a/grass_ground)

## Street tree bark

The street trees use local 512-pixel diffuse and OpenGL normal maps derived from Poly Haven's CC0 scans. The register identifies maple by a broad species category. The trident maple material represents that category, and the brown bark stands in for ginkgo and elm. [Japanese Zelkova Bark](https://polyhaven.com/a/japanese_zelkova_bark) · [Bark Platanus](https://polyhaven.com/a/bark_platanus) · [Sakura Bark](https://polyhaven.com/a/sakura_bark) · [Trident Maple Bark](https://polyhaven.com/a/trident_maple_bark) · [Bark Brown 01](https://polyhaven.com/a/bark_brown_01)

## Kyobo entrance materials

The modeled lobby uses CC0 marble and oak scans from Poly Haven. Kyobo's gallery provided architectural reference for the entrance. The glazing reflects panoramic captures rendered inside the game. [Marble Tiles](https://polyhaven.com/a/marble_tiles) · [Oak Veneer 05](https://polyhaven.com/a/oak_veneer_05) · [Kyobo building gallery](https://www.kyobobldg.co.kr/en/intro/gallery)

The two roadside lawns beside Kyobo use CC0 color scans of grass and leaf litter from Poly Haven. The soil coverage around individual trunks is an artistic estimate. [Grass Ground](https://polyhaven.com/a/grass_ground) · [Brown Mud Leaves 01](https://polyhaven.com/a/brown_mud_leaves_01)

## Bus passengers and driver

The four heads in the [Blender source](art/seoul-bus-heads.blend) derive from MakeHuman’s CC0 base mesh, age and facial morphs, short and bob hair, low-poly eyes, and skin and eye textures. The game uses a reduced mesh and a shared texture atlas. Clothing, seated poses and the driver’s uniform were modeled for Seoul Drive. [MakeHuman base and morphs](https://github.com/makehumancommunity/makehuman/tree/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/makehuman/data) · [MakeHuman core assets](https://static.makehumancommunity.org/assets/assetpacks/makehuman_system_assets.html) · [MakeHuman licensing FAQ](https://www.makehumancommunity.org/mpfb/faq/build_other_chargen.html)

## Sejong-daero road surface

The boulevard uses Dimitrios Savva’s CC0 Clean Asphalt scan at its published 2.1 m width. The game uses local colour, OpenGL normal and roughness derivatives. The Jongno gutter uses original plate and slot artwork over grain derived from Poly Haven's Concrete Wall 006. The curb geometry and cover spacing are interpreted from Sgroey’s August 2024 street photograph. [Clean Asphalt](https://polyhaven.com/a/clean_asphalt) · [Concrete Wall 006](https://polyhaven.com/a/concrete_wall_006) · [Sejong-daero looking north](https://commons.wikimedia.org/wiki/File:Sejong-daero_looking_north.jpg)

## Walking commuters

The two garments, denim, shoes, exposed skin and deform weights in the [editable Blender file](art/seoul-commuters.blend) use MakeHuman's CC0 system assets. The garments are male_casualsuit03 and male_casualsuit05, fitted to two body shapes. Foot placement, articulated grips, clothing color variants and bags were made for Seoul Drive. [MakeHuman system assets](https://static.makehumancommunity.org/assets/assetpacks/makehuman_system_assets.html) · [MakeHuman default rig and weights](https://github.com/makehumancommunity/makehuman/tree/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/makehuman/data/rigs)


The Gwanghwamun pilot's 708 and 601 route numbers, stop identities and directions use Seoul Metropolitan Government's bus route stop sequence workbook dated 2 November 2026 ([OA-1095](https://data.seoul.go.kr/dataList/OA-1095/S/1/datasetView.do)). The exterior pixels and artwork on the buses are original. [Seoul data record](https://data.seoul.go.kr/dataList/[OA-1095](https://data.seoul.go.kr/dataList/OA-1095/S/1/datasetView.do)/F/1/datasetView.do)

## Browser edition

The city overlays and 286 itineraries come from the Seoul Driving Game native project. See [native source notes](../Seoul/README.md), [footways](../Seoul/Footways.md) and the [route data](../Seoul/Reference/Pilot/Junctions/README.md). References to scripts in the original map credits describe the source data preparation. The browser pipeline and final processed data are included here.

The interface fonts DM Sans and Manrope (src/fonts) are licensed under the [SIL Open Font License 1.1](https://openfontlicense.org).

## Walking, roads and transit

The browser imports pedestrian paths, crossings and route corrections from the native project. The [walking inventory](../Seoul/Footways.md#data-sources) credits Seoul Metropolitan Government, Seoul T-GIS, T-Data and OpenStreetMap via BBBike. The [street and transit sources](../Seoul/CREDITS.md#street-and-transit-data) include Seoul T-Data intersection layers 10144–10147 and BIS bus geometry 52, 55, 58, 62 and 63. We project, align, filter and simplify paths. The [road review](../Seoul/CREDITS.md#road-survey-and-junction-review) credits NGII and the KoreaWorld conversion by yj-yu. Kakao Map was a visual comparison for selected routes.

## Browser traffic and market

- Seoul Metropolitan Government, [TOPIS](https://topis.seoul.go.kr/) 2025 traffic volume and speed series, [Seoul Open Data](https://data.seoul.go.kr/) service link geometry and mapping ([OA-15060](https://data.seoul.go.kr/dataList/OA-15060/F/1/datasetView.do), [OA-15061](https://data.seoul.go.kr/dataList/OA-15061/S/1/datasetView.do)), and route sequences ([OA-1095](https://data.seoul.go.kr/dataList/OA-1095/S/1/datasetView.do)). Native provenance is recorded under `../Seoul/Reference/Field` and `../Seoul/Reference/Pulse`.
- Service windows, intervals and recent bus positions from the [TOPIS Bus Map](https://topis.seoul.go.kr/map/openBusMap.do). Window snapshot dated 2026-12-23.
- Recent road speeds from [Seoul Real-Time City Data](https://data.seoul.go.kr/dataList/OA-21285/A/1/datasetView.do) and the [city dashboard](https://data.seoul.go.kr/SeoulRtd/). Through phases and countdowns from the C-ITS signal controller service via [Seoul T-Data, C-ITS 10381](https://t-data.seoul.go.kr/dataprovide/trafficdataviewopenapi.do?data_id=10381). These observations can differ from conditions on the ground.
- [Welcome to Seoul](https://welcometoseoul.itch.io/welcome-to-seoul) inspired a walkable seasonal market with a puzzle and traditional game. This browser edition uses its own scenes, characters, writing, code and chimes.
