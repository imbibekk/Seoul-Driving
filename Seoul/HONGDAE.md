# Seoul After Dark · Hongdae 0.22

A native Unreal Engine 5.7 C++ project for the Hongik University Station area in Seoul. The starting point faces northeast on Yanghwa-ro about 51 m before Exit 9. The map extends along Hongik-ro to the Hongdae photo locations. Press **Y** for the side street behind CGV. Press **I** to walk into the Stand Oil flagship at 151 Yanghwa-ro. Press **K** to switch between the Shoopen window and the mall entrance at 153 Yanghwa-ro. Press **J** to watch the two displays across the street. Press it again to cycle through NINE, the two shops and the entrance at 152 Yanghwa-ro, followed by the tower, storefront and glass corner at 148. Press **B** in Play mode to explore the shop at 156 Yanghwa-ro in first person. Press **N** to start at the Red Road café corner. Press **F** to lower the camera and walk the square.

## Current state

Version 0.22 includes the saved Hongdae level, 384 mesh assets, 113 textures and 306 materials including a ground contact decal. The game module builds on this Mac with Unreal Engine 5.7.4. The native game mode has completed the station delivery, Red Road walk, shop visits and 30-view camera check. The lighting uses a cool sky and softer shop and station fixtures. The in-game traffic and walking characters have short-range contact shadows.

**Start with Play.command** for the game or **Prepare.command** for the editor. The project archive includes native assets and C++ source. A new machine must compile the game module and cache shaders. Launch scripts use the default Epic install path or an optional engine folder. For a full rebuild of the art, use a duplicate project with the generated Hongdae.umap and Materials, Textures and Meshes directories moved out of Content/Seoul. Keep Data in place. This will re-create the level from the bundled source and replace manual edits in the duplicate.

The images labeled Cycles are Blender Cycles renders of the mesh stream fed to the importer. They include a separate HDR lighting setup, haze, a fixed arrangement of sample traffic and, in some views, optical glow. Unreal uses its own sky, lights, fog, tone mapping and Lumen settings. Appearance will differ. The linked Blender study has the same geometry and sixty selectable review angles at timeline frames 1–60. It is an editable visual reference. Changes to it do not flow back automatically.

## Play on Mac

Open **Play.command** to launch the game in a window using the installed Unreal Editor. On a fresh extraction it will build, import and check the level first. It uses the same engine path as Prepare.command. For another installation use `bash Play.command "/Volumes/Studio/UE_5.7"`. Press **G** for Exit 9 on foot, **V** for first person, **W A S D** to move and **R** to return to the car. Use **Command + Q** to quit the game window.

## Quick visual check

After Prepare.command finishes and the editor closes, run `bash Review.command --quick`. An optional engine directory can follow the flag. Add `--exit` to close this review session automatically after the checks. This records eight views at 1920 × 1080 under Saved/SeoulReview/Quick. Open Compare.html, choose **Quick set** and drag the divider to check framing, lighting, road contact, the crowd and close-up materials. **Show all 60** returns to the separate full capture set. The editor log prints SEOUL_REVIEW_FINISHED when capture and contrast checks succeed.

## Route 271 in 0.21

Open Hongdae-Review.html in a browser. Select **271** to see the vehicle near Exit 9, or **Stop** for the median platform. Choose **Compare with 0.20** and move the divider. The blue shape marks the bus on the map. The film button **▶ 271 · 6s** plays three shots at stop 14-016. The green lines track the individual doors.

Both buses follow Yanghwa-ro inside this district. Stop 14-015 faces Donggyo-dong and stop 14-016 faces Seogyo-dong. Each front door stops at the longitudinal position of a mapped stop. Platform widths and lateral offsets are modeled for clearance. The model is an interpretation of local photographs. The seats, passengers, license plates and artwork are illustrative. Riders stay seated or on the platform. There is no boarding interaction or live timetable.

The controller turns each wheel using a 508 mm radius. The four leaves swing inward to 87° during a six-second stop. In the second shot, the film skips 2.5 seconds of waiting. Animation restarts at the beginning of a new play session. The editor review cameras show a parked pose with closed doors.

After building and importing into a fresh project folder, run `bash VerifyPlay.command --route271`. It accepts the same optional engine path or `--app /path/to/Seoul.app` as the other motion checks. It should produce Route271_0000.png through Route271_0143.png at 1280 × 720 under Saved/SeoulPlayReview and, if FFmpeg is available, Hongdae-Route271-Unreal.mp4. Before saving each image the game checks the attachment and rotation of each wheel and door. It also checks the westbound vehicle at the open, closed and departure marks. The success marker is SEOUL_ROUTE271_OK. Play the 271 film in the offline viewer and use **Compare Unreal frames** to overlay the numbered PNGs. Check the front step at frame 36, the paired leaves at frame 76 and the wheel at frame 136. Native captures are separate from the project archive.

Recreate the Cycles study from the project directory with these commands.

```sh
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/foot.cpp -o ../foot
../foot ../walk.txt
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/route271.cpp -o ../route271
../route271 > ../platform.txt
python3 Tests/route271.py ../platform.txt ../walk.txt
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P Tools/preview.py -- 960 10 motion 0 144 1 boarding
ffmpeg -framerate 24 -i ../boarding/%04d.png -frames:v 144 -an -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart ../Hongdae-Route271-Cycles.mp4
```

## Close-up review in 0.20

Open **Hongdae-Review.html** in the accompanying files. Select **Materials** to compare the previous street with this revision. The four buttons select the canopy, market scarf, guide reader and starting vehicle. The comparisons use identical lens positions. They include lighting and fabric changes together. The **Exit 9** film follows the two camera paths in the game’s recording mode.

Use a fresh extraction before importing. The new lights and materials need a new map and texture imports. After **Review.command**, load the saved PNGs using **Match UE stills**. Check the sweater at the shoulder for texture seams, the coat under the market lights for distracting gloss and the car for readable rear light strips. The people are stylized background models. Their faces, outfits and the reflective properties of the materials are artistic estimates.

The importer uses normal and packed texture maps from the eight pedestrian and three car models. Tools/detail.py adds fine cloth relief and adjusts roughness and metallic response. Green stores roughness and blue stores metallic. Both are linear. The saved normal maps use OpenGL orientation. The Unreal importer reverses the green channel once. The original models remain in Reference/Models. The four rectangular fixtures under the canopy and the soft fill beside the map are estimated.

StreetTangents.h precomputes UV weights for each walk cycle. It updates the tangent direction from the moving mesh after head motion, gait blending and stopping. The courier uses the same calculation for the body. The backpack is a separate material. Tests/tangents.cpp checks the UV orientation, fallback axes and 576 poses. The editor inspection checks the saved material assets and light locations. Cycles calculates its own tangent bases.

## First build on Mac

