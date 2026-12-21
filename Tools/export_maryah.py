"""Write each island asset in native UE centimetres with five UV channels.

Run with Blender in background factory mode after Tools/maryah_art.py.
"""
import json
from pathlib import Path

import bpy
import numpy as np

root = Path(__file__).resolve().parents[1]
raw = root/'Raw'/'Maryah'
(raw/'Meshes').mkdir(exist_ok=True)
spec = json.loads((raw/'Island.json').read_text())
data = np.load(root/'.work/island-art.npz',allow_pickle=False)
scene = bpy.context.scene
scene.unit_settings.system='METRIC'
scene.unit_settings.scale_length=.01
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
materials = {key:bpy.data.materials.new('M_AMI_'+key) for key in spec['materials']}
for name, section in spec['meshes'].items():
    vertices,faces,slots = [],[],[]
    total = 0
    for mat in section['slots']:
        key = name+'_'+mat
        verts,tri = data[key],data[key+'_i']
        slots.extend([len(vertices)]*len(tri))
        faces.append(tri+total)
        vertices.append(verts)
        total += len(verts)
    pts = np.vstack(vertices)
    tri = np.vstack(faces)
    assert len(tri)==section['triangles']
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata((pts[:,:3]*[100,-100,100]).tolist(),[],tri.tolist())
    for key in section['slots']:
        mesh.materials.append(materials[key])
    mesh.polygons.foreach_set('material_index',np.array(slots,'i'))
    mesh.update()
    for layer,key in enumerate(('UV0','TintRG','TintB_Lamp','Rough_Metal','AO_Light')):
        tex = mesh.uv_layers.new(name=key,do_init=False)
        coords = pts[:,6+layer*2:8+layer*2].copy()
        coords[:,1] = 1.-coords[:,1]
        tex.uv.foreach_set('vector',coords[tri.ravel()].ravel())
    assert not mesh.validate(),name
    mesh.polygons.foreach_set('use_smooth',np.ones(len(tri),dtype=bool))
    mesh.normals_split_custom_set_from_vertices((pts[:,3:6]*[1,-1,1]).tolist())
    obj = bpy.data.objects.new(name,mesh)
    scene.collection.objects.link(obj)
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    path = raw/'Meshes'/(name+'.fbx')
    result = bpy.ops.export_scene.fbx(filepath=str(path),check_existing=False,use_selection=True,
        object_types={'MESH'},apply_unit_scale=True,apply_scale_options='FBX_SCALE_NONE',
        axis_forward='Y',axis_up='Z',global_scale=1,bake_space_transform=False,
        use_mesh_modifiers=False,mesh_smooth_type='FACE',use_triangles=True,use_tspace=False,
        bake_anim=False,path_mode='STRIP',use_metadata=True)
    assert 'FINISHED' in result
    bpy.data.objects.remove(obj,do_unlink=True)
    bpy.data.meshes.remove(mesh)
print('Exported',len(spec['meshes']),'Al Maryah island meshes')
