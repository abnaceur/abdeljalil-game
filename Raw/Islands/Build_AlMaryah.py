"""Build the scene in the Unreal Editor. See ../README.md for the initial setup.
Run this file with ordinary Python outside Unreal to check all inputs without importing.
"""

from pathlib import Path
import runpy
from collections import Counter, defaultdict
import json
import math
import time

try:
    import unreal as ue
except ImportError:
    ue = None

# Edit these choices before executing the script again. Existing content is retained.
DESTINATION = "/Game/AlMaryah"
START = "01"  # Choose 01 to 17. Only one PlayerStart is created.
DUSK = False  # Uses evening windows, signs, sky and light temperatures.
LOCAL_LIGHTS = True  # When DUSK is enabled, light the main promenades and junctions.
SKYLINE = True  # False omits the distant skyline and opposite banks.
MAKE_CAMERAS = True
MAKE_ROUTES = True  # Editor splines for driving and walking. No vehicle logic is required.
INSTANCING = True
IMPORT_LODS = True  # Add artist-built medium and far meshes to the most repeated assets.
WATER_MOTION = True
INTERIOR_LIGHTS = True
AUTOMATIC_DOORS = True  # Uses BP_SlidingEntrance in the accompanying content project.
INSTANCE_CELL_M = 650  # Cluster repeated props by neighbourhood. Zero makes one set per asset.
CULL_SMALL_OBJECTS = True  # Retain the large buildings at every distance.

HERE = Path(__file__).resolve().parent
SIGN_IMAGES = runpy.run_path(str(HERE/"Sign_Textures.py"), run_name="island_signs")["IMAGES"]
TAG = "[Al Maryah] "
CVAR = "Interchange.FeatureFlags.Import.FBX"


def log(message):
    (ue.log if ue else print)(TAG + str(message))


def warn(message):
    (ue.log_warning if ue else print)(TAG + str(message))


def read_data():
    data = json.loads((HERE / "World.json").read_text(encoding="utf-8"))
    assets, mats = data["assets"], data["materials"]
    requested = "Start_" + START + "_"
    if sum(p["label"].startswith(requested) for p in data["starts"]) != 1:
        raise ValueError("Choose a player start from World.json")
    if data["units"] != "centimetres":
        raise ValueError("Expected Unreal centimetres")
    count = Counter(p["asset"] for p in data["placements"])
    if set(count) != set(assets):
        raise ValueError("The asset register does not match the placements")
    for p in data["placements"]:
        numbers = p["position"] + [p["yaw"]] + p["scale"]
        if len(numbers) != 7 or min(p["scale"]) <= 0 or not all(map(math.isfinite, numbers)):
            raise ValueError("Bad placement for " + p["asset"])
    for name, rec in assets.items():
        f = HERE / rec["fbx"]
        with f.open("rb") as src:
            if f.stem != name or not src.read(24).startswith(b"Kaydara FBX Binary"):
                raise ValueError("Invalid FBX " + str(f))
        if count[name] != rec["copies"] or not set(rec["slots"]).issubset(mats):
            raise ValueError("Bad placement count or material on " + name)
    catalogue = HERE / "Landmarks.json"
    if catalogue.is_file():
        seen = set()
        tags = set()
        for place in json.loads(catalogue.read_text(encoding="utf-8"))["places"]:
            tag = place["tag"]
            if tag in tags or tag != "IslandPlace_" + place["code"]:
                raise ValueError("Invalid landmark tag " + tag)
            tags.add(tag)
            for name in place["meshes"]:
                if name in seen:
                    raise ValueError("Overlapping landmark assignment on " + name)
                if count[name] != 1:
                    warn(f"Skipping {tag} for {name}. Expected one placement, found {count[name]}.")
                    continue
                seen.add(name)
                assets[name]["landmark_tag"] = tag
        log(f"Matched {len(seen)} landmark meshes at {len(tags)} places")
    file=HERE / "Entrances.json"
    if file.is_file():
        keys=set()
        entries=json.loads(file.read_text(encoding="utf-8"))["entries"]
        moves={item["asset"]:item for item in data["placements"] if item["asset"].endswith(("SliderLeft","SliderRight"))}
        for gate in entries:
            if len(gate["leaves"])!=2:raise ValueError("Expected two leaves on "+gate["code"])
            for panel in gate["leaves"]:
                name=panel["asset"]
                if count[name]!=1 or name in keys or assets[name]["hulls"]:
                    raise ValueError("Invalid door panel "+name)
                if distance_max(moves[name]["position"],panel["open"])>.18:
                    raise ValueError("Open the sliding doors before export. Check "+name)
                assets[name]["sliding"]=gate["code"]
                keys.add(name)
        data["entrances"]=entries
        log(f"Verified {len(entries)} pairs of sliding panels")
    textures = sorted({m[k] for m in mats.values() for k in ("base", "glow", "norm", "orm") if k in m})
    for file in textures:
        path = HERE / "Textures" / file
        with path.open("rb") as src:
            if src.read(8) != b"\x89PNG\r\n\x1a\n":
                raise ValueError("Invalid PNG " + str(path))
    log(f"Checked {len(assets)} FBX files, {len(textures)} textures and {sum(count.values())} placements")
    lods = HERE / "LODs" / "Levels.json"
    if IMPORT_LODS and lods.exists():
        details = json.loads(lods.read_text(encoding="utf-8"))["assets"]
        for name, levels in details.items():
            prev = assets[name]["triangles"]
            sizes = levels["screen_sizes"]
            if len(sizes) != len(levels["levels"]) + 1 or not all(
                a > b > 0 for a, b in zip(sizes, sizes[1:])
            ):
                raise ValueError("Invalid LOD thresholds on " + name)
            for item in levels["levels"]:
                file = HERE / item["file"]
                with file.open("rb") as src:
                    if not src.read(24).startswith(b"Kaydara FBX Binary"):
                        raise ValueError("Invalid LOD file " + str(file))
                if item["triangles"] >= prev:
                    raise ValueError("Unexpected LOD density on " + name)
                prev = item["triangles"]
        data["distance_meshes"] = details
        log(f"Checked distance meshes for {len(details)} prop types")
    if MAKE_ROUTES and (HERE / "Routes.json").exists():
        tracks = json.loads((HERE / "Routes.json").read_text(encoding="utf-8"))
        data["routes"] = tracks["routes"]
        keys = set()
        for route in data["routes"]:
            key = route["id"]
            pts = route["points_cm"]
            if key in keys or len(pts) < 2:
                raise ValueError("Invalid route " + key)
            keys.add(key)
            if not all(len(p) == 3 and all(map(math.isfinite, p)) for p in pts):
                raise ValueError("Invalid route point " + key)
            ends = pts[1:] + (pts[:1] if route["closed"] else [])
            distances = [math.dist(a, b) for a, b in zip(pts, ends)]
            if min(distances) < 0.1 or abs(sum(distances) - route["length_m"] * 100) > 1.1:
                raise ValueError("Unexpected length for " + key)
        log(f"Checked {len(keys)} route splines")
    log(data["attribution"])
    return data, textures


