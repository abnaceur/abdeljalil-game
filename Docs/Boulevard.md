# Al Maryah Boulevard

The upgraded block runs for 200 metres along the upper road beside the Galleria. Both the OpenGL and Unreal editions use the same street geometry and collision layout.

## Visit the block

1. Choose **Free roam** on a new profile. With an existing save, choose **Pin Point → City → Al Maryah Blvd** from the title or pause menu. Teleporting ends an active assignment.
2. Walk up to the bilingual directory on the shop side of the street. Follow the planters toward the bicycle rack and look through the shop windows as you pass.
3. Press **Y** to change the time. At sunset the bridge lights and brass trim stand out. At night, look for reflections on the Rimal GT. Press **F** beside the car to drive under the bridge.

The 19 window displays and parked bicycle are scenery. The existing entrances and activities still work as before. The closer camera is for solo exploration on foot. High graphics quality adds a subtle blur behind the player in close views. Day and night reflection maps capture the surrounding buildings and lights, so passing vehicles do not appear in those reflections.

## Rebuild from the source project

The playable builds already include the required assets. For a new export, use the project Python environment with NumPy, Pillow and libraqm, the Noto fonts used by `Tools/boulevard_signs.py`, Blender and an OpenGL 4.5 display. From the project root, run

```sh
.work/venv/bin/python Tools/boulevard.py
blender -b --factory-startup --disable-autoexec -t 4 --python-exit-code 1 -P Tools/export_boulevard.py
make -j4 boulevard-probe
make -j4
make .work/boulevard-test && .work/boulevard-test
```

The exporter splits the deck, arcade, garden and smaller details across five 40 m sections. The meshes, textures and manifest are in `Raw/Boulevard`. The desktop runtime reads the three `Boulevard*.td` files in `Linux/Data`. The reflection capture runs after the geometry is ready and omits transient traffic and people. See [Credits](Credits.txt) for the texture artists and licences.

For a fresh Unreal import, run `./Unreal.sh setup` and then `./Unreal.sh package --shipping`. The importer preserves completed imports. When intentionally replacing an earlier street export, close the editor and back up both `Content/Boulevard` and `Saved/TidelineImport/Boulevard.done` outside the project before running setup with those two entries moved aside. Keep the original city map in place.
