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

from assets import city, trs, interactive_car, surface_points, DATA
from maryah import COAST, HOME, RAW, ROOT, DESKTOP, WORK, File, json, bc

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
        if name not in ('WatersideDining','WaterGarden') and not contains_xy(coast, *pivot[:2]):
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
        if name in ('Cafe1','Cafe2','Cafe3'):
            # Small festoon lamp immediately under the parasol. Offset it
            # from the shaft so visibility rays reach the seating area.
            for side in (-1,1):
                point = np.array([.266*side,0,2.62])@basis+pivot
                lamps.append((*point,.59,5.32))
        if name=='GardenSeat':
            for side in (-1,1):
                point = np.array([0,1.018*side,.52])@basis+pivot
                lamps.append((*point,.41,2.81))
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
    # Spots under the canopy and the shore-side approach to the cascade.
    for x in (-58., -48., -39., -31.):
        for y in (-27., -11., 0., 11., 27.):
            lamps.append((x, y, 9.2 if x< -44 else 11.6, .7, 15.))
    for y in (-8.,8.):
        for x in (-20.,-11.):
            lamps.append((x,y,12.96,.96,14.))
    for s in (-1,1):
        for x in np.arange(22.,132.,13.):
            for y in (42.,56.):
                lamps.append((x,y*s,14.95,.64,12.3))
        for x in (142,152):
            lamps.append((x,s*5.,14.42,.77,11.6))
    for x,y in ((-73,-354),(45,-354),(51,-479)):
        for s in (-1,1):
            for t in (-1,1):
                for dx in (19,54):
                    lamps.append((x+dx*s,y+36.62*t,16.01,1.53,59.))
    # The same positions also drive normal-dependent glints on polished
    # trim, wet surfaces and passing cars. Mark cooler sports floodlights.
    out=File(WORK/'MaryahLamps.td')
    out.put('4sI',b'TML2',len(lamps))
    out.array(lamps)
    out.close()
    (WORK/'MaryahLamps.td').replace(DATA/'MaryahLamps.td')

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
                    if material in BRUSH or (material=='Hedge' and key in {
                            'SM_AM_FormalGardens','SM_AM_GalleriaAtrium','SM_AM_GalleriaBoulevard',
                            'SM_AM_UpperRoads','SM_AM_RosewoodPodium'}):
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
        bc(out, HOME/f'T_AMI_{name}.png')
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
