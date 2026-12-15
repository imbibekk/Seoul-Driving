# Neighborhood detail · methods and limits

The city includes 708,822 game building footprints. Using a representative point within each footprint and Seoul's 425 administrative boundaries, 704,892 fall inside the city and 3,930 outside. Earlier reports used bounding boxes and different outlines. This release adds a street-level detail to 469,587 distinct buildings in the 425 neighborhoods (66.6%). The remainder retain earlier data or estimates. A new detail does not establish that the whole building is correct.

## Buildings

The [Seoul building register, OA-22424](https://data.seoul.go.kr/dataList/OA-22424/S/1/datasetView.do) supplied 583,070 records. Many rows carry a November 2024 collection date. The export also contains later updates. [MOLIT building geometry](https://www.vworld.kr/) comes from the project's AL_D010_11_20261109 snapshot. We matched cadastral geometry to the game first. A GIS block needs its source ID and at least 92% area agreement in both directions. An OpenStreetMap block requires at least 83%. Unique shapes were linked to register entries using legal dong, parcel type and lot numbers. Gross floor area must agree within 0.11 m² when present. The alternate check requires approval date, storeys, structure and use. Conflicting identity fields, duplicate matches and certain earlier special models are excluded.

459,680 unique buildings passed matching. 457,379 received a usable record. They include 99,967 sloped roofs and 356,872 candidate address plates. For 309,889 of the plates the adjacent street name also matches. A plate carries the registered road name and building number. Line-of-sight and wall orientation determine where it fits. Some storefronts obscure plates or put them against glazing. These positions do not identify actual doorways.

The register distinguishes tiled, slate and concrete coverings and sometimes states a slope or flat slab. Inset geometry reconstructs a plausible pitch from the perimeter for supported roof types. A registered height caps the ridge where it agrees with the model. Otherwise the rise above the walls is an estimate. Tile dimensions, finish, roof color, waterproofing, windows, signs and street furniture are artistic choices. The game does not reproduce every facade or building alteration. Some historical buildings can remain after redevelopment.

[© OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL 1.0, contributed the 3 December 2026 Korea extract. Building tags supply 11,655 added floor counts. 4,726 numbered blocks gained a name from a single surrounding named residential polygon shared by at least two qualifying blocks. The number of rows with either field is 12,362 across all tiles. Some overlap the register layer or fall outside the city. 12,208 add unique coverage within official boundaries.

## People, roads and trees

The [Seoul commercial district analysis service, OA-22178](https://data.seoul.go.kr/dataList/OA-22178/S/1/datasetView.do) supplies aggregate estimates for four quarters of 2025 across 425 administrative neighborhoods. We matched all 1,700 rows by code to [OA-22160 boundaries](https://data.seoul.go.kr/dataList/OA-22160/S/1/datasetView.do). The source lists separate totals by weekday and six time bands. The underlying series measures floating population, which can include people indoors. It cannot identify walkers on a particular sidewalk.

The 2025 simulation divides band totals by duration, days and area, compares with the city median and applies a weekday multiplier adjusted for the actual number of each weekday in the quarter. This approximation assumes independent weekday and time distributions. A bounded square-root response moderates dense zones. Streets use the center of a 10 m cell for zone lookup. Near borders the choice can differ by a few metres. Transit, festivals, weather and the 42-person rendering cap still matter. The chart shows the relative time profile before those effects.

The neighborhood map counts road centerline lengths clipped to the official polygons. Divided roads may have two centerlines. It distinguishes 286,974 street-tree points inside the city, 5,391 extra mapped tree points and the subset of 1,822 crossings with matched paint dimensions. The game excludes conflicting placements. A zero for paint outlines does not imply there are no crossings.

The earlier 287,635 street-tree source records, road geometry, crossing checks, traffic counts, district landmarks and other simulation inputs remain in place. Modelled vegetation, tree size, road width, traffic behavior and individual pedestrian routes still involve estimates. This is an offline reconstruction with mixed source dates. Do not use it for navigation. See the [full source notes](CREDITS.md) for the earlier layers.

## Reproduction

Run `python3 Tests/register.py` in the project to check the complete data package. For a source rebuild, use Python with NumPy, Shapely 2.2, pyproj and pyshp. The atlas cache is the one produced by Tools/atlas_prepare.py and Tools/atlas_osm.py. The survey cache includes osm.json from Tools/survey_osm.py. Put the OA-22424 CP949 CSV in a local cache as ledger.csv, OA-22178 as people.csv and OA-22160 as boundary.zip. Original bulk downloads are omitted. Hashes and retained source fields are in Reference/Real.

Run these from the Unreal project directory with paths to the local inputs.

```sh
python3 Tools/real_survey.py ATLAS_CACHE CACHE MOLIT_SHAPE_DIR
python3 Tools/real_walls.py ATLAS_CACHE CACHE
python3 Tools/real_ledger.py ATLAS_CACHE CACHE
python3 Tools/real_pack.py ATLAS_CACHE CACHE
python3 Tools/real_flow.py ATLAS_CACHE CACHE
python3 Tools/real_towers.py ATLAS_CACHE CACHE SURVEY_CACHE
python3 Tools/real_walks.py ATLAS_CACHE CACHE
python3 Tools/real_audit.py ATLAS_CACHE CACHE
python3 Tests/register.py
```

The supplied RoofSkin material is ready to use. Run Tools/real_material.py inside Unreal after season_material.py only when regenerating materials. Use VerifyLanes.command, VerifyStarts.command, VerifyPulse.command and VerifyCity.command on a packaged Mac build. The release includes 271 accepted starts from 273 candidates. A blocked start can still be skipped at runtime if a moving object occupies it.
