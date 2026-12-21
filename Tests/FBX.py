"""Read the original engine inputs with Blender's binary FBX parser.

blender -b --factory-startup --disable-autoexec -t 2 --python-exit-code 1 -P Tests/FBX.py
"""
from pathlib import Path
import json
import struct
from io_scene_fbx import parse_fbx
import bpy
import numpy as np

assert bpy.app.background
RAW=Path(__file__).resolve().parents[1]/'Raw'
CITY=RAW/'Islands'
WORLD=json.loads((CITY/'World.json').read_bytes())
LEVELS=json.loads((CITY/'LODs/Levels.json').read_bytes())['assets']
def part(x,key):
    return next(a for a in x.elems if a.id==key)
def name(x):
    return x.props[1].split(b'\0')[0].decode()
def read(path):
    node,version=parse_fbx.parse(str(path))
    assert version==7400,(path,version)
    units={x.props[0]:x.props[-1] for x in part(part(node,b'GlobalSettings'),b'Properties70').elems}
    assert abs(units[b'UnitScaleFactor']-1)<1.e-5,(path,units)
    return part(node,b'Objects').elems,part(node,b'Connections').elems
def geometry(mesh):
    xyz=np.asarray(part(mesh,b'Vertices').props[0]).reshape(-1,3)
    faces=np.asarray(part(mesh,b'PolygonVertexIndex').props[0])
    assert np.isfinite(xyz).all() and np.min(faces)>=-len(xyz) and np.max(faces)<len(xyz)
    count=len(faces)-np.count_nonzero(faces<0)*2
    assert count>0
    return xyz,int(count)
def check_rig(hero,spec,relative):
    items,links=read(hero/relative)
    models={i.props[0]:name(i) for i in items if i.id==b'Model' and i.props[2]==b'LimbNode'}
    assert len(models)==56
    parents={models[e.props[1]]:models.get(e.props[2]) for e in links if e.props[1] in models and (e.props[2] in models or e.props[2]==0) and e.props[0]==b'OO'}
    assert parents==spec['parent_bones'],(relative,parents)
    return items

def character(real=False):
    hero=RAW/('AbdeljalilRealistic' if real else 'Abdeljalil')
    spec=json.loads((hero/'Unreal/Character.json').read_bytes())
    extra=[dict(file='Driver/A_Abdeljalil_Drive.fbx',duration_s=1.,frames=31)]
    if real:
        frames=dict(Cockpit=30,Guard=48,Jab=14,Cross=18,Kick=25,Cover=30,Recoil=14,Recover=60)
        extra=[dict(file=f'Sparring/A_AJR_{key}.fbx',duration_s=value/30.,frames=value+1)
               for key,value in frames.items()]
    for lod in spec['lods']:
        items=check_rig(hero,spec,lod['file'])
        mesh=next(e for e in items if e.id==b'Geometry' and e.props[2]==b'Mesh')
        xyz,n=geometry(mesh)
        assert (n,len(xyz))==(lod['triangles'],lod['vertices']),(lod,n,len(xyz))
        if lod==spec['lods'][0]:
            shapes={name(i) for i in items if i.id==b'Geometry' and i.props[2]==b'Shape'}
            assert shapes==set(spec['morph_targets']),shapes
            assert abs(np.ptp(xyz[:,2])-spec['height_cm'])<.1
    for clip in [*spec['clips'].values(),*extra]:
        items=check_rig(hero,spec,clip['file'])
        curves=[e for e in items if e.id==b'AnimationCurve']
        assert len(curves)==504,(clip['file'],len(curves))
        for curve in curves:
            times=np.asarray(part(curve,b'KeyTime').props[0])
            values=np.asarray(part(curve,b'KeyValueFloat').props[0])
            assert len(times)==len(values)==clip['frames'],(clip['file'],len(times),len(values))
            assert np.all(np.diff(times)>0) and np.isfinite(values).all()
            assert abs((times[-1]-times[0])/46186158000.-clip['duration_s'])<.0001
    print(f"{hero.name} FBX passed. 3 LODs, {len(shapes)} morphs, {len(extra)+len(spec['clips'])} source animations with the same 56-bone tree.",flush=True)

