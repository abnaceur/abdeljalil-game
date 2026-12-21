"""Run in the Unreal editor after rebuilding the Waterfront atlas with Tools/world.py."""
from pathlib import Path
import unreal as ue

root=Path(__file__).resolve().parents[1]
for name in ("T_Chart","T_Islands"):
    asset=name
    task=ue.AssetImportTask()
    for name,value in dict(automated=True,async_=False,filename=str(root/'Raw/Interface'/(asset+'.png')),
                           destination_path='/Game/Interface',save=False,replace_existing=True).items():
        task.set_editor_property(name,value)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    chart,=[obj for obj in task.get_objects() if isinstance(obj,ue.Texture2D)]
    assert chart.get_path_name()=='/Game/Interface/'+asset+'.'+asset
    for name,value in dict(compression_settings=ue.TextureCompressionSettings.TC_EDITOR_ICON,srgb=True,
                           never_stream=True,mip_gen_settings=ue.TextureMipGenSettings.TMGS_NO_MIPMAPS,
                           address_x=ue.TextureAddress.TA_CLAMP,address_y=ue.TextureAddress.TA_CLAMP).items():
        chart.set_editor_property(name,value)
    assert ue.EditorAssetLibrary.save_loaded_asset(chart,False)
    ue.log('Island map saved: '+chart.get_path_name())