1. Install Unreal Engine 5.7 with the editor, Mac platform support and matching Xcode and Metal tools. Epic's [Mac requirements](https://dev.epicgames.com/documentation/en-us/unreal-engine/macos-development-requirements-for-unreal-engine?application_version=5.7) and [installation instructions](https://dev.epicgames.com/documentation/en-us/unreal-engine/install-unreal-engine?application_version=5.7) describe the setup. Reserve space for derived data and shader builds.
2. From the unzipped project directory, run `bash Prepare.command`. For an external installation, pass the directory containing Engine as the first argument, for example `bash Prepare.command "/Volumes/Studio/UE_5.7"`. The default is `/Users/Shared/Epic Games/UE_5.7`. The script builds SeoulEditor, opens an empty level and runs Tools/bake.py, reads the new level back in a fresh editor session, then launches the map. The first shader and distance-field build can take time.
3. Check Saved/Logs/SeoulCheck.log for SEOUL_MAP_OK. A fresh import also writes SEOUL_BAKE_OK to Saved/Logs/HongdaeImport.log. If a bake fails after saving a partial map, use a fresh extraction to rerun it. Preserve any manual edits. The script skips import when a map already exists.
4. Press Play in the editor. To take comparison shots, close the editor and run `bash Review.command` with the same optional engine path. The script asks the editor for sixty 1920 × 1080 views in Saved/SeoulReview. It waits for a complete new PNG at each angle. Check the Output Log for SEOUL_REVIEW_FINISHED or SEOUL_REVIEW_FAILED. The editor remains open. Tools/review.py can also run directly in the editor's Python environment.

5. For the optional gameplay check, run `bash VerifyPlay.command` after the first successful build and import. Use the same optional engine path. This launches a separate game process, drives from the starting point, brakes, leaves the car and walks past Exit 9 and follows the shopping street to the café corner. A second pass starts back on Yanghwa-ro and runs the courier delivery, parking near Exit 8 and walking around the bicycle. A third pass walks from the sidewalk into LG Palace and back. The next stop uses the J shortcut and checks the two screens across the road, then visits NINE and the shopfronts at 152 and 152-6, then crosses to Topline Tower, its store and the rounded glass frontage at 148. The visitor enters Stand Oil from the pavement, turns to the product table and glass railing, then returns outside. Two K stops check the first-person lens and direction at 153 Yanghwa-ro. Three tree-lined viewpoints follow. The last sequence checks four western views and the return to walking. It requests thirty screenshots in a new subfolder of Saved/SeoulPlayReview and exits the test process. The check runs only with the standalone review flag and skips checkpoint writes. Inspect Drive.png, Walk.png, Courier.png, RedRoad.png, Exit8.png, PalaceShop.png, YanghwaFirst.png, YanghwaNext.png, NineFirst.png, NineNext.png, NineLast.png, NineShops.png, NineDoor.png, TrackFirst.png, TrackNext.png, TrackLast.png, TrackShop.png, TrackCorner.png, FlagshipSalon.png, FlagshipCourt.png, ShoeWindow.png, MallLink.png, Ginkgo.png, Zelkova.png, PalaceWalk.png, HongikDrive.png, LotteCorner.png, MercureTower.png, MercureEntry.png and HotelWalk.png for unloaded materials, lighting and framing. In Saved/Logs, SEOUL_PLAY_OK indicates the route finished, screenshots were written, pedestrians and traffic loaded, the ground trace succeeded and the delivery and shop visit finished on foot. The Mac script also checks all thirty PNGs for blank and repeated images using Core Graphics. The route also checks all three signal materials at each junction and tests player and traffic brake lights. This command has yet to run inside Unreal.

No map service, online account or API key is used by the scene generator. Procedural Mesh Component, Editor Python and Editor Scripting Utilities are enabled in the project descriptor. The offline geometry is included, so the optional geometry rebuild below is unnecessary for normal use.

## Local Mac app

After installing the engine and Xcode, run `bash BuildMac.command` from the extracted project to prepare the level, package a Development build and run a short gameplay check without opening the interactive editor. This uses Unreal Automation Tool. It can take substantial time and storage for generated shaders, cooked content and build intermediates. You can choose the engine installation and output folder.

```sh
bash BuildMac.command "/Volumes/Studio/UE_5.7" "/Volumes/Studio/Hongdae Builds"
```

By default each run creates a fresh folder under ../Seoul-Builds. Packaging.log records BuildCookRun output. The command looks for Seoul.app and launches its executable with `-HongdaeReview`. To repeat only the standalone test, use `bash VerifyPlay.command --app "/path/to/Seoul.app"`. The route captures Drive.png, Walk.png, Courier.png, RedRoad.png, Exit8.png, PalaceShop.png, YanghwaFirst.png, YanghwaNext.png, NineFirst.png, NineNext.png, NineLast.png, NineShops.png, NineDoor.png, TrackFirst.png, TrackNext.png, TrackLast.png, TrackShop.png, TrackCorner.png, FlagshipSalon.png, FlagshipCourt.png, ShoeWindow.png, MallLink.png, Ginkgo.png, Zelkova.png, PalaceWalk.png, HongikDrive.png, LotteCorner.png, MercureTower.png, MercureEntry.png and HotelWalk.png. The log reports SEOUL_PLAY_OK only after checking the route, camera stop, actors, movement and data counts. This does not score the lighting or certify that shaders compiled correctly. Inspect the PNGs and logs for visual defects. Review.command provides the separate editor comparison pass.

The build scripts preserve local Xcode signing settings. Distribution signing, notarization and App Store submission are outside this local workflow. See [Epic’s build operations guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/build-operations-cooking-packaging-deploying-and-running-projects-in-unreal-engine?application_version=5.7). The Mac shell harness exercises paths and failure handling with simulated commands. The real build, packaging and in-engine checks are pending.

## Compare the views

Open **Compare.html** from the unzipped folder. It works offline. Before import you can inspect the Cycles views with the arrows and menu. Reload it after Review.command finishes. Drag the divider to inspect framing, lettering, occlusion, curb height, wheel contact, fog and exposure. A matching screenshot must be present for the slider to appear. The capture script checks file completion and dimensions. On macOS it checks for very dark, very bright, low contrast and repeated frames. See Saved/SeoulReview/Contrast.txt. These are coarse failure checks. They cannot measure realism.

The separate Hongdae-Review.html gallery can also load the files. Click **Match UE stills** and select the Review_ PNGs in Saved/SeoulReview. The gallery pairs them by camera name, marks available thumbnails in green and places the selected image on the right of the split. Switch views with the arrow keys. **Clear** releases the selected images. This comparison uses the editor captures from Review.command. Gameplay shots from VerifyPlay.command use different lenses and filenames. The gallery keeps the PNGs on your device.

