"""Bake small vertex-painted adult heads from the supplied hm08 authoring assets.
The game reads the same compact indexed data in both renderers. Only the
head area above the collar is retained. No reference photographs are used.
"""
from assets import ART,DATA,File
import numpy as np
from PIL import Image
import json,gzip
from functools import lru_cache

src=ART/'real_build'/'assets'
mh=src/'mpfb'
groups=json.loads((mh/'mesh_metadata/basemesh_vertex_groups.json').read_text())
def read_mesh():
    xyz,uv,idx,tex=[],[],[],[]
    active=False
    for line in (mh/'3dobjs/base.obj').read_text().splitlines():
        if line.startswith('v '):xyz.append([float(k) for k in line.split()[1:4]])
        if line.startswith('vt '):uv.append([float(k) for k in line.split()[1:3]])
        if line.startswith('g '):active=line.strip()=='g body'
        if active and line.startswith('f '):
            corners=[[int(x)-1 for x in v.split('/')[:2]] for v in line.split()[1:]]
            for i in range(2,len(corners)):
                index=[corners[0],corners[i-1],corners[i]]
                idx.append([v[0] for v in index]);tex.append([v[1] for v in index])
    return np.array(xyz),np.array(uv),np.array(idx),np.array(tex)
points,uv,faces,tidx=read_mesh()
def part(name):
    return np.hstack([np.arange(a,b+1) for a,b in groups[name]])

@lru_cache(None)
def morph(name):
    with gzip.open(mh/'targets'/(name+'.target.gz'),'rt') as f:
        data=np.loadtxt(f,ndmin=2)
    result=np.zeros_like(points)
    result[data[:,0].astype(int)]=data[:,1:]
    return result

def unit(v):return v/np.maximum(1e-8,np.linalg.norm(v,axis=-1,keepdims=True))

def shape(sex,age,blends,kind,width):
    raw=points.copy()
    for proportion,variant in zip(blends,['asian','african','caucasian']):
        for detail,factor in [('young',1-age),('old',age)]:
            raw+=proportion*factor*morph('macrodetails/'+variant+'-'+sex+'-'+detail)
    raw+=.32*morph('head/head-'+kind)
    raw+=width*morph('head/head-fat-incr')
    return raw

def head(sex,age,blends,kind,width):
    raw=shape(sex,age,blends,kind,width)
    # Move from the source's Y-up convention to right-handed local game axes.
    xyz=raw[:,[2,0,1]]
    xyz*=1.82/(raw[:13380,1].max()-raw[:13380,1].min())
    eye=xyz[part('joint-l-eye')].mean(axis=0)
    top=xyz[:13380,2].max()
    xyz[:,2]-=eye[2]
    xyz[:,0]-=eye[0]-.059
    xyz*=.125/(top-eye[2])
    left=xyz[part('joint-l-eye')].mean(axis=0)
    front=xyz[:13380][xyz[:13380,2]>-.128]
    print(sex,kind,'eye',np.round(left,4),'range',front.min(axis=0).round(4),front.max(axis=0).round(4))
    return xyz,left
models=[
    ('male',.11,[.09,.26,.65],'square',.33),
    ('female',.06,[.56,.07,.37],'oval',.12),
    ('male',.08,[.09,.85,.06],'round',.24),
    ('female',.19,[.13,.14,.73],'diamond',.18),
    ('male',.68,[.18,.18,.64],'rectangular',.37),
    ('female',.13,[.12,.79,.09],'round',.23),
    ('male',.18,[.79,.12,.09],'oval',.29),
    ('female',.51,[.35,.19,.46],'square',.34)]
def vertex_paint():
    texture=Image.open(src/'skins/mindfront_aksel_skin/Aksel_Skin_diffuse.png').convert('RGB')
    pix=np.asarray(texture)
    lookup=pix[((1-uv[:,1])*texture.height).astype(int), (uv[:,0]*texture.width).astype(int)]/255
    color=np.zeros_like(points)
    np.add.at(color,faces.ravel(),lookup[tidx].reshape(-1,3))
    count=np.bincount(faces.ravel(),minlength=len(points))
    return color/np.maximum(count,1)[:,None]

