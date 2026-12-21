"""Blender 5.3 game export. Run on the rigged, packed Nora_Light.blend.

The original file stays untouched. The same bind poses, eyelid deltas, sampled
clips and three meshes go to the Unreal FBX importer and the OpenGL packer.
"""
import json
import math
from math import sin, cos, pi
from pathlib import Path
import sys
import bpy
import numpy as np
from mathutils import Matrix, Vector
from io_scene_fbx import encode_bin
from bpy_extras.anim_utils import action_ensure_channelbag_for_slot

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'Tools'))
from fbxroot import collapse_rig_object
from skin_mesh import extract,mesh_data

assert bpy.app.background
WORK=ROOT/'.work/nora'
OUT=ROOT/'Raw/Nora'
for folder in (WORK,OUT/'Mesh',OUT/'Animation'):folder.mkdir(parents=True,exist_ok=True)
scene=bpy.context.scene
rig=bpy.data.objects['Nora | Rig']
bones=rig.data.bones
names=list(bones.keys())
parent=np.array([names.index(b.parent.name) if b.parent else -1 for b in bones])
assert len(names)==56 and names[0]=='root' and abs(scene.unit_settings.scale_length-.01)<1e-6
assert np.allclose(rig.matrix_world,np.eye(4)) and scene.render.fps==30
anim=rig.animation_data_create()
anim.action=None
for p in rig.pose.bones:p.matrix_basis=Matrix.Identity(4)
scene.frame_set(1)
for o in scene.objects:o.select_set(False)
rig.name='Armature'
rig.select_set(True)
bpy.context.view_layer.objects.active=rig

def rot(degrees,axis='X'):
    return Matrix.Rotation(math.radians(degrees),3,axis)

def direction(joint,vector):
    """Rotation taking the bone's rest axis to the desired global direction."""
    bone=bones[joint]
    return (bone.tail_local-bone.head_local).rotation_difference(Vector(vector)).to_matrix()

def extensions(t,sit):
    """Run with a two-link knee solve, or sit with a relaxed gaze and arms on the lap."""
    phase=t*2*pi
    d={'root':Matrix.Identity(3)}
    if sit:
        d['pelvis']=rot(-3)
        chest=rot(-6+sin(phase*2)*.75)
        head=rot(-2+sin(phase*2))@ rot(-7+10*sin(phase),'Z')
        shift=Vector((0,0,0))
    else:
        d['pelvis']=rot(5)@rot(-7*cos(phase),'Z')
        chest=rot(11-2*cos(phase*2))@rot(8*cos(phase),'Z')
        head=rot(1.5*cos(phase*2))@rot(2*cos(phase),'Z')
        shift=Vector((.85*sin(phase),0,-3.8-1.35*cos(phase*2-1.44)))
    for i in range(1,6):d[f'spine_0{i}']=d['pelvis'].lerp(chest,i*.2)
    d['neck_01']=chest.lerp(head,.33)
    d['neck_02']=chest.lerp(head,.67)
    d['head']=head
    for suffix,side in [('_l',1),('_r',-1)]:
        upper,fore,hand,thigh,calf,foot,ball=[k+suffix for k in ('upperarm','lowerarm','hand','thigh','calf','foot','ball')]
        d['clavicle'+suffix]=chest
        if sit:
            d[upper]=direction(upper,(.31*side,-.19,-1))
            d[fore]=direction(fore,(-.52*side,-.8,-.35))
            d[hand]=direction(hand,(-.28*side,-.91,-.16))
            d[thigh]=direction(thigh,(.105*side,-1,-.11))
            d[calf]=direction(calf,(.04*side,-.24,-1))
            d[foot]=d[ball]=rot(19+2*side*sin(phase*2))@rot(side*7,'Z')
        else:
            cycle=(t+(0 if side==1 else .5))%1
            stroke=cos(2*pi*cycle-.3)
            d[upper]=direction(upper,(.42*side,.76*stroke,-1))
            d[fore]=direction(fore,(.04*side,-1,.24-.84*stroke))
            d[hand]=d[fore]
            # During support the sole travels backward at constant speed.
            # The heel then clears the floor before the knee swings forward.
            duty=.287
            q=max(0,(cycle-duty)/(1-duty))
            y=(cycle-duty*.5-q*q*(3-2*q))*112
            lift=sin(pi*q)**1.3*(11+4*cos(pi*q))
            pitch=7+22*sin(2*pi*q)+16*sin(pi*q)
            ankle=Vector((side*6.7,y,5.3+lift+max(0,pitch-7)*.093))
            pelvis=bones['pelvis'].head_local
            hip=pelvis+shift+d['pelvis']@(bones[thigh].head_local-pelvis)
            delta=ankle-hip
            l1,l2=bones[thigh].length,bones[calf].length
            reach=min(l1+l2-.025,delta.length)
            axis=delta.normalized()
            pole=Vector((side*.16,-1,-.04))
            normal=(pole-axis*axis.dot(pole)).normalized()
            extension=(l1*l1-l2*l2+reach*reach)/(2*reach)
            knee=axis*extension+normal*math.sqrt(max(0,l1*l1-extension**2))
            d[thigh]=direction(thigh,knee)
            d[calf]=direction(calf,axis*reach-knee)
            d[foot]=rot(pitch)@rot(side*6,'Z')
            d[ball]=rot(pitch if q>0 else 0)@rot(side*6,'Z')
    return d,shift