| Blender frame | View | Unreal camera |
| --- | --- | --- |
| 1 | Station entrance | Review_Exit9 |
| 2 | Exit 9 beside the street map | Review_Exit9Side |
| 3 | Yanghwa-ro eastbound | Review_Boulevard |
| 4 | Player sedan at spawn | Review_Driver |
| 5 | LG Palace | Review_LGPalace |
| 6 | E-Land and the H1 display | Review_Eland153 |
| 7 | Mirae Plaza at Exit 8 | Review_Mirae166 |
| 8 | Route 271 bus stop | Review_Bus271 |
| 9 | Red Road café corner facing Exit 9 | Review_RedRoad |
| 10 | Market stalls near LG Palace | Review_Market |
| 11 | Fashion Street pedestrian square | Review_FashionStreet |
| 12 | Busking stage | Review_Busking |
| 13 | Bakery and records | Review_Bakery |
| 14 | Bunsik snack stand | Review_Bunsik |
| 15 | Exit 8 steps and canopy | Review_Exit8Steps |
| 16 | Exit 8 street corner | Review_Exit8Street |
| 17 | Exit 8 crossing | Review_SignalEast |
| 18 | Eastbound island approach | Review_MedianEast |
| 19 | 156 Yanghwa-ro entrance | Review_PalaceEntry |
| 20 | Shop aisle | Review_PalaceShop |
| 21 | Colonnade facing the station | Review_PalaceWalk |
| 22 | Exit 9 canopy and station sign | Review_Exit9Canopy |
| 23 | Stand Oil at 151 Yanghwa-ro | Review_Yanghwa151 |
| 24 | Both displays across the boulevard | Review_YanghwaBoards |
| 25 | Ginkgos on the approach to Exit 9 | Review_YanghwaGinkgo |
| 26 | Zelkovas on Fashion Street | Review_PlazaTrees |
| 27 | Westbound past LG Palace | Review_WestboundTrees |
| 28 | Mercure and H-Cube across Yanghwa-ro | Review_Mercure144 |
| 29 | Looking up at L7 from the southwest | Review_Lotte141 |
| 30 | Crossing Hongik-ro toward the station | Review_HongikCrossing |
| 31 | Walking toward the Mercure shops | Review_MercureArcade |
| 32 | Exit 9 neighborhood guide | Review_Exit9Guide |
| 33 | Exit 9 evening pedestrians | Review_Exit9Walk |
| 34 | E-Land, 153 Yanghwa-ro | Review_ElandTower |
| 35 | Shoe shop window | Review_ShoeWindow |
| 36 | Mall connection to the station | Review_MallEntrance |
| 37 | Stand Oil entrance | Review_StandOil |
| 38 | Handbags and shoes | Review_CarryDisplay |
| 39 | Two-level display court | Review_MediaCourt |
| 40 | Stand Oil façade and Vega screen | Review_Facade151 |
| 41 | Lane between 151 and 153 Yanghwa-ro | Review_YanghwaLane |
| 42 | Approaching the one-way junction | Review_WorldCupApproach |
| 43 | Angled entrance to 쌥이리 | Review_ThaiCorner |
| 44 | Looking back to the boulevard | Review_YanghwaReturn |
| 45 | NINE display and tower | Review_Tower152 |
| 46 | ABC-Mart and FOLDER | Review_Stores152 |
| 47 | Grand Stage door | Review_Door152 |
| 48 | 152 Yanghwa-ro across the boulevard | Review_Avenue152 |
| 49 | Topline Tower across the road | Review_Topline148 |
| 50 | Adidas Hongdae Brand Center | Review_Sport148 |
| 51 | Glass corner and side street | Review_Corner148 |
| 52 | Approach from the west | Review_Drive148 |
| 53 | Headphones by Exit 9 | Review_Headphones |
| 54 | Winter coat and scarf at the market | Review_WinterCoat |
| 55 | Station guide reader | Review_Satchel |
| 56 | Starting vehicle on Yanghwa-ro | Review_Coachwork |
| 57 | 271 approaching on Yanghwa-ro | Review_Inbound271 |
| 58 | 271 beside Exit 9 | Review_Side271 |
| 59 | Station platform 14-016 | Review_Platform271 |
| 60 | 271 tail and passenger side | Review_Outbound271 |

Both paths read the same positions, targets and focal lengths in Reference/scene.json. Tools/cameras.py defines them. The still cameras show the initial traffic layout and parked player car. These review actors are excluded from play. Real-time vehicle poses also respond to the ground under the wheels.

## Game controls

| Key | Action |
| --- | --- |
| W / S | Accelerate or reverse, walk forward or back |
| A / D | Steer or turn |
| Space | Brake or take a photograph in the viewfinder |
| E | Leave a stopped car or get back in within 3.6 m |
| Shift | Run on foot |
| V | Switch between first person and the shoulder camera while on foot with the viewfinder closed |
| Mouse | Turn and look on foot. Hold the left mouse button to orbit in the car |
| H | Hide or restore the gameplay overlay |
| Tab | Open or close the local map. Click to set a destination |
| Backspace | Clear the custom waypoint |
| M | Start the courier trip from Hongik-ro |
| Y | Follow the side street behind CGV. Press Y again to skip to the junction on foot |
| U | Play the eight-second hotel sequence. Press U again to skip to the sidewalk |
| G | Start on foot on the Exit 9 approach. Press again for Fashion Street, then the LG Palace sidewalk |
| T | Toggle street tree markers while the map is open |
| I | Stand on the sidewalk facing the open entrance at 151 Yanghwa-ro |
| K | Start on foot by the shoe shop at 153 Yanghwa-ro. Press again for the station connection |
| J | Cycle through the two screens opposite the station, NINE, the paired stores and the Grand Stage door. Each stop restarts the display cycle |
| B | Start in first person facing the LG Palace shop. The car stays at its starting position |
| N | Start Night frames at the café corner with the viewfinder open. The car stays on Yanghwa-ro |
| F | Start Night frames or toggle the camera at a viewpoint on foot |
| Q | Leave photography or clear the pin |
| P / L / R | Pause, restore checkpoint, restart the station approach |

The default drive starts at the second checkpoint so you can see the focal block immediately. Follow Yanghwa-ro, brake near Exit 8, and walk the last few meters. The full courier trip starts with M. F changes the objective to a three-stop photo walk. Use the street map to find the marked viewpoints. Press F at a marked viewpoint to face the subject. Adjust with the mouse and press Space. The viewfinder holds its framing while the game writes a clean PNG in Saved/HongdaePhotos. A failed write leaves the current objective in place. Saved/SeoulCheckpoint.dat tracks mission progress. The current port has no album interface, procedural music or character customization. The original browser game is separate.

