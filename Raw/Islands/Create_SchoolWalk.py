"""Make a continuous take from Al Yamyam Street to the side courtyard.

Unreal 5.6 with the city open and Play stopped
    Tools > Execute Python Script > Create_SchoolWalk.py
Blender, from the top directory of the complete edition
    blender -b --factory-startup --python-exit-code 1 -P Unreal/Create_SchoolWalk.py

Both editors choose a new name if an earlier take exists.
Ordinary Python checks the inputs without writing any file.
"""
import importlib.util
import json
import math
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent
OPEN_SEQUENCE = True
TAG = "Street_to_Courtyard"

def read(name):
    return json.loads((ROOT/name).read_text(encoding="utf-8"))

def plan(journey=False):
    track = read("Journey.json" if journey else "CampusWalkView.json")
    keys = read("JourneyPanels.json" if journey else "CampusWalkPanels.json")
    gates = {e["code"]:e for e in read("Entrances.json")["entries"]}
    required = {"Campus","CampusSide"}
    if journey:
        required.add("Mangrove")
        marks=track["chapters"]
        frames=[m["frame"] for m in marks]
        if track['source']!="ReemTo42" or not frames or frames[0] or frames[-1]>=track["frames"] or frames!=sorted(set(frames)):
            raise ValueError("Expected ordered chapter marks for the continuous cross-city take.")
    if set(keys) != required or len(track["shots"]) != 1 or track["fps"] != 24:
        raise ValueError("Expected one 24 fps take with all its sliding entrances.")
    n = track["frames"]
    shot = track["shots"][0]
    if shot["frame"] or shot["duration_frames"] != n or len(shot["samples"]) != n:
        raise ValueError("The camera path must cover every frame.")
    last = None
    for i, p in enumerate(shot["samples"]):
        if p[0] != i or len(p) != 6 or not all(math.isfinite(v) for v in p):
            raise ValueError("Invalid camera key at frame "+str(i))
        if last and (math.dist(last[1:4],p[1:4]) > (79 if journey else 8) or abs(last[4]-p[4]) > 2.8):
            raise ValueError("Camera discontinuity at frame "+str(i))
        last = p
    doors = []
    for key, series in keys.items():
        gate = gates[key]
        if len(gate["leaves"]) != 2 or series[0] != [0,0] or series[-1][0] != n-1:
            raise ValueError("Incomplete panel animation for "+key)
        if not all(i<j and 0<=a<=1 and 0<=b<=1 for (i,a),(j,b) in zip(series,series[1:])):
            raise ValueError("Invalid glass track for "+key)
        angle = math.radians(gate["yaw"])
        c, s = math.cos(angle), math.sin(angle)
        crossings = 0
        for (i,a),(j,b) in zip(series, series[1:]):
            for f in range(i,j):
                _,x,y,z,yaw,pitch = shot["samples"][f]
                dx,dy = x-gate["origin"][0], y-gate["origin"][1]
                lateral = abs(dx*s-dy*c)
                if abs(dx*c+dy*s) < 63 and lateral < gate["width"]*.5+58:
                    if min(a,b) < 1 or lateral+42.3 >= gate["width"]*.5:
                        raise ValueError("Door clearance at frame "+str(f))
                    crossings += 1
        if crossings<16:
            raise ValueError("Missing doorway crossing for "+key)
        doors.append(dict(door=key,frame=0,duration_frames=n,travel=series))
    return track, dict(shots=doors,frames=n), gates

def unreal_sequence(track,panels):
    module = importlib.util.spec_from_file_location("desk_panels",ROOT/"Create_EntranceWalks.py")
    doors = importlib.util.module_from_spec(module)
    module.loader.exec_module(doors)
    writer = doors.writer
    writer.NAME = "LS_"+TAG
    writer.TAG = "[42 Abu Dhabi] "
    writer.OPEN_SEQUENCE = OPEN_SEQUENCE
    items = doors.actors(panels)
    def add_motion(seq,data):
        doors.add_panels(seq,panels,items)
        if data.get("chapters"):
            import unreal as ue
            ext=ue.MovieSceneSequenceExtensions
            for index,chapter in enumerate(data["chapters"],1):
                m=ue.MovieSceneMarkedFrame()
                m.set_editor_property("frame_number",ue.FrameNumber(chapter["frame"]))
                m.set_editor_property("label","%02d   %s"%(index,chapter["name"]))
                ext.add_marked_frame_to_sequence(seq,m)
            if len(ext.get_marked_frames_from_sequence(seq))!=len(data["chapters"]):
                raise RuntimeError("Incomplete chapter marks.")
    writer.build(track,add_motion)

