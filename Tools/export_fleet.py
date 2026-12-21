"""Run after vehicles.py with blender -b --factory-startup --python-exit-code 1 -P Tools/export_fleet.py"""
from pathlib import Path
import bpy, numpy as np, sys
root=Path(__file__).resolve().parent.parent
extra='--collection' in sys.argv
seat='--seat' in sys.argv
formula='--formula' in sys.argv
data=np.load(root/'.work'/('formula.npz' if formula else 'nora/seat.npz' if seat else 'collection.npz' if extra else 'vehicles.npz'))
scene=bpy.context.scene
scene.unit_settings.system='METRIC'
scene.unit_settings.scale_length=.01
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
mat=bpy.data.materials.new('M_Formula' if formula else 'M_Collection' if extra else 'M_Fleet')
glass=bpy.data.materials.new('M_TintedGlass')
for key in data.files:
    if not key.endswith('_i'):continue
    name=key[:-2]
    points=(data[name+'_p']*[100,-100,100]).astype('f')
    uv=data[name+'_u'].copy()
    uv[:,1]=1-uv[:,1]
    triangles=data[key].astype(np.int32)
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(points.tolist(),[],triangles.tolist())
    mesh.materials.append(mat)
    if np.any(data[name+"_glass"]):
        mesh.materials.append(glass)
        mesh.polygons.foreach_set("material_index",data[name+"_glass"])
    mesh.update()
    layer=mesh.uv_layers.new(name='UV0')
    layer.uv.foreach_set("vector",uv[triangles.flatten()].astype('f').flatten())
    assert not mesh.validate(),name
    for poly in mesh.polygons:poly.use_smooth=True
    mesh.normals_split_custom_set_from_vertices((data[name+"_n"]*[1,-1,1]).tolist())
    obj=bpy.data.objects.new(name,mesh)
    scene.collection.objects.link(obj)
    bpy.context.view_layer.objects.active=obj
    obj.select_set(True)
    out=root/'Raw'/('Formula' if formula else 'Nora' if seat else 'Collection' if extra else 'Vehicles')/(name+'.fbx')
    result=bpy.ops.export_scene.fbx(filepath=str(out),check_existing=False,use_selection=True,
        object_types={'MESH'},apply_unit_scale=True,apply_scale_options='FBX_SCALE_NONE',
        axis_forward='Y',axis_up='Z',global_scale=1,bake_space_transform=False,
        use_mesh_modifiers=False,mesh_smooth_type='FACE',use_triangles=True,use_tspace=False,
        bake_anim=False,path_mode='STRIP',use_metadata=True)
    assert 'FINISHED' in result
    bpy.data.objects.remove(obj,do_unlink=True)
    bpy.data.meshes.remove(mesh)