When you complete the delivery, stop on the tactile guide strip just in front of the station. Face the entrance with the camera near level. In third person the lens eases back to frame the station name. Moving away or turning restores the usual view. The game does not take a photo or change the mission in response to this camera movement.

The default walking camera follows a courier in a red jacket with a navy delivery pack. It shortens its reach when a wall blocks the view. Opening the viewfinder hides the courier. The character uses two mesh sections with geometry sampled from locally generated walk and run cycles. Distance traveled controls the foot phase. The pose solver corrects vertical foot contact on level ground and allows a short airborne phase while running. It does not place the feet independently on uneven stairs. The scripted gameplay check requires the courier to be visible and running when it requests Courier.png. It also checks that the character is hidden in the final photo view.

## What is measured

The origin is the OpenStreetMap node for Exit 9 at about 37.55604° N, 126.92292° E. Positive X follows Yanghwa-ro to the northeast. Positive Y points southeast. The mesh builder uses meters and the importer converts to centimeters. The detailed ground is 705 × 670 m. The movement bounds inset that rectangle. The 2.8 km source district remains in Reference/hongdae.json and contributes skyline context. The native game currently focuses on the station and courier area.

The LG Palace footprint uses OSM way 298530907 with 18 levels and a mapped height of 72 m. Thirty-six buildings have explicit height values from OSM, including the 57 m E-Land building and the 65 m Mirae Plaza. Most other heights use tagged levels or an estimate. The Mirae billboard uses a nominal 13.8 × 16.2 m curved panel with an original music poster. The transportation geometry uses the recorded street alignment and approximate lane offsets. The terrain is smoothed from regional elevation samples. Exit 9 has a cut stairwell, granite steps, green tiles, a metal canopy and tactile paving. At Exit 8, the OSM entrance is 141.86 m along the boulevard and 3.72 m to the right of the origin. The exterior has three raised treads, stainless steel rails, tactile paving, patterned soffits, a parked bicycle and a cut stairwell. The station reference photo guided the visible proportions. Dimensions, the 38 descending steps, the wrap graphics and the lighting are estimates. The delivery target is on the sidewalk about three meters in front of the entrance. Approach from the corner past the parked bicycle. Both stairwells are scenic and closed to player movement. Subway travel and interiors are unavailable.

The 698 routing segments are clipped at the district boundary. Driving excludes pedestrian-only paths and follows recorded one-way directions. Routes follow mapped centerlines. Local turns, legal restrictions, grade separation and private access are incomplete. The map is for gameplay only. Road markings, lighting, facades, businesses, window layouts and vegetation are reconstructions. Eighteen cars and two buses circulate on Yanghwa-ro. They brake for the player, vehicles ahead and signals. The player controls their own brakes. The two route 271 buses align their front doors with the mapped stops along the boulevard. The island widths and offsets are estimated. Six-second stops are for gameplay. There is no boarding, live timetable, turning traffic or crash physics. The stretch toward Sinchon-ro beyond the eastern boundary is scenery. The first photo location looks toward the two cafés on opposite sides of the lane. The busking stage and mural are original designs.

## Behind Hongdae CGV

Press **Y** to follow the side street in three two-second shots. The first looks between 151 and 153 Yanghwa-ro, the second follows the mall sidewalk and the third turns toward the Thai restaurant at 25 World Cup buk-ro 2-gil. You finish on foot at the junction. Turn around to look toward Yanghwa-ro. Movement or Y skips the film. Press R to reset. The map highlights the lane in orange.

OpenStreetMap ways 612473482, 299404407 and 691178571 meet at this junction. The corner of building 690857948 determines the diagonal façade. The restaurant point is node 11902795923. See CREDITS.md for the exterior photographs and other map sources. The sidewalk bevel, wires, shop fittings, painted markings, people and lighting are estimates. The restaurant has a visible dining room behind closed glass. There is no restaurant interaction. The cinema and bank side signs are illustrative. Four new walkers circulate beside the mall. Their timing and clothing are fictional.

Drag the comparison divider after selecting **Lane** or **Corner** in Views. Cameras 41–44 compare the old and current lane using the same focal lengths. **Lane 6s** follows the C++ camera path. The green dots on the map show the four simulated walkers. This lane film shows the 0.16 geometry.

After the initial import, close the editor and run `bash VerifyPlay.command --lane` or `bash VerifyPlay.command --lane --app "/path/to/Seoul.app"`. The capture path saves Lane_0000.png through Lane_0143.png at 1280 × 720 and checks consecutive frames. FFmpeg adds Hongdae-Lane-Unreal.mp4 when installed. Choose **Compare Unreal frames** under the Lane film and load the numbered PNGs to check alignment. In particular, inspect the hanging signs at the two cuts, the reflections and the window lighting. The native capture still needs an engine run.

Reproduce the offline study from the project folder with the following commands.

```sh
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/lane.cpp -o ../lane
../lane > ../lane16.txt
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/boards.cpp -o ../boards
../boards ../panels.txt
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/foot.cpp -o ../foot
../foot ../walk.txt
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P Tools/preview.py -- 1024 7 motion 0 144 1 lanefilm
ffmpeg -framerate 24 -i ../lanefilm/%04d.png -frames:v 144 -an -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart ../Hongdae-Lane-Cycles.mp4
```

Tests/lane.py checks all 144 camera positions and the endpoint, the height above the road, the junction, printed faces and painted curb alignment. The importer separates four source batches into 27 meshes for the restaurant, side shops, street fittings, poles and cable spans. This lets Unreal process the individual surfaces separately. Rendering speed varies with the viewport resolution and Mac model.

## Walking past Exit 9

The freestanding sign carries a bilingual guide on both faces. Tools/kiosk.py uses roads, building footprints, bus stops, open spaces and all nine exit positions from the included OpenStreetMap extract. The original layout uses a common metre scale in both directions when viewed on the 1.01 × 1.549 m panel. Short connecting lines are schematic. The local street map in the review page is rotated to match the game axes. North is at the top of the printed guide. The art and the sign dimensions are estimates.

### Pedestrian movement beside the station

In **Hongdae-Review.html**, select **Exit 9 · 4s**. At the end of the first shot, check the walker with cream headphones looking toward the station fascia and the visitor lowering his head over a folded map. In the second shot, watch the reader scan the guide. Use the frame controls for a closer look. The short lines on the plan show approximate head direction from the simulation. The dots and glances are fictional.

StreetAttention.h uses rest heights to blend upper-body motion and rotate the head about a moving neck pivot. The two mesh sections share the transform. At the guide, the importer tags the reader and accessories. Gameplay replaces these two static meshes with a single animated component. Use the new map import for this version. Ordinary stills retain the initial neutral pose. The animations do not change facial expressions or determine pedestrian navigation.