def put(obj, **values):
    for key, value in values.items():
        obj.set_editor_property(key, value)
    return obj


def vec(xyz):
    return ue.Vector(*(float(v) for v in xyz))


def rot(p):
    return ue.Rotator(roll=0.0, pitch=float(p.get("pitch", 0)), yaw=float(p["yaw"]))


def transform(p):
    return ue.Transform(location=vec(p["position"]), rotation=rot(p), scale=vec(p["scale"]))


def xyz(v):
    return (v.x, v.y, v.z)


def distance_max(a, b):
    return max(abs(i - j) for i, j in zip(a, b))


def fbx_options():
    kind = ue.FBXImportType.FBXIT_STATIC_MESH
    ui = put(
        ue.FbxImportUI(),
        automated_import_should_detect_type=False,
        original_import_type=kind,
        mesh_type_to_import=kind,
        import_mesh=True,
        import_as_skeletal=False,
        import_animations=False,
        import_materials=False,
        import_textures=False,
    )
    # The files contain centimetre positions and identity node transforms.
    # UE's native FBX handedness change is the Y reflection in World.json.
    settings = ui.get_editor_property("static_mesh_import_data")
    put(
        settings,
        combine_meshes=False,
        auto_generate_collision=False,
        one_convex_hull_per_ucx=True,
        convert_scene=False,
        convert_scene_unit=False,
        force_front_x_axis=False,
        transform_vertex_to_absolute=True,
        generate_lightmap_u_vs=False,
        build_nanite=False,
        reorder_material_to_fbx_order=True,
        normal_import_method=ue.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS,
    )
    return ui


def import_one(tools, path, destination, cls, fbx=False):
    task = put(
        ue.AssetImportTask(),
        automated=True,
        async_=False,
        filename=str(path),
        destination_path=destination,
        save=False,
        replace_existing=False,
    )
    if fbx:
        put(task, factory=ue.FbxFactory(), options=fbx_options())
    tools.import_asset_tasks([task])
    objs = list(task.get_objects())
    if not objs:
        objs = [
            ue.EditorAssetLibrary.load_asset(p) for p in task.get_editor_property("imported_object_paths")
        ]
    found = [o for o in objs if isinstance(o, cls)]
    if len(found) != 1:
        raise RuntimeError(
            f"{path.name} returned {len(found)} objects of the expected class. "
            "See the import log. FBX files use the classic FBX factory."
        )
    return found[0]


