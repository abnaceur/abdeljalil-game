"""Geometry authoring helpers for the Al Maryah street block.

Metres in game axes. The two builds read the same positions, winding, UVs
and finish values. Use extra UV channels on static meshes so paint gradients
survive the FBX importer's colour management and material sorting.
"""
import json
import math
from collections import defaultdict
from functools import lru_cache
from pathlib import Path

import numpy as np
from PIL import Image

from assets import DESKTOP, RAW, WORK, File, indexed_mesh, pack_image

ROOT = RAW / 'Boulevard'
TEX = ROOT / 'Textures'
SCANS = {
    'Asphalt': ('clean_asphalt', '2k'),
    'Repairs': ('asphalt_02', '2k'),
    'Paving': ('concrete_pavement', '2k'),
    'Stone': ('marble_01', '1k'),
    'Walnut': ('black_walnut_veneer_02', '1k'),
}
MATERIALS = ['Solid', *SCANS, 'Signs', 'Glazing', 'Leaves', 'Marking', 'Fronds', 'Banners']
# (draw distance, casts into the shadow maps)
LAYERS = {'Deck': (490, False), 'Arcade': (390, True),
          'Garden': (240, True), 'Detail': (146, True)}
X, Y, Z = np.eye(3)
FLOOR = 10.14
START, END = 29., 229.
BAYS = 5
BASE = np.array([136., START, 10.])
TAU = 2 * math.pi

@lru_cache(maxsize=None)
def rgb(code):
    return np.array(list(bytes.fromhex(code)), dtype=float) / 255.

def finish(col, rough=.59, metal=0., glow=0., occlusion=1., pool=0.):
    """Colour, lamp radiance, roughness, metal, sky visibility and warm light."""
    color = rgb(col) if isinstance(col, str) else col
    return (*color, math.sqrt(glow / 4.), rough, metal, occlusion, pool)

def tint(s, scale):
    return (*(np.asarray(s[:3]) * scale), *s[3:])

def unit(v):
    return v / max(1.e-10, np.linalg.norm(v))

def scanned(name):
    key, size = SCANS[name]
    return [TEX / f'{key}_{suffix}_{size}.jpg' for suffix in ('diff', 'nor_dx', 'arm')]

FOLIAGE = [TEX / ('shrub_01_'+name+'_1k.jpg') for name in ('diff','alpha')]

def pack_textures():
    bank = File(WORK / 'BoulevardMaps.td')
    bank.put('4sI', b'TBM1', len(MATERIALS))
    for name in MATERIALS:
        bank.name(name)
        files = FOLIAGE if name=='Leaves' else scanned(name) if name in SCANS else [TEX / 'T_MB_Signs.png'] if name == 'Signs' else []
        bank.put('I', len(files))
        for path in files:
            with Image.open(path) as source:
                # Keep full resolution on the surfaces closest to the camera.
                limit = 2048 if name=='Signs' or (name in ('Asphalt','Paving') and 'arm' not in path.stem) else 1024
                pack_image(bank, source, limit=limit)
    bank.close()
    (WORK / 'BoulevardMaps.td').replace(DESKTOP / 'BoulevardMaps.td')