Tests/foot.cpp writes walk.txt, walk.txt.poses and walk.txt.bus together. The last file stores the wheel angle in radians and door angle in degrees for each of two buses. Each sampled frame contains 80 walker transforms followed by the guide reader. Tests/attention.cpp checks planted feet, head attachment, normal rotation and motion limits. Tests/attention.py checks the positions computed by the motion preview against those sampled in C++. The game adjusts route elevations to the imported pavement and updates distant poses less often.

### Check this sequence in Unreal

After the first successful import, run `bash VerifyPlay.command --exit9`. For a packaged Development build, use `bash VerifyPlay.command --exit9 --app "/path/to/Seoul.app"`. The game records 96 images at 24 simulated frames per second. Frames 0–47 follow the walkers alongside the canopy. Frames 48–95 move past the guide. The car stays parked on Yanghwa-ro. Camera movement, pedestrian poses, display timing and traffic advance between captures. Wind, lighting, exposure and temporal effects may vary.

The command checks the images for missing frames, resolution changes, low contrast and identical consecutive frames. It saves Exit9_0000.png through Exit9_0095.png in a new Saved/SeoulPlayReview subfolder. If FFmpeg is available it also creates Hongdae-Exit9-Unreal.mp4 there.

Open the accompanying Hongdae-Review.html in a browser and select **Exit 9 · 4s**. Choose **Compare Unreal frames** and select any of those numbered PNG files. The viewer sorts the selection and seeks to the center of the matching video frame. Drag the divider to compare. Look at the shoulder straps, the steps behind the glass and the sign lettering. The local images stay in the browser. The preview uses Cycles lighting and the shared geometry. Native screenshots still require a local engine run.

### Reproduce the Exit 9 preview

Run these commands from the project folder. The C++ tests export camera and movement samples. The two starts also match cameras 33 and 32 in Compare.html.

```sh
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/hotels.cpp -o ../tour
../tour sidewalk > ../peopletrack.txt
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/boards.cpp -o ../boards
../boards ../panels.txt
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/foot.cpp -o ../foot
../foot ../walk.txt
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P Tools/preview.py -- 1152 12 motion 0 96 1 commuters
ffmpeg -framerate 24 -i ../peoplefilm/%04d.png -frames:v 96 -an -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart ../Hongdae-Exit9-Cycles.mp4
```

## West of Exit 9

Press **U** in free play to restart at the hotel block. Each shot lasts two seconds. The camera crosses Hongik-ro, turns toward L7, cuts across the road to the Mercure and ends under the retail canopy. The camera moves independently of the player during the sequence. At the end you can walk or run east toward Exit 9. Press U again to skip, or use a movement key to take control. The car stays in the normal starting position. This resets the active drive.

The Mercure tower uses the 74 m height of OSM way 842095637. Its podium extends onto the additional area of way 842095635. The two footprints are nested. L7 uses the 80 m height of way 612473483. H-Cube uses the 61 m height of way 298530915. The stepped glass volumes, hotel window depths, folded screens, night lighting and directory are interpretations of exterior photographs. The businesses, coffee advertisement, opening patterns and room interiors are illustrative. Hotel doors are scenic. The camera at the junction is a cinematic view. Five vehicles start farther west than in 0.11. The pose and timing of traffic will vary during live play.

Reference/heights.json contains height tags from the same Seoul map snapshot. To reproduce this table only, install osmium and run `python3 Reference/hotel_extract.py /path/to/Seoul.osm.pbf`. The script checks the source digest. Tests/hotels.py compares roof triangles with all 36 heights, checks for duplicate low-rise roofs, matches the camera poses to the native path and tests the final eye height and moving vehicle clearance.

### Record just the hotels in Unreal

Run `bash VerifyPlay.command --hotels` after import. To use a Development build, run `bash VerifyPlay.command --hotels --app "/path/to/Seoul.app"`. These start an independent process. In this mode, a new Saved/SeoulPlayReview subfolder receives 192 numbered PNGs. The command checks for missing, undersized, blank, dimensionally inconsistent or repeated consecutive images. If FFmpeg is available it also encodes Hongdae-Hotels-Unreal.mp4. Reserve additional space for the screenshots.

StreetRecording waits for each file before stepping street simulation by five 1/120 second intervals. The time of the camera and moving street objects is separate from rendering time. Wind, exposure and temporal effects can differ from uninterrupted play. Unreal playback, imports, screenshots and shader behavior still need verification on an installed engine.

### Reproduce the Cycles clip

From the project folder use the commands below. The offline camera file has 193 rows including the endpoint for testing. The movie uses the first 192 at 24 fps. The distributed hotel film is from version 0.12. The Exit 9 film uses version 0.20. The Lights film shows version 0.15. The six-second Lane film uses version 0.16. The route 271 film and all 60 static views use version 0.21. The remaining films show earlier versions.

```sh
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/hotels.cpp -o ../tour
../tour > ../hoteltrack.txt
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/boards.cpp -o ../boards
../boards ../panels.txt
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/foot.cpp -o ../foot
../foot ../walk.txt
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P Tools/preview.py -- 1024 9 motion 0 192 1 hotelfilm
ffmpeg -framerate 24 -i ../hotelfilm/%04d.png -frames:v 192 -an -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart ../Hongdae-Hotels-Cycles.mp4
```

## Trees on the walk from Exit 9

The Mapo sheet of the 2026 Seoul street tree inventory gives streets, species and positions. Of 534 records in the selected area, 417 are in the scene. The generator left 243 at their converted positions and moved 174 by up to 1.65 m to fit the modeled sidewalks. It excluded 110 for clearance and seven for species without corresponding models. The 16 market trees and two ginkgos flanking Exit 9 are separate estimates. The inventory does not establish the accuracy of the game geometry. Crown size, pruning, bark, planting wells and fallen leaves are artistic choices.

The city records account for 199 ginkgos, 157 plane trees, 38 zelkovas, 14 fringe trees and nine cherries. Fringe trees and cherries share a broadleaf model. Use Reference/scene.json to match a planting slot to an object and its original row in Reference/trees.json. Rebuilding uses the bundled extract. To reproduce the extract from the original workbook, install openpyxl and run `python3 Reference/tree_extract.py /path/to/trees2026.xlsx`. The extractor checks the workbook digest.

The Unreal leaf materials use two position-dependent waves with movement weighted toward the tips. The Cycles clip animates nearby foliage with the same calculation. It cuts at three seconds from a 4.64 m camera move on Yanghwa-ro to a 4.39 m move in the plaza. Use G to visit the starts in the game. The in-game camera has its own field of view. To render the moving preview from the project folder, use Blender 5.3 and FFmpeg.

```sh
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/boards.cpp -o ../boards
../boards ../panels.txt
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/foot.cpp -o ../foot
../foot ../walk.txt
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P Tools/preview.py -- 1024 9 motion 0 144 1 canopyfilm
ffmpeg -framerate 24 -i ../treefilm/%04d.png -frames:v 144 -an -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart ../Hongdae-Canopy-Cycles.mp4
```

