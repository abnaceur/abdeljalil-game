"""Build the offline Nora texture set, FBX manifest and compact OpenGL data."""
from hashlib import sha256
import json
import numpy as np
from PIL import Image
from assets import RAW,WORK,DESKTOP,File,pack_image,indexed_mesh
from pack import skin

work=WORK/'nora'
src=RAW/'Nora'
(src/'Textures').mkdir(exist_ok=True)
levels=[np.load(work/f'lod{i}.npz') for i in range(3)]
tags=levels[0]['tags'].tolist()
assert len(tags)==8 and all(level['tags'].tolist()==tags for level in levels)
motion=np.load(work/'motion.npz')
clips={name:motion[name] for name in ('Idle','Walk','Run','Wave','Passenger')}
out=File(work/'Nora.td')
out.write(b'TDN1')
palette=json.loads((work/'swatches.json').read_text())

def chart(role):
    # Each small detail uses the middle of a solid swatch at every LOD.
    rgb=np.full((8,8,3),255,dtype=np.uint8)
    for i,(r,g,b,rough,metal) in enumerate(palette.values()):
        color=np.array([r,g,b])
        srgb=np.where(color<.0031308,color*12.92,1.055*color**(1/2.4)-.055)
        value={'BaseColor':srgb,'ORM':[1,rough,metal],'Normal_DX':[.5,.5,1]}[role]
        rgb[i//8,i%8]=np.rint(np.array(value)*255)
    return Image.fromarray(rgb).resize((256,256),Image.Resampling.NEAREST)

for tag in tags:
    out.put('I',int(tag=='Hair'))
    for role in ('BaseColor','Normal_DX','ORM'):
        name=f'NR_{tag}_{role}.png'
        if tag in ('Details','Clogs'):im=chart(role)
        elif tag=='Eyes' and role!='BaseColor':
            im=Image.new('RGB',(8,8),(128,128,255) if role=='Normal_DX' else (255,30,0))
        else:
            im=Image.open(work/name)
            size=2048 if tag in ('Face','Hair','Blouse') and role=='BaseColor' else 512 if tag=='Eyes' else 1024
            im.thumbnail((size,size),Image.Resampling.LANCZOS)
        im.save(src/'Textures'/name,compress_level=4)
        pack_image(out,im,0,im.mode)
skin(out,levels,tags,motion,clips)
for level in levels:
    for tag in tags:out.array(level[tag+'_hem'])
seat=np.load(work/'seat.npz')
indexed_mesh(out,*(seat['SM_NoraSeat_'+key] for key in 'pnui'))
out.close()
(work/'Nora.td').replace(DESKTOP/'Nora.td')
spec={'bones':len(motion['names']),'materials':tags,'fps':30,
      'clips':{k:len(v) for k,v in clips.items()},
      'triangles':[sum(level[name+'_indices'].size//3 for name in tags) for level in levels],
      'sha256':{p.relative_to(src).as_posix():sha256(p.read_bytes()).hexdigest()
                for p in sorted(src.rglob('*')) if p.suffix in ('.fbx','.png')}}
(src/'Character.json').write_text(json.dumps(spec,indent=2)+'\n')
print('Nora.td',(DESKTOP/'Nora.td').stat().st_size,'bytes')
