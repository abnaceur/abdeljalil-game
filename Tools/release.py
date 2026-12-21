"""Build offline Tideline releases with relative paths and verify archive contents."""
import argparse
import gzip
from hashlib import sha256
import os
from pathlib import Path
import tarfile
from zipfile import ZipFile,ZIP_DEFLATED,ZIP_STORED
import install_linux
import install_native

ROOT=Path(__file__).resolve().parents[1]
OUTPUT=Path(os.getenv('TIDELINE_RELEASE_DIR',ROOT/'Releases')).expanduser().resolve()
EXCLUDE={'Saved','DerivedDataCache','Intermediate','Binaries','.work','__pycache__','.git','.idea'}
SOURCES=('README.md','Tideline.uproject','Unreal.sh','Unreal.bat','Install.sh','Play.sh','Play-Marina.sh','Makefile','.gitignore',
         'Config','Content','Raw','Source','Tools','Tests','Linux','Docs')

def source_files():
    for name in SOURCES:
        path=ROOT/name
        if path.is_file():yield path;continue
        if not path.is_dir():raise FileNotFoundError(path)
        for p in sorted(path.rglob('*')):
            if any(part in EXCLUDE for part in p.relative_to(ROOT).parts):continue
            if p.name=='Tideline' or p.suffix in ('.log','.mp4','.pyc','.o','.d','.bak'):continue
            if p.is_file():yield p

def digest(file):
    h=sha256()
    while chunk:=file.read(1024*1024):h.update(chunk)
    return h.hexdigest()

def finish(tmp,filename):
    with tmp.open('rb') as stream:h=digest(stream)
    tmp.replace(filename)
    checksum=filename.with_suffix(filename.suffix+'.sha256')
    pending=checksum.with_suffix('.sha256.pending')
    pending.write_text(f'{h}  {filename.name}\n')
    pending.replace(checksum)
    print(f'{filename.name}  {filename.stat().st_size/1e6:.2f} MB  {h}',flush=True)

def code():
    import unreal
    missing=unreal.missing()
    if missing:raise ValueError('Finish the Unreal import before exporting the project. Missing '+str(missing[:5]))
    path=OUTPUT/'Tideline-UE5.6-Project.zip'
    tmp=path.with_suffix('.pending')
    manifest={}
    with ZipFile(tmp,'w',allowZip64=True) as archive:
        for f in source_files():
            comp=ZIP_STORED if f.suffix in ('.png','.jpg','.npz','.ogg','.zip','.gz') else ZIP_DEFLATED
            name='Tideline/'+f.relative_to(ROOT).as_posix()
            with f.open('rb') as stream:manifest[name]=digest(stream)
            archive.write(f,name,compress_type=comp,compresslevel=3)
    with ZipFile(tmp) as check:
        for item in check.infolist():
            with check.open(item) as stream:
                if digest(stream)!=manifest.pop(item.filename):
                    raise ValueError('Invalid project file '+item.filename)
        if manifest:raise ValueError('Missing project files')
        for rel in ['Tideline.uproject','Content/DriveData/Islands.td','Source/Tideline/Private/TideGameMode.cpp',
                    'Raw/Islands/World.json','Raw/Abdeljalil/Unreal/Character.json',
                    'Raw/AbdeljalilRealistic/Unreal/Character.json','Raw/Radio/SHA256SUMS','Docs/Radio.txt',
                    'Raw/Nora/Character.json','Linux/Data/Nora.td',
                    'Raw/Expansion/Yas_Circuit.csv','Source/Tideline/Core/MarinaLine.inl',
                    'Source/Tideline/Core/Marina.cpp','Source/Tideline/Core/MarinaHUD.cpp','Linux/Data/Formula.td',
                    'Raw/Formula/SM_Formula_Front.fbx','Raw/Formula/SM_Formula_Rear.fbx',
                    *('Raw/Formula/SM_Formula_'+str(i)+'_'+suffix+'.fbx' for i in range(3) for suffix in ['Body','Far']),
                    'Raw/Expansion/Districts.json.gz','Raw/Expansion/Geometry.zip','Raw/Expansion/DriveLinks.json.gz',
                    'Raw/Interface/T_Islands.png','Linux/Data/Districts.td','Linux/Districts.inl',
                    'Linux/Data/Abdeljalil.td','Content/DriveData/Sound.td','Content/DriveData/Faces.td',
                    *('Content/'+p for p in unreal.expected_assets())]:
            if check.getinfo('Tideline/'+rel).file_size<=10:raise ValueError(rel)
    finish(tmp,path)

def game(native):
    if native:
        root=install_native.prepare(install_native.locate(OUTPUT/'Unreal'))
        entries=list(install_native.game_files(root))
        prefix='Tideline-Unreal'
    else:
        root=ROOT
        entries=list(map(Path,install_linux.game_files()))+list(map(Path,['Install.sh','Tools/install_linux.py']))
        prefix='Tideline-Companion'
    path=OUTPUT/(prefix+'-Linux-x86_64.tar.gz')
    tmp=path.with_suffix('.pending')
    expected={}
    with tmp.open('wb') as fp,gzip.GzipFile(filename='',mode='wb',compresslevel=2,fileobj=fp,mtime=0) as gz,tarfile.open(mode='w|',fileobj=gz,dereference=True) as out:
        for rel in sorted(set(entries)):
            item=root/rel
            name=prefix+'/'+rel.as_posix()
            metadata=out.gettarinfo(str(item.resolve()),arcname=name)
            metadata.uid=metadata.gid=metadata.mtime=0
            metadata.uname=metadata.gname=''
            if not metadata.isfile():raise ValueError('Unexpected file type '+name)
            with item.open('rb') as stream:
                expected[name]=digest(stream)
                stream.seek(0)
                out.addfile(metadata,stream)
    with tarfile.open(tmp,'r|gz') as check:
        for member in check:
            if not member.isfile() or digest(check.extractfile(member))!=expected.pop(member.name):
                raise ValueError('Invalid package entry '+member.name)
    if expected:raise ValueError('Lost game files')
    finish(tmp,path)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('targets',nargs='+',choices=['project','companion','unreal'])
    args=parser.parse_args()
    OUTPUT.mkdir(parents=True,exist_ok=True)
    for target in args.targets:
        if target=='project':code()
        else:game(target=='unreal')
