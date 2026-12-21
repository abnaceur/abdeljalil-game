"""Compile the compact native Linux renderer's geometry from the same art as the UE project."""
from assets import *
from scipy.spatial.transform import Rotation
from collections import defaultdict
import districts
import sys

def scenery():
    source=RAW/'Islands'
    world=json.loads((source/'World.json').read_bytes())
    glb=city()
    mesh_data=glb.g['meshes']
    instances=defaultdict(list)
    layout=districts.read(districts.LAYOUT)
    for p in districts.waterfront_instances(world,layout):instances[p['asset']].append(p)
    out=File(WORK/'City.td')
    textures=sorted({v[k] for v in world['materials'].values() for k in ('base','norm','glow','orm') if k in v})
    out.put('4sI',b'TDC5',len(textures))
    for t in textures:
        limit=2048 if any(s in t for s in ['Wayfinding','ReemSigns','EntryPrint','Campus','Mina','Straight','Quartz_BC','BayGlass_BC','Nightfall_BC','ShamsGlass_BC']) else 1024
        if t.endswith('_N.png'):limit=512
        with Image.open(source/'Textures'/t) as im:
            pack_image(out,im,limit,mode='RGBA' if t=='T_AM_Twigs_BC.png' else 'RGB',pixelated='Finishes' in t)
    print('Textures',out.f.tell())
    mats=glb.g['materials']
    out.put('I',len(mats))
    for m in mats:
        name=m['name']
        mat=world['materials'][name]
        out.name(name)
        out.put('4i',*[textures.index(mat[t]) if t in mat else -1 for t in ['base','norm','glow','orm']])
        out.put('9fI',*mat['linear'],mat['roughness'],mat['metallic'],mat['normal'],mat['emission'],mat['night'],mat.get('opacity',1),int(mat['two_sided']))
    draw=[m for m in mesh_data if not interactive_car(m['name'])]
    lodfile=WORK/'distance.npz'
    assert lodfile.exists(),'Run Tools/distance_meshes.py in Blender first'
    levels=np.load(lodfile)
    mat_index={m['name']:i for i,m in enumerate(mats)}
    _count=out.f.tell()
    out.put('I',0)
    num=0
    def chunk(parts,lo,hi,dmin,dmax):
        nonlocal num
        num+=1
        out.name(key)
        out.put('I6fII2f',int(rec['group']),*lo,*hi,len(batch),len(parts),dmin,dmax)
        for p in batch:
            out.put('7f',*(np.array(p['position'])*.01),np.deg2rad(p['yaw']),*p['scale'])
        for mi,arrays in parts:
            out.put('I',mi)
            indexed_mesh(out,*arrays)
    for mesh in draw:
        key=mesh['name']
        rec=world['assets'][key]
        lo,hi=np.array(rec['bounds_m'])
        lo[1],hi[1]=-hi[1],-lo[1]
        batch=instances[key]
        if not batch:continue
        tris=0
        has_lod=any(k.startswith(key+'_0_') for k in levels.files)
        parts=[]
        distance=np.linalg.norm(hi-lo)
        for prim in mesh['primitives']:
            attrs=prim['attributes']
            pos=glb.read(attrs['POSITION'])[:,[0,2,1]]
            norm=glb.read(attrs['NORMAL'])[:,[0,2,1]]
            uv=glb.read(attrs['TEXCOORD_0']) if 'TEXCOORD_0' in attrs else np.zeros((len(pos),2))
            indices=glb.read(prim['indices']).reshape(-1,3)
            tris+=len(indices)
            mi=prim['material']
            if has_lod or distance<29 or rec['triangles']<150 or len(batch)>4 or key.endswith('Gulf'):
                parts.append((mi,(pos,norm,uv,indices)))
                continue
            vertices=pos[indices]
            u=vertices[:,1]-vertices[:,0];v=vertices[:,2]-vertices[:,0]
            area=np.linalg.norm(np.cross(u,v),axis=1)*.5
            extent=np.linalg.norm(np.ptp(vertices,axis=1),axis=1)
            size=np.maximum(np.sqrt(area),extent*.065)
            categories=np.searchsorted([.16,.46,1.56,5.4,14],size)
            # Never cull the connected terrain, roads or the main mass of buildings.
            if mats[mi]['name'] in ('M_AM_Road','M_AM_Coastal','M_AM_Sand'):
                categories[:]=5
            centers=np.mean(vertices,axis=1)
            block_size=np.take([51,76,95,142,176,450],categories)
            codes=np.floor(centers/block_size[:,None]).astype(np.int64)
            ids=codes[:,0]*1000000+codes[:,1]*1000+codes[:,2]*8+categories
            order=np.argsort(ids)
            cuts=np.nonzero(np.diff(ids[order]))[0]+1
            for take in np.split(order,cuts):
                bucket=categories[take[0]]
                dmax=[63,133,288,590,1400,4800][bucket]
                if 'ReemPaint' in key or 'ReemWalk' in key:dmax=min(dmax,350)
                if 'Woodland' in key or 'TidalGroves' in key:dmax=min(dmax,510)
                if rec['group']=='17' and bucket<4:dmax=min(dmax,1200)
                keep,renumber=np.unique(indices[take].ravel(),return_inverse=True)
                p=pos[keep]
                packet=(p,norm[keep],uv[keep],renumber)
                chunk([(mi,packet)],p.min(0),p.max(0),0,dmax)
        assert tris==rec['triangles'],(key,tris,rec['triangles'])
        if parts:chunk(parts,lo,hi,0,58 if has_lod else 0)
        if has_lod:
            for level,near,far in [(0,58,124),(1,124,360)]:
                parts=[]
                prefix=f'{key}_{level}_'
                for item in levels.files:
                    if not(item.startswith(prefix) and item.endswith('_pos')):continue
                    mat=item[len(prefix):-4]
                    n=item[:-4]
                    p=levels[item]
                    parts.append((mat_index[mat],(p,levels[n+'_n'],levels[n+'_uv'],np.arange(len(p)))))
                assert parts
                chunk(parts,lo,hi,near,far)
    print('Scene',len(draw),num,'draw clusters',out.f.tell())
    out.f.seek(_count)
    out.put('I',num)
    out.close()
    (WORK/'City.td').replace(DESKTOP/'City.td')

