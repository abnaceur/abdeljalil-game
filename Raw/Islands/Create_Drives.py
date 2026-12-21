"""Add the selected road paths to an existing Al Maryah level as editable splines.
Open Guide/Drive.html to pick codes. In UE 5.6 run Tools > Execute Python Script.
Outside the editor this file performs a read-only check of every packaged drive.
"""

from pathlib import Path
import json
import math

try:
    import unreal as ue
except ImportError:
    ue = None

# Enter one or more quoted codes from the planner. Save and run this file.
# These defaults go from ADGM Square to Gate Towers, Mangrove Place and the park.
DRIVES = ["01-09", "09-13", "13-15"]

HERE = Path(__file__).resolve().parent
PREFIX = "[Island drives] "


def log(message):
    (ue.log if ue else print)(PREFIX + str(message))


def read():
    return json.loads((HERE / "Drives.json").read_text(encoding="utf8"))


def record(book, key):
    data = book["drives"]
    if key not in data:
        raise ValueError(f"Unknown drive {key!r}. Copy its code from Guide/Drive.html.")
    a, b = map(int, key.split("-")[:2])
    length, bridges, indices = data[key]
    coords = book["points_cm"]
    if not len(indices) > 1 or not all(0 <= i < len(coords) for i in indices):
        raise ValueError(f"Bad indices on {key}")
    points = [coords[i] for i in indices]
    if not all(len(p) == 3 and all(map(math.isfinite, p)) for p in points):
        raise ValueError(f"Bad point on {key}")
    ds = [math.dist(i, j) for i, j in zip(points, points[1:])]
    if min(ds) < 1.0 or abs(sum(ds) - length * 100) > 0.51:
        raise ValueError(f"Bad distance on {key}")
    return dict(
        id="Drive_" + key.replace("-", "_"),
        name=book["stops"][a - 1] + " to " + book["stops"][b - 1],
        mode="drive",
        closed=False,
        length_m=length,
        points_cm=points,
        crossings=[book["crossings"][n] for n in bridges],
    )


def add_spline(actor, r):
    library = ue.SubobjectDataBlueprintFunctionLibrary
    system = ue.get_engine_subsystem(ue.SubobjectDataSubsystem)
    roots = system.k2_gather_subobject_data_for_instance(actor)
    params = ue.AddNewSubobjectParams(parent_handle=roots[0], new_class=ue.SplineComponent)
    handle, reason = system.add_new_subobject(params)
    if not library.is_handle_valid(handle):
        raise RuntimeError(str(reason))
    spline = library.get_associated_object(library.get_data(handle))
    if not isinstance(spline, ue.SplineComponent):
        raise RuntimeError("The editor could not add a SplineComponent.")
    space = ue.SplineCoordinateSpace.WORLD
    points = r["points_cm"]
    spline.set_spline_points([ue.Vector(*p) for p in points], space, False)
    for i in range(len(points)):
        spline.set_spline_point_type(i, ue.SplinePointType.LINEAR, False)
    spline.set_closed_loop(False, True)
    spline.update_spline()
    spline.set_collision_profile_name("NoCollision")
    if spline.get_number_of_spline_points() != len(points):
        raise RuntimeError("Unexpected point count on " + r["id"])
    for i, p in enumerate(points):
        q = spline.get_location_at_spline_point(i, space)
        if math.dist(p, [q.x, q.y, q.z]) > 0.5:
            raise RuntimeError(f"{r['id']} point {i} differs from the game path.")
    if abs(spline.get_spline_length() - r["length_m"] * 100) > max(10.0, r["length_m"] * 0.025):
        raise RuntimeError("Length mismatch on " + r["id"])


def run():
    book = read()
    selection = [record(book, k) for k in dict.fromkeys(DRIVES)]
    if not selection:
        raise ValueError("Enter a drive code in DRIVES near the top of the file.")
    if ue is None:
        for key in book["drives"]:
            record(book, key)
        log(f"Checked {len(book['drives'])} drives for {len(book['stops'])} destinations.")
        for r in selection:
            log(f"{r['id']}  {r['name']}  {r['length_m']} m")
        log("Run in Unreal Editor to add these drives.")
        return
    editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    if editor.get_game_world():
        raise RuntimeError("Stop Play before adding editable drives.")
    current = list(actors.get_all_level_actors())
    if not any(
        isinstance(a, ue.PlayerStart) and str(a.get_folder_path()).startswith("Al Maryah/") for a in current
    ):
        raise RuntimeError("Open the level created by Build_AlMaryah.py first.")
    existing = {a.get_actor_label() for a in current}
    pending = []
    for item in selection:
        if item["id"] in existing:
            log("Already present. Keeping " + item["id"])
        else:
            pending.append(item)
    if not pending:
        return
    created = []
    with ue.ScopedEditorTransaction("Add Al Maryah and Al Reem driving lines"):
        try:
            for item in pending:
                label = item["id"]
                actor = actors.spawn_actor_from_class(
                    ue.Actor, ue.Vector(*item["points_cm"][0]), ue.Rotator()
                )
                if not actor:
                    raise RuntimeError("Unable to place " + label)
                created.append(actor)
                actor.set_actor_label(label)
                actor.set_folder_path("Al Maryah/93 Routes/Custom drives")
                actor.set_editor_property("tags", ["IslandRoute", "IslandDrive", label, "drive"])
                add_spline(actor, item)
                log(f"{label}  {item['name']}  {item['length_m']} m")
        except Exception:
            for actor in reversed(created):
                actors.destroy_actor(actor)
            raise
    actors.set_selected_level_actors(created)
    log(f"Added {len(created)} drives. Review the splines and save the level to keep them.")


if __name__ == "__main__" or ue is not None:
    run()
