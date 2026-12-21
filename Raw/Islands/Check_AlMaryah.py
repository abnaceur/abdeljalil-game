"""Read-only check of the Al Maryah, Al Reem and Mina Zayed level in Unreal Editor 5.6.
Use Tools > Execute Python Script after importing and reopening the level.
The report goes to the Output Log. This script makes no project changes.
"""

from pathlib import Path
from collections import defaultdict, Counter
import json, math

try:
    import unreal as ue
except ImportError:
    ue = None

HERE = Path(__file__).resolve().parent
TAG = "[Island check] "
CHECK_ROAD_SUPPORT = True
SAMPLE_EVERY_CM = 800.0


def log(message):
    (ue.log if ue else print)(TAG + str(message))


def xyz(v):
    return (v.x, v.y, v.z)


def angle_error(a, b):
    return abs((a - b + 180.0) % 360.0 - 180.0)


def as_record(transform):
    return dict(
        position=xyz(transform.translation), yaw=transform.rotation.rotator().yaw, scale=xyz(transform.scale3d)
    )


def grid(p):
    return tuple(math.floor(v / 40) for v in p)


def differences(expected, actual):
    # Instances are saved in local cells. Use world positions and match
    # unordered copies inside each asset type, including coincident origins.
    bins = defaultdict(list)
    for item in actual:
        bins[grid(item["position"])].append(item)
    missing = inaccurate = 0
    max_distance = 0.0
    for item in expected:
        p = item["position"]
        gx, gy, gz = grid(p)
        key = (gx, gy, gz)
        candidates = bins[key]
        if not candidates or not any(math.dist(p, q["position"]) <= 1.0 for q in candidates):
            c = []
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    for dz in (-1, 0, 1):
                        c.extend(bins.get((gx + dx, gy + dy, gz + dz), []))
            candidates = c
        if not candidates:
            missing += 1
            continue

        def score(q):
            return (
                math.dist(p, q["position"])
                + angle_error(q["yaw"], item["yaw"])
                + math.dist(item["scale"], q["scale"])
            )

        partner = min(candidates, key=score)
        bins[grid(partner["position"])].remove(partner)
        delta = math.dist(p, partner["position"])
        max_distance = max(max_distance, delta)
        if (
            delta > 1.0
            or math.dist(partner["scale"], item["scale"]) > 0.003
            or angle_error(partner["yaw"], item["yaw"]) > 0.12
        ):
            inaccurate += 1
    return missing, sum(map(len, bins.values())), inaccurate, max_distance


def probe_points(track):
    # Keep the endpoints and sample the interior at a uniform spacing.
    pts = track["points_cm"]
    end = pts[1:] + (pts[0:1] if track["closed"] else [])
    cursor = 0.0
    for a, b in zip(pts, end):
        length = math.dist(a, b)
        if length <= 0.0001:
            continue
        while cursor < length:
            yield tuple(x + (y - x) * cursor / length for x, y in zip(a, b))
            cursor += SAMPLE_EVERY_CM
        cursor -= length
    if not track["closed"]:
        yield pts[-1]