def nora():
    folder=RAW/'Nora'
    rig=json.loads((RAW/'AbdeljalilRealistic/Unreal/Character.json').read_bytes())
    spec=json.loads((folder/'Character.json').read_text())
    for level,suffix in enumerate(('','_LOD1','_LOD2')):
        items=check_rig(folder,rig,f'Mesh/SK_Nora{suffix}.fbx')
        mesh=next(e for e in items if e.id==b'Geometry' and e.props[2]==b'Mesh')
        xyz,n=geometry(mesh)
        assert n==spec['triangles'][level] and 84<np.ptp(xyz[:,2])<91,(level,n,np.ptp(xyz[:,2]))
        assert {name(e) for e in items if e.id==b'Material'}=={'M_NR_'+tag for tag in spec['materials']}
        shapes={name(i) for i in items if i.id==b'Geometry' and i.props[2]==b'Shape'}
        assert shapes=={'eyeBlinkLeft','eyeBlinkRight','seatedHem'},shapes
    for key,count in spec['clips'].items():
        items=check_rig(folder,rig,f'Animation/A_NR_{key}.fbx')
        curves=[e for e in items if e.id==b'AnimationCurve']
        assert len(curves)==504,(key,len(curves))
        for curve in curves:
            times=np.asarray(part(curve,b'KeyTime').props[0])
            values=np.asarray(part(curve,b'KeyValueFloat').props[0])
            assert len(times)==count==len(values) and np.isfinite(values).all()
            assert np.all(np.diff(times)>0) and abs((times[-1]-times[0])/46186158000.-(count-1)/spec['fps'])<.0001
    items,_=read(folder/'SM_NoraSeat.fbx')
    assert [name(i) for i in items if i.id==b'Material']==['M_Fleet']
    print('Nora FBX passed. 3 LODs with blinks and seated clothing, 5 clips and a passenger seat.',flush=True)

def fleet(extra=False,formula=False):
    paths=sorted((RAW/('Formula' if formula else 'Collection' if extra else 'Vehicles')).glob('*.fbx'))
    assert len(paths)==(8 if formula else 33 if extra else 17)
    material='M_Formula' if formula else 'M_Collection' if extra else 'M_Fleet'
    for path in paths:
        items,links=read(path)
        meshes=[i for i in items if i.id==b'Geometry']
        assert len(meshes)==1
        assert [name(i) for i in items if i.id==b'Model']==[path.stem]
        slots=[name(i) for i in items if i.id==b'Material']
        glass=not formula and (path.stem.startswith('SM_Entry_') or path.stem.endswith(('_Left','_Right','_Body')))
        assert slots==([material,'M_TintedGlass'] if glass else [material]),(path,slots)
        mesh=meshes[0]
        xyz,count=geometry(mesh)
        dims=np.ptp(xyz,axis=0)
        if path.stem.endswith(('_Body','_Far')):
            assert 385<dims[0]<(548 if extra else 536) and 164<dims[1]<244 and 93<dims[2]<227,(path,dims)
            if formula:
                assert 533<dims[0]<536 and 190<dims[1]<193 and 108<dims[2]<116
                assert (count>6000)==path.stem.endswith('_Body')
        elif formula:
            width=33.2 if path.stem.endswith('_Front') else 41.8
            assert np.allclose(dims,[71.6,width,71.6],atol=.1),(path,dims)
        assert any(e.id==b'LayerElementUV' for e in mesh.elems)
        loop_normals=np.asarray(part(part(mesh,b'LayerElementNormal'),b'Normals').props[0]).reshape(-1,3)
        ix=np.asarray(part(mesh,b'PolygonVertexIndex').props[0]).reshape(-1,3).copy()
        ix[ix<0]=~ix[ix<0]
        points=xyz[ix]
        normals=np.cross(points[:,1]-points[:,0],points[:,2]-points[:,0])
        normals/=np.maximum(np.linalg.norm(normals,axis=1)[:,None],1.e-9)
        assert len(normals)==count
        layer=part(mesh,b'LayerElementNormal')
        if part(layer,b'ReferenceInformationType').props[0]==b'IndexToDirect':
            loop_normals=loop_normals[np.asarray(part(layer,b'NormalsIndex').props[0])]
        if part(layer,b'MappingInformationType').props[0] in (b'ByVertice',b'ByVertex'):
            loop_normals=loop_normals[ix]
        dots=(normals*loop_normals.reshape(-1,3,3).mean(1)).sum(1)
        assert (dots>0).mean()>.90,(path,'inconsistent winding',float((dots>0).mean()))
        if glass:assert set(part(part(mesh,b'LayerElementMaterial'),b'Materials').props[0])=={0,1}
    print(f'{material} FBX passed. {len(paths)} meshes, centimetre dimensions, surface normals and body/glass slots.',flush=True)

