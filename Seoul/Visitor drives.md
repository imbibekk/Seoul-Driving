# Seoul Delivery · Visitor drives

Open **Play Seoul.command** in the Seoul-Grounding folder. To drive from 광화문 to 연세대학교 정문 immediately, open **Gwanghwamun to Yonsei.command**. For a central bus lane, open **Jongno 101.command** and press Enter to ride or D to drive. Open **Guro to Seongsu.command** for a complete trip through the Sinwol tunnel or **Yeouido fork.command** to start just before the split. Take the marked right lane to Olympic-daero or stay left for Yeoui-daero.

For the route through **이수역** and **서리풀터널**, open **Dongjak to Gangnam.command**. **Seoripul walk.command** starts you on foot behind the glass barrier. Use **F8** to start another drive.

## Driving

For a source checkout, build the Mac app as described in the [project README](../README.md). Set `SEOUL_APP` to the absolute path of the resulting Seoul.app. From the Seoul folder run `bash Field.command visitors` for the menu, `bash Field.command visitor 11 0` for Gwanghwamun to Yonsei, or `bash Field.command visitor-return 11 0` for the reverse journey. The separate gallery and packaged shortcuts are optional.

- **R** switches between outbound and return routes in the visitor menu. Each direction follows its own permitted turns.

- **F8** opens the route menu. Use **← →** to choose a start. The first one is 광화문. The other 25 are one public site per district.
- **↑ ↓** or **W S** move between destinations. **1–9** and **0** select the first ten. **Y** selects Yonsei. **Enter** starts the drive. **Esc** closes the menu.
- Use **W A S D** or the arrow keys to drive. **Space** brakes, **V** changes the view and **L** shows the keys. **E** switches between driving and walking where available.
- If stuck on a GPS drive, stop and press **Shift+R** to reposition on a clear section of the same route up to 24 m behind you. This keeps your destination. If there is no safe gap, wait for traffic or reverse with **S**.

Open **index.html** beside the app to compare the game with the evidence. It works offline except for links to external sites. Pick a trip, zoom into the game trace and select a point to open Kakao Roadview. The arrow and distance use the game's drivable approach. A campus, station or shop label can be on another side of the road. The **Districts** tab groups 11 trips by starting district. **Before & after** compares 123 fixed-camera pairs at 74 locations. **Kakao checks** compares the distance of every menu trip with an observation from 19 December 2026 UTC. Filter for a larger gap to see where more work is needed. The **Tunnels** tab adds 12 views of Seoripul and Sinwol, plus the return drives. **Evidence** lists the sources, methods and limitations.

## Direct launch

Run `bash Field.command flyover` to join the Yonsei drive about 214 m before the end of 현저고가차도. The field launcher uses a lighter rendering preset. Prefix the command with `SEOUL_FULL_DETAIL=1` to compare the original graphics.

To test the packaged game on a Mac with Metal, set `SEOUL_APP` and use `DEST="$(pwd)/response-$(date +%s)" bash Tools/pilot_playtests.sh response`. The test uses separate saves. It checks recovery, drives 163 m across a loading boundary with offscreen rendering, reports frame times after 15 warmup frames, then checks arrival with traffic on the full route without rendering.

In the packaged folder use the commands below. In the project folder the corresponding script is `./Field.command`. The visitor arguments are **destination first, origin second**. When launching a different build, set `SEOUL_APP` to the absolute path of that app.

```sh
./Drive.command visitors
./Drive.command visitor 11 0
./Drive.command visitor 6 0
./Drive.command visitor 11 25
./Drive.command visitor 4 10
./Drive.command visitor 6 3
./Drive.command visitor 5 3
./Drive.command scene 55
./Drive.command scene 56
./Drive.command scene 57
./Drive.command scene 39
./Drive.command scene 49
./Drive.command scene 30
./Drive.command scene 35
./Drive.command crosswalk 3033
./Drive.command hump 13632
```

## Destinations

