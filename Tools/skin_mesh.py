"""Shared Blender extraction for the two playable-world skeletal meshes."""
import numpy as np

def extract(attr,key,n=3,dtype=np.float32):
    a=np.empty(len(attr)*n,dtype=dtype)
    attr.foreach_get(key,a)
    return a.reshape(-1,n) if n>1 else a

def mesh_data(obj,names,axes,prefix='M_AJR_'):
    print('Extracting',obj.name,flush=True)
    obj.data.shape_keys.animation_data_clear()
    for key in obj.data.shape_keys.key_blocks:key.value=0
    assert np.allclose(np.array(obj.matrix_world),np.eye(4),atol=1e-5)
    mesh=obj.data
    mesh.calc_loop_triangles()
    slots=[m.name.removeprefix(prefix) for m in mesh.materials]
    assert len(slots)==8
    keys=mesh.shape_keys.key_blocks
    pos=extract(keys['Basis'].data,'co')
    blink=sum(extract(keys['eyeBlink'+side].data,'co')-pos for side in ('Left','Right'))
    hem=extract(keys['seatedHem'].data,'co')-pos if 'seatedHem' in keys else None
    vid=extract(mesh.loops,'vertex_index',1,np.int32)
    normals=extract(mesh.corner_normals,'vector')@axes.T
    uv=extract(mesh.uv_layers.active.data,'uv',2)
    uv[:,1]=1-uv[:,1]
    tri=extract(mesh.loop_triangles,'loops',3,np.int32)
    slot=extract(mesh.loop_triangles,'material_index',1,np.int32)
    weight=np.zeros((len(pos),4),np.float32)
    joints=np.zeros((len(pos),4),np.uint8)
    mapping={g.index:names.index(g.name) for g in obj.vertex_groups if g.name in names}
    for i,v in enumerate(mesh.vertices):
        w=sorted(((g.weight,mapping[g.group]) for g in v.groups if g.weight>0 and g.group in mapping),reverse=True)
        for k,(strength,j) in enumerate(w[:4]):weight[i,k]=strength;joints[i,k]=j
    assert weight.sum(1).min()>.78
    weight/=weight.sum(1,keepdims=True)
    data={'tags':np.array(slots)}
    for mat,tag in enumerate(slots):
        corners=tri[slot==mat].ravel()
        assert len(corners)>0,tag
        # Use one vertex per position / normal / UV tuple. Preserve seams and hard edges.
        keys=np.column_stack([vid[corners],np.rint(normals[corners]*127),np.rint(uv[corners]*1.e6)]).astype(np.int32)
        _,which,indices=np.unique(np.ascontiguousarray(keys).view('V24'),return_index=True,return_inverse=True)
        ci=corners[which];ids=vid[ci]
        if hem is not None:data[tag+'_hem']=hem[ids]@axes.T*.01
        data.update({tag+'_pos':pos[ids]@axes.T*.01,tag+'_normal':normals[ci],tag+'_uv':uv[ci],
            tag+'_indices':indices.ravel().astype(np.uint32),tag+'_weight':weight[ids],tag+'_joints':joints[ids],
            tag+'_blink':blink[ids]@axes.T*.01})
    return data
