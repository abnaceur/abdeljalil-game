"""Regenerate the shared mesh library, FBX inputs and placement manifest."""
from maryah_mesh import Library
from maryah_trees import trees
from maryah_gardens import gardens
from maryah_water import garden_water


def build():
    site = Library()
    trees(site)
    gardens(site)
    garden_water(site)
    site.write()


if __name__ == '__main__':
    build()
