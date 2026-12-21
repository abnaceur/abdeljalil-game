"""Keep the island sign art legible on the first frames after jumps between distant places.

The six small image sets keep the colour and glow channels in memory.
They keep their original mip chains for texture filtering. Large surface
textures and distant buildings still use the normal streaming policy.

Run in the editor with Play stopped to inspect the imported images.
Use -ApplyIslandSigns in a separate commandlet copy to apply the policy.
"""
from pathlib import Path
import json

SETS=("EntryPrint","MinaSigns","PortType","ReemSigns","Wayfinding","CampusVideo")
IMAGES=tuple("T_AM_"+base+"_"+suffix for base in SETS for suffix in ("BC","E"))

def is_sign(name):
    return Path(name).stem in IMAGES

def main():
    try:
        import unreal as ue
    except ImportError:
        print(len(IMAGES),"sign and campus screen images")
        return
    flags=ue.SystemLibrary.get_command_line().lower()
    headless="-run=pythonscript" in flags
    apply=headless and "-applyislandsigns" in flags
    if ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_game_world():
        raise RuntimeError("Stop Play first.")
    lib=ue.EditorAssetLibrary
    changed=[]
    atlas={}
    for stem in IMAGES:
        asset="/Game/AlMaryah/Textures/"+stem
        obj=lib.load_asset(asset)
        if not obj or not isinstance(obj,ue.Texture2D):
            raise ValueError("Expected a Texture2D at "+asset)
        if not obj.get_editor_property("never_stream"):
            if not apply:raise ValueError("Enable Never Stream on "+asset)
            obj.modify()
            obj.set_editor_property("never_stream",True)
            if not lib.save_loaded_asset(obj,False):
                raise RuntimeError("Could not save "+asset)
            changed.append(stem)
        if not obj.get_editor_property("never_stream"):
            raise ValueError("Unexpected residency policy "+asset)
        if obj.get_editor_property("mip_gen_settings")==ue.TextureMipGenSettings.TMGS_NO_MIPMAPS:
            raise ValueError("Retain distance filtering on "+asset)
        value=dict(never_stream=True,filtering=True,
            width=obj.blueprint_get_size_x(),height=obj.blueprint_get_size_y())
        if value['width']!=2048 or value['height'] not in (2048,4096):
            raise ValueError("Unexpected atlas resolution "+str(value))
        atlas[asset]=value
    print("Waterfront signs",len(atlas),"checked",len(changed),"updated")
    if headless:
        top=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())).resolve().parent
        path=top/("SignsUpdated.json" if apply else "SignsChecked.json")
        path.write_text(json.dumps(dict(atlas=atlas,updated=changed),indent=2)+"\n",encoding="utf-8")

if __name__!="island_signs":main()
