"""Place the reference points and cameras from Guide/Placement.html.

Save Waterfront_Marks.json next to this script. Run it in the current Blender
scene or in the Unreal 5.6 editor with the waterfront level open. The script
adds a separate group, keeps the existing PlayerStart and does not save.
"""
from pathlib import Path
import os
import math
import json

FILENAME = "Waterfront_Marks.json"
SCHEMA = "AbuDhabiWaterfront.Marks/1"
ORIGIN = [54.38853055, 24.5012518]
CAMERAS = ("camera", "air")
KINDS = ("start", "surface") + CAMERAS
LABELS = dict(start="Player", surface="Surface", camera="Camera", air="Free")
GROUP = "94 Visitor marks"


def marks_path():
    override = os.environ.get("WATERFRONT_MARKS")
    if override:
        return Path(override).expanduser().resolve()
    try:
        import bpy
        active = getattr(bpy.context.space_data, "text", None)
        if active and active.filepath and Path(active.filepath).name == "Import_Marks.py":
            return Path(bpy.path.abspath(active.filepath)).resolve().with_name(FILENAME)
    except ImportError:
        pass
    return Path(__file__).resolve().with_name(FILENAME)


def _number(value, low, high):
    return type(value) in (int, float) and low <= value <= high and math.isfinite(value)


def _vector(value):
    return isinstance(value, list) and len(value) == 3 and all(_number(k, -600000, 600000) for k in value)


def read_marks(path):
    if not path.is_file():
        raise FileNotFoundError(f"Download the marker JSON from Guide/Placement.html and put it at {path}")
    if path.stat().st_size > 1000000:
        raise ValueError("Expected a marker file up to 1 MB.")
    data = json.loads(path.read_text(encoding="utf-8-sig"))
    if not isinstance(data, dict) or data.get("schema") != SCHEMA or data.get("origin_lon_lat") != ORIGIN:
        raise ValueError("The marker file uses a different format or map origin.")
    points = data.get("markers")
    if not isinstance(points, list) or not 1 <= len(points) <= 256:
        raise ValueError("Expected 1 to 256 positions exported from Guide/Placement.html.")
    for i, item in enumerate(points, 1):
        error = ValueError(f"Invalid position, orientation or name at marker {i}. Export this file again.")
        if not isinstance(item, dict) or item.get("kind") not in KINDS:
            raise error
        name = item.get("name")
        if not isinstance(name, str) or not name.strip() or len(name) > 64 or not name.isprintable():
            raise error
        if not _vector(item.get("blender_m")) or not _vector(item.get("unreal_cm")):
            raise error
        x, y, z = item["blender_m"]
        if not (-3935 <= x <= 4475 and -3635 <= y <= 4775 and -.05 <= z <= 5600):
            raise error
        if any(abs(a - b) > .015 for a, b in zip(item["unreal_cm"], [x * 100, -y * 100, z * 100])):
            raise error
        if not (_number(item.get("yaw_deg"), -360, 360)
                and _number(item.get("pitch_deg"), -88, 88)
                and _number(item.get("horizontal_fov"), 10, 145)):
            raise error
    return points


def label(index, item):
    return f"{index:03d}  {LABELS[item['kind']]}  {item['name']}"


def blender(points):
    import bpy
    from mathutils import Vector
    scene = bpy.context.scene
    collection = bpy.data.collections.new(GROUP)
    made, lenses = [], []
    try:
        scene.collection.children.link(collection)
        for i, point in enumerate(points, 1):
            title = label(i, point)
            kind = point["kind"]
            camera = kind in CAMERAS
            yaw = -math.radians(point["yaw_deg"])
            pitch = math.radians(point["pitch_deg"])
            lens = bpy.data.cameras.new(title) if camera else None
            if camera:
                lenses.append(lens)
                lens.sensor_fit = "HORIZONTAL"
                lens.sensor_width = 36
                lens.lens = 18 / math.tan(.5 * math.radians(point["horizontal_fov"]))
                lens.clip_start = .065
                lens.clip_end = 24000
                lens.display_size = .42
            obj = bpy.data.objects.new(title, lens)
            made.append(obj)
            collection.objects.link(obj)
            obj.location = point["blender_m"]
            obj["IslandMark"] = point["name"]
            obj["kind"] = kind
            obj["UE_yaw_deg"] = float(point["yaw_deg"])
            obj["pitch_deg"] = float(point["pitch_deg"])
            if camera:
                look = Vector((math.cos(yaw) * math.cos(pitch), math.sin(yaw) * math.cos(pitch), math.sin(pitch)))
                obj.rotation_mode = "QUATERNION"
                obj.rotation_quaternion = look.to_track_quat("-Z", "Y")
            else:
                obj.empty_display_type = "SINGLE_ARROW"
                obj.empty_display_size = 1.2
                # A single arrow points along local Z. Rotate that axis onto the map.
                obj.rotation_euler = (0, .5 * math.pi, yaw)
                obj.show_name = True
                obj.show_in_front = True
    except Exception:
        for obj in made:
            bpy.data.objects.remove(obj, do_unlink=True)
        for lens in lenses:
            bpy.data.cameras.remove(lens)
        bpy.data.collections.remove(collection)
        raise
    print(f"Added {len(made)} markers to {collection.name}. Save the scene to keep them.")
    return made


def engine(points):
    import unreal as ue
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    world = ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world()
    if not world:
        raise RuntimeError("Open the waterfront level before importing markers.")
    folders = {str(actor.get_folder_path()) for actor in actors.get_all_level_actors()}
    folder = GROUP
    n = 1
    while folder in folders:
        n += 1
        folder = f"{GROUP} {n:02d}"
    made = []
    with ue.ScopedEditorTransaction("Add waterfront markers"):
        try:
            for i, point in enumerate(points, 1):
                title = label(i, point)
                camera = point["kind"] in CAMERAS
                rot = ue.Rotator(roll=0, pitch=float(point["pitch_deg"]) if camera else 0,
                                 yaw=float(point["yaw_deg"]))
                location = ue.Vector(*map(float, point["unreal_cm"]))
                obj = actors.spawn_actor_from_class(ue.CameraActor if camera else ue.TargetPoint, location, rot)
                if not obj:
                    raise RuntimeError("Unable to create " + title)
                made.append(obj)
                obj.set_actor_label(title)
                obj.set_folder_path(folder)
                obj.set_editor_property("tags", ["IslandMark", "IslandMark_" + point["kind"]])
                if camera:
                    comp = obj.get_editor_property("camera_component")
                    comp.set_editor_property("field_of_view", float(point["horizontal_fov"]))
                    comp.set_editor_property("aspect_ratio", 16.0 / 9.0)
                    comp.set_editor_property("constrain_aspect_ratio", False)
        except Exception:
            if made:
                actors.destroy_actors(made)
            raise
    ue.log(f"Added {len(made)} markers to {folder}. Save the level to keep them.")
    return made


def main():
    points = read_marks(marks_path())
    try:
        import bpy
    except ImportError:
        return engine(points)
    return blender(points)


if __name__ == "__main__":
    main()
