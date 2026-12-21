"""Pose the supplied rig on a steering wheel. The source scene is only read in a disposable Blender process.
blender -b --factory-startup --disable-autoexec -t 4 ~/project/3d-modeling/Abdeljalil_UE5/Source/Abdeljalil_Game.blend --python-exit-code 1 -P Tools/driver.py
"""
import bpy, math, sys
from math import sin,cos
from pathlib import Path
import numpy as np
from mathutils import Vector, Quaternion, Matrix
from io_scene_fbx import encode_bin
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from fbxroot import collapse_rig_object
ROOT=HERE.parent
OUT=ROOT/'Raw/Abdeljalil/Driver'
OUT.mkdir(parents=True,exist_ok=True)
assert bpy.app.background
scene=bpy.context.scene
rig=bpy.data.objects['SK_Abdeljalil'].find_armature()
assert len(rig.data.bones)==56
rig.animation_data_clear()
for bone in rig.pose.bones:bone.matrix_basis=Matrix.Identity(4)
for ob in bpy.context.selected_objects:ob.select_set(False)
for group in rig.users_collection:group.hide_viewport=False
rig.hide_viewport=False;rig.hide_set(False)
bpy.context.view_layer.objects.active=rig;rig.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
for b in rig.data.edit_bones:b.transform(Matrix.Rotation(math.pi/2,4,'Z'),scale=False,roll=True)
rt=rig.data.edit_bones['root'];rt.tail=(0,12,0);rt.align_roll((0,0,1))
bpy.ops.object.mode_set(mode='OBJECT')
rig.data.update_tag();rig.update_tag()
bpy.context.view_layer.update()
scene.name='A_Abdeljalil_Drive'
scene.frame_start=1;scene.frame_end=31;scene.render.fps=30
bones=rig.pose.bones
names=list(bones.keys())
assert abs(bones['hand_l'].head.y-66.35)<.005
# Compute in centimetres with +X forward and Y to the left in Blender.
# Each arm is a two-link solve. Its elbow pole stays outside the torso.
def aim(name,direction):
    b=bones[name]
    d=Vector(direction).normalized()
    src=(b.tail-b.head).normalized()
    rot=src.rotation_difference(d).to_matrix().to_4x4()
    v=b.matrix.translation.copy()
    # Set the bone transform with its original joint centre, including for unconnected bones.
    m=rot@b.matrix
    m.translation=v;b.matrix=m
    bpy.context.view_layer.update()
def turn(name,axis,angle):
    b=bones[name]
    mat=Matrix.Rotation(angle,4,axis)@b.matrix
    mat.translation=b.matrix.translation
    b.matrix=mat
    bpy.context.view_layer.update()
def arm(side,k,steer):
    top=bones['upperarm_'+side];bottom=bones['lowerarm_'+side]
    origin=top.head.copy()
    twist=steer*math.radians(38)
    radius=19.5
    a=k*radius
    handle=Vector((43.8+k*sin(twist)*6.4,a*cos(twist),118.5-a*sin(twist)*.94))
    dest=handle-Vector((4.5,k*1.4,2))
    axis=(dest-origin).normalized()
    distance=min((dest-origin).length,top.length+bottom.length-.01)
    d=(top.length*top.length+distance*distance-bottom.length*bottom.length)/(2*distance)
    pole=Vector((-.032,k*.54,-1.0))
    dy=(pole-axis*pole.dot(axis)).normalized()
    elbow=origin+axis*d+dy*math.sqrt(max(0.,top.length*top.length-d*d))
    aim(top.name,elbow-origin)
    aim(bottom.name,dest-bottom.head)
    aim('hand_'+side,handle-bones['hand_'+side].head)
    for digit in ('index','middle','ring','pinky'):
        for joint in (1,2,3):
            name=f'{digit}_0{joint}_{side}'
            # Curl around the rim, retaining the supplied phalanx lengths.
            b=bones[name];original=b.tail-b.head
            toward=Vector((.03,-k*.48,-.87))
            aim(name,original.normalized().lerp(toward,(.33,.60,.74)[joint-1]))
frame_data=[]
conversion=np.diag([.01,-.01,.01,1.])
inv=np.linalg.inv(conversion)
quats={}
for frame in range(1,32):
    steer=(frame-16)/15
    scene.frame_set(frame)
    for b in bones:
        b.rotation_mode='QUATERNION'
        b.matrix_basis=Matrix.Identity(4)
    bpy.context.view_layer.update()
    turn('spine_01','Y',.081)
    turn('neck_01','Y',-.072)
    turn('neck_02','Z',-steer*.137)
    turn('head','Z',-steer*.227)
    turn('head','X',-.063*steer)
    for suffix,side in [('l',1),('r',-1)]:
        aim('thigh_'+suffix,(.976,.10*side,.19))
        aim('calf_'+suffix,(.52,-.03*side,-.86))
        aim('foot_'+suffix,(.85,.015*side,.38))
        turn('clavicle_'+suffix,'Z',-side*.107)
        arm(suffix,side,steer)
    for pb in bones:
        if pb.name in quats and pb.rotation_quaternion.dot(quats[pb.name])<0:
            pb.rotation_quaternion.negate()
        quats[pb.name]=pb.rotation_quaternion.copy()
        pb.keyframe_insert(data_path='rotation_quaternion',frame=frame,group=pb.name)
        if pb.name in ('root','pelvis'):pb.keyframe_insert(data_path='location',frame=frame,group=pb.name)
    bpy.context.view_layer.update()
    if frame in (1,16,31):
        print('Steering',steer,'hands',*(tuple(round(x,2) for x in bones['hand_'+side].head) for side in ['l','r']))
    matrices=np.array([np.array(bones[name].matrix@bones[name].bone.matrix_local.inverted()) for name in names])
    frame_data.append(conversion@matrices@inv)
rig.animation_data.action.name=scene.name
scene.frame_set(1)
for f in range(1,32):
    scene.frame_set(f)
    matrices=np.array([np.array(bones[name].matrix@bones[name].bone.matrix_local.inverted()) for name in names])
    err=abs(conversion@matrices@inv-frame_data[f-1]).max()
    assert err<.003,(f,err)
np.savez_compressed(OUT/'Steering.npz',names=names,bones=frame_data)
native_write=encode_bin.write
def save(filename,tree,version):
    collapse_rig_object(tree)
    native_write(filename,tree,version)
encode_bin.write=save
try:
    result=bpy.ops.export_scene.fbx(filepath=str(OUT/'A_Abdeljalil_Drive.fbx'),check_existing=False,use_selection=True,
        object_types={'ARMATURE'},global_scale=1,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
        axis_forward='Y',axis_up='Z',use_space_transform=True,bake_space_transform=False,use_mesh_modifiers=False,
        use_custom_props=False,add_leaf_bones=False,primary_bone_axis='Y',secondary_bone_axis='X',
        use_armature_deform_only=True,armature_nodetype='NULL',bake_anim=True,
        bake_anim_use_all_bones=True,bake_anim_use_nla_strips=False,bake_anim_use_all_actions=False,
        bake_anim_force_startend_keying=True,bake_anim_step=1.0,bake_anim_simplify_factor=0.0,path_mode='STRIP')
    assert result=={'FINISHED'}
finally:
    encode_bin.write=native_write
print('Exported steering poses and FBX for',len(names),'bones')
