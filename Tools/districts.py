"""Read and validate the authored Eastern Islands tile set.

Coordinates in the source are in metres with Y north. Tideline and Unreal
use Y south. Keep the original local mesh pivots and mirror exactly once.
"""
from pathlib import Path
import argparse
from collections import Counter
from functools import lru_cache
import gzip
from hashlib import sha256
import json
import math
import os
import struct
from zipfile import ZipFile,ZipInfo,ZIP_DEFLATED,ZIP_STORED

ROOT=Path(__file__).resolve().parents[1]
RAW=ROOT/'Raw/Expansion'
OUT=ROOT/'.work'
ARCHIVE=RAW/'Geometry.zip'
FROZEN=RAW/'Geometry'
WORKSHOP=Path(os.getenv('ISLAND_BUILD',FROZEN))
PARTS=Path(os.getenv('ISLAND_PARTS',WORKSHOP/'cache/parts'))
TEXTURES=Path(os.getenv('ISLAND_TEXTURES',WORKSHOP/'IslandWorkshop/SourceArt/Islands'))
LAYOUT=RAW/'Districts.json.gz'
ALIASES={'Palm':'FanPalm','Lantern':'RoadLantern','BusStop':'ReemBusShelter',
         'Parasol':'PortParasol','Bollard':'Marker','Pedestrian':'IslandPedestrian'}
CARS=('PearlSedan','SlateSedan','GraphiteSUV','PearlSUV','Taxi')
BRIDGE='Marina stand • footbridge'

@lru_cache(maxsize=1)
def sources():
    return ZipFile(ARCHIVE)

def source_bytes(path):
    if path.is_relative_to(FROZEN):
        return sources().read(path.relative_to(FROZEN).as_posix())
    return path.read_bytes()

def read(path):
    data=source_bytes(path)
    return json.loads(gzip.decompress(data) if path.suffix=='.gz' else data)

def store(path,value):
    data=json.dumps(value,ensure_ascii=False,separators=(',',':'),allow_nan=False).encode('utf8')
    path.write_bytes(gzip.compress(data,compresslevel=6,mtime=0) if path.suffix=='.gz' else data)

def mesh(code,key,row):
    import numpy as np
    data=source_bytes(PARTS/code/(key+'.bin'))
    header=struct.unpack_from('<4sIII',data)
    if header!=(b'IS01',row['vertices'],row['faces'],len(row['materials'])):
        raise ValueError('Unexpected geometry header for '+key)
    _,n,m,nmat=header
    if 16+n*20+m*16!=len(data) or sha256(data).hexdigest()[:24]!=row['sha']:
        raise ValueError('Source geometry does not match '+key)
    v=np.frombuffer(data,'<f4',n*5,16).reshape(n,5)
    f=np.frombuffer(data,'<u4',m*4,16+20*n).reshape(m,4)
    if not np.isfinite(v).all() or f[:,:3].max()>=n or f[:,3].max()>=nmat:
        raise ValueError('Invalid vertex data for '+key)
    return v,f

def key_for(prop,shared):
    key=ALIASES.get(prop,prop)
    return ('Props_' if 'Props_'+key in shared else 'SM_AM_')+key

def waterfront_instances(base,layout):
    """Merge both maps' placements of the shared Waterfront mesh library."""
    retired={'SM_AM_'+s for s in read(RAW/'RetiredBackdrop.json')}
    replaced=read(RAW/'ReplacedStreetProps.json')
    found=set()
    for item in base['placements']:
        name=item['asset']
        if name in retired:
            found.add(name)
            continue
        if any(name==p['asset'] and math.dist(item['position'],p['position'])<.55 for p in replaced):
            found.add(name)
            continue
        yield item
    assert found==retired|{p['asset'] for p in replaced}
    for part in layout['placements'].values():
        for key,rows in part['instances'].items():
            name=key_for(key,layout['shared'])
            if name not in base['assets']:continue
            for x,y,z,yaw,sx,sy,sz in rows:
                yield dict(asset=name,position=[x*100,-y*100,z*100],yaw=-math.degrees(yaw),
                           scale=[sx,sy,sz],district=True)

def samples(districts):
    for code,d in districts.items():
        for name,v in d['views'].items():
            if v['walk']:
                x,y,z=v['eye']
                yield code,name,'stop',(x,y,z-1.63)
        for name,path in d['routes'].items():
            road=name.startswith(('Khalifa_','Road_'))
            kind='road' if road else 'walk'
            yield code,name,kind,path[0]
            for a,b in zip(path,path[1:]):
                n=math.ceil(math.dist(a,b)/(2 if road else .53))
                for i in range(1,n+1):
                    yield code,name,kind,tuple(u+(v-u)*i/n for u,v in zip(a,b))

