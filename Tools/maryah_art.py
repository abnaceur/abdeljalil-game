"""Regenerate the shared mesh library, FBX inputs and placement manifest."""
from maryah_mesh import Library
from maryah_trees import trees
from maryah_gardens import gardens
from maryah_water import garden_water
from maryah_furniture import fixtures
from maryah_cafe import cafes
from maryah_active import active_park
from maryah_windows import windows


def build():
    site = Library()
    trees(site)
    gardens(site)
    garden_water(site)
    fixtures(site)
    cafes(site)
    active_park(site)
    windows(site)
    site.write()


if __name__ == '__main__':
    build()
