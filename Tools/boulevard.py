"""Build the five Al Maryah sections for both games. See Docs/Boulevard.md."""
import sys

from boulevard_mesh import Block, pack_textures
from boulevard_ground import ground, PALMS
from boulevard_arcade import shop, SHOPS, skybridge, garage, gantry
from boulevard_garden import landscape
from boulevard_palms import palms
from boulevard_furniture import furniture
from boulevard_signs import lettering

def build():
    b = Block()
    ground(b)
    for idx in range(len(SHOPS)):
        shop(b,idx)
    landscape(b)
    palms(b,PALMS)
    skybridge(b)
    garage(b)
    gantry(b)
    furniture(b)
    b.write()

if __name__=='__main__':
    if '--geometry-only' not in sys.argv:
        lettering()
        pack_textures()
    build()
