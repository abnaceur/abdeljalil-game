import unreal as ue
from pathlib import Path
assert ue.get_editor_subsystem(ue.LevelEditorSubsystem).load_level("/Game/AlMaryah/L_AlMaryah")
file=Path(__file__).with_name("Check_AlMaryah.py")
exec(compile(file.read_bytes(),str(file),"exec"),{"__name__":"__main__","__file__":str(file)})