| ID | Car approach |
|---:|---|
|1|Myeongdong|
|2|Hongdae|
|3|Gwangjang Market|
|4|Seongsu|
|5|COEX west gate|
|6|Gangnam Station|
|7|Apgujeong|
|8|Dongdaemun Design Plaza|
|9|Namdaemun Market|
|10|Olympic Park N2|
|11|Yonsei main gate|

## Street scenes

The launcher places the player near the feature on an available road. Some images in the viewer are inspection cameras only. Scenes 30, 31 and 32 share an arrival location at DDP. To explore the Jong-ro bus lanes, use the bus launcher.

| ID | Scene |
|---:|---|
|1|Hongdae · 양화로18길|
|2|Sinchon · 신촌역|
|3|Toegye-ro · 퇴계로|
|4|Yonsei · 연세대학교 정문|
|5|Namsan · hillside footbridge|
|6|Namsan 1 · north toll plaza|
|7|Hannam · elevated road|
|8|Namsan 1 · return portal|
|9|Namsan 1 · towards downtown|
|10|Namsan Library · 소월로|
|11|Sowol-ro 3-gil · park tunnel|
|21|Gajwa Station · 가좌역 2번|
|22|Gubanpo · 구반포역|
|23|Sinnae · 신내동 방음터널|
|24|Inside the Sinnae enclosure|
|25|Hongik University · 홍대입구역 9번|
|26|Gajwa Station · 가좌역 1번|
|27|Dongho-ro · 동호로|
|28|Cheonggyecheon-ro · 청계천로|
|29|Myongji College · 명지전문대|
|30|DDP south · 동대문디자인플라자|
|31|DDP west · 어울림광장|
|32|Eulji-ro · 을지로|
|33|Seongsu · 성수동 아차산로|
|34|Line 2 · 성수역 서쪽|
|35|Madeul-ro · 마들로|
|36|Balsan-ro · 발산로|
|37|Uhyeon-ro · 우현로|
|38|Yeonnam-ro · 연남로|
|39|Sinwol IC · eastbound entry|
|40|Yeoui-daero · westbound entry|
|41|Olympic-daero · westbound entry|
|42|Olympic-daero · eastbound exit|
|43|Inside the eastbound tunnel|
|44|Separation of the eastbound lanes|
|45|Olympic-daero ramp to Sinwol|
|46|Westbound merge|
|47|Yeoui-daero · eastbound exit|
|48|Sinwol IC · westbound exit|
|49|Yeouido fork · 여의도 분기점|
|50|Inside the westbound tunnel|
|51|Seocho-daero · west approach to Seoripul|
|52|Seocho-daero · east approach|
|53|Inside Seoripul · toward Gangnam|
|54|Inside Seoripul · toward Isu|
|55|Seoripul · shared path on foot|
|56|Seoripul · eastbound entrance|
|57|Seoripul · westbound entrance|
|58|Seoripul · east exit|

## Turns beside buildings

Background drivers check three points along each car before attempting a tight corner. They can change the curve within the two connected roads. If a lane has no verified clearance they choose a different movement when planning a cruise. The player's map keeps the original road access and turn rules.

[District results](Reference/Pilot/Junctions/Right%20turns.csv) count directed pairs of surface links and their tested traffic lane variants. The review covers right turns with two approaches of at least 15 m, modeled widths from 4.65 to 11.9 m, and enough space to test the steering on both sides. The figures describe in-game clearance. They do not establish the legal status of a real turn.

To repeat the audit, launch the packaged game with `-nullrhi -FieldData -SeoulHour=3056 -BendReview -VerifyBends`. The log reports the results and the game's `Saved/MetroReview` directory contains a new `Bends.csv`. Run `python3 Tools/street_bends.py /path/to/Bends.csv --check` from the Seoul directory to compare the game output with the checked-in table. The script uses the existing Shapely 2 toolchain.

## What the drives establish

