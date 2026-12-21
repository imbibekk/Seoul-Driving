# Road and junction checks

These results describe the source with Namsan, Itaewon, Nodeul, Olympic-daero, Hangang railway and the Baegun market changes. Older files in the sibling Grounding directory describe previous builds.

- [Outbound](Visitor%20choices.csv) and [return](Return%20choices.csv) route plans cover 26 starts and 11 destinations in each direction. The [Yonsei changes](Yonsei%20changes.csv) compare itinerary IDs for the original and extended graph. All 22,848 starts have routes, including the zero-length route at the gate. These are planning checks. They do not measure traffic or certify every drive in Unreal.
- [Deck openings](Deck%20openings.csv) connect same-level pavement at [363 junctions](Deck%20junctions.csv) across all 25 districts. The [plan](Deck%20coverage.json) uses consolidated rails. The [execution check](Deck%20execution.json) uses individual rail segments emitted by Unreal. Among 36,805 movements, 303 rounded paths still have possible rail intersections. [Review flags](Deck%20review.csv) also include straight lane tests. A flag needs inspection before it can be classified as a collision.
- [Footbridges](Footbridges.json), [access streets](Service%20access.json), [railway](Hangang%20railway.json) and [courtyard decisions](Courtyard%20views.csv) describe survey matches and manual checks. Dates in the courtyard sheet describe the imagery.

## Recheck the route plans

From the Seoul project directory run `bash Tests/check_routes.sh` with a C++20 compiler and zlib. This reads the game assets directly and compares the regenerated reports with the CSV files here. No Unreal installation or API credentials are required for this test.