def skin(out,levels,tags,data,poses):
    for level in levels:
        for name in tags:
            indexed_mesh(out,*(level[name+'_'+key] for key in ('pos','normal','uv','indices')))
    for attr,fmt in [('joints','u1'),('weight','f'),('blink','f')]:
        for level in levels:
            for name in tags:out.array(level[name+'_'+attr],fmt)
    parent=data['parent']
    out.array(parent,'i1')
    inv_rest=np.linalg.inv(data['rest'])
    out.array(inv_rest.transpose(0,2,1))
    def write_clip(key,matrices):
        local=matrices.copy()
        local[:,1:]=np.linalg.inv(matrices[:,parent[1:]])@matrices[:,1:]
        shape=local.shape[:2]
        q=Rotation.from_matrix(local[:,:,:3,:3].reshape(-1,3,3))
        samples=np.concatenate([local[:,:,:3,3],q.as_quat().reshape(*shape,4)],axis=-1).astype('f')
        # Check every frame after removing scale and quantizing to float32.
        restored=local.copy()
        restored[:,:,:3,:3]=Rotation.from_quat(samples[:,:,3:].reshape(-1,4)).as_matrix().reshape(*shape,3,3)
        restored[:,:,:3,3]=samples[:,:,:3]
        for index,p in enumerate(parent[1:],start=1):
            restored[:,index]=restored[:,p]@restored[:,index]
        error=abs(restored-matrices).max()
        if error>.0002:raise ValueError(f'{key} changed by {error} during local pose conversion')
        print(f'{key}   {shape[0]} frames   max pose error {error:.8f}')
        out.put('I',shape[0])
        out.array(samples)
    out.put('I',len(poses))
    for name,poseset in poses.items():write_clip(name,poseset)

def character():
    # Extracted from the same authored rig as the native skeletal mesh.
    src=RAW/'AbdeljalilRealistic'/'Textures'
    out=File(WORK/'new_actor.td')
    out.put('4s',b'TDA6')
    levels=[np.load(WORK/f'ajr-lod{i}.npz') for i in range(3)]
    tags=list(levels[0]['tags'])
    assert len(tags)==8 and all(list(level['tags'])==tags for level in levels)
    for name in tags:
        # Hair cards retain coverage. Small hardware does not need a 4K texture.
        limit={'Face':2048,'Tailoring':2048,'Eyes':512,'Findings':512,'Groom':2048}.get(name,1024)
        out.put('I',int(name=='Groom'))
        for role in ('BaseColor','Normal_DX','ORM'):
            tex=src/f'T_AJR_{name}_{role}.png'
            if tex.exists():im=Image.open(tex)
            else:
                assert name=='Eyes'
                im=Image.new('RGB',(8,8),(128,128,255) if role=='Normal_DX' else (255,32,0))
            pack_image(out,im,limit if role=='BaseColor' else min(limit,1024),
                       'RGBA' if role=='BaseColor' and name=='Groom' else 'RGB')
    data=np.load(WORK/'ajr-motion.npz')
    clips=['Idle','Walk_F','Run_F','Jump_Start','Jump_Loop','Jump_Land','Wave','Walk_B','Strafe_L','Strafe_R','Drive']
    poses={name:data[name] for name in clips}
    with np.load(WORK/'ajr-combat.npz') as combat:
        poses['Drive']=combat['Cockpit']
        for name in ('Guard','Jab','Cross','Kick','Cover','Recoil','Recover'):poses[name]=combat[name]
    skin(out,levels,tags,data,poses)
    print('Character',out.f.tell())
    out.close()
    (WORK/'new_actor.td').replace(DESKTOP/'Abdeljalil.td')

def interface():
    out=File(DESKTOP/'UI.td')
    out.write(b'TDU2')
    for name,mode in [('T_Dials','RGBA'),('T_Chart','RGB'),('T_Islands','RGB')]:
        pack_image(out,Image.open(RAW/'Interface'/(name+'.png')),0,mode)
    out.close()

if __name__=='__main__':
    for fn in [character,scenery,interface]:
        if len(sys.argv)==1 or fn.__name__ in sys.argv[1:]: fn()
    if len(sys.argv)==1 or 'districts' in sys.argv[1:]:
        from pack_districts import pack
        pack()
