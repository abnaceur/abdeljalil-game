"""Run inside Unreal Editor with Execute Python Script. Target API version is UE 5.6.

Reads Character.json next to this file. Creates a fresh folder under /Game and never
modifies previous imports, level actors, project settings or engine console variables.
Requires Python Editor Script Plugin and Editor Scripting Utilities. IK Rig is optional.
"""
from pathlib import Path
import hashlib
import json
import math

import unreal as ue

PACKAGE = Path(__file__).resolve().parents[1]
SPEC = json.loads((PACKAGE / "Unreal" / "Character.json").read_text(encoding="utf-8"))
PREFIX = "/Game/Abdeljalil"
LIB = ue.EditorAssetLibrary
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
MEL = ue.MaterialEditingLibrary
WARNINGS = []


def log(message):
    ue.log("[Abdeljalil] " + str(message))


def warn(message):
    WARNINGS.append(str(message))
    ue.log_warning("[Abdeljalil] " + str(message))


def set_props(obj, **values):
    for name, value in values.items():
        obj.set_editor_property(name, value)
    return obj


def source(relative):
    path = (PACKAGE / relative).resolve()
    if PACKAGE not in path.parents or not path.is_file():
        raise RuntimeError("Missing package file " + str(relative))
    return path


def check_package():
    expected = [item["file"] for item in SPEC["lods"]]
    expected += list(SPEC["textures"].values())
    expected += [info["file"] for info in SPEC["clips"].values()]
    if len(expected) != 16 or set(expected) != set(SPEC["sha256"]):
        raise RuntimeError("The character manifest is incomplete.")
    for relative in expected:
        actual = hashlib.sha256(source(relative).read_bytes()).hexdigest()
        if actual != SPEC["sha256"][relative]:
            warn("Source differs from the delivered file. Review changes to " + relative)


def new_folder():
    for counter in range(1, 10000):
        root = PREFIX if counter == 1 else PREFIX + "_%02d" % counter
        if not LIB.does_directory_exist(root):
            if not LIB.make_directory(root):
                raise RuntimeError("Cannot create " + root)
            return root
    raise RuntimeError("No free destination folder.")


def save(asset):
    if not LIB.save_loaded_asset(asset, False):
        raise RuntimeError("Could not save " + asset.get_path_name())


def fbx_options(skeleton=None):
    animation = skeleton is not None
    kind = ue.FBXImportType.FBXIT_ANIMATION if animation else ue.FBXImportType.FBXIT_SKELETAL_MESH
    ui = set_props(
        ue.FbxImportUI(),
        automated_import_should_detect_type=False,
        import_as_skeletal=True,
        import_materials=False,
        import_textures=False,
        import_mesh=not animation,
        import_animations=animation,
        create_physics_asset=not animation,
        override_full_name=True,
        skeleton=skeleton,
        original_import_type=kind, mesh_type_to_import=kind,
    )
    sk = ui.get_editor_property("skeletal_mesh_import_data")
    anim = ui.get_editor_property("anim_sequence_import_data")
    for data in (sk, anim):
        set_props(
            data, convert_scene=True, convert_scene_unit=True, force_front_x_axis=False,
            import_uniform_scale=1.0, import_rotation=ue.Rotator(), import_translation=ue.Vector(),
        )
    set_props(
        sk, import_morph_targets=True, import_mesh_lods=False,
        update_skeleton_reference_pose=False, use_t0_as_ref_pose=False,
        normal_import_method=ue.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS,
    )
    if animation:
        set_props(
            anim, import_bone_tracks=True, use_default_sample_rate=True,
            animation_length=ue.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME,
        )
    return ui


def import_file(relative, folder, expected_class, ui=None):
    path = source(relative)
    task = set_props(
        ue.AssetImportTask(), filename=str(path), automated=True, save=True,
        destination_path=folder, destination_name=path.stem,
        replace_existing=False, replace_existing_settings=False,
    )
    if ui is not None:
        set_props(task, factory=ue.FbxFactory(), options=ui)
    TOOLS.import_asset_tasks([task])
    imported = list(task.get_objects()) if hasattr(task, "get_objects") else []
    result = [obj for obj in imported if isinstance(obj, expected_class)]
    if not result:
        paths = task.get_editor_property("imported_object_paths")
        result = [obj for obj in (LIB.load_asset(p) for p in paths) if isinstance(obj, expected_class)]
    if len(result) != 1 or not result[0].get_path_name().startswith(folder + "/"):
        raise RuntimeError("Expected one %s from %s. Check FBX importer settings in README.md." %
                           (expected_class.__name__, relative))
    log("Imported " + result[0].get_path_name())
    return result[0]