def new_clip(name,frames,sit):
    action=bpy.data.actions.new('Nora | '+name)
    slot=action.slots.new('OBJECT',rig.name)
    channels=action_ensure_channelbag_for_slot(action,slot)
    def write(b,path,values):
        for i,data in enumerate(np.array(values,dtype='f').T):
            curve=channels.fcurves.new(b.path_from_id(path),index=i,group_name=b.name)
            curve.keyframe_points.add(len(data))
            curve.keyframe_points.foreach_set('co',np.column_stack((np.arange(1,len(data)+1),data)).ravel())
            for pt in curve.keyframe_points:pt.interpolation='LINEAR'
            curve.update()
    samples=[extensions(i/frames,sit) for i in range(frames+1)]
    for n in names:
        b=rig.pose.bones[n]
        b.rotation_mode='QUATERNION'
        bind=b.bone.matrix_local.to_3x3()
        quats=[]
        for d,shift in samples:
            if n not in d:
                # Resting fingers keep a slight curl.
                r=rot(7 if n.startswith('thumb') else 11,'X')
            else:
                p=d[b.parent.name].transposed() if b.parent else Matrix.Identity(3)
                r=bind.transposed()@p@d[n]@bind
            quat=r.to_quaternion().normalized()
            if quats and quats[-1].dot(quat)<0:quat.negate()
            quats.append(quat)
        write(b,'rotation_quaternion',quats)
        if n=='pelvis':write(b,'location',[bind.transposed()@shift for d,shift in samples])
    action.use_frame_range=True;action.frame_start=1;action.frame_end=frames+1

new_clip('Run',20,False)
new_clip('Passenger',120,True)

# Combine the small untextured materials into two swatch atlases. This keeps
# the curls, skin, floral print and denim in their own full-resolution slots.
textured=['Face','Skin','Eyes','Hair','Blouse','Denim']
tags=textured+['Details','Clogs']
slots=[bpy.data.materials.new('M_NR_'+tag) for tag in tags]
palette={}
for image in bpy.data.images:
    if image.name.startswith('NR_') and image.name.endswith('.png'):
        assert image.packed_file
        (WORK/image.name).write_bytes(bytes(image.packed_file.data))
