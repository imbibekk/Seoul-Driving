# Seoul Driving · Unreal edition

## District review

[Street details](<Reference/Pilot/Grounding/Street details.csv>), [Seoulgyo](Reference/Pilot/Grounding/Seoulgyo.csv) and [Jamwon](Reference/Pilot/Grounding/Jamwon.csv) record visual checks against [Kakao Map Roadview](https://map.kakao.com/) with links and capture months. Additional checks cover [street widths](<Reference/Pilot/Grounding/Street widths.csv>), [stream banks](<Reference/Pilot/Grounding/Stream banks.csv>), [junctions](Reference/Pilot/Grounding/Junctions.csv), [ramp landings](Reference/Pilot/Grounding/Landings.csv), [Bomun-ro](Reference/Pilot/Grounding/Bomun.csv), [school crossings](<Reference/Pilot/Grounding/School streets.csv>), [elevated rail](<Reference/Pilot/Grounding/Rail views.csv>), [station façades](Reference/Pilot/Grounding/Stations.csv), [river crossings](Reference/Pilot/Grounding/Channel.csv) and the [Guro Digital Complex footbridge](<Reference/Pilot/Grounding/Guro footbridge.csv>). The [route comparisons](<Reference/Pilot/Grounding/Kakao comparisons.csv>) are observations of suggested journeys. The in-game street network uses local road and terrain records. Kakao imagery and map tiles are excluded from the game and review gallery.

[OpenStreetMap contributors](https://www.openstreetmap.org/copyright) supplied the map ways used to reconstruct the Seoulgyo slip road and extend the rail alignments. The [platform outlines](Reference/Metro/Platforms.json) are a local projection of 26 OpenStreetMap ways, © OpenStreetMap contributors, [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). [Seoul Metro](https://data.seoul.go.kr/dataList/OA-12034/F/1/datasetView.do) supplies station distances and running times. The [Seoul Metropolitan Government crossing register](https://data.seoul.go.kr/dataList/OA-23081/F/1/datasetView.do) and [T-GIS survey](https://data.seoul.go.kr/dataList/OA-15554/A/1/datasetView.do) inform the side-street approach at Jamwon. The stopping distance and deck elevations are modeled. See the [verification guide](Realism.md) for scope.

[Water walks](Reference/Metro/WaterWalks.json) records OpenStreetMap way identifiers, surface tags and the results of testing their overlap with the game's water mask. The data is available under [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). The game estimates support spacing, profiles, finishes without a surface tag and the shared width of closely paired foot and cycle paths. Three pairs share decks. Paths outside the playable boundary provide scenery along the banks.

[Field observations](<Reference/Pilot/Grounding/Water walks.csv>) include the west and north sides of Techno Cube, Seoul National University of Science and Technology. The [university directory](https://www.seoultech.ac.kr/site/www/intro/map/building_info.jsp?id=062&pic=SNUST1610347638139.JPG) and [university photo index](https://www.seoultech.ac.kr/intro/infobox/picture/?bidx=896690&bnum=58652&do=commonview) identify building 62 and its public lobby. OpenStreetMap [way 579071101](https://www.openstreetmap.org/way/579071101) provides the footprint. Nodes [13830228075](https://www.openstreetmap.org/node/13830228075) and [13823331295](https://www.openstreetmap.org/node/13823331295) locate the entrances. The lobby connection, furniture and dimensions are modeled. The model keeps the existing overall height estimate. Upper floors are exterior scenery.

### One-way streets and divided-road crossings

[Street sources](<Reference/Pilot/Grounding/Alley sources.csv>) list 1,486 one-way residential map ways from © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) under [ODbL 1.0](https://opendatacommons.org/licenses/odbl/). These ways had no recorded width or lane count in the source extract. The import had turned a default 5.76 m width into two parallel traffic lanes. The game now estimates a single moving lane on 1,473 ways and keeps the previous layout on 13 uncertain ways. The [clearance offsets](<Reference/Pilot/Grounding/Alley clearance.csv>) measure the game's collision geometry. They are independent of the original map coordinates.

The geometry review used [NGII high-definition road data](https://www.data.go.kr/data/15059912/fileData.do) via the [KoreaWorld A2 and B2 conversion](https://github.com/yj-yu/koreaworld-rpg/tree/9eba4c7b370fa43f542f35eeb05b436834c109d1), [input hashes](<Reference/Pilot/Grounding/Alley inputs.json>) and [lane records](<Reference/Pilot/Grounding/Alley lane records.csv>). Kakao Roadview provided spot checks of [alleys](Reference/Pilot/Grounding/Alleys.csv), [junctions](<Reference/Pilot/Grounding/Alley junction checks.csv>), [approaches](<Reference/Pilot/Grounding/Narrow approaches.csv>) and [turns](<Reference/Pilot/Grounding/Alley turns.csv>). A check documents the scene visible near the linked location and date. It cannot establish every street's current lane count.

At [Wiryeseong-daero](<Reference/Pilot/Grounding/Junction holds.csv>) a registered crossing spans two carriageways. The matching test uses Seoul's [A058 painted stop lines](https://data.seoul.go.kr/dataList/OA-15537/S/1/datasetView.do), the crossing width, approach directions and connected road segments. The [crossing table](Reference/Pilot/WalkClocks.json) contains 1,871 matched approaches at 1,870 crossings. These matches coordinate simulated requests with signal phases. The game still checks occupancy and gives priority to observed signal data when available.

From this directory run `python3 Tools/realism_alleys.py --check` to reproduce the lane table and `python3 Tools/pilot_walk_clocks.py --capture` to regenerate the signal evidence. The packaged test `-BendReview -AlleyTurns -OriginalCorners` compares candidate steering offsets on the affected Yonsei approaches. It uses short extracts of the routes. Full traffic replays test how the controller handles the actual journey.

## Gwanghwamun to Yonsei

[Road connection records and adjustments](Connections.md) use the [Seoul T-Data junction map](https://t-data.seoul.go.kr/dataprovide/trafficdataviewfile.do?data_id=10144), [national ITS road links](https://www.its.go.kr/opendata/opendataList?service=nodelink) and 국토교통부 [전국도로터널정보표준데이터](https://www.data.go.kr/data/15081955/fileData.do) under [KOGL Type 1](https://www.kogl.or.kr/info/licenseType1.do). Road and gate geometry © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). The portable project contains the derived map data. Routes, fitted heights, traffic, scene captures and the interactive map are adaptations for gameplay.

# Sidewalks and crossings

The [walking guide](Footways.md#data-sources) lists the Seoul Metropolitan Government pedestrian network, sidewalk and crossing inventories, T-GIS pavement markings, traffic geometry from Seoul T-Data and streets and footpaths © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/). The guide distinguishes measured geometry, map tags, derived clearances and simulated movement. The [source ledger](Reference/Footways/Sources.json) identifies the snapshots used.

# Street and transit data

The [field guide](Field.md) describes the joins and the differences between recorded, observed and simulated values. These layers use data from the Seoul Metropolitan Government, Seoul Metro, Seoul TOPIS, Seoul T-Data, the C-ITS provider, VWorld and OpenStreetMap contributors. The project reformats, filters, aligns and subdivides the source records. Visit each catalogue for its dates and attribution terms. The version here uses the files checked on 16 December 2026.

* **Junctions and crossings** · Seoul T-Data [intersection centres](https://t-data.seoul.go.kr/dataprovide/trafficdataviewfile.do?data_id=10144), [lanes](https://t-data.seoul.go.kr/dataprovide/trafficdataviewfile.do?data_id=10145), [permitted connections](https://t-data.seoul.go.kr/dataprovide/trafficdataviewfile.do?data_id=10146) and [lane node offsets](https://t-data.seoul.go.kr/dataprovide/trafficdataviewfile.do?data_id=10147). Seoul C-ITS [signal and residual time](https://t-data.seoul.go.kr/dataprovide/trafficdataviewopenapi.do?data_id=10381) and [direction diagram](https://t-data.seoul.go.kr/dataprovide/download.do?id=10000) provide reference indications that may lag or differ from actual lights. Seoul [crosswalk register](https://data.seoul.go.kr/dataList/OA-23081/F/1/datasetView.do) supplies the pedestrian positions and names.
* **Buses** · Seoul [bus route and stop list](https://data.seoul.go.kr/dataList/OA-1095/S/1/datasetView.do) with Seoul T-Data BIS [link inventory](https://t-data.seoul.go.kr/dataprovide/trafficdataviewfile.do?data_id=52), [median-lane flags](https://t-data.seoul.go.kr/dataprovide/trafficdataviewfile.do?data_id=55), [route nodes](https://t-data.seoul.go.kr/dataprovide/trafficdataviewfile.do?data_id=58), [section links](https://t-data.seoul.go.kr/dataprovide/trafficdataviewfile.do?data_id=62) and [spatial links](https://t-data.seoul.go.kr/dataprovide/trafficdataviewfile.do?data_id=63). The T-Data download pages show attribution terms. Shape matching is an adaptation for gameplay.
* **Hangang Bus** · Seoul Metropolitan Government [winter service notice](https://scpm.seoul.go.kr/seoul-policy/evt0324) and [official timetable](https://scpm.seoul.go.kr/grip/rest/image/70ad018b6237693c448aedb0c3225ed2/18431). Dates, times and transfer duration are transcribed as facts. The map uses OA-1095 landing coordinates with a simulated course. The published promotional image is excluded.
* **Rail** · Seoul Metro [interstation distances and times](https://data.seoul.go.kr/dataList/OA-12034/F/1/datasetView.do) and [timetable](https://data.seoul.go.kr/dataList/OA-22522/F/1/datasetView.do), with Seoul [train position reports](https://data.seoul.go.kr/dataList/OA-12601/A/1/datasetView.do). The transit base, route shapes and exits include © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/).
* **Roads and areas** · [Seoul TOPIS road speeds](https://topis.seoul.go.kr/refRoom/openRefRoom_1.do), Seoul [service link vertices](https://data.seoul.go.kr/dataList/OA-15060/F/1/datasetView.do), [standard link mapping](https://data.seoul.go.kr/dataList/OA-15061/S/1/datasetView.do), [city areas and current conditions](https://data.seoul.go.kr/dataList/OA-21285/A/1/datasetView.do), [line inventory](https://data.seoul.go.kr/dataList/OA-15537/S/1/datasetView.do), [pavement inscriptions](https://data.seoul.go.kr/dataList/OA-15535/S/1/datasetView.do), [road signs](https://data.seoul.go.kr/dataList/OA-15017/A/1/datasetView.do) and [bus lane notice](https://data.seoul.go.kr/dataList/OA-12871/F/1/datasetView.do). The optional address label uses the [VWorld platform](https://www.vworld.kr/). No map imagery or key is shipped by that integration.

# Seoul Rider

The additional [mapped street points and Red Road plaza boundaries](Reference/Streets/Field.json) are © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) under [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). The café and building credits below also apply. The [official MUSINSA GARAGE listing](https://locations.musinsa.com/ko/mssgg) supplies the venue name, address and floor. The associated building follows the [Seoul building register](https://data.seoul.go.kr/dataList/OA-22424/S/1/datasetView.do).

[B-Side Seoul](https://bsideseoul.com/) inspired the street-level scope. No site game assets, dialogue, recordings or code are included. The scenes use the project's existing city and pedestrian assets, new procedural geometry, synthesized sound and optional macOS Korean speech. Jobs and interior arrangements are fictional. No business endorsement is implied.

# Street light and materials

The city uses the geographic, atmospheric and texture inputs credited below. The [lighting guide](Lighting.md) explains how these records influence simulated street detail, acoustics, light and weather. [Building Afterlight with Astra](https://developers.openai.com/blog/building-afterlight-with-astra) informed the rendering and comparison workflow. No art or code from that game is included.

# Seoul street atlas

[Municipal building records, neighborhood populations, OSM additions and coverage](Neighborhoods.md) · [Data files](Reference/Real/)


<!-- previous-edition -->

# 25 districts · sources, coverage and uncertainty

This edition applies the same matching checks across all 762 game tiles. It adds one individually designed public building in each district. Source dates differ. No citywide field survey was conducted and the game is unsuitable for navigation. A count of zero means no usable match in the new layer. Earlier city geometry and simulation remain where evidence is missing.

## Buildings

The [national GIS building register](https://www.data.go.kr/data/15029175/standard.do) and the supplied seoul-drive tiles share a projection conversion. The Seoul extract AL_D010_11_20261109 provided 277,862 unique matches with A0, a height within the original rounding tolerance, compatible floor records and over 92.5% overlap in both directions. Of these, 50,425 have actual precision changes of up to about five centimetres at street detail. A custom palace model retains its own measured shape. Larger earlier corrections are documented under Gwanghwamun.

The [visits](Reference/Atlas/Visits.json) identify each district building and register row. The [architectural references](Reference/Atlas/Architecture.json) list a page for each site. Exterior design uses qualitative visual cues from publicly indexed image references. No photos from these pages were used as textures. The selected wall, sign location, glass, awnings, door design and trim are artistic approximations. The building name comes from map data, with shorter on-site forms used for selected public institutions. For example, [Seongdong-gu](https://bogunso.sd.go.kr/main/contents.do?key=1508) identifies Sowol Art Hall at the Seongdong Cultural Centre. A named frontage does not guarantee public access or a functioning interior.

## Roads, crossings and public spaces

[Seoul's district crossing data](https://data.seoul.go.kr/dataList/OA-22906/S/1/datasetView.do) and the [2026 T-GIS workbook](https://data.seoul.go.kr/dataList/OA-23081/F/1/datasetView.do) yielded 21,136 pairs after checking management number, district, pedestrian signal and distance. Median offset from workbook to original pins was 0.107 m east and 5.409 m south. No uniform translation was applied. The game uses the individual workbook point and compatible road axes. The [2021 municipal shape file](https://data.seoul.go.kr/dataList/OA-15554/S/1/datasetView.do) supplies A004_A outlines in EPSG 5186. For 1,822 of the 7,760 updated crossings, a matching ID and outline support paint dimensions and orientation. Remaining corrections keep the game width rule. Older walking routes and traffic phases are preserved when a shift would put paint away from a connected crossing.

© [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). The Korea extract from 3 December 2026 supplied entrance nodes, finishes, recreation and plaza outlines, fixtures, path materials, tree positions and explicit turn directions. District counts use each feature's representative location. Area shapes are clipped to reduce overlaps with buildings and surface roads. Public space is a map category and may include restricted grounds such as school pitches. Sports markings, tree species when absent, bench directions when untagged and most fixture dimensions are modeled. The orientation and dimensions of an unverified street are still inferred. Local maps use game geometry with an independent traced building outline. Separate OSM-derived extracts remain available in the project under the ODbL.

## Coverage limits

Every district has new checked building heights, named façades, path records, crossing corrections, plazas, furniture and sports areas. Additional mapped doors and tree sites match in 23 districts each, explicit façade finish observations in 16, and lane arrows in 12. These numbers describe the new layer only. The existing tree and road inventories extend across all districts. Fixtures can be culled or skipped at runtime. See [counts](Reference/Atlas/Coverage.json), [matching records](Reference/Atlas/Crosswalks.json) and [source file checks](Reference/Atlas/Registers.json).

---

# City life · 2025 replay and street inventories

The simulation combines records from different years. All gameplay runs offline. Source coordinates and aggregates inform the model. The game does not track people or recreate individual journeys.

## People and events

[Seoul Metro · OA-12921](https://data.seoul.go.kr/dataList/OA-12921/F/1/datasetView.do) provides 2025 station boardings and alightings by service date and time band. [269 station and line codes](Reference/Pulse/Stations.json) fall within the map, with 365 days and 20 pairs of counts each. Four codes outside the map were excluded. The early band is assigned to 05:00 and the late band to midnight following the service day. Missing overnight values remain unknown. Station positions come from seoul-drive. The simulation associates 1,491 mapped entrances with nearby stations within 260 m. Exit choices, walking paths and crowd sizes are estimates. The local budget allows up to 42 walkers plus separate crossing actors.

[Seoul cultural events · OA-23041](https://data.seoul.go.kr/dataList/OA-23041/S/1/datasetView.do) supplied 704 distinct single-day listings with times and coordinates. The [Seoul Light programme](https://culture.seoul.go.kr/night/sub/program/view.do?pgmId=5840) and [New Year's Eve announcement](https://mediahub.seoul.go.kr/archives/2016485) supplied 20 festival evenings in December. The clock samples the [schedule](Reference/Pulse/Events.json) on the hour. Attendance and decorative lights are artistic estimates.

## Traffic and weather

Seoul TOPIS [traffic counts](https://topis.seoul.go.kr/refRoom/openRefRoom_2.do) and [road speed records](https://topis.seoul.go.kr/refRoom/openRefRoom_1.do) supply 2025 monthly weekday and weekend profiles by hour. The [traffic index](Reference/Pulse/Traffic.json) covers 138 counters and 1,243 speed profiles. The model weights nearby counts by distance and compares them with busy hours at each counter. It checks [national road links](https://www.its.go.kr/opendata/opendataList?service=nodelink) by identifier, road name and length where possible, then uses road and district averages. The game checks proximity and direction before applying a target. Gaps use game defaults. Queues, signal phases and trips are simulated.

[Open-Meteo historical weather](https://open-meteo.com/en/docs/historical-weather-api) under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), based on Copernicus ERA5 and ERA5-Land, provides 8,760 hours of reanalysis for 2025. A single Seoul weather series drives precipitation, wind, cloud and temperature. Snow uses 24 available grid cells with a nearest-cell fallback for one missing cell. Sun position is calculated. The model estimates local leaf colour, road response and umbrella use.

## Trees and fixtures

[Seoul street trees · OA-23040](https://data.seoul.go.kr/dataList/OA-23040/F/1/datasetView.do) supplied the existing 287,635 records through seoul-drive. Placement is screened against corrected roads and buildings. [Jung-gu inventory · OA-1325](https://data.seoul.go.kr/dataList/OA-1325/S/1/datasetView.do) supplied 685 unique same-species matches within 0.95 m. Historical heights and crown widths guide bounded model sizes. Diameter is retained in the reference data. Other trees can use species medians. At the square, 17 mapped trees and 106 generated planting positions use the [plaza guide](https://mediahub.seoul.go.kr/archives/2009552) and [planting plan](https://mediahub.seoul.go.kr/archives/2003655) as references. Individual planting positions in those beds are approximate.

[Pedestrian signals · OA-22355](https://data.seoul.go.kr/dataList/OA-22355/F/1/datasetView.do) supplied 24,886 distinct points. A comparison with [crossings · OA-15554](https://data.seoul.go.kr/dataList/OA-15554/S/1/datasetView.do) confirmed 15,785 positions at centimetre rounding in EPSG 5186. The model links 1,468 crossing banks to signals. [Streetlights · OA-22205](https://data.seoul.go.kr/dataList/OA-22205/S/1/datasetView.do) supplied 13,330 candidate positions before placement checks. The central square lacks coverage in this extract and keeps modelled lighting. See [fixture checks](Reference/Pulse/Sites.json).

© [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL. Station entrances, streets and stop attributes use mapped data. The game compares 2,381 stop records with explicit attributes against nearby shelter placements within 12 m and 4.5 m laterally. Unmatched stops may retain defaults. See the [stop list](Reference/Pulse/Platforms.json).

---

# Gwanghwamun map sources

- [Korean building register GIS data](https://www.data.go.kr/data/15029175/standard.do) · Seoul AL_D010_11_20261109. Registered heights, floor counts, uses and footprint matching. The model uses the game footprints.
- [National ITS standard node and link data](https://www.its.go.kr/opendata/opendataList?service=nodelink) · MOCT_LINK, 1 December 2026. Directional road attributes were matched against the existing network. [Road data field guide](https://www.its.go.kr/file/opendata/traffic/traffic_road_section_info.pdf)
- Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL 1.0. Korea extract dated 3 December 2026 and the supplied Seoul Drive reference. Used for way tags, square outline, gardens, trees, street fixtures and road geometry. Source IDs appear in Reference/Survey.
- Seoul Metropolitan Government [traffic plan](https://news.seoul.go.kr/citybuild/archives/511661), [square guide](https://gwanghwamun.seoul.go.kr/ghm/contents/4.do?mid=1025), [site map](https://gwanghwamun.seoul.go.kr/resources/morenCMS/site/ghm/images/b-guide/busi_intro_img01.jpg) and [Garden of Gratitude](https://www.seoul.go.kr/news/news_report.do?bbsNo=158&cntPerPage=10&curPage=1&nttNo=457765) informed the layout and the row of 23 pillars.
- [Jongno council appendix, page 22](https://bookcouncil.jongno.go.kr/attach/record/JONGNO/appendix/a09/A0012038.pdf#page=22), [KT West exterior](https://adtype.work/gwanghwamun-kt-square-billboard-ad) and [museum façade](https://www.lamberts.info/en/project/national-museum-of-korean-history) informed the simplified façades. Artwork for the two 46.1 × 19.2 m display surfaces is original. No photographs from these sites are textures in the game.

These are static snapshots. Screen captures show the game and cannot establish current street conditions.

---

# Data, assets and references

## Street life

The updated shoes, surface patterns and synthesized footfalls were created for this game. Shoe shape and motion use the existing character pose data credited below. No additional character scans or recordings were imported. The comparison images come from two runs of the same packaged game on Seoul Drive street geometry, including © OpenStreetMap contributors. The film records four in-game walks with a rotating camera and simulated sound.

The delivery paths combine the original in-game shops and crossing references with new detours calculated against the simulated street scene. Delivery captures use the final packaged game. The street comparison and film use the preceding build with the same character and shading changes. The alternate paired angles for three districts use Unreal Editor.

## Bus driver

The 25 playable shifts use the Seoul Metropolitan Government OA-1095 workbook credited under City Bus and road geometry from Seoul Drive, including © OpenStreetMap contributors. The route viewer uses local map data derived from the same sources. See [transit metadata](Reference/Metro/Transit.json) and [selected services](Reference/Duties/Shifts.json). Stop order and route numbers come from the workbook. The lane paths, kerb locations, controls, passenger exchanges, synthetic sound and display graphics are game content. The pictures and film were rendered by the game.

## Street walks

Road fragments, building footprints and surveyed tree positions come from the Seoul Drive data sources credited below, including © OpenStreetMap contributors. The route assembly, corner choices and simulated encounters were created for the game. No individual travel traces or measured pedestrian counts are used. The street gallery contains in-engine renders, including alternate editor views for obstructed angles. The four filmed scenes use the packaged app.

## Café stops

The selected building footprints, district outlines, heights, place labels and source points come from the supplied seoul-drive archive and its public/data/seoul-pois directory. See the original map, business-register and elevation credits below. Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). The derived location tables in Reference/Cafes and CafeData.js use the same source terms as the base city, including the [Open Database License](https://opendatacommons.org/licenses/odbl/1-0/) for OSM data. The records are a snapshot. No endorsement or current operating status is implied.

The café rooms, menus, barista actions, printed prices, cup, service sounds and furnishings were created for this simulation. They reuse the project's pedestrian models, glyph atlas, bark, granite and concrete textures. The film and gallery were captured in the local Unreal Mac build. No photographed business interior was used.

## Hillside trails

The trail profiles are derived from the supplied map and elevation grid. Timber panels, fasteners, ramp profiles, cables, posts and handrails are generated for the game. Their placement is inferred. The ascent and descent clips reuse the credited courier mesh and textures. The Namsan comparison uses in-game captures from the Parks and Trails builds.

## Park walks

Park names, path alignments, source IDs and park polygons come from the supplied seoul-drive tiles, © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). The derived path and map records in [Woodland](Reference/Metro/Woodland) and the corresponding ParkData.js map extract are available under the [Open Database License](https://opendatacommons.org/licenses/odbl/1-0/). Districts and terrain use the city sources credited below. Station references use the public bike directory. Woodland models, herbs, branch layouts, walk selection and trail shader were generated for this project. They reuse the project's bark, foliage, grass, concrete and asphalt textures.

## Seoul public bike stations

The [Seoul Metropolitan Government OA-13252 station directory](https://data.seoul.go.kr/dataList/OA-13252/F/1/datasetView.do?tab=F) supplied the station numbers, Korean names, districts, addresses, coordinates and dock counts. The project includes the [June 2026 workbook](Reference/Bikes/Stations-202606.xlsx), published on 15 July 2026. It is an offline snapshot. Station 5100 did not have a suitable mount within the search area. The [fitting report](Reference/Bikes/Stations.json) retains its record. The compact rack arrangements, simulated bikes, stock, lights, clothing animation and straight practice lines are original game elements. No live booking or availability service is connected.

The local projection and city surface follow the supplied seoul-drive street data. The player mesh uses the existing Mint character credited below. The cycling poses use the original courier mesh topology. The bike, helmet, docking station, interface and sounds were created for this game.

## Street vehicles

The fastback, silver sedan and taxi adapt the Mint meshes and source textures credited below. This build cuts wheel wells into the shells and adds fitted liners, wheels, indicators and a truck undercarriage. The crossover, hatch and truck are project models. Axle fits use model dimensions. The suspension, traffic cues, sounds, routes and driving behaviour are game simulations. The road network comes from the supplied seoul-drive data.

## Rooftop gardens

The supplied seoul-drive reference provides the mapped outlines, types, names and height data in public/data/seoul and public/data/gwanghwamun.json. Credits for the underlying OpenStreetMap and Korean building datasets follow below. The six building identifiers, roof colours and plant heights in src/anchor-roofs.ts inform the Gwanghwamun profiles. The separate Kyobo corner model remains in place. The generator records six matches, and the custom building takes precedence in the game.

The local generator fits rectangular pads to single-ring building polygons using projected metres. Apartments with their own roof treatment, wood structures, canopies and modeled palace sites are excluded. Mechanical screens, solar collectors, parapets, ventilation grilles, planting, decking, railings, string lights, furniture and the choice of viewpoints are artistic interpretations. A mapped height may come from a floor count or a source estimate. Any building name in the gallery identifies the underlying map record only. The fictional overlooks say nothing about real facilities or access.

## Taxi shift

The supplied seoul-drive project contributed the underlying road data and a reference for taxi availability lights in src/taxi-lamp.ts. The Unreal mode adapts that idea to a green reserved roof lamp, a dark occupied lamp and a red end-of-ride lamp. Actual Seoul vehicles distinguish the windshield indicator from the roof light. The plate is fictional.

Roads use the OpenStreetMap network credited below. The game uses [Seoul Metropolitan Government stop data](https://data.seoul.go.kr/dataList/OA-1095/F/1/datasetView.do) from 2 November 2026 as landmarks along connected street segments. Pickup and drop-off positions, requests, passengers and travel times are fictional. The routes provide no real-world stopping or navigation guidance. Repeated streets count toward the combined route length.

The simulated meter draws on the [Seoul Metropolitan Government sedan fare table](https://english.seoul.go.kr/policy/transportation/modes-of-transport/taxi/). The daytime, late evening and midnight presets start at 4,800, 5,800 and 6,700 won. The game adds 100, 120 or 140 won per whole combined unit of distance beyond 1.6 km divided by 131 m plus on-route time below 15.72 km/h divided by 30 seconds. It uses the furthest route progress and caps slow seconds at 30 plus 0.09 per metre of progress. These are game rules with fixed rates, approximate positions and no extra charges or real transactions.

## Palace courtyards

The footprint source is the supplied seoul-drive snapshot, including public/data/gwanghwamun.json and public/data/seoul, derived from OpenStreetMap and Korean building records credited below. We matched 76 palace-tagged footprints and selected 105 more by ID or timber construction and site name. Some are auxiliary structures. Inclusion is a modeling decision, not a heritage designation. Nine overlapping generic shelter roofs at gate locations are suppressed. The original Gwanghwamun gate stays separate.

The Korea Heritage Service describes [the two terraces of Geunjeongjeon](https://royal.khs.go.kr/user/board/R101020000_view_storyBoard.ajax?id=20231025073425298233&siteCode=ROYAL), [the 48 stone pillars of Gyeonghoeru](https://royal.khs.go.kr/user/board/E101020000_view_storyBoard.ajax?id=20231123030313005682&siteCode=ENG) and [palace roof forms](https://www.heritage.go.kr/heri/html/HtmlPage.do?pageNo=3_1_7_0&pg=%2Fpalaces%2FpalacesRoof.jsp). The simulated paintwork, Hanja name boards rendered in a modern typeface, visitor paths and roof sections are original interpretations. The model does not establish historical or survey accuracy.

## Other data and assets

- Street tree locations and group codes come through seoul-drive/public/data/seoul and scripts/merge_street_trees.py from [Seoul Metropolitan Government, OA-23040](https://data.seoul.go.kr/dataList/OA-23040/S/1/datasetView.do). The [street selections and counts](Reference/Seasons/Avenues.json) use the supplied OpenStreetMap-derived street segments. The [derived map database](Reference/Seasons/TreeMap.bin) is available under [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). Pine geometry, seasonal colours, blossom timing, scatter, lane clearing and wear are simulated for this game.
- Snow depth by [Open-Meteo](https://open-meteo.com/en/docs/historical-weather-api), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Contains modified Copernicus Climate Change Service information for 2024 from ECMWF ERA5-Land. The European Commission and ECMWF are not responsible for this use. [Archive](Reference/Seasons/SnowDepth.json) and [processing details](Reference/Seasons/SeasonGuide.json). Depth is interpolated and converted to visual coverage. The archived precipitation and wind remain based on the single ERA5 point below.

- Weather data by [Open-Meteo](https://open-meteo.com/en/docs/historical-weather-api), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Contains modified Copernicus Climate Change Service information for 2024, ERA5 reanalysis from ECMWF. The European Commission and ECMWF are not responsible for its use here. [Original response](Reference/Weather/Seoul2024.json) and [request and checksums](Reference/Weather/Guide.json). We converted the series to a binary archive, calculated solar angles using the supplied seoul-drive src/live-seoul.ts equations and simulated precipitation, sound and lighting. Animated grips derive from the existing pedestrian models credited below. The umbrella geometry is original.

- Elevated trains use the supplied seoul-drive public/data/seoul-subway.json, derived from route=subway relations by © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). The [derived station and alignment data](Reference/Metro/Rail.json) is made available under [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). The elevated stretches of lines 2 and 4 use the supplied coordinates, order and line identification. Structural geometry, vehicle design, train motion, schedules, passenger movements and audio are simulated. No live railway positions are used.

- Night Shift uses the supplied seoul-drive business records and city geometry to place fictional orders. The businesses have no implied association with the game. The handoff uses the existing courier model credited below. Route diagrams show the game geometry and are for play only.

- Seoul Metropolitan Government, [서울시 버스 노선별 정류소 정보](https://data.seoul.go.kr/dataList/OA-1095/F/1/datasetView.do), OA-1095, 2 November 2026. City Bus uses route IDs, numbers, ordered stops, ARS codes, names and coordinates. The road alignments, fitted landings, labels, passenger movements and simulated operations were created for this game. The workbook is available from the city. Its file hash and the resulting coverage are in [Transit.json](Reference/Metro/Transit.json).

- Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), distributed under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/). The included editable derived map database, road graph and mapped features are available under ODbL. The [BBBike Seoul extract](https://download.bbbike.org/osm/bbbike/Seoul/Seoul.osm.pbf) was processed with Reference/extract.py using osmium 4.4.0. Input hashes and source URLs are in the JSON. Snapshot changes can affect way IDs, features and mission anchors.
- The six-sided outline at 148 Yanghwa-ro comes from [OSM way 842095634](https://www.openstreetmap.org/way/842095634), between 144 and 152. The way has eight levels and no height. For this building the project uses the structured [DBRITZ transcription of the building register for Donggyo-dong 162-6](https://building.dbritz.kr/registry/서울특별시-마포구-동교동-162-6), which lists seven above-ground storeys and 32.45 m. The rooftop and basement interiors are omitted.
- [Earl & Company’s photo and panel specifications](https://earlandcompanymedia.com/media/hongdae-topline-tower/) guided the perforated red wrap, curved shop windows, lightbox on the hotel side, parking threshold and 12.8 × 16.6 m LED face. [FindOOH](https://findooh.co.kr/media-group/detail/fixed/114) gives 1,560 × 2,040 pixels. [Adidas Korea](https://www.adidas.co.kr/help/ss26acd_storelist) lists the Hongdae Brand Center on floors 1–3. The campaign illustrations and lettering are original. Shop fixtures, aperture pattern, lighting, curvature, clearances and panel placement are estimates. No source photos or advertising images were imported.
- The [tower footprint, 30 m height and address](https://www.openstreetmap.org/way/299767126), [ABC-Mart point](https://www.openstreetmap.org/node/10172773817) and [three-storey neighboring outline](https://www.openstreetmap.org/way/299767125) come from the OpenStreetMap snapshot above. [Visit Korea](https://english.visitkorea.or.kr/svc/contents/contentsView.do?menuSn=459&vcontsId=147841) lists FOLDER Hongdae Highlight at 152-6 Yanghwa-ro.
- The [February 2026 photograph in News Tomato](https://www.newstomato.com/ReadNews.aspx?no=1290404) informed the dark two-level storefront, side entrance, projecting display and the pale neighboring shop. [Stardol Media](https://www.stardolad.com/our-mediasangsejepum/hongdae-nine) gives the NINE screen face as 10.97 × 14.8 m with 1,056 × 1,440 pixels. Mounting level, shop elevations, door positions, lighting, signs and merchandise are estimates. The three mountain posters and lettering were created for the scene. No source photographs, campaigns or font files are included. The project has no affiliation with the listed businesses.
- The two-sided station guide uses the same OpenStreetMap extract. The bilingual graphic, wearable meshes, fabric swatches and movement adjustments were made for this project.
- OpenStreetMap building heights from the same snapshot include [L7](https://www.openstreetmap.org/way/612473483), [Mercure tower](https://www.openstreetmap.org/way/842095637), [podium outline](https://www.openstreetmap.org/way/842095635) and [H-Cube](https://www.openstreetmap.org/way/298530915). The podium outline carries no height used here. Its level is estimated.
- The [Accor Mercure exterior photograph](https://www.ahstatic.com/photos/b696_ho_02_p_2048x1536.jpg) guided the folded screens. The [H-Cube architectural article and photograph](https://www.a-news.kr/news/articleView.html?idxno=12120) show the adjacent glass setbacks. [Lotte’s hotel directory](https://www.lottehotel.com/hongdae-l7/en) gives the L7 address. Photos from [Bigfang](https://www.bigfang.tw/blog/post/l7-hongdae-lotte-hotel) and [Trip.com](https://th.trip.com/moments/detail/seoul-234-119685446?locale=en-TH) guided the window grid, rooftop lights and sign placement. No reference photograph is embedded in these materials. Names identify the modeled places. Advertising art, lettering and drapery textures were created for the study.
- [Seoul Metropolitan Government, 2026 street tree inventory](https://data.seoul.go.kr/dataList/OA-23040/S/1/datasetView.do), Mapo-gu worksheet. The city lists unrestricted use. Reference/trees.json contains a local extract with workbook row numbers. Adjustments and estimated trees are recorded separately in the scene.
- [Bark Brown 01](https://polyhaven.com/a/bark_brown_01) by Rob Tuytel, Poly Haven [CC0](https://polyhaven.com/license). The tree models, leaf shapes, masks, planting wells and ground litter were built for this project.
- The Hongik University Station vehicles use the two 271 stop points in the OpenStreetMap extract. The [route 271 list](https://quickbus.kr/seoul/route/271/) guided stop numbers and direction labels. [wMiraew’s September 2025 Hongdae bus photographs](https://wmiraew.tistory.com/324?category=1284759) guided the form, livery, glass and destination displays. The model, route graphics, plate numbers and community notices are original. No reference photographs are included.
- The three crossing lines use ways 613348223, 612477716 and 612473486 from the OSM extract. The [Yanghwa-ro bus lane photograph near Hapjeong](https://onnada.com/board/E000002/104325) and an [elevated night view by Hongdae Sky Apartment](https://apt-hongdae-sky.seoulhotelspage.com/data/Pics/OriginalPhoto/16682/1668250/1668250315/hongdae-sky-apartment-seoul-pic-98.JPEG) informed the reconstructed road paint and signs. Neither photo is included. Pole positions, sign layouts and traffic phases are illustrative.
- Reference/retail.py extracts 13 local retail and tourism points from the same OSM snapshot into Reference/frontage.json. The two café corners use building ways 358991856 and 358995050. The small market on way 612473487 is an interpretation. The [Visit Seoul walking street listing](https://korean.visitseoul.net/attractions/%ED%99%8D%EB%8C%80%EA%B1%B7%EA%B3%A0%EC%8B%B6%EC%9D%80%EA%B1%B0%EB%A6%AC/KON033071) and [Hongdae market listing](https://korean.visitseoul.net/mapo-around/HONGDAE-R1/KOPidz0r2) provided context for the district. Stall and performance locations, operating hours, names and signage have not been verified on site.
- Terrain from NASA SRTM via [Mapzen Terrain Tiles](https://registry.opendata.aws/terrain-tiles/) and [Skadi attribution](https://github.com/tilezen/joerd/blob/master/docs/attribution.md). Reference/elevation.py extracts the included grid from the N37E126 tile.
- Poly Haven [CC0](https://polyhaven.com/license) assets include [Granite Tile](https://polyhaven.com/a/granite_tile), [Worn Asphalt](https://polyhaven.com/a/worn_asphalt), [Square Concrete Pavers](https://polyhaven.com/a/square_concrete_pavers) and [Modern Evening Street](https://polyhaven.com/a/modern_evening_street). The last item provides indirect lighting in the Cycles study only.
- The shop, facade and mural images are original AI-generated artwork from the browser prototype. The sign atlases, market tickets, record covers, photo cards and music posters were designed and typeset for this project. The pavement masks are original procedural data. No font binaries or street photographs are bundled. Brand names are indicative street references. Exact tenants, finishes and sign designs require on-site verification.
- The [Exit 8 street photograph](https://ameblo.jp/kworld-log/entry-12897144750.html) guided the three front steps, rails, ceiling pattern, fascia, tactile pavement and parked bike. These are reconstructed meshes, procedural textures and original lettering. The illustrated wrap and bike are fictional. The station name and route symbols are typeset from scratch.
- Visual references include [a walk along Hongdae Red Road](https://bestcta72.tistory.com/665), [Exit 9 at night](https://www.fnnews.com/news/202107072253506416) and [station wayfinding](https://www.wikitree.co.kr/articles/1099458). The [Manhattan production article](https://x.com/servasyy_ai/status/2125581736159690853) informed the shared city data and offline camera workflow.
- The [official Olive Young store directory](https://m.oliveyoung.co.kr/m/mtn/store/information/D203) places the Hongdae station branch at 156 Yanghwa-ro. The [LG Palace street photograph in Creatrip’s directions](https://cf.creatrip.com/original/blog/14153/cqac4stjsi79ps9dpnt13mh91hp5y4l3.jpeg) informed the canopy, stair, address plaque and street façade. An [Exit 9 reference from SayDigi](https://www.saydigi.com/2026/04/1453198.html) provided context for the opposite side of the road. No source photos are bundled. The interior, signs and product packaging are reconstructed or fictional. This project is unaffiliated with the retailers.
- The importer follows Epic’s guidance for [Lumen interiors](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-technical-details-in-unreal-engine?application_version=5.7) and [rectangular lights](https://dev.epicgames.com/documentation/en-us/unreal-engine/rectangular-area-lights-in-unreal-engine).
- [The view past Exit 9](https://pimg.1px.tw/blog/rowing2005/album/869207392447691575/869207518549390420.png) in [SayDigi](https://www.saydigi.com/2026/04/1453198.html) and the [Vega media listing photo](https://www.helloooh.co.kr/hongdae-sinchon-ewha/?idx=768) guided the relationship of the station sign, granite, glass, coffee shop, bank, red fascia and neighboring tower. The photographs are reference only. The study uses different lighting and a wider aspect ratio. It omits some trees, street furniture and signs.
- [OpenStreetMap way 691166536](https://www.openstreetmap.org/way/691166536) supplies the E-Land footprint and height. [Adtype street photographs](https://adtype.work/hongdae-h1-billboard-ad) guided the banding, fins, red podium and signage of 153 Yanghwa-ro. [Creatrip](https://creatrip.com/en/blog/11275) shows the store and Exit 1. The [CGV Hongdae listing](https://cgv.co.kr/cnm/bzplcCgv/0191001) identifies the address and station connection. [ChosunBiz](https://biz.chosun.com/real_estate/real_estate_general/2023/08/08/FKUM5KC5D5HGVLY2EZUDU73D4A/) shows an earlier frontage. The reconstruction combines different dates. The exact entrance location and dimensions are estimates. Street photos are reference only and are excluded from the project. The sign texture is original typesetting using the macOS system font. Products, offers and the sculpture are illustrative.
- [Yanghwa-ro side street](https://www.openstreetmap.org/way/612473482), [World Cup buk-ro 2-gil](https://www.openstreetmap.org/way/299404407) and [Donggyo-ro](https://www.openstreetmap.org/way/691178571) use the same OSM extract. The [restaurant point](https://www.openstreetmap.org/node/11902795923) lies in the [beveled building](https://www.openstreetmap.org/way/690857948). The nearby [telecom shop](https://www.openstreetmap.org/node/6534451722) and [CU](https://www.openstreetmap.org/node/11780387592) also follow map records. Occupancy can change.
- [H Man’s October 2023 photographs](https://h-man.tistory.com/49) guided the angled entrance, roof, utility lines, pink markers and window treatment at 25 World Cup buk-ro 2-gil. The photographs are excluded from the project. The restaurant furnishings, trim, lightboxes and sign layouts are artistic estimates. The Thai lettering in Reference/CornerThai.png was typeset with Thonburi UI and HarfBuzz. The archive contains no font files.
- [OpenStreetMap way 691173601](https://www.openstreetmap.org/way/691173601) supplies the footprint at 151 Yanghwa-ro. The [Stand Oil directory](https://m.standoil.kr/shopinfo/stockist.html) gives the address. The [brand’s opening photographs](https://prtimes.jp/main/html/rd/p/000000022.000148758.html) and [Newspim coverage](https://www.newspim.com/news/view/20260325000085) guided the March 2026 storefront, display furniture, divided screens and open court. The photographs are excluded from the archive. The handbags, footwear, wrap, posters and lettering were made for the project. Dimensions and arrangements are estimates.
- [Stardol Vega](https://www.stardolad.com/our-mediasangsejepum/hongdae-oht-facade-vaga) lists a 13.1 × 14.9 m panel at 151 Yanghwa-ro. [Adtype H1](https://adtype.work/hongdae-h1-billboard-ad) gives 11.8 × 19 m at 153. The façades follow OSM ways 691173601 and 691166536. The bank and tenant lettering combine references from several dates. The older café has been replaced in the current model. The artwork on the two displays was generated for this project. No advertising media or photography from the listings is included.
- The LG building and street frontage were checked against [LG Palace](https://kbland.kr/se/c/16548), [Shoopen](https://shoopen.elandmall.co.kr/h/store) and [CGV Hongdae](https://cgv.co.kr/cnm/bzplcCgv/0191001). The curved sign uses the nominal size in the [Mirae Plaza display listing](https://www.helloooh.co.kr/hongdae-sinchon-ewha/?idx=771). The advertising designs are original. Sign positions, architectural details and the view from street level remain estimates.
- The following model sources from [Mint](https://mint.gg/free-3d-models) marked their glTF downloads [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). Meshes are rescaled for the street. The common material pipeline extracts original color textures and derives roughness, metallic and normal maps from the embedded textures. Cloth relief, surface response and UV garment masks were adjusted for the game. Five rest meshes have custom procedural walk cycles, generated locally for this project. The playable courier uses a variant of the first pedestrian mesh, original walk and run poses and a custom Mapo delivery pack with original lettering. The clothing tints use masks on the UV layouts of eight CC0 models.
  - [Four door fastback sedan](https://mint.gg/free-3d-models/four-door-fastback-sedan)
  - [Korean man in casual clothes](https://mint.gg/free-3d-models/korean-man-in-casual-clothes)
  - [Korean woman in casual clothes](https://mint.gg/free-3d-models/korean-woman-in-casual-clothes)
  - [Orange sedan car](https://mint.gg/free-3d-models/orange-sedan-car)
  - [Realistic young man in hoodie](https://mint.gg/free-3d-models/realistic-young-man-in-hoodie)
  - [Silver sedan car](https://mint.gg/free-3d-models/silver-sedan-car)
  - [Tourist with camera](https://mint.gg/free-3d-models/tourist-with-camera)
  - [Walking pedestrian man](https://mint.gg/free-3d-models/walking-pedestrian-man)
  - [Walking pedestrian woman](https://mint.gg/free-3d-models/walking-pedestrian-woman)
  - [Woman in winter coat](https://mint.gg/free-3d-models/woman-in-winter-coat)
  - [Woman with shopping bags](https://mint.gg/free-3d-models/woman-with-shopping-bags)

## City edition · map sources

The new offline map derives from the public map extracts of the supplied **seoul-drive** project. Its attribution file and public data manifest identify the sources below. The converted geographic database is included in Content/Metro in the project archive, along with the conversion scripts in Tools and counts, start coordinates and source hash in Reference/Metro/data.json.

- © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). Original and derived OSM map data are available under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/). Streets, city and district boundaries, land cover and building geometry came via [Geofabrik South Korea](https://download.geofabrik.de/asia/south-korea.html), December 3, 2026. Gwanghwamun includes the separate Overpass extract from the same date.
- 국토교통부 GIS건물통합정보, Ministry of Land, Infrastructure and Transport, [AL_D010 Seoul](https://www.data.go.kr/data/15029175/standard.do), November 9, 2026. Building footprints, uses and height or storey information were merged in the source project. 공공누리 제1유형, Korea Open Government License Type 1, attribution.
- 국가표준노드링크, [ITS 국가교통정보센터](https://www.its.go.kr/opendata/opendataList?service=nodelink), MOCT_LINK, December 1, 2026. Matched lane information informs road widths and markings.
- [서울 열린데이터광장](https://data.seoul.go.kr), Seoul Open Data Plaza. 서울시 가로수 위치정보 OA-23040, 서울시 자치구 횡단보도 정보 OA-22906, 서울시 버스정류소 위치정보 OA-15067. Check the dataset-specific terms in [the browser source list](../Web/ATTRIBUTION.md#street-trees-crosswalks-and-bus-stops).
- [Mapzen Terrain Tiles](https://registry.opendata.aws/terrain-tiles/), December 3, 2026. GMTED2010 and SRTM courtesy of USGS, ETOPO1 courtesy of NOAA. [Terrain source acknowledgements](https://github.com/tilezen/joerd/blob/master/docs/attribution.md). The source project sampled these at 50 m intervals. The city edition smooths those samples.

The game reuses the Hongdae project's locally authored materials, car meshes and tree model. The city edition does not include the reference project's aerial imagery service or credentials. The source organizations do not endorse this game.

## Streets edition · additional sources

- Business names, categories and floors come from the supplied public/data/seoul-pois snapshot. The source project credits 소상공인시장진흥공단 상가(상권)정보, [Small Enterprise and Market Service](https://www.data.go.kr/data/15083033/fileData.do), September 2026, 이용허락범위 제한 없음. It supplements this with OSM shops. Street names, road widths, shelter information and local geometry are from the same supplied snapshots credited above. OSM-derived data is included under ODbL 1.0. See [Shopfronts.json](Reference/Metro/Shopfronts.json) for the matched counts. Sign colors, artwork, letter spacing, panel locations, and shop windows are illustrative.
- Gwanghwamun, the two monuments, plaza, Sejong Center frontage, N Seoul Tower, 63 Building and Lotte World Tower were converted or adapted from the user-provided seoul-drive sources in src/city.ts, src/sejong-facade.ts and src/landmarks.ts. These represent artistic interpretations. The original Sejong Center geometry references [Seoul Metropolitan Government](https://english.seoul.go.kr/sejong-center-for-the-performing-arts/). No photographs from that site are bundled.
- Street surfaces use local derivatives of [Asphalt 02](https://polyhaven.com/a/asphalt_02), [Pavement 03](https://polyhaven.com/a/pavement_03), [Brick Wall 001](https://polyhaven.com/a/brick_wall_001), [Concrete Wall 006](https://polyhaven.com/a/concrete_wall_006) and the supplied grass color scan. These are credited in seoul-drive as [Poly Haven CC0](https://polyhaven.com/license) assets. The sky uses Unreal Engine's volumetric cloud layer.
- Hangul artwork was rendered locally using Apple SD Gothic Neo. No font file is bundled. The city reuses the earlier Hongdae characters, outfits and walk cycles. Street audio is synthesized by the project.


## Detail edition

Reference/Metro/Villa.png and Business.png are original AI-generated material sheets created for this project. They illustrate architectural styles and do not identify specific buildings. Window arrangements, wall fixtures, roof colors and inferred entrances are artistic interpretations. Water, green space, street and wall distance masks are generated locally from the attributed geographic files listed above. Additional canopy positions within parks are generated, separate from the street tree survey. Surface appearance reuses the credited pavement, concrete, asphalt and grass textures.


## Landscape edition

The regional grid uses the supplied public/data/seoul/horizon.json, dated December 5, 2026 in the source. The file credits Mapzen Terrain Tiles, USGS SRTM, GMTED2010 and NOAA ETOPO1. See the terrain acknowledgements above. The tree and rock palette draws on the supplied seoul-drive landscape and forest code. The two instanced low-detail crowns, ground blending, tower glazing and intermediate geometry are procedural work for this project. Tree species, density, height and crown shape in these stands are estimates. Building g7367-13 is used as the low section of the 63 complex to avoid duplicating the adjoining custom landmark.


## Routes edition

Tools/network.py derives Content/Metro/lanes.bin from the supplied seoul-drive road records and seoul-street-features.json. See the city data acknowledgements above. The gameplay routes, vehicle behavior, inferred signals, timing and bridge supports were created for this game. Reference/Metro/Network.json and BridgeGrade.json summarize the transformations.


## After Rain edition

The city asphalt uses the credited Poly Haven asphalt scan with the existing procedural 19.2 metre Pavement_Masks field. Lighting for Gwanghwamun, the plaza sculptures, N Seoul Tower, Lotte World Tower and 63 Building is an original interpretation of the supplied landmark meshes. The game simulates lit rooms and traffic. The time-of-day presets are artistic interpretations independent of real solar or weather observations.

## Crossings edition

Tools/crosswalks.py uses the compiled crossing records, road widths, street trees, footprints and generated sidewalk paths derived from the supplied seoul-drive data credited above. The pedestrian signal graphics, raised paving, timing logic and yielding rules were created for this project. The game uses the existing walking models and motion clips. Tools/check_trees.py counts tree positions suppressed by the generated road mask. Original tree coordinates remain in the tiles.

## Sejong-daero edition

The Kyobo frontage, lobby and planting, Gojong pavilion, railings and Woldae terrace adapt the supplied seoul-drive project’s src/kyobo-facade.ts, kyobo-entrance.ts, kyobo-lobby.ts, gojong-layout.ts, gojong-pavilion.ts, woldae.ts and public/data/gwanghwamun.json. See Reference/Metro/Corner.json for file hashes. The project’s own street board artwork and Hanja plaque layouts inform the sign atlas. The Unreal version supplies the moving door wings and interaction paths, reception equipment, lighting, material shaders and indoor sound model. It uses the granite and concrete textures credited above. The gallery uses local Unreal screenshots. The underlying references are interpretations of Seoul. No property owner or site operator is represented as endorsing this game.

## Han River

The water mask uses the OpenStreetMap-derived surface and bridge geometry in the supplied seoul-drive extract. © OpenStreetMap contributors, ODbL 1.0. See [OpenStreetMap copyright](https://www.openstreetmap.org/copyright). The derived course database, pier coordinates and field data are available under the same licence in this project. The launch geometry, wave and foam shaders, steering dynamics and synthesized engine are original game elements. The driver uses the existing Hongdae pedestrian and clothing assets. Water uses the asphalt normal map and concrete texture already credited in the city assets. No surveyed bathymetry or vessel schedule is included.

## Boulevard streets

The supplied seoul-drive project provided the public/data/seoul tiles, public/data/seoul-street-features.json and local material derivatives. Its boulevard-surface.ts, jongno-drain.ts, road-markings.ts, route-road-detail.ts and boulevard-fixtures.ts informed this Unreal implementation.

- The reference project matched lane counts and maximum speeds from the [ITS National Transport Information Center standard node-link network](https://www.its.go.kr/opendata/opendataList?service=nodelink), MOCT_LINK dated 1 December 2026. Crossings come via [Seoul Open Data Plaza](https://data.seoul.go.kr). Road geometry and names include © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). The derived road and sign databases are available under [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/).
- The pavement uses Dimitrios Savva’s [Clean Asphalt](https://polyhaven.com/a/clean_asphalt) from Poly Haven. The Jongno gutter uses the reference project's plate and slot artwork over [Concrete Wall 006](https://polyhaven.com/a/concrete_wall_006) grain. Both material sources are CC0. The project's visual reference was [Sejong-daero looking north](https://commons.wikimedia.org/wiki/File:Sejong-daero_looking_north.jpg) by Sgroey.
- The sign atlas and paint masks were drawn for this game with Swift and macOS system fonts. The English spellings are game labels. Positions and markings have not been verified against a sign inventory.

## Facades

The supplied seoul-drive project's src/facade-profile.ts determines the six building families, 10 named landmarks and a Seongsu red-brick treatment. Its src/window-lighting.ts informed the treatment of suites and floors. The geometry, window materials, simulated furnishings, reflected skyline and game camera were built for this Unreal project. The wall finishes reuse Poly Haven's CC0 [Brick Wall 001](https://polyhaven.com/a/brick_wall_001) and [Concrete Wall 006](https://polyhaven.com/a/concrete_wall_006). The underlying building and terrain sources are credited above. The derived building profiles and city silhouette are included with the source under [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/).

## Alleys

The supplied seoul-drive project’s src/street-details.ts guided the road categories and style of the street furniture. The placement compiler uses its public/data/seoul street, building, water and tree records, including data from © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). The original source acknowledgements above also apply to these tiles. [Derived layout](Reference/Metro/Alleys.json) and [album locations](Reference/Metro/AlleyViews.json) are provided under [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). Locations of poles, lights, wall fittings and plants are artistic estimates. They do not describe an actual utility system.

## Parked vehicles

The supplied seoul-drive project’s src/parked-cars.ts informed the design. The parking compiler uses its public/data/seoul street segments, district outlines, footprints, land cover and tree data along with the compiled city layers described above. © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/) for OSM-derived data. The static vehicles reuse the project’s adapted Mint silver sedan credited above. The eight paint finishes, synthetic parking layout and training exercises were made for the game.

## City vehicles

The crossover, city hatchback and cab-over cargo truck are original procedural models built by Tools/fleet.py. Tools/fleet_brand.swift produces the fictional 한결배송 livery using local system fonts. The vehicles reuse the existing project’s plate and light materials. The supplied seoul-drive project’s src/vehicle-wheels.ts, src/car-contact.ts, src/traffic-plates.ts and src/ambient-traffic.ts informed the treatment of wheels, wheel shadows and traffic. The model proportions, handling parameters, paint choices and vehicle distribution are authored for the game.


## Driver interior

The steering wheel, instruments, glass, wipers and dashboard were modeled procedurally for this game. The navigation display renders the same city data credited above. The rear camera renders the simulated street. All cockpit footage comes from the local Unreal build.


## Apartment buildings

[The residence index](Reference/Residences/Blocks.json) uses the supplied seoul-drive geographic tiles, their central Gwanghwamun supplement, OpenStreetMap building names and Korean Ministry of Land, Infrastructure and Transport (MOLIT) building-register labels as provided in those files. The OSM data is © OpenStreetMap contributors under the [Open Database License](https://www.openstreetmap.org/copyright). The [census](Reference/Residences/Census.json) records the input tile hash. The building labels draw on the block-number conventions in the supplied apartment-numbers.ts and architecture.ts. The Unreal geometry, weathering, letter layout, glass, projected rooms and rooftop units were built for this project. The game uses a raster mask of the required characters. No font file is included.

## Commute · 출근길

Seoul Metropolitan Government, Seoul Open Data Plaza. These tables are selected, transformed and joined to the game's geographic layers. Counts are historical aggregates.

- [서울시 버스정류소 위치정보, OA-15067](https://data.seoul.go.kr/dataList/OA-15067/F/1/datasetView.do), files 48 and 60. Stop names, node IDs, ARS identifiers, coordinates and median classification.
- [서울시 버스노선별 정류장별 시간대별 승하차 인원 정보, OA-12913](https://data.seoul.go.kr/dataList/OA-12913/A/1/datasetView.do), January through December 2025. Boardings and alightings by hour and route.
- [서울시 교통신호기, OA-15546](https://data.seoul.go.kr/dataList/OA-15546/S/1/datasetView.do), file 7 with the accompanying T-GIS code table. Arm geometry and signal attributes, interpreted in Korea 2000 Central Belt 2010 (EPSG 5186) using the published coordinates. The text geometry carries an older conflicting SRID tag. Projected start positions are checked against the numeric fields before use.

See [Commute](Commute.md) for data filters and estimated features. Source file checksums, stop locations and road approach links are in Reference/Streets/Boardings.json and Masts.json. The new street and bus code, sign layouts and platform models are original to this project.

## Road survey and junction review

The street geometry checks use the National Geographic Information Institute of Korea (국토지리정보원) [precision road map](https://www.data.go.kr/data/15059912/fileData.do) via VWorld and the [KoreaWorld conversion by yj-yu](https://github.com/yj-yu/koreaworld-rpg/blob/9eba4c7b370fa43f542f35eeb05b436834c109d1/public/data/hd/sources.json). The [source notes](Crossing%20ground.md) describe the survey layers and their limitations. Additional inputs include the ITS National Transport Information Center standard node and link network, Seoul Open Data Plaza records and © OpenStreetMap contributors under ODbL 1.0. The [junction review](Reference/Pilot/Junctions/README.md) links to Kakao Map and Roadview for comparison. No Kakao map tiles, Roadview images or API keys are bundled.