def clear_marina_stairs(section):
    # gp04's support-pits crossing shares the traffic bridge's stair landings.
    # Translate the whole assembly onto the verge. The verge is 20 cm lower
    # than the kerb. Keep both meshes, route and landmark in registration.
    path=section['routes'][BRIDGE]
    a,b=path[0],path[-1]
    dx,dy=b[0]-a[0],b[1]-a[1]
    scale=4.5/math.hypot(dx,dy)
    delta=[dy*scale,-dx*scale,-.20]
    def move(p):
        p[:]=[x+y for x,y in zip(p,delta)]
    for name in ['CircuitWalks_SupportWalk','CircuitWalks_SupportWalkDetails']:
        rec=section['assets'][name]
        move(rec['pivot'])
        for corner in rec['bounds']:move(corner)
    for p in path:move(p)
    tag,=[t for t in section['tags'] if t[0]=='Marina grandstand footbridge']
    move(tag[1])
    return delta

def resolve(args):
    base=read(ROOT/'Raw/Islands/World.json')
    source=read(args.report)
    registry=read(args.registry)
    shared=read(PARTS/'Props/layout.json')['assets']
    placements={}
    tally=Counter()
    used=set()
    paths=[]
    for code in sorted(['Props',*source['districts']]):
        d=read(PARTS/code/'layout.json')
        assert d['code']==code
        for name,r in d['assets'].items():
            v,f=mesh(code,name,r)
            expected=sha256(json.dumps([r['sha'],r['materials'],r['collision']]).encode()).hexdigest()[:28]
            rec=registry[name]
            if rec['hash']!=expected or rec['src']!=len(f):
                raise ValueError('Reimport required for '+name)
            asset='Islands/Meshes/'+code+'/SM_EI_'+name
            assert rec['path']=='/Game/'+asset and (ROOT/'Content'/(asset+'.uasset')).is_file(),asset
            paths.append(asset+'.uasset')
            used.update(r['materials'])
            tally['triangles']+=len(f)
            tally['vertices']+=len(v)
            tally['meshes']+=1
            if r['collision']!='none':tally['collision']+=len(f)
        if code=='Props':continue
        groups=0
        for key,items in d['instances'].items():
            target=key_for(key,shared)
            assert target in shared or target in base['assets'],(key,target)
            assert all(len(p)==7 and all(map(math.isfinite,p)) for p in items)
            if key in CARS:tally['cars']+=len(items)
            groups+=len({(math.floor(p[0]/1900),math.floor(p[1]/1900)) for p in items})
        found=Counter(surfaces=len(d['assets']),instances=sum(map(len,d['instances'].values())),
                      lights=len(d['lamps']),groups=groups)
        if found!=Counter(source['districts'][code]):
            raise ValueError('District counts differ from inspected level: '+code+' '+str(found))
        tally.update(found)
        placements[code]=d
    for slot in sorted(used):
        if not ((ROOT/'Content/Islands/Materials'/('M_EI_'+slot+'.uasset')).is_file() or
                (ROOT/'Content/AlMaryah/Materials'/('M_AM_'+slot+'.uasset')).is_file()):
            raise ValueError('Missing material '+slot)
    paths+=[p.relative_to(ROOT/'Content').as_posix() for folder in ['Materials','Textures']
            for p in sorted((ROOT/'Content/Islands'/folder).glob('*.uasset'))]
    print('Snapshot',args.report.stem,len(placements),'districts,',len(used),'materials.',dict(tally))
    print('Shared props',list(sorted(shared)))
    print('Excluded unused imports',sorted(set(registry)-{Path(k).stem[6:] for k in paths}))
    correction=clear_marina_stairs(placements['CircuitWalks'])
    return dict(snapshot=args.report.stem,counts=dict(tally),shared=shared,placements=placements,
                assets=paths,marina_shift=correction)

def freeze(layout,args):
    """Bundle only the geometry referenced by the resolved snapshot."""
    if FROZEN in (WORKSHOP,PARTS,TEXTURES) or PARTS.is_relative_to(FROZEN) or TEXTURES.is_relative_to(FROZEN):
        raise ValueError('Specify the source workshop with ISLAND_BUILD to create a new snapshot')
    pending=ARCHIVE.with_suffix('.pending')
    with ZipFile(pending,'w') as archive:
        def include(path,name):
            archive.writestr(ZipInfo(name),path.read_bytes(),
                             compress_type=ZIP_STORED if name.endswith('.png') else ZIP_DEFLATED,
                             compresslevel=4)
        for code in ['Props',*layout['placements']]:
            folder=PARTS/code
            include(folder/'layout.json','cache/parts/'+code+'/layout.json')
            for name in sorted(read(folder/'layout.json')['assets']):
                include(folder/(name+'.bin'),'cache/parts/'+code+'/'+name+'.bin')
        for path in sorted(TEXTURES.glob('*.png')):
            include(path,'IslandWorkshop/SourceArt/Islands/'+path.name)
        include(args.report,'logs/'+args.report.name)
        include(args.registry,'logs/imported.json')
    with ZipFile(pending) as archive:
        if archive.testzip() is not None:raise ValueError('Invalid geometry archive')
    pending.replace(ARCHIVE)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--report',type=Path,default=WORKSHOP/'logs/gp04.json')
    p.add_argument('--registry',type=Path,default=WORKSHOP/'logs/imported.json')
    p.add_argument('--freeze',action='store_true',help='Update the standalone project geometry from the workshop')
    args=p.parse_args()
    layout=resolve(args)
    if args.freeze:freeze(layout,args)
    store(LAYOUT,layout)

if __name__=='__main__':main()
