"""Save the usage flag for surfaces that appear on repeated props before cooking.

In the game project open L_AlMaryah and stop Play before running this script.
Only the materials used on InstancedStaticMeshComponents are eligible.
A second run verifies the same set. The project builder also sets these flags
at creation time. In a commandlet, pass -CheckIslandMaterials for read-only use.
"""
from pathlib import Path
from collections import Counter
import json
import unreal as ue

def run():
    setting="used_with_instanced_static_meshes"
    lib=ue.EditorAssetLibrary
    cmd=ue.SystemLibrary.get_command_line().lower()
    check_only="-checkislandmaterials" in cmd
    headless="-run=pythonscript" in cmd
    editor=ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
    if editor.get_game_world():
        raise RuntimeError("Stop Play before checking the materials.")
    path="/Game/AlMaryah"
    level=path+"/L_AlMaryah"
    base=path+"/Materials/"
    # Capture the state on disk in a fresh commandlet before registration
    # of ISM components can set any flags automatically in memory.
    surfaces={}
    prior={}
    for name in lib.list_assets(base,recursive=False):
        mat=lib.load_asset(name)
        if isinstance(mat,ue.Material) and mat.get_name().startswith("M_AM_"):
            surfaces[mat.get_name()]=mat
            prior[mat.get_name()]=bool(mat.get_editor_property(setting))
    if not surfaces:raise RuntimeError("No game materials")
    if editor.get_editor_world().get_path_name().split('.')[0]!=level:
        if not headless or not ue.get_editor_subsystem(ue.LevelEditorSubsystem).load_level(level):
            raise RuntimeError("Open the saved L_AlMaryah level first.")
    used=Counter()
    groups=instances=0
    meshes=set()
    for actor in ue.get_editor_subsystem(ue.EditorActorSubsystem).get_all_level_actors():
        if not str(actor.get_folder_path()).startswith("Al Maryah/"):continue
        for comp in actor.get_components_by_class(ue.InstancedStaticMeshComponent):
            mesh=comp.get_editor_property("static_mesh")
            if not mesh or not mesh.get_name().startswith("SM_AM_"):continue
            groups+=1
            instances+=comp.get_instance_count()
            meshes.add(mesh.get_name())
            for slot in range(comp.get_num_materials()):
                item=comp.get_material(slot)
                if not item or item.get_name() not in surfaces:
                    raise RuntimeError("Missing material on "+mesh.get_name())
                used[item.get_name()]+=1
    if not used:raise RuntimeError("No repeated props found on this level.")
    missing=sorted(k for k in used if not prior[k])
    if check_only and missing:raise RuntimeError("Unsaved usage flags on "+str(missing))
    changed=[]
    for key in sorted(used):
        mat=surfaces[key]
        if key in missing or not headless and not check_only:
            mat.set_editor_property(setting,True)
            ue.MaterialEditingLibrary.recompile_material(mat)
            if not lib.save_loaded_asset(mat,False):
                raise RuntimeError("Could not save "+key)
            changed.append(key)
        if not mat.get_editor_property(setting):
            raise RuntimeError("Usage flag missing on "+key)
    info=dict(policy=setting,checked=len(surfaces),groups=groups,instances=instances,mesh_types=len(meshes),
        referenced_materials=len(used),saved=changed,assignments=dict(sorted(used.items())),read_only=check_only)
    print('Island material check '+json.dumps(info,sort_keys=True))
    if headless:
        dest=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())).resolve().parent
        report=dest/("ReopenedMaterials.json" if check_only else "PreparedMaterials.json")
        report.write_text(json.dumps(info,sort_keys=True,indent=2)+"\n",encoding="utf-8")

run()

