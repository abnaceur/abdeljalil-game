"""Instanced Al Maryah art in metres. The same pivots, UVs and surface values
are consumed by both runtimes. No changes to the source island or grid."""
from collections import defaultdict
import json
import math
import random

import numpy as np
from shapely import Polygon, contains_xy

from assets import RAW, DATA, DESKTOP, WORK, File, indexed_mesh, trs
from boulevard_mesh import Block, X, Y, Z, TAU, rgb, tint, finish, unit
from boulevard_palms import compass
from maryah import HOME, COAST


def point(a):
    return [float(round(x, 5)) for x in a]


class Piece(Block):
    """A mesh at a local pivot. The parent supplies the common shaped primitives."""
    def __init__(self):
        super().__init__()
        self.layer = 'Art'

    def branch(self, knots, radii, style, sides=7, material='Solid', repeat=1.22):
        """Joined taper with an uninterrupted bark UV. Transport the previous
        section's span along the centreline to avoid a twist at joints."""
        p = np.asarray(knots)
        vertex, uv, norms, shades, faces = [], [], [], [], []
        distance, along, axis = 0., 0., None
        angles = np.arange(sides+1) * TAU/sides
        for j, (a, r) in enumerate(zip(p, radii, strict=True)):
            if j:
                distance += np.linalg.norm(a-p[j-1])
            if j and j+1 < len(p):
                f = unit(unit(a-p[j-1])+unit(p[j+1]-a))
            else:
                f = unit(p[1]-a if not j else a-p[j-1])
            if axis is None:
                axis = unit(np.cross(Z if abs(f[2]) < .97 else X, f))
            else:
                axis = unit(axis - f*np.dot(f, axis))
            ortho = np.cross(f, axis)
            normal = np.outer(np.cos(angles), axis) + np.outer(np.sin(angles), ortho)
            vertex.extend(a+normal*r)
            norms.extend(normal)
            uv.extend([(s*radii[0]/repeat, -distance/repeat) for s in angles])
            shades.extend([tint(style, .73+.27*min(1., (distance+.08)*2))]*len(angles))
            if j:
                start, k = (j-1)*(sides+1), sides+1
                for i in range(start, start+sides):
                    faces.extend([(i, i+k+1, i+1), (i, i+k, i+k+1)])
        self.geom(vertex, norms, uv, shades, faces, material)

    def card(self, root, across, stem, brush, style, rect=(0, 0, 1, 1), foot=None, bend=None):
        """An individual leaf spray, anchored at the bottom of its UV crop."""
        root = np.array(root)
        a, b = root-across*.5, root+across*.5
        u, v, s, t = rect
        mid = tint(style, .73) if foot is None else foot
        if bend is None:
            self.quad(a, b, b+stem, a+stem, style, brush,
                      ((u, t), (s, t), (s, v), (u, v)), (mid, mid, style, style))
        else:
            left = a+stem*.53+bend
            right = b+stem*.53+bend
            v1 = v*.53+t*.47
            self.quad(a, b, right, left, style, brush,
                      ((u, t), (s, t), (s, v1), (u, v1)), (mid, mid, style, style))
            self.quad(left, right, b+stem, a+stem, style, brush,
                      ((u, v1), (s, v1), (s, v), (u, v)))

    def ribbon(self, p, edge, width, style, material='Solid'):
        side = edge*width
        self.quad(p[0]-side, p[0]+side, p[1]+side, p[1]-side, style, material)


