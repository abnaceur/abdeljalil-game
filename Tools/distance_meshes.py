"""Read native Unreal FBX levels of detail into the companion renderer's coordinate system."""
import bpy, numpy as np, json
from pathlib import Path
root=Path(__file__).resolve().parents[1]
folder=root/'Raw/Islands'
levels=json.loads((folder/'LODs/Levels.json').read_text())['assets']
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
out={}
for name,spec in levels.items():
    if any(n in name for n in ('SUV','Sedan','Taxi')):continue
    for level,row in enumerate(spec['levels']):
        file=folder/row['file']
        bpy.ops.import_scene.fbx(filepath=str(file),use_manual_orientation=True,axis_forward='Y',axis_up='Z',use_custom_normals=True)
        obj=bpy.context.selected_objects[0]
        m=obj.data
        print(name,level,obj.scale[:],len(m.polygons))
        co=np.empty((len(m.vertices),3),np.float32)
        m.vertices.foreach_get('co',co.ravel())
        co*=[1,-1,1]
        d=np.array(row['bounds_m'][1])-row['bounds_m'][0]
        scale=np.linalg.norm(d)/np.linalg.norm(np.ptp(co,axis=0))
        co*=scale
        assert abs(scale-1)<.01 or abs(scale-.01)<.001 or abs(scale-100)<.1,scale
        indices=np.empty(len(m.loops),np.int32)
        m.loops.foreach_get('vertex_index',indices)
        pos=co[indices]
        normal=np.empty_like(pos)
        m.corner_normals.foreach_get('vector',normal.ravel());normal*=[1,-1,1]
        uv=np.empty((len(indices),2),np.float32)
        m.uv_layers.active.uv.foreach_get('vector',uv.ravel())
        uv[:,1]=1-uv[:,1]
        mat=np.empty(len(m.polygons),np.int32)
        m.polygons.foreach_get('material_index',mat)
        assert len(mat)*3==len(indices)
        for i,material in enumerate(m.materials):
            key=f'{name}_{level}_{material.name.split(".")[0]}'
            ids=np.repeat(mat==i,3)
            if np.any(ids):
                out[key+'_pos']=pos[ids];out[key+'_n']=normal[ids];out[key+'_uv']=uv[ids]
        bpy.data.objects.remove(obj,do_unlink=True)
        bpy.data.meshes.remove(m)
np.savez(root/'.work/distance.npz',**out)