def setup_texture(texture, name):
    comp = ue.TextureCompressionSettings
    normal = name.endswith("_N.png")
    masks = name.endswith("_ORM.png")
    put(
        texture,
        compression_settings=(comp.TC_NORMALMAP if normal else comp.TC_MASKS if masks else comp.TC_DEFAULT),
        srgb=not (normal or masks),
        flip_green_channel=normal,
    )
    if Path(name).stem in SIGN_IMAGES:
        put(texture, never_stream=True)
    if name == "T_AM_Twigs_BC.png":
        put(
            texture,
            do_scale_mips_for_alpha_coverage=True,
            alpha_coverage_thresholds=ue.Vector4(0.0, 0.0, 0.0, 0.425),
        )
    if name.startswith("T_AM_Finishes_"):
        put(
            texture,
            mip_gen_settings=ue.TextureMipGenSettings.TMGS_NO_MIPMAPS,
            filter=ue.TextureFilter.TF_NEAREST,
        )
    return texture


def material(tools, folder, name, spec, textures, repeated=False):
    """A shared PBR graph. Color/emissive use sRGB. Channel data stays linear."""
    graph = ue.MaterialEditingLibrary
    prop = ue.MaterialProperty
    sampler = ue.MaterialSamplerType
    mat = tools.create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
    if mat is None:
        raise RuntimeError("Could not create " + name)
    put(mat, two_sided=spec["two_sided"])
    if "opacity" in spec:
        put(mat, blend_mode=ue.BlendMode.BLEND_TRANSLUCENT)
        if hasattr(ue,"TranslucencyLightingMode"):
            put(mat,translucency_lighting_mode=ue.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    if "cutoff" in spec:
        put(mat, blend_mode=ue.BlendMode.BLEND_MASKED, opacity_mask_clip_value=float(spec["cutoff"]))

    def node(cls, x, y, **settings):
        obj = graph.create_material_expression(mat, cls, x, y)
        if obj is None:
            raise RuntimeError(f"Cannot create {cls} on {name}")
        return put(obj, **settings)

    def wire(src, dest, pin, out=""):
        if not graph.connect_material_expressions(src, out, dest, pin):
            raise RuntimeError(f"Cannot connect {name} input {pin}")

    def output(src, target, pin=""):
        if not graph.connect_material_property(src, pin, target):
            raise RuntimeError(f"Cannot connect {name} property {target}")

    def scalar(v, y, x=-305):
        return node(ue.MaterialExpressionConstant, x, y, r=float(v))

    def color(rgb, x, y):
        return node(
            ue.MaterialExpressionConstant3Vector, x, y, constant=ue.LinearColor(*map(float, rgb), 1.0)
        )

    def sample(key, x, y):
        kind = dict(norm=sampler.SAMPLERTYPE_NORMAL, orm=sampler.SAMPLERTYPE_MASKS)
        tex = node(
            ue.MaterialExpressionTextureSample,
            x,
            y,
            texture=textures[spec[key]],
            sampler_type=kind.get(key, sampler.SAMPLERTYPE_COLOR),
        )
        if WATER_MOTION and key == "norm" and name in ("M_AM_Lagoon", "M_AM_Pool", "M_AM_Waterwall"):
            speed = {
                "M_AM_Lagoon": (0.013, 0.006),
                "M_AM_Pool": (0.005, 0.009),
                "M_AM_Waterwall": (0.0, -0.19),
            }[name]
            pan = node(
                ue.MaterialExpressionPanner,
                x - 245,
                y + 36,
                speed_x=speed[0],
                speed_y=speed[1],
                fractional_part=True,
            )
            if not graph.connect_material_expressions(pan, "", tex, "UVs"):
                wire(pan, tex, "")
        return tex

    base = sample("base", -590, -485) if "base" in spec else color(spec["linear"], -460, -470)
    output(base, prop.MP_BASE_COLOR)
    if "cutoff" in spec:
        output(base, prop.MP_OPACITY_MASK, "A")
    if "orm" in spec:
        mask = sample("orm", -605, -165)
        output(mask, prop.MP_ROUGHNESS, "G")
        output(mask, prop.MP_METALLIC, "B")
    else:
        output(scalar(spec["roughness"], -35), prop.MP_ROUGHNESS)
        output(scalar(spec["metallic"], -166), prop.MP_METALLIC)
    if "norm" in spec:
        norm = sample("norm", -920, 200)
        s = spec["normal"]
        multiply = node(ue.MaterialExpressionMultiply, -417, 300)
        wire(norm, multiply, "A")
        wire(color((s, s, 1), -699, 491), multiply, "B")
        output(multiply, prop.MP_NORMAL)
    if "opacity" in spec:
        output(scalar(spec["opacity"], 276), prop.MP_OPACITY)
    if "glow" in spec:
        glow = sample("glow", -920, 753)
        power = node(
            ue.MaterialExpressionScalarParameter,
            -666,
            1035,
            parameter_name="LightStrength",
            default_value=float(spec["night" if DUSK else "emission"]),
        )
        multiply = node(ue.MaterialExpressionMultiply, -372, 790)
        wire(glow, multiply, "A")
        wire(power, multiply, "B")
        output(multiply, prop.MP_EMISSIVE_COLOR)
    if repeated:
        # Cook the instancing permutations before the first mesh is placed.
        mat.set_editor_property("used_with_instanced_static_meshes", True)
    graph.recompile_material(mat)
    return mat


def check_bounds(mesh, rec):
    lo, hi = rec["bounds_m"]
    expected = (lo[0], -hi[1], lo[2], hi[0], -lo[1], hi[2])
    bound = mesh.get_bounding_box()
    found = xyz(bound.min) + xyz(bound.max)
    delta = distance_max([100.0 * v for v in expected], found)
    if delta > 5.0:
        raise RuntimeError(
            f"{mesh.get_name()} bounds differ by {delta:.1f} cm. "
            "Check FBX axis conversion, units, and the Interchange FBX setting."
        )
    return delta


def prepare_mesh(subsys, mesh, rec, materials):
    name = mesh.get_name()
    slots = list(mesh.get_editor_property("static_materials"))
    if len(slots) != len(rec["slots"]):
        raise RuntimeError(f"{name} expected {len(rec['slots'])} material slots, found {len(slots)}")
    assigned = []
    for slot in slots:
        candidates = [
            str(slot.get_editor_property(k)) for k in ("imported_material_slot_name", "material_slot_name")
        ]
        assigned.append(next((s for s in candidates if s in rec["slots"]), None))
    if set(assigned) != set(rec["slots"]):
        # Legacy import uses the FBX slot order. Keep it when the importer drops slot names.
        if any(k and k != rec["slots"][i] for i, k in enumerate(assigned)):
            raise RuntimeError("Ambiguous FBX material order on " + name)
        assigned = list(rec["slots"])
        warn(name + " uses the FBX material ordering")
    for slot, material_name in zip(slots, assigned):
        put(slot, material_interface=materials[material_name], material_slot_name=material_name)
    put(mesh, static_materials=slots)
    settings = subsys.get_lod_build_settings(mesh, 0)
    put(
        settings,
        use_full_precision_u_vs=True,
        generate_lightmap_u_vs=False,
        recompute_normals=False,
        recompute_tangents=False,
    )
    subsys.set_lod_build_settings(mesh, 0, settings)
    delta = check_bounds(mesh, rec)
    actual = subsys.get_convex_collision_count(mesh)
    if rec["hulls"] and actual != rec["hulls"]:
        body = mesh.get_editor_property("body_setup")
        if not body:
            raise RuntimeError("No collision body on " + name)
        flag = ue.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
        put(body, collision_trace_flag=flag)
        warn(
            f"{name} imported {actual}/{rec['hulls']} convex shapes. "
            "Using render triangles for static collision. Check stairs and railings in Play."
        )
        return delta, True
    return delta, False


def add_distance_meshes(editor, mesh, spec):
    """Keep the original render geometry and UCX body at the base level."""
    name = mesh.get_name()
    base_slots = list(mesh.get_editor_property("static_materials"))
    count = editor.get_convex_collision_count(mesh)
    base_bounds = mesh.get_bounding_box()
    dims = xyz(base_bounds.min) + xyz(base_bounds.max)
    try:
        for i, level in enumerate(spec["levels"], start=1):
            path = str(HERE / level["file"])
            if editor.import_lod(mesh, i, path) != i:
                raise RuntimeError("Failed to import level " + str(i))
            config = editor.get_lod_build_settings(mesh, i)
            put(
                config,
                use_full_precision_u_vs=True,
                generate_lightmap_u_vs=False,
                recompute_normals=False,
                recompute_tangents=False,
            )
            editor.set_lod_build_settings(mesh, i, config)
        if editor.get_lod_count(mesh) != len(spec["screen_sizes"]):
            raise RuntimeError("LOD count changed")
        if not editor.set_lod_screen_sizes(mesh, spec["screen_sizes"]):
            raise RuntimeError("Could not set screen sizes")
        if len(mesh.get_editor_property("static_materials")) != len(base_slots):
            raise RuntimeError("LOD material slots differ from level zero")
        final = mesh.get_bounding_box()
        if distance_max(dims, xyz(final.min) + xyz(final.max)) > 50:
            raise RuntimeError("Unexpected change in local bounds")
        if editor.get_convex_collision_count(mesh) != count:
            raise RuntimeError("Unexpected change in simple collision")
        return True
    except Exception as e:
        if editor.get_lod_count(mesh) > 1 and not editor.remove_lods(mesh):
            raise RuntimeError("Could not restore level zero of " + name) from e
        put(mesh, static_materials=base_slots)
        if editor.get_convex_collision_count(mesh) != count:
            raise RuntimeError("Collision changed on " + name + ". Rebuild with IMPORT_LODS = False.") from e
        warn(f"Using only level zero on {name} ({e})")
        return False


def set_fbx_flag(world, enabled):
    text = "1" if enabled else "0"
    ue.SystemLibrary.execute_console_command(world, CVAR + " " + text)


def configure_component(component, rec):
    profile = "BlockAll" if rec["hulls"] else "NoCollision"
    component.set_collision_profile_name(profile)
    if rec["group"] == "17" or rec["fbx"].endswith("_Gulf.fbx"):
        component.set_cast_shadow(False)


class Assembly:
    def __init__(self):
        self.actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
        self.editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
        self.level = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
        self.tools = ue.AssetToolsHelpers.get_asset_tools()
        self.library = ue.EditorAssetLibrary
        self.mesh_editor = ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)
        if self.mesh_editor is None:
            # The Python commandlet runs without an open static mesh editor.
            # These mesh functions act on their arguments and do not require a toolkit.
            self.mesh_editor = ue.get_default_object(ue.StaticMeshEditorSubsystem)
            log("Using the headless static mesh subsystem")
        self.base = DESTINATION
        self.ism = INSTANCING
        self.groups = 0
        self.individual = 0
        self.sliders = {}

    def fresh_folder(self):
        number = 1
        while self.library.does_directory_exist(self.base) or self.library.does_asset_exist(
            self.base + "/L_AlMaryah"
        ):
            number += 1
            self.base = DESTINATION + "_" + str(number).zfill(2)
        for sub in ("Textures", "Materials", "Meshes"):
            if not self.library.make_directory(self.base + "/" + sub):
                raise RuntimeError("Cannot create the directory " + self.base + "/" + sub)
        log("Creating a new level in " + self.base)

    def spawn(self, cls, label, group, p=None):
        if p is None:
            p = {"position": [0.0, 0.0, 0.0], "yaw": 0.0}
        obj = self.actors.spawn_actor_from_class(cls, vec(p["position"]), rot(p))
        if not obj:
            raise RuntimeError("Could not place " + label)
        obj.set_actor_label(label)
        obj.set_folder_path("Al Maryah/" + group)
        return obj

    def single(self, mesh, rec, p, label, group):
        obj = self.spawn(ue.StaticMeshActor, label, group, p)
        component = obj.get_editor_property("static_mesh_component")
        if rec.get("sliding"):
            component.set_mobility(ue.ComponentMobility.MOVABLE)
            self.sliders[p["asset"]]=obj
        else:
            component.set_mobility(ue.ComponentMobility.STATIC)
        component.set_static_mesh(mesh)
        obj.set_actor_scale3d(vec(p["scale"]))
        configure_component(component, rec)
        if rec.get("landmark_tag"):
            put(obj, tags=["IslandLandmark", rec["landmark_tag"]])
        if distance_max(xyz(obj.get_actor_location()), p["position"]) > 0.2:
            raise RuntimeError("Unexpected actor location " + label)
        self.individual += 1

    def attach(self, host, cls):
        system = ue.get_engine_subsystem(ue.SubobjectDataSubsystem)
        lib = ue.SubobjectDataBlueprintFunctionLibrary
        handles = system.k2_gather_subobject_data_for_instance(host)
        params = ue.AddNewSubobjectParams(parent_handle=handles[0], new_class=cls)
        handle, reason = system.add_new_subobject(params)
        if not lib.is_handle_valid(handle):
            raise RuntimeError(str(reason))
        comp = lib.get_associated_object(lib.get_data(handle))
        if not isinstance(comp, cls):
            raise RuntimeError("The editor returned an incompatible component")
        return comp

    def routes(self, data):
        count = 0
        for r in data.get("routes", []):
            pts = r["points_cm"]
            name = "Route_" + r["id"]
            host = self.spawn(
                ue.Actor, name, "93 Routes/" + r["mode"].title(), {"position": pts[0], "yaw": 0.0}
            )
            try:
                path = self.attach(host, ue.SplineComponent)
                space = ue.SplineCoordinateSpace.WORLD
                path.set_spline_points([vec(p) for p in pts], space, False)
                for i in range(len(pts)):
                    path.set_spline_point_type(i, ue.SplinePointType.LINEAR, False)
                path.set_closed_loop(r["closed"], True)
                path.update_spline()
                path.set_collision_profile_name("NoCollision")
                if path.get_number_of_spline_points() != len(pts):
                    raise ValueError("Point count mismatch")
                for i in (0, len(pts) // 2, len(pts) - 1):
                    if distance_max(xyz(path.get_location_at_spline_point(i, space)), pts[i]) > 0.25:
                        raise ValueError("World transform mismatch")
                length = path.get_spline_length()
                if abs(length - r["length_m"] * 100) > max(10.0, length * 0.00025):
                    raise ValueError("Unexpected spline length")
                put(host, tags=["IslandRoute", r["id"], r["mode"]])
                count += 1
            except Exception as e:
                self.actors.destroy_actor(host)
                warn(f"Could not add {name} ({e}). Its route points are available in Routes.json.")
        if data.get("routes"):
            log(f"Placed {count} route splines")

    def cluster(self, mesh, rec, items, label, group):
        """Add a saved, editable ISM to a level actor via the editor subobject API."""
        # Use the local cell centre as the component origin to preserve precision.
        pivot = [sum(obj["position"][i] for obj in items) / len(items) for i in range(3)]
        host = self.spawn(ue.Actor, "ISM_" + label, group, {"position": pivot, "yaw": 0.0})
        try:
            comp = self.attach(host, ue.InstancedStaticMeshComponent)
            root = host.get_editor_property("root_component")
            if root:
                root.set_mobility(ue.ComponentMobility.STATIC)
            comp.set_mobility(ue.ComponentMobility.STATIC)
            comp.set_static_mesh(mesh)
            configure_component(comp, rec)
            if CULL_SMALL_OBJECTS and rec["group"] in {"11", "12", "13", "14", "15", "16"}:
                size = max(b - a for a, b in zip(*rec["bounds_m"]))
                limit = 36000 if size < 2.5 else 76000 if size < 7 else 125000
                if hasattr(comp, "set_cull_distances"):
                    comp.set_cull_distances(int(0.86 * limit), limit)
            comp.add_instances([transform(x) for x in items], True, True, False)
            if comp.get_instance_count() != len(items):
                raise RuntimeError("Instance count mismatch")
            for idx in (0, len(items) - 1):
                actual = comp.get_instance_transform(idx, True)
                if distance_max(xyz(actual.translation), items[idx]["position"]) > 0.25:
                    raise RuntimeError("Instance location mismatch")
            self.groups += 1
        except Exception:
            if not self.actors.destroy_actor(host):
                raise RuntimeError("Could not clean up the incomplete mesh group " + label)
            raise

    def populate(self, mesh, rec, items, label):
        group = rec["group"] + " " + rec["layer"]
        partition = defaultdict(list)
        if self.ism and INSTANCE_CELL_M > 0 and len(items) >= 64:
            for item in items:
                key = tuple(math.floor(v / (INSTANCE_CELL_M * 100)) for v in item["position"][:2])
                partition[key].append(item)
        else:
            partition[0].extend(items)
        for j, batch in enumerate(partition.values(), start=1):
            ident = label if len(partition) == 1 else f"{label}_Cell{j:02d}"
            self.populate_batch(mesh, rec, batch, ident, group)

    def populate_batch(self, mesh, rec, items, label, group):
        if len(items) > 1 and self.ism:
            try:
                self.cluster(mesh, rec, items, label, group)
                return
            except Exception as e:
                warn(f"Instance group unavailable on {label} ({e}). Using individual static mesh actors.")
                self.ism = False
        for i, p in enumerate(items):
            title = label if len(items) == 1 else f"{label}_{i + 1:03d}"
            self.single(mesh, rec, p, title, group)

    def doors(self,data):
        entries=data.get("entrances",[])
        if not entries or not AUTOMATIC_DOORS:return
        path="/Game/IslandPlay/BP_SlidingEntrance"
        if not self.library.does_asset_exist(path):
            log("Using open doors. The optional BP_SlidingEntrance is absent in this project.")
            return
        cls=self.library.load_blueprint_class(path)
        if cls is None:raise RuntimeError("Cannot load the saved entrance Blueprint")
        for rec in entries:
            origin=dict(position=rec["origin"],yaw=rec["yaw"])
            bp=self.spawn(cls,"Door_"+rec["code"],"91 Gameplay/Automatic doors",origin)
            if distance_max(xyz(bp.get_actor_location()),rec["origin"])>.21:
                raise RuntimeError("Incorrect entrance pivot "+rec["code"])
            put(bp,tags=["IslandDoor","Door_"+rec["code"]])
            for leaf in rec["leaves"]:
                side=leaf["side"].title()
                actor=self.sliders[leaf["asset"]]
                bp.set_editor_property(side+"Panel",actor)
                bp.set_editor_property(side+"Open",vec(leaf["open"]))
                bp.set_editor_property(side+"Closed",vec(leaf["closed"]))
        log(f"Assigned {len(entries)} automatic entrances")

    def interiors(self,data):
        if not INTERIOR_LIGHTS:return
        room_lumens=runpy.run_path(str(HERE/"Room_Lighting.py"),run_name="room_profile")["room_lumens"]
        fixtures=data.get("interior_lights",[])
        for p in fixtures:
            obj=self.spawn(ue.RectLight,p["name"],"90 Lighting/Interior",dict(p,pitch=-90.0))
            comp=obj.get_component_by_class(ue.RectLightComponent)
            comp.set_mobility(ue.ComponentMobility.MOVABLE)
            comp.set_intensity_units(ue.LightUnits.LUMENS)
            comp.set_attenuation_radius(p["radius"])
            comp.set_light_color(ue.LinearColor(*p["color"],1.0))
            comp.set_intensity(room_lumens(p))
            comp.set_cast_shadows(False)
            put(comp,source_width=p["length"],source_height=p["width"],
                max_draw_distance=max(6800.,p["radius"]*3.8),max_distance_fade_range=1250.)
        if fixtures:log(f"Added {len(fixtures)} local ceiling lights")

    def lighting(self, data):
        group = "90 Lighting"
        pos = [0, 0, 45000]
        sun = self.spawn(
            ue.DirectionalLight,
            "Sun",
            group,
            dict(position=pos, yaw=119.9 if DUSK else -44.1, pitch=-5.0 if DUSK else -31.0),
        )
        lamp = sun.get_component_by_class(ue.DirectionalLightComponent)
        lamp.set_mobility(ue.ComponentMobility.MOVABLE)
        lamp.set_intensity(1.25 if DUSK else 11.5)
        lamp.set_light_color(
            ue.LinearColor(1.0, 0.48, 0.285, 1.0) if DUSK else ue.LinearColor(1.0, 0.885, 0.753, 1.0)
        )
        lamp.set_atmosphere_sun_light(True)
        self.spawn(ue.SkyAtmosphere, "Coastal sky", group)
        sky = self.spawn(ue.SkyLight, "Sky reflection", group, dict(position=[0, 0, 15000], yaw=0))
        sky_comp = sky.get_component_by_class(ue.SkyLightComponent)
        sky_comp.set_mobility(ue.ComponentMobility.MOVABLE)
        put(sky_comp, real_time_capture=True)
        sky_comp.set_intensity(0.64 if DUSK else 1.05)
        fog = self.spawn(ue.ExponentialHeightFog, "Sea haze", group)
        put(
            fog.get_component_by_class(ue.ExponentialHeightFogComponent),
            fog_density=0.008 if DUSK else 0.005,
            fog_height_falloff=0.13,
            start_distance=12000.0,
        )

        if DUSK and LOCAL_LIGHTS:
            for p in data.get("dusk_lights", []):
                obj = self.spawn(ue.PointLight, p["name"], "90 Lighting/Dusk lamps", p)
                comp = obj.get_component_by_class(ue.PointLightComponent)
                comp.set_mobility(ue.ComponentMobility.MOVABLE)
                comp.set_intensity_units(ue.LightUnits.LUMENS)
                comp.set_attenuation_radius(p["radius"])
                comp.set_light_color(ue.LinearColor(*p["color"], 1.0))
                comp.set_intensity(p["lumens"])
                comp.set_cast_shadows(False)
                put(comp, max_draw_distance=29500.0)

    def viewpoints(self, data):
        start = next(s for s in data["starts"] if s["label"].startswith("Start_" + START + "_"))
        self.spawn(ue.PlayerStart, start["label"], "91 Gameplay", start)
        # Keep the other spawn locations discoverable without randomizing Play.
        for alternative in data["starts"]:
            if alternative is not start:
                self.spawn(ue.TargetPoint, alternative["label"], "91 Gameplay/Alternate starts", alternative)
        for p in sorted(data["cameras"], key=lambda c: c["name"]):
            if MAKE_CAMERAS:
                actor = self.spawn(ue.CameraActor, p["name"], "92 Cameras", p)
                comp = actor.get_editor_property("camera_component")
                put(
                    comp,
                    field_of_view=float(p["fov"]),
                    aspect_ratio=16.0 / 9.0,
                    constrain_aspect_ratio=False,
                )
            if p["name"].startswith("01_"):
                self.editor.set_level_viewport_camera_info(vec(p["position"]), rot(p))

    def check_ground(self, data):
        world = self.editor.get_editor_world()
        found = 0
        for p in data["starts"]:
            x, y, z = p["position"]
            hit = ue.SystemLibrary.line_trace_single(
                world,
                vec([x, y, z]),
                vec([x, y, z - 180]),
                ue.TraceTypeQuery.TRACE_TYPE_QUERY1,
                False,
                [],
                ue.DrawDebugTrace.NONE,
            )
            if hit is None:
                warn(p["label"] + " returned no support on the first trace channel. Check collision.")
                continue
            found += 1
        log(f"Ground traces hit {found}/{len(data['starts'])} surfaces")

    def build(self, data, texture_names):
        started = time.monotonic()
        if ue.EditorLoadingAndSavingUtils.get_dirty_map_packages():
            raise RuntimeError(
                "Save the open map and its sublevels before running. Creating a level closes the current map."
            )
        if self.editor.get_game_world():
            raise RuntimeError("Stop Play in Editor before building the island.")
        self.fresh_folder()
        level_name = self.base + "/L_AlMaryah"
        if not self.level.new_level(level_name):
            raise RuntimeError("Cannot create " + level_name)
        world = self.editor.get_editor_world()
        objects = defaultdict(list)
        for p in data["placements"]:
            objects[p["asset"]].append(p)
        records = {k: r for k, r in data["assets"].items() if SKYLINE or r["group"] != "17"}
        textures, materials, meshes, fallback = {}, {}, {}, []
        work = 3 + len(texture_names) + len(data["materials"]) + 2 * len(records)
        with ue.ScopedSlowTask(float(work), "Building Al Maryah, Al Reem and Mina Zayed") as task:
            task.make_dialog(False)
            for name in texture_names:
                task.enter_progress_frame(1, "Loading " + name)
                image = import_one(
                    self.tools, HERE / "Textures" / name, self.base + "/Textures", ue.Texture2D
                )
                textures[name] = setup_texture(image, name)
            repeated = {s for rec in records.values() if rec["copies"] > 1 for s in rec["slots"]}
            for name, spec in data["materials"].items():
                task.enter_progress_frame(1, "Building " + name)
                materials[name] = material(self.tools, self.base + "/Materials", name, spec, textures, name in repeated)
            previous = ue.SystemLibrary.get_console_variable_bool_value(CVAR)
            max_error = 0.0
            lod_count = 0
            try:
                if previous:
                    set_fbx_flag(world, False)
                for i, (name, rec) in enumerate(records.items()):
                    task.enter_progress_frame(1, "Importing " + name)
                    mesh = import_one(
                        self.tools, HERE / rec["fbx"], self.base + "/Meshes", ue.StaticMesh, True
                    )
                    meshes[name] = mesh
                    error, used_fallback = prepare_mesh(self.mesh_editor, mesh, rec, materials)
                    max_error = max(max_error, error)
                    if used_fallback:
                        fallback.append(name)
                    if name in data.get("distance_meshes", {}):
                        if add_distance_meshes(self.mesh_editor, mesh, data["distance_meshes"][name]):
                            lod_count += 1
                    if i % 10 == 0:
                        log(f"Imported {i + 1} of {len(records)} meshes")
            finally:
                if previous:
                    set_fbx_flag(world, True)
            task.enter_progress_frame(1, "Saving assets")
            for folder in ("Textures", "Materials", "Meshes"):
                if not self.library.save_directory(self.base + "/" + folder, False, True):
                    raise RuntimeError("Could not save " + self.base + "/" + folder)
            for name, rec in records.items():
                task.enter_progress_frame(1, "Placing " + name)
                self.populate(meshes[name], rec, objects[name], name[6:])
            task.enter_progress_frame(1, "Lighting and cameras")
            self.lighting(data)
            self.interiors(data)
            self.doors(data)
            self.viewpoints(data)
            self.routes(data)
            self.actors.set_selected_level_actors([])
            try:
                self.check_ground(data)
            except Exception as e:
                warn("Ground traces unavailable in this editor. " + str(e))
            task.enter_progress_frame(1, "Saving level")
            if not self.level.save_current_level():
                raise RuntimeError("Could not save " + level_name)
        total = sum(len(objects[k]) for k in records)
        log(
            f"Saved {level_name} with {total} mesh placements, {self.groups} instance groups "
            f"and {self.individual} individual actors. Maximum bounds difference {max_error:.3f} cm."
        )
        if data.get("distance_meshes"):
            log(f"Imported custom LODs on {lod_count} of {len(data['distance_meshes'])} prop types")
        if fallback:
            warn("Complex collision fallback used for " + ", ".join(fallback))
        log(
            f"Done in {time.monotonic() - started:.0f} seconds. Allow shaders to finish compiling before Play."
        )


def run():
    data, textures = read_data()
    if ue is None:
        log(
            "Files verified outside the editor. Use Tools > Execute Python Script in UE to create the level."
        )
        return
    Assembly().build(data, textures)


# The character importer also uses the FBX helpers. Importing this module
# must not create a second copy of the entire waterfront in the editor.
if __name__ == "__main__":
    run()