def linked_film(track,panels,gates):
    import bpy
    from mathutils import Vector
    if not bpy.app.background:
        raise RuntimeError("Run the Blender command in a new background process.")
    sys.path.insert(0,str(ROOT.parent/"Source"))
    import tour
    from desk_film import camera, metres
    bpy.ops.wm.read_factory_settings(use_empty=True)
    prefs=bpy.context.preferences
    prefs.edit.use_global_undo=False
    prefs.edit.keyframe_new_interpolation_type="LINEAR"
    prefs.filepaths.save_version=0
    scene=bpy.context.scene
    trip = track["source"]=="ReemTo42"
    label = "Al Reem to 42 Abu Dhabi" if trip else "Street to courtyard"
    scene.name="Abu Dhabi   |   "+label if trip else "42 Abu Dhabi   |   "+label
    tour.link_world(scene)
    sun=scene.objects["Tour sunlight"]
    sun.animation_data_clear()
    if bpy.data.objects.get("Sun • western light"):
        sun.rotation_euler=bpy.data.objects["Sun • western light"].rotation_euler
    tour.film(scene)
    scene.render.filepath="//../Review/"+TAG+"/frame_"
    scene["Unreal sequence"]="/Game/AlMaryah/LS_"+TAG
    scene["Route"]=track["source"]
    scene["Distance m" if trip else "Walk length m"]=track["length_m"]
    if trip:
        scene["Road length m"]=track["metrics"]["road_m"]
        scene["Road route"]=track["drive"]
    source=next(c for c in scene.collection.children if c.name.startswith("31"))
    leaves=bpy.data.collections.new("31  |  Mangrove Place and 42 sliding entrances" if trip else "31  |  42 Abu Dhabi sliding entrances")
    scene.collection.children.link(leaves)
    remaining={leaf["asset"]:(leaf,anim) for anim in panels["shots"]
               for leaf in gates[anim["door"]]["leaves"]}
    for ob in source.all_objects:
        member=remaining.pop(ob.get("module"),None)
        if not member:
            leaves.objects.link(ob)
            continue
        leaf,anim=member
        panel=ob.copy()
        panel.animation_data_clear()
        leaves.objects.link(panel)
        panel["Door code"]=anim["door"]
        panel["Door side"]=leaf["side"]
        opened,closed=metres(leaf["open"]),metres(leaf["closed"])
        assert (ob.location-opened).length<.002
        for f,value in anim["travel"]:
            panel.location=closed.lerp(opened,value)
            panel.keyframe_insert(data_path="location",frame=f+1)
        panel.animation_data.action.name=anim["door"]+"   /   "+leaf["side"]
        tour.set_interpolation(panel,"LINEAR")
    if remaining:
        raise RuntimeError("Some panels were absent from the master.")
    scene.collection.children.unlink(source)
    group=bpy.data.collections.new("00  |  "+label)
    scene.collection.children.link(group)
    scene.frame_start=1
    scene.frame_end=track["frames"]
    scene.render.fps=track["fps"]
    cam=camera(scene,group,1,track["shots"][0])
    scene.camera=cam
    if trip:
        start=next(iter(scene.timeline_markers))
        for index,chapter in enumerate(track["chapters"],1):
            text="%02d   %s"%(index,chapter["name"])
            if index==1:
                start.name=text
            else:
                scene.timeline_markers.new(text,frame=1+chapter["frame"])
    scene.frame_set(1)
    bpy.context.view_layer.update()
    tour.layout(scene,[])
    brief=bpy.data.texts["START HERE  |  Island tour"]
    brief.name="START HERE  |  "+label
    brief.clear()
    if trip:
        brief.write("AL REEM TO 42 ABU DHABI    /    ONE CONTINUOUS CAMERA\n\n"
                    "Press Spacebar to leave the lobby of Mangrove Place, cross Al Maryah and enter 42 in Mina Zayed.\n"
                    "Collection 00 holds the camera. Collection 31 holds the six moving glass panels.\n"
                    "The timeline markers name the chapters of this single take.\n\n")
        for i,chapter in enumerate(track["chapters"],1):
            brief.write("%02d    Frame %5d    %s\n"%(i,chapter["frame"]+1,chapter["name"]))
        brief.write("\n")
    else:
        brief.write("42 ABU DHABI    /    ONE CONTINUOUS CAMERA\n\n"
                    "Press Spacebar to walk from Al Yamyam Street through reception, the computer hall and the side door.\n"
                    "The camera is in collection 00. The four sliding glass panels are in collection 31.\n")
    brief.write(
        "Numpad 0 selects the camera view. F12 renders a still.\n"
        "Keep this file beside Al_Maryah_ADGM.blend so it can link to the city.\n\n"
        "Game interpretation of the building and its surroundings.\n"
        "Adapted map data © OpenStreetMap contributors, ODbL 1.0\n"
        "https://www.openstreetmap.org/copyright\n"
    )
    brief.cursor_set(0)
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type!="VIEW_3D":continue
            view=area.spaces.active
            view.use_local_camera=False
            region=view.region_3d
            region.view_rotation=cam.rotation_euler.to_quaternion()
            region.view_distance=12.
            region.view_location=cam.location+region.view_rotation@Vector((0,0,-12))
            if screen.name=="Layout":
                region.view_perspective="CAMERA"
    assert sum(ob.type=="MESH" and bool(ob.get("module")) and not ob.hide_render for ob in scene.objects)==31801
    index=1
    target=tour.MASTER.with_name(TAG+".blend")
    while target.exists():
        index+=1
        target=tour.MASTER.with_name(TAG+"_%02d.blend"%index)
    bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True,relative_remap=False)
    print("Saved",target.name,track["frames"],"frames")

def make():
    track,panels,gates=plan()
    try:
        import unreal
    except ImportError:
        unreal=None
    if unreal:
        unreal_sequence(track,panels)
        return
    try:
        import bpy
    except ImportError:
        bpy=None
    if bpy:
        linked_film(track,panels,gates)
    else:
        print("Street to courtyard",track["frames"],"frames with two pairs of doors")

if __name__ != "route_camera_data":
    make()

