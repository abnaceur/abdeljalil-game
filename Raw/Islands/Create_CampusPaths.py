"""Add floor-level splines for 42 Abu Dhabi in the supplied Blender or Unreal scene.

Choose any room code or game desk number below. With the city open use
Blender's Text Editor or Tools > Execute Python Script in Unreal. The script
adds editable curves in memory. Inspect them and save to keep the changes.
Outside an editor, --json FILE exports the full set for another gameplay tool.
"""
from pathlib import Path
import json
import math
import sys

WALKS = ["C4", "C6", "C9", "042"]
# Use ["Rooms"] for all 14 destinations. "042" and "A02-06" are equivalent.
# To make another version, rename the corresponding existing curve or actor.
GROUP = "95 Campus paths"
PREFIX = "CampusWalk_"


def base():
    try:
        import bpy
        text = getattr(bpy.context.space_data, "text", None)
        if text and text.filepath and Path(text.filepath).name == "Create_CampusPaths.py":
            return Path(bpy.path.abspath(text.filepath)).resolve().parent
    except ImportError:
        pass
    return Path(__file__).resolve().parent


def routes():
    u = base()
    s = (u.parent/"Guide/Viewer/schoolPaths.js").read_text(encoding="utf8")
    plan = json.loads(s.split("=", 1)[1].strip(" ;\n"))
    seats = json.loads((u/"Workstations.json").read_text(encoding="utf8"))
    if plan["origin"] != seats["origin"] or plan["heading"] != seats["heading"]:
        raise ValueError("The campus and desk tables use different origin points.")
    x0, y0, z0 = plan["origin"]
    s, c = math.sin(plan["heading"]), math.cos(plan["heading"])

    def world(pair):
        x, y = pair
        return [round(100*(x0+x*s+y*c), 4), round(-100*(y0-x*c+y*s), 4), round(100*(z0-1.65), 4)]

    start = plan["charts"][0]["points"][0]
    out = {}
    for q in [*plan["charts"][1:], *seats["desks"]]:
        on_desk = "bank" in q
        code = "%03d" % q["id"] if on_desk else q["code"]
        label = "Desk " + code + " · " + q["code"] if on_desk else q["name"]
        pts = [world(p) for p in q["points"]]
        if len(pts) < 2 or q["points"][0] != start or code in out:
            raise ValueError("Unexpected approach at " + code)
        length = sum(math.dist(a, b) for a, b in zip(pts, pts[1:]))/100
        if not 1 < length < 120 or abs(length-q["distance"]) > .051:
            raise ValueError("Check the path length for " + code)
        if on_desk:
            yaw = q["aisle"]["yaw_deg"]
            if math.dist(q["aisle"]["unreal_cm"][:2], pts[-1][:2]) > .1:
                raise ValueError("Aisle view moved for " + code)
        else:
            a, b = pts[-1], world(q["look"])
            yaw = math.degrees(math.atan2(b[1]-a[1], b[0]-a[0]))
        name = PREFIX + ("Desk_" if on_desk else "") + code
        out[code] = dict(id=name, name=label, code=code, station=q["code"] if on_desk else "",
                         points_cm=pts, length_m=round(length, 5), arrival_yaw_deg=round(yaw, 5),
                         view="../Guide/Explore.html#" + ("desk-" if on_desk else "school-") + code)
    if len(out) != 266:
        raise ValueError("Expected 14 room approaches and 252 desks.")
    return out


def selected(data, names):
    out = {}
    alias = {q["station"]: code for code, q in data.items() if q["station"]}
    for item in names:
        key = str(item).strip().upper()
        if key in ("ALL", "ROOMS"):
            out.update({code:q for code,q in data.items() if key == "ALL" or not q["station"]})
            continue
        key = alias.get(key, key.zfill(3) if key.isdigit() else key)
        if key not in data:
            raise ValueError("Choose a target from C2 to CQ on the floor plan or a desk from 001 to 252. Received " + key)
        out[key] = data[key]
    if not out:
        raise ValueError("Set WALKS to one or more room codes or desk numbers.")
    return list(out.values())


