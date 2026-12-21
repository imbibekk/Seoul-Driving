# Driving to Yonsei

Use **Yonsei.command** to start at Gwanghwamun. **Nowon to Yonsei.command** starts the driver at 선경아파트입구. Take control with W, A, S or D. Space brakes.

## What was checked

Kakao Map was the sole external reference for this round of spot checks. The game works offline. It retains its existing street network and simulation data. No Kakao API key, map tiles or route-response archive are in the game.

The review covered selected departures or arrivals for 30 starts across the 25 districts. Twenty-five were the district sample, with five additional checks near changes. Different traffic recommendations alone were insufficient evidence for adding or deleting streets. The game uses a fixed destination outside Yonsei’s main gate.

The eight reviewed departure selections change which nearby game lane is eligible at spawn. They keep the source pins, vehicle restrictions and stop checks. The maximum displacement from the original place pin among those eight is 19.78 m. Several selections restore the previous approach after new tunnels made an outbound lane eligible.

The new package includes earlier ramp, tunnel and surface work. In total, 143 plans have different coordinates from the previous package. Those differences between builds do not establish real-world accuracy. The 143 plans and 19 comparison starts passed both morning and evening traffic tests in Unreal. The complete steering test covers 22,847 trips and one local destination. Only the 162 selected starts were run with moving traffic in this round.

## Reviewing a route

Open **Route Review.html** in a browser. The green replay and drive record show the earlier game. A dashed magenta line shows the revised game plan when it changed. Use **Review** to locate the first changed point, filter by starting district or follow an external Kakao Map link. Links use game coordinates. The first changed point can be a segment split. A partial check covers only part of a route.

**Districts.csv** groups the routes by starting district. Outside contains 27 boundary starts. **Traffic checks.csv** records the 324 game runs. The assessment checks arrival, path identity, end distance, red lights and intervention counters for vehicles, pedestrians and fixed obstacles.

Use the agent in the Seoul directory to get an external reference for a specific route or segment.

```sh
./Agent.command inspect inspect_kakao_route '{"origin":"junction-4075","offset":0}'
```

The agent leaves route status pending until a full match is established. It never treats another dataset, a link or a successful simulated drive as confirmation. Recorded data for the earlier game remains with that edition.
