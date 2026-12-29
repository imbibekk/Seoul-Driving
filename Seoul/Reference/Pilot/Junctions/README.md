# Road and junction checks

These results describe the source with Namsan, Itaewon, Nodeul, Olympic-daero, Hangang railway and the Baegun market changes. Older files in the sibling Grounding directory describe previous builds.

- [Outbound](Visitor%20choices.csv) and [return](Return%20choices.csv) route plans cover 26 starts and 11 destinations in each direction. The [Yonsei changes](Yonsei%20changes.csv) compare itinerary IDs for the original and extended graph. All 22,848 starts have routes, including the zero-length route at the gate. These are planning checks. They do not measure traffic or certify every drive in Unreal.
- [Deck openings](Deck%20openings.csv) connect same-level pavement at [393 junctions](Deck%20junctions.csv) across all 25 districts. The [plan](Deck%20coverage.json) uses consolidated rails. The [execution check](Deck%20execution.json) uses individual rail segments emitted by Unreal. Among 36,805 movements, 153 rounded paths still have possible rail intersections, down from 303. No new flagged turns were introduced in the movement comparison. The same 2,581,258 slab faces were used before and after. [Review flags](Deck%20review.csv) also include straight lane tests. A flag needs inspection before it can be classified as a collision.
- [Footbridges](Footbridges.json), [access streets](Service%20access.json), [railway](Hangang%20railway.json) and [courtyard decisions](Courtyard%20views.csv) describe survey matches and manual checks. Dates in the courtyard sheet describe the imagery.

## Recheck the route plans

From the Seoul project directory run `bash Tests/check_routes.sh` with a C++20 compiler and zlib. This reads the game assets directly and compares the regenerated reports with the CSV files here. No Unreal installation or API credentials are required for this test.

## Street-level checks on 29 December 2026

At [Nodeul-ro](https://map.kakao.com/link/roadview/37.5173615,126.9450149) the June 2026 panorama shows an open right exit beside a continuing ramp. Mesh 33 used to put a barrier across mesh 17. The break in the edge line, steel and collision segment now uses the same station interval. The two paths continue to use their original graph IDs.

At [Seocho-daero](https://map.kakao.com/link/roadview/37.4884718,126.9962115) the centre line of each surface branch shared a node with the recessed road. The original chord ran across the tunnel wall. The [view of the uphill road](https://map.kakao.com/link/roadview/37.4885165,126.9968850) shows a narrow lane beside the cut. The two surface lanes now peel away before the wall and rejoin their mapped geometry at the next distinct shape point. The coordinates come from the existing city tiles. The widths, taper, paint and rail spacing are estimates. No panorama images are included.

Run the packaged game with `-nullrhi -SeoriReview` to check the four movements with four lane choices, the approaches, the footway and the tunnel. Run `Tests/DeckContacts.py` with NumPy and Shapely 2 to test how the offline rail check distinguishes adjoining decks from unrelated structures. A cut needs a traced drive, matching elevation and supporting pavement. The endpoint tolerance is 2.6 cm horizontally and 14 cm vertically. Search is limited to eight connections and 70 m of intermediate deck. A review flag alone never removes a barrier.
