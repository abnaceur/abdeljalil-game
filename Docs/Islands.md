# Abu Dhabi Islands in Tideline 1.5

[Regional map](Map/Regional.png) · [Player controls](Play.md) · [Reference notes](../Raw/Expansion/References.md)

The expanded world uses the 18 December 2026 **GP04** placement report from the Abu Dhabi Islands workshop. This was the latest saved layout with a matching import ledger when the game was built. It covers 94 authored sections. The Tideline level keeps the existing Waterfront, its 13 sets of doors, six visitor camera sequences and 12 time trials. The two renderers share the same collision model, car positions, road graph and travel menu.

| Location | How to try it |
| --- | --- |
| Saadiyat | Turn on **Show companion**, choose **Pin Point**, switch lists with **A/D** and select **Louvre Abu Dhabi**. Follow the steps towards the dome. |
| Yas Marina | Select **Marina footbridge** and hold **Shift + W** to run up the stairs. Follow the span to the other side with Nora. |
| Parks | Select **One Ocean**. Zoom in on the map to follow the interior paths. Try **Matamir overlook** to start on an elevated floor. |
| Airport | Select **Airport parking**, walk to a car and press **F**. Open **M**, select a stop and press **F** to set a driving route. |
| Circuit | Open **Missions → Marina Circuit Tournament**. Pick a Formula car and join the grid. To walk the same course, choose **Pin Point → Yas + Airport → Yas Marina Circuit**. |

## The tournament route

The Marina Circuit Tournament uses the same GP04 road surface as free roam. The driving line follows 2,860 sections from `Raw/Expansion/Yas_Circuit.csv`. `Tools/circuit.py` reads the two asphalt edges from `Geometry.zip`, checks the road height and measures the offset to the painted finish stripe. Both builds use the resulting `Source/Tideline/Core/MarinaLine.inl`. The lap spans 5,281 metres and has 16 numbered turns.

Use `python3 Tools/circuit.py --check` with NumPy to compare the route against the included source data without changing any files. After editing the circuit, run the same command without `--check` to regenerate the table. Then run `make tournament`. It probes five lines across the road at half-metre intervals, tests each car and checks championship results and profile recovery.

## Scope and coordinate system

The airport area includes the approach roads and parking. The terminal interior is outside the model. The park buildings, exhibits and ride structures are scenery for exploration. The game does not operate the rides. Rooms, routes and landmarks are stylised. The game map is unsuitable for real navigation.

The workshop uses metres, with positive Y towards local north. The simulation negates Y and keeps Z up. The Unreal adapter converts metres to centimetres. Keep that conversion in one place when adding new content. The [reference notes](../Raw/Expansion/References.md) give the geographic projection. The western detail map covers 7.8 km square. The regional atlas covers 36.864 by 20.736 km starting at game coordinates (−4608, −12288) metres. This includes the surrounding water.

The old placement IDs remain stable. Landmarks 0–19 cover the west. GPS stops 20–53 retain their original numbers. The 36 new landmarks occupy 54–65 for Saadiyat, 66–77 for Yas and the airport, and 78–89 for the parks. All 90 can be selected in **Pin Point**. The map's **F** command routes to a reachable road, so an indoor destination can involve a final walk. Choosing a named landmark selects its authored floor. A free pin checks support, height, walls, doors and vehicles. An unsafe click leaves the player in place.

## Changes to the workshop layout

- The GP04 support-pits footbridge overlapped the neighbouring bridge at the stair landings. The game moves its two meshes, route and marker 4.5 m sideways onto the verge and lowers them 20 cm. The correction lives in `Tools/districts.py` and is applied once when reading the original layout.
- The game retires the old backdrop where the new shoreline continues east. Two street props at the Khalifa Bridge connection are removed by position. Both changes are recorded in `Raw/Expansion`.
- The validated layout uses 4,089 surface meshes and a library of 33 shared props. Nine loose imports without corresponding placements are excluded. The game replaces the new static car instances with 22,733 interactive parked cars. Night lighting follows the game's time setting.
- Both polar sky murals use colour textures. `Tools/IslandFinishes.py` restores the Aurora texture's sRGB setting so the Vulkan material compiles.
- The regional planner checks road width and height at the bridge approaches and slip roads. The network connects the west to the airport, with directions for both outbound and return travel.

## Rebuild from the project

The project includes the finished assets. For ordinary builds use `make -j3` for Linux OpenGL or `./Unreal.sh verify` for the Unreal project. The commands below are for rebuilding map data after edits. Run from the project root in a working copy. The generators replace their outputs.

`Raw/Expansion/Geometry.zip` contains the source mesh buffers, per-section placements, 43 textures, GP04 report and import ledger. `Tools/districts.py` checks the source hashes and triangle counts against the ledger and checks the corresponding Unreal package paths. It creates `Raw/Expansion/Districts.json.gz`. The default workflow reads the archive directly. A new workshop revision requires the matching native assets, placement report and import ledger before using `--freeze`.

With Python 3, NumPy, SciPy, Pillow and opencv-python-headless installed, run the following for the shared data and the OpenGL eastern scenery and charts.

```sh
python3 Tools/districts.py
python3 Tools/world.py
python3 Tools/pack.py districts interface
```

The first world build uses the included `DriveLinks.json.gz`. After editing roads, obstacles or car positions, regenerate the graph against the new collision surface, then write it into the game data.

```sh
make -j3 .work/roadcheck
python3 Tools/navigation.py
python3 Tools/world.py
```

To rebuild the western scenery, including placements shared with the new districts, first extract the distance meshes from the included FBX files using Blender. This generates `.work/distance.npz`.

```sh
blender -b --factory-startup --disable-autoexec --python-exit-code 1 -P Tools/distance_meshes.py
python3 Tools/pack.py scenery districts interface
make -j3
```

The saved Unreal level is `Content/AlMaryah/L_AlMaryah.umap`. Keep the matching `Content/IslandPlay` and `Content/Islands` assets with it. Build the editor module before running editor scripts. Keep a copy of any custom level work. `BuildDistricts.py` replaces actors tagged `EasternIslands`, updates the two connections to the older map and saves the level. `RefreshChart.py` reimports both map textures. In the Unreal 5.6.1 editor, run these Python scripts only when the respective data changed.

## Verify the map

```sh
make -j3 .work/districts .work/navigation
.work/districts
.work/navigation
make pins
./Unreal.sh verify
```

The first two executables test floor clearance, named destinations, the two marina crossings, Nora, the airport cars and GPS connectivity. `make pins` exercises 50,000 free map clicks. The full regression suite is `make test`.

Run the additional Unreal physics survey in an editor commandlet. Set `UE_ROOT` to the directory containing `Engine`.

```sh
"$UE_ROOT/Engine/Binaries/Linux/UnrealEditor" "$PWD/Tideline.uproject" \
  -run=pythonscript -script="$PWD/Tools/VerifyDistricts.py" \
  -NullRHI -Unattended -AllowCommandletAudio -AudioMixer -AudioMixerNull \
  -NoSplash -NoP4 -NoLiveCoding -NoSaveConfig -NoShaderCompile -stdout
```

Check `Saved/Logs/IslandRoutes.json` for 584 named paths and stops, 47,650 samples and zero faults. The survey checks geometry at the authored points. The driving and walking tests also simulate player input. After packaging, use the [render and archive checks](../README.md#development-and-verification) to test the actual distributions.
