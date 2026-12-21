# Abdeljalil for Unreal Engine 5

This is the Tideline working copy. For the assembled game use the [project setup instructions](../../README.md). The sections below describe separate character imports. The original authoring scene and viewer stay in the supplied character folder.

A stylized character with a custom 56-bone skeleton, 14 facial targets, 10 in-place animations and 3 mesh detail levels. The reference pose measures **196.63 cm** from the soles to the hair.


**Start with a new skeleton.** The bone names follow Unreal conventions, but the proportions, hierarchy and bind transforms are specific to Abdeljalil. Use the included clips directly. For animations from Manny, Quinn or another character, see [Retargeting](#retargeting).


## Import with the editor helper

1. Extract the entire package. Keep `Unreal/Character.json`, `Mesh`, `Animation` and `Textures` in their supplied locations.
2. In Unreal Editor, enable **Python Editor Script Plugin** and **Editor Scripting Utilities**. Enable **IK Rig** if you want the helper to build the retarget chains. Restart the editor if prompted. See [Epic’s editor scripting guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/scripting-the-unreal-editor-using-python).
3. Run **Execute Python Script** and choose [Unreal/Import_Abdeljalil.py](Unreal/Import_Abdeljalil.py). The helper targets the [UE 5.6 FBX import API](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/FbxImportUI?application_version=5.6). Watch the Output Log for `[Abdeljalil]`.
4. Look in **Content → Abdeljalil**. Each run requests a fresh folder, adding a number if the name is taken. The script leaves your levels, input bindings and project settings alone.
5. If the helper creates **BP_Abdeljalil**, drag it into a test level. Verify the mesh sits at the bottom of its capsule and plays Idle. This is a starter Character for placement. Connect your own movement and Animation Blueprint for gameplay.

The script requests a skeletal mesh with a new skeleton and physics asset, two additional LODs, one material, three textures and ten sequences. It also attempts to create foot-contact sync markers, a starter Character Blueprint and an optional IK Rig. Review any warnings before using the generated assets. If a stage fails, complete that stage manually below. Editors using [Interchange](https://dev.epicgames.com/documentation/en-us/unreal-engine/importing-assets-using-interchange-in-unreal-engine) can expose different options from the FBX factory.

## Manual import

### Mesh and skeleton

1. Import [Mesh/SK_Abdeljalil.fbx](Mesh/SK_Abdeljalil.fbx) as a **Skeletal Mesh**. Leave Skeleton empty. Enable **Import Morph Targets** and **Create Physics Asset**. Disable automatic material, texture and animation import for this file.
2. Use **Import Normals and Tangents**, uniform scale **1**, zero import rotation, **Convert Scene** and **Convert Scene Unit** on, and **Force Front XAxis** off. Leave **Use T0 As Ref Pose** off. The data already faces +X and uses centimeters, with +Z up. Check the A-pose, `root` at floor level and approximately 197 cm standing height.
3. Open the skeletal mesh and import the two reduced FBXs into its LOD slots in order. They share the skeleton, single material slot and facial targets. Use the mesh editor to review switching at your actual camera distance.

| Detail | File in Mesh | Triangles | Source vertices |
| --- | --- | ---: | ---: |
| LOD 0 | SK_Abdeljalil.fbx | 84,996 | 42,756 |
| LOD 1 | SK_Abdeljalil_LOD1.fbx | 42,100 | 21,292 |
| LOD 2 | SK_Abdeljalil_LOD2.fbx | 16,376 | 8,338 |

FBX files are binary version 7400. Epic documents an FBX 2020.2 pipeline, so check importer warnings with your engine build. See [skeletal mesh import](https://dev.epicgames.com/documentation/en-us/unreal-engine/fbx-skeletal-mesh-pipeline-in-unreal-engine) and the [FBX option reference](https://dev.epicgames.com/documentation/en-us/unreal-engine/fbx-import-options-reference-in-unreal-engine).

### Material

Import the three 4096 × 4096 PNGs from [Textures](Textures/). Create an opaque, Default Lit material named `M_Abdeljalil` and assign it to the only mesh slot. Use UV0 for all three samples. Enable skeletal mesh and morph target usage.

| Texture suffix | Color space | Compression | Connect |
| --- | --- | --- | --- |
| `_BC` | sRGB on | Default | RGB → Base Color |
| `_ORM` | sRGB off | Masks | R → Ambient Occlusion, G → Roughness, B → Metallic |
| `_N` | sRGB off | Normalmap | RGB → Normal. Leave Flip Green Channel off |

The supplied Unreal normal map is DirectX tangent space. Blender uses a separate, packed OpenGL normal. The FBX includes a neutral material slot, so a gray preview before assigning the material is expected.

### Motion

Import all ten FBXs in [Animation](Animation/) as **animation only** against the new Abdeljalil skeleton. Select exported time, 30 fps and the same conversion settings used for the mesh. Keep root motion off. The movement component supplies horizontal movement and jump height. See [Epic’s FBX animation workflow](https://dev.epicgames.com/documentation/en-us/unreal-engine/fbx-animation-pipeline-in-unreal-engine).

| Clip after A_Abdeljalil_ | Time | Playback | Movement at rate 1 |
| --- | ---: | --- | --- |
| Idle | 4.00 s | Loop | Stationary |
| Walk_F | 1.00 s | Loop | Forward 85 cm/s |
| Run_F | 0.67 s | Loop | Forward 195 cm/s |
| Walk_B | 1.00 s | Loop | Backward 68 cm/s |
| Strafe_L / Strafe_R | 1.00 s each | Loop | Left / right 42 cm/s |
| Jump_Start | 0.43 s | Once | Anticipation and takeoff |
| Jump_Loop | 0.80 s | Loop | Airborne |
| Jump_Land | 0.53 s | Once | Ground contact and recovery |
| Wave | 2.80 s | Once | Full-body gesture |

For a simple Animation Blueprint, blend Idle, Walk_F and Run_F against local forward speed at 0, 85 and 195 cm/s. Add directional movement using the signed speeds above. Scale play rate with game speed to keep strides aligned. Use Jump_Start on takeoff, Jump_Loop while falling, and Jump_Land on touchdown. Play Wave from a stationary state or layer it above the spine for a moving gesture.

The script attempts to add `LeftFoot` and `RightFoot` sync markers to the five movement cycles. [Character.json](Unreal/Character.json) records each zero-based contact frame. Divide by 30 for seconds. When reversing strafe direction, blend as the feet approach each other near frame 15 and use foot IK with a pelvis offset for the ground. The motion video demonstrates controller translation, direction blending, a ballistic jump and foot-height correction. Its camera, controller motion, facial performance and transition logic are preview-only.

### Facial animation

Use the Morph Target Preview panel to test each target from 0 to 1. The neutral face has a smile. Try `mouthClose` at 1 for a relaxed mouth. Use the imported names with **Set Morph Target** in your Blueprint. If an importer adds a prefix, use the names shown in the mesh editor. See [Epic’s morph target pipeline](https://dev.epicgames.com/documentation/en-us/unreal-engine/fbx-morph-target-pipeline-in-unreal-engine).

- **Brows** use `browUpLeft`, `browUpRight`, `browDownLeft` and `browDownRight`.
- **Eyes** use `eyeBlinkLeft`, `eyeBlinkRight`, `eyeLookLeft`, `eyeLookRight`, `eyeLookUp` and `eyeLookDown`.
- **Mouth** uses `jawOpen`, `mouthClose`, `mouthFunnel` and `mouthSmile`.

Left and right refer to the character. Choose one direction per gaze axis and avoid driving jaw open and mouth closed together.

### Retargeting

Use `IK_Abdeljalil` if the helper created it, or create an IK Rig for the mesh. Set **pelvis** as the retarget root. The 20 start and end bone pairs in [Character.json](Unreal/Character.json) cover root, spine, neck, head, clavicles, arms, legs and fingers. Create an IK Retargeter from your source rig to this target, map equivalent chains and match the A-poses. Check the hands, knees and feet on a test sequence before batch retargeting. See [Epic’s IK Rig workflow](https://dev.epicgames.com/documentation/en-us/unreal-engine/ik-rig-animation-retargeting-in-unreal-engine).

## Final in-engine checks

- Scrub Idle, Walk_F, Run_F and Wave. Check scale, facing, hands and feet. Look for a stationary root with no jump in scale.
- Verify all three LODs, the 14 facial targets, surface shading and the single material assignment.
- Review physics bodies and constraints on the stylized head, shoulders and limbs. The starter capsule uses radius 40 cm, half-height 99 cm and mesh offset Z = −99 cm. Tune collision, movement speed and LOD thresholds for your project.
- Compile the Character Blueprint, connect your gameplay AnimBP and controller, then test in Play In Editor.
