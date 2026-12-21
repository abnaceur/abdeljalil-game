"""Build the 42 Abu Dhabi Level Sequence in the same level as the island tour.

Use Unreal 5.6 with Sequencer Scripting enabled. Running outside the Editor
checks CampusCameraPath.json without changing any project files.
"""
from pathlib import Path
import importlib.util
import json
import math

ROOT = Path(__file__).resolve().parent
OPEN_SEQUENCE = True
NAME = "LS_Campus42"


def read_track():
    data = json.loads((ROOT / "CampusCameraPath.json").read_text(encoding="utf-8"))
    if (data["fps"], data["frames"], data["first_frame"], len(data["shots"])) != (24, 3456, 0, 24):
        raise ValueError("The campus edit should last 144 seconds at 24 fps.")
    names = set()
    for index, shot in enumerate(data["shots"]):
        label = shot["title"]
        if not label or label in names or shot.get("route"):
            raise ValueError("Unexpected title or route in camera " + str(index + 1))
        names.add(label)
        if (shot["frame"], shot["duration_frames"]) != (144 * index, 144):
            raise ValueError("Unexpected cut point in " + label)
        if not 5 < shot["horizontal_fov"] < 155:
            raise ValueError("Unexpected field of view in " + label)
        samples = shot["samples"]
        if not all(len(p) == 6 and isinstance(p[0], int) and all(math.isfinite(x) for x in p) for p in samples):
            raise ValueError("Malformed camera key in " + label)
        if [p[0] for p in samples] != list(range(0, 145, 3)):
            raise ValueError("Missing or misplaced camera key in " + label)
    return data


def run():
    track = read_track()
    spec = importlib.util.spec_from_file_location("campus_camera_writer", ROOT / "Create_IslandTour.py")
    writer = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(writer)
    writer.NAME = NAME
    writer.TAG = "[42 Abu Dhabi] "
    writer.OPEN_SEQUENCE = OPEN_SEQUENCE
    writer.log("Validated 24 campus shots and 3,456 frames at 24 fps.")
    if writer.ue is not None:
        writer.build(track)


run()
