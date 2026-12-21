# Seoul Delivery · Street and landmark update

## Play on this Mac

| Shortcut | How to use it |
|---|---|
| [Yonsei.command](Yonsei.command) | Start at 광화문 with a route to 연세대학교 정문. Drive with W, A, S and D. Space brakes and M opens the map. |
| [Drive to Yonsei.command](Drive%20to%20Yonsei.command) | Start the driving agent and take over with a driving key. |
| [Landmarks.command](Landmarks.command) | Start at the Yonsei gate in the camera tour. Left and right move between 21 scenes. WASD moves the camera, E and Q change height, J changes lighting, B hides the controls, Space takes a picture and C returns to play. |
| [Civic tour.command](Civic%20tour.command) | Visit a public building in each district. V switches between the entrance and roof, the arrows change districts and Y goes to the landmark tour. |
| [Seasons.command](Seasons.command) | Start on Hangaram-ro during cherry bloom. The game models seasons using local tree records and archived weather. |
| [Seoul Gallery](Seoul%20Gallery.html) | See 100 original game screenshots offline. Compare matches the camera position with the new models and selected height corrections switched off and on. Both images come from the same build. |
| [Street comparisons](City/index.html#check-1) | Step through the 127 ground-level comparisons. Only the external Kakao links need internet access. |

To start at one view directly, use the corresponding shortcut in Terminal with its number. For example, `./Landmarks.command 5` opens Underwood Hall, `./Landmarks.command 9` opens Sinchon U-PLEX and `./Landmarks.command 15` opens the stadium. The district tour accepts 1–25 and seasonal drives accept 1–8.

## Roads to Yonsei

We started with 97 example departures. They all reached the gate even with some visible road surfaces cutting into buildings. Comparing the road mesh against solid footprints exposed problems that route completion alone could miss.

The focused sample contained 127 road and building pairs across 122 footprints in all 25 districts. The game fits the edges at 111 pairs, clears 12 obsolete building solids affecting 14 pairs, trims one residual footprint in Wirye and preserves the open area below one terminal deck. Two separate checks on 인수봉로 and 반포대로23길 also led to fitted road edges. The surface, kerb and clearance changes affect 198 sections in 87 tiles. The driving graph and access rules are unchanged in this pass.

[Each review](City/StreetResults.csv) records the original game geometry, a visual Kakao Map observation and the result. The 127 updated surfaces and the two additional streets clear the associated ground solids after serialization. Exact curb offsets and widths are derived from the local game data and gap constraints. There are [27,756 other candidates](City/StreetChecks.csv) from the broader 2D screen still to assess. Some are expected to involve separate levels or duplicate roads.

### Packaged game tests

| Simulated start | Arrived | Distance | Longest wait | Largest final gap |
|---|---:|---:|---:|---:|
| [08:00 KST](City/Drives%200800.csv) | 260 / 260 | 3,014.41 km | 144.98 s | 1.21 m |
| [18:00 KST](City/Drives%201800.csv) | 260 / 260 | 3,014.43 km | 145.65 s | 2.38 m |

These are [234 affected origins, Gwanghwamun and 25 district controls](City/Departures.csv). Some share lanes, giving 212 distinct link sequences per run. The tests used the signed local development app, 75 ms simulation steps and moving traffic with rendering disabled. Every path matched its expected game route. The red-entry and vehicle, pedestrian and static-object intervention counters all stayed at zero. [Verification record](City/Drive%20verification.json)

An earlier evening run stopped at two bottlenecks affecting 12 departures. Cars now take turns when equally clear exits repeatedly receive the same priority. A lead car at a skewed merge can pull straight ahead briefly when turning immediately would swing the rear corner into a stationary neighbour. The game checks the actual vehicle clearance again. The 225-second queue timeout, crossing checks and traffic signals remain in force.

## Architecture and streets

- **Yonsei, Sinchon and Gwanghwamun.** Eleven buildings gained individual models. The gate, granite paving, eagle and red sculpture use separate geometry. The comparison gallery includes the three historic campus buildings, Sinchon shopfronts, KT West and the museum. References include [Yonsei](https://admission.yonsei.ac.kr/seoul/upload/info/20150828183538uz52kn.pdf#page=19), [the eagle](https://data.si.re.kr/photo/06n02509dc70000), [Sinchon](https://chunchu.yonsei.ac.kr/news/articleView.html?idxno=32028), [Hongik Books](https://mediahub.seoul.go.kr/archives/1076243) and [the museum](https://www.much.go.kr/MUCH/contents/M07060000000.do). [Site notes and source links](Seoul/Reference/Pilot/Landmarks.json)
- **Districts.** One civic site per district gained entrance and roof details. The game applies 21 of 43 reviewed height changes in 15 districts. The other 22 remain on hold because the evidence could describe a larger complex or another structure. [Height decisions](Seoul/Reference/Pilot/HeightEvidence.json)
- **Terrain.** The runtime checks passed for 762 tiles. It adjusted the base of 2,558 wall edges over changes of grade. Separate models cover [Seoul World Cup Stadium](https://sisul.or.kr/open_content/worldcup/guidance/mainst.jsp), the [climbing centre](https://www.jungnangimc.or.kr/html/01150400), Guil Station and eight Hangang Bus landings. The pier decks and connecting slopes are approximations. [Site decisions](Seoul/Reference/Pilot/TerrainEvidence.json)
- **Façades and shops.** Construction year, structure and storey information guide the façade where available. The placement check found space for 281,080 ground-floor and 83,486 upper-floor name records. It held back 619 inconsistent placements. Visibility also depends on camera distance and space for the sign. A business record cannot establish the exact door, sign artwork or current tenancy.
- **Street trees.** The screen checked 229,185 street-tree positions against 474,720 near-ground lane segments. Of 47,554 affected trees, 17,118 used a rotation or reduced canopy, 27,992 received a trimmed variant and 2,444 were withheld where the clearance could not be met. No mapped tree was relocated. The 226,741 visible trees passed the 4.1 m vehicle envelope for the sampled lanes. This excludes elevated decks and inferred park vegetation. [Tree measurements](Seoul/Reference/Pilot/Avenue.json)
- **Road paint.** The game added 17 supported bus inscriptions, rejoined 211 clipped labels across adjacent road sections and withheld 535 incomplete labels. The coverage test checked the rendered triangles for 34,588 visible road labels across 605 tiles. [Bus data](Seoul/Reference/Pilot/BusPaint.csv) · [Continuity decisions](Seoul/Reference/Pilot/PaintContinuity.csv)

Kakao Map and Skyview were used for visual checks at selected sites. Geometry comes from the project’s local road, building and terrain data. The game does not embed Kakao imagery, credentials or an exported city model. Building details, plant shapes and simulated traffic are reconstructions. The gallery and the drive results are evidence about this build. They cannot certify every street, entrance or live traffic state in Seoul.
