"""Extract the supplied GameReady rig for the OpenGL renderer. Run in Blender."""
from pathlib import Path
import sys
import bpy
import numpy as np

base=Path(__file__).resolve().parents[1]
work=base/'.work'
work.mkdir(exist_ok=True)
sc=bpy.context.scene
rig=bpy.data.objects['Armature']
names=list(rig.data.bones.keys())
assert len(names)==56 and names[0]=='root'
assert abs(sc.unit_settings.scale_length-.01)<1e-6 and sc.render.fps==30
# Blender faces -Y, the game faces +X with +Y to the right.
axes=np.array([[0,-1,0],[-1,0,0],[0,0,1]],dtype=np.float32)
convert=np.eye(4);convert[:3,:3]=axes*.01
to_engine=lambda a:convert@np.array(a,dtype=np.float64)@np.linalg.inv(convert)
parent=np.array([names.index(b.parent.name) if b.parent else -1 for b in rig.data.bones])
assert all(0<=p<i for i,p in enumerate(parent) if i)
sys.path.insert(0,str(base/'Tools'))
from skin_mesh import mesh_data

def actions():
    anim=rig.animation_data_create()
    actions={}
    for key in ('Idle','Walk_F','Run_F','Jump_Start','Jump_Loop','Jump_Land','Wave','Walk_B','Strafe_L','Strafe_R','Drive'):
        act=bpy.data.actions['A_AJR_'+key]
        anim.action=act;anim.action_slot=act.slots[0]
        clips=[]
        for frame in range(1,1+int(act.frame_range[1])):
            sc.frame_set(frame)
            clips.append([np.array(rig.pose.bones[n].matrix) for n in names])
        actions[key]=to_engine(clips)
        print('Motion',key,len(clips),flush=True)
    return actions

anim=rig.animation_data_create()
anim.action=None
from mathutils import Matrix
for pb in rig.pose.bones:pb.matrix_basis=Matrix.Identity(4)
sc.frame_set(1)
bpy.context.view_layer.update()
for i,suffix in enumerate(('','_LOD1','_LOD2')):
    np.savez(work/f'ajr-lod{i}.npz',**mesh_data(bpy.data.objects['SK_AbdeljalilReal'+suffix],names,axes))
# Skip evaluating the high resolution skin for every sampled pose.
for ob in list(sc.objects):
    if ob.type=='MESH':bpy.data.objects.remove(ob,do_unlink=True)
rest=to_engine([np.array(b.matrix_local) for b in rig.data.bones])
np.savez(work/'ajr-motion.npz',parent=parent,names=names,rest=rest,**actions())
print('Realistic character export complete')
