# Seoul After Dark

An Unreal Engine 5.7 driving and walking game across all 25 districts of Seoul. The city streams 762 map tiles. Buildings, streets, transit and weather draw on geographic records and historical data. Traffic, pedestrians, surface wear, lighting and sound are simulated.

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

Press **M** for the city map. Choose a district and press **I** for a landmark walk or **Shift + I** for neighborhood starts.

## Project guide

- [Unreal project](Seoul/Seoul.uproject) and [C++ gameplay source](Seoul/Source/Seoul)
- [Lighting, audio, weather and verification](Seoul/Lighting.md)
- [Neighborhood data and coverage](Seoul/Neighborhoods.md)
- [Build notes and controls](Seoul/README.md)
- [Source credits and asset licenses](Seoul/CREDITS.md)

With Python 3, NumPy and Pillow installed, run `python3 Seoul/Tests/light.py` to check the lighting fields and tile seams without launching Unreal. The repository includes the prepared assets. The engine, packaged executables and galleries are distributed separately from the source project.
