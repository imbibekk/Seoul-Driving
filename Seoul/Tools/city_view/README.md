# Seoul Delivery map checks

Open [the city](index.html) in a desktop browser with the tiles folder beside it. The map runs offline. Search for a Korean name or game ID, choose a district, or open [the first street comparison](index.html#check-1). Use the two arrows to browse the 127 reviewed sites. The orange overlay marks the original intersection of a road surface with a building outline. Turn off **Show original overlap** to inspect the revised ground layer.

Kakao Map is the external geographic reference. Opening a Kakao link sends the named point, query or route endpoints to the provider. The labels on these links come from the game. Visual checks concern selected places and road relationships. This viewer draws local game geometry. It contains no Kakao tiles, route exports or footage. The flat view omits terrain, grade separation, most custom architectural details and some runtime adjustments.

## Evidence in this folder

| File | What it records |
|---|---|
| [StreetResults.csv](StreetResults.csv) | All 127 road and building pairs with source IDs, map links, review notes, original and revised areas, and a sample departure. Select the matching number in the viewer. |
| [StreetChecks.csv](StreetChecks.csv) | The original broad search for overlaps longer than one metre. A row describes the original undirected road segment and its source overlap. Review numbers link to specific revised surfaces. A bridge or a covered road may explain an apparent conflict. |
| [YonseiReviewQueue.csv](YonseiReviewQueue.csv) | The original 127 selected pairs and 97 departure examples. Descriptions here predate the fixes. |
| [KakaoChecks.csv](KakaoChecks.csv) | A separate 25-site sample with two further corrections on 인수봉로 and 반포대로23길. The initial notes remain available alongside the amended measurements. |
| [Departures.csv](Departures.csv) | All 234 starting points that use the flagged links, plus 26 controls. The street numbers list shared route links. A vehicle can start partway along the first link. |
| [Morning](Drives%200800.csv) and [evening](Drives%201800.csv) | Each row is a packaged Unreal drive to the Yonsei main gate with simulated traffic. Drive and gap use metres. Wait times use simulation seconds. A matching hash confirms the game’s planned links. |
| [Drive verification](Drive%20verification.json) | Build and data digests, totals, guard counts and route statistics. [Selected before](Selected%20before.csv) contains the 97 baseline runs. [UnrealDrives](UnrealDrives.csv) holds the 26 morning controls. |
| [Coverage](Coverage.csv), [place checks](PlaceChecks.csv) and [outlines](Outlines.csv) | District inventory, older site checks and 29 polygon repairs. The feature pin and the car start can be different. A site identification alone cannot confirm every entrance, footprint or height. |

The street sample covers all 25 districts. There are 27,756 further leads from the initial 2D screen. Some may describe separate levels, parallel approaches, alternate edges of the same road or sites touched by subsequent changes. These are candidates for review. No blanket verification of Seoul is implied.

## Driving agent

From the adjacent Seoul directory, request a local block or a game route link.

    ./Agent.command inspect inspect_city_block '{"lat":37.5915022,"lon":126.9524558,"radius_m":80}'
    ./Agent.command inspect inspect_kakao_route '{"origin":"start-palace","offset":0}'

The city block exposes fitted street widths and nearby reviewed sites with the review number, building ID, original area, game area and Kakao link. Distances are horizontal. During a private agent drive, compare_map_data returns the local block. Check the driving links, elevation and access before changing turns.

The map uses existing game inputs, including OpenStreetMap contributors under ODbL, Seoul and Korean government records as described in the game credits. The [gallery](../Seoul%20Gallery.html) shows the actual rendering of selected scenes. [Release notes](../City%20update.md) document the methods and limits.