## Stand Oil at 151 Yanghwa-ro

Press **I** on foot or in the car to face the shop. Walk forward up two shallow steps through the opening. Look left at the pink table, then follow the front windows to the right for a view down through the glass railing. Walk back out or press **R** to return to the driving start. The lower floor is scenery. A movement boundary backs up the railing at the edge of the opening.

The March 2026 opening photographs in CREDITS.md guided the white storefront, glass, curved product table, shelves and double-height display court. The shell follows OpenStreetMap way 691173601. The floor depth, ceiling heights, entrance, fixtures, railing and lower floor are estimates. The pink campaign wrap and the upper electronic sign are separate. The artwork and product models are original illustrations. The older café appears in earlier films and comparison images.

Frame 23 shows the building across the street. Use frames 37 to 40 for the entrance, table, court and full façade. In the gameplay review check FlagshipSalon.png and FlagshipCourt.png for blown highlights, missing glass and visibility through the floor opening. The portable tests replay the round trip against the source geometry at six update rates. The in-engine walk still needs testing.

## 148 Yanghwa-ro

Open **Hongdae-Review.html** in a local desktop browser and choose **148**. Compare the four angles to the previous version by dragging the divider. The orange line on the map marks the LED face and the green line marks the entrance. The three running posters and two pavement views use the 78° walking lens. The short films in the header show older builds.

From the driving start, press **J** five times to see Topline Tower across the boulevard, six times for the recessed entrance or seven times for the curved corner. The next press returns to the two screens opposite Exit 9. The store is exterior scenery. Its ground floor, two upper sales floors and suspended garments are visible through the glass. The parking gate is fixed.

The 32.45 m roof follows the published building register and the footprint comes from the map. See CREDITS.md for the floor-count discrepancy. The proportions of individual windows and the bend radius are estimates. Tools/topline.py builds the two layers of the façade. Tools/track_art.py creates the static perforation mask and three running posters. The poster sequence is fictional.

### Checking the screens

After importing a fresh copy, run `bash VerifyPlay.command`. Look for **Panel 148 passed** and **Panel 152 passed**. A centre patch in each 16∶9 first-person image must change from warm to cool to magenta. The check compares colour differences across frames. If it fails with code 8, use the gallery to check for a crop, overexposure or a stalled material change. Moving traffic alone cannot validate the billboard sequence.

Choose **Match UE gameplay** below a walking preview. Use the new run folder in Saved/SeoulPlayReview, or the folder printed by the packaged build. For 148 the five filenames are TrackFirst.png, TrackNext.png, TrackLast.png, TrackShop.png and TrackCorner.png. Inspect the reflections on the silver fascia and the red screen. In play the two existing fill lights follow the two panels. The editor review uses the first poster and its colour.

## 152 and 152-6 Yanghwa-ro

Start a fresh import for 0.21. The portable tests and Cycles images use the source geometry. Unreal still has to compile, bake and run on a machine with 5.7 installed.

Press **J** once from the normal driving start for the H1 and Vega screens. Press twice for the NINE screen above ABC-Mart, three times for the shop pair and four times for the glass entrance. Each stop returns control on foot. Press R to return to the car. These shops are exterior scenery with modeled merchandise behind the windows.

The tower has the mapped 30 m roof and eight storeys. Its eastern face carries a 10.97 × 14.8 m display. The white shop next door follows its three-storey footprint and uses an estimated 13.35 m roof. A photograph dated February 2026 guided the two shopfronts. The model omits portable stalls in that image and moves two estimated market trees farther along the walking street. The city tree records are separate. The side windows, interior layouts and small tenant signs are reconstructed. The three original display designs play on a fictional nine-second loop. H1 leads the timing reference, NINE changes at 2.25, 5.25 and 8.25 seconds, and Vega changes at 1.5, 4.5 and 7.5 seconds.

In the standalone Hongdae-Review.html gallery, **152** returns to the two stores. Use the comparison slider to inspect earlier geometry. Choose **NINE**, **Stores**, **Entrance** or **Boulevard** for the four reference angles. The five walking previews below the image use the gameplay field of view and first-person headings. The ground height is approximate and these previews use static traffic. In the game, VerifyPlay.command saves NineFirst.png, NineNext.png and NineLast.png with different screen designs, followed by NineShops.png and NineDoor.png. Select Afterglow, Daybreak, Nightfall, Shops or Door in the walking preview and click **Match UE gameplay** to compare the corresponding capture. Look for clipping, exposure shifts, missing reflections and signs facing away from the road.

To render the ten additional Cycles stills for 152 and 148, run the following from the unzipped project directory.

```sh
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/boards.cpp -o ../boards
../boards ../panels.txt ../jstops.txt ../lightcues.txt
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P Tools/preview.py -- 1408 15 jstops
```

The images appear in ../JStops. Tests/screens.py checks panel size, image resolution, facing, visibility through the fixed geometry, stop locations, viewing angles and the display schedule. For the previous model comparison, use the accompanying HTML file. It includes the old static views.

## 153 Yanghwa-ro and the station connection

Press **K** during free play. The first stop faces the shoe shop windows, the second the escalator landing. Both put you on foot with a 78° horizontal field of view. You can walk between these positions on the same pavement. The car stays near the starting point. Use **R** to return to the driving start. The shop and the descent are scenery. The escalators are stationary and subway travel is unavailable.

The 57 m roof and main footprint follow OpenStreetMap way 691166536. The H1 screen retains its published 11.8 × 19 m face. The cladding pattern, vertical ribs, red glass podium, two retail signs and suspended canopy are reconstructed from street photographs. The glass and shelves are separate geometry. Products and campaign art are illustrative. The adjacent office block uses simplified office bays, fins and window blinds.

The station connection appears in photographs from a different period than the storefront. Its location within the mall, escalator depth and shop layout are estimates. The mall-side entrance is distinct in the model from the raw OpenStreetMap exit node. The imported pavement includes a cut inside the building and the game stops movement at the landing. This scene is unsuitable for real-world directions.

Review frame 34 shows the full facade. Frames 35 and 36 use the K positions with photographic lenses. In the gameplay captures, ShoeWindow.png and MallLink.png use the wider walking lens. Check whether the shelving is visible through the glass, the signs face the pavement, the wall is clear of merchandise and the stairs descend below the landing. The tests verify the portable movement guard and the street geometry. Native rendering, reflections, collision traces and frame pacing await an engine run.

## The view across Yanghwa-ro