The packaged game completed 286 drives in simulated traffic over a combined 3,825.1 km. They cover 26 starts and 11 destinations, including six previously blocked runs. The farthest stop was 1.218 m from its planned road endpoint. The place pin itself can be another 13.74 m away. An independent graph comparison examined 22,848 starts for Yonsei. The 1,254 trips whose paths changed were replayed to the Yonsei approach. Shared sections count each time they were driven. Traffic, construction, parking access and permitted turns can differ on the street.

[Kakao Map](https://map.kakao.com/) was the comparison source for all 286 origin and destination pairs. Each directions link uses the same two road coordinates as the game. The recorded distances and principal roads reflect one review on 19 December 2026 UTC. Live recommendations change. [Kakao Mobility’s travel analysis](https://report.kakaomobility.com/foreign-tourists-beyond-seoul) helped select stops. The viewer opens Kakao for the live map. The game renders its own meshes and works offline.

The median absolute distance gap fell from 854 m to 777 m. Of 36 rerouted trips, 23 drew closer and 13 moved farther from the observed lengths. Another 12 changed in height only. 170 of 286 are now within 1 km of Kakao. The game is over 1 km longer in 33 cases and over 1 km shorter in 83. Similar totals can hide a different turn, bridge, portal or approach.

- [사당문화회관 to Gangnam](https://map.kakao.com/link/by/car/Start,37.4846557,126.9697688/Approach,37.4980652,127.0276749) went from 8.91 km to 5.50 km. Kakao showed 5.5 km. Opening the tunnel alone still left a 7.22 km detour. Repairing the other break at Isu brought the distance down to 5.50 km.
- [광화문 to Gangnam](https://map.kakao.com/link/by/car/Start,37.5746384,126.9772158/Approach,37.4980652,127.0276749) went from 12.07 km to 10.59 km. Kakao showed 10.6 km.
- [Guro to Seongsu](https://map.kakao.com/link/by/car/Start,37.5021182,126.8289935/Approach,37.5453328,127.0537885) went from 30.83 km to 29.36 km. Kakao showed 29.0 km.
- Guro to Myeongdong now uses the same tunnel corridor but went from 19.43 km to 21.25 km. Kakao showed 19.7 km. The city-centre approach still merits review.

The earlier graph stopped underground at the Sinwol split. The new connection reaches both Yeoui-daero and Olympic-daero in both directions. Nine menu drives use the tunnel from Guro. Eight additional return tests verified the branch used and the western approach. The main eastbound segment runs for about 5.96 km before the fork. [Seoul’s project description](https://news.seoul.go.kr/safe/archives/506675) includes the approaches in the 7.53 km project. The vertical profile, signs, lights and finishes are estimates.

## Under Seoripul Park

On Seocho-daero the game now runs beneath the park along the mapped tunnel corridor. Three roads and two paths remain above the car. [Seoul’s opening report](https://mediahub.seoul.go.kr/archives/1224411) and [Seocho-gu](https://www.seocho.go.kr/site/seocho/ex/bbs/View.do?bcIdx=283416&cbIdx=57) describe a six-lane passage with a separate 2.4 m path. The geometry follows the road endpoints. The level, lighting, glass and surface treatments are models. The game checked 11,322 roadway samples, 6,510 barrier samples and 2,170 steps along the walkway.

Near [Isu](https://map.kakao.com/link/roadview/37.4851121,126.9813637), a 92.5 m section of Sadang-ro had been split off under a new map ID. Seven unchanged vertices, four national links and 488 lane samples supported reactivating both directions while keeping turn rules. Three of the 11 Dongjak departures continue east inside the tunnel. Three westbound test drives returned from Gangnam, COEX and Olympic Park.

## Reading the data

Use **Data** beside the app or **Reference/Pilot/Grounding** in the project. The origin and destination numbers are the menu IDs. The larger graph IDs identify individual lane anchors.

- **Kakao comparisons.csv** includes a review date, original and current in-game distances, a signed distance gap, an observation and the corresponding live directions link. **Sinwol returns.csv** records eight westbound tests. **Seoripul returns.csv** records three.
- **Route coverage.csv** and **Roads by drive.csv** break down the measured game trace. The lane survey checks distance and direction. Repeated road sections count on each trip. The plan-view survey cannot establish that vehicles are on the same deck.
- **Replays.csv** and **Yonsei replays.csv** record game outcomes. The local reports tie them to the tested executable. **Street approaches.csv** records 37 game renders, the vehicle headings, Roadview links and brief observations.
- **Visitor choices.csv** compares the live planner with two diagnostics. The first prefers shorter edges while keeping direction, turn and vehicle-fit constraints. It found over a kilometre of potential savings on 97 trips. The second drops the advisory left-turn penalty and achieved that threshold on none. Edge totals differ from smoothed traces. Narrow means under 6.5 m in the game. The costs of all three paths use the original scoring rules. Alternative paths have no traffic replay or independent approval.
- **Building screening.json** covers 466,738 game outlines in 310 tiles. **Body clearance.csv** details 145 candidates checked with a 4.73 × 2.15 m rectangle swept along planned surface paths. No contact was found. The smallest estimated gap is about 4 cm by a [Jayang-dong gatehouse](https://map.kakao.com/link/roadview/37.5363967,127.0708359). **Toll clearance.csv** separates the Namsan 1 canopy from its islands. The nine toll approaches had at least 0.81 m lateral clearance and 2.12 m overhead reserve in the model. These checks cover the planned paths and selected structures. They cannot certify manual steering, every overpass, other obstacles or real building heights.

- **Alignment review.csv** inspects 727 previously flagged directed links. Of 187 with exact vertex pairs under different IDs, the Isu block accounted for 12. The other 175 need more evidence. The 540 unmatched cases include possible changes of shape or subdivision. A Roadview link is a way to inspect each case.
- **Sadang clearance.csv** compares 72 controlled paths before and after the two Sadang fixes. At the [signal](https://map.kakao.com/link/roadview/37.4874298,126.9750278), the car now turns a little wider. At the [lane transition](https://map.kakao.com/link/roadview/37.4831713,126.9744659), traffic eases into the through lane. We kept the post and building in the model. The minimum clearances in this test were about 72 cm at the post and 41 cm at the corner. These estimates describe the game models.

## Repeating the checks

Use a full project checkout with the matching city data and packaged Mac app. The scripts write new output folders and separate game saves. Substitute a fresh absolute path for each new run. The app works without API credentials.

```sh
export SEOUL_APP="$PWD/../../outputs/Seoul-Grounding/Seoul.app"
export PYTHON="$PWD/../../work/cityenv/bin/python"
export DEST="$PWD/../../work/verify-$(uuidgen)"
bash Tools/pilot_playtests.sh all
"$PYTHON" Tools/pilot_visitor_views.py --app "$SEOUL_APP" --output "$DEST/Approaches" --reference Reference/Pilot/VisitorDrives.json
clang++ -std=c++20 -O2 -ffp-contract=off -ISource/Seoul/Public -ISource/Seoul/Private -ITests Tests/VisitorChoices.cpp -lz -o "$DEST/choices"
"$DEST/choices" "$DEST/Visitor choices.csv"
"$PYTHON" Tests/BodyChecks.py
clang++ -std=c++20 -O2 -ffp-contract=off -ISource/Seoul/Public -ISource/Seoul/Private -ITests Tests/SinwolChecks.cpp -lz -o "$DEST/sinwol"
"$DEST/sinwol"
clang++ -std=c++20 -O2 -ffp-contract=off -ISource/Seoul/Public -ISource/Seoul/Private -ITests Tests/SeoripulChecks.cpp -lz -o "$DEST/seoripul"
"$DEST/seoripul"
```

The test script also accepts `streets`, `menu` and `yonsei` separately. The offline regeneration in [Crossing ground.md](Crossing%20ground.md) checks the generated data against what was compiled. Run the regeneration in a separate directory. To repeat the surface and building review, follow the steps at the end of that guide.
