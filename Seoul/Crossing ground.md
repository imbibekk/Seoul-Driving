# Matching crossings, curbs and roads to public data

## How to inspect a change

Open the atlas beside **Seoul.app**. Select **Districts** for the 25 field checks. Use **Before & after** to compare the same camera positions, change the blend and open the matching Roadview page. All packaged pixels in those pairs come from the game. A panorama can face a different way, show the street above a tunnel or predate works. Its month and the assessment are recorded when available. The aligned-camera process follows the [0xMovez article](https://movez.substack.com/p/gpt-63-astra-how-to-build-a-realistic). Holding the camera and clock still helps reveal a disappearing crosswalk, a shop placed under a roof or a sign in the travel lane. **Kakao checks** lists every menu pair. **Sinwol** shows the underground fork, two westbound approaches and the return tests.

## Crossing centres

The source checks combine three municipal records and the B3 pedestrian marking layer. The matcher rejects a different road arm or level, missing curb clearance, contradictory measurements, poor axis or extent, and conflicts with walking or delivery routes. The accepted entries sit on the existing street mesh. Roadview provides a visual check and can suggest a hold. A point on the map alone does not supply a crossing width or a safe walking line.

Across 124 accepted adjustments, the median centre offset from the selected reference fell from 4.61 m to 1.04 m. These are fit residuals against the records used to fit the crossing. They do not measure independent field accuracy. The imagery check covered one site per district. Markings were visible near 23 sites. The two in Gangbuk and Yangcheon remained inconclusive.

- [Seoul crossing coordinates and details, OA-23081](https://data.seoul.go.kr/dataList/OA-23081/F/1/datasetView.do)
- [District inventory, OA-22906](https://data.seoul.go.kr/dataList/OA-22906/S/1/datasetView.do)
- [Earlier survey, OA-15554](https://data.seoul.go.kr/dataList/OA-15554/A/1/datasetView.do)

Use `Reference/Pilot/CrossingGround.json` to inspect the accepted and rejected cases. `CrossingHolds.json` records runtime exceptions. The menu also has a **Myongji College** street view. There, the four vertices of city record 06-0000019144 help define the wide, flared crossing. Its opening is wider than the template at both curbs.

## Lane markings and humps

The [Seoul centre marking register, OA-15537](https://data.seoul.go.kr/dataList/OA-15537/S/1/datasetView.do) supplies line IDs. Independent B2 strokes supply the double-line positions. The game clips paint to existing road triangles. Of 48 stretches examined in Roadview, 43 passed in 18 districts over 1,255.99 m. Five remain on hold. A physical rail at Balsan-ro and posts at Uhyeon-ro also cleared the A2 travel paths and nearest game lanes. The remaining fitted sites received paint alone. Heights and spacing of posts are estimates.

The [Seoul speed hump layer, OA-15541](https://data.seoul.go.kr/dataList/OA-15541/A/1/datasetView.do) and C4 evidence yielded 165 sites in 24 districts. 131 are visual markings. For 34 physical humps the model uses an estimated 100 mm rise. No eligible case passed in Dongdaemun.

## Road and building evidence

- The [KoreaWorld repository](https://github.com/yj-yu/koreaworld-rpg/blob/9eba4c7b370fa43f542f35eeb05b436834c109d1/public/data/hd/sources.json) supplies a converted snapshot of the [NGII precision road survey](https://www.data.go.kr/data/15059912/fileData.do) via VWorld. The input manifest pins the source revision and 162 file hashes. A2 segments describe travel direction. B2 and B3 distinguish lane markings and pedestrian features. C4 helps corroborate humps. Credit NGII and the converted data source alongside existing game credits.
- The road network retains [OpenStreetMap contributor data](https://www.openstreetmap.org/copyright) and uses national road links and the existing terrain and building records. The Samil-daero, Hannam and Sowol-ro work preserves original network IDs. Mapped vertices and shared endpoints establish connectivity. Heights through gaps are estimates.
- The [Seoripul opening report](https://mediahub.seoul.go.kr/archives/1224411), national tunnel register and six directional links support the 400 m passage and lane layout under the park. The city and [street views](https://map.kakao.com/link/roadview/37.4899810,127.0016406) support three lanes each way, resolving conflicting inventory counts. The A2 survey is strongest at the open approaches. The underground elevation and detailing are modelled. See [west portal](https://map.kakao.com/link/roadview/37.4886784,126.9970955) and [east portal](https://map.kakao.com/link/roadview/37.4904750,127.0029327).
- At Isu, the lane graph retained the parent road ID after a map split. We compared all seven source positions on the 92.5 m section, both directed sets of game links, the traffic rules, the city road mesh and all eight lane traces. The clearance tests for two other Sadang approaches use the mapped signal post and building outlines.
- The Sinwol restoration uses 20 [national standard node and link](https://www.its.go.kr/nodelink/nodelinkRef) records, the [national tunnel inventory](https://www.data.go.kr/data/15081955/fileData.do), [Seoul’s opening announcement](https://news.seoul.go.kr/safe/archives/506675) and the mapped tunnel and ramp endpoints. The observed Kakao route to Seongsu indicated a fork after about 5.9 km. The national centreline runs for about 5.97 km there. The game reaches the split at 5.96 km. The resulting graph adds 3,009 directed segments. The two main covered paths measure 7.32 km eastbound and 7.30 km westbound. Their endpoints differ from the limits of the civil works.
- [Kakao Roadview](https://map.kakao.com/link/roadview/37.5252217,126.9056738) informed the finishes, the portal treatment and the colour guide. The camera may open above ground. The vertical alignment between the surface and the underground road is modelled. The game uses a separate level at the split, retaining walls on the open ramps and branches whose end nodes join the existing roads. The clearance review sampled 59,178 points underground and 3,807 on open cuts.
- [Seoul's bus lane description](https://news.seoul.go.kr/traffic/archives/35513), stop IDs 01012 and 01010 and the A2 and B2 surveys anchor four bus paths shared by 14 services on Jong-ro. The islands and painted widths are modelled.
- [Sinnae public drawings](https://www.g2b.go.kr/pn/pnp/pnpe/UntyAtchFile/downloadFile.do?bidPbancNo=20240310891&bidPbancOrd=000&fileSeq=13&fileType=&prcmBsneSeCd=07#page=8) give the span and length for the 150 m, 51-rib noise enclosure. The crossfall and finishes are estimates.
- [Seoul’s DDP feature](https://news.seoul.go.kr/citybuild/archives/200861) and the [public brief](https://www.g2b.go.kr/pn/pnp/pnpe/UntyAtchFile/downloadFile.do?bidPbancNo=R25BK00748113&bidPbancOrd=000&fileSeq=2&fileType=#page=8) inform the roof and panel treatment. The shell uses the existing site ring and a 29 m maximum. Its 31,552 faces approximate the panels. The 3D shape is interpretive.
- **Reference/Pilot** contains the generation reports. **Grounding** below it contains the game route checks. **Data** beside the app contains the player-facing reports. The route evidence covers those paths only. The buildings and every Seoul side street have not been surveyed individually.

## Offline regeneration on the project Mac

From the main repository's `Seoul` directory, use the source caches from the same project workspace. The Python environment requires NumPy, Shapely, pyproj, pyshp, openpyxl and the project tools. The script checks the regenerated Unreal include files byte for byte. It makes no external requests. Paths can be overridden for a different checkout.

```sh
root="$(cd ../.. && pwd)"
export PROJECT="$PWD"
export PYTHON="$root/work/cityenv/bin/python"
export CACHE="$root/work/agentdrive/Fit198Lab/cache"
export SURVEY="$root/work/source-review/hd"
export MANIFEST="$root/outputs/Seoul-Data-Review/Source/Source checks.json"
export WALK="$root/work/walk"
export ROAD_DATA="$root/work/sv-cache"
export TUNNELS="$root/work/yonsei/sources/MO-15081955.csv"
export SEOUL_FILES="$root/outputs/Seoul-Data-Guide/Official-Files"
export AREAS="$root/work/ground-study/dong.geojson"
export HUMPS="$root/work/source-review/OA-15541-14.zip"
export DEST="$root/work/regenerate-$(uuidgen)"
bash Tools/pilot_regenerate.sh
export ROAD_REBUILD="$DEST"
```

The first extension writes the Samil network to `$ROAD_REBUILD/expanded`. Sinwol then writes to `$ROAD_REBUILD/sinwol` and Seoripul writes the final graph to `$ROAD_REBUILD/seoripul`. Keep all stages so that changes to links or road names can be traced.

## Reproduce the 286-route study

Run the regeneration above and the [Visitor drives](Visitor%20drives.md) test suite from the same directory. Keep `ROAD_REBUILD` from regeneration and point `DEST` at the completed test output. A `streets` run is enough for the route exports. Choose a fresh study folder.

```sh
traces="$(cat "$DEST/Saves.txt")/proof-all/Saved"
study="$root/work/study-$(uuidgen)"
graph="$ROAD_REBUILD/seoripul"
mkdir -p "$study"
"$PYTHON" Tools/pilot_visitor_lanes.py --source "$traces" --cache "$graph" --hd "$SURVEY" --manifest "$MANIFEST" --output "$study" --places Reference/Pilot/VisitorDrives.json
"$PYTHON" Tools/pilot_visitor_streets.py --source "$traces" --cache "$graph" --output "$study"
"$PYTHON" Tools/pilot_visitor_corridors.py --its "$ROAD_DATA" --source "$traces" --cache "$graph" --walk "$WALK" --output "$study"
"$PYTHON" Tools/pilot_visitor_buildings.py --city "$root/outputs/Seoul-Pilot/Roads/City" --cache "$graph" --source "$traces" --report Reference/Pilot --study "$study" --output "$study"
for name in SadangChecks LinkChecks
do
  clang++ -std=c++20 -O2 -ffp-contract=off -ISource/Seoul/Public -ISource/Seoul/Private -ITests "Tests/$name.cpp" -lz -o "$study/$name"
done
"$study/SadangChecks" "$study/trajectories.csv"
"$PYTHON" Tools/pilot_sadang_clearance.py --city "$root/outputs/Seoul-Pilot/Roads/City" --sites Content/Metro/Pulse/Sites.bin --traces "$study/trajectories.csv" --output "$study"
"$PYTHON" Tools/pilot_split_audit.py --cache "$CACHE" --expanded "$graph" --report Reference/Pilot --native "$study/LinkChecks" --official "$ROAD_DATA" --hd "$SURVEY" --manifest "$MANIFEST" --output "$study"
```

Compare the route, lane and clearance exports with `Reference/Pilot/Grounding`. Camera and direction notes are dated observations. The scripts do not redownload the map or recreate historical directions.