def boulevard():
    # The street has two runtimes. Compare their actual per-corner data,
    # including the material channels that travel through FBX as UV sets.
    folder=RAW/'Boulevard'
    spec=json.loads((folder/'Block.json').read_bytes())
    channels=[b'UV0',b'TintRG',b'TintB_Lamp',b'Rough_Metal',b'AO_Light']
    expected={f'SM_MB_{kind}_{i}' for kind in ('Deck','Arcade','Garden','Detail') for i in range(5)}
    assert set(spec['meshes'])==expected
    total=0
    with (RAW.parent/'Linux/Data/Boulevard.td').open('rb') as stream:
        def get(fmt):
            layout=struct.Struct('<'+fmt)
            return layout.unpack(stream.read(layout.size))
        assert get('4sI')==(b'TMB1',len(expected))
        for _ in range(len(expected)):
            key=stream.read(get('I')[0]).decode()
            expected.remove(key)
            rec=spec['meshes'][key]
            header=get('10fII')
            assert list(header[:3])==rec['pivot'] and header[-1]==len(rec['slots']),key
            items,_=read(folder/'Meshes'/(key+'.fbx'))
            assert [name(e) for e in items if e.id==b'Material']==['M_MB_'+s for s in rec['slots']],key
            mesh,=(e for e in items if e.id==b'Geometry')
            xyz,n=geometry(mesh)
            assert n==rec['triangles'],key
            total+=n
            uv=[e for e in mesh.elems if e.id==b'LayerElementUV']
            assert [part(e,b'Name').props[0] for e in uv]==channels,key
            indices=np.asarray(part(mesh,b'PolygonVertexIndex').props[0])
            indices=np.where(indices<0,-1-indices,indices)
            normal_layer=part(mesh,b'LayerElementNormal')
            normals=np.asarray(part(normal_layer,b'Normals').props[0]).reshape(-1,3)
            if part(normal_layer,b'ReferenceInformationType').props[0]==b'IndexToDirect':
                normals=normals[np.asarray(part(normal_layer,b'NormalsIndex').props[0])]
            assert len(normals)==n*3,key
            slots=np.asarray(part(part(mesh,b'LayerElementMaterial'),b'Materials').props[0])
            slots=np.broadcast_to(slots,(n,))
            layers=[]
            for layer in uv:
                values=np.asarray(part(layer,b'UV').props[0]).reshape(-1,2)
                refs=np.asarray(part(layer,b'UVIndex').props[0])
                assert len(refs)==n*3 and refs.min()>=0 and refs.max()<len(values),key
                layers.append(values[refs])
            coords=np.column_stack(layers)
            coords[:,1::2]=1-coords[:,1::2]
            offset=first=0
            for local,slot in enumerate(rec['slots']):
                material,count,corners=get('III')
                assert spec['materials'][material]==slot,(key,slot)
                assert np.all(slots[offset//3:(offset+corners)//3]==local),(key,slot)
                verts=np.frombuffer(stream.read(24*count),dtype=[('p','<3f'),('n','4i1'),('uv','<2f')])
                tri=np.frombuffer(stream.read(4*corners),'<u4')
                finish=np.frombuffer(stream.read(8*count),'u1').reshape(-1,8)
                assert np.allclose(xyz[first:first+count],verts['p']*[100,-100,100],atol=.001),key
                assert np.array_equal(indices[offset:offset+corners],tri+first),key
                # Desktop normals use three signed bytes. Allow one degree
                # of quantisation error after undoing the Y axis flip.
                directions=verts['n'][:,:3].astype(float)*[1,-1,1]
                directions/=np.linalg.norm(directions,axis=1)[:,None]
                dots=(directions[tri]*normals[offset:offset+corners]).sum(1)
                assert (dots>np.cos(np.deg2rad(1))).all(),(key,slot,dots.min())
                values=np.column_stack([verts['uv'],finish/255.])
                assert np.allclose(coords[offset:offset+corners],values[tri],atol=1e-5),(key,slot)
                first+=count
                offset+=corners
            assert first==len(xyz) and offset==n*3,key
        assert not expected and not stream.read(1)
    print(f'Al Maryah Boulevard FBX passed. {total:,} triangles, normals, material slots and five UV sets match the desktop street.',flush=True)

def islands():
    err=0
    hulls=0
    count=0
    for key,rec in WORLD['assets'].items():
        items,links=read(CITY/rec['fbx'])
        models=[name(e) for e in items if e.id==b'Model']
        assert key in models and len(models)==rec['hulls']+1,(key,models[:4])
        assert all(x==key or x.startswith('UCX_'+key+'_') for x in models)
        hulls+=len(models)-1
        mats=[name(i) for i in items if i.id==b'Material']
        assert mats==rec['slots'],(key,mats,rec['slots'])
        meshes=[e for e in items if e.id==b'Geometry']
        assert len(meshes)==len(models)
        primary=next(e for e in meshes if not name(e).startswith('UCX_'))
        xyz,n=geometry(primary)
        assert n==rec['triangles'],(key,n,rec['triangles'])
        count+=n
        bounds=np.array([xyz.min(axis=0),xyz.max(axis=0)])
        diff=np.max(np.abs(bounds-100*np.asarray(rec['bounds_m'])))
        assert diff<5,(key,diff)
        err=max(err,diff)
    for key,rec in LEVELS.items():
        for lod in rec['levels']:
            items,_=read(CITY/lod['file'])
            mesh=next(i for i in items if i.id==b'Geometry')
            xyz,n=geometry(mesh)
            assert n==lod['triangles'],(key,n,lod)
    print(f"Map FBX passed. {len(WORLD['assets'])} meshes, {count:,} triangles, {hulls:,} hulls and {len(LEVELS)} LOD sets. Max bounds error {err:.4f} cm.")
boulevard()
character()
character(True)
nora()
fleet()
fleet(True)
fleet(formula=True)
islands()