def bake(data,model,out):
    coords,eye=head(*model)
    # Keep the front edge of the chin and the neck. Discard everything below
    # the shirt collar and the off-mesh rigging helpers.
    ids=(coords[faces,2]>-.171).all(axis=1)&(np.abs(coords[faces,1])<.121).all(axis=1)
    index,tri=np.unique(faces[ids],return_inverse=True)
    tri=tri.reshape(-1,3)
    xyz,colors=coords[index],data[index]
    colors=np.clip((colors/np.median(colors,axis=0))**1.26,.45,1.36)
    va,vb,vc=xyz[tri].transpose((1,0,2))
    normals=np.zeros_like(xyz)
    for j in range(3):np.add.at(normals,tri[:,j],np.cross(vb-va,vc-va))
    normals=unit(normals)
    # Cluster the less visible scalp and neck more aggressively. Preserve
    # extra loops at the lips and eyelids where a small error changes a face.
    dense=(xyz[:,0]>.051)&(np.abs(xyz[:,1])<.061)&(xyz[:,2]>-.098)&(xyz[:,2]<.036)
    cells=np.c_[np.rint(xyz/np.where(dense,.0041,.0078)[:,None]),dense]
    _,mapping,count=np.unique(cells,axis=0,return_inverse=True,return_counts=True)
    mapping=mapping.ravel()
    def mean(x):
        a=np.zeros((len(count),x.shape[1]))
        np.add.at(a,mapping,x)
        return a/count[:,None]
    xyz=mean(xyz)
    normals=unit(mean(normals))
    colors=mean(colors)
    f=mapping[tri]
    f=f[np.all(f!=np.roll(f,1,axis=1),axis=1)]
    f=f[np.unique(np.sort(f,axis=1),axis=0,return_index=True)[1]]
    x,y,z=xyz.T
    # A close-fitting scalp follows each silhouette. Paint sideburns, brows
    # and optional stubble separately so hair colour can vary in game.
    line=.078-np.clip((.086-x)*.67,0,.16)-.024*np.exp(-((x-.014)/.022)**2)
    line+=.003*np.sin(y*97)
    scalp=np.clip(.5+49*(z-line),0,1)
    scalp*=1-np.clip((np.abs(y)-.079)*138,0,1)*np.clip((.033-z)*133,0,1)
    brow=np.clip(1.7-((z-.019-.005*np.cos((np.abs(y)-.035)*76))/.005)**2,0,1)
    brow*=np.clip(1.2-((np.abs(y)-.034)/.022)**4,0,1)*(x>.051)
    beard=np.clip((-.044+np.abs(y)*.57-z)*129,0,1)*np.clip((x-.013)*85,0,1)
    beard*=np.clip((np.abs(y)-.018)*97+(-.085-z)*125,0,1)
    beard=np.maximum(beard,((z<-.054)&(z>-.067)&(x>.075)&(np.abs(y)<.031))*.8)
    xyz+=normals*scalp[:,None]*(.009+.004*np.sin(x*220+y*50)**2)[:,None]
    if np.min(np.linalg.norm(normals,axis=1))<.92:raise ValueError('Invalid shell normals')
    print('  head',len(xyz),'vertices',len(f),'triangles')
    out.put('II3f',len(xyz),len(f)*3,*eye)
    out.array(np.c_[xyz,normals,colors,np.maximum(scalp,brow),beard])
    out.array(f,'<u2')

def main():
    data=vertex_paint()
    temp=DATA/'Faces.td.tmp'
    out=File(temp)
    out.put('4sI',b'TDF2',len(models))
    for model in models:bake(data,model,out)
    outfits(out)
    out.close()
    temp.replace(DATA/'Faces.td')