The street photograph linked in CREDITS.md shows the large roof sign at 151 on the left and a lower screen mounted on the louvers of 153 to the right, with a narrow street between. The game keeps the building footprints from OpenStreetMap. The roof height of 151, screen mounting heights, glass panels, door positions, center posts and tower details are estimates. The upper windows and bank are scenery. You can walk through the ground floor of Stand Oil. The published face dimensions and the two address references are in the credits. Use review frame 22 for the station sign and 24 to see both panels without the canopy in front.

Tools/opposite.py defines the panels in metres. Tools/media_art.py typesets three original campaigns per screen in shared atlases. The static reference views use the first designs. In play the H1 and Vega panels alternate independently every three seconds with a 1.5 second offset. The designs and schedule are fictional. The game checks the material assignments and requests two first-person screenshots in VerifyPlay.command. Inspect the visible change in both panels and wet-road reflections. The script can flag duplicate images even though it cannot decide whether an advertisement is legible.

To render the six-second study from the project directory with Blender 5.3 on macOS, use the following commands. This camera moves slightly for the clip. The J shortcut starts at a fixed position with the normal first-person field of view.

```sh
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/boards.cpp -o ../boards
../boards ../panels.txt
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/foot.cpp -o ../foot
../foot ../walk.txt
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P Tools/preview.py -- 1024 8 motion 0 144 1 neon
ffmpeg -framerate 24 -i ../neonfilm/%04d.png -frames:v 144 -an -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart ../Hongdae-Lights-Cycles.mp4
```

## Inside LG Palace

Press **B** for a direct visit or walk east past Exit 9 on the south side of Yanghwa-ro. Walk up the five steps under the canopy, through the open doors and turn left before reaching the skincare aisle. Press **V** to see the courier or **R** to return to the parked car. The shop is part of the main street scene. Entering does not trigger a level change. The interior is for exploration. There are no purchases, animated shoppers inside or opening and closing doors.

Olive Young identifies this branch on the first floor at 156 Yanghwa-ro. The front of OSM way 298530907 retains the original footprint and estimated upper-storey detailing. The entrance, stone piers, canopy, windows and address panel are reconstructed from photographs. The exact shop boundaries, number and height of steps, arrangement of merchandise, lighting and other tenants are estimates. Posters and products are original designs.

The 2.56 m opening leads to a raised shop floor. Walking sweeps resolve the ground under each substep. The first-person camera smooths the change in height. The portable test checks six frame rates, measures each step on the exported geometry, checks clearance along the approach and aisle, then verifies the return route. The Unreal test also checks the actual eye and floor heights and requests PalaceShop.png from inside the aisle.

The nine-second shop clip was rendered at 24 fps using player coordinates from the C++ controller, sampled heights on the actual meshes and the first-person camera filter. It shows the first part of the automated walk. This clip predates the latest trees and displays. To render the shop clip again, work inside the project directory. The commands use the dependencies listed under validation.

```sh
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/foot.cpp -o ../foot
../foot ../walk.txt
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/store.cpp -o ../store9
../store9 ../visit9.txt ../shop9.txt
python3 Tests/palace.py ../visit9.txt ../shop9.txt ../shopfloor9.txt
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/eye.cpp -o ../eye9
../eye9 ../shop9.txt ../shopfloor9.txt ../shoptrack.txt
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P Tools/preview.py -- 1024 8 motion 0 216 1 beauty
ffmpeg -framerate 24 -i ../shopfilm/%04d.png -frames:v 216 -an -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart ../Hongdae-Shop-Cycles.mp4
```

## Yanghwa-ro crossings

The three painted crossings follow OpenStreetMap ways 613348223, 612477716 and 612473486. Tools/boulevard.py clips the markings against the graded pavement. Arrow positions, stop-line setbacks, lane widths, lettering, signal assemblies and bus lane signs are visual estimates. The 21 plate strings are fictional.

Two junctions use a 30-second game cycle with 16 seconds green, three amber and eleven red. They start 11 seconds apart. The driver model continues through amber if stopping would require hard braking. In Unreal, the vehicle lights follow the car bodies and the buses and player have projected headlamps. Traffic loops at the ends of the road. The lights and traffic are simulated locally. They have no connection to the actual traffic system.

The nine-second driving preview uses the portable controllers. The first four seconds follow the car toward Exit 9. The next five seconds replay the approach to the Exit 8 crossing from a fixed camera, beginning 1.5 seconds into the same simulation. The camera cut goes back in time to show the signal change. Wheel height and camera clearance are approximations without engine traces. The earlier market, courier and delivery previews retain the street and traffic from their original versions. Rendering them again will use the latest scene.

To repeat the driving render from inside Seoul, use the following commands.

```sh
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/foot.cpp -o ../foot
../foot ../walk.txt
../foot ../drivefleet.txt ../car8.txt
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P Tools/preview.py -- 1024 9 motion 0 216 1 drive
ffmpeg -framerate 24 -i ../drivefilm/%04d.png -frames:v 216 -an -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart ../Hongdae-Drive-Cycles.mp4
```

## Red Road

The route follows Eoulmadang-ro past LG Palace to the square. The centerline uses OSM way 781717388 and the pedestrian area uses way 1275790934. Nineteen mapped buildings have individually assigned shop fronts. The café buildings use ways 358991856 and 358995050. Tools/shopping.py associates selected businesses with nearby buildings using the points in Reference/frontage.json. The signs on the two café corners also draw on the street photographs linked in CREDITS.md. Sign designs, lettering, light strings, table positions and trees are artistic estimates. The narrow footprint of way 612473487 is interpreted as five stalls. The model combines references from different dates.

The scripted play check samples a roughly 96 m walk from Exit 9 to the café corner. Tests/corridor.py compares five portable replays with the source geometry. It checks clearance around furniture, structures and trees. Unreal collision and the runtime camera still require VerifyPlay.command.

## Materials and lighting

The five kiosks contain a clothing stall, photo service, bakery, record shop and bunsik counter. Their products, ticket prices and staff are illustrative. The counters use original signs and geometry, including food trays, a camera, a turntable and merchandise racks. The small interiors still use flat backgrounds. The sellers remain in fixed poses.

Tools/weather.py creates a 19.2 m repeating moisture field in linear color space. On roads and paving, red modulates roughness, green reduces normal detail in deeper patches of water and blue darkens the base color. These effects represent a wet evening. The scene does not simulate rain falling or puddles filling. Unreal and Blender read the same masks. The material graph setup uses [Unreal’s MaterialEditingLibrary](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/MaterialEditingLibrary?application_version=5.7). The saved-level inspection checks material assignments and texture references.

Tools/outfits.py generates garment masks on the original UV layouts and assigns up to four additional tints per model. The moving pedestrians use the same ordered choices in the game, editor stills and motion renderer. Masks are approximate, especially at cuffs and seams. People reuse body shapes and faces.

