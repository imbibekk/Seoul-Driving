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

## Myeongdong station on 30 December 2026

The visitor menu used the same westbound stop for every trip to Myeongdong. The [traffic island and station entrances](../Grounding/Toegye.csv) also allow arrival on eastbound Toegye-ro near Exit 3. The second approach is 11.36 m across from the original arrival lane. The median fence remains a barrier. The nearby pedestrian crossing is 11326 in the city's crossing layer. This change does not add a vehicle turn or a pedestrian crossing.

Only an area selection in the visitor menu can choose between these two approaches. Both use the full directed network. A second arrival has to save over 210 m and over 12 seconds. The [visitor report](Visitor%20choices.csv) records the arrival edge and the distance from the original lane point. Exact bus stop requests still use the original side.

In the 30 December comparison 13 of 26 approaches to Myeongdong changed, saving a combined 16.95 km. From [Gwanghwamun](https://map.kakao.com/link/by/car/Start,37.5746384,126.9772158/Approach,37.5608692,126.9853574) the traced drive decreased from 2.90 km to 2.26 km. The return at the head of Sejong-daero uses a signed movement, with lane arrows 16412 and 16415 in the city inventory. Directions vary with time and traffic. Reference links lead to Kakao and the imagery stays there.