source=[o for o in scene.objects if o.type=='MESH' and o.find_armature()==rig]
for obj in source:
    assert np.allclose(obj.matrix_world,np.eye(4))
    mesh=obj.data
    obj.modifiers.clear()
    if obj.name in ('Nora | Denim pinafore','Nora | Gathered hem','Nora | Flat felled seams'):
        attr=mesh.attributes.new('skirt','FLOAT','POINT')
        attr.data.foreach_set('value',np.ones(len(mesh.vertices),dtype='f'))
    # Retain the blink deltas through simplification and bake a subtle smile.
    if mesh.shape_keys:
        keys=mesh.shape_keys.key_blocks
        mesh.shape_keys.animation_data_clear()
        base=extract(keys['Basis'].data,'co')
        for side in ('Left','Right'):
            if 'eyeBlink'+side not in keys:continue
            offset=extract(keys['eyeBlink'+side].data,'co')-base
            attr=mesh.attributes.new('blink'+side,'FLOAT_VECTOR','POINT')
            attr.data.foreach_set('vector',offset.ravel())
        smile=base.copy()
        for side in ('Left','Right'):
            if 'mouthSmile'+side in keys:smile+=.32*(extract(keys['mouthSmile'+side].data,'co')-base)
        obj.shape_key_clear()
        mesh.vertices.foreach_set('co',smile.ravel())
    matids=extract(mesh.polygons,'material_index',1,np.int32)
    coords=extract(mesh.uv_layers.active.data,'uv',2)
    first=extract(mesh.polygons,'loop_start',1,np.int32)
    length=extract(mesh.polygons,'loop_total',1,np.int32)
    remap=[]
    for i,m in enumerate(mesh.materials):
        tag=m.name.split(' • ')[1]
        if tag in textured:
            remap.append(tags.index(tag))
            continue
        remap.append(tags.index('Clogs' if 'clog' in obj.name else 'Details'))
        shader=next(node for node in m.node_tree.nodes if node.type=='BSDF_PRINCIPLED')
        values=[*shader.inputs['Base Color'].default_value[:3],shader.inputs['Roughness'].default_value,
                shader.inputs['Metallic'].default_value]
        palette[tag]=values
        number=list(palette).index(tag)
        u=(number%8+.5)/8
        v=1-(number//8+.5)/8
        for k,(du,dv) in enumerate([(-1,-1),(1,-1),(1,1),(-1,1)]):
            coords[first[(matids==i)&(length>k)]+k]=[u+.008*du,v+.008*dv]
    mesh.materials.clear()
    for m in slots:mesh.materials.append(m)
    mesh.polygons.foreach_set('material_index',np.asarray(remap,dtype='i')[matids])
    mesh.uv_layers.active.data.foreach_set('uv',coords.ravel())
    mesh.update()
    obj.select_set(True)
(WORK/'swatches.json').write_text(json.dumps(palette))
rig.select_set(False)
body=bpy.data.objects['Nora | Face and body']
bpy.context.view_layer.objects.active=body
assert bpy.ops.object.join()=={'FINISHED'}
body.name='SK_Nora'
body.select_set(False)
rig.select_set(True)
bpy.context.view_layer.objects.active=rig

# Unreal's importer expects a +X facing mesh in centimetres. Rotate the bind
# data, not the objects, so all animated local joint channels remain valid.
turn=Matrix.Rotation(pi/2,4,'Z')
bpy.ops.object.mode_set(mode='EDIT')
for b in rig.data.edit_bones:b.transform(turn,scale=False,roll=True)
root=rig.data.edit_bones['root']
root.tail=(0,6,0)
root.align_roll((0,0,1))
bpy.ops.object.mode_set(mode='OBJECT')
bpy.context.view_layer.update()
body.data.transform(turn)
body.data.update()

original=encode_bin.write
def save_fbx(filename,tree,version):
    collapse_rig_object(tree)
    original(filename,tree,version)
encode_bin.write=save_fbx

def fbx(path,animate):
    result=bpy.ops.export_scene.fbx(filepath=str(path),check_existing=False,use_selection=True,
        object_types={'ARMATURE'} if animate else {'ARMATURE','MESH'},global_scale=1,apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_UNITS',axis_forward='Y',axis_up='Z',use_space_transform=True,
        bake_space_transform=False,use_mesh_modifiers=False,mesh_smooth_type='FACE',use_triangles=True,
        use_tspace=not animate,colors_type='NONE',add_leaf_bones=False,primary_bone_axis='Y',
        secondary_bone_axis='X',use_armature_deform_only=True,armature_nodetype='NULL',
        bake_anim=animate,bake_anim_use_all_bones=True,bake_anim_use_nla_strips=False,
        bake_anim_use_all_actions=False,bake_anim_force_startend_keying=True,
        bake_anim_step=1,bake_anim_simplify_factor=0.,path_mode='STRIP')
    assert result=={'FINISHED'} and path.stat().st_size>10000

axes=np.diag([1.,-1.,1.]).astype('f')

def seated_hem(lod,positions):
    # Skin the pinafore into the passenger pose. Drape the front over the
    # knees and gather the back above the seat. Solve the correction back
    # into bind space so it can blend independently of blinks or head motion.
    anim.action=bpy.data.actions['Nora | Passenger']
    anim.action_slot=anim.action.slots[0]
    scene.frame_set(1)
    matrices=np.array([np.array(rig.pose.bones[n].matrix@bones[n].matrix_local.inverted()) for n in names])
    anim.action=None
    for bone in rig.pose.bones:bone.matrix_basis=Matrix.Identity(4)
    bpy.context.view_layer.update()
    skirt=extract(lod.data.attributes['skirt'].data,'value',1)
    take=np.flatnonzero((skirt>.5)&(positions[:,2]<47))
    mapping={g.index:names.index(g.name) for g in lod.vertex_groups if g.name in names}
    weights=np.zeros((len(take),len(names)))
    for i,v in enumerate(take):
        for g in lod.data.vertices[v].groups:
            if g.group in mapping:weights[i,mapping[g.group]]=g.weight
    weights/=weights.sum(1,keepdims=True)
    skin=(weights@matrices.reshape(len(names),16)).reshape(-1,4,4)
    x,y,z=positions[take].T
    world=np.einsum('nij,nj->ni',skin,np.column_stack([x,y,z,np.ones(len(z))]))
    def ease(t):
        t=np.clip(t,0.,1.)
        return t*t*(3-2*t)
    front=ease((x-1.0)/8.5)
    amount=ease((47-z)/6.)
    height=[16,19,22,26,30,34,38,42,47]
    forward=np.interp(z,height,[26.9,26.5,25.3,22.6,19.3,15.6,13.6,12.1,11.4])
    depth=np.interp(z,height,[31,35,39,42.3,43.3,43.9,44.1,44.8,47])
    # Preserve the pattern of folds, including the stitched border.
    drift=x-(12+.19*(42-z))
    desired=world.copy()
    desired[:,0]+=amount*front*(forward+drift*.26-world[:,0])
    side=np.maximum(world[:,2],30+.23*(z-16))
    desired[:,2]+=amount*(side*(1-front)+(depth+drift*.14)*front-world[:,2])
    delta=np.linalg.solve(skin,(desired-world)[...,None])[:,:3,0]
    drape=positions.copy()
    drape[take]+=delta
    key=lod.shape_key_add(name='seatedHem',from_mix=False)
    key.data.foreach_set('co',drape.ravel())

for index,ratio in enumerate([1.,.36,.13]):
    lod=body.copy()
    lod.data=body.data.copy()
    scene.collection.objects.link(lod)
    if index:
        lod.name=body.name+'_LOD'+str(index)
        mod=lod.modifiers.new('Simplify','DECIMATE')
        mod.ratio=ratio
        mod.use_collapse_triangulate=True
        graph=bpy.context.evaluated_depsgraph_get()
        geom=bpy.data.meshes.new_from_object(lod.evaluated_get(graph),preserve_all_data_layers=True,depsgraph=graph)
        lod.modifiers.clear()
        lod.data=geom
    positions=extract(lod.data.vertices,'co')
    lod.shape_key_add(name='Basis',from_mix=False)
    for side in ('Left','Right'):
        offset=extract(lod.data.attributes['blink'+side].data,'vector')
        key=lod.shape_key_add(name='eyeBlink'+side,from_mix=False)
        key.data.foreach_set('co',(positions+offset@np.array(turn.to_3x3(),dtype='f').T).ravel())
    seated_hem(lod,positions)
    lod.modifiers.new('Rig','ARMATURE').object=rig
    lod.select_set(True)
    bpy.context.view_layer.update()
    np.savez(WORK/f'lod{index}.npz',**mesh_data(lod,names,axes,'M_NR_'))
    print('Level',index,len(lod.data.loop_triangles),'triangles',flush=True)
    fbx(OUT/'Mesh'/('SK_Nora'+('_LOD'+str(index) if index else '')+'.fbx'),False)
    bpy.data.objects.remove(lod,do_unlink=True)

bpy.data.objects.remove(body,do_unlink=True)
convert=np.eye(4)
convert[:3,:3]=axes*.01
def engine(data):return convert@np.array(data,dtype=np.float64)@np.linalg.inv(convert)
motion={'parent':parent,'names':names,'rest':engine([np.array(rig.data.bones[n].matrix_local) for n in names])}
for name in ('Idle','Walk','Run','Wave','Passenger'):
    act=bpy.data.actions['Nora | '+name]
    anim.action=act
    anim.action_slot=act.slots[0]
    scene.name='A_NR_'+name
    scene.frame_start=1;scene.frame_end=int(act.frame_range[1])
    poses=[]
    for i in range(1,scene.frame_end+1):
        scene.frame_set(i)
        poses.append([np.array(rig.pose.bones[n].matrix) for n in names])
    motion[name]=engine(poses)
    assert np.isfinite(motion[name]).all()
    scene.frame_set(1)
    fbx(OUT/'Animation'/(scene.name+'.fbx'),True)
    anim.action=None
np.savez(WORK/'motion.npz',**motion)
encode_bin.write=original
print('Nora export complete')
