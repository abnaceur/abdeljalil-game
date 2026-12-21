"""Balance the 82 ceiling lights with the Unreal daylight rig.

The packed Blender master retains its Cycles lighting. World.json records its
nominal power estimates. Use the emitting surface in square metres when
building the game lights. No automatic exposure override is needed.

Execute this script in Unreal Editor with the game map open and Play stopped
to check the fixtures. The level builder applies the same calculation. A
headless commandlet must pass -ApplyIslandRooms to update a clean game copy.
"""
import json
import math
from pathlib import Path

HERE=Path(__file__).resolve().parent
LEVEL="/Game/AlMaryah/L_AlMaryah"
# Project-specific output per unit of emitter area, calibrated for the
# movable light rig with an afternoon sun intensity of 11.5.
OUTPUT_PER_M2=4.0

def room_lumens(item):
    area_m2=item["width"]*item["length"]/10000.
    return round(area_m2*OUTPUT_PER_M2,3)

def main():
    fixtures=json.loads((HERE/"World.json").read_text(encoding="utf-8"))["interior_lights"]
    if len(fixtures)!=82 or len({q["name"]for q in fixtures})!=82:
        raise ValueError("The supplied rig contains 82 named rectangular sources.")
    powers=[room_lumens(q)for q in fixtures]
    if not all(math.isfinite(p) and p>0 for p in powers):
        raise ValueError("Review the size of each emitter.")
    try:
        import unreal as ue
    except ImportError:
        print("Ceiling lights",len(fixtures),"total game lumens",round(sum(powers),3))
        return
    flags=ue.SystemLibrary.get_command_line().lower()
    headless="-run=pythonscript" in flags
    apply=headless and "-applyislandrooms" in flags
    environment=ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
    levels=ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    if environment.get_game_world():raise RuntimeError("Stop Play first.")
    if headless and not levels.load_level(LEVEL):
        raise RuntimeError("Could not open the game map.")
    world=environment.get_editor_world()
    if not world or world.get_path_name().split(".",1)[0]!=LEVEL:
        raise RuntimeError("Open L_AlMaryah before checking the game lights.")
    all_actors=ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors()
    actors={a.get_actor_label():a for a in all_actors}
    items=[]
    for rec,wanted in zip(fixtures,powers):
        a=actors.get(rec["name"])
        c=a.get_component_by_class(ue.RectLightComponent) if a else None
        if c is None:raise RuntimeError("Missing ceiling light "+rec["name"])
        at=a.get_actor_location()
        if math.dist((at.x,at.y,at.z),rec["position"])>.4:
            raise RuntimeError("Light moved "+rec["name"])
        if c.get_editor_property("intensity_units")!=ue.LightUnits.LUMENS:
            raise RuntimeError("Intensity unit changed "+rec["name"])
        for key,spec in (("source_width","length"),("source_height","width"),("attenuation_radius","radius")):
            if abs(c.get_editor_property(key)-rec[spec])>.05:raise RuntimeError("Emitter shape changed "+rec["name"])
        before=c.get_editor_property("intensity")
        items.append((rec,a,c,wanted,before))
    changed=[]
    for rec,a,c,wanted,before in items:
        if abs(before-wanted)<.015:continue
        if not apply:raise RuntimeError("Review "+rec["name"]+" intensity "+str(before)+" expected "+str(wanted))
        a.modify()
        c.modify()
        c.set_intensity(wanted)
        if abs(c.get_editor_property("intensity")-wanted)>.015:
            raise RuntimeError("Cannot set "+rec["name"])
        changed.append(rec["name"])
    if changed and not levels.save_current_level():
        raise RuntimeError("The modified game level could not be saved.")
    output=dict(level=LEVEL,output_per_m2=OUTPUT_PER_M2,count=len(items),
        updated=len(changed),actors=len(all_actors),power=[dict(name=r["name"],game_lumens=w) for r,a,c,w,b in items])
    print("Waterfront room lighting",len(items),"rectangular lights checked,",len(changed),"updated")
    if headless:
        directory=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())).resolve().parent
        (directory/("RoomSave.json" if apply else "RoomCheck.json")).write_text(
            json.dumps(output,ensure_ascii=False,indent=2)+"\n",encoding="utf-8")

if __name__!="room_profile":main()
