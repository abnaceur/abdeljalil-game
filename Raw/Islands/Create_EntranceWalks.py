"""Create 13 continuous entrance walks with independent sliding panels.

In Unreal 5.6 use Sequencer Scripting with L_AlMaryah open and Play stopped.
Outside Unreal this script validates the camera data and 26 panel movements.
Each camera starts on the exterior approach and ends in the public interior.
"""
from pathlib import Path
import importlib.util
import json
import math


ROOT = Path(__file__).resolve().parent
OPEN_SEQUENCE = True
NAME = "LS_EntranceWalks"
ENTRIES = json.loads((ROOT / "Entrances.json").read_text(encoding="utf-8"))
GATES = {entry["code"]:entry for entry in ENTRIES["entries"]}
VISITS = {visit["code"]:visit for visit in ENTRIES["visits"]}
spec = importlib.util.spec_from_file_location("entrance_camera_writer", ROOT / "Create_IslandTour.py")
writer = importlib.util.module_from_spec(spec)
spec.loader.exec_module(writer)
ue = writer.ue


def read_track():
    data = json.loads((ROOT / "EntranceCameraPath.json").read_text(encoding="utf-8"))
    if (data["fps"], data["frames"], data["first_frame"], len(data["shots"])) != (24, 3744, 0, 13):
        raise ValueError("Expecting 13 walks of 12 seconds each.")
    if {s["door"] for s in data["shots"]} != set(GATES):
        raise ValueError("The camera path and entrance controller lists must match.")
    for i, shot in enumerate(data["shots"]):
        key = shot["door"]
        entry = GATES[key]
        if (shot["frame"], shot["duration_frames"]) != (288*i, 288):
            raise ValueError("Unexpected frame range in " + key)
        if not 5 < shot["horizontal_fov"] < 155 or shot["kind"]!="Walk":
            raise ValueError("Unexpected field of view or camera kind in " + key)
        if not all(VISITS[shot[k]]["place"] == entry["place"] for k in ("start", "subject")):
            raise ValueError("Unknown visit for " + key)
        if len(entry["leaves"])!=2:
            raise ValueError("Paired door expected for " + key)
        for samples, n in ((shot["samples"],6), (shot["travel"],2)):
            if not all(len(p)==n and isinstance(p[0],int) and all(math.isfinite(v) for v in p) for p in samples):
                raise ValueError("Invalid key in " + key)
            if [row[0] for row in samples] != list(range(0,289,3)):
                raise ValueError("Unexpected key spacing in " + key)
        angle = math.radians(entry["yaw"])
        at = []
        for sample, (_, opened) in zip(shot["samples"], shot["travel"]):
            x, y, z = [sample[n+1]-v for n,v in enumerate(entry["origin"])]
            along = x*math.cos(angle)+y*math.sin(angle)
            if not 0<=opened<=1 or abs(z-165)>.05:
                raise ValueError("Out of range in " + key)
            if abs(along)<63:
                if opened!=1:
                    raise ValueError("Panel is in the path at " + key)
                at.append(sample[0])
        if len(at)<5:
            raise ValueError("Walk misses the sill of " + key)
    return data


def panel_keys(shot, leaf, total=3744):
    for i, u in shot["travel"]:
        yield shot["frame"]+i, [a+(b-a)*u for a,b in zip(leaf["closed"],leaf["open"])]
    end = shot["frame"] + shot["duration_frames"] + 1
    if end < total:
        yield end, leaf["closed"]


def actors(data):
    items = ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors()
    by_name = {item.get_actor_label():item for item in items}
    selected = {}
    for shot in data["shots"]:
        driver = by_name.get("Door_"+shot["door"])
        if driver is None:
            raise RuntimeError("Load L_AlMaryah with automatic doors enabled.")
        for leaf in GATES[shot["door"]]["leaves"]:
            item = driver.get_editor_property(leaf["side"].title()+"Panel")
            sm = item.get_editor_property("static_mesh_component").get_editor_property("static_mesh")
            if not sm or sm.get_name()!=leaf["asset"]:
                raise RuntimeError("Check the mesh reference for " + leaf["asset"])
            pos = item.get_actor_location()
            if math.dist((pos.x,pos.y,pos.z),leaf["open"])>.5:
                raise RuntimeError("Restore the open position of " + leaf["asset"] + " before creating a sequence.")
            selected[leaf["asset"]]=item
    if len(selected)!=2*len(data["shots"]):
        raise RuntimeError("Expected two independent glass panels per doorway.")
    return selected


def add_panels(sequence, timeline, items):
    sec = ue.MovieSceneSectionExtensions
    seq = ue.MovieSceneSequenceExtensions
    for shot in timeline["shots"]:
        for leaf in GATES[shot["door"]]["leaves"]:
            actor = items[leaf["asset"]]
            binding = seq.add_possessable(sequence, actor)
            if not binding or not binding.is_valid():
                raise RuntimeError("Could not bind " + leaf["asset"])
            binding.set_display_name("Panel   " + leaf["asset"])
            tr = binding.add_track(ue.MovieScene3DTransformTrack)
            section = tr.add_section()
            sec.set_range(section,0,timeline["frames"])
            channels = list(sec.get_channels_by_type(section, ue.MovieSceneScriptingDoubleChannel))
            if len(channels)<9:
                raise RuntimeError("Missing transform channels")
            r, s = actor.get_actor_rotation(), actor.get_actor_scale3d()
            for ch, val in zip(channels, [*leaf["closed"],r.roll,r.pitch,r.yaw,s.x,s.y,s.z]):
                ch.set_default(val)
            for frame, xyz in panel_keys(shot,leaf,timeline["frames"]):
                for c, value in zip(channels[:3],xyz):
                    c.add_key(ue.FrameNumber(frame), value, interpolation=ue.MovieSceneKeyInterpolation.LINEAR)


def run():
    track = read_track()
    writer.NAME = NAME
    writer.TAG = "[Entrance walks] "
    writer.OPEN_SEQUENCE = OPEN_SEQUENCE
    writer.log("Checked 13 entrance walks, 3,744 frames and 26 movable panels.")
    if ue is not None:
        items = actors(track)
        writer.build(track, lambda seq, data:add_panels(seq,data,items))


if __name__ != "desk_panels":
    run()