def make_material(root, mesh):
    textures = {}
    settings = ue.TextureCompressionSettings
    for key, compression in (("BC", settings.TC_DEFAULT), ("ORM", settings.TC_MASKS), ("N", settings.TC_NORMALMAP)):
        tex = import_file(SPEC["textures"][key], root + "/Textures", ue.Texture2D)
        set_props(tex, compression_settings=compression, srgb=(key == "BC"))
        if key == "N":
            set_props(tex, flip_green_channel=False)
        save(tex)
        textures[key] = tex
    mat = TOOLS.create_asset(SPEC["material"], root + "/Materials", ue.Material, ue.MaterialFactoryNew())
    if not mat:
        raise RuntimeError("Could not create the material.")
    set_props(mat, used_with_skeletal_mesh=True)
    attempt("Morph material flag", set_props, mat, used_with_morph_targets=True)
    sampler = ue.MaterialSamplerType
    prop = ue.MaterialProperty
    mapping = [
        ("BC", sampler.SAMPLERTYPE_COLOR, -420, [("", prop.MP_BASE_COLOR)]),
        ("ORM", sampler.SAMPLERTYPE_MASKS, -80, [
            ("R", prop.MP_AMBIENT_OCCLUSION), ("G", prop.MP_ROUGHNESS), ("B", prop.MP_METALLIC)]),
        ("N", sampler.SAMPLERTYPE_NORMAL, 275, [("", prop.MP_NORMAL)]),
    ]
    for key, texture_type, y, links in mapping:
        node = MEL.create_material_expression(mat, ue.MaterialExpressionTextureSample, -535, y)
        set_props(node, texture=textures[key], sampler_type=texture_type)
        for channel, socket in links:
            if not MEL.connect_material_property(node, channel, socket):
                raise RuntimeError("Could not connect %s %s in the material." % (key, channel or "RGB"))
    MEL.recompile_material(mat)
    save(mat)
    slots = list(mesh.get_editor_property("materials"))
    if len(slots) != 1:
        raise RuntimeError("Expected one material slot. Check the skeletal mesh and LOD imports.")
    set_props(slots[0], material_interface=mat)
    set_props(mesh, materials=slots)
    save(mesh)
    log("Assigned " + mat.get_path_name())


def import_lods(mesh):
    editor = ue.get_editor_subsystem(ue.SkeletalMeshEditorSubsystem)
    for index, row in enumerate(SPEC["lods"][1:], start=1):
        result = editor.import_lod(mesh, index, str(source(row["file"])))
        if result == -1 or editor.get_lod_count(mesh) <= index:
            raise RuntimeError("Use Import LOD %d in the Skeletal Mesh Editor." % index)
        save(mesh)
    log("Found %d mesh LODs." % editor.get_lod_count(mesh))


def check_morphs(mesh):
    if hasattr(mesh, "get_all_morph_target_names"):
        actual = [str(n) for n in mesh.get_all_morph_target_names()]
    else:
        actual = [m.get_name() for m in mesh.get_editor_property("morph_targets")]
    if len(actual) != len(SPEC["morph_targets"]):
        warn("Expected 14 morphs. Found %d. Check Import Morph Targets and the FBX pipeline." % len(actual))
    if set(actual) != set(SPEC["morph_targets"]):
        warn("Use the imported names for Set Morph Target. Found " + ", ".join(actual))
    else:
        log("Matched all 14 facial targets.")


def foot_markers(sequence, info):
    contacts = info["foot_contacts_zero_based"]
    if not contacts:
        return
    lib = ue.AnimationLibrary
    track = "FootContacts"
    lib.add_animation_notify_track(sequence, track)
    for name, frame in sorted(contacts.items(), key=lambda item: item[1]):
        lib.add_animation_sync_marker(sequence, name, frame / SPEC["fps"], track)
    if len(lib.get_animation_sync_markers(sequence)) < len(contacts):
        warn("Check the FootContacts track on " + sequence.get_name())


def make_ik_rig(root, mesh):
    if not all(hasattr(ue, name) for name in ("IKRigController", "IKRigDefinition", "IKRigDefinitionFactory")):
        warn("Optional IK Rig plugin unavailable. See Character.json for manual retarget chains.")
        return
    asset = TOOLS.create_asset("IK_Abdeljalil", root + "/Rig", ue.IKRigDefinition, ue.IKRigDefinitionFactory())
    if not asset:
        raise RuntimeError("Could not create IK_Abdeljalil.")
    ctrl = ue.IKRigController.get_controller(asset)
    if not ctrl.set_skeletal_mesh(mesh) or not ctrl.set_retarget_root(SPEC["retarget_root"]):
        raise RuntimeError("Assign the mesh and set pelvis as the retarget root in IK_Abdeljalil.")
    for name, (first, last) in SPEC["chains"].items():
        result = ctrl.add_retarget_chain(name, first, last, "None")
        if not result or str(result) == "None":
            warn("Could not add retarget chain " + name)
    save(asset)
    log("Created " + asset.get_path_name())