from zipfile import ZipFile
from io import BytesIO
def asset(name,ending):
    with ZipFile(src/'makehuman_system_assets.zip') as pack:
        return pack.read(f'clothes/{name}/{name}{ending}')

def influences():
    # The game-engine weights collapse to fourteen joint segments. The
    # fingers share a palm, the spine and collar share the torso basis.
    wt=json.loads((mh/'rigs/standard/weights.game_engine.json').read_text())['weights']
    result=np.zeros((len(points),14))
    for name,values in wt.items():
        i=0
        if name=='pelvis':i=1
        if name.endswith(('_l','_r')) and not name.startswith('clavicle'):
            limb=name.split('_')[0]
            i=(8 if name.endswith('_l') else 2)+{'upperarm':0,'lowerarm':1,'thigh':3,'calf':4,'foot':5,'ball':5}.get(limb,2)
        for ind,amount in values:result[ind,i]+=amount
    return result

def garment(name,raw,weight):
    # Each garment stores a base-surface triangle, barycentric coordinates
    # and a fitted offset for each point. Keep the associated skin weights.
    obj=asset(name,'.obj').decode().splitlines()
    assert 'CC0' in '\n'.join(obj[:16])
    size=sum(row.startswith('v ') for row in obj)
    tex=np.array([list(map(float,v.split()[1:3])) for v in obj if v.startswith('vt ')])
    scales=np.ones(3)
    basis=[];mode=False
    for line in asset(name,'.mhclo').decode().splitlines():
        if not line or line.startswith('#'):continue
        words=line.split()
        if not words:continue
        if words[0] in ('x_scale','y_scale','z_scale'):
            c='xyz'.index(line[0]);scales[c]=abs(raw[int(words[1]),c]-raw[int(words[2]),c])/float(words[3])
        if mode and words[0].isdigit():
            row=list(map(float,words))
            if len(row)==1:row+=[0,0,1,0,0,0,0,0]
            basis.append(row)
            if len(basis)==size:break
        if words[0]=='verts':mode=True
    bind=np.asarray(basis)
    if len(bind)!=size:raise ValueError(name+' fitting mismatch')
    ids=bind[:,:3].astype(int)
    bary=bind[:,3:6,None]
    xyz=(raw[ids]*bary).sum(axis=1)+bind[:,6:]*scales
    wt=(weight[ids]*bary).sum(axis=1)
    triangles=[];idx=[]
    for line in obj:
        if not line.startswith('f '):continue
        corners=[[int(k)-1 for k in point.split('/')[:2]] for point in line.split()[1:]]
        for j in range(2,len(corners)):
            tri=np.array([corners[0],corners[j-1],corners[j]])
            triangles.append(tri[:,0]);idx.append(tri[:,1])
    triangles=np.asarray(triangles)
    texture=np.array(Image.open(BytesIO(asset(name,'_diffuse.png'))).convert('RGB').resize((256,256),Image.Resampling.LANCZOS))/255.
    u,v=(np.clip(tex,0,.9999)*256).astype(int).T
    swatch=texture[255-v,u]
    tint=np.zeros((size,3))
    np.add.at(tint,triangles.ravel(),swatch[np.array(idx).ravel()])
    tint/=np.maximum(1,np.bincount(triangles.ravel(),minlength=size))[:,None]
    return xyz,triangles,wt,tint

