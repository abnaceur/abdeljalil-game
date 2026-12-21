"""Match the two polar murals' colour settings before cooking for Linux."""
import unreal as ue
from pathlib import Path

def prepare_murals():
    project=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())).resolve()
    assert project==Path(__file__).resolve().parents[1]
    library=ue.EditorAssetLibrary
    # Both murals use colour samplers. The workshop's Aurora base texture
    # has sRGB disabled, which prevents its Vulkan material from compiling.
    def painted(name):
        tex=library.load_asset('/Game/Islands/Textures/T_EI_'+name+'_BC')
        assert isinstance(tex,ue.Texture2D)
        return tex
    original=painted('Hajar')
    texture=painted('Aurora')
    target=original.get_editor_property('compression_settings')
    assert original.get_editor_property('srgb') and target!=ue.TextureCompressionSettings.TC_NORMALMAP
    changed=False
    for key,value in [('compression_settings',target),('srgb',True)]:
        old=texture.get_editor_property(key)
        ue.log('Tideline Aurora '+key+' '+str(old)+' -> '+str(value))
        if old!=value:
            texture.set_editor_property(key,value)
            changed=True
    if changed:assert library.save_loaded_asset(texture,False)
    assert texture.get_editor_property('srgb') and texture.get_editor_property('compression_settings')==target

if __name__=='__main__':prepare_murals()
