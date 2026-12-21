# Seoul Delivery · 출근길

## Board a morning bus

Open **Commute.command** beside Seoul.app. The starting stop is 홍대입구역, ARS 14015, in Mapo. The default hour is 08:00 KST on 8 May 2025. To try another district, open the **M** or **Tab** map, choose a district and press **Shift + U**. The game favors busy stops and lines with a recorded boarding profile. **U** alone cycles the existing services.

Walk toward the open front door with **W** and press **Y**. Change the camera with **V**. Press **Y** again to request a stop. **N** mutes the street mix and announcements. Korean announcements use the installed macOS speech voice when available. **E** while waiting away from a doorway returns you to a car. In free roam use **Shift + [** or **Shift + ]** to step through the 2025 hours. Choose the district again to pick another service for that hour.

In Terminal, the first argument selects a district from 1 to 25 in the atlas order. The second is hours since 1 January 2025 at midnight KST.

```sh
./Commute.command 13 3056   # Jongno, 8 May at 08:00
./Commute.command 16 4196   # Mapo, 24 June at 20:00
```

Open [the offline atlas](../Commute/index.html) to inspect 10,406 stops, hourly passenger counts for all twelve months, the street network and signal locations. The images show trips recorded in the game. The month and hour controls change the data beside the images. Use **Zoom to stop** to trace the first playable leg or inspect a stop. The coordinates link to OpenStreetMap. Rider.command starts [a scooter shift](Rider.md). The main Play.command in the field build opens Gwanghwamun.

## What comes from Seoul

- The stop compiler checks the node ID, ARS number, position and label against the game's mapped signs. A stop must keep the same number and remain within 5 m between the December 2025 and November 2026 registers. The 5 m gate measures agreement between inputs. Shelters, curb approaches and walkable platforms are fitted to the playable road. The 383 matched stops classified as 중앙차로 in both registers are eligible for raised islands. The template is 17 m by 3.06 m. Individual platform outlines, rail positions, paint and lighting are approximations.
- The game reads twelve monthly tables for 2025. At each matched stop it divides the total for the selected hour by the number of calendar days in the month. This gives an average across weekdays and weekends. The stop plates display up to three lines by recorded December activity that can be rendered by the font. The HUD gives both directions of passenger flow across the whole stop.
- For 4,207 of 4,286 distinct playable departure and line pairs, route-level observations support choosing a trip. Seven observed pairs exceeded the boarding alignment limit and are excluded from the demand-based selection. Other missing profiles lack an eligible stop or passenger record. The underlying network stores 4,340 legs on 123 lines. The game excludes 47 legs with a virtual endpoint. The simulation streams one local service. It can run at times with zero or unknown boardings. This is a historical demand model without a live timetable.
- Waiting groups represent about 3.5 minutes of average boarding demand, limited by clear space, shelter size and a 16-person local budget. At an initial pickup with at least 28 average boardings on that line in that hour and a clear queue position, a second animated passenger follows the first. Passenger appearance, duration of stops and behavior are simulated. No individual records are used.
- The traffic signal compiler matches T-GIS arm endpoints to 1,257 directed road approaches across all 25 districts. The geometry uses the source position, arm, lens count and available head count. The renderer can reduce the head count on short arms or skip a conflicting base. Other approaches retain the road-based model. Signal timing is simulated.
- The district boundaries, roads, storefronts, building heights, weather and vegetation have separate coverage and dates. See [map and data credits](CREDITS.md), [neighborhoods](Neighborhoods.md) and [lighting](Lighting.md). Surface materials and characters are artistic reconstructions.

## Placement audit

The route compiler measures the simulated front-door landing against each official stop pin. It rejects matches 13 m or more from either the public pin or the game sign. The same limit gates shelter alignment. The 4,207 retained pairs cover 4,214 departures, including repeated stop and line combinations. Their median offset is 3.88 m, the 95th percentile is 8.69 m and the maximum is 12.62 m. The street atlas gives the offset for the morning example in each district. Checks.json gives district results and the seven rejected matches. This measures internal alignment with a stop reference point, which may differ from the vehicle stopping point in the street.

## Rebuild and audit

The project contains compiled tables and source fingerprints. The raw municipal files are optional. Use Python with NumPy, Shapely 2, openpyxl and pyproj for the import. Run these commands from the project directory with the game closed.

```sh
python3 Tools/fetch_commute.py /tmp/seoul-public
python3 Tools/curb_counts.py /tmp/seoul-public
python3 Tools/gantries.py /tmp/seoul-public
python3 Tests/commute.py
```

The fetcher checks all 15 SHA-256 digests before importing. To validate a local dataset without network access add --check to the fetch command. The two importers regenerate Content/Metro/Pulse and Reference/Streets files for the commute. Repackage after importing. The offline test checks every stop, every route pair, monthly event totals and every mast against the street graph.

With the packaged Mac app available, **VerifyCommute.command** runs 25 approaches, boardings and departures, then checks the captures and writes the atlas under Saved/Commute. Use Python with Pillow for the image tests. **VerifyPassengers.command** exercises three longer bus rides and exits. **VerifyCity.command** checks district travel. **VerifyRider.command** plays through the 26 deliveries. Automated reviews disable voice output.
