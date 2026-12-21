"""Compile source scans, preserving the sRGB albedo and linear DX normal/ARM maps."""
from assets import RAW, DESKTOP, WORK, File
from maryah_bc import bc
import json

HOME = RAW/'Maryah'
SETS = {
    'Granite': ('granite_tile_04','2k'),
    'Pavers': ('large_floor_tiles_02','2k'),
    'Turf': ('grass_ground','2k'),
    'Sandstone': ('sandstone_blocks_08','1k'),
    'Terrazzo': ('terrazzo_tiles','1k'),
    'Concrete': ('concrete_slab_wall','1k'),
    'Bark': ('bark_bluegum','1k'),
    'Palm': ('palm_bark','1k'),
    'Jersey': ('cotton_jersey','1k'),
    'Plaster': ('white_stucco','1k'),
    'Brick': ('pavement_04','1k'),
    'Rubber': ('rubber_tiles','1k'),
}
FOLIAGE = {
    'Sprig': 'tree_small_02_leaves', 'Cluster': 'jacaranda_tree_leaves',
    'Bermuda': 'grass_bermuda_01', 'Petals': 'flower_gazania',
    'Clover': 'shrub_sorrel_01', 'Foliage': 'shrub_04',
    'Leaves': 'island_tree_01_leaves'
}


def sources():
    maps = {k:[f'{base}_{suffix}_{resolution}.jpg' for suffix in ('diff', 'nor_dx', 'arm')]
            for k, (base, resolution) in SETS.items()}
    maps.update({k:[f'{base}_{suffix}_1k.jpg' for suffix in ('diff', 'alpha')]
                 for k, base in FOLIAGE.items()})
    maps["Lettering"] = ["T_AMI_Lettering.png"]
    return maps


def build():
    maps = sources()
    out = File(WORK/'MaryahMaps.td')
    out.put('4sI', b'TMX1', len(maps))
    for key, paths in maps.items():
        out.name(key)
        out.put('I', len(paths))
        for i, path in enumerate(paths):
            bc(out, HOME/'Textures'/path, srgb=i==0)
    out.close()
    (WORK/'MaryahMaps.td').replace(DESKTOP/'MaryahMaps.td')
    (HOME/'Maps.json').write_text(json.dumps(maps, indent=2)+'\n')


if __name__ == '__main__':
    build()
