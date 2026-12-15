# Seoul After Dark · Light and weather

## Play on Mac

Open Seoul.app to drive. With the app closed, double-click Light.command to drive through 광화문 during the June rain. The map opens with **M**. Select a district and use **Shift + I** to walk through its neighborhoods. The visuals and stereo mix follow you across the map. For a particular light, run `./Light.command gold 7` in the Seoul project directory, for example, to start a walk in Gangnam at golden hour.

| Argument | Seoul time in 2025 | Weather series | Calculated solar altitude |
|---|---|---|---|
| sun | May 4, 15:00 | Clear, 18.9 °C | 50.4° |
| gold | May 4, 19:00 | Clear, 15.4 °C | 3.8° |
| rain | June 24, 20:00 | 3.5 mm rain, 22.7 °C | −1.3° |
| night | May 4, 21:00 | Clear, 12.3 °C | −17.3° |

The optional second argument is `plaza` or the one-based district number. Districts in menu order are Dobong, Dongdaemun, Dongjak, Eunpyeong, Gangbuk, Gangdong, Gangnam, Gangseo, Geumcheon, Guro, Gwanak, Gwangjin, Jongno, Jung, Jungnang, Mapo, Nowon, Seocho, Seodaemun, Seongbuk, Seongdong, Songpa, Yangcheon, Yeongdeungpo and Yongsan. A district walk uses a sidewalk start. The gallery cameras use the corresponding district driving starts.

## What comes from records

The rendering work draws on the [Afterlight development article](https://developers.openai.com/blog/building-afterlight-with-astra) as a technique reference. The Seoul code and art use the existing game's geometry and licensed assets. See [sources and credits](CREDITS.md), [building matches](Neighborhoods.md), the [weather source hashes](Reference/Pulse/Year.json), and the [tile manifest](Reference/Light/Transfer.json).

* **Light and shade.** A 2 m height field contains terrain and 708,132 opaque building shapes across the playable footprint and border tiles. It keeps the inner rings of courtyards. The full city model contains 708,822 footprints including shapes skipped by the light raster. Inputs include address and building register corrections where available. Many heights, colors, surface finishes and roof shapes remain inferred.
* **Indirect light.** A probe 1.2 m above ground every 4 m samples the horizon in 16 directions up to 156 m. Projected sky visibility, diffuse wall color and four directional wall responses are stored in two linear RGBA textures. Shared texels at each edge and corner are averaged before packaging. The runtime evaluates the first bounce with calculated sun azimuth, altitude, cloud cover and current surface color. This is a street-height approximation applied to nearby geometry, including upper walls. It does not reconstruct individual reflections in upper-storey glass.
* **Weather.** The 2025 replay uses [Open-Meteo historical reanalysis](https://open-meteo.com/en/docs/historical-weather-api) based on Copernicus data. One hourly series represents Seoul. Calculated sun position follows the local hour. Roughness changes with retained wetness and actual precipitation drives ripples. Wet surfaces use screen-space reflections with a height-map estimate outside the camera view. Reflected windows are approximate. Bright streaks also use world positions from an eight-source sample of headlights, nearby lights and signs. Source colors, rain pooling and local exposure are modeled.
* **Street surfaces.** Mapped roads retain their lane and speed markings. Pavement wear follows wheel paths, surface noise and edges. Paver and granite textures are representative finishes. The renderer uses sill geometry and panel coordinates to place runoff and wear. Small fragments follow the outer road polygons, with leaf clusters weighted toward tree positions. Scraps, dirt, stains, cracks, window lighting, storefront images and weathering are decorative. They do not establish that an object or business exists at a specific address.
* **Motion and sound.** The nearest moving beams cast dynamic shadows. Only two lights in the local pool cast these shadows to control cost. The stereo mix uses live simulated cars, the game's café sites, and mapped subway entrances. A sampled line through building footprints reduces direct sound and a pair of side probes controls delayed reflections. These are synthesized sounds. The game uses aggregate demand to animate crowds and traffic. It does not reproduce individual people, vehicles or measured acoustics. Existing film exports retain their previous audio.

## Reproduce the checks

The material assets and probe textures are included. Rebuilding the data is optional. Run `python3 Tools/light_bake.py /tmp/SeoulLightBake` with NumPy, clang++ and zlib to regenerate the probe fields. Run `Tools/light_material.py` as an Unreal 5.7 Python commandlet after the original city assets to regenerate four material graphs. Re-cook the project with `BuildMac.command` after changing them. Check the cook log for shader warnings because Unreal can otherwise package a fallback material.

Run `python3 Tests/light.py` to verify the 762 tile hashes, dimensions, sky and energy statistics and probe continuity across 1,442 adjacent pairs. Run `VerifyLightStudy.command` with the packaged Mac game, Python 3, NumPy and Pillow to capture four hours at 25 district driving starts plus Gwanghwamun. The script updates sky reflections synchronously for comparisons. During play, Unreal spreads sky updates over multiple frames, so reflections can take a moment to settle after a large time jump.

For each view, the game checks that tile transport loaded and records lamp and debris counts. It generates a 24 kHz stereo sample through the same mixer used during play. It checks one detail transition by rebuilding street trim first 38.15 m behind the player, then at the player, without changing the camera or advancing traffic. The image test flags excessive changes, blanks, repeated lighting states and large color jumps. Wind, temporal antialiasing and sky history can still move pixels. These samples cannot rule out every instance of clipping, flicker or missing map data. Run `VerifyCity.command` to test actual movement across a tile boundary and in every district.

The Gwanghwamun comparison flag `-BeforeLightStudy` disables the new transport contribution, low-sun adjustment, analytic wet reflections, moving spotlight shadows and curb fragments. It shares the revised renderer and assets. It is a controlled comparison inside this build.
