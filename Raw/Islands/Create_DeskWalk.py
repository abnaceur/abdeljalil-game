"""Make a walk from the 42 street entrance to any of 252 game workstations.

In the Unreal 5.6 editor open L_AlMaryah, stop Play, choose a DESK below,
then run this Python file. The saved sequence has a continuous walking
camera, a seated cut, and separately keyed left and right entrance panels.
Set WATERFRONT_DESK in the environment to override DESK.

For Blender, run the same script in a new background session.
blender -b --factory-startup --python-exit-code 1 -P Unreal/Create_DeskWalk.py -- --desk 42

Ordinary Python will check the shot and door transforms without building
any editor assets. Pass --all to check all the walks.
"""
from pathlib import Path
import bisect
import importlib.util
import json
import math
import os
import sys

DESK = 42
OPEN_SEQUENCE = True
FPS = 24
ROOT = Path(__file__).resolve().parent
DATA = json.loads((ROOT / "Workstations.json").read_text(encoding="utf8"))
GATE = next(q for q in json.loads((ROOT / "Entrances.json").read_text(encoding="utf8"))["entries"]
            if q["code"] == "Campus")
GUIDE = (ROOT.parent / "Guide" / "Viewer" / "deskData.js").read_text(encoding="utf8")
# Parse the generated data as JSON. No JavaScript evaluation is needed.
ROUTES = json.loads(GUIDE.split("=",1)[1].strip().removesuffix(";"))
if len(DATA["desks"]) != 252 or ROUTES["origin"] != DATA["origin"] or ROUTES["heading"] != DATA["heading"]:
    raise ValueError("Check the identity of the workstation register and the guide.")


def limit(t):
    return min(max(t, 0.), 1.)


def smooth(t):
    k = limit(t)
    return k * k * (3 - 2 * k)


def evaluate(station):
    """Use the collision-tested centreline and baked local view directions."""
    if not 1 <= station <= len(DATA["desks"]):
        raise ValueError("Choose a game desk from 1 to 252.")
    p, q = DATA["desks"][station-1], ROUTES["desks"][station-1]
    if (p["id"] != station or q["id"] != station or p["points"] != q["points"]
            or p["aisle"]["viewer"] != q["aisle"] or p["camera"]["viewer"] != q["camera"]):
        raise ValueError("The workstation tables disagree for desk %03d." % station)
    points = p["points"]
    turns = q["bearings"]
    distances = [0.]
    for a,b in zip(points, points[1:]):
        distances.append(distances[-1] + math.dist(a, b))
    total = distances[-1]
    if abs(total - p["distance"]) > .001 or len(turns) < 2:
        raise ValueError("Missing bearings or incorrect distance.")
    x0, y0, z = DATA["origin"]
    c, s = math.cos(DATA["heading"]), math.sin(DATA["heading"])
    last = p["aisle"]

    def camera(d):
        i = min(len(points)-2, bisect.bisect_right(distances,d)-1)
        u = limit((d - distances[i]) / (distances[i+1] - distances[i]))
        x,y = [a+(b-a)*u for a,b in zip(points[i],points[i+1])]
        k = d / total * (len(turns) - 1)
        j = min(int(k), len(turns)-2)
        yaw = -(turns[j] + (turns[j+1]-turns[j])*(k-j)) * .001
        pitch = math.degrees(.07)
        pitch += (last["pitch_deg"] - pitch) * smooth(1. - (total-d)/3.)
        return [(x0+s*x+c*y)*100, -(y0-c*x+s*y)*100, z*100, yaw, pitch]

    # A short acceleration on the pavement, a constant walk and a smooth stop
    # in the aisle. At the cut we move directly into the seated camera.
    speed = 1.65
    ramp = 1.
    # The last ten metres of a few aisles need a slower approach to turn
    # past a post. Ease from normal walking pace over two nominal metres.
    pace = float(q.get("pace",1.))
    if not .55 <= pace <= 1 or total <= 10:
        raise ValueError("Bad arrival timing")
    travel_distance = total + 9.*(1./pace-1.)
    duration = travel_distance / speed + ramp
    n = math.ceil(duration*FPS)
    length = n + FPS
    seated = 3 * FPS
    samples = []
    keys = []
    progress = hold = 0.
    alpha = math.radians(GATE["yaw"])
    crossing = 0
    peak_step = 0.
    for f in range(length+1):
        t = min(f/n,1.) * duration
        if t < ramp:
            d = speed*t*t/(2*ramp)
        elif duration - t < ramp:
            d = travel_distance-speed*(duration-t)**2/(2*ramp)
        else:
            d = speed*(t-ramp*.5)
        u = max(0.,d-total+10.)
        if pace < 1.:
            d = min(total,d-(1.-pace)*(u*u*.25 if u<2. else u-1.))
        values = camera(d)
        if samples:
            peak_step = max(peak_step, math.dist(values[:3],samples[-1][1:4]))
        samples.append([f, *values])
        dx,dy = values[0]-GATE["origin"][0], values[1]-GATE["origin"][1]
        along = abs(dx*math.cos(alpha) + dy*math.sin(alpha))
        across = abs(dx*math.sin(alpha) - dy*math.cos(alpha))
        inside = along < 458 and across < GATE["width"]*.5 + 58
        if inside:
            hold = f/FPS + 1.55
        progress = limit(progress + (1.74 if inside or f/FPS < hold else -1.11)/FPS)
        if inside:
            progress = max(progress, limit((438.-along)/310.))
        opened = smooth(progress)
        keys.append([f,opened])
        if along < 63:
            if opened < 1. or across+42.3 >= GATE["width"]*.5:
                raise ValueError("Panel timing or clearance at frame "+str(f))
            crossing += 1
    if crossing < 10 or peak_step > 6.88 or keys[-1][1] or not all(math.isfinite(v) for row in samples for v in row):
        raise ValueError("Invalid entrance transit or camera steps")
    end = samples[-1]
    if math.dist(end[1:4],last["unreal_cm"]) > 1.2 or abs(math.remainder(end[4]-last["yaw_deg"],360)) > .001:
        raise ValueError("Check the arrival position for "+p["code"])
    # Keep keys on the last closed and first open frames and on every
    # frame of motion. Long stationary intervals stay editable.
    travel = [item for j,item in enumerate(keys) if not 0 < j < len(keys)-1 or
              item[1] != keys[j-1][1] or item[1] != keys[j+1][1]]
    seat = p["camera"]
    pose = [*seat["unreal_cm"], seat["yaw_deg"], seat["pitch_deg"]]
    return dict(fps=FPS, frames=length+seated, first_frame=0, desk=station, code=p["code"], distance_m=total,
                open_crossing_frames=crossing,max_frame_step_cm=peak_step, shots=[
        dict(frame=0,duration_frames=length,title="42 Abu Dhabi   /   Desk %03d"%station,
             kind="Walk",horizontal_fov=last["horizontal_fov"],samples=samples,door="Campus",travel=travel),
        dict(frame=length,duration_frames=seated,title="Seated view   /   "+p["code"],
             kind="Interior",horizontal_fov=seat["horizontal_fov"],samples=[[0,*pose],[seated,*pose]])])