Tools/wear.py fits caps, headphones, daypacks and face coverings to 103 people. Of these, 58 are fixed poses, one reads the station guide and 44 walk. The clothing designs and distribution are artistic choices. Moving accessories use a second mesh section and nine sets of vertex poses in Content/StreetData/gear.bin. Both sections share the walk phase, stop blend and head turns. The strap fit is approximate. The characters still have fixed expressions and limited close-up detail.

Tests/wear.py compares all 25 baked accessory meshes with the pose stream, checks upper head movement, verifies the two sign faces and checks every numbered exit against the final print. It also checks the two moving camera paths against the pedestrian positions. The editor test reads back the added actors and textures after saving.

## Sidewalk motion

Eighty pedestrians use eleven paths along Yanghwa-ro, the side street behind CGV, Red Road and the pedestrian square. These are authored routes on mapped pavement. The number of people, speeds and timing are illustrative. Five textured models each have 32 frames per stride plus a standing pose. Tools/gait.py solves the hips, knees and ankles, adds counter-rotation and arm swing, and packs the vertices and normals in Content/StreetData/walk.bin. The gameplay code in FootTraffic.h links the feet to distance traveled, slows people for the player and prevents one walker overtaking another on a path. SeoulWalkers.cpp applies those poses to procedural meshes and samples pavement heights at startup. Distant poses update less frequently. Most people at bus shelters, in conversation or away from the active routes are static. Models repeat, clothing can stretch, and the engine cost of updating the crowd is unmeasured.

The earlier eight-second market preview has two four-second shots in Blender, first past the stalls and then along Fashion Street. The earlier six-second camera paths are still available. The crowd and twenty vehicles follow a replay from the portable C++ controllers at 24 frames per second. The player stays in the parked sedan. It uses the source ground heights and full pose data on each frame, without Unreal collision traces or distance-based animation scheduling. The Blender study file contains the sixty still cameras. Render the moving shots separately.

To repeat the motion review in a fresh folder, run these commands inside Seoul. Outputs go one level above it. The last command requires FFmpeg.

```sh
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/foot.cpp -o ../foot
../foot ../walk.txt
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P Tools/preview.py -- 1024 10 motion 0 144 1
ffmpeg -framerate 24 -i ../motion/%04d.png -frames:v 144 -an -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart ../Exit-9-Motion-Cycles.mp4
```

For the Fashion Street shot, use these two commands after creating walk.txt above.

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P Tools/preview.py -- 1024 9 motion 0 144 1 redfilm
ffmpeg -framerate 24 -i ../redfilm/%04d.png -frames:v 144 -an -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart ../Red-Road-Motion-Cycles.mp4
```

For the two-shot preview, run these commands after creating walk.txt.

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P Tools/preview.py -- 1024 9 motion 0 192 1 marketfilm
ffmpeg -framerate 24 -i ../marketfilm/%04d.png -frames:v 192 -an -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart ../Hongdae-Walk-Cycles.mp4
```

For the eight-second courier shot, first create walk.txt as above. The preview uses the same C++ stride and follow camera as the game on an open path with an approximate ground height. The crowd follows a recorded pass. Camera collision against Unreal geometry is only active in the game.

```sh
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/runner.cpp -o ../runner
../runner ../player.txt
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P Tools/preview.py -- 1024 9 motion 0 192 1 follow
ffmpeg -framerate 24 -i ../follow/%04d.png -frames:v 192 -an -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart ../Hongdae-Courier-Cycles.mp4
```

For the four-second delivery replay, create walk.txt as above. The test records the last 96 frames at 24 Hz. The player, camera and delivery stages use the same portable C++ functions as the game. This offline pass reuses the pedestrian and vehicle motion from walk.txt. The pavement height is estimated from the grade grid with a small offset on tactile tiles. Unreal uses collision traces and its own traffic state.

```sh
clang++ -std=c++20 -O2 -ISource/Seoul/Public Tests/delivery.cpp -o ../deliver
../deliver ../arrival.txt ../finish.txt
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P Tools/preview.py -- 1024 10 motion 0 96 1 follow finish
ffmpeg -framerate 24 -i ../arrival/%04d.png -frames:v 96 -an -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart ../Hongdae-Delivery-Cycles.mp4
```

## Validation and rebuilding

The CPU tests exercise the header-only motion model, crowd and bus controllers, scripted gameplay inputs and routing code called by the game pawn. Tests/delivery.cpp runs from the station approach through stages 1 to 4, ending in free roam. Tests/entrance.py checks the pavement cut, step heights, camera path and station sign framing. The data tests check mesh integrity, material references, location anchors, building clearance and terrain dimensions. They also check camera and bus clearances, pavement coverage across the walking paths, foot contact during mid-stance, sign UV bounds and the screenshot callback using simulated editor events. They do not test Unreal physics or the renderer. On a machine with clang++, Python 3.13 and the dependencies in Tools/requirements.txt run `bash Tests/run.sh`. Set PYTHON to select a virtual environment. Tests/editor.py requires an actual editor and a successful import.

Reference/Hongdae.bin contains the shared geometry. Reference/scene.json records the offline geometry batches, materials, poses, cameras and lighting. Reference/Engine.json maps the same bytes to 377 static meshes for Unreal. It separates the LG Palace shop into 36 meshes so that walls, shelving units, ceiling and floor have independent lighting surfaces. Tests/layout.py checks every range for coverage, overlap and material identity. The importer replaces ten LG Palace fill lights with downward-facing rectangular emitters aligned to the ceiling. At Stand Oil three rectangular lights distribute the combined nominal flux of fifteen fills across the three ceiling panels. Cycles uses point lights and emissive strips. The light intensities still need calibration inside the editor.

The two manifests describe the same triangles. The manifest holds each material name, byte offset and triangle count. Each triangle has three little-endian float32 tuples of x, y, z, u and v. The Unreal bake creates static meshes in /Game/Seoul/Meshes, materials in /Game/Seoul/Materials and the level in /Game/Seoul/Hongdae.

To regenerate on macOS, use a fresh copy with Python, Apple SD Gothic Neo and Tools/requirements.txt. Run `python3 Tools/city.py` and then `python3 Tools/runner.py` from the project directory. The second command builds the courier clips, pack material and texture. To regenerate the grade grid as well, install esbuild 0.28.2 and run `node Tools/heights.cjs` before city.py. To repeat an offline render with Blender 5.3, run the following from the project directory. Image files go in the parent directory. Append plain to disable GPU rendering and optical glow.

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python-exit-code 1 -P Tools/preview.py -- 1920 60 nine matching road chase across eland mirae shelter heart booths walkway site1 stall vendor eight eightSide lanes island emporium aisle portico side bank duo ginkgo zelkova grove ambassador lotte hongik arcade directory commute
```

See [CREDITS.md](CREDITS.md) for source links, data licensing and third-party artwork.