def make_character(root, mesh, idle):
    """Build a placeable Character with a looping preview. Leave possession and inputs to the project."""
    factory = set_props(ue.BlueprintFactory(), parent_class=ue.Character)
    bp = TOOLS.create_asset("BP_Abdeljalil", root, ue.Blueprint, factory)
    if not bp:
        raise RuntimeError("Could not create the Character Blueprint.")
    ue.BlueprintEditorLibrary.compile_blueprint(bp)
    default = ue.get_default_object(bp.generated_class())
    component = default.get_editor_property("mesh")
    capsule = default.get_editor_property("capsule_component")
    for obj in (bp, default, component, capsule):
        obj.modify()
    half_height = float(math.ceil(SPEC["height_cm"] * 0.5))
    capsule.set_capsule_size(40.0, half_height, False)
    playback = ue.SingleAnimationPlayData(
        anim_to_play=idle, saved_looping=True, saved_playing=True, saved_position=0.0, saved_play_rate=1.0,
    )
    set_props(
        component, skeletal_mesh_asset=mesh, relative_location=ue.Vector(0, 0, -half_height),
        relative_rotation=ue.Rotator(), animation_mode=ue.AnimationMode.ANIMATION_SINGLE_NODE,
        animation_data=playback,
    )
    ue.BlueprintEditorLibrary.compile_blueprint(bp)
    saved_component = ue.get_default_object(bp.generated_class()).get_editor_property("mesh")
    save(bp)
    if saved_component.get_editor_property("skeletal_mesh_asset") != mesh:
        raise RuntimeError("Assign SK_Abdeljalil to the inherited Mesh component in BP_Abdeljalil.")
    if saved_component.get_editor_property("animation_data").get_editor_property("anim_to_play") != idle:
        raise RuntimeError("Assign the looping Idle sequence to the Mesh component in BP_Abdeljalil.")
    log("Created the starter Character " + bp.get_path_name())


def attempt(label, function, *args, **kwargs):
    try:
        return function(*args, **kwargs)
    except Exception as error:
        warn("%s. %s" % (label, error))
        return None


def import_character():
    check_package()
    root = new_folder()
    log("Creating game assets in " + root)
    mesh = import_file(SPEC["lods"][0]["file"], root + "/Mesh", ue.SkeletalMesh, fbx_options())
    skeleton = mesh.get_editor_property("skeleton")
    if not skeleton or not skeleton.get_path_name().startswith(root + "/"):
        raise RuntimeError("Expected a new skeleton under " + root + ". Review the mesh import before continuing.")
    physics = mesh.get_editor_property("physics_asset")
    if not physics:
        warn("Create and review a physics asset if the game needs physical hit bodies or ragdoll.")
    else:
        save(physics)
    save(skeleton)
    attempt("Check the LOD files", import_lods, mesh)
    attempt("Check the facial targets", check_morphs, mesh)
    make_material(root, mesh)
    sequences = {}
    for key, info in SPEC["clips"].items():
        try:
            options = fbx_options(skeleton)
            set_props(options, override_animation_name=Path(info["file"]).stem)
            sequence = import_file(info["file"], root + "/Animation", ue.AnimSequence, options)
            if sequence.get_editor_property("skeleton") != skeleton:
                raise RuntimeError("This clip was assigned a different skeleton. Reimport it on " + skeleton.get_name())
            length = sequence.get_play_length() if hasattr(sequence, "get_play_length") else sequence.get_editor_property("sequence_length")
            if abs(length - info["duration_s"]) > 0.5 / SPEC["fps"]:
                warn("Check the exported time range of " + sequence.get_name())
            set_props(sequence, enable_root_motion=False)
            attempt("Check foot contacts on " + sequence.get_name(), foot_markers, sequence, info)
            save(sequence)
            sequences[key] = sequence
        except Exception as error:
            warn("Check %s. %s" % (info["file"], error))
    attempt("Review the optional IK Rig", make_ik_rig, root, mesh)
    if len(sequences) != len(SPEC["clips"]):
        raise RuntimeError("Abdeljalil animation import was incomplete. Review the import log.")
    save(skeleton)
    save(mesh)
    log("Imported %d/%d clips under %s. Review %d warning(s) and test in the Skeletal Mesh Editor." %
        (len(sequences), len(SPEC["clips"]), root, len(WARNINGS)))
    if WARNINGS:
        ue.log_warning("[Abdeljalil] See the warnings above and the manual steps in README.md.")
    return root


if __name__ == "__main__":
    import_character()
