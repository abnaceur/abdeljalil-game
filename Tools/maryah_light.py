"""Static transfer input for the two public levels at Al Maryah.

Ray tests use the original coordinate frame, including FBX pivots, the actual
lamp offsets, and the boulevard renewal. Moving actors and opening doors do
not enter the bake. Their contact and sunlight are evaluated in both games.
"""
from collections import defaultdict
import struct
import subprocess
import sys
from shapely import Polygon, contains_xy
import numpy as np

from assets import city, trs, interactive_car, surface_points
from maryah import COAST, HOME, RAW, ROOT, DESKTOP, WORK, File, Image, json, pack_image

BRUSH = {'Twigs', 'Lagoon', 'Waterwall', 'Pool', 'ClearPane', 'DisplayGlass',
         'SmokedPane', 'BlackNet'}
DT = np.dtype([('xyz', '<f4', (3, 3)), ('reflectance', '<f4')])


def collect():
    chart = json.loads((RAW/'Islands/World.json').read_bytes())
    coast = Polygon(COAST).buffer(9)
    lamps = []
    objects = defaultdict(list)
    glb = city()
    for p in chart['placements']:
        key = p['asset']
        if interactive_car(key) or 'Slider' in key:
            continue
        basis, pivot = trs(p)
        name = key.removeprefix('SM_AM_')
        if name.startswith(('Outer', 'Reem', 'Gulf')):
            continue
        if not contains_xy(coast, *pivot[:2]):
            lo, hi = np.asarray(chart['assets'][key]['bounds_m'])
            if not contains_xy(coast, *((lo+hi)*[.5, -.5, .5]@basis+pivot)[:2]):
                continue
        # All lamps participate in the bake, even when the runtime light
        # manager has disabled distant, low-priority sources.
        if name in ('RoadLantern', 'QuayLamp', 'Marker'):
            local, power, radius = {
                'RoadLantern': ((0, -2.32, 9.397), .90, 24.1),
                'QuayLamp': ((.223, -.027, 4.97), .86, 13.4),
                'Marker': ((0, 0, .79), .39, 2.84)
            }[name]
            lamps.append((*((np.array(local)@basis)+pivot), power, radius*p['scale'][0]))
        objects[key].append(p)
    for light in chart['interior_lights']:
        pos = np.array(light['position'])*.01
        if contains_xy(coast, *pos[:2]):
            pos[2] -= .6
            lamps.append((*pos, .81, max(13., .014*light['radius'])))
    # Lights behind the glazing, front steps and promenade dining areas.
    for x in (-36., -25., -14.):
        for y in (-14., 14.):
            lamps.append((x, y, 10.5, .72, 17))
    for y in (-29, 29):
        for x in np.arange(32., 124., 15.):
            lamps.append((x, y, 16., .65, 13.))
    for y in (-9, 9):
        for x in np.arange(164., 279., 12.):
            lamps.append((x, y, 15., .65, 14.))

    with (WORK/'maryah-scene.bin').open('wb') as out:
        out.write(struct.pack('<II', len(lamps), 0))
        out.write(np.asarray(lamps, '<f4').tobytes())
        count = 0

        def add(tri, response):
            nonlocal count
            a = np.empty(len(tri), DT)
            a['xyz'] = tri
            a['reflectance'] = response
            out.write(a.tobytes())
            count += len(a)

        for mesh in glb.g['meshes']:
            for p in objects[mesh['name']]:
                for material, tri in surface_points(glb, mesh, p):
                    if material in BRUSH:
                        continue
                    mat = chart['materials']['M_AM_'+material]
                    value = np.dot([.2126, .7152, .0722], mat['linear'])
                    rho = np.clip(value*(1-.55*mat['metallic']), .08, .65)
                    add(tri, rho)
        block = json.loads((RAW/'Boulevard/Block.json').read_bytes())
        with np.load(WORK/'maryah.npz') as arrays:
            for key, meta in block['meshes'].items():
                for slot in meta['slots']:
                    if slot in ('Glazing', 'Leaves', 'Marking') or '_Deck_' in key:
                        continue
                    sub = key+'_'+slot
                    a = arrays[sub]
                    idx = arrays[sub+'_i']
                    add((a[:, :3]+meta['pivot'])[idx], np.clip(a[idx[:, 0], 8:11].mean(1)**2, .08, .6))
        out.seek(4)
        out.write(struct.pack('<I', count))
        print(f'Static scene  {len(lamps):,} lights, {count:,} triangles', flush=True)


def package():
    out = File(WORK/'MaryahLight.td')
    out.write(b'TML1')
    for name in ('Access', 'Transfer'):
        with Image.open(HOME/f'T_AMI_{name}.png') as image:
            assert image.size == (4096, 4096)
            pack_image(out, image, 0)
    out.close()
    (WORK/'MaryahLight.td').replace(DESKTOP/'MaryahLight.td')


if __name__ == '__main__':
    if '--pack' not in sys.argv:
        if '--reuse' not in sys.argv:
            collect()
        if '--collect' in sys.argv:
            sys.exit()
        subprocess.run(['make', '.work/maryah-light'], check=True, cwd=ROOT)
        subprocess.run([WORK/'maryah-light'], check=True, cwd=ROOT)
    package()
