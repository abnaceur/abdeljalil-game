"""One uninterrupted take from Al Reem to 42 Abu Dhabi by way of Al Maryah.

Unreal 5.6, with the city open and Play stopped
    Tools > Execute Python Script > Create_Journey.py
Blender 5, from the complete edition
    blender -b --factory-startup --python-exit-code 1 -P Unreal/Create_Journey.py

No existing sequence or Blender file is overwritten. With standard Python
this script verifies the motion and all three sliding entrances.
"""
import importlib.util
from pathlib import Path

OPEN_SEQUENCE = True
spec=importlib.util.spec_from_file_location("route_camera_data",Path(__file__).with_name("Create_SchoolWalk.py"))
writer=importlib.util.module_from_spec(spec)
spec.loader.exec_module(writer)
writer.TAG="Reem_to_42"
writer.OPEN_SEQUENCE=OPEN_SEQUENCE

def plan():
    return writer.plan(journey=True)

def make():
    track,panels,gates=plan()
    try:
        import unreal
    except ImportError:
        unreal=None
    if unreal:
        writer.unreal_sequence(track,panels)
        return
    try:
        import bpy
    except ImportError:
        bpy=None
    if bpy:
        writer.linked_film(track,panels,gates)
    else:
        print("Al Reem to 42",track["frames"],"frames with three pairs of doors and",len(track["chapters"]),"chapters")

if __name__!="route_camera_data":
    make()
