"""Write the seven sampled performances onto the supplied AJR skeleton in Blender."""
from pathlib import Path
import math,sys
import bpy
import numpy as np
from mathutils import Matrix
from bpy_extras.anim_utils import action_ensure_channelbag_for_slot
from io_scene_fbx import encode_bin
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from fbxroot import collapse_rig_object

assert bpy.app.background
ROOT=HERE.parent
OUT=ROOT/'Raw/AbdeljalilRealistic/Sparring'
OUT.mkdir(parents=True,exist_ok=True)
scene=bpy.context.scene
rig=bpy.data.objects['Armature']
rig.animation_data_clear()
for ob in list(scene.objects):
    if ob.type=='MESH':bpy.data.objects.remove(ob,do_unlink=True)
    else:ob.select_set(False)
for bone in rig.pose.bones:bone.matrix_basis=Matrix.Identity(4)
for group in rig.users_collection:group.hide_viewport=False
rig.hide_viewport=False;rig.hide_set(False)
bpy.context.view_layer.objects.active=rig;rig.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
for b in rig.data.edit_bones:b.transform(Matrix.Rotation(math.pi/2,4,'Z'),scale=False,roll=True)
rt=rig.data.edit_bones['root'];rt.tail=(0,12,0);rt.align_roll((0,0,1))
bpy.ops.object.mode_set(mode='OBJECT')
rig.data.update_tag();rig.update_tag()
bpy.context.view_layer.update()
ref=np.load(ROOT/'.work/ajr-motion.npz')
names=list(ref['names'])
ref_m=ref['rest']
assert set(names)==set(rig.pose.bones.keys())
parent=ref['parent']
flip=np.diag([1.,-1.,1.])
orig=encode_bin.write
def save(path,tree,version):
    collapse_rig_object(tree)
    orig(path,tree,version)
encode_bin.write=save
anim=rig.animation_data_create()
for key,clip in np.load(ROOT/'.work/ajr-combat.npz').items():
    if '--cockpit-only' in sys.argv and key!='Cockpit':continue
    name='A_AJR_'+key
    action=bpy.data.actions.new(name)
    slot=action.slots.new('OBJECT',rig.name)
    curves=action_ensure_channelbag_for_slot(action,slot)
    times=np.arange(1,len(clip)+1,dtype=np.float32)
    def write(bone,path,values):
        for j,val in enumerate(np.asarray(values,dtype=np.float32).T):
            c=curves.fcurves.new(bone.path_from_id(path),index=j,group_name=bone.name)
            c.keyframe_points.add(len(clip))
            c.keyframe_points.foreach_set('co',np.column_stack([times,val]).ravel())
            for k in c.keyframe_points:k.interpolation='LINEAR'
            c.update()
    # Global displacements relative to the bind pose, then into Blender joint space.
    D=flip@clip[:,:,:3,:3]@ref_m[:,:3,:3].transpose(0,2,1)@flip
    for j,n in enumerate(names):
        b=rig.pose.bones[n]
        b.rotation_mode='QUATERNION'
        bind=np.array(b.bone.matrix_local)[:3,:3]
        local=bind.T@(D[:,parent[j]].transpose(0,2,1) if j else np.eye(3))@D[:,j]@bind
        q=[]
        for m in local:
            v=Matrix(m).to_quaternion().normalized()
            if q and q[-1].dot(v)<0:v.negate()
            q.append(v)
        write(b,'rotation_quaternion',q)
        if n in ('root','pelvis'):
            write(b,'location',(clip[:,j,:3,3]-ref_m[j,:3,3])@flip@bind*100)
    action.use_frame_range=True;action.frame_start=1;action.frame_end=len(clip)
    anim.action=action;anim.action_slot=slot
    scene.frame_start=1;scene.frame_end=len(clip);scene.render.fps=30
    for i in range(len(clip)):
        scene.frame_set(i+1)
        pos=np.asarray([rig.pose.bones[n].head[:] for n in names])@flip*.01
        assert abs(pos-clip[i,:,:3,3]).max()<.00025,(key,i,abs(pos-clip[i,:,:3,3]).max())
    scene.frame_set(1)
    print('Verified',name,len(clip),'frames',flush=True)
    path=OUT/(name+'.fbx')
    result=bpy.ops.export_scene.fbx(filepath=str(path),check_existing=False,use_selection=True,
        object_types={'ARMATURE'},global_scale=1,apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_UNITS',axis_forward='Y',axis_up='Z',use_space_transform=True,
        bake_space_transform=False,add_leaf_bones=False,primary_bone_axis='Y',secondary_bone_axis='X',
        use_armature_deform_only=True,armature_nodetype='NULL',bake_anim=True,
        bake_anim_use_all_bones=True,bake_anim_use_nla_strips=False,bake_anim_use_all_actions=False,
        bake_anim_force_startend_keying=True,bake_anim_step=1,bake_anim_simplify_factor=0.,path_mode='STRIP')
    assert result=={'FINISHED'} and path.stat().st_size>50000
    anim.action=None
encode_bin.write=orig
