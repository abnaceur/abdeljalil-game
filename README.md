# Tideline 1.5 · Abu Dhabi Islands

Start on the grid at Yas Marina. Finish a race, leave the circuit and explore Abu Dhabi’s islands on foot or by car.

<p align="center">
  <img src="Docs/portfolio/tideline.webp" width="552" alt="A violet sports car, two cones and a chequered flag on a pocket-sized race circuit.">
</p>

[Watch the 2:06 trailer](Docs/portfolio/tideline.mp4) · [English captions](Docs/portfolio/tideline.vtt) · [First drive](Docs/Play.md) · [Build from source](SOURCE.md) · [Credits](#credits)

## Choose your first drive

- **Race** a tournament and carry championship progress from one event to the next.
- **Explore** the waterfront, find a landmark on the [regional map](Docs/Map/Regional.png) and switch from driving to walking.
- **Follow Nora** through a series of [missions](#missions) in the same world.

## Start from a fresh clone

The Unreal Engine and Linux OpenGL editions share game data. The checkout contains the source and project assets. Before building, reassemble the sound bank from its two tracked parts.

```sh
python3 Tools/join_sound.py
```

Then follow the [Unreal Engine](#unreal-engine-56) or [Linux companion](#linux-companion) instructions. See [project structure](#project-structure) for the gameplay code, character sources, maps and authoring tools.

## Project notes

Both editions read earlier saves. Keep a separate save if you plan to play an older version after starting a championship.

**[Al Maryah Boulevard](Docs/Boulevard.md)** has a rebuilt 200 m stretch beside the Galleria in both editions. Choose **Free roam** on a new profile or **Pin Point → City → Al Maryah Blvd** on a returning one.

**Play from this folder** with `./Play-Marina.sh` for OpenGL or `./Play-Marina.sh --unreal` for the packaged Unreal build. This launcher copies the selected edition’s 1.4 Islands profile on first use, or the usual profile if you never used the Islands launcher. It keeps new progress in a separate `tideline-marina-1.5` directory under `XDG_STATE_HOME` or `~/.local/state`.

For the regular save locations use `./Play.sh` or `./Releases/Unreal/Linux/Play-Unreal.sh`. After installing the new release, use `tideline-unreal` or `tideline`.

![Eight drivers on the starting grid at Yas Marina Circuit](Docs/Media/Marina-Grid.jpg)

[Regional map](Docs/Map/Regional.png) · [Controls and first drive](Docs/Play.md) · [Route planner](Docs/Media/gps.jpg) · [Art, data and audio credits](Docs/Credits.txt)

## Missions

Open **Missions** on the title screen or in the **Esc** menu. On **Marina Circuit Tournament**, select **Choose Formula**, compare the cars and select **Join tournament**. The Barq 07 has the highest top speed, the Sahil 22 has the most grip and the Najm 41 accelerates fastest.

| Choose a single-seater | Race at Yas Marina | Check the championship |
| --- | --- | --- |
| ![Sahil 22 selected](Docs/Media/Marina-Formula.jpg) | ![Overtaking approaching Turn 1](Docs/Media/Marina-Pass.jpg) | ![Championship points and official times](Docs/Media/Marina-Results.jpg) |

Hold **W** as the five red lights go out. Steer with **A/D**, brake with **S** and hold **Shift** for boost. Braking recovers boost. **F** toggles steering and braking assistance. **V** changes cameras and **M** opens the circuit map.

Race seven drivers over three rounds on the 5.281 km circuit. The opening sprint and reverse grid are one lap each. The two-lap final starts in points order. Each round awards 15, 12, 10, 8, 6, 4, 2 and 1 points. The latest finish breaks ties. **Missions → Resume round** restores your car and the points from completed rounds. Nora rejoins you in free roam if you enabled **Show companion**.

## Explore the islands

Open **Pin Point** from the title or **Esc** menu. Switch lists with **A/D** or click a tab. Each of the three new lists contains 12 places.

| Saadiyat | Yas + Airport | Parks |
| --- | --- | --- |
| ![The Louvre entrance](Docs/Media/Islands-Louvre.jpg) | ![The marina stairs](Docs/Media/Islands-Bridge.jpg) | ![The globe in One Ocean](Docs/Media/Islands-Ocean.jpg) |
| Visit the Louvre, Mamsha promenade and NYU Abu Dhabi. | Follow the Marina footbridge, visit Yas Mall or start a drive at Airport parking. | Follow the indoor paths in One Ocean or Fountain avenue. Try Matamir overlook for a view from above. |

[Regional map](Docs/Map/Regional.png) · [How the map was built and tested](Docs/Islands.md) · [Map sources](Raw/Expansion/References.md)

The airport area covers access roads and parking. Park interiors are walkable settings for exploration. The selectable stops place you on the intended floor. Zoom in to see stairs and paths on the map.

## Play

Both the title screen and the **Esc** pause menu offer these options.

- **Pin Point** teleports you on foot. Click a clear spot on the map or choose any of the 56 landmarks and 34 GPS stops and press **Enter**. Use the mouse wheel to zoom, or press **F** to move a free pin with **WASD**. Teleporting ends an active trial or delivery.
- **Show companion** brings Nora along. She walks and runs with you, boards when you enter a car, and follows you again after you get out. Toggle her on or off at any time, including during a drive. Your choice is saved.

| [Choose a destination](Docs/Media/Unreal-pin-point.jpg) | [Walk with Nora](Docs/Media/Unreal-nora-walk.jpg) | [Ride together](Docs/Media/Unreal-passenger.jpg) |
| --- | --- | --- |
| ![Pin Point at 42 Abu Dhabi](Docs/Media/Unreal-pin-point.jpg) | ![Nora following Abdeljalil at the Water Garden](Docs/Media/Unreal-nora-walk.jpg) | ![Nora in the passenger seat](Docs/Media/Unreal-passenger.jpg) |

On the first launch choose **Free roam** and press **Enter**. The orange car is beside Abdeljalil. Press **F** to get in and use **W A S D** to drive. Stop before pressing **F** again. On foot, hold **Shift** to run and press **Space** to jump.

- **M** opens 56 fast travel points and 34 GPS destinations. Use **A/D** to switch lists, **W/S** to select, and **F** to pin. The coloured road arrows guide you towards your stop.
- **G** opens the garage. Select an undriven car with **Enter**, then press **F** to climb in. Drive the Sahil Royale V8 or Barq V12, or try regenerative braking with the Luma E and Nawa EX.
- **T** launches or lands the Falak Aero and Saqr Air in free roam. **Shift** climbs, **Ctrl** descends and **Space** brakes. The wheels pivot into lift fans. The flight gauge shows height above the surface.
- Fast travel to **Mangrove Place**, **Shams Boutik** or **The Galleria**. Approach on foot to open the automatic glass doors. See [the entrance details](Docs/Entrances.md).
- **Tab** opens 12 timed driving and running courses. **J** opens five courier jobs with pickup, driving, parking and a handoff on foot.
- **N** switches the car radio on and off. **[** and **]** change tracks. [See all five tracks and credits](Docs/Radio.txt).
- **Left click** or **K** punches. Tap again for a combo. **X** kicks and **right click** guards. Walk away to end an encounter.
- **Y** cycles through sunrise, day, midday, sunset and night. Your choice carries over to the next session.
- **Esc** pauses. Settings include time of day, traffic, graphics quality, two volume controls, camera sensitivity and metric or imperial units.
- **F2** freezes the action for photos. **F12** captures a clean image.

### Street life

| [Meet Abdeljalil](Docs/Media/Unreal-Abdeljalil.jpg) | [An encounter on Al Maryah Boulevard](Docs/Media/guard.jpg) |
| --- | --- |
| ![The new playable character in Unreal Engine](Docs/Media/Unreal-Abdeljalil.jpg) | ![Abdeljalil guarding against a counter](Docs/Media/guard.jpg) |

| [Island Radio](Docs/Media/radio.jpg) | [Vehicle contact](Docs/Media/impact.jpg) |
| --- | --- |
| ![Track and artist on the radio](Docs/Media/radio.jpg) | ![Two cars reacting to an angled collision](Docs/Media/impact.jpg) |

The **Waterfront.mp4** preview in the 1.2 release follows Abdeljalil from Al Maryah Boulevard into 42 Abu Dhabi and on to Mina Zayed. The 48-second recording uses the OpenGL game with stereo audio, cuts between activities and a Falak Aero unlocked for the flight.

### Explore the Waterfront

| [42 Abu Dhabi](Docs/Media/Waterfront-Campus.jpg) | [Computer hall](Docs/Media/Waterfront-Lab.jpg) | [Marsa Mina](Docs/Media/Waterfront-Marsa.jpg) |
| --- | --- | --- |
| ![Campus entrance](Docs/Media/Waterfront-Campus.jpg) | ![Workstations](Docs/Media/Waterfront-Lab.jpg) | ![Marsa Mina food kiosks](Docs/Media/Waterfront-Marsa.jpg) |

Press **M**, then **D** from the City tab to open **Mina**. Pick any of the eight stops and press **Enter**. **8** takes you to Mina Fish Market, **9** to Marsa Mina and **0** to the cruise terminal. For a drive to campus, switch to **GPS 27–34** and select **42 Abu Dhabi**.

In the Unreal edition, choose **Waterfront tours** on the title screen for the map’s original first-person controls and six camera routes. Press **Z** for Mangrove Place to 42, **O** for the campus or **B** for the walk to desk 042. Hold **H** for the [controls card](Docs/Waterfront-Controls.png) or **C** for the campus plan. **Esc** returns to the title screen. Free roam keeps the regular Tideline controls.

The map contains 13 pairs of automatic doors. Pedestrians use 35.35 km of paths. In **Time trials**, try *Campus Express*, *Harbour Run*, *Through 42*, *Marsa Dash* and *Water Garden*.

| [The 14-car garage](Docs/Media/garage.jpg) | [Flying the Falak Aero at sunset](Docs/Media/flight.jpg) |
| --- | --- |
| ![Selecting the Falak Aero](Docs/Media/garage.jpg) | ![Four lift fans deployed over Al Maryah Island](Docs/Media/flight.jpg) |

| [Mangrove Place](Docs/Media/mangrove-place.jpg) | [Shams Boutik](Docs/Media/shams-boutik.jpg) | [The Galleria](Docs/Media/galleria.jpg) |
| --- | --- | --- |
| [![Open doors at reception](Docs/Media/reception.jpg)](Docs/Media/reception.jpg) | [![Approaching the retail displays](Docs/Media/boutik.jpg)](Docs/Media/boutik.jpg) | [![Suspended lights over the information counter](Docs/Media/galleria-inside.jpg)](Docs/Media/galleria-inside.jpg) |

### Unreal Engine 5.6

The Unreal project is **Tideline.uproject**. The Linux build uses Vulkan. From a packaged Linux folder, launch **Play-Unreal.sh**. Run **python3 Install.py** there to add the application menu entry **Tideline — Abu Dhabi Islands (Unreal Engine)** and the command **tideline-unreal** for your account. The packaged game runs independently of the editor.

Use the supplied launcher for the game or the project. It keeps Vulkan in FIFO presentation mode while the saved display settings load. On hybrid Linux laptops it prefers NVIDIA and respects an existing `VK_DRIVER_FILES` or `VK_ICD_FILENAMES` setting. You can also request `TD_GPU=nvidia`. During testing, the Intel UHD (Comet Lake) Vulkan driver lost the device. The OpenGL companion worked on that GPU.

The following commands run from this project directory.

| Command | Result |
| --- | --- |
| `./Unreal.sh find` | Locate the editor |
| `./Unreal.sh check` | Validate the source models and game data without launching Unreal |
| `./Unreal.sh verify` | Compile the editor module, import missing content, load the actual game map and run the vehicle, animation, HUD and sound check |
| `./Unreal.sh play` | Start the Unreal game through the editor executable |
| `./Unreal.sh editor` | Open the level for editing |
| `./Unreal.sh tour` | Capture 97 scenes in Unreal under Saved/TidelineTour |
| `./Unreal.sh benchmark -- -TideQuality=0` | Measure 150 frames on the same daytime drive and write frame times to Saved/TidelineBenchmark |
| `./Unreal.sh film` | Record the 94-second gameplay sequence and encode it with FFmpeg under Saved/TidelineFilm |
| `./Unreal.sh package --shipping` | Build and cook the Linux release under Releases/Unreal |
| `python3 Tools/install_native.py` | Install a cooked Linux release for the current user |

For a fresh editor installation on Linux, download Epic's **5.6.1** installed build from the [official Linux page](https://www.unrealengine.com/linux) with your Epic account. Leave the completed ZIP in **~/Downloads** and use `./Unreal.sh install`. The installer extracts to **~/.local/opt/UE_5.6.1**, keeps the downloaded archive and omits optional debug files. It then runs the build and verification. For an existing editor, set **UE_ROOT** to the directory containing **Engine** or pass **--engine**. The optional **Unreal.bat** wrapper provides the same project commands on a Windows UE development machine. Windows is untested.

The expanded map is **Content/AlMaryah/L_AlMaryah.umap**. Keep **Content/AlMaryah**, **Content/IslandPlay** and **Content/Islands** together. They include the original visitors, doors and six camera sequences. If an authored asset is missing, restore it from the project ZIP. The geometry import alone cannot recreate the visitor controls and camera cuts. The included FBX files, GLB, collision hulls, placement manifest, door paths and road data are in **Raw/Islands**.

The character and vehicle import uses Unreal's Python editor plugin and the classic FBX importer. The game runs in C++ with no Python dependency. **Saved/TidelineImport** contains import receipts. Keep a copy of edited content before reimporting. After changing the chart texture, run **Tools/RefreshChart.py** in the Unreal editor to refresh the packaged atlas.

The tour, benchmark and film commands also accept `--packaged /path/to/Tideline.sh` for a cooked game. The three commands use a temporary in-memory player profile. `--captures` selects the directory for the results. Extra runtime arguments follow `--`. Use `-TideQuality=0`, `1` or `2` for Performance, Balanced or High. For a shorter film, `-TideFirst=420 -TideLast=570` records five seconds behind the wheel. Full films retain the original PNGs and PCM audio, so allow several GB of free space. `python3 Tools/film.py Saved/TidelineFilm` re-encodes an existing capture.

### Linux companion

The separate SDL2 and OpenGL 4.5 build shares the simulation, map, rig, HUD, sound and activities with the Unreal edition. It uses its own renderer and save directory. The **Islands.mp4** preview in the 1.4 release shows 45 seconds of OpenGL gameplay with optional captions. The Louvre and One Ocean stills above come from the packaged Unreal edition. The bridge still comes from the preview. **Streets.mp4** shows 1.1. The earlier gameplay films show 1.0.

Run `./Play.sh` to play or `./Install.sh` to install the **Tideline — Abu Dhabi Islands (OpenGL)** menu entry and **tideline** shell command. For a smaller window use `./Play.sh --size 1280x720 --quality 0`. On this hybrid laptop the launchers can avoid an NVIDIA GPU that is busy rendering another project. **TD_GPU=integrated** or **TD_GPU=nvidia** requests a particular GPU.

## Project structure

| Folder | Purpose |
| --- | --- |
| Source/Tideline/Private | Unreal pawn, input, skeletal animation, instanced vehicles, audio, lighting, camera and HUD |
| Source/Tideline/Core | Shared game simulation, collision, vehicle dynamics, walking, driving, activities, pathfinding, interface and stereo mixer |
| Raw/AbdeljalilRealistic | Playable character, three detail levels, material maps, animation sources, cockpit pose and combat clips |
| Raw/Nora | Companion mesh at three detail levels, five animations, passenger seat, textures and checksums |
| Raw/Abdeljalil | Previous model retained for editing |
| Raw/Radio | Original CC0 recordings used to build the offline radio |
| Raw/Islands | Environment meshes, LODs, textures, collision, geographic layout, routes and drive planner |
| Raw/Expansion | Frozen GP04 layout and geometry, island finishes, survey tables, geodata and regional GPS links |
| Raw/Boulevard | Upper Al Maryah street meshes, material textures, reflection maps and import manifest |
| Content/Boulevard | Native street sections, materials, signs and surface maps loaded by the driving game |
| Content/Islands | Native meshes, materials and textures for the new districts |
| Raw/Vehicles | Original car body, door, tyre and distance meshes and paint atlases |
| Raw/Formula and Content/Formula | Three Formula bodies, distance meshes, slicks, paint and native assets |
| Raw/Collection | Six additional vehicle bodies with working doors, three wheel designs, lift arms, three foyers, sliding glass panels and a shared material atlas |
| Raw/Interface | Chart and type textures |
| Content/AlMaryah and Content/IslandPlay | Waterfront level, scenery, materials, visitor controls, entrance actors and tours |
| Content/DriveData | Packed collision, pedestrian paths, faces, clothing, GPS network, sound bank and text metrics staged by Unreal |
| Linux | Companion renderer, input and compiled data |
| Tools and Tests | Import and build scripts, regression tests, gameplay recording and release packaging |

The simulation works in metres. The Unreal adapter converts to centimetres. Parked scenery cars are replaced with interactive cars. Both editions use the same moving traffic and start positions. Fast travel, time trials and jobs are separate activities. Enter or leave cars freely in free roam. The race vehicle stays with its event. Progress records, discoveries, car collection and preferences save automatically.

## Development and verification

On Ubuntu 24.04 x86-64, `Tools/dependencies.sh` extracts optional development packages into **~/.local/opt/tideline-tools**. It uses an existing system compiler and Make. Build the companion with `make -j3`. Its executable uses the system SDL2, OpenGL and zlib runtimes. Blender and the Python authoring packages are only used to regenerate art.

| Command | Checks |
| --- | --- |
| `make .work/boulevard-test && .work/boulevard-test` | Check the 200 m boundary, pedestrian paths, lane clearance, boarding and camera changes |
| `make -j3 test stress` | Walk, run, jump, all cars, all jobs and races, 1,122 ordered GPS pairs, 36 regional round trips, both marina bridges, pedestrian clearance, sparring, vehicle collisions, all five lighting presets, geometry, menus, radio playback, save recovery and random play |
| `make pins` | Test 50,000 free map clicks for safe landings with Nora and verify that invalid clicks leave the player in place |
| `make gamepad` | Exercise tournament entry, race controls, Pin Point, Nora, movement, combat, radio, lighting, driving, flight and hot unplug with an SDL virtual controller |
| `.work/jobs busy` | Complete all five deliveries in traffic |
| `./Play.sh --verify` | Exercise real rendering and the mixer with a clean in-memory profile |
| `python3 Tests/Desktop.py --activities` | Check the installed OpenGL game on a private Xvfb display, including Missions, Pin Point, Nora, saved preferences, flight, jobs, trials and save recovery |
| `python3 Tests/Desktop.py --championship --launcher ./Play.sh` | Run those checks on the local build, drive four laps, verify each points award and resume round two after a restart |
| `python3 Tests/Desktop.py --unreal --activities` | Run the window and input test on the installed Unreal game with a temporary home directory and Mesa software Vulkan |
| `python3 Tests/Archive.py` | Verify the companion archive checksum, extract to a new directory, install and launch it. Add `--unreal` to check the Unreal release |
| `python3 Tests/Project.py --build` | Extract the project ZIP to a fresh directory, verify the offline assets, rebuild and run the Unreal game check |
| `python3 Tests/Installer.py` | Check editor installation with small synthetic ZIPs |
| `python3 Tests/Recovery.py` | Check recovery after an incomplete import, a changed map or an edited asset |
| `python3 Tests/InstallGame.py` | Check installation, updating with saved progress and path conflicts |
| `python3 Tests/MarinaLauncher.py` | Check that the Marina launcher can copy earlier profiles and save new progress separately |
| `make tournament` | Check the GP04 surface, menus, all three cars, opponents, scoring, saved rounds and free roam |
| `make sanitize` | Run the tournament and 20,000 frames of mixed input under AddressSanitizer and UndefinedBehaviorSanitizer |
| `python3 Tools/circuit.py --check` | Rebuild the racing line in memory and compare it with all 2,860 sections used by the game |
| `python3 Tests/Captures.py Saved/TidelineTour --sheet .work/review.jpg` | Check all 97 Unreal scenes and assemble a review sheet. Pass the folder from `./Play.sh --verify --screenshots .work/gl-tour` to check the 88 OpenGL scenes |
| `blender -b --factory-startup --disable-autoexec -t 2 --python-exit-code 1 -P Tests/FBX.py` | Inspect the native FBX geometry, materials, morphs, bones, hulls and LODs. Compare the boulevard triangles, normals and five UV sets with the desktop build |
| `Tools/preview.sh` | Capture a fixed-step Linux gameplay run with stereo sound and encode it with FFmpeg |
| `Tools/preview.sh marina` | Record a 45-second tournament preview with race audio, chapters and optional control captions |
| `Tools/preview.sh islands` | Record a 45-second trip with Nora through Saadiyat, the marina, the parks and airport parking with optional control captions |
| `Tools/preview.sh nora` | Record a continuous trip with Nora, including both menus, walking, boarding, driving and getting out, with optional keyboard captions |
| `Tools/preview.sh streets` | Record a staged encounter, drive, impact, EV run and flight with the live mixer |
| `python3 Tests/PreviewAudio.py` | Compare both channels of the Streets recording against the three songs in the game sound bank. Uses NumPy, SciPy and FFmpeg. An optional argument selects a saved copy of the film. |
| `Tools/preview.sh collection` | Render the six cars and three entrances with the game mixer and the radio off |
| `make splash` | Render the Unreal launch bitmap from the game's map and type atlas on an OpenGL display |
| `python3 Tools/guide.py` | Rebuild the seven-page PDF with the shipped map atlas and Unreal screenshots. Optional Cairo and Pango dependencies are listed in the script |

The optional `Tools/regenerate.sh` authoring workflow uses Blender 5.3, FFmpeg, NumPy, SciPy, Pillow, OpenCV, the installed Noto Sans Display, Noto Serif and Noto Sans Arabic fonts, and the corresponding source art under **TIDELINE_ART**. The Blender character scenes, MakeHuman inputs in real_build/assets, and studio GLB stay in the original 3D modelling workspace. Regeneration overwrites generated game inputs. It is unnecessary for building or playing the included game.

## Credits

Map data © OpenStreetMap contributors. [Copyright and attribution](https://www.openstreetmap.org/copyright). The adapted geographic database is supplied under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/) in **Docs/Map**, **Raw/Islands** and **Raw/Expansion**. This is a stylised game world. See [Waterfront sources](Docs/Waterfront-Credits.md), [credits](Docs/Credits.txt) and the bundled software and typeface notices.