class Library:
    """Two-level detail with a single placement list. Where a distant version
    is unnecessary, the instance is culled at the specified maximum range."""
    def __init__(self):
        self.meshes, self.models, self.arrays = {}, {}, {}
        self.instances = defaultdict(list)
        self.swaps = []
        self.count = 0
        self.chart = json.loads((RAW/'Islands/World.json').read_bytes())
        self.coast = Polygon(COAST)
        self.original = defaultdict(list)
        for p in self.chart['placements']:
            name = p['asset'].removeprefix('SM_AM_')
            x, y, z = np.array(p['position'])*.01
            if not (-192<=x<=560 and -1371<=y<=1099 and contains_xy(self.coast, x, y)):
                continue
            # Preserve the separate Galleria street renewal.
            if min(abs(x-122.8), abs(x-151.08)) < .06:
                if name=='Oleander' and 38<y<229 and abs(z-10.56)<.08:
                    continue
                if name in ('DatePalm', 'FanPalm') and 29<y<229 and abs(z-10.61)<.04:
                    continue
            self.original[name].append(([x,y,z], math.radians(p['yaw']), p['scale']))

    def add(self, key, piece):
        name = 'SM_AMI_'+key
        assert name not in self.meshes
        slots = []
        bounds, count = [], 0
        for (_, _, m), (vertices, indices) in piece.parts.items():
            assert m not in slots
            d = np.asarray(vertices, '<f4')
            f = np.asarray(indices, '<i4')
            assert d.shape[1] == 16 and np.isfinite(d).all() and len(f), (key, m)
            d[:, 8:] = np.rint(np.clip(d[:, 8:], 0, 1)*255)/255
            assert np.min(np.linalg.norm(d[:,3:6],axis=1))>.978, (key, m, 'normals')
            a, b, c = np.swapaxes(d[f, :3], 0, 1)
            cross = np.cross(b-a,c-a)
            area = np.linalg.norm(cross,axis=1)
            assert area.min() > 1.e-10, (key, m, 'degenerate',area.min())
            # The native exporter reflects Y. The runtime expects the winding
            # reversed with respect to the authoring normal.
            flip = np.sum(cross*d[f, 3:6].sum(1),axis=1)>0.
            f[flip] = f[flip, ::-1]
            prefix = name+'_'+m
            self.arrays[prefix], self.arrays[prefix+'_i'] = d, f
            bounds.extend([d[:,:3].min(0), d[:,:3].max(0)])
            count += len(f)
            slots.append(m)
        assert slots, name
        b = np.asarray(bounds)
        self.meshes[name] = dict(slots=slots, triangles=count, bounds=[point(b.min(0)),point(b.max(0))])
        self.count += count
        return name

    def register(self, key, piece, distance, far=None, change=0., shadow=True):
        near = self.add(key,piece)
        lod = self.add(key+'_Far',far) if far else ''
        assert (not lod or 0 < change < distance)
        self.models[key] = dict(near=near, far=lod, switch=change, distance=distance, shadow=shadow)

    def place(self, key, position, yaw=0., scale=1.):
        if np.isscalar(scale):
            scale = [scale]*3
        self.instances[key].append(point([*position, yaw, *scale]))

    def replace(self, original, variants):
        assert original not in self.swaps and self.original[original]
        self.swaps.append(original)
        for i, (p,yaw,size) in enumerate(self.original[original]):
            self.place(variants[i % len(variants)], p, yaw, size)

    def write(self):
        missing = set(self.instances).symmetric_difference(self.models)
        assert not missing, missing
        out = File(WORK/'MaryahArt.td')
        out.put('4sI',b'TMA1',len(self.swaps))
        for s in self.swaps:
            out.name('SM_AM_'+s)
        out.put('I',len(self.models))
        active = 0
        for key, desc in self.models.items():
            points = self.instances[key]
            out.name(desc['near'])
            out.name(desc['far'])
            out.put('ffII',desc['switch'],desc['distance'],desc['shadow'],len(points))
            out.array(points)
            active += len(points)
        out.close()
        slots = sorted({slot for mesh in self.meshes.values() for slot in mesh['slots']})
        out = File(WORK/'Maryah.td')
        out.put('4sI',b'TMG1',len(slots))
        for name in slots:
            out.name(name)
        out.put('I',len(self.meshes))
        for key, mesh in self.meshes.items():
            out.name(key)
            out.put('6fI',*mesh['bounds'][0],*mesh['bounds'][1],len(mesh['slots']))
            for slot in mesh['slots']:
                prefix = key+'_'+slot
                d, f = self.arrays[prefix], self.arrays[prefix+'_i']
                out.put('I',slots.index(slot))
                indexed_mesh(out, d[:,:3], d[:,3:6], d[:,6:8], f)
                out.array(np.rint(d[:,8:]*255),'u1')
        out.close()
        (WORK/'Maryah.td').replace(DESKTOP/'Maryah.td')
        (WORK/'MaryahArt.td').replace(DATA/'MaryahArt.td')
        np.savez(WORK/'island-art.npz', **self.arrays)
        spec = dict(meshes=self.meshes, materials=slots, models=self.models,
                    swaps=self.swaps, instances={key:len(v) for key,v in self.instances.items()})
        (HOME/'Island.json').write_text(json.dumps(spec, indent=2)+'\n')
        print(f'Al Maryah Island   {len(self.meshes)} meshes, {active:,} placements, {self.count:,} unique triangles')
        print('Replaced', {key:len(self.original[key]) for key in self.swaps})


def retained(site,name,keep):
    """Bring over unmodified sections when re-authoring one part of a large,
    single-instance building. Preserve UVs, normals and original materials."""
    from assets import city
    gl=city()
    data=next(row for row in gl.g['meshes'] if row['name']=='SM_AM_'+name)
    (position,yaw,scale),=site.original[name]
    assert abs(yaw)<.0001 and np.allclose(scale,1)
    b=Piece()
    for part in data['primitives']:
        mat=gl.g['materials'][part['material']]['name']
        attrs=part['attributes']
        pos=gl.read(attrs['POSITION'])[:,[0,2,1]]
        normals=gl.read(attrs['NORMAL'])[:,[0,2,1]]
        uv=gl.read(attrs['TEXCOORD_0']) if 'TEXCOORD_0' in attrs else np.zeros((len(pos),2))
        tris=gl.read(part['indices']).reshape(-1,3)
        use=keep(mat,pos[tris]+position,uv[tris])
        if not np.any(use):continue
        indices,lookup=np.unique(tris[use].ravel(),return_inverse=True)
        b.geom(pos[indices],normals[indices],uv[indices],[finish('ffffff')]*len(indices),
               lookup.reshape(-1,3),mat)
    return b