class Block:
    def __init__(self):
        self.parts = defaultdict(lambda: [[], []])
        self.layer = 'Deck'
        self.tile = 0
        self.crown = None

    def start(self, layer, y):
        self.tile = max(0, min(BAYS - 1, int((y - START) // 40)))
        self.layer = layer

    def geom(self, points, normals, coords, finishes, triangles, material='Solid'):
        if self.crown is not None and material=='Solid':
            # UV0 stores the wind amplitude and a phase shared by all triangles
            # meeting at this point, including two sides of a folded leaflet.
            material='Fronds'
            def wind(p):
                v=p-self.crown
                return (min(.145,.0086*float(v.dot(v))),p[0]*.032+p[1]*.012+p[2]*.028)
            coords=[wind(p) for p in points]
        verts, faces = self.parts[self.tile, self.layer, material]
        base = len(verts)
        verts.extend((*p, *n, *uv, *style) for p, n, uv, style in zip(points, normals, coords, finishes, strict=True))
        faces.extend((base + i, base + j, base + k) for i, j, k in triangles)

    def quad(self, a, b, c, d, style, material='Solid', uv=None, colors=None, n=None):
        """First two edges give tangent and bitangent, in increasing UV order."""
        if n is None:
            n = unit(np.cross(np.subtract(b, a), np.subtract(d, a)))
        if uv is None:
            uv = ((0, 0), (1, 0), (1, 1), (0, 1))
        self.geom((a, b, c, d), [n]*4, uv, colors if colors is not None else [style]*4,
                  ((2, 1, 0), (3, 2, 0)), material)

    def panel(self, p, width, height, style, material='Solid', repeat=1., uv=None):
        # Centred panel, directed span vectors. Face normal follows width x height.
        p = np.asarray(p)
        u, v = width*.5, height*.5
        if uv is None and material != 'Solid':
            tu, tv = np.linalg.norm(width)/repeat, np.linalg.norm(height)/repeat
            uv = ((0, 0), (tu, 0), (tu, tv), (0, tv))
        self.quad(p-u-v, p+u-v, p+u+v, p-u+v, style, material, uv, n=unit(np.cross(u, v)))

    def box(self, p, size, style, material='Solid', repeat=1., axes=None):
        p = np.asarray(p)
        a, b, c = axes if axes is not None else (X, Y, Z)
        dx, dy, dz = size
        x, y, z = a*(dx*.5), b*(dy*.5), c*(dz*.5)
        for w, h, off, n, u, v in ((x,y,z,c,dx,dy), (y,z,x,a,dy,dz), (x,z,-y,-b,dx,dz)):
            uv = ((0,v/repeat), (u/repeat,v/repeat), (u/repeat,0), (0,0))
            for side in (-1,1):
                q = p + off*side
                l = w*side
                self.quad(q-l-h, q+l-h, q+l+h, q-l+h, style, material, uv, n=n*side)

    def beam(self, a, b, width, depth, style, material='Solid'):
        a, b = np.asarray(a), np.asarray(b)
        f = unit(b-a)
        r = unit(np.cross(Z if abs(f[2]) < .99 else X, f))
        self.box((a+b)*.5, (np.linalg.norm(b-a), width, depth), style, material, axes=(f, r, np.cross(f,r)))

    def turn(self, p, profile, style, sides=12, axes=None, caps=True, squash=1.):
        """Turn a radius / height profile around the local up axis."""
        p = np.asarray(p)
        x,y,z = axes if axes is not None else (X,Y,Z)
        angle = np.arange(sides+1) * (TAU/sides)
        radial = np.outer(np.cos(angle), x) + np.outer(np.sin(angle)*squash, y)
        norm = np.outer(np.cos(angle), x) + np.outer(np.sin(angle)/squash, y)
        f = np.arange(sides+1) / sides
        for j, ((ra, ha), (rb, hb)) in enumerate(zip(profile, profile[1:])):
            a = p+z*ha+radial*ra
            b = p+z*hb+radial*rb
            n = norm*(hb-ha) - z*(rb-ra)
            n /= np.linalg.norm(n, axis=1)[:,None]
            k = sides+1
            tri = [(i+k+1, i+1, i) for i in range(sides)] + [(i+k,i+k+1,i) for i in range(sides)]
            self.geom(np.vstack([a,b]), np.vstack([n,n]), [(s,t) for t in (0,1) for s in f],
                      [style]*(2*k), tri)
        if caps:
            for (r, h), sign in ((profile[0],-1), (profile[-1],1)):
                pts = p+z*h+radial[:-1]*r
                inds = [(i+1,i,0) if sign>0 else (0,i,i+1) for i in range(1,sides-1)]
                self.geom(pts, [z*sign]*sides, np.column_stack([np.cos(angle), np.sin(angle)])[:-1],
                          [style]*sides, inds)

    def tube(self, a, b, r, style, sides=10, top=None, caps=True):
        a,b = np.asarray(a),np.asarray(b)
        v = b-a
        z = unit(v)
        x = unit(np.cross(Z if abs(z[2]) < .99 else Y, z))
        self.turn(a, [(r,0),(r if top is None else top,np.linalg.norm(v))], style,
                  sides, (x,np.cross(z,x),z), caps)

    def write(self):
        # One packet per 40 m and detail tier, one draw per visible material.
        # The OpenGL and Unreal coordinate origins are identical.
        bank = File(WORK / 'Boulevard.td')
        bank.put('4sI', b'TMB1', len(LAYERS)*BAYS)
        info, arrays, tris, vertices = {}, {}, 0, 0
        for tile in range(BAYS):
            pivot = BASE + [0, tile*40+20, 0]
            for layer, (dist, cast) in LAYERS.items():
                name = f'SM_MB_{layer}_{tile}'
                slots = [m for m in MATERIALS if (tile,layer,m) in self.parts]
                assert slots, name
                chunks = []
                for m in slots:
                    verts, faces = self.parts[tile,layer,m]
                    data, f = np.asarray(verts, dtype='f'), np.asarray(faces, dtype='i')
                    data[:, :3] -= pivot
                    # Quantise the shared finish values identically in both engines.
                    data[:, 8:] = np.rint(np.clip(data[:, 8:], 0, 1)*255)/255
                    assert np.isfinite(data).all()
                    assert np.min(np.linalg.norm(data[:,3:6],axis=1)) > .98
                    pos = data[:,:3][f]
                    a, b, c = pos[:,0], pos[:,1], pos[:,2]
                    cross = np.cross(b-a,c-a)
                    assert (np.linalg.norm(cross,axis=1)>1e-8).all(), (name,m,'degenerate triangle')
                    assert (np.sum(cross*data[f[:,0],3:6],axis=1)<1.e-6).all(), (name,m,'winding')
                    chunks.append((m,data,f))
                low = np.min([d[:,:3].min(0) for _,d,_ in chunks],0)
                high = np.max([d[:,:3].max(0) for _,d,_ in chunks],0)
                assert (low+pivot >= [114,START-.01,9.97]).all() and (high+pivot <= [163,END+.01,26]).all(), (name,low+pivot,high+pivot)
                bank.name(name)
                bank.put('10fII',*pivot,*low,*high,dist,cast,len(slots))
                info[name] = dict(pivot=pivot.tolist(), bounds=[low.tolist(),high.tolist()],
                                  slots=slots, triangles=sum(len(f) for _,d,f in chunks))
                for m,d,f in chunks:
                    bank.put('I', MATERIALS.index(m))
                    indexed_mesh(bank,d[:,:3],d[:,3:6],d[:,6:8],f)
                    bank.array(np.rint(d[:,8:]*255),'u1')
                    arrays[name+'_'+m] = d
                    arrays[name+'_'+m+'_i'] = f
                    tris += len(f)
                    vertices += len(d)
        bank.close()
        maps = {m:[p.name for p in scanned(m)] for m in SCANS}
        maps.update(Signs=['T_MB_Signs.png'],Leaves=[p.name for p in FOLIAGE])
        probes = ['T_MB_Day.png','T_MB_Night.png']
        meta = dict(meshes=info, materials=MATERIALS, maps=maps,
                    textures=[p for bank in maps.values() for p in bank]+probes,
                    vehicle_materials=['Fleet','Collection','Windows'])
        (ROOT/'Block.json').write_text(json.dumps(meta,indent=2)+'\n')
        np.savez(WORK/'maryah.npz', **arrays)
        (WORK / 'Boulevard.td').replace(DESKTOP / 'Boulevard.td')
        print(f'Al Maryah Blvd   {len(info):,} sections, {vertices:,} vertices, {tris:,} triangles')