def outfits(out):
    weight=influences()
    pieces=[('male_casualsuit02','shoes05'),('male_casualsuit03','shoes01'),
            ('male_casualsuit04','shoes06'),('male_casualsuit05','shoes04'),
            ('male_casualsuit06','shoes05'),('female_casualsuit01','shoes05')]
    out.put('I',len(pieces))
    for name,shoe in pieces:
        raw=shape(*models[int(name.startswith('female'))])
        mult=1.757/np.ptp(raw[:13380,1])
        floor=raw[:13380,1].min()
        center=raw[part('joint-pelvis')].mean(0)
        def fit(points):
            return (points-np.array([0,floor,center[2]]))[...,[2,0,1]]*mult+[0,0,.035]
        def bone(key):
            return fit(raw[part('joint-'+key)].mean(0))
        base=fit(raw)
        # Torso and hips followed by shoulder, elbow, wrist, hip, knee, ankle.
        links=[bone('pelvis'),bone('neck')]
        for s in ('r-','l-'):
            for joint in ['shoulder','elbow','hand','upper-leg','knee','ankle']:links.append(bone(s+joint))
        xyz,tri,wt,paint=garment(name,raw,weight)
        xyz=fit(xyz)
        upper=(xyz[:,2]>1.059)|(np.abs(xyz[:,1])>.28)
        tags=np.where(upper,0,1)
        material=paint.copy()
        for selected in (upper,~upper):
            light=paint[selected].mean(axis=1)
            amount=np.clip(light/max(.05,np.mean(light)),.47,1.21)**1.5
            material[selected]=amount[:,None]
        # Low-resolution vertex lighting retains lapels, waistbands and seams
        # while avoiding texture changes when shirts are recoloured.
        if name.endswith(('03','05')):material[upper]*=.81
        pos2,tri2,wt2,material2=garment(shoe,raw,weight)
        pos2=fit(pos2)
        wt2[:]=0
        wt2[np.arange(len(pos2)),np.where(pos2[:,1]>0,13,7)]=1
        pos2[:,2]+= .009-pos2[:,2].min()
        material2=material2**2.05
        tags=np.r_[tags,np.full(len(pos2),2)]
        tri=np.r_[tri,tri2+len(xyz)]
        xyz=np.r_[xyz,pos2];wt=np.r_[wt,wt2];material=np.r_[material,material2]
        # Only exposed forearms and hands are retained. All torsos and legs
        # use the full-length garments. The head includes the neck.
        short=name.endswith(('04','06')) or name.startswith('female')
        reach=.28 if short else .477
        visible=(np.abs(base[:,1])>reach)&(base[:,2]>.75)
        keep=faces[np.all(visible[faces],axis=1)]
        ids,skin=np.unique(keep,return_inverse=True)
        skin=skin.reshape(-1,3)
        tri=np.r_[tri,skin+len(xyz)]
        tags=np.r_[tags,np.full(len(ids),3)]
        xyz=np.r_[xyz,base[ids]];wt=np.r_[wt,weight[ids]];material=np.r_[material,np.ones((len(ids),3))]
        # Most dressing helpers carry rig weights. Attach any isolated seam
        # helpers to the closest weighted point instead of the world origin.
        wt=np.maximum(0,wt)
        missing=wt.sum(1)<.001
        if missing.any():
            from scipy.spatial import cKDTree
            closest=cKDTree(xyz[~missing]).query(xyz[missing])[1]
            wt[missing]=wt[~missing][closest]
        limbs=np.argsort(-wt,axis=1)[:,:2]
        strength=np.take_along_axis(wt,limbs,axis=1)
        amount=strength[:,1]/np.maximum(strength.sum(axis=1),1e-7)
        a,b,c=xyz[tri].transpose(1,0,2)
        normal=np.zeros_like(xyz)
        for j in range(3):np.add.at(normal,tri[:,j],np.cross(b-a,c-a))
        normal=unit(normal)
        normal[np.linalg.norm(normal,axis=1)<.5]=[0,0,1]
        out.put('II',len(xyz),tri.size)
        out.array(links);out.array(np.c_[xyz,normal,material,amount])
        out.array(np.c_[limbs,tags],'u1')
        out.array(tri,'<u2')
        print(name,len(xyz),'vertices',len(tri),'tris',len(ids),'hand verts',int(missing.sum()),'unweighted',np.round(links[5],3))

if __name__=='__main__':main()