def validate():
    if ue is None:
        log("Run this script in Unreal Editor with the generated level open.")
        return
    editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
    if editor.get_game_world():
        raise RuntimeError("End Play before checking the saved level.")
    world = editor.get_editor_world()
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors()
    manager = ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem) or ue.get_default_object(ue.StaticMeshEditorSubsystem)
    data = json.loads((HERE / "World.json").read_text(encoding="utf-8"))
    routes = json.loads((HERE / "Routes.json").read_text(encoding="utf-8"))["routes"]
    lod_path = HERE / "LODs/Levels.json"
    lods = json.loads(lod_path.read_text(encoding="utf-8"))["assets"] if lod_path.exists() else {}
    landmarks = {}
    catalogue = HERE / "Landmarks.json"
    if catalogue.is_file():
        for place in json.loads(catalogue.read_text(encoding="utf-8"))["places"]:
            landmarks.update(dict.fromkeys(place["meshes"], place["tag"]))
    issues, notes = [], []
    expected = defaultdict(list)
    for p in data["placements"]:
        expected[p["asset"]].append(p)
    found = defaultdict(list)
    meshes = {}
    by_label = {}
    types = Counter()
    for actor in actors:
        if not str(actor.get_folder_path()).startswith("Al Maryah/"):
            continue
        label = actor.get_actor_label()
        if label in by_label:
            issues.append("Duplicate actor label " + label)
        by_label[label] = actor
        comp = actor.get_component_by_class(ue.StaticMeshComponent)
        if not comp:
            continue
        mesh = comp.get_editor_property("static_mesh")
        if not mesh:
            continue
        key = mesh.get_name()
        if key not in expected:
            # Lights and camera icons can have helper meshes in the editor.
            if key.startswith("SM_AM_"):
                issues.append("Unregistered mesh " + key)
            continue
        if key in landmarks:
            tags = {str(tag) for tag in actor.get_editor_property("tags")}
            if not {"IslandLandmark", landmarks[key]}.issubset(tags):
                issues.append(f"Missing landmark tags on {label}. Expected IslandLandmark and {landmarks[key]}")
            else:
                types["landmarks"] += 1
        meshes[key] = mesh
        if isinstance(comp, ue.InstancedStaticMeshComponent):
            types["groups"] += 1
            for i in range(comp.get_instance_count()):
                found[key].append(as_record(comp.get_instance_transform(i, True)))
        else:
            types["singles"] += 1
            found[key].append(as_record(comp.get_world_transform()))
    if landmarks:
        log(f"Verified {types['landmarks']}/{len(landmarks)} individual landmark actors")
    if not found:
        raise RuntimeError("No island meshes in this level. Open the level created by Build_AlMaryah.py.")
    skyline = any(data["assets"][key]["group"] == "17" for key in found)
    total = 0
    max_error = 0.0
    levels = 0
    for name, record in data["assets"].items():
        if not skyline and record["group"] == "17":
            continue
        total += len(expected[name])
        mesh = meshes.get(name)
        if not mesh:
            issues.append("Missing mesh " + name)
            continue
        missing, extra, bad, error = differences(expected[name], found[name])
        max_error = max(max_error, error)
        if missing or extra or bad:
            issues.append(f"{name} has {missing} missing, {extra} extra and {bad} changed transforms")
        count = manager.get_convex_collision_count(mesh)
        if count != record["hulls"] and record["hulls"]:
            notes.append(f"Check collision on {name}. Expected {record['hulls']} simple shapes, found {count}")
        slots = mesh.get_editor_property("static_materials")
        actual = [slot.get_editor_property("material_interface") for slot in slots]
        if Counter(m.get_name() if m else "" for m in actual) != Counter(record["slots"]):
            issues.append("Material assignment " + name)
        if name in lods and manager.get_lod_count(mesh) == len(lods[name]["levels"]) + 1:
            levels += 1

    def supported(pos, up, down):
        x, y, z = pos
        hit = ue.SystemLibrary.line_trace_single(
            world,
            ue.Vector(x, y, z + up),
            ue.Vector(x, y, z - down),
            ue.TraceTypeQuery.TRACE_TYPE_QUERY1,
            False,
            [],
            ue.DrawDebugTrace.NONE,
        )
        return hit is not None

    def clear_space(position):
        x,y,z=position
        # Use a radius of 32 cm and the height of the visitor. Lift the first test
        # just above the surface and stay clear of decorative sills.
        hit=ue.SystemLibrary.capsule_trace_single(
            world,ue.Vector(x,y,z+1),ue.Vector(x,y,z+2),32.0,90.0,
            ue.TraceTypeQuery.TRACE_TYPE_QUERY1,False,[],ue.DrawDebugTrace.NONE,True)
        return hit is None

    visit_file=HERE / "Entrances.json"
    automatic=0
    passed=0
    leaves=0
    if visit_file.exists():
        doc=json.loads(visit_file.read_text(encoding="utf-8"))
        pairs=doc["entries"]
        for gate in pairs:
            label="Door_"+gate["code"]
            driver=by_label.get(label)
            if driver:
                automatic+=1
                if math.dist(xyz(driver.get_actor_location()),gate["origin"])>.4:
                    issues.append("Door origin "+label)
                if driver.get_class().get_name()!="BP_SlidingEntrance_C":
                    issues.append("Unexpected door driver "+label)
                for leaf in gate["leaves"]:
                    side=leaf["side"].title()
                    ref=driver.get_editor_property(side+"Panel")
                    if ref is None:issues.append("Missing "+label+" "+side);continue
                    comp=ref.get_component_by_class(ue.StaticMeshComponent)
                    if not comp or not comp.get_editor_property("static_mesh") or comp.get_editor_property("static_mesh").get_name()!=leaf["asset"]:
                        issues.append("Unexpected panel "+label+" "+side)
                        continue
                    if comp.get_editor_property("mobility")!=ue.ComponentMobility.MOVABLE:
                        issues.append("Immovable panel "+label+" "+side)
                    if comp.get_collision_enabled()!=ue.CollisionEnabled.NO_COLLISION:
                        issues.append("Blocking slider "+label+" "+side)
                    if math.dist(xyz(ref.get_actor_location()),leaf["open"])>.5:
                        issues.append("Initial opening "+label+" "+side)
                    for state in ("open","closed"):
                        target=driver.get_editor_property(side+state.title())
                        if math.dist(xyz(target),leaf[state])>.2:
                            issues.append("Changed "+state+" point on "+label+" "+side)
                    leaves+=1
            x,y,z=gate["origin"]
            if not supported((x,y,z),50,71) or not clear_space([x,y,z+102]):
                issues.append("Door threshold "+label)
        if automatic and automatic!=len(pairs):issues.append("Incomplete automatic doors")
        for visit in doc.get("visits",[]):
            p=visit["position"]
            if not supported(p,0,180) or not clear_space(p):
                issues.append("Visitor camera support or clearance "+visit["code"])
            else:passed+=1
        log(f"{automatic} automatic doors, {leaves} sliding panels, {passed} visitor locations")
    fixtures=data.get("interior_lights",[])
    rooms=0
    for rec in fixtures:
        a=by_label.get(rec["name"])
        if a and a.get_component_by_class(ue.RectLightComponent):
            rooms+=1
            if math.dist(xyz(a.get_actor_location()),rec["position"])>.4:issues.append("Moved light "+rec["name"])
    if rooms and rooms!=len(fixtures):issues.append("Incomplete room lighting")
    active, grounded = [], 0
    for start in data["starts"]:
        actor = by_label.get(start["label"])
        if not actor:
            issues.append("Missing start " + start["label"])
            continue
        if isinstance(actor, ue.PlayerStart):
            active.append(start["label"])
        if math.dist(xyz(actor.get_actor_location()), start["position"]) > 0.5:
            issues.append("Moved start " + start["label"])
        if angle_error(actor.get_actor_rotation().yaw, start["yaw"]) > 0.12:
            issues.append("Start direction changed " + start["label"])
        if not clear_space(start["position"]):issues.append("Obstructed start "+start["label"])
        if supported(start["position"], 0, 180):
            grounded += 1
        else:
            issues.append("No ground hit at " + start["label"])
    if len(active) != 1:
        issues.append("Expected one active PlayerStart")
    spline_count = 0
    for route in routes:
        name = "Route_" + route["id"]
        if name not in by_label:
            continue
        spline = by_label[name].get_component_by_class(ue.SplineComponent)
        if not spline or spline.get_number_of_spline_points() != len(route["points_cm"]):
            issues.append("Missing or changed spline " + name)
            continue
        spline_count += 1
        if spline.is_closed_loop() != route["closed"]:
            issues.append("Loop setting changed " + name)
        for i, expected_pos in enumerate(route["points_cm"]):
            point = spline.get_location_at_spline_point(i, ue.SplineCoordinateSpace.WORLD)
            if math.dist(xyz(point), expected_pos) > 0.5:
                issues.append(f"{name} first changed point {i}")
                break
    traces={}
    if CHECK_ROAD_SUPPORT:
        for route in routes:
            points = list(probe_points(route))
            gaps = [list(map(round, p)) for p in points if not supported(p, 50, 70)]
            traces[route["id"]]=dict(points=len(points),misses=len(gaps))
            log(f"{route['id']} ground traces hit {len(points) - len(gaps)}/{len(points)} surfaces")
            if gaps:
                issues.append(f"{route['id']} has {len(gaps)} missed ground traces. First point {gaps[0]}")
    cameras = sum(c["name"] in by_label for c in data["cameras"])
    if cameras and cameras != len(data["cameras"]):
        issues.append("Incomplete camera set")
    if spline_count and spline_count != len(routes):
        issues.append("Incomplete route set")
    log(
        f"{sum(map(len, found.values()))}/{total} mesh placements, {types['groups']} instance groups, "
        f"{types['singles']} single actors. Maximum location difference {max_error:.3f} cm."
    )
    log(
        f"PlayerStart {active}, {grounded}/{len(data['starts'])} ground hits. "
        f"{cameras} cameras, {spline_count} route splines, {levels} custom LOD sets. Skyline {skyline}."
    )
    if lods and not levels:
        notes.append("Custom LODs are absent. Check IMPORT_LODS and the import log.")
    if not cameras:
        notes.append("No cameras found. Check MAKE_CAMERAS.")
    if routes and not spline_count:
        notes.append("No route splines found. Check MAKE_ROUTES and the import log.")
    for item in notes[:25]:
        ue.log_warning(TAG + item)
    for item in issues[:40]:
        ue.log_error(TAG + item)
    log("REPORT "+json.dumps(dict(engine=ue.SystemLibrary.get_engine_version(),assets=len(meshes),
        placements=sum(map(len,found.values())),max_location_error_cm=round(max_error,5),
        groups=types["groups"],single_actors=types["singles"],landmarks=types["landmarks"],
        convex_shapes=sum(manager.get_convex_collision_count(m) for m in meshes.values()),
        doors=automatic,panels=leaves,visits=passed,ceiling_lights=rooms,player=active,starts=grounded,
        cameras=cameras,routes=spline_count,ground_checks=traces,lod_sets=levels,skyline=skyline,
        issues=issues,notes=notes),separators=(",",":")))
    log(f"Finished with {len(issues)} issues and {len(notes)} review notes.")
    if issues:
        raise RuntimeError("Check the island validation messages in the Output Log.")


if __name__ == "__main__" or ue is not None:
    validate()
