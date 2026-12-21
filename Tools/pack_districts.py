"""Build streamable OpenGL geometry from the same district tiles as Unreal."""
from collections import defaultdict
import math
import zlib
import numpy as np
from PIL import Image
from assets import File, WORK, DESKTOP, city, pack_image
from io import BytesIO
from districts import LAYOUT, RAW, TEXTURES, key_for, read, mesh, source_bytes

def materials(out,layout):
    legacy=[m['name'] for m in city().g['materials']]
    surfaces=[layout['shared']]+[d['assets'] for d in layout['placements'].values()]
    names=sorted({slot for group in surfaces for r in group.values() for slot in r['materials']})
    catalog=read(RAW/'IslandFinishes.json')
    maps=('base','normal','props','daytex','nighttex')
    textures=sorted({r[k] for r in catalog.values() for k in maps if k in r})
    out.put('4sII',b'TDR1',len(legacy),len(textures))
    for tex in textures:
        with Image.open(BytesIO(source_bytes(TEXTURES/(tex+'.png')))) as source:
            pack_image(out,source,2048 if 'Letters' in tex else 1536,
                       mode='RGBA' if 'A' in source.mode else 'RGB',pixelated='Pigment' in tex)
    out.put('I',len(names))
    for name in names:
        if name not in catalog:
            out.put('i',legacy.index('M_AM_'+name))
            continue
        mat=catalog[name]
        color=[(c/255.)**2.2 for c in bytes.fromhex(mat.get('color','ffffff'))]
        fields=('base','nighttex','daytex','props') if 'nighttex' in mat else ('base','normal','none','props')
        modes=8 if 'nighttex' in mat else 6 if mat.get('cutout') else 9
        out.put('i4iI9f',-1,*[textures.index(mat[k]) if k in mat else -1 for k in fields],
                modes,*color,mat['rough'],mat['metal'],mat.get('opacity',1),mat['day'],mat['night'],mat.get('gain',1))
    print(len(names),'surface finishes and',len(textures),'textures')
    return {k:i for i,k in enumerate(names)}

def attributes(v,f):
    # Use the first adjacent triangle normal, as in the supplied mesh importer.
    pos=v[:,:3]*np.array([1,-1,1],np.float32)
    tri=pos[f[:,:3]]
    normal=np.cross(tri[:,2]-tri[:,0],tri[:,1]-tri[:,0])
    normal/=np.maximum(np.linalg.norm(normal,axis=1,keepdims=True),1.e-15)
    n=np.zeros_like(pos)
    for i in range(3):n[f[::-1,i]]=normal[::-1]
    vertices=np.empty(len(pos),[('p','<f4',3),('n','i1',4),('uv','<f4',2)])
    vertices['p']=pos
    vertices['n'][:,:3]=np.rint(np.clip(n,-1,1)*127)
    vertices['n'][:,3]=0
    vertices['uv'][:,0]=v[:,3]
    vertices['uv'][:,1]=1-v[:,4]
    return vertices,tri

def batches(rec,code,key,t):
    # Large structural surfaces remain visible at distance. Subdivide fine
    # furnishings into spatial cells so a peek through a window need not
    # render the fittings of every other room in the building.
    solid=rec['collision']!='none'
    limit=rec['range'] or (6600 if code.startswith('Land') else 3000)
    if code=='Props' or code.startswith(('Land','Roads')) or rec.get('moving'):
        yield np.arange(len(t)),limit
        return
    lo=t.min(1)
    hi=t.max(1)
    extent=np.linalg.norm(hi-lo,axis=1)
    a=t[:,1]-t[:,0];b=t[:,2]-t[:,0]
    size=np.maximum(np.sqrt(np.linalg.norm(np.cross(a,b),axis=1)*.5),extent*.095)
    levels=np.searchsorted([.18,.47,1.2,3.8,14.],size)
    if solid:levels=np.maximum(levels,2)
    centers=(lo+hi)*.5
    bins=np.take([32,52,86,154,260,520],levels)
    cells=np.floor(centers[:,:2]/bins[:,None]).astype('i8')
    ids=cells[:,0]*100000+cells[:,1]*10+levels
    order=np.argsort(ids,kind='stable')
    for indices in np.split(order,np.where(np.diff(ids[order]))[0]+1):
        far=[85,170,335,690,1440,3400][levels[indices[0]]]
        yield indices,min(limit,far)

def pack():
    layout=read(LAYOUT)
    out=File(WORK/'Districts.td')
    slots=materials(out,layout)
    mark=out.f.tell()
    out.put('I',0)
    stats=[]
    def put(code,key,rec,placements):
        v,f=mesh(code,key,rec)
        vertices,tri=attributes(v,f)
        groups=np.array([slots[k] for k in rec['materials']])
        spin=-math.radians((rec.get('moving') or {}).get('yaw',0))
        for take,limit in batches(rec,code,key,tri):
            rows=f[take]
            order=np.argsort(rows[:,3],kind='stable')
            order_rows=rows[order]
            keep,local=np.unique(order_rows[:,:3].reshape(-1),return_inverse=True)
            verts=vertices[keep]
            lo=verts['p'].min(0);hi=verts['p'].max(0)
            counts=np.bincount(rows[:,3])
            bits=zlib.compress(verts.tobytes()+local.astype('<u4').tobytes(),2)
            out.name(key)
            out.put('6f2f5I',*lo,*hi,limit,spin,int(rec['shadow']),len(placements),len(keep),
                    local.size,np.count_nonzero(counts))
            for i,n in enumerate(counts):
                if n:out.put('II',groups[i],n*3)
            for x,y,z,yaw,sx,sy,sz in placements:out.put('7f',x,-y,z,-yaw,sx,sy,sz)
            out.put('I',len(bits))
            out.write(bits)
            p=placements[0]
            stats.append((p[0]+(lo[0]+hi[0])*.5,-p[1]+(lo[1]+hi[1])*.5,
                          limit,np.linalg.norm(hi-lo)*.5,len(keep),local.size))
    props=defaultdict(list)
    for code,d in layout['placements'].items():
        for key,rec in d['assets'].items():
            put(code,key,rec,[(*rec['pivot'],0,1,1,1)])
        for key,items in d['instances'].items():
            k=key_for(key,layout['shared'])
            if k in layout['shared']:props[k].extend(items)
        if len(d['assets'])>80:print(code,len(stats),out.f.tell()//1000000,'MB')
    for k,items in props.items():put('Props',k,layout['shared'][k],items)
    unused=set(layout['shared'])-set(props)
    print(len(props),'placed shared props,',len(unused),'unused library models')
    print(len(stats),'batches,',out.f.tell(),'bytes')
    expected=layout['counts']['triangles']-sum(layout['shared'][k]['faces'] for k in unused)
    assert sum(s[5]for s in stats)==expected*3
    np.save(WORK/'Residency.npy',stats)
    out.f.seek(mark)
    out.put('I',len(stats))
    out.close()
    (WORK/'Districts.td').replace(DESKTOP/'Districts.td')

if __name__=='__main__':pack()
