# Seoul Skyline · 서울

## Play on Mac

Open the signed local app for the regular game. To start at the bridge, close the app and double-click **Skyline.command** in the Seoul folder. The same launch script accepts an argument in Terminal.

| Start | Where it takes you |
|---|---|
| `./Skyline.command bridge` | Yongsan approach to Wonhyo Bridge. Follow the route to Yeouido. |
| `./Skyline.command lobby` | On foot at the river entrance of 63. |
| `./Skyline.command fireworks` | Yeouido, 27 September 2025, 20:00 KST. |
| `./Skyline.command drones` | Ttukseom, 7 September 2025, 20:00 KST. |
| `./Skyline.command 7` | A local walk in Gangnam. Use 1–25 in [map order](Lighting.md). |

Drive with WASD. Stop, press E to get out and walk to the glass doors facing the river. Press E when prompted. Walk forward to the lift, then use 1 for the observatory, 2 for the rooftop or G to return to the lobby. E cycles stops at the landing. Use W and S to walk, turn with A and D, and look with the mouse. B hides the overlay. Escape leaves the building. The event shortcuts start in photo mode. Look with the mouse, press Space to save a picture or Escape to return to street level. M opens the city map in regular play.

## What was measured

The existing [district geography](Neighborhoods.md), [geometry and lighting data](Lighting.md) and [credits](CREDITS.md) remain the foundation. The [63 development log](https://63.chamdom.ai/log/) inspired the visit and rendering work. This project uses original Unreal geometry, effects and shader code.

* The tower is aligned to [OSM way 64989671](https://www.openstreetmap.org/way/64989671), in the local east/south metre grid. Its centre is (−3242.255, 6028.14). The base spans about 44 by 60 m. The architectural height is [249.6 m](https://www.skyscrapercenter.com/building/building/891). The model divides the sides into 60 rows and 224 bays per row, with three openings at the top landing. Taper, mullions, colours and glass normal offsets are estimates.
* The route is computed from the directed road network. The bridge crossing is checked against the mapped alignment near (−2729, 5198). See [Wonhyo Bridge](https://www.openstreetmap.org/way/875036745) and the [nearby parking area](https://www.openstreetmap.org/way/394095881). Expansion joints follow the existing simulated pier spacing. They are illustrative.
* [63 SkyPicnic](https://63skypicnic.com/?locale=en) identifies the public visitor levels. The game reconstructs the 2026 visitor experience. The rooms, lift path, opening geometry, floor offsets and furnishings are estimates. The archive supplies 2025 weather and activity as lighting scenarios. It does not date the architecture.
* The event shortcuts use local hourly slots from the [Yeouido festival](https://hangang.seoul.go.kr/www/eventMng/detail.do?evntSn=319&mid=538) and [Seoul's drone show](https://english.seoul.go.kr/2025-drone-light-show-opens-on-september-7-to-paint-autumn-sky-featuring-kpop-demon-hunters/) at [Ttukseom](https://www.openstreetmap.org/way/172203046). Both centres are tested against the 2 m river mask. The displays repeat during the chosen hour. Patterns, sound, placement within the venue and duration are artistic approximations.
* For a visual reference, compare the game with [Sebastian Hoering's 2023 photograph of the Han and 63 Building](https://commons.wikimedia.org/wiki/File:63_Building.jpg). The viewpoint, date and exposure differ. No reference photograph is baked into the materials.

## Across all districts

The shared facade shader uses existing building profiles, a metric window grid, a skyline height field and the solar vector. Local activity and building use influence illuminated rooms. The glass, clouds, volumetric haze, lighting transitions, boats, wakes, rail reflections, street sounds and occupancy are simulations. River reflections sample heights and projected lights. They can miss small or occluded features. Exact window arrangements, human positions, current vessel tracks, store interiors and materials are unknown. The 25 café sites receive local lighting, interior trim and room acoustics. Other buildings have a mix of accessible scenes and simulated depth behind windows.

## Reproduce the checks

Run the scripts from this folder with the packaged application beside it. Python checks require NumPy and Pillow. The film encoder also needs ffmpeg. Set PYTHON to your Python executable if needed.

* `./VerifySkyline.command` checks a route sample, the parking approach, the lift trip, the water mask, ten views and ten stereo samples.
* `./VerifyLightStudy.command` checks the lighting tiles, joins, 130 renders and stereo samples. The views cover one stop per district plus Gwanghwamun. The first two captures exercise a street detail refresh at a fixed viewpoint.
* `./VerifyCity.command` and `./VerifyCoffee.command` exercise travel and the 25 café visits.
* `./RecordSky.command 0 landscape 144 4 2970` exports six seconds at 24 fps. Use `./RecordSky.command 7 portrait 1 16 2971` for a single multisampled Gangnam still. Site 0 is the tower, 1–25 follow map order and 26 selects Gwanghwamun. The last number is the zero-based hour of 2025 in Seoul. Output goes to Saved. Unreal retains the individual sample images in its MetroReview folder.
* Rebuild the materials with Tools/sky_material.py in Unreal 5.7 after the existing light bake. It runs the shared light graph generator and creates the glass and event materials. The packaged project includes the cooked game separately from editable assets.

Frame intervals recorded in the automated runs include scene updates and loading. They depend on hardware, window size and concurrent work. The sampling mode blends rasterized subframes in linear light and keeps stereo audio. It does not provide path tracing or a photogrammetric survey.