def unreal_sequence(timeline):
    spec = importlib.util.spec_from_file_location("desk_panels", ROOT/"Create_EntranceWalks.py")
    doors = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(doors)
    writer = doors.writer
    writer.NAME = "LS_Desk_%03d" % timeline["desk"]
    writer.TAG = "[42 Abu Dhabi] "
    writer.OPEN_SEQUENCE = OPEN_SEQUENCE
    moving = dict(timeline, shots=timeline["shots"][:1])
    items = doors.actors(moving)
    writer.build(timeline, lambda seq, data: doors.add_panels(seq, moving, items))


def make():
    import argparse
    try:
        import unreal
    except ImportError:
        unreal = None
    try:
        import bpy
    except ImportError:
        bpy = None
    desk = int(os.environ.get("WATERFRONT_DESK", DESK))
    if unreal is None:
        args = sys.argv[1:] if bpy is None else (sys.argv[sys.argv.index("--")+1:] if "--" in sys.argv else [])
        cli = argparse.ArgumentParser(description=__doc__)
        cli.add_argument("--desk",type=int,default=desk)
        cli.add_argument("--all",action="store_true",help="Check the complete route register without writing scenes")
        opts = cli.parse_args(args)
        desk = opts.desk
        if opts.all:
            count = keys = frames = 0
            for k in range(1,253):
                doc = evaluate(k)
                count += 1
                frames += doc["frames"]
                keys += len(doc["shots"][0]["travel"])
            print("Validated",count,"desk sequences,",frames,"frames and",keys,"door movement samples")
            return
    doc = evaluate(desk)
    if unreal is not None:
        unreal_sequence(doc)
    elif bpy is not None:
        sys.path.insert(0,str(ROOT.parent/"Source"))
        from desk_film import build
        build(doc,GATE)
    else:
        print(doc["code"],doc["frames"],"frames at",FPS,"fps ·",round(doc["distance_m"],2),"metres")


if __name__ != "desk_walk_data":
    make()
