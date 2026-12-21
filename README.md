# Seoul After Dark

[Visitor drives](Seoul/Visitor%20drives.md) connect Gwanghwamun and 25 district starts with 11 destinations. Use **F8** to pick a trip, **R** to reverse it and **Enter** to drive. The [junction review](Seoul/Reference/Pilot/Junctions/README.md) includes the latest route and bridge checks. The prepared game data works offline.

[Drive from Gwanghwamun to Yonsei](Seoul/Connections.md) via the restored Sajik and Geumhwa tunnels. The Mac build accepts `./Field.command yonsei`, `./Field.command return` and `./Field.command sajik-gate` from the Seoul project folder.

To resume near the Hyeonjeo flyover exit, run `./Field.command flyover` from the Seoul folder. Drive with **WASD** or **arrow keys** and brake with **Space**. While stopped on a regular GPS drive, **Shift+R** looks for a clear spot 3–24 m behind you on the route and keeps the destination. **R** alone resets the drive. The Mac field launcher renders at 83% internal resolution with reduced shadow, reflection, illumination and postprocessing settings. Use `SEOUL_FULL_DETAIL=1 ./Field.command flyover` for the original graphics settings.

[Sidewalks and crossings](Seoul/Footways.md) covers the 사직로 and 효자로 junction, divider checks in all 25 districts, the [location results](Seoul/Reference/Footways/DividerChecks.csv) and pedestrian movement tests. Run `bash Seoul/VerifyFootways.command --data-only` for an offline check.

[Streets and transit](Seoul/Field.md) adds a junction browser, recorded road speeds, timetable-based metro journeys, mapped bus traces and optional observations from Seoul. Open the transport browser with **Shift + M** and press **J** to pick a road, **B** to find a street bus or **H** to plan a winter Hangang Bus trip.

[Morning buses and the stop atlas](Seoul/Commute.md) cover all 25 districts. Open Commute.command to start at 홍대입구역. From the map use Shift + U for a busy stop in the selected district.

An Unreal Engine 5.7 driving and walking game across all 25 districts of Seoul. The city streams 762 map tiles. Buildings, streets, transit and weather draw on geographic records and historical data. Traffic, pedestrians, surface wear, lighting and sound are simulated.

## Street deliveries

[Seoul Rider](Seoul/Rider.md) adds a scooter shift with 25 café stops, a Hongdae live-house delivery and a Red Road walking start. In the packaged game, open the map with M and use Z for the selected district or Shift+Z for Hongdae.

## Get the project

Install Git LFS before cloning. It stores the large Hongdae reference file.

```sh
git lfs install
git clone https://github.com/imbibekk/seoul-delivery.git
cd seoul-delivery
git lfs pull
```

## Build and play on Mac

Install Unreal Engine 5.7 and Xcode. From the repository root, open the city in the editor with `bash Seoul/Prepare.command`. To package a development build, run the following command.

```sh
bash Seoul/BuildMac.command
```

Both scripts accept the engine installation directory as their first argument. The default is `/Users/Shared/Epic Games/UE_5.7`. The packaging script prints the path to the resulting app under `Seoul-Builds/`. Open the app to drive. For the optional launchers, copy the packaged app to `Seoul.app` beside the `Seoul/` directory and run `bash Seoul/Light.command rain` to start in Gwanghwamun.

For a double-click launch, copy the two [Mac launchers](Seoul/MacLaunchers) into the same folder as the packaged `Seoul.app`. Choose **Gwanghwamun to Yonsei** for the full trip or **Hyeonjeo to Yonsei** to start on the flyover.

Press **M** for the city map. Choose a district and press **I** for a landmark walk or **Shift + I** for neighborhood starts.

## Skyline edition

The [river route and rendering guide](Seoul/Skyline.md) covers the drive from Yongsan to Yeouido, the 63 visitor floors, two event replays, and the capture tools. After packaging, place the Seoul.app bundle beside the Seoul project folder to use the launch scripts.

## Project guide

- [Unreal project](Seoul/Seoul.uproject) and [C++ gameplay source](Seoul/Source/Seoul)
- [Lighting, audio, weather and verification](Seoul/Lighting.md)
- [Neighborhood data and coverage](Seoul/Neighborhoods.md)
- [Build notes and controls](Seoul/README.md)
- [Source credits and asset licenses](Seoul/CREDITS.md)

With Python 3, NumPy and Pillow installed, run `python3 Seoul/Tests/light.py` to check the lighting fields and tile seams without launching Unreal. The repository includes the prepared assets. The engine, packaged executables and galleries are distributed separately from the source project.