def blender(records):
    import bpy
    from mathutils import Vector
    sc = bpy.context.scene
    if not any(ob.get("module") == "SM_AM_CampusStation" for ob in sc.objects):
        raise RuntimeError("Open the Al_Maryah_ADGM master before adding campus paths.")
    items = [q for q in records if q["id"] not in sc.objects]
    if not items:
        return []
    folder = bpy.data.collections.new(GROUP)
    sc.collection.children.link(folder)
    created, curves = [], []
    try:
        for q in items:
            data = bpy.data.curves.new(q["id"], 'CURVE')
            curves.append(data)
            data.dimensions = '3D'
            data.bevel_depth = 0
            spline = data.splines.new('POLY')
            pts = [(x*.01, -y*.01, z*.01) for x,y,z in q["points_cm"]]
            spline.points.add(len(pts)-1)
            base_pt = Vector(pts[0])
            for p, xyz in zip(spline.points,pts):
                p.co = (*[u-t for u,t in zip(xyz,pts[0])], 1)
            ob = bpy.data.objects.new(q["id"], data)
            folder.objects.link(ob)
            ob.location = base_pt
            ob.hide_render = True
            ob.show_in_front = True
            ob.color = (.93, .62, .20, 1) if q["station"] else (.08, .71, .57, 1)
            ob["Campus target"] = q["name"]
            ob["Distance m"] = q["length_m"]
            ob["Arrival yaw Unreal"] = q["arrival_yaw_deg"]
            ob["Target ID"] = q["code"]
            created.append(ob)
        bpy.context.view_layer.update()
    except Exception:
        for ob in created:
            bpy.data.objects.remove(ob,do_unlink=True)
        for curve in curves:
            bpy.data.curves.remove(curve)
        bpy.data.collections.remove(folder)
        raise
    return created


def engine(records):
    import unreal as ue
    editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    if editor.get_game_world():
        raise RuntimeError("Stop Play and open the saved map.")
    world = editor.get_editor_world()
    if world is None or not str(world.get_path_name()).startswith("/Game/AlMaryah/L_AlMaryah."):
        raise RuntimeError("Open /Game/AlMaryah/L_AlMaryah to place the campus paths.")
    already = {a.get_actor_label() for a in actors.get_all_level_actors()}
    todo = [q for q in records if q["id"] not in already]
    if not todo:
        return []
    lib = ue.SubobjectDataBlueprintFunctionLibrary
    subsystem = ue.get_engine_subsystem(ue.SubobjectDataSubsystem)
    space = ue.SplineCoordinateSpace.WORLD
    created = []
    with ue.ScopedEditorTransaction("Place walking lines at 42 Abu Dhabi"):
        try:
            for q in todo:
                label = q["id"]
                pts = q["points_cm"]
                ob = actors.spawn_actor_from_class(ue.Actor, ue.Vector(*pts[0]), ue.Rotator())
                if not ob:
                    raise RuntimeError("Could not add " + label)
                created.append(ob)
                ob.set_actor_label(label)
                ob.set_folder_path("Al Maryah/" + GROUP + ("/Desks" if q["station"] else "/Rooms"))
                ob.set_editor_property("tags", ["IslandRoute","CampusPath",label,"walk"])
                parent = subsystem.k2_gather_subobject_data_for_instance(ob)[0]
                params = ue.AddNewSubobjectParams(parent_handle=parent,new_class=ue.SplineComponent)
                handle, reason = subsystem.add_new_subobject(params)
                if not lib.is_handle_valid(handle):
                    raise RuntimeError(str(reason))
                spline = lib.get_associated_object(lib.get_data(handle))
                spline.set_spline_points([ue.Vector(*p) for p in pts],space,False)
                for i in range(len(pts)):
                    spline.set_spline_point_type(i,ue.SplinePointType.LINEAR,False)
                spline.set_closed_loop(False,True)
                spline.set_collision_profile_name("NoCollision")
                spline.update_spline()
                if spline.get_number_of_spline_points()!=len(pts):
                    raise RuntimeError("Incomplete spline " + label)
                if abs(spline.get_spline_length() - q["length_m"]*100) > .5:
                    raise RuntimeError("Check spline length at " + label)
                for i,p in enumerate(pts):
                    actual = spline.get_location_at_spline_point(i,space)
                    if math.dist(p,[actual.x,actual.y,actual.z]) > .1:
                        raise RuntimeError("A point shifted on " + label)
        except Exception:
            for ob in reversed(created):
                actors.destroy_actor(ob)
            raise
    actors.set_selected_level_actors(created)
    return created


def main():
    data = routes()
    try:
        import bpy
    except ImportError:
        try:
            import unreal
        except ImportError:
            import argparse
            parser = argparse.ArgumentParser(description=__doc__)
            parser.add_argument("--json", type=Path)
            parser.add_argument("codes", nargs="*", default=["All"])
            a = parser.parse_args()
            records = selected(data,a.codes or ["All"])
            if a.json:
                doc = dict(units="Unreal centimetres at floor height. World axes, positive yaw clockwise.",
                           scope="Virtual approaches in the game. The route ends in a standing position.",
                           attribution="Map data © OpenStreetMap contributors, ODbL 1.0.",routes=records)
                with a.json.open("x",encoding="utf-8") as f:
                    json.dump(doc,f,ensure_ascii=False,separators=(',',':'))
                    f.write('\n')
            print("Verified",len(records),"approaches and",sum(len(q['points_cm']) for q in records),"points.")
            return
        write=engine
    else:
        write=blender
    chosen = selected(data,WALKS)
    results = write(chosen)
    print("Campus paths",len(results),"added,",len(chosen)-len(results),"already present. Inspect the curves and save to keep them.")
    return results


if __name__ == "__main__":
    main()

